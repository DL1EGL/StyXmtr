// The receiver of the own data mode. The way of the signal:
//
//   audio -> 0 Hz, 4 samples per symbol (Front)
//   -> matched filter for several frequencies side by side (Bands)
//   -> preamble found (search) -> frequency and mode (examine)
//   -> wait for the end of the block -> clock, frequency, drift, phase, bits (decode)
//   -> piece of a file (store)
#include "dsp/datalink.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <utility>

#include "dsp/datalink_frame.h"
#include "dsp/hamdrm.h"
#include "dsp/zipread.h"

namespace styxmtr::dsp::datalink {

namespace {

constexpr int kSps = 4;
constexpr int kBaseRate = kSymbolRate * kSps;

// Preamble: how much of the energy in its window has its shape. Noise reaches 0.15 once
// or twice a minute and then fails at the mode; at -3.5 dB the signal has 0.39.
constexpr double kPreambleShare = 0.15;
constexpr double kHeadShare = 0.17;
constexpr int kSegment = 8; // symbols added up before the frequency matters
constexpr int kSegments = kPreamble / kSegment;
constexpr int kOffsetSteps = 8; // to either side
constexpr double kOffsetStepHz = 8.0;
// The filter and the sums of a segment stand only a small offset, so the same search runs
// in bands side by side: together +-320 Hz.
constexpr int kBandsAside = 2; // to either side
constexpr int kBands = 2 * kBandsAside + 1;
constexpr int kBandStepHz = 128; // 2 * kOffsetSteps * kOffsetStepHz
// Two preambles cannot be closer than this (samples).
constexpr std::ptrdiff_t kPeakSpan = std::ptrdiff_t(kPreamble) * kSps / 2;

constexpr double kClockPpm = 60.0;   // both stations together
constexpr double kDriftMax = 1.5;    // Hz/s
constexpr double kFineOffsetHz = 4.0;
constexpr int kDecodeRounds = 4;
constexpr int kCodeRounds = 50;
constexpr int kTransfersMax = 8;

float energy(cf v) {
    return v.real() * v.real() + v.imag() * v.imag();
}

// Written out: std::complex checks for infinities, which costs a multiple here.
cf times(cf a, cf b) {
    return {a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real()};
}

cf turn(double angle) {
    return {float(std::cos(angle)), float(std::sin(angle))};
}

float dot(const float* a, const float* b, std::size_t n) {
    std::array<float, 4> sums{}; // four at once, which the compiler turns into one instruction
    std::size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        for (std::size_t k = 0; k < 4; ++k) {
            sums[k] += a[i + k] * b[i + k];
        }
    }
    float rest = 0.0F;
    for (; i < n; ++i) {
        rest += a[i] * b[i];
    }
    return sums[0] + sums[1] + sums[2] + sums[3] + rest;
}

// Audio to 0 Hz and to kBaseRate. Its filter only keeps away what would fold into the
// signal; the matched filter follows in Bands.
class Front {
public:
    explicit Front(double rateHz) : rate_(std::lround(rateHz)) {
        if (!(rateHz >= 8'000.0) || rateHz > 768'000.0 || std::abs(rateHz - double(rate_)) > 1e-6) {
            throw std::invalid_argument("datalink: unsupported audio rate");
        }
        const long common = std::gcd(rate_, long(kBaseRate));
        up_ = kBaseRate / common;
        down_ = rate_ / common;
        if (up_ > 640) {
            throw std::invalid_argument("datalink: unsupported audio rate");
        }
        const long round = rate_ / std::gcd(rate_, long(kCentreHz)); // from here on it repeats
        for (long i = 0; i < round; ++i) {
            mixer_.push_back(turn(-2.0 * kPi * double(i * long(kCentreHz) % rate_) / double(rate_)));
        }
        // Flat up to 1.6 kHz, closed from 6.8 kHz on: a windowed sinc of 2 ms does both.
        constexpr double kHalfS = 0.001;
        constexpr double kCutHz = 4'200.0;
        taps_ = std::size_t(std::ceil(2.0 * kHalfS * double(rate_)));
        for (long phase = 0; phase < up_; ++phase) {
            FVec row;
            float sum = 0.0F;
            for (std::size_t k = 0; k < taps_; ++k) {
                const double t = (double(k) - double(phase) / double(up_)) / double(rate_) - kHalfS;
                const double x = 2.0 * kPi * kCutHz * t;
                const double w = kPi * std::clamp(t / kHalfS, -1.0, 1.0);
                const double window = 0.42 + 0.5 * std::cos(w) + 0.08 * std::cos(2.0 * w);
                row.push_back(float((std::abs(x) < 1e-9 ? 1.0 : std::sin(x) / x) * window));
                sum += row.back();
            }
            for (const float v : row) {
                kernel_.push_back(v / sum);
            }
        }
        reset();
    }

    void reset() {
        real_.assign(taps_ - 1, 0.0F);
        imag_.assign(taps_ - 1, 0.0F);
        at_ = 0;
        phase_ = 0;
        sample_ = 0;
    }

    // Appends to `re` and `im`.
    void operator()(const float* x, std::size_t n, FVec& re, FVec& im) {
        for (std::size_t i = 0; i < n; ++i) {
            real_.push_back(x[i] * mixer_[sample_].real());
            imag_.push_back(x[i] * mixer_[sample_].imag());
            sample_ = sample_ + 1 < mixer_.size() ? sample_ + 1 : 0;
        }
        while (at_ + taps_ <= real_.size()) {
            const float* row = &kernel_[std::size_t(phase_) * taps_];
            re.push_back(dot(row, &real_[at_], taps_));
            im.push_back(dot(row, &imag_[at_], taps_));
            phase_ += down_;
            at_ += std::size_t(phase_ / up_);
            phase_ %= up_;
        }
        const std::size_t used = std::min(at_, real_.size());
        real_.erase(real_.begin(), real_.begin() + std::ptrdiff_t(used));
        imag_.erase(imag_.begin(), imag_.begin() + std::ptrdiff_t(used));
        at_ -= used;
    }

private:
    long rate_;
    long up_ = 1;
    long down_ = 1;
    long phase_ = 0;
    std::size_t sample_ = 0;
    CVec mixer_;
    std::size_t taps_ = 0;
    std::size_t at_ = 0;
    FVec kernel_;
    FVec real_;
    FVec imag_;
};

// What came through the matched filter, once for every band, each turned to 0 Hz.
using Samples = std::array<CVec, kBands>;

double bandHz(int band) {
    return double((band - kBandsAside) * kBandStepHz);
}

class Bands {
public:
    Bands() {
        for (int aside = 0; aside <= kBandsAside; ++aside) {
            for (int k = 0; k < kTaps; ++k) {
                const double t = double(k) / kSps - kPulseHalf;
                const double angle = 2.0 * kPi * aside * kBandStepHz * t / kSymbolRate;
                cosine_.push_back(float(pulse(t) / kSps * std::cos(angle)));
                sine_.push_back(float(pulse(t) / kSps * std::sin(angle)));
            }
        }
        reset();
    }

    void reset() {
        real_.assign(kTaps - 1, 0.0F);
        imag_.assign(kTaps - 1, 0.0F);
        sample_ = 0;
    }

    FVec& real() { return real_; }
    FVec& imag() { return imag_; }

    void operator()(Samples& out) {
        std::size_t at = 0;
        for (; at + kTaps <= real_.size(); ++at) {
            const float* re = &real_[at];
            const float* im = &imag_[at];
            out[kBandsAside].emplace_back(dot(cosine_.data(), re, kTaps), dot(cosine_.data(), im, kTaps));
            // The two bands at the same distance share their sums.
            for (int aside = 1; aside <= kBandsAside; ++aside) {
                const float* c = &cosine_[std::size_t(aside * kTaps)];
                const float* s = &sine_[std::size_t(aside * kTaps)];
                const float cr = dot(c, re, kTaps);
                const float ci = dot(c, im, kTaps);
                const float sr = dot(s, re, kTaps);
                const float si = dot(s, im, kTaps);
                const cf back = turn(-2.0 * kPi * double(sample_ * aside * kBandStepHz % kBaseRate) / kBaseRate);
                out[std::size_t(kBandsAside + aside)].push_back(times({cr + si, ci - sr}, back));
                out[std::size_t(kBandsAside - aside)].push_back(times({cr - si, ci + sr}, std::conj(back)));
            }
            sample_ = (sample_ + 1) % kBaseRate;
        }
        real_.erase(real_.begin(), real_.begin() + std::ptrdiff_t(at));
        imag_.erase(imag_.begin(), imag_.begin() + std::ptrdiff_t(at));
    }

private:
    static constexpr int kTaps = 2 * kPulseHalf * kSps + 1;
    FVec cosine_;
    FVec sine_;
    FVec real_;
    FVec imag_;
    int sample_ = 0;
};

// Values between the samples, windowed sinc.
class Between {
public:
    static constexpr int kBefore = 7;
    static constexpr int kTaps = 16;

    Between() {
        for (int phase = 0; phase < kPhases; ++phase) {
            for (int k = 0; k < kTaps; ++k) {
                const double d = double(phase) / kPhases + kBefore - k;
                const double sinc = std::abs(d) < 1e-12 ? 1.0 : std::sin(kPi * d) / (kPi * d);
                table_.push_back(float(sinc * std::pow(std::cos(kPi * d / 18.0), 2.0)));
            }
        }
    }

    // `at` in samples from the start of `x`; outside of it is silence.
    cf operator()(const CVec& x, double at) const {
        const auto steps = std::ptrdiff_t(std::floor(at * kPhases + 0.5));
        const std::ptrdiff_t whole = steps >= 0 ? steps / kPhases : -((-steps + kPhases - 1) / kPhases);
        const float* row = &table_[std::size_t(steps - whole * kPhases) * kTaps];
        const std::ptrdiff_t first = whole - kBefore;
        float re = 0.0F;
        float im = 0.0F;
        for (int k = 0; k < kTaps; ++k) {
            const std::ptrdiff_t i = first + k;
            if (i >= 0 && i < std::ptrdiff_t(x.size())) {
                re += row[k] * x[std::size_t(i)].real();
                im += row[k] * x[std::size_t(i)].imag();
            }
        }
        return {re, im};
    }

private:
    static constexpr int kPhases = 64;
    FVec table_;
};

const Between& between() {
    static const Between b;
    return b;
}

// A block whose head has been read.
struct Block {
    BlockFormat format;
    int band = kBandsAside;
    double start = 0.0; // sample of the first symbol
    double offsetHz = 0.0; // within the band
    double end() const { return start + double(format.symbols()) * kSps; }
};

struct Decoded {
    std::vector<std::uint8_t> payload;
    double snrDb = 0.0;
    double offsetHz = 0.0; // from the centre
};

// The known symbols of a block; 0 where the data is.
CVec knownSymbols(const BlockFormat& format) {
    CVec out(preamble().begin(), preamble().end());
    const std::array<cf, kModeSymbols> mode = modeSymbols(format.modeNumber());
    out.insert(out.end(), mode.begin(), mode.end());
    for (std::ptrdiff_t pilot = 0; out.size() < std::size_t(format.symbols()); pilot += kPilotRun) {
        out.resize(out.size() + kDataRun);
        out.insert(out.end(), pilots().begin() + pilot, pilots().begin() + pilot + kPilotRun);
    }
    return out;
}

// Runs of kPilotRun known symbols, by their first.
std::vector<std::size_t> knownRuns(const BlockFormat& format) {
    std::vector<std::size_t> out;
    for (std::size_t i = 0; i < std::size_t(kHead); i += kPilotRun) {
        out.push_back(i);
    }
    for (std::size_t i = std::size_t(kHead + kDataRun); i < std::size_t(format.symbols()); i += kDataRun + kPilotRun) {
        out.push_back(i);
    }
    return out;
}

struct Clock {
    double shift = 0.0; // samples at the start
    double drift = 0.0; // samples over the block
};

// Where the symbols lie: the line that gives the known runs the most power. Works
// without the phase, so frequency and drift need not be known yet.
Clock findClock(const CVec& x, const Block& block, const CVec& known, const std::vector<std::size_t>& runs) {
    const double length = double(known.size());
    const double driftMax = kClockPpm * 1e-6 * length * kSps;
    const int driftSteps = int(std::ceil(driftMax / 0.4));
    CVec expected(known.size());
    for (const std::size_t run : runs) {
        for (std::size_t i = run; i < run + kPilotRun; ++i) {
            expected[i] = std::conj(times(known[i], turn(2.0 * kPi * block.offsetHz * double(i) / kSymbolRate)));
        }
    }
    Clock best;
    float most = -1.0F;
    for (int d = -driftSteps; d <= driftSteps; ++d) {
        const double drift = driftSteps > 0 ? driftMax * d / driftSteps : 0.0;
        for (int s = -3; s <= 3; ++s) {
            const double shift = 0.25 * s;
            float power = 0.0F;
            for (const std::size_t run : runs) {
                cf sum;
                for (std::size_t i = run; i < run + kPilotRun; ++i) {
                    const double at = block.start + double(i) * kSps + shift + drift * double(i) / length;
                    sum += times(between()(x, at), expected[i]);
                }
                power += energy(sum);
            }
            if (power > most) {
                most = power;
                best = {shift, drift};
            }
        }
    }
    return best;
}

struct Tuning {
    double offsetHz = 0.0;
    double driftHzS = 0.0;
};

// Frequency and drift, from the phase of the known runs: coherent over about a second,
// in power from there on, so that phase noise does no harm.
Tuning findTuning(const CVec& symbols, const CVec& known, const std::vector<std::size_t>& runs) {
    std::vector<std::pair<double, cf>> points;
    for (const std::size_t run : runs) {
        cf sum;
        for (std::size_t i = run; i < run + kPilotRun; ++i) {
            sum += times(symbols[i], std::conj(known[i]));
        }
        points.emplace_back((double(run) + 0.5 * (kPilotRun - 1)) / kSymbolRate, sum);
    }
    Tuning best;
    float most = -1.0F;
    for (double drift = -kDriftMax; drift < kDriftMax + 0.01; drift += 0.1) {
        CVec turned;
        for (const auto& [t, v] : points) {
            turned.push_back(times(v, turn(-kPi * drift * t * t)));
        }
        for (double offset = -kFineOffsetHz; offset < kFineOffsetHz + 0.01; offset += 0.2) {
            float power = 0.0F;
            cf sum;
            int second = 0;
            for (std::size_t i = 0; i < points.size(); ++i) {
                if (int(points[i].first) != second) {
                    second = int(points[i].first);
                    power += energy(sum);
                    sum = {};
                }
                sum += times(turned[i], turn(-2.0 * kPi * offset * points[i].first));
            }
            power += energy(sum);
            if (power > most) {
                most = power;
                best = {offset, drift};
            }
        }
    }
    return best;
}

// The carrier at every symbol, from what was expected there: a sliding, bell-shaped mean.
CVec carrier(const CVec& symbols, const CVec& expected, int window) {
    FVec weight;
    for (int i = 0; i < window; ++i) {
        weight.push_back(float(0.5 - 0.5 * std::cos(2.0 * kPi * (i + 1) / (window + 1))));
    }
    const auto n = std::ptrdiff_t(symbols.size());
    FVec re(symbols.size());
    FVec im(symbols.size());
    for (std::size_t i = 0; i < symbols.size(); ++i) {
        const cf v = times(symbols[i], std::conj(expected[i]));
        re[i] = v.real();
        im[i] = v.imag();
    }
    CVec out(symbols.size());
    for (std::ptrdiff_t i = 0; i < n; ++i) {
        const std::ptrdiff_t first = i - window / 2;
        const std::ptrdiff_t from = std::max<std::ptrdiff_t>(0, first);
        const std::ptrdiff_t to = std::min<std::ptrdiff_t>(n, first + window);
        float sumRe = 0.0F;
        float sumIm = 0.0F;
        for (std::ptrdiff_t k = from; k < to; ++k) {
            sumRe += weight[std::size_t(k - first)] * re[std::size_t(k)];
            sumIm += weight[std::size_t(k - first)] * im[std::size_t(k)];
        }
        out[std::size_t(i)] = {sumRe, sumIm};
    }
    return out;
}

// What a received symbol says about its bits: log P(0)/P(1) for each.
void soften(cf symbol, float noise, const CVec& points, int bits, float* out) {
    std::array<float, 16> chance{};
    float nearest = 1e30F;
    for (std::size_t i = 0; i < points.size(); ++i) {
        chance[i] = energy(symbol - points[i]);
        nearest = std::min(nearest, chance[i]);
    }
    for (std::size_t i = 0; i < points.size(); ++i) {
        chance[i] = std::exp((nearest - chance[i]) / noise);
    }
    for (int b = 0; b < bits; ++b) {
        float zero = 1e-12F;
        float one = 1e-12F;
        for (std::size_t i = 0; i < points.size(); ++i) {
            ((i >> unsigned(bits - 1 - b)) & 1U ? one : zero) += chance[i];
        }
        out[b] = std::log(zero / one);
    }
}

// The mean symbol, given what the decoder believes about its bits.
cf harden(const float* llr, const CVec& points, int bits) {
    std::array<float, 4> one{};
    for (int b = 0; b < bits; ++b) {
        one[std::size_t(b)] = 1.0F / (1.0F + std::exp(std::clamp(llr[b], -30.0F, 30.0F)));
    }
    cf sum;
    for (std::size_t i = 0; i < points.size(); ++i) {
        float chance = 1.0F;
        for (int b = 0; b < bits; ++b) {
            const float p = one[std::size_t(b)];
            chance *= ((i >> unsigned(bits - 1 - b)) & 1U) ? p : 1.0F - p;
        }
        sum += points[i] * chance;
    }
    return sum;
}

std::optional<Decoded> decode(const CVec& x, const Block& block) {
    const CVec known = knownSymbols(block.format);
    const std::vector<std::size_t> runs = knownRuns(block.format);
    const Clock clock = findClock(x, block, known, runs);
    CVec symbols(known.size());
    for (std::size_t i = 0; i < symbols.size(); ++i) {
        const double at = block.start + double(i) * kSps + clock.shift + clock.drift * double(i) / double(known.size());
        symbols[i] = times(between()(x, at), turn(-2.0 * kPi * block.offsetHz * double(i) / kSymbolRate));
    }
    const Tuning tuning = findTuning(symbols, known, runs);
    for (std::size_t i = 0; i < symbols.size(); ++i) {
        const double t = double(i) / kSymbolRate;
        symbols[i] = times(symbols[i], turn(-2.0 * kPi * (tuning.offsetHz + 0.5 * tuning.driftHzS * t) * t));
    }

    const Code& code = block.format.code();
    const int bits = block.format.bitsPerSymbol();
    const CVec& points = constellation(bits);
    const std::vector<std::uint16_t>& place = shuffle(code.n());
    const auto data = [&known](std::size_t i) { return known[i] == cf(); };
    CVec expected = known;
    FVec sent(std::size_t(code.n()));
    FVec llr(std::size_t(code.n()));
    for (int round = 0; round < kDecodeRounds; ++round) {
        // First only the known symbols count, then all of them as far as they are clear.
        const CVec phase = carrier(symbols, expected, round == 0 ? 421 : 105);
        CVec level(symbols.size());
        float amplitude = 0.0F;
        int count = 0;
        for (std::size_t i = 0; i < symbols.size(); ++i) {
            const float size = std::abs(phase[i]);
            level[i] = size > 0.0F ? times(symbols[i], std::conj(phase[i])) / size : cf();
            if (!data(i)) {
                amplitude += times(level[i], std::conj(known[i])).real();
                ++count;
            }
        }
        amplitude /= float(count);
        if (!(amplitude > 0.0F)) {
            return std::nullopt;
        }
        float noise = 0.0F;
        for (std::size_t i = 0; i < symbols.size(); ++i) {
            level[i] /= amplitude;
            if (!data(i)) {
                noise += energy(level[i] - known[i]);
            }
        }
        noise = std::max(noise / float(count), 1e-3F);
        std::size_t bit = 0;
        for (std::size_t i = 0; i < symbols.size(); ++i) {
            if (data(i)) {
                soften(level[i], noise, points, bits, &sent[bit]);
                bit += std::size_t(bits);
            }
        }
        for (std::size_t i = 0; i < llr.size(); ++i) {
            llr[i] = sent[place[i]];
        }
        if (code.decode(llr, kCodeRounds)) {
            Code::Bits found(std::size_t(code.k()));
            for (std::size_t i = 0; i < found.size(); ++i) {
                found[i] = llr[i] < 0.0F ? 1 : 0;
            }
            // Now every symbol is known, which gives the noise exactly.
            const CVec all = codedSymbols(block.format, found);
            const CVec truePhase = carrier(symbols, all, 105);
            double power = 0.0;
            double along = 0.0;
            for (std::size_t i = 0; i < symbols.size(); ++i) {
                power += double(energy(symbols[i]));
                const cf v = times(symbols[i], std::conj(all[i]));
                along += double(times(v, std::conj(truePhase[i])).real() / std::max(std::abs(truePhase[i]), 1e-30F));
            }
            const double n = double(symbols.size());
            const double signal = along * along / (n * n);
            Decoded out;
            out.payload = payloadOf(block.format, found);
            out.snrDb = 10.0 * std::log10(signal / std::max(power / n - signal, signal * 1e-5) * kSymbolRate / 3'000.0);
            out.offsetHz = bandHz(block.band) + block.offsetHz + tuning.offsetHz +
                           0.5 * tuning.driftHzS * n / kSymbolRate;
            return out;
        }
        for (std::size_t i = 0; i < llr.size(); ++i) {
            sent[place[i]] = llr[i];
        }
        bit = 0;
        for (std::size_t i = 0; i < symbols.size(); ++i) {
            if (data(i)) {
                expected[i] = harden(&sent[bit], points, bits);
                bit += std::size_t(bits);
            }
        }
    }
    return std::nullopt;
}

struct Transfer {
    std::uint32_t id = 0;
    std::string callsign;
    std::vector<std::uint8_t> bytes;
    std::vector<Range> have; // ascending, never touching
    int total = 0;
    bool done = false;
    Stage stage = Stage::Bpsk1_2; // of the last block
    std::vector<Spare> spares;    // of one length

    bool has(int from, int to) const {
        return std::any_of(have.begin(), have.end(),
                           [&](const Range& h) { return h.from <= from && to <= h.from + h.bytes; });
    }
    void keep(const Piece& piece) {
        if (!spares.empty() && spares.front().bytes.size() != piece.bytes.size()) {
            spares.clear(); // sent again at another stage
        }
        if (std::none_of(spares.begin(), spares.end(), [&](const Spare& s) { return s.number == piece.from; })) {
            spares.push_back({piece.from, piece.bytes});
        }
    }
    // As soon as there are as many spare blocks as symbols with a gap.
    void fill() {
        if (spares.empty()) {
            return;
        }
        const int size = int(spares.front().bytes.size());
        std::vector<int> lost;
        for (int i = 0; i < symbolCount(total, size) && lost.size() <= spares.size(); ++i) {
            if (!has(i * size, std::min((i + 1) * size, total))) {
                lost.push_back(i);
            }
        }
        if (lost.empty() || lost.size() > spares.size()) {
            return;
        }
        std::vector<const Spare*> used;
        for (const Spare& s : spares) {
            used.push_back(&s);
        }
        fillFromSpares(bytes, lost, used);
        add({0, total});
    }
    void add(Range r) {
        std::vector<Range> merged;
        for (const Range& h : have) {
            if (h.from + h.bytes < r.from || r.from + r.bytes < h.from) {
                merged.push_back(h);
            } else {
                const int from = std::min(h.from, r.from);
                r = {from, std::max(h.from + h.bytes, r.from + r.bytes) - from};
            }
        }
        merged.push_back(r);
        std::sort(merged.begin(), merged.end(), [](const Range& a, const Range& b) { return a.from < b.from; });
        have = std::move(merged);
    }
    std::vector<Range> missing() const {
        std::vector<Range> out;
        int at = 0;
        for (const Range& h : have) {
            if (h.from > at) {
                out.push_back({at, h.from - at});
            }
            at = h.from + h.bytes;
        }
        if (at < total) {
            out.push_back({at, total - at});
        }
        return out;
    }
    // Nothing as long as the start of the file is not in.
    std::optional<std::string> name() const {
        if (have.empty() || have.front().from != 0 || have.front().bytes < 1 + int(bytes[0])) {
            return std::nullopt;
        }
        const std::string sent(bytes.begin() + 1, bytes.begin() + 1 + bytes[0]);
        return hamdrm::safeFileName(sent.empty() ? "file.bin" : sent);
    }
};

} // namespace

struct Receiver::Impl {
    explicit Impl(double rateHz) : front(rateHz) {
        for (int f = -kOffsetSteps; f <= kOffsetSteps; ++f) {
            for (int s = 0; s < kSegments; ++s) {
                offsets.push_back(turn(-2.0 * kPi * f * kOffsetStepHz * s * kSegment / kSymbolRate));
            }
        }
    }

    // The preamble at one sample: its share of the energy and the frequency.
    std::pair<double, double> match(const CVec& band, std::ptrdiff_t start) const {
        const cf* x = &band[std::size_t(start)];
        std::array<cf, kSegments> sums{};
        float power = 0.0F;
        float most = 0.0F;
        for (std::size_t s = 0; s < sums.size(); ++s) {
            for (std::size_t i = s * kSegment; i < (s + 1) * kSegment; ++i) {
                sums[s] += times(x[i * kSps], std::conj(preamble()[i]));
                power += energy(x[i * kSps]);
            }
            most += std::sqrt(energy(sums[s]));
        }
        const float full = power * kPreamble;
        if (!(full > 1e-20F) || most * most < float(kPreambleShare) * full) {
            return {0.0, 0.0}; // no frequency can reach it
        }
        float best = 0.0F;
        int at = 0;
        for (int f = 0; f <= 2 * kOffsetSteps; ++f) {
            cf sum;
            for (int s = 0; s < kSegments; ++s) {
                sum += times(sums[std::size_t(s)], offsets[std::size_t(f * kSegments + s)]);
            }
            if (energy(sum) > best) {
                best = energy(sum);
                at = f;
            }
        }
        return {double(best / full), (at - kOffsetSteps) * kOffsetStepHz};
    }

    // Reads the mode and the exact frequency from the 160 symbols of the head.
    std::optional<Block> examine(int band, std::ptrdiff_t start, double offsetHz) const {
        Block best;
        double share = 0.0;
        std::array<std::array<cf, kModeSymbols>, kModeNumbers> modes{};
        for (int m = 0; m < kModeNumbers; ++m) {
            modes[std::size_t(m)] = modeSymbols(m);
        }
        for (const double shift : {-0.5, 0.0, 0.5}) {
            std::array<cf, kHead> y{};
            float power = 0.0F;
            for (std::size_t i = 0; i < y.size(); ++i) {
                y[i] = between()(samples[std::size_t(band)], double(start) + shift + double(i) * kSps);
                power += energy(y[i]);
            }
            for (double f = offsetHz - 8.0; f < offsetHz + 8.1; f += 1.0) {
                std::array<cf, kHead> turned{};
                cf sum;
                for (std::size_t i = 0; i < y.size(); ++i) {
                    turned[i] = times(y[i], turn(-2.0 * kPi * f * double(i) / kSymbolRate));
                    if (i < std::size_t(kPreamble)) {
                        sum += times(turned[i], std::conj(preamble()[i]));
                    }
                }
                for (int m = 0; m < kModeNumbers; ++m) {
                    cf all = sum;
                    for (std::size_t i = 0; i < std::size_t(kModeSymbols); ++i) {
                        all += turned[kPreamble + i] * modes[std::size_t(m)][i].real();
                    }
                    const double s = double(energy(all) / (power * kHead));
                    if (s > share) {
                        share = s;
                        best = {blockFormat(m), band, double(start) + shift, f};
                    }
                }
            }
        }
        return share > kHeadShare ? std::optional<Block>(best) : std::nullopt;
    }

    void search() {
        constexpr std::ptrdiff_t kWindow = std::ptrdiff_t(kPreamble - 1) * kSps + 1;
        constexpr std::ptrdiff_t kHeadWindow = std::ptrdiff_t(kHead) * kSps + Between::kTaps;
        const auto end = std::ptrdiff_t(samples[0].size());
        for (;; ++searched) {
            if (peakShare > 0.0 && searched - peak > kPeakSpan && peak + kHeadWindow <= end) {
                if (const std::optional<Block> block = examine(peakBand, peak, peakOffset)) {
                    blocks.push_back(*block);
                    status.stage = block->format.stage;
                }
                peakShare = 0.0;
            }
            if (searched + kWindow > end || (peakShare > 0.0 && searched - peak > kPeakSpan)) {
                return;
            }
            for (int band = 0; band < kBands; ++band) {
                const auto [share, offset] = match(samples[std::size_t(band)], searched);
                if (share > kPreambleShare && share > peakShare) {
                    peak = searched;
                    peakBand = band;
                    peakShare = share;
                    peakOffset = offset;
                }
            }
        }
    }

    void work() {
        for (std::size_t i = 0; i < blocks.size();) {
            const Block block = blocks[i];
            if (block.end() + 3 * Between::kTaps > double(samples[0].size())) {
                ++i;
                continue;
            }
            blocks.erase(blocks.begin() + std::ptrdiff_t(i));
            const std::optional<Decoded> decoded = decode(samples[std::size_t(block.band)], block);
            Piece piece;
            if (!decoded || !readPiece(decoded->payload, piece)) {
                ++status.blocksBad;
                continue;
            }
            ++status.blocksOk;
            status.stage = block.format.stage;
            status.snrDb = decoded->snrDb;
            status.offsetHz = decoded->offsetHz;
            // What looked like a preamble inside this block was none.
            std::erase_if(blocks, [&block](const Block& b) {
                return b.start > block.start && b.start < block.end() - kPreamble * kSps;
            });
            i = 0;
            store(piece, block.format.stage);
        }
    }

    void store(const Piece& piece, Stage stage) {
        auto it = std::find_if(transfers.begin(), transfers.end(), [&](const Transfer& t) { return t.id == piece.id; });
        // The start of a file that is complete already: it is being sent once more.
        if (it != transfers.end() && (it->total != piece.total || (it->done && !piece.spare && piece.from == 0))) {
            transfers.erase(it);
            it = transfers.end();
        }
        Transfer transfer;
        if (it != transfers.end()) {
            transfer = std::move(*it);
            transfers.erase(it);
        } else {
            transfer.id = piece.id;
            transfer.total = piece.total;
            transfer.bytes.resize(std::size_t(piece.total));
        }
        transfer.callsign = piece.callsign;
        transfer.stage = stage;
        std::optional<File> file;
        if (!transfer.done) {
            if (piece.spare) {
                transfer.keep(piece);
            } else {
                std::copy(piece.bytes.begin(), piece.bytes.end(), transfer.bytes.begin() + piece.from);
                transfer.add({piece.from, int(piece.bytes.size())});
            }
            transfer.fill();
            const std::optional<std::string> name = transfer.name();
            if (transfer.missing().empty()) {
                if (!name || zipread::crc32(transfer.bytes) != transfer.id) {
                    return; // parts of two files under one number, or not ours: forget it
                }
                transfer.done = true;
                file = File{transfer.id,
                            *name,
                            transfer.callsign,
                            {transfer.bytes.begin() + 1 + transfer.bytes[0], transfer.bytes.end()}};
                transfer.bytes.resize(1 + std::size_t(transfer.bytes[0])); // the name is enough
                transfer.spares.clear();
            }
        }
        transfers.push_back(std::move(transfer)); // the newest at the end
        if (transfers.size() > std::size_t(kTransfersMax)) {
            // A complete one is only kept to know it again, one with gaps can still be asked for.
            const auto last = std::prev(transfers.end());
            const auto done = std::find_if(transfers.begin(), last, [](const Transfer& t) { return t.done; });
            transfers.erase(done != last ? done : transfers.begin());
        }
        if (file && callback) {
            callback(*file);
        }
    }

    void feed(const float* x, std::size_t n) {
        front(x, n, bands.real(), bands.imag());
        bands(samples);
        search();
        work();
        // Drop what no block and no search needs any more.
        std::ptrdiff_t keep = peakShare > 0.0 ? std::min(peak, searched) : searched;
        for (const Block& block : blocks) {
            keep = std::min(keep, std::ptrdiff_t(block.start));
        }
        keep -= std::ptrdiff_t(4) * Between::kTaps;
        if (keep > kBaseRate / 4) {
            for (CVec& band : samples) {
                band.erase(band.begin(), band.begin() + keep);
            }
            searched -= keep;
            peak -= keep;
            for (Block& block : blocks) {
                block.start -= double(keep);
            }
        }
    }

    Front front;
    Bands bands;
    CVec offsets; // turning of every segment for every frequency of the search
    Samples samples;
    std::ptrdiff_t searched = 0; // the next sample to look for a preamble at
    std::ptrdiff_t peak = 0;
    int peakBand = 0;
    double peakShare = 0.0; // 0 = none pending
    double peakOffset = 0.0;
    std::vector<Block> blocks;
    std::vector<Transfer> transfers;
    Status status;
    std::function<void(const File&)> callback;
};

Receiver::Receiver(double rateHz) : impl_(std::make_unique<Impl>(rateHz)) {}
Receiver::~Receiver() = default;

void Receiver::feed(const float* samples, std::size_t count) {
    constexpr std::size_t kPiece = 4'096;
    for (std::size_t at = 0; at < count; at += kPiece) {
        impl_->feed(samples + at, std::min(kPiece, count - at));
    }
}

void Receiver::reset() {
    impl_->front.reset();
    impl_->bands.reset();
    impl_->samples = {};
    impl_->searched = 0;
    impl_->peak = 0;
    impl_->peakShare = 0.0;
    impl_->blocks.clear();
}

Status Receiver::status() const {
    Status s = impl_->status;
    s.receiving = !impl_->blocks.empty();
    if (!impl_->transfers.empty()) {
        const Transfer& t = impl_->transfers.back();
        s.id = t.id;
        s.name = t.name().value_or("");
        s.callsign = t.callsign;
        s.bytes = t.total;
        s.missing = t.missing();
        s.bytesReceived = t.total;
        for (const Range& r : s.missing) {
            s.bytesReceived -= r.bytes;
        }
        s.fileDone = t.done;
    }
    return s;
}

Partial Receiver::partial() const {
    if (impl_->transfers.empty()) {
        return {};
    }
    const Transfer& t = impl_->transfers.back();
    if (t.done || !t.name()) {
        return {};
    }
    const int name = 1 + int(t.bytes[0]);
    const int end = t.have.back().from + t.have.back().bytes;
    Partial out{{t.bytes.begin() + name, t.bytes.begin() + end}, {}};
    for (const Range& r : t.missing()) {
        if (r.from < end) {
            out.missing.push_back({r.from - name, r.bytes});
        }
    }
    return out;
}

std::vector<Unfinished> Receiver::unfinished() const {
    std::vector<Unfinished> out;
    for (auto t = impl_->transfers.rbegin(); t != impl_->transfers.rend(); ++t) {
        if (!t->done) {
            out.push_back({t->id, t->name().value_or(""), t->total, t->missing(), t->stage});
        }
    }
    return out;
}

void Receiver::onFile(std::function<void(const File&)> callback) {
    impl_->callback = std::move(callback);
}

} // namespace styxmtr::dsp::datalink
