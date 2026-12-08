#include "dsp/beacontext.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

#include "dsp/npy.h"

namespace styxmtr::dsp {

namespace beacontext {

namespace {

// x % m like Python (result has the sign of m).
using npy::pyMod;

int parity(int x) {
    int p = 0;
    while (x != 0) {
        p ^= x & 1;
        x >>= 1;
    }
    return p;
}

// -- Convolutional code K=7, 171/133 (G2 inverted) ------------------------------------

struct Trellis {
    std::array<int, 64> pred0{};
    std::array<int, 64> pred1{};
    std::array<std::array<double, 2>, 64> out0{};
    std::array<std::array<double, 2>, 64> out1{};
    Trellis() {
        for (int ns = 0; ns < 64; ++ns) {
            pred0[std::size_t(ns)] = (ns & 31) << 1;
            pred1[std::size_t(ns)] = pred0[std::size_t(ns)] | 1;
            const int input = ns >> 5;
            for (int which = 0; which < 2; ++which) {
                const int pred = which == 0 ? pred0[std::size_t(ns)] : pred1[std::size_t(ns)];
                const int r = (input << 6) | pred;
                auto& out = which == 0 ? out0[std::size_t(ns)] : out1[std::size_t(ns)];
                out[0] = parity(r & 0171) * 2.0 - 1.0;
                out[1] = (parity(r & 0133) ^ 1) * 2.0 - 1.0;
            }
        }
    }
};

const Trellis& trellis() {
    static const Trellis t;
    return t;
}

// -- Reed-Solomon (160,128) over GF(256), CCSDS polynomial, conventional basis -------

constexpr int kGfPoly = 0x187;
constexpr int kRootStep = 11;
constexpr int kFirstRoot = 112;
constexpr int kParity = kRsN - kRsK;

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
                x ^= kGfPoly;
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

int mod255(int e) {
    return ((e % 255) + 255) % 255;
}

int mul(int a, int b) {
    if (a == 0 || b == 0) {
        return 0;
    }
    return gf().exp[std::size_t((gf().log[std::size_t(a)] + gf().log[std::size_t(b)]) % 255)];
}

int powAlpha(int e) {
    return gf().exp[std::size_t(mod255(e))];
}

int inv(int a) {
    return gf().exp[std::size_t((255 - gf().log[std::size_t(a)]) % 255)];
}

int polyEval(const std::vector<int>& poly, int x) {
    int y = 0;
    for (int c : poly) {
        y = mul(y, x) ^ c;
    }
    return y;
}

std::vector<int> syndromes(const std::vector<int>& r) {
    std::vector<int> out(kParity);
    for (int i = 0; i < kParity; ++i) {
        out[std::size_t(i)] = polyEval(r, powAlpha(kRootStep * (kFirstRoot + i)));
    }
    return out;
}

std::vector<int> berlekampMassey(const std::vector<int>& synd) {
    std::vector<int> lam(kParity + 1, 0);
    std::vector<int> b(kParity + 1, 0);
    lam[0] = 1;
    b[0] = 1;
    int ell = 0;
    int m = 1;
    int last = 1;
    for (int k = 0; k < kParity; ++k) {
        int d = synd[std::size_t(k)];
        for (int i = 1; i <= ell; ++i) {
            d ^= mul(lam[std::size_t(i)], synd[std::size_t(k - i)]);
        }
        if (d == 0) {
            ++m;
            continue;
        }
        const int coef = mul(d, inv(last));
        const std::vector<int> old = lam;
        for (int i = m; i <= kParity; ++i) {
            lam[std::size_t(i)] ^= mul(coef, b[std::size_t(i - m)]);
        }
        if (2 * ell <= k) {
            ell = k + 1 - ell;
            b = old;
            last = d;
            m = 1;
        } else {
            ++m;
        }
    }
    lam.resize(std::size_t(ell + 1));
    return lam;
}

std::vector<int> chien(const std::vector<int>& lam, int n) {
    std::vector<int> places;
    for (int e = 0; e < n; ++e) {
        const int xInv = powAlpha(-kRootStep * e);
        int v = 0;
        for (auto it = lam.rbegin(); it != lam.rend(); ++it) {
            v = mul(v, xInv) ^ *it;
        }
        if (v == 0) {
            places.push_back(e);
        }
    }
    return places;
}

std::optional<int> forney(const std::vector<int>& lam, const std::vector<int>& synd, int e) {
    const int ell = int(lam.size()) - 1;
    std::vector<int> omega(kParity, 0);
    for (int i = 0; i < kParity; ++i) {
        for (int j = 0; j <= std::min(i, ell); ++j) {
            omega[std::size_t(i)] ^= mul(lam[std::size_t(j)], synd[std::size_t(i - j)]);
        }
    }
    const int xInv = powAlpha(-kRootStep * e);
    int om = 0;
    for (auto it = omega.rbegin(); it != omega.rend(); ++it) {
        om = mul(om, xInv) ^ *it;
    }
    int der = 0;
    for (std::size_t i = 1; i < lam.size(); i += 2) {
        der ^= mul(lam[i], powAlpha(-kRootStep * e * int(i - 1)));
    }
    if (der == 0) {
        return std::nullopt;
    }
    return mul(mul(om, inv(der)), powAlpha(kRootStep * e * (1 - kFirstRoot)));
}

std::vector<std::uint8_t> packBits(const std::vector<std::uint8_t>& bits) {
    std::vector<std::uint8_t> out((bits.size() + 7) / 8, 0);
    for (std::size_t i = 0; i < bits.size(); ++i) {
        if (bits[i] != 0) {
            out[i / 8] |= std::uint8_t(0x80 >> (i % 8));
        }
    }
    return out;
}

const std::vector<std::uint8_t>& pn() {
    static const std::vector<std::uint8_t> s = pnSequence(kFecCodedBytes * 8);
    return s;
}

const std::vector<double>& syncFec() {
    static const std::vector<double> s = [] {
        std::vector<double> out;
        for (std::uint8_t b : fecSyncVector()) {
            out.push_back(double(b) * 2.0 - 1.0);
        }
        return out;
    }();
    return s;
}

const std::vector<double>& syncUncoded() {
    static const std::vector<double> s = [] {
        std::vector<double> out;
        for (int i = 0; i < kSyncBits; ++i) {
            out.push_back(double((kSyncUncoded >> (kSyncBits - 1 - i)) & 1U) * 2.0 - 1.0);
        }
        return out;
    }();
    return s;
}

// Position in the frame for each channel symbol of the convolutional encoder.
const std::vector<int>& interleave() {
    static const std::vector<int> idx = [] {
        std::vector<int> out((kFecCodedBytes * 8 + kFecTail) * 2);
        for (int j = 0; j < int(out.size()); ++j) {
            out[std::size_t(j)] = (j % kFecCols) * kFecRows + 1 + j / kFecCols;
        }
        return out;
    }();
    return idx;
}

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// np.interp on the axis 0, 1, 2, ... (the cumulative sum): edge values outside,
// on a sample point its value, linear in between.
double interpGrid(double t, const std::vector<double>& fp) {
    const std::size_t len = fp.size();
    if (t < 0.0) {
        return fp.front();
    }
    if (t >= double(len - 1)) {
        return fp.back();
    }
    const auto j = static_cast<std::size_t>(std::floor(t));
    if (double(j) == t) {
        return fp[j];
    }
    const double slope = (fp[j + 1] - fp[j]) / 1.0;
    return slope * (t - double(j)) + fp[j];
}

double power2(const cd& z) {
    const double a = std::hypot(z.real(), z.imag());
    return a * a;
}

} // namespace

std::uint16_t crc16CcittFalse(const std::vector<std::uint8_t>& data) {
    unsigned crc = 0xFFFF;
    for (std::uint8_t byte : data) {
        crc ^= unsigned(byte) << 8;
        for (int i = 0; i < 8; ++i) {
            crc = (crc & 0x8000) != 0 ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
        }
    }
    return std::uint16_t(crc);
}

std::vector<std::uint8_t> pnSequence(int nbits) {
    std::vector<std::uint8_t> s(std::size_t(std::max(nbits, 8)), 1);
    for (int i = 8; i < nbits; ++i) {
        s[std::size_t(i)] = s[std::size_t(i - 1)] ^ s[std::size_t(i - 3)] ^ s[std::size_t(i - 5)] ^
                            s[std::size_t(i - 8)];
    }
    s.resize(std::size_t(nbits));
    return s;
}

std::vector<std::uint8_t> fecSyncVector() {
    std::vector<std::uint8_t> s(kFecCols, 1);
    for (int i = 7; i < kFecCols; ++i) {
        s[std::size_t(i)] = s[std::size_t(i - 7)] ^ s[std::size_t(i - 4)];
    }
    return s;
}

std::vector<std::uint8_t> viterbiDecode(const std::vector<double>& soft, int nbits) {
    const Trellis& t = trellis();
    std::array<double, 64> metric{};
    metric.fill(-1e18);
    metric[0] = 0.0;
    std::vector<std::array<bool, 64>> choice(static_cast<std::size_t>(nbits));
    for (int k = 0; k < nbits; ++k) {
        const double a = soft[std::size_t(2 * k)];
        const double b = soft[std::size_t(2 * k + 1)];
        std::array<double, 64> next{};
        for (int ns = 0; ns < 64; ++ns) {
            const auto s = std::size_t(ns);
            const double m0 = metric[std::size_t(t.pred0[s])] + t.out0[s][0] * a + t.out0[s][1] * b;
            const double m1 = metric[std::size_t(t.pred1[s])] + t.out1[s][0] * a + t.out1[s][1] * b;
            const bool take1 = m1 > m0;
            choice[std::size_t(k)][s] = take1;
            next[s] = take1 ? m1 : m0;
        }
        const double best = *std::max_element(next.begin(), next.end());
        for (double& m : next) {
            m -= best;
        }
        metric = next;
    }
    int st = int(std::max_element(metric.begin(), metric.end()) - metric.begin());
    std::vector<std::uint8_t> out(std::size_t(nbits), 0);
    for (int k = nbits - 1; k >= 0; --k) {
        out[std::size_t(k)] = std::uint8_t(st >> 5);
        st = choice[std::size_t(k)][std::size_t(st)] ? t.pred1[std::size_t(st)] : t.pred0[std::size_t(st)];
    }
    return out;
}

std::pair<std::optional<std::vector<std::uint8_t>>, int> rsDecode(const std::vector<std::uint8_t>& word) {
    std::vector<int> r(word.begin(), word.end());
    const int n = int(r.size());
    const std::vector<int> synd = syndromes(r);
    if (std::all_of(synd.begin(), synd.end(), [](int v) { return v == 0; })) {
        return {std::vector<std::uint8_t>(word.begin(), word.begin() + kRsK), 0};
    }
    const std::vector<int> lam = berlekampMassey(synd);
    const int ell = int(lam.size()) - 1;
    if (ell == 0 || ell > kParity / 2) {
        return {std::nullopt, -1};
    }
    const std::vector<int> places = chien(lam, n);
    if (int(places.size()) != ell) {
        return {std::nullopt, -1};
    }
    for (int e : places) {
        const std::optional<int> y = forney(lam, synd, e);
        if (!y) {
            return {std::nullopt, -1};
        }
        r[std::size_t(n - 1 - e)] ^= *y;
    }
    const std::vector<int> again = syndromes(r);
    if (std::any_of(again.begin(), again.end(), [](int v) { return v != 0; })) {
        return {std::nullopt, -1};
    }
    std::vector<std::uint8_t> data(static_cast<std::size_t>(kRsK));
    for (int i = 0; i < kRsK; ++i) {
        data[std::size_t(i)] = std::uint8_t(r[std::size_t(i)]);
    }
    return {data, int(places.size())};
}

std::pair<std::optional<std::vector<std::uint8_t>>, int> decodeFecFrame(const std::vector<double>& soft) {
    const std::vector<int>& idx = interleave();
    std::vector<double> sym(idx.size());
    for (std::size_t i = 0; i < idx.size(); ++i) {
        sym[i] = soft[std::size_t(idx[i])];
    }
    std::vector<std::uint8_t> bits = viterbiDecode(sym, kFecCodedBytes * 8 + kFecTail);
    bits.resize(std::size_t(kFecCodedBytes * 8));
    for (std::size_t i = 0; i < bits.size(); ++i) {
        bits[i] ^= pn()[i];
    }
    const std::vector<std::uint8_t> folge = packBits(bits);
    std::vector<std::uint8_t> even;
    std::vector<std::uint8_t> odd;
    for (std::size_t i = 0; i < folge.size(); ++i) {
        (i % 2 == 0 ? even : odd).push_back(folge[i]);
    }
    const auto [a, okA] = rsDecode(even);
    const auto [b, okB] = rsDecode(odd);
    if (!a || !b) {
        return {std::nullopt, -1};
    }
    std::vector<std::uint8_t> data;
    for (int i = 0; i < kRsK; ++i) {
        data.push_back((*a)[std::size_t(i)]);
        data.push_back((*b)[std::size_t(i)]);
    }
    return {data, okA + okB};
}

std::vector<std::string> textLines(const std::vector<std::uint8_t>& data) {
    std::string chars;
    for (std::uint8_t byte : data) {
        const int c = byte & 0x7F;
        chars.push_back(c >= 32 && c < 127 ? char(c) : ' ');
    }
    std::vector<std::string> lines;
    for (std::size_t i = 0; i < chars.size(); i += kLineChars) {
        std::string line = chars.substr(i, kLineChars);
        while (!line.empty() && line.back() == ' ') {
            line.pop_back();
        }
        lines.push_back(line);
    }
    return lines;
}

} // namespace beacontext

using namespace beacontext;

BeaconTextDecoder::BeaconTextDecoder(double rateHz)
    : rate_(rateHz), samplesPerBit_(rateHz / kBitRateHz),
      lag_(std::size_t(std::max(1L, pyRound(kOffsetLagS * rateHz)))) {
    reset();
}

void BeaconTextDecoder::reset() {
    x_.clear();
    t_.reset();
    timing_ = false;
    lastSym_.reset();
    offsetAvg_ = cd(0.0, 0.0);
    offsetPow_ = 0.0;
    phase_ = 0.0;
    tail_.clear();
    offsetHz_ = 0.0;
    soft_.clear();
    softBase_ = 0;
    scanUnc_ = 0;
    scanFec_ = 0;
    pendingUnc_.clear();
    pendingFec_.clear();
    lastFecStart_ = -1'000'000'000;
}

// First minus second chip half per bit, read at fractional positions via the cumulative sum.
CDVec BeaconTextDecoder::symbols(const std::vector<double>& starts, const CDVec& csum) const {
    static thread_local std::vector<double> re;
    static thread_local std::vector<double> im;
    re.resize(csum.size());
    im.resize(csum.size());
    for (std::size_t i = 0; i < csum.size(); ++i) {
        re[i] = csum[i].real();
        im[i] = csum[i].imag();
    }
    const double half = samplesPerBit_ / 2.0;
    CDVec out(starts.size());
    for (std::size_t k = 0; k < starts.size(); ++k) {
        const double t = starts[k];
        const cd a(interpGrid(t, re), interpGrid(t, im));
        const cd b(interpGrid(t + half, re), interpGrid(t + half, im));
        const cd c(interpGrid(t + 2.0 * half, re), interpGrid(t + 2.0 * half, im));
        out[k] = (b - a) - (c - b);
    }
    return out;
}

std::optional<double> BeaconTextDecoder::acquire(const CDVec& csum) const {
    const long nbits = long((double(csum.size()) - 1.0) / samplesPerBit_) - 1;
    if (nbits < kTimingAcquireBits) {
        return std::nullopt;
    }
    std::vector<double> energy;
    for (int i = 0; i < kTimingPhases; ++i) {
        const double t0 = double(i) * samplesPerBit_ / kTimingPhases;
        std::vector<double> starts(static_cast<std::size_t>(nbits));
        for (long k = 0; k < nbits; ++k) {
            starts[std::size_t(k)] = t0 + double(k) * samplesPerBit_;
        }
        const CDVec s = symbols(starts, csum);
        std::vector<double> p(s.size());
        for (std::size_t k = 0; k < s.size(); ++k) {
            p[k] = power2(s[k]);
        }
        energy.push_back(npy::mean(p));
    }
    const int k = int(npy::argmax(energy));
    const double e0 = energy[std::size_t((k + kTimingPhases - 1) % kTimingPhases)];
    const double e1 = energy[std::size_t(k)];
    const double e2 = energy[std::size_t((k + 1) % kTimingPhases)];
    const double nenner = e0 - 2 * e1 + e2;
    const double delta = nenner != 0 ? 0.5 * (e0 - e2) / nenner : 0.0;
    const double lage = pyMod(double(k) + std::max(-0.5, std::min(0.5, delta)), double(kTimingPhases));
    return lage * samplesPerBit_ / kTimingPhases;
}

std::vector<float> BeaconTextDecoder::bitsFromBuffer() {
    CDVec csum(x_.size() + 1, cd(0.0, 0.0));
    for (std::size_t i = 0; i < x_.size(); ++i) {
        csum[i + 1] = csum[i] + x_[i];
    }
    if (!t_) {
        t_ = acquire(csum);
        if (!t_) {
            return {};
        }
        timing_ = true;
    }
    const double spb = samplesPerBit_;
    const long nbits = long((double(csum.size()) - 1.0 - *t_) / spb) - 1;
    if (nbits <= 0) {
        return {};
    }
    std::vector<double> starts(static_cast<std::size_t>(nbits));
    for (long k = 0; k < nbits; ++k) {
        starts[std::size_t(k)] = *t_ + double(k) * spb;
    }
    const CDVec sym = symbols(starts, csum);
    // Track the timing: early versus late, averaged over the whole chunk.
    const double d = spb / 8.0;
    const double latest = double(csum.size()) - 1.0 - spb;
    std::vector<double> early(starts.size());
    std::vector<double> late(starts.size());
    for (std::size_t k = 0; k < starts.size(); ++k) {
        early[k] = std::max(starts[k] - d, 0.0);
        late[k] = std::min(starts[k] + d, latest);
    }
    const CDVec symEarly = symbols(early, csum);
    const CDVec symLate = symbols(late, csum);
    std::vector<double> sum(starts.size());
    std::vector<double> diff(starts.size());
    for (std::size_t k = 0; k < starts.size(); ++k) {
        const double f = power2(symEarly[k]);
        const double s = power2(symLate[k]);
        sum[k] = f + s;
        diff[k] = s - f;
    }
    const double summe = npy::pairwiseSum(sum.data(), sum.size());
    const double fehler = summe > 0 ? npy::pairwiseSum(diff.data(), diff.size()) / summe : 0.0;

    // Soft bits: sign of the product with the previous bit, change = positive.
    const cd first = lastSym_ ? *lastSym_ : sym[0];
    CDVec prod(sym.size());
    std::vector<double> betrag(sym.size());
    CDVec squared(sym.size());
    for (std::size_t k = 0; k < sym.size(); ++k) {
        const cd prev = k == 0 ? first : sym[k - 1];
        prod[k] = sym[k] * std::conj(prev);
        betrag[k] = std::hypot(sym[k].real(), sym[k].imag()) * std::hypot(prev.real(), prev.imag());
        const double m = std::max(betrag[k], 1e-30);
        squared[k] = npy::divide(prod[k] * prod[k], m * m);
    }
    // The exact rotation per bit, ambiguous by 180 degrees; the coarse estimate picks one.
    const cd quadrat = npy::mean(squared);
    const double kohaerenz = std::hypot(quadrat.real(), quadrat.imag());
    double halb = 0.5 * std::atan2(quadrat.imag(), quadrat.real());
    const bool confident = std::hypot(offsetAvg_.real(), offsetAvg_.imag()) >=
                           kCoarseMinCoherence * std::max(offsetPow_, 1e-30);
    const double grob = confident ? 2 * kPi * coarseResidualHz() / kBitRateHz : 0.0;
    const double andere = halb + kPi;
    const auto wrap = [](double v) { return std::atan2(std::sin(v), std::cos(v)); };
    if (std::abs(wrap(andere - grob)) < std::abs(wrap(halb - grob))) {
        halb = andere;
    }
    halb = wrap(halb);
    const cd turn(std::cos(-halb), std::sin(-halb));
    steer(halb * kBitRateHz / (2 * kPi), kohaerenz);
    std::vector<float> soft;
    soft.reserve(sym.size());
    for (std::size_t k = lastSym_ ? 0 : 1; k < sym.size(); ++k) {
        const cd p = prod[k] * turn;
        soft.push_back(static_cast<float>(betrag[k] > 0 ? -p.real() / std::max(betrag[k], 1e-30) : 0.0));
    }
    lastSym_ = sym.back();
    const double weiter = *t_ + double(nbits) * spb + kTimingGain * fehler * spb;
    const auto verbraucht = static_cast<long>(weiter) - 1;
    x_.erase(x_.begin(), x_.begin() + verbraucht);
    t_ = weiter - double(verbraucht);
    return soft;
}

// Estimates the residual offset and rotates it out.
CDVec BeaconTextDecoder::derotate(const CDVec& x) {
    const double w = 2 * kPi * offsetHz_ / rate_;
    CDVec y(x.size());
    double lastPhase = phase_;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double phase = phase_ + w * double(i + 1);
        y[i] = x[i] * cd(std::cos(-phase), std::sin(-phase));
        lastPhase = phase;
    }
    if (!x.empty()) {
        phase_ = pyMod(lastPhase, 2 * kPi);
    }
    CDVec mit = tail_;
    mit.insert(mit.end(), y.begin(), y.end());
    if (mit.size() > lag_) {
        CDVec q(mit.size());
        std::vector<double> powers(mit.size());
        for (std::size_t i = 0; i < mit.size(); ++i) {
            q[i] = mit[i] * mit[i];
            powers[i] = power2(q[i]);
        }
        CDVec products(mit.size() - lag_);
        for (std::size_t i = 0; i < products.size(); ++i) {
            products[i] = q[i + lag_] * std::conj(q[i]);
        }
        const cd produkt = npy::mean(products);
        const double leistung = npy::mean(powers);
        if (offsetAvg_ == cd(0.0, 0.0)) {
            offsetAvg_ = produkt;
            offsetPow_ = leistung;
        } else {
            offsetAvg_ += kOffsetSmoothing * (produkt - offsetAvg_);
            offsetPow_ += kOffsetSmoothing * (leistung - offsetPow_);
        }
    }
    tail_.assign(mit.end() - std::ptrdiff_t(std::min(lag_, mit.size())), mit.end());
    return y;
}

double BeaconTextDecoder::coarseResidualHz() const {
    return std::atan2(offsetAvg_.imag(), offsetAvg_.real()) / (4 * kPi * double(lag_)) * rate_;
}

// Pulls the derotator along by a fraction of the residual offset.
void BeaconTextDecoder::steer(double residualHz, double weight) {
    double delta = kOffsetLoopGain * weight * residualHz;
    const double neu = std::max(-kOffsetMaxHz, std::min(kOffsetMaxHz, offsetHz_ + delta));
    delta = neu - offsetHz_;
    offsetHz_ = neu;
    // The coarse estimate refers to the old derotator: rotate it along. In the
    // Python version this is computed with Python numbers (complex / float is a
    // true division, unlike numpy).
    const double theta = (((-4.0 * kPi) * delta) * double(lag_)) / rate_;
    offsetAvg_ *= cd(std::cos(theta), std::sin(theta));
}

std::vector<BeaconMessage> BeaconTextDecoder::feed(const CDVec& narrow) {
    if (narrow.empty()) {
        return {};
    }
    const CDVec y = derotate(narrow);
    x_.insert(x_.end(), y.begin(), y.end());
    const std::vector<float> neu = bitsFromBuffer();
    if (neu.empty()) {
        return {};
    }
    soft_.insert(soft_.end(), neu.begin(), neu.end());
    scanUncoded();
    scanFecSync();
    std::vector<BeaconMessage> out = finishUncoded();
    const std::vector<BeaconMessage> fec = finishFec();
    out.insert(out.end(), fec.begin(), fec.end());
    const long excess = long(soft_.size()) - kSoftKeep;
    if (excess > 0) {
        soft_.erase(soft_.begin(), soft_.begin() + excess);
        softBase_ += excess;
    }
    if (!out.empty()) {
        std::lock_guard lock(mutex_);
        for (const BeaconMessage& msg : out) {
            latest_[msg.block] = msg;
        }
    }
    return out;
}

void BeaconTextDecoder::scanUncoded() {
    const std::int64_t start = std::max(scanUnc_, softBase_);
    const std::int64_t bis = end() - kSyncBits;
    if (bis <= start) {
        return;
    }
    const std::vector<double>& sync = syncUncoded();
    for (std::int64_t i = 0; i <= bis - start; ++i) {
        double korr = 0.0;
        for (int j = 0; j < kSyncBits; ++j) {
            const float v = soft_[std::size_t(start - softBase_ + i + j)];
            const double sign = v > 0 ? 1.0 : (v < 0 ? -1.0 : 0.0);
            korr += sign * sync[std::size_t(j)];
        }
        if (korr >= kSyncBits - 2 * kSyncMaxErrors) {
            pendingUnc_.push_back(start + i + kSyncBits);
        }
    }
    scanUnc_ = bis + 1;
}

std::vector<BeaconMessage> BeaconTextDecoder::finishUncoded() {
    std::vector<BeaconMessage> out;
    std::vector<std::int64_t> rest;
    for (std::int64_t anfang : pendingUnc_) {
        const std::int64_t ende = anfang + kUncodedBytes * 8;
        if (ende > end()) {
            rest.push_back(anfang);
            continue;
        }
        if (anfang < softBase_) {
            continue;
        }
        std::vector<std::uint8_t> bits;
        for (std::int64_t i = anfang; i < ende; ++i) {
            bits.push_back(soft_[std::size_t(i - softBase_)] > 0 ? 1 : 0);
        }
        const std::vector<std::uint8_t> roh = packBits(bits);
        if (crc16CcittFalse(roh) != 0) {
            std::lock_guard lock(mutex_);
            ++failed_;
            continue;
        }
        {
            std::lock_guard lock(mutex_);
            ++framesUncoded_;
        }
        const std::vector<std::uint8_t> daten(roh.begin(), roh.begin() + kUncodedData);
        out.push_back({"uncoded", std::string(1, char(daten[0] & 0x7F)), textLines(daten), 0, nowSeconds()});
    }
    pendingUnc_ = rest;
    return out;
}

void BeaconTextDecoder::scanFecSync() {
    // A frame start s can be checked as soon as the last sync position s + 64*80 is available.
    const std::int64_t start = std::max(scanFec_, softBase_);
    const std::int64_t bis = end() - std::int64_t(kFecCols - 1) * kFecRows;
    if (bis <= start) {
        return;
    }
    const std::int64_t basis = start - softBase_;
    const std::vector<double>& sync = syncFec();
    for (std::int64_t i = 0; i < bis - start; ++i) {
        double korr = 0.0;
        for (int c = 0; c < kFecCols; ++c) {
            korr += double(soft_[std::size_t(basis + i + std::int64_t(c) * kFecRows)]) * sync[std::size_t(c)];
        }
        if (korr < kFecSyncMin * kFecCols) {
            continue;
        }
        const std::int64_t s = start + i;
        if (!pendingFec_.empty() && s - pendingFec_.back().first < kFecRows) {
            if (korr > pendingFec_.back().second) {
                pendingFec_.back() = {s, korr};
            }
            continue;
        }
        if (s - lastFecStart_ < kFecFrame / 2) {
            continue;
        }
        pendingFec_.emplace_back(s, korr);
    }
    scanFec_ = bis;
}

std::vector<BeaconMessage> BeaconTextDecoder::finishFec() {
    std::vector<BeaconMessage> out;
    std::vector<std::pair<std::int64_t, double>> rest;
    for (const auto& [anfang, score] : pendingFec_) {
        const std::int64_t ende = anfang + kFecFrame;
        if (ende > end() || scanFec_ < anfang + kFecRows) {
            rest.emplace_back(anfang, score);
            continue;
        }
        if (anfang < softBase_) {
            continue;
        }
        lastFecStart_ = anfang;
        std::vector<double> frame;
        for (std::int64_t i = anfang; i < ende; ++i) {
            frame.push_back(double(soft_[std::size_t(i - softBase_)]));
        }
        const auto [daten, corrected] = decodeFecFrame(frame);
        if (!daten) {
            std::lock_guard lock(mutex_);
            ++failed_;
            continue;
        }
        {
            std::lock_guard lock(mutex_);
            ++framesFec_;
        }
        out.push_back({"fec", std::string(1, char((*daten)[0] & 0x7F)), textLines(*daten), corrected, nowSeconds()});
    }
    pendingFec_ = rest;
    return out;
}

BeaconTextStatus BeaconTextDecoder::status() const {
    std::lock_guard lock(mutex_);
    BeaconTextStatus status;
    status.timing = timing_;
    status.framesUncoded = framesUncoded_;
    status.framesFec = framesFec_;
    status.failed = failed_;
    status.blocks = latest_;
    for (const auto& [key, msg] : latest_) {
        if (!status.latest || msg.receivedAt > status.latest->receivedAt) {
            status.latest = msg;
        }
    }
    return status;
}

std::int64_t BeaconTextDecoder::framesUncoded() const {
    std::lock_guard lock(mutex_);
    return framesUncoded_;
}

std::int64_t BeaconTextDecoder::framesFec() const {
    std::lock_guard lock(mutex_);
    return framesFec_;
}

std::int64_t BeaconTextDecoder::failed() const {
    std::lock_guard lock(mutex_);
    return failed_;
}

} // namespace styxmtr::dsp
