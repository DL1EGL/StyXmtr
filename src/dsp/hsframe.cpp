#include "dsp/hsframe.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <set>

namespace styxmtr::dsp::hsframe {

namespace {

// The APSK8 point layout from liquid-dsp: symbol value -> point.
constexpr std::array<int, 8> kApsk8Map = {0, 2, 4, 3, 1, 7, 5, 6};

// HSModem's scrambler table: four identical blocks of 100 bytes.
constexpr std::array<std::uint8_t, 100> kScrambleBlock = {
    130, 239, 223, 19,  146, 254, 12,  86,  106, 68,  77,  213, 243, 216, 102, 227, 108, 113, 229, 89,
    26,  64,  138, 216, 225, 121, 194, 137, 152, 64,  51,  175, 68,  200, 37,  104, 247, 68,  193, 50,
    19,  14,  196, 81,  4,   236, 191, 249, 83,  25,  161, 171, 167, 29,  33,  139, 7,   152, 230, 144,
    125, 206, 34,  236, 112, 78,  219, 34,  181, 161, 7,   45,  198, 235, 62,  115, 194, 100, 209, 95,
    186, 161, 53,  10,  110, 246, 122, 246, 207, 194, 178, 63,  232, 93,  158, 234, 231, 73,  214, 64,
};

constexpr std::array<int, 7> kErasureSteps = {6, 10, 14, 18, 22, 26, 30};

std::uint8_t scramble(int i) {
    return kScrambleBlock[std::size_t(i % 100)];
}

struct Gf {
    std::array<int, 512> exp{};
    std::array<int, 256> log{};
    Gf() {
        int x = 1;
        for (int i = 0; i < 255; ++i) {
            exp[std::size_t(i)] = x;
            log[std::size_t(x)] = i;
            x <<= 1;
            if ((x & 0x100) != 0) {
                x ^= 0x187;
            }
        }
        for (int i = 255; i < 510; ++i) {
            exp[std::size_t(i)] = exp[std::size_t(i - 255)];
        }
    }
};

const Gf& gf() {
    static const Gf g;
    return g;
}

int mul(int a, int b) {
    if (a == 0 || b == 0) {
        return 0;
    }
    return gf().exp[std::size_t(gf().log[std::size_t(a)] + gf().log[std::size_t(b)])];
}

int powA(int e) {
    return gf().exp[std::size_t(((e % 255) + 255) % 255)];
}

int inv(int a) {
    return gf().exp[std::size_t(255 - gf().log[std::size_t(a)])];
}

int evalLow(const std::vector<int>& poly, int x) {
    int acc = 0;
    for (auto it = poly.rbegin(); it != poly.rend(); ++it) {
        acc = mul(acc, x) ^ *it;
    }
    return acc;
}

std::vector<int> syndromes(const std::vector<int>& w) {
    std::vector<int> out(kRsRoots, 0);
    for (int r = 0; r < kRsRoots; ++r) {
        int acc = 0;
        for (int i = 0; i < kRsN; ++i) {
            const int v = w[std::size_t(i)];
            if (v != 0) {
                const int e = ((kRsFirstRoot + r) * (kRsN - 1 - i)) % 255;
                acc ^= gf().exp[std::size_t((gf().log[std::size_t(v)] + e) % 255)];
            }
        }
        out[std::size_t(r)] = acc;
    }
    return out;
}

// Berlekamp-Massey with given erasures (Blahut).
std::pair<std::vector<int>, int> locator(const std::vector<int>& synd, const std::vector<int>& erasurePowers) {
    std::vector<int> lam = {1};
    for (int power : erasurePowers) {
        const int x = powA(power);
        std::vector<int> next = lam;
        next.push_back(0);
        for (std::size_t i = 0; i < lam.size(); ++i) {
            next[i + 1] ^= mul(lam[i], x);
        }
        lam = next;
    }
    std::vector<int> prev = lam;
    const int e = int(erasurePowers.size());
    int order = e;
    for (int r = e; r < kRsRoots; ++r) {
        int delta = 0;
        for (int i = 0; i <= std::min(order, int(lam.size()) - 1); ++i) {
            delta ^= mul(lam[std::size_t(i)], synd[std::size_t(r - i)]);
        }
        std::vector<int> shifted = {0};
        shifted.insert(shifted.end(), prev.begin(), prev.end());
        if (delta == 0) {
            prev = shifted;
            continue;
        }
        std::vector<int> next = lam;
        if (shifted.size() > lam.size()) {
            next.resize(shifted.size(), 0);
        }
        for (std::size_t i = 0; i < shifted.size(); ++i) {
            next[i] ^= mul(delta, shifted[i]);
        }
        if (2 * order <= r + e) {
            const int invDelta = inv(delta);
            prev.clear();
            for (int c : lam) {
                prev.push_back(mul(invDelta, c));
            }
            order = r + 1 + e - order;
        } else {
            prev = shifted;
        }
        lam = next;
    }
    while (lam.size() > 1 && lam.back() == 0) {
        lam.pop_back();
    }
    return {lam, order};
}

// Chien search: positions j with Lambda(alpha^-j) = 0.
std::vector<int> roots(const std::vector<int>& lam) {
    std::vector<int> out;
    for (int j = 0; j < kRsN; ++j) {
        int acc = 0;
        for (std::size_t k = 0; k < lam.size(); ++k) {
            if (lam[k] != 0) {
                const int e = ((-(j * int(k))) % 255 + 255) % 255;
                acc ^= gf().exp[std::size_t((gf().log[std::size_t(lam[k])] + e) % 255)];
            }
        }
        if (acc == 0) {
            out.push_back(j);
        }
    }
    return out;
}

std::optional<std::vector<int>> errorValues(const std::vector<int>& synd, const std::vector<int>& lam,
                                            const std::vector<int>& places) {
    std::vector<int> omega(kRsRoots, 0);
    for (int i = 0; i < kRsRoots; ++i) {
        for (int k = 0; k < std::min(int(lam.size()), kRsRoots - i); ++k) {
            omega[std::size_t(i + k)] ^= mul(synd[std::size_t(i)], lam[std::size_t(k)]);
        }
    }
    std::vector<int> values;
    for (int j : places) {
        int den = 0;
        for (std::size_t k = 1; k < lam.size(); k += 2) {
            den ^= mul(lam[k], powA(-j * int(k - 1)));
        }
        if (den == 0) {
            return std::nullopt;
        }
        const int num = evalLow(omega, powA(-j));
        values.push_back(mul(mul(num, inv(den)), powA(j * (1 - kRsFirstRoot))));
    }
    return values;
}

// For each byte of the frame, the smallest distance of its symbols to the decision boundary.
std::vector<double> reliability(const std::vector<double>& margins) {
    std::vector<double> out(kFrameBytes);
    for (int b = 0; b < kFrameBytes; ++b) {
        const int start = (8 * b) / 3;
        const int end = (8 * b + 7) / 3;
        double best = std::numeric_limits<double>::infinity();
        for (int c = 0; c < 4; ++c) {
            const int idx = start + c;
            if (idx <= end) {
                best = std::min(best, margins[std::size_t(std::min(idx, kFrameSymbols - 1))]);
            }
        }
        out[std::size_t(b)] = best;
    }
    return out;
}

} // namespace

bool isFileType(int type) {
    return type == kTypeImage || type == kTypeText || type == kTypeHtml || type == kTypeBinary;
}

const std::array<cf, 8>& points() {
    static const std::array<cf, 8> p = [] {
        std::array<cf, 8> out{};
        out[0] = cf(0.0f, 0.0f);
        for (int i = 0; i < 7; ++i) {
            // RING_RADIUS * np.exp(1j * i * 2 * pi / 7), then complex64; the
            // "/ 7" is a complex division in numpy, i.e. via the reciprocal.
            const double angle = ((double(i) * 2.0) * kPi) * (1.0 / 7.0);
            const cd v = kRingRadius * cd(std::cos(angle), std::sin(angle));
            out[std::size_t(i + 1)] = cf(static_cast<float>(v.real()), static_cast<float>(v.imag()));
        }
        return out;
    }();
    return p;
}

const std::vector<std::uint8_t>& headerPoints() {
    static const std::vector<std::uint8_t> h = [] {
        const std::array<std::uint8_t, 3> header = {0x53, 0xE1, 0xA6};
        std::vector<int> bits;
        for (std::uint8_t byte : header) {
            for (int b = 7; b >= 0; --b) {
                bits.push_back((byte >> b) & 1);
            }
        }
        std::vector<std::uint8_t> out;
        for (std::size_t i = 0; i < bits.size(); i += 3) {
            out.push_back(std::uint8_t(kApsk8Map[std::size_t(bits[i] * 4 + bits[i + 1] * 2 + bits[i + 2])]));
        }
        return out;
    }();
    return h;
}

std::uint16_t crc16(const Bytes& data) {
    unsigned reg = 0xFFFF;
    for (std::uint8_t byte : data) {
        reg ^= byte;
        for (int i = 0; i < 8; ++i) {
            reg = (reg & 1) != 0 ? (reg >> 1) ^ 0x8408 : reg >> 1;
        }
    }
    return std::uint16_t(reg);
}

std::pair<std::optional<Bytes>, int> rsDecode(const Bytes& word, const std::vector<int>& erasures) {
    std::vector<int> w(word.begin(), word.end());
    const std::vector<int> synd = syndromes(w);
    if (std::all_of(synd.begin(), synd.end(), [](int v) { return v == 0; })) {
        return {word, 0};
    }
    const std::set<int> unique(erasures.begin(), erasures.end());
    const std::vector<int> erased(unique.begin(), unique.end());
    if (int(erased.size()) > kRsRoots) {
        return {std::nullopt, -1};
    }
    std::vector<int> powers;
    for (int p : erased) {
        powers.push_back(kRsN - 1 - p);
    }
    const auto [lam, order] = locator(synd, powers);
    const int degree = int(lam.size()) - 1;
    if (degree != order || 2 * order - int(erased.size()) > kRsRoots) {
        return {std::nullopt, -1};
    }
    const std::vector<int> places = roots(lam);
    if (int(places.size()) != degree) {
        return {std::nullopt, -1};
    }
    const auto values = errorValues(synd, lam, places);
    if (!values) {
        return {std::nullopt, -1};
    }
    std::vector<int> out = w;
    for (std::size_t i = 0; i < places.size(); ++i) {
        out[std::size_t(kRsN - 1 - places[i])] ^= (*values)[i];
    }
    const std::vector<int> again = syndromes(out);
    if (std::any_of(again.begin(), again.end(), [](int v) { return v != 0; })) {
        return {std::nullopt, -1};
    }
    return {Bytes(out.begin(), out.end()), degree};
}

Bytes pointsToBytes(const std::vector<std::uint8_t>& pts) {
    std::array<int, 8> pointToSymbol{};
    for (int symbol = 0; symbol < 8; ++symbol) {
        pointToSymbol[std::size_t(kApsk8Map[std::size_t(symbol)])] = symbol;
    }
    std::vector<std::uint8_t> bits;
    for (std::uint8_t p : pts) {
        const int s = pointToSymbol[std::size_t(p)];
        bits.push_back(std::uint8_t((s >> 2) & 1));
        bits.push_back(std::uint8_t((s >> 1) & 1));
        bits.push_back(std::uint8_t(s & 1));
    }
    Bytes out((bits.size() + 7) / 8, 0);
    for (std::size_t i = 0; i < bits.size(); ++i) {
        if (bits[i] != 0) {
            out[i / 8] |= std::uint8_t(0x80 >> (i % 8));
        }
    }
    return out;
}

std::vector<std::uint8_t> rotate(const std::vector<std::uint8_t>& pts, int steps) {
    std::vector<std::uint8_t> out(pts.size());
    for (std::size_t i = 0; i < pts.size(); ++i) {
        const int p = pts[i];
        out[i] = p == 0 ? 0 : std::uint8_t((((p - 1 + steps) % 7) + 7) % 7 + 1);
    }
    return out;
}

std::optional<Frame> decodeFrame(const std::vector<std::uint8_t>& pts, const std::vector<double>* margins) {
    const Bytes raw = pointsToBytes(pts);
    Bytes word(kRsN);
    for (int i = 0; i < kRsN; ++i) {
        word[std::size_t(i)] = raw[std::size_t(i + 3)] ^ scramble(i);
    }
    std::vector<std::vector<int>> tries = {{}};
    if (margins != nullptr) {
        const std::vector<double> rel = reliability(*margins);
        std::vector<int> order(kRsN);
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(),
                         [&](int a, int b) { return rel[std::size_t(a + 3)] < rel[std::size_t(b + 3)]; });
        for (int n : kErasureSteps) {
            std::vector<int> erased(order.begin(), order.begin() + n);
            std::sort(erased.begin(), erased.end());
            tries.push_back(erased);
        }
    }
    for (const std::vector<int>& erased : tries) {
        const auto [fixed, corrected] = rsDecode(word, erased);
        if (!fixed) {
            continue;
        }
        const Bytes block(fixed->begin(), fixed->begin() + kRsK);
        const Bytes span(block.begin(), block.begin() + kCrcSpan);
        if (crc16(span) != ((block[kCrcSpan] << 8) | block[kCrcSpan + 1])) {
            continue;
        }
        const int status = block[1];
        Frame frame;
        frame.counter = ((status >> 6) << 8) | block[0];
        frame.frameType = status & 0x0F;
        frame.position = (status >> 4) & 3;
        frame.payload.assign(block.begin() + 2, block.begin() + kCrcSpan);
        frame.corrected = corrected;
        frame.erasures = int(erased.size());
        return frame;
    }
    return std::nullopt;
}

} // namespace styxmtr::dsp::hsframe
