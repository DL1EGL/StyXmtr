#include "dsp/datalink_frame.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numeric>
#include <utility>

#include "dsp/zipread.h"

namespace styxmtr::dsp::datalink {

namespace {

class Random {
public:
    explicit Random(std::uint32_t seed) : state_(seed) {}
    std::uint32_t operator()() {
        state_ ^= state_ << 13U;
        state_ ^= state_ >> 17U;
        state_ ^= state_ << 5U;
        return state_;
    }

private:
    std::uint32_t state_;
};

// The preamble's was searched for a low autocorrelation: at most 10.3 of 96.
constexpr std::uint32_t kSeedPreamble = 4'024;
constexpr std::uint32_t kSeedMode = 2;
constexpr std::uint32_t kSeedPilots = 3;
constexpr std::uint32_t kSeedShuffle = 4;
constexpr std::uint32_t kSeedScrambler = 5;

cf unit(double degrees) {
    return {float(std::cos(degrees * kPi / 180.0)), float(std::sin(degrees * kPi / 180.0))};
}

CVec psk(int bits) {
    const unsigned count = 1U << unsigned(bits);
    CVec points(count);
    for (unsigned i = 0; i < count; ++i) {
        points[i ^ (i >> 1U)] = unit(360.0 * (i + 0.5) / count); // Gray
    }
    return points;
}

// 4 points inside, 12 outside at 2.85 times the radius.
CVec apsk16() {
    constexpr double kRatio = 2.85;
    constexpr std::array<int, 16> kDegrees = {45, 315, 135, 225, 15, 345, 165, 195,
                                              75, 285, 105, 255, 45, 315, 135, 225};
    const double inner = std::sqrt(16.0 / (4.0 + 12.0 * kRatio * kRatio));
    CVec points;
    for (std::size_t i = 0; i < kDegrees.size(); ++i) {
        points.push_back(unit(kDegrees[i]) * float(i >= 12 ? inner : inner * kRatio));
    }
    return points;
}

CVec randomQpsk(std::uint32_t seed, int count) {
    Random random(seed);
    CVec out;
    for (int i = 0; i < count; ++i) {
        out.push_back(constellation(2)[random() >> 30U]);
    }
    return out;
}

void scramble(Code::Bits& bits) {
    Random random(kSeedScrambler);
    for (std::uint8_t& bit : bits) {
        bit ^= std::uint8_t(random() >> 31U);
    }
}

constexpr char kCallCharacters[] = "\0ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/";

unsigned callNumber(char c) {
    const char upper = c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
    for (unsigned i = 1; i < sizeof(kCallCharacters) - 1; ++i) {
        if (kCallCharacters[i] == upper) {
            return i;
        }
    }
    return 0;
}

void put(std::vector<std::uint8_t>& out, std::uint32_t value, int bytes) {
    for (int i = bytes - 1; i >= 0; --i) {
        out.push_back(std::uint8_t(value >> unsigned(8 * i)));
    }
}

std::uint32_t take(const std::vector<std::uint8_t>& in, std::size_t at, int bytes) {
    std::uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) {
        value = (value << 8U) | in[at + std::size_t(i)];
    }
    return value;
}

// GF(256) with the polynomial 0x11D, 2 generates it.
struct Field {
    std::array<std::uint8_t, 510> power{};
    std::array<std::uint8_t, 256> log{};
    Field() {
        unsigned v = 1;
        for (unsigned i = 0; i < 255; ++i) {
            power[i] = power[i + 255] = std::uint8_t(v);
            log[v] = std::uint8_t(i);
            v = (v << 1U) ^ (v & 0x80U ? 0x11DU : 0U);
        }
    }
    std::uint8_t times(std::uint8_t a, std::uint8_t b) const {
        return a == 0 || b == 0 ? std::uint8_t(0) : power[std::size_t(log[a]) + log[b]];
    }
    std::uint8_t inverse(std::uint8_t a) const { return power[255U - log[a]]; }
    // to[i] += factor * from[i]
    void add(std::uint8_t* to, const std::uint8_t* from, std::size_t count, std::uint8_t factor) const {
        if (factor == 0) {
            return;
        }
        std::array<std::uint8_t, 256> product{};
        for (unsigned v = 0; v < product.size(); ++v) {
            product[v] = times(std::uint8_t(v), factor);
        }
        for (std::size_t i = 0; i < count; ++i) {
            to[i] ^= product[from[i]];
        }
    }
};

const Field& field() {
    static const Field f;
    return f;
}

std::uint8_t spareFactor(int number, int symbol) {
    return field().inverse(std::uint8_t((255 - number) ^ symbol));
}

} // namespace

int BlockFormat::bitsPerSymbol() const {
    constexpr std::array<int, kStages> kBits = {1, 2, 2, 3, 4, 4};
    return kBits[std::size_t(stage)];
}

const Code& BlockFormat::code() const {
    constexpr std::array<Rate, kStages> kRates = {Rate::R1_2, Rate::R1_2, Rate::R3_4,
                                                  Rate::R2_3, Rate::R2_3, Rate::R3_4};
    return Code::get(kRates[std::size_t(stage)], shortBlock);
}

BlockFormat blockFormat(int modeNumber) {
    return {Stage(modeNumber / 2), modeNumber % 2 == 1};
}

const CVec& constellation(int bitsPerSymbol) {
    static const std::array<CVec, 4> all = {CVec{cf(1.0F, 0.0F), cf(-1.0F, 0.0F)}, psk(2), psk(3), apsk16()};
    return all[std::size_t(bitsPerSymbol - 1)];
}

const std::array<cf, kPreamble>& preamble() {
    static const std::array<cf, kPreamble> symbols = [] {
        std::array<cf, kPreamble> out{};
        const CVec random = randomQpsk(kSeedPreamble, kPreamble);
        std::copy(random.begin(), random.end(), out.begin());
        return out;
    }();
    return symbols;
}

std::array<cf, kModeSymbols> modeSymbols(int modeNumber) {
    Random random(kSeedMode);
    std::array<cf, kModeSymbols> out{};
    for (unsigned i = 0; i < out.size(); ++i) {
        const bool walsh = std::popcount(unsigned(modeNumber) & i) % 2 == 1;
        out[i] = walsh != (random() >> 31U == 1U) ? cf(-1.0F, 0.0F) : cf(1.0F, 0.0F);
    }
    return out;
}

const CVec& pilots() {
    static const CVec symbols = randomQpsk(kSeedPilots, 16'200 / kDataRun * kPilotRun);
    return symbols;
}

const std::vector<std::uint16_t>& shuffle(int bits) {
    const auto make = [](int count) {
        std::vector<std::uint16_t> out(static_cast<std::size_t>(count));
        std::iota(out.begin(), out.end(), std::uint16_t(0));
        Random random(kSeedShuffle);
        for (std::uint32_t i = std::uint32_t(count) - 1; i > 0; --i) {
            std::swap(out[i], out[random() % (i + 1)]);
        }
        return out;
    };
    static const std::vector<std::uint16_t> longBlock = make(16'200);
    static const std::vector<std::uint16_t> shortBlock = make(3'240);
    return bits == 3'240 ? shortBlock : longBlock;
}

CVec blockSymbols(const BlockFormat& format, const std::vector<std::uint8_t>& payload) {
    Code::Bits data(std::size_t(format.code().k()), 0);
    for (std::size_t i = 0; i < payload.size() * 8; ++i) {
        data[i] = std::uint8_t((payload[i / 8] >> (7U - i % 8U)) & 1U);
    }
    scramble(data);
    return codedSymbols(format, data);
}

CVec codedSymbols(const BlockFormat& format, const Code::Bits& scrambledData) {
    const Code::Bits word = format.code().encode(scrambledData);
    const std::vector<std::uint16_t>& place = shuffle(format.code().n());
    Code::Bits sent(word.size());
    for (std::size_t i = 0; i < word.size(); ++i) {
        sent[place[i]] = word[i];
    }
    CVec out(preamble().begin(), preamble().end());
    const std::array<cf, kModeSymbols> mode = modeSymbols(format.modeNumber());
    out.insert(out.end(), mode.begin(), mode.end());
    const CVec& points = constellation(format.bitsPerSymbol());
    std::size_t bit = 0;
    std::ptrdiff_t pilot = 0;
    for (int i = 0; i < format.dataSymbols(); ++i) {
        unsigned value = 0;
        for (int b = 0; b < format.bitsPerSymbol(); ++b) {
            value = (value << 1U) | sent[bit++];
        }
        out.push_back(points[value]);
        if ((i + 1) % kDataRun == 0) {
            out.insert(out.end(), pilots().begin() + pilot, pilots().begin() + pilot + kPilotRun);
            pilot += kPilotRun;
        }
    }
    return out;
}

std::vector<std::uint8_t> payloadOf(const BlockFormat& format, const Code::Bits& scrambledData) {
    Code::Bits data = scrambledData;
    scramble(data);
    std::vector<std::uint8_t> payload(std::size_t(format.payloadBytes()), 0);
    for (std::size_t i = 0; i < payload.size() * 8; ++i) {
        payload[i / 8] = std::uint8_t(payload[i / 8] | (data[i] << (7U - i % 8U)));
    }
    return payload;
}

double pulse(double t) {
    constexpr double a = kRollOff;
    if (std::abs(t) < 1e-9) {
        return 1.0 - a + 4.0 * a / kPi;
    }
    if (std::abs(std::abs(4.0 * a * t) - 1.0) < 1e-9) {
        return a / std::sqrt(2.0) *
               ((1.0 + 2.0 / kPi) * std::sin(kPi / 4.0 / a) + (1.0 - 2.0 / kPi) * std::cos(kPi / 4.0 / a));
    }
    return (std::sin(kPi * t * (1.0 - a)) + 4.0 * a * t * std::cos(kPi * t * (1.0 + a))) /
           (kPi * t * (1.0 - 16.0 * a * a * t * t));
}

std::vector<std::uint8_t> writePiece(const BlockFormat& format, const Piece& piece) {
    std::vector<std::uint8_t> out;
    put(out, piece.spare ? kSpareFormat : kFormat, 1);
    put(out, piece.id, 4);
    put(out, std::uint32_t(piece.total), 3);
    put(out, std::uint32_t(piece.from), 3);
    put(out, std::uint32_t(piece.bytes.size()), 2);
    for (std::size_t i = 0; i < kCallMax; i += 4) {
        std::uint32_t four = 0;
        for (std::size_t c = i; c < i + 4; ++c) {
            four = (four << 6U) | (c < piece.callsign.size() ? callNumber(piece.callsign[c]) : 0U);
        }
        put(out, four, 3);
    }
    out.insert(out.end(), piece.bytes.begin(), piece.bytes.end());
    out.resize(std::size_t(format.payloadBytes() - kBlockCrc), 0);
    put(out, zipread::crc32(out), kBlockCrc);
    return out;
}

bool readPiece(const std::vector<std::uint8_t>& payload, Piece& piece) {
    if (payload.size() < std::size_t(kBlockHeader + kBlockCrc) ||
        (payload[0] != kFormat && payload[0] != kSpareFormat)) {
        return false;
    }
    const std::size_t end = payload.size() - std::size_t(kBlockCrc);
    if (zipread::crc32({payload.begin(), payload.begin() + std::ptrdiff_t(end)}) != take(payload, end, kBlockCrc)) {
        return false;
    }
    piece.id = take(payload, 1, 4);
    piece.total = int(take(payload, 5, 3));
    piece.from = int(take(payload, 8, 3));
    const int bytes = int(take(payload, 11, 2));
    piece.spare = payload[0] == kSpareFormat;
    if (bytes < 1 || bytes > int(end) - kBlockHeader || piece.total < 1 ||
        std::size_t(piece.total) > kMaxFileBytes + 256) {
        return false;
    }
    if (piece.spare ? symbolCount(piece.total, bytes) + piece.from >= kSpareSum : piece.from + bytes > piece.total) {
        return false;
    }
    piece.callsign.clear();
    for (std::size_t i = 0; i < kCallMax; ++i) {
        const unsigned number = (take(payload, 13 + i / 4 * 3, 3) >> unsigned(18 - 6 * (i % 4))) & 63U;
        if (number == 0) {
            break;
        }
        if (number < sizeof(kCallCharacters) - 1) {
            piece.callsign += kCallCharacters[number];
        }
    }
    const auto first = payload.begin() + kBlockHeader;
    piece.bytes.assign(first, first + bytes);
    return true;
}

std::vector<std::uint8_t> spareBytes(const std::vector<std::uint8_t>& transfer, int bytes, int number) {
    std::vector<std::uint8_t> out(std::size_t(bytes), 0);
    for (std::size_t at = 0, i = 0; at < transfer.size(); at += out.size(), ++i) {
        field().add(out.data(), &transfer[at], std::min(out.size(), transfer.size() - at), spareFactor(number, int(i)));
    }
    return out;
}

void fillFromSpares(std::vector<std::uint8_t>& transfer, const std::vector<int>& lost,
                    const std::vector<const Spare*>& spares) {
    const std::size_t n = lost.size();
    const std::size_t bytes = spares.front()->bytes.size();
    // Each spare block without what is known is a sum of the lost symbols alone.
    std::vector<std::vector<std::uint8_t>> sums;
    std::vector<std::vector<std::uint8_t>> factors;
    for (std::size_t row = 0; row < n; ++row) {
        const Spare& spare = *spares[row];
        sums.push_back(spare.bytes);
        for (std::size_t at = 0, i = 0; at < transfer.size(); at += bytes, ++i) {
            if (!std::binary_search(lost.begin(), lost.end(), int(i))) {
                field().add(sums[row].data(), &transfer[at], std::min(bytes, transfer.size() - at),
                            spareFactor(spare.number, int(i)));
            }
        }
        factors.emplace_back();
        for (const int symbol : lost) {
            factors[row].push_back(spareFactor(spare.number, symbol));
        }
    }
    // Gauss-Jordan. Every square part of such a matrix can be solved, so none of the
    // numbers to divide by is 0, in whatever order.
    for (std::size_t i = 0; i < n; ++i) {
        const std::uint8_t scale = field().inverse(factors[i][i]);
        for (std::uint8_t& v : factors[i]) {
            v = field().times(v, scale);
        }
        for (std::uint8_t& v : sums[i]) {
            v = field().times(v, scale);
        }
        for (std::size_t row = 0; row < n; ++row) {
            if (row != i) {
                const std::uint8_t factor = factors[row][i];
                field().add(factors[row].data(), factors[i].data(), n, factor);
                field().add(sums[row].data(), sums[i].data(), bytes, factor);
            }
        }
    }
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t at = std::size_t(lost[i]) * bytes;
        std::copy_n(sums[i].begin(), std::min(bytes, transfer.size() - at), transfer.begin() + std::ptrdiff_t(at));
    }
}

} // namespace styxmtr::dsp::datalink
