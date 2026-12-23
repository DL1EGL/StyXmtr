#include "dsp/hamdrm_tx.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <stdexcept>
#include <utility>

#include "dect2/hfdig/hfdig_hamdrm_tx.h"

namespace styxmtr::dsp::hamdrm {

namespace {

constexpr double kModemRateHz = 12'000.0;
constexpr double kFrameS = 0.4;
constexpr std::size_t kMaxBytes = 2'000'000; // the segment number has 15 bits
constexpr std::size_t kMaxName = 80;
constexpr std::size_t kMaxCall = 9;

dect2::HamdrmTxFormat formatOf(const TxFormat& f) {
    dect2::HamdrmTxFormat out;
    out.mode = f.mode == 'A' ? 0 : f.mode == 'B' ? 1 : f.mode == 'E' ? 2 : -1;
    out.occ = f.bandwidthKhz == 2.5 ? 1 : f.bandwidthKhz == 2.3 ? 0 : -1;
    out.qam = f.qam == 4 ? 0 : f.qam == 16 ? 1 : f.qam == 64 ? 2 : -1;
    out.prot = f.highProtection ? 0 : 1;
    if (out.mode < 0 || out.occ < 0 || out.qam < 0 || f.reedSolomon < 0 || f.reedSolomon > 4) {
        throw std::invalid_argument("HamDRM: no such format");
    }
    return out;
}

int dataBytes(int reedSolomon) {
    return 256 - 32 * reedSolomon; // of 255: 224, 192, 160, 128
}

// Size of the file with Reed-Solomon around it.
std::size_t sentBytes(const TxFormat& format, std::size_t bytes) {
    if (format.reedSolomon == 0) {
        return bytes;
    }
    const auto k = std::size_t(dataBytes(format.reedSolomon));
    return (bytes + 7 + k - 1) / k * 255;
}

std::string plain(const std::string& text, std::size_t longest) {
    std::string out;
    for (const char c : text) {
        out += c > 32 && c < 127 && c != '/' && c != '\\' ? c : '_';
    }
    return out.substr(0, longest);
}

struct Name {
    std::string stem;
    std::string extension;
};

Name split(const std::string& name) {
    const std::size_t dot = name.rfind('.');
    const bool found = dot != std::string::npos && dot > 0 && name.size() - dot <= 5;
    const std::string stem = plain(found ? name.substr(0, dot) : name, kMaxName - 5);
    return {stem.empty() ? "picture" : stem, found ? plain(name.substr(dot + 1), 4) : std::string("bin")};
}

std::string sentName(const TxFormat& format, const Name& name) {
    return name.stem + "." + (format.reedSolomon > 0 ? "rs" + std::to_string(format.reedSolomon) : name.extension);
}

// Flattens the peaks of the envelope and takes away again what that puts beside the
// signal; a few rounds, as the filter lets part of the peaks grow back.
void limitCrest(std::vector<std::complex<float>>& x, double limitDb) {
    constexpr int kRounds = 4;
    constexpr int kHalf = 48;
    constexpr double kLowHz = 330.0;
    constexpr double kHighHz = 2'870.0;
    double power = 0.0;
    for (const auto& v : x) {
        power += double(std::norm(v));
    }
    const auto limit = float(std::sqrt(power / double(std::max<std::size_t>(1, x.size()))) *
                             std::pow(10.0, limitDb / 20.0));
    const double middle = (kLowHz + kHighHz) / 2.0 / kModemRateHz;
    const double half = (kHighHz - kLowHz) / 2.0 / kModemRateHz + 0.012; // the edge lies outside the carriers
    std::vector<std::complex<float>> taps;
    for (int k = -kHalf; k <= kHalf; ++k) {
        const double sinc = k == 0 ? 2.0 * half : std::sin(2.0 * kPi * half * k) / (kPi * k);
        const double tap = sinc * (0.5 + 0.5 * std::cos(kPi * k / (kHalf + 1)));
        const double angle = 2.0 * kPi * middle * k;
        taps.emplace_back(float(tap * std::cos(angle)), float(tap * std::sin(angle)));
    }
    // Only what is cut off goes through the filter; the signal itself stays as it is.
    std::vector<std::pair<std::ptrdiff_t, std::complex<float>>> cut;
    for (int round = 0; round < kRounds; ++round) {
        cut.clear();
        for (std::size_t i = 0; i < x.size(); ++i) {
            const float height = std::abs(x[i]);
            if (height > limit) {
                cut.emplace_back(std::ptrdiff_t(i), x[i] * (1.0F - limit / height));
            }
        }
        for (const auto& [i, over] : cut) {
            for (int k = -kHalf; k <= kHalf; ++k) {
                const std::ptrdiff_t at = i + k;
                if (at >= 0 && at < std::ptrdiff_t(x.size())) {
                    x[std::size_t(at)] -= over * taps[std::size_t(k + kHalf)];
                }
            }
        }
    }
}

// 12 to 16 kHz: one output sample for every 3/4 input sample, windowed sinc.
std::vector<std::complex<float>> toTxRate(const std::vector<std::complex<float>>& x) {
    constexpr int kUp = 4;
    constexpr int kDown = 3;
    constexpr int kHalf = 32;
    // The signal ends at 2.85 kHz, its image starts at 9.15 kHz.
    constexpr double kCutoff = 0.45; // cycles per input sample
    std::vector<double> kernel(std::size_t(kUp) * 2 * kHalf);
    for (int p = 0; p < kUp; ++p) {
        double sum = 0.0;
        double* row = &kernel[std::size_t(p) * 2 * kHalf];
        for (int k = 0; k < 2 * kHalf; ++k) {
            const double t = double(k - kHalf + 1) - double(p) / kUp;
            const double window = 0.5 + 0.5 * std::cos(kPi * t / (kHalf + 1));
            row[k] = (t == 0.0 ? 2.0 * kCutoff : std::sin(2.0 * kPi * kCutoff * t) / (kPi * t)) * window;
            sum += row[k];
        }
        for (int k = 0; k < 2 * kHalf; ++k) {
            row[k] /= sum;
        }
    }
    std::vector<std::complex<float>> out(x.size() * kUp / kDown);
    for (std::size_t i = 0; i < out.size(); ++i) {
        const auto at = std::ptrdiff_t(i * kDown / kUp);
        const double* row = &kernel[i * kDown % kUp * 2 * kHalf];
        std::complex<double> sum;
        for (int k = 0; k < 2 * kHalf; ++k) {
            const std::ptrdiff_t j = at + k - kHalf + 1;
            if (j >= 0 && j < std::ptrdiff_t(x.size())) {
                sum += row[k] * std::complex<double>(x[std::size_t(j)]);
            }
        }
        out[i] = std::complex<float>(sum);
    }
    return out;
}

} // namespace

double crestLimitDb(int qam) {
    return qam == 4 ? 7.0 : 8.0;
}

int txSegments(const TxFormat& format, std::size_t bytes) {
    return dect2::hamdrmTxSegments(formatOf(format), sentBytes(format, bytes));
}

double txSeconds(const TxFormat& format, const std::string& name, std::size_t bytes, const std::vector<int>& only) {
    const dect2::HamdrmTxFormat f = formatOf(format);
    return kTxLeadS + kTxTailS +
           kFrameS * dect2::hamdrmTxFrames(f, sentBytes(format, bytes), sentName(format, split(name)).size(), only);
}

Transmission transmission(const TxFormat& format, const TxFile& file, const std::vector<int>& only) {
    const dect2::HamdrmTxFormat f = formatOf(format);
    if (file.data.empty() || file.data.size() > kMaxBytes) {
        throw std::invalid_argument("HamDRM: file empty or too large");
    }
    const Name name = split(file.name);
    const bool rs = format.reedSolomon > 0;
    const std::vector<std::uint8_t> body = rs ? dect2::hamdrmRsEncode(file.data, name.extension,
                                                                      dataBytes(format.reedSolomon))
                                              : file.data;
    const std::string sent = sentName(format, name);

    Transmission t;
    t.segments = dect2::hamdrmTxSegments(f, body.size());
    if (t.segments > 32'767) {
        throw std::invalid_argument("HamDRM: file empty or too large");
    }
    t.segmentBytes = dect2::hamdrmTxSegmentBytes(f);
    t.transportId = file.transportId >= 0 ? file.transportId : dect2::hamdrmTxTransportId(sent);
    std::vector<std::complex<float>> modem = dect2::hamdrmTransmission(f, sent, plain(file.callsign, kMaxCall),
                                                                       std::uint16_t(t.transportId), body, only);
    limitCrest(modem, crestLimitDb(format.qam));
    const std::vector<std::complex<float>> signal = toTxRate(modem);
    double peak = 0.0;
    double power = 0.0;
    for (const std::complex<float>& v : signal) {
        peak = std::max(peak, double(std::abs(v)));
        power += double(std::norm(v));
    }
    const double scale = peak > 0.0 ? kTxPeak / peak : 0.0;
    t.crestDb = power > 0.0 ? 10.0 * std::log10(peak * peak * double(signal.size()) / power) : 0.0;
    t.audio.assign(std::size_t(kTxLeadS * kTxRateHz), 0.0F);
    t.audio.reserve(signal.size() + std::size_t((kTxLeadS + kTxTailS) * kTxRateHz));
    for (const std::complex<float>& v : signal) {
        t.audio.push_back(float(double(v.real()) * scale));
    }
    t.audio.resize(t.audio.size() + std::size_t(kTxTailS * kTxRateHz), 0.0F);
    t.seconds = double(t.audio.size()) / kTxRateHz;
    return t;
}

} // namespace styxmtr::dsp::hamdrm
