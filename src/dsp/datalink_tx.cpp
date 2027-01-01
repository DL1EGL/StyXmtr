#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "dsp/datalink.h"
#include "dsp/datalink_frame.h"
#include "dsp/zipread.h"

namespace styxmtr::dsp::datalink {

namespace {

constexpr std::size_t kNameMax = 80;

std::string sentName(const std::string& name) {
    std::string out;
    bool inside = false; // the rest of a UTF-8 character: one "_" for all of it
    for (const char c : name) {
        const auto u = static_cast<unsigned char>(c);
        if (u >= 32 && u < 127) {
            out += c;
        } else if (!inside || (u & 0xC0U) != 0x80U) {
            out += '_';
        }
        inside = u >= 128;
    }
    if (out.size() > kNameMax) {
        const std::size_t dot = out.rfind('.');
        const std::string extension = out.size() - std::min(dot, out.size()) <= 8 ? out.substr(dot) : std::string();
        out = out.substr(0, kNameMax - extension.size()) + extension;
    }
    return out;
}

struct Part {
    BlockFormat format;
    Range range;
};

// The end of a file rarely fills a long block. Short blocks need up to 0.8 dB more, so
// they go out one stage lower, and only where that is quicker.
std::vector<Part> plan(Stage stage, const std::vector<Range>& ranges) {
    const BlockFormat full{stage, false};
    const BlockFormat tail{stage == Stage::Bpsk1_2 ? stage : Stage(int(stage) - 1), true};
    std::vector<Part> parts;
    for (Range left : ranges) {
        while (left.bytes > 0) {
            const int shorts = (left.bytes + tail.pieceBytes() - 1) / tail.pieceBytes();
            const BlockFormat& format = shorts * tail.symbols() < full.symbols() ? tail : full;
            const int bytes = std::min(left.bytes, format.pieceBytes());
            parts.push_back({format, {left.from, bytes}});
            left = {left.from + bytes, left.bytes - bytes};
        }
    }
    return parts;
}

std::vector<Range> wanted(const std::vector<Range>& only, std::size_t total) {
    if (only.empty()) {
        return {{0, int(total)}};
    }
    for (const Range& r : only) {
        if (r.from < 0 || r.bytes < 1 || std::size_t(r.from) >= total ||
            std::size_t(r.bytes) > total - std::size_t(r.from)) {
            throw std::invalid_argument("datalink: range outside the file");
        }
    }
    return only;
}

// Nobody waits for spare blocks when a few bytes go out again.
int spareCount(Stage stage, std::size_t total, const std::vector<Range>& only, int sparePercent) {
    return only.empty() ? spareBlocks(stage, total, sparePercent) : 0;
}

// Symbols to complex samples around 0 Hz at the transmit rate, then up to the centre.
CVec modulate(const CVec& symbols) {
    constexpr int kUp = 160; // 16000 / 2100 = 160 / 21
    constexpr int kDown = 21;
    static_assert(kTxRateHz * kDown == kSymbolRate * kUp);
    constexpr int kTaps = 2 * kPulseHalf;
    static const FVec table = [] {
        FVec out;
        for (int phase = 0; phase < kUp; ++phase) {
            for (int k = 0; k < kTaps; ++k) {
                out.push_back(float(pulse(double(phase) / kUp + kPulseHalf - 1 - k)));
            }
        }
        return out;
    }();
    const auto count = std::ptrdiff_t(symbols.size());
    CVec out(std::size_t((count + kTaps) * kUp / kDown));
    for (std::size_t n = 0; n < out.size(); ++n) {
        const std::ptrdiff_t at = std::ptrdiff_t(n) * kDown;
        const std::ptrdiff_t first = at / kUp - kTaps + 1; // the first symbol starts kPulseHalf late
        const float* row = &table[std::size_t(at % kUp) * kTaps];
        cf sum;
        for (int k = 0; k < kTaps; ++k) {
            const std::ptrdiff_t symbol = first + k;
            if (symbol >= 0 && symbol < count) {
                sum += symbols[std::size_t(symbol)] * row[k];
            }
        }
        const double turns = std::fmod(kCentreHz * double(n) / kTxRateHz, 1.0);
        out[n] = sum * cf(std::polar(1.0, 2.0 * kPi * turns));
    }
    return out;
}

} // namespace

const char* stageName(Stage stage) {
    constexpr std::array<const char*, kStages> kNames = {"BPSK 1/2", "QPSK 1/2",   "QPSK 3/4",
                                                         "8PSK 2/3", "16APSK 2/3", "16APSK 3/4"};
    return kNames[std::size_t(stage)];
}

double netRate(Stage stage) {
    const BlockFormat full{stage, false};
    return 8.0 * full.pieceBytes() * kSymbolRate / full.symbols();
}

int spareBlocks(Stage stage, std::size_t transferBytes, int percent) {
    const std::size_t piece = std::size_t(BlockFormat{stage, false}.pieceBytes());
    const std::size_t symbols = (transferBytes + piece - 1) / piece;
    if (symbols >= std::size_t(kSpareSum)) {
        return 0;
    }
    return std::min((int(symbols) * percent + 50) / 100, kSpareSum - int(symbols));
}

double txSeconds(Stage stage, const std::string& name, std::size_t bytes, const std::vector<Range>& only,
                 int sparePercent) {
    const std::size_t total = 1 + sentName(name).size() + bytes;
    int symbols = 2 * kPulseHalf + spareCount(stage, total, only, sparePercent) * BlockFormat{stage, false}.symbols();
    for (const Part& part : plan(stage, wanted(only, total))) {
        symbols += part.format.symbols();
    }
    return kTxLeadS + kTxTailS + double(symbols) / kSymbolRate;
}

Transmission transmission(Stage stage, const TxFile& file, const std::vector<Range>& only, int sparePercent) {
    if (file.data.empty() || file.data.size() > kMaxFileBytes) {
        throw std::invalid_argument("datalink: file empty or too large");
    }
    const std::string name = sentName(file.name);
    std::vector<std::uint8_t> transfer{std::uint8_t(name.size())};
    transfer.insert(transfer.end(), name.begin(), name.end());
    transfer.insert(transfer.end(), file.data.begin(), file.data.end());

    Transmission t;
    t.bytes = int(transfer.size());
    t.id = zipread::crc32(transfer);
    CVec symbols;
    const auto add = [&](const BlockFormat& format, const Piece& piece) {
        const CVec block = blockSymbols(format, writePiece(format, piece));
        symbols.insert(symbols.end(), block.begin(), block.end());
        ++t.blocks;
    };
    for (const Part& part : plan(stage, wanted(only, transfer.size()))) {
        const auto first = transfer.begin() + part.range.from;
        add(part.format, {t.id, t.bytes, part.range.from, file.callsign, {first, first + part.range.bytes}});
    }
    const BlockFormat full{stage, false};
    for (int i = 0; i < spareCount(stage, transfer.size(), only, sparePercent); ++i) {
        add(full, {t.id, t.bytes, i, file.callsign, spareBytes(transfer, full.pieceBytes(), i), true});
    }
    const CVec signal = modulate(symbols);
    double peak = 0.0;
    double power = 0.0;
    for (const cf& v : signal) {
        peak = std::max(peak, double(std::abs(v)));
        power += double(std::norm(v));
    }
    t.crestDb = 10.0 * std::log10(peak * peak * double(signal.size()) / power);
    t.audio.assign(std::size_t(kTxLeadS * kTxRateHz), 0.0F);
    for (const cf& v : signal) {
        t.audio.push_back(float(double(v.real()) * kTxPeak / peak));
    }
    t.audio.resize(t.audio.size() + std::size_t(kTxTailS * kTxRateHz), 0.0F);
    t.seconds = double(t.audio.size()) / kTxRateHz;
    return t;
}

} // namespace styxmtr::dsp::datalink
