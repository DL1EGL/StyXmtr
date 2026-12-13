#include "dsp/pskcal.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/numtext.h"
#include "dsp/beacontext.h"
#include "dsp/resample.h"

namespace styxmtr::dsp {

namespace pskcal {

namespace {

// Index 0 is the padding of short callsigns.
constexpr char kAlphabet[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-";
constexpr int kAlphabetSize = int(sizeof(kAlphabet)) - 1;

int symbolOf(char c) {
    for (int i = 1; i < kAlphabetSize; ++i) {
        if (kAlphabet[i] == c) {
            return i;
        }
    }
    return -1;
}

void appendBits(std::vector<std::uint8_t>& out, unsigned value, int bits) {
    for (int i = bits - 1; i >= 0; --i) {
        out.push_back(std::uint8_t((value >> unsigned(i)) & 1U));
    }
}

unsigned readBits(const std::vector<std::uint8_t>& bits, std::size_t& at, int count) {
    unsigned value = 0;
    for (int i = 0; i < count; ++i) {
        value = (value << 1U) | (bits[at++] & 1U);
    }
    return value;
}

std::vector<std::uint8_t> packBytes(const std::vector<std::uint8_t>& bits, std::size_t count) {
    std::vector<std::uint8_t> bytes(count / 8, 0);
    for (std::size_t i = 0; i < count; ++i) {
        bytes[i / 8] = std::uint8_t((bytes[i / 8] << 1U) | (bits[i] & 1U));
    }
    return bytes;
}

} // namespace

const std::array<int, kCodeChips>& code() {
    // m-sequence of x^5 + x^3 + 1: two-valued autocorrelation (31, -1).
    static const std::array<int, kCodeChips> chips = [] {
        std::array<int, kCodeChips> out{};
        unsigned state = 0x1F;
        for (int i = 0; i < kCodeChips; ++i) {
            const unsigned bit = state & 1U;
            out[std::size_t(i)] = bit != 0U ? -1 : 1;
            const unsigned feedback = (state ^ (state >> 3U)) & 1U;
            state = (state >> 1U) | (feedback << 4U);
        }
        return out;
    }();
    return chips;
}

const std::array<int, kSyncPeriods>& syncPattern() {
    // Barker 13, negated: after a preamble of equal signs its sidelobes stay low.
    static const std::array<int, kSyncPeriods> sync = {-1, -1, -1, -1, -1, 1, 1, -1, -1, 1, -1, 1, -1};
    return sync;
}

std::string normalizeCallsign(const std::string& callsign) {
    std::string out;
    for (char c : callsign) {
        if (c >= 'a' && c <= 'z') {
            c = char(c - 'a' + 'A');
        }
        if (symbolOf(c) > 0 && int(out.size()) < kCallsignChars) {
            out.push_back(c);
        }
    }
    return out;
}

std::vector<std::uint8_t> payloadBits(const std::string& callsign, int run) {
    const std::string call = normalizeCallsign(callsign);
    std::vector<std::uint8_t> bits;
    bits.reserve(kPayloadBits);
    for (int i = 0; i < kCallsignChars; ++i) {
        appendBits(bits, i < int(call.size()) ? unsigned(symbolOf(call[std::size_t(i)])) : 0U, 6);
    }
    appendBits(bits, unsigned(run) & 0x0FU, kRunBits);
    const std::uint16_t crc = beacontext::crc16CcittFalse(packBytes(bits, bits.size()));
    appendBits(bits, crc, 16);
    return bits;
}

std::optional<Payload> parsePayload(const std::vector<std::uint8_t>& bits) {
    if (int(bits.size()) != kPayloadBits) {
        return std::nullopt;
    }
    const std::size_t dataBits = std::size_t(kPayloadBits - 16);
    std::size_t at = dataBits;
    if (beacontext::crc16CcittFalse(packBytes(bits, dataBits)) != readBits(bits, at, 16)) {
        return std::nullopt;
    }
    Payload out;
    at = 0;
    for (int i = 0; i < kCallsignChars; ++i) {
        const unsigned symbol = readBits(bits, at, 6);
        if (symbol >= unsigned(kAlphabetSize)) {
            return std::nullopt;
        }
        out.callsign.push_back(kAlphabet[symbol]);
    }
    while (!out.callsign.empty() && out.callsign.back() == ' ') {
        out.callsign.pop_back();
    }
    out.run = int(readBits(bits, at, kRunBits));
    return out;
}

std::vector<int> periodSigns(const std::string& callsign, int run) {
    std::vector<int> signs(std::size_t(kPreamblePeriods), 1);
    int sign = 1;
    for (int d : syncPattern()) {
        sign *= d;
        signs.push_back(sign);
    }
    for (std::uint8_t bit : payloadBits(callsign, run)) {
        sign *= bit != 0U ? -1 : 1;
        signs.push_back(sign);
    }
    return signs;
}

namespace {

// Root raised cosine at time t (in chips).
double rrc(double t) {
    const double b = kRolloff;
    if (std::abs(t) < 1e-9) {
        return 1.0 - b + 4.0 * b / kPi;
    }
    if (std::abs(std::abs(t) - 1.0 / (4.0 * b)) < 1e-9) {
        return b / std::sqrt(2.0) *
               ((1.0 + 2.0 / kPi) * std::sin(kPi / (4.0 * b)) + (1.0 - 2.0 / kPi) * std::cos(kPi / (4.0 * b)));
    }
    const double num = std::sin(kPi * t * (1.0 - b)) + 4.0 * b * t * std::cos(kPi * t * (1.0 + b));
    const double den = kPi * t * (1.0 - (4.0 * b * t) * (4.0 * b * t));
    return num / den;
}

constexpr double kHalfSpan = kPulseSpanChips / 2.0;

} // namespace

DVec pulse(double rateHz) {
    const double perChip = rateHz / kChipRateHz;
    const int half = int(std::floor(kHalfSpan * perChip));
    DVec taps;
    taps.reserve(std::size_t(2 * half + 1));
    const double peak = rrc(0.0);
    for (int n = -half; n <= half; ++n) {
        taps.push_back(rrc(double(n) / perChip) / peak);
    }
    return taps;
}

double frameS() {
    return (double(kFramePeriods) * kCodeChips + kPulseSpanChips) / kChipRateHz;
}

DVec baseband(double rateHz, const std::string& callsign, int run) {
    const std::vector<int> signs = periodSigns(callsign, run);
    const auto& chips = code();
    const int totalChips = kFramePeriods * kCodeChips;
    const auto samples = std::size_t(std::lround(frameS() * rateHz));
    DVec base(samples, 0.0);
    for (std::size_t n = 0; n < samples; ++n) {
        // Time in chips, chip 0 of the first period at kHalfSpan.
        const double t = double(n) * kChipRateHz / rateHz - kHalfSpan;
        const int first = std::max(0, int(std::ceil(t - kHalfSpan)));
        const int last = std::min(totalChips - 1, int(std::floor(t + kHalfSpan)));
        double v = 0.0;
        for (int i = first; i <= last; ++i) {
            v += double(signs[std::size_t(i / kCodeChips)] * chips[std::size_t(i % kCodeChips)]) * rrc(t - double(i));
        }
        base[n] = v;
    }
    return base;
}

FVec audio(double rateHz, const std::string& callsign, int run) {
    const DVec base = baseband(rateHz, callsign, run);
    const std::size_t samples = base.size();
    FVec out(samples);
    double peak = 0.0;
    DVec wave(samples);
    for (std::size_t n = 0; n < samples; ++n) {
        wave[n] = base[n] * std::cos(2.0 * kPi * kSubcarrierHz * double(n) / rateHz);
        peak = std::max(peak, std::abs(wave[n]));
    }
    for (std::size_t n = 0; n < samples; ++n) {
        out[n] = float(peak > 0.0 ? wave[n] / peak : 0.0);
    }
    return out;
}

} // namespace pskcal

namespace {

using namespace pskcal;

// The rate the search works at: four samples per chip.
constexpr double kWorkRateHz = 4'000.0;
constexpr double kWorkCutoffHz = 1'800.0;
// A segment covers this much on either side of its centre.
constexpr double kSegmentHalfHz = 1'000.0;
// The coarse sum runs over windows as long as the preamble, every quarter preamble.
constexpr int kWindowBlocks = kPreamblePeriods;
constexpr int kWindowStep = kPreamblePeriods / 4;
constexpr double kMinSyncScore = 0.5;
// A weak echo is not read but compared with the payload that was sent: this
// many of the 80 bits must agree. Another station's frame, or noise, agrees in
// about 40 (standard deviation 4.5), so 64 is more than five sigma away.
constexpr int kMinPayloadMatches = 64;
// Below this the preamble is no carrier but noise; the weakest real echo the
// coarse search finds lies at about 18 dBHz (weakEchoSweep).
constexpr double kMinCn0DbHz = 12.0;

std::string hz(double value, int digits = 1) {
    return numtext::fixed(value, digits) + " Hz";
}

// One period of the shaped code, periodic, at the work rate: chip 0 at sample 0.
CDVec periodReference(int length) {
    const auto& chips = code();
    CDVec ref(std::size_t(length), cd(0.0, 0.0));
    const double perChip = kWorkRateHz / kChipRateHz;
    const int reach = kPulseSpanChips;
    for (int n = 0; n < length; ++n) {
        const double t = double(n) / perChip;
        double v = 0.0;
        for (int i = -reach; i < kCodeChips + reach; ++i) {
            const int c = ((i % kCodeChips) + kCodeChips) % kCodeChips;
            const double d = t - double(i);
            if (std::abs(d) <= kHalfSpan) {
                v += double(chips[std::size_t(c)]) * rrc(d);
            }
        }
        ref[std::size_t(n)] = cd(v, 0.0);
    }
    return ref;
}

// Narrowband excision: a code of 31 chips only wins 15 dB against a carrier,
// so a strong carrier or voice next to the echo would ruin the payload. In
// short Hann-windowed spectra (overlap 1/2, which adds up to one) every bin far
// above the median of its surroundings is cut out. The spread echo is smooth
// over those surroundings, however strong it is, a line is not. The bins are
// about as wide as the line spacing of the periodic preamble (32 Hz), so its
// comb does not stand out as lines of its own.
constexpr std::size_t kExciseBlock = 128;
constexpr std::size_t kExciseReach = 8; // bins on each side, about 250 Hz
constexpr double kExciseAboveMedian = 20.0;

CVec excise(const CVec& x) {
    const std::size_t n = kExciseBlock;
    const std::size_t hop = n / 2;
    DVec window(n);
    for (std::size_t i = 0; i < n; ++i) {
        window[i] = 0.5 * (1.0 - std::cos(2.0 * kPi * double(i) / double(n)));
    }
    std::vector<cd> out(x.size(), cd(0.0, 0.0));
    CDVec block(n);
    DVec power(n);
    for (std::ptrdiff_t start = -std::ptrdiff_t(hop); start < std::ptrdiff_t(x.size()); start += std::ptrdiff_t(hop)) {
        for (std::size_t i = 0; i < n; ++i) {
            const std::ptrdiff_t at = start + std::ptrdiff_t(i);
            const cf v = at >= 0 && at < std::ptrdiff_t(x.size()) ? x[std::size_t(at)] : cf(0.0f, 0.0f);
            block[i] = cd(v.real(), v.imag()) * window[i];
        }
        CDVec spectrum = fft(block, n);
        for (std::size_t k = 0; k < n; ++k) {
            power[k] = std::norm(spectrum[k]);
        }
        DVec sorted = power;
        std::nth_element(sorted.begin(), sorted.begin() + std::ptrdiff_t(n / 2), sorted.end());
        const double globalLimit = kExciseAboveMedian * sorted[n / 2];
        bool cut = false;
        DVec around(2 * kExciseReach + 1);
        for (std::size_t k = 0; k < n; ++k) {
            if (power[k] <= globalLimit) {
                continue; // cheap: most bins do not even reach the global line
            }
            for (std::size_t j = 0; j < around.size(); ++j) {
                around[j] = power[(k + n - kExciseReach + j) % n];
            }
            std::nth_element(around.begin(), around.begin() + std::ptrdiff_t(kExciseReach), around.end());
            if (power[k] > kExciseAboveMedian * around[kExciseReach]) {
                // The bin and its neighbours: the window spreads a line over three.
                for (std::size_t j : {(k + n - 1) % n, k, (k + 1) % n}) {
                    spectrum[j] = cd(0.0, 0.0);
                }
                cut = true;
            }
        }
        const CDVec back = cut ? ifft(spectrum) : block;
        for (std::size_t i = 0; i < n; ++i) {
            const std::ptrdiff_t at = start + std::ptrdiff_t(i);
            if (at >= 0 && at < std::ptrdiff_t(x.size())) {
                out[std::size_t(at)] += back[i];
            }
        }
    }
    CVec result(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        result[i] = cf(float(out[i].real()), float(out[i].imag()));
    }
    return result;
}

// The capture mixed by -shiftHz, brought down to the work rate and cleared of
// strong narrowband signals.
CVec toWork(const CVec& iq, double rateHz, double shiftHz, double& delayS) {
    CVec mixed(iq.size());
    const double step = -2.0 * kPi * shiftHz / rateHz;
    for (std::size_t i = 0; i < iq.size(); ++i) {
        const double phase = std::fmod(step * double(i), 2.0 * kPi);
        mixed[i] = iq[i] * cf(float(std::cos(phase)), float(std::sin(phase)));
    }
    Decimator decimator(rateHz, kWorkRateHz, kWorkCutoffHz);
    delayS = decimator.delayIn() / rateHz;
    CVec work = decimator(mixed);
    // The decimator divides by whole numbers only: 51.2 kHz (0.768 MS/s / 15)
    // ends at 4.27 kHz instead of 4 kHz, and one code period would no longer
    // be `length` samples. The rest is done by a fractional resampler.
    if (std::abs(decimator.rateOut() - kWorkRateHz) > 1e-6 * kWorkRateHz) {
        constexpr int kHalf = 8;
        FractionalResampler exact(decimator.rateOut(), kWorkRateHz, kHalf);
        delayS += double(kHalf) / decimator.rateOut();
        work = exact(work);
    }
    return excise(work);
}

struct Coarse {
    double prominenceDb = -std::numeric_limits<double>::infinity();
    double peak = 0.0;        // raw correlation power
    bool passes = false;      // prominence at least minProminenceDb
    double frequencyHz = 0.0; // in the baseband of the capture
    int lag = 0;              // code phase in work samples, 0 .. length-1
};

// Frequencies of the hypotheses: (m + h/2) bins around the segment centre.
Coarse coarseSearch(const CVec& iq, double rateHz, const PskEchoOptions& o, int length, const CDVec& refSpectrum) {
    Coarse best;
    const double bin = kWorkRateHz / double(length);
    const int maxM = int(std::ceil(kSegmentHalfHz / bin));
    const int hypotheses = 2 * maxM + 1;
    const int segments = int(std::ceil(std::max(0.0, o.searchHz - kSegmentHalfHz) / (2.0 * kSegmentHalfHz)));
    for (int seg = -segments; seg <= segments; ++seg) {
        const double centre = o.expectedHz + 2.0 * kSegmentHalfHz * seg;
        double delay = 0.0;
        const CVec work = toWork(iq, rateHz, centre, delay);
        const int blocks = int(work.size()) / length;
        if (blocks < 1) {
            continue;
        }
        const int windows = blocks <= kWindowBlocks ? 1 : (blocks - kWindowBlocks + kWindowStep - 1) / kWindowStep + 1;
        // acc[window][h][m][lag]
        std::vector<float> acc(std::size_t(windows) * 2 * std::size_t(hypotheses) * std::size_t(length), 0.0f);
        const auto at = [&](int w, int h, int m, int lag) -> float& {
            return acc[((std::size_t(w) * 2 + std::size_t(h)) * std::size_t(hypotheses) + std::size_t(m + maxM)) *
                           std::size_t(length) +
                       std::size_t(lag)];
        };
        CDVec block(static_cast<std::size_t>(length));
        CDVec product(static_cast<std::size_t>(length));
        for (int b = 0; b < blocks; ++b) {
            const int wFirst = std::max(0, (b - kWindowBlocks + kWindowStep) / kWindowStep);
            const int wLast = std::min(windows - 1, b / kWindowStep);
            if (wFirst > wLast) {
                continue;
            }
            for (int h = 0; h < 2; ++h) {
                for (int n = 0; n < length; ++n) {
                    const cf v = work[std::size_t(b * length + n)];
                    const cd x(v.real(), v.imag());
                    block[std::size_t(n)] = h == 0 ? x : x * std::polar(1.0, -kPi * double(n) / double(length));
                }
                const CDVec spectrum = fft(block, std::size_t(length));
                for (int m = -maxM; m <= maxM; ++m) {
                    for (int k = 0; k < length; ++k) {
                        const int src = ((k + m) % length + length) % length;
                        product[std::size_t(k)] = spectrum[std::size_t(src)] * std::conj(refSpectrum[std::size_t(k)]);
                    }
                    const CDVec corr = ifft(product);
                    for (int lag = 0; lag < length; ++lag) {
                        const float power = float(std::norm(corr[std::size_t(lag)]));
                        for (int w = wFirst; w <= wLast; ++w) {
                            at(w, h, m, lag) += power;
                        }
                    }
                }
            }
        }
        // Each frequency hypothesis against the median over its own code
        // phases: at the right one that is noise (the code has hardly any
        // sidelobes), at a wrong one a loud echo is smeared over all phases,
        // and so is a carrier. A median over the whole window would contain
        // the loud echo itself, and a half-caught echo in the next segment
        // would then stand out more than the right one.
        std::vector<float> lags(static_cast<std::size_t>(length));
        for (int w = 0; w < windows; ++w) {
            for (int h = 0; h < 2; ++h) {
                for (int m = -maxM; m <= maxM; ++m) {
                    const double offset = (m + 0.5 * h) * bin;
                    if (std::abs(centre + offset - o.expectedHz) > o.searchHz + bin) {
                        continue;
                    }
                    for (int lag = 0; lag < length; ++lag) {
                        lags[std::size_t(lag)] = at(w, h, m, lag);
                    }
                    std::nth_element(lags.begin(), lags.begin() + length / 2, lags.end());
                    const double median = std::max(1e-30, double(lags[std::size_t(length / 2)]));
                    for (int lag = 0; lag < length; ++lag) {
                        const double v = at(w, h, m, lag);
                        const double prominence = 10.0 * std::log10(v / median);
                        // Among the candidates above the threshold the strongest
                        // correlation wins: shifted by the chip rate (1000 Hz) the
                        // code still correlates, and with a loud echo that
                        // neighbour reaches almost the same prominence. Below the
                        // threshold the prominence decides, for the reason given.
                        const bool passes = prominence >= o.minProminenceDb;
                        const bool better = passes != best.passes ? passes
                                            : passes              ? v > best.peak
                                                                  : prominence > best.prominenceDb;
                        if (!better) {
                            continue;
                        }
                        // Parabola through the neighbours half a bin away.
                        const auto neighbour = [&](int dir) -> double {
                            int hh = h;
                            int mm = m;
                            if (h == 0) {
                                hh = 1;
                                mm = dir < 0 ? m - 1 : m;
                            } else {
                                hh = 0;
                                mm = dir < 0 ? m : m + 1;
                            }
                            if (mm < -maxM || mm > maxM) {
                                return std::sqrt(v);
                            }
                            return std::sqrt(double(at(w, hh, mm, lag)));
                        };
                        const double y0 = neighbour(-1);
                        const double y1 = std::sqrt(v);
                        const double y2 = neighbour(1);
                        const double den = y0 - 2.0 * y1 + y2;
                        const double frac = den < 0.0 ? std::clamp(0.5 * (y0 - y2) / den, -0.5, 0.5) : 0.0;
                        best.prominenceDb = prominence;
                        best.peak = v;
                        best.passes = passes;
                        best.frequencyHz = centre + offset + frac * bin / 2.0;
                        best.lag = lag;
                    }
                }
            }
        }
    }
    return best;
}

// Despread period by period from `lag` on.
CDVec despread(const CVec& work, int lag, int length, const CDVec& ref) {
    CDVec symbols;
    for (std::size_t start = std::size_t(lag); start + std::size_t(length) <= work.size();
         start += std::size_t(length)) {
        cd sum(0.0, 0.0);
        for (int n = 0; n < length; ++n) {
            const cf v = work[start + std::size_t(n)];
            sum += cd(v.real(), v.imag()) * std::conj(ref[std::size_t(n)]);
        }
        symbols.push_back(sum);
    }
    return symbols;
}

// Frequency of a sequence of equal-sign symbols, one per period: first from the
// averaged phase step, then the rest from a straight line through the phases.
double toneHz(const CDVec& z) {
    if (z.size() < 2) {
        return 0.0;
    }
    cd step(0.0, 0.0);
    for (std::size_t p = 1; p < z.size(); ++p) {
        step += z[p] * std::conj(z[p - 1]);
    }
    const double first = std::arg(step) / (2.0 * kPi * kPeriodS);
    DVec phase(z.size());
    double previous = 0.0;
    for (std::size_t p = 0; p < z.size(); ++p) {
        double a = std::arg(z[p] * std::polar(1.0, -2.0 * kPi * first * double(p) * kPeriodS));
        if (p > 0) {
            while (a - previous > kPi) {
                a -= 2.0 * kPi;
            }
            while (a - previous < -kPi) {
                a += 2.0 * kPi;
            }
        }
        phase[p] = a;
        previous = a;
    }
    const double n = double(z.size());
    double sx = 0.0;
    double sy = 0.0;
    double sxx = 0.0;
    double sxy = 0.0;
    for (std::size_t p = 0; p < z.size(); ++p) {
        const double x = double(p) * kPeriodS;
        sx += x;
        sy += phase[p];
        sxx += x * x;
        sxy += x * phase[p];
    }
    const double slope = (n * sxy - sx * sy) / std::max(1e-30, n * sxx - sx * sx);
    return first + slope / (2.0 * kPi);
}

PskEchoResult refuse(PskEchoResult r, std::string reason) {
    r.found = false;
    r.reason = std::move(reason);
    return r;
}

} // namespace

PskEchoResult findPskEcho(const CVec& iq, double rateHz, const PskEchoOptions& o) {
    PskEchoResult r;
    const int length = int(std::lround(kPeriodS * kWorkRateHz));
    if (double(iq.size()) / rateHz < frameS()) {
        return refuse(r, "Mitschnitt zu kurz für einen ganzen Rahmen");
    }
    const CDVec ref = periodReference(length);
    const CDVec refSpectrum = fft(ref, std::size_t(length));

    // 1. Coarse.
    const Coarse coarse = coarseSearch(iq, rateHz, o, length, refSpectrum);
    r.prominenceDb = coarse.prominenceDb;
    r.frequencyHz = coarse.frequencyHz;
    r.offsetHz = coarse.frequencyHz - o.expectedHz;
    if (!(coarse.prominenceDb >= o.minProminenceDb)) {
        return refuse(r, "Kein Echo gefunden: Korrelation " + numtext::fixed(coarse.prominenceDb, 1) +
                             " dB über dem Rauschen, verlangt sind " + numtext::fixed(o.minProminenceDb, 0) +
                             " dB. Mehr Tune-PWR hilft.");
    }

    // 2. Symbols at the best code phase (one sample either side tried as well).
    double delay = 0.0;
    const CVec work = toWork(iq, rateHz, coarse.frequencyHz, delay);
    CDVec symbols;
    int lag = coarse.lag;
    double bestEnergy = -1.0;
    for (int d = -2; d <= 2; ++d) {
        const int candidate = ((coarse.lag + d) % length + length) % length;
        CDVec s = despread(work, candidate, length, ref);
        std::vector<double> power(s.size());
        for (std::size_t p = 0; p < s.size(); ++p) {
            power[p] = std::norm(s[p]);
        }
        // The strongest preamble-long stretch decides.
        double energy = 0.0;
        double run = 0.0;
        for (std::size_t p = 0; p < power.size(); ++p) {
            run += power[p];
            if (p >= std::size_t(kPreamblePeriods)) {
                run -= power[p - std::size_t(kPreamblePeriods)];
            }
            energy = std::max(energy, run);
        }
        if (energy > bestEnergy) {
            bestEnergy = energy;
            lag = candidate;
            symbols = std::move(s);
        }
    }

    // 3. Frame: differential values, common rotation removed, then preamble and sync.
    const int count = int(symbols.size());
    if (count < kFramePeriods) {
        return refuse(r, "Mitschnitt zu kurz für einen ganzen Rahmen");
    }
    CDVec diff(std::size_t(count), cd(0.0, 0.0));
    for (int p = 1; p < count; ++p) {
        diff[std::size_t(p)] = symbols[std::size_t(p)] * std::conj(symbols[std::size_t(p - 1)]);
    }
    // The rotation from one period to the next, local: on the air it wanders
    // by several hertz within a second (transmit oscillator warming up, beacon
    // correction), so one value for the whole capture turns the later bits by
    // up to 90 degrees. From the squares of the neighbouring values (the sign
    // drops out), unwrapped so it runs on smoothly, then halved.
    constexpr int kRotationWindow = 6;
    DVec rotation(std::size_t(count), 0.0);
    {
        CDVec squares(std::size_t(count), cd(0.0, 0.0));
        for (int p = 1; p < count; ++p) {
            squares[std::size_t(p)] = diff[std::size_t(p)] * diff[std::size_t(p)];
        }
        double previous = 0.0;
        for (int p = 1; p < count; ++p) {
            cd sum(0.0, 0.0);
            for (int i = std::max(1, p - kRotationWindow); i <= std::min(count - 1, p + kRotationWindow); ++i) {
                sum += squares[std::size_t(i)];
            }
            double a = std::arg(sum);
            if (p > 1) {
                while (a - previous > kPi) {
                    a -= 2.0 * kPi;
                }
                while (a - previous < -kPi) {
                    a += 2.0 * kPi;
                }
            }
            previous = a;
            rotation[std::size_t(p)] = a / 2.0;
        }
    }
    DVec e(std::size_t(count), 0.0);
    for (int p = 1; p < count; ++p) {
        e[std::size_t(p)] = (diff[std::size_t(p)] * std::polar(1.0, -rotation[std::size_t(p)])).real();
    }
    // The rotation from the squares is only known up to half a turn: both
    // signs are tried, the preamble decides.
    const auto& sync = syncPattern();
    int bestQ = -1;
    double bestScore = -std::numeric_limits<double>::infinity();
    double bestNorm = 0.0;
    double bestSign = 1.0;
    for (int q = kPreamblePeriods; q + kSyncPeriods + kPayloadBits <= count; ++q) {
        double c = 0.0;
        double norm = 0.0;
        for (int i = 1; i < kPreamblePeriods; ++i) {
            c += e[std::size_t(q - i)];
            norm += std::abs(e[std::size_t(q - i)]);
        }
        for (int i = 0; i < kSyncPeriods; ++i) {
            c += double(sync[std::size_t(i)]) * e[std::size_t(q + i)];
            norm += std::abs(e[std::size_t(q + i)]);
        }
        // Normalised: the echo is not equally loud everywhere (its last
        // quarter second arrives louder once transmitting has stopped and the
        // receiver is no longer desensitised), and a raw sum would follow the
        // loud part instead of the pattern.
        const double score = norm > 0.0 ? std::abs(c) / norm : 0.0;
        if (score > bestScore) {
            bestScore = score;
            bestQ = q;
            bestNorm = norm;
            bestSign = c < 0.0 ? -1.0 : 1.0;
        }
    }
    if (bestSign < 0.0) {
        for (double& v : e) {
            v = -v;
        }
    }
    if (bestQ < 0 || bestNorm <= 0.0 || bestScore < kMinSyncScore) {
        return refuse(r, "Rahmen nicht gefunden: Präambel und Sync-Wort passen nicht (" +
                             numtext::fixed(bestQ < 0 || bestNorm <= 0.0 ? 0.0 : bestScore, 2) + ")");
    }
    const int p0 = bestQ - kPreamblePeriods;

    // 4. Fine: the despread preamble is a carrier.
    const CDVec preamble(symbols.begin() + p0, symbols.begin() + p0 + kPreamblePeriods);
    const double residual = toneHz(preamble);
    r.frequencyHz = coarse.frequencyHz + residual;
    r.offsetHz = r.frequencyHz - o.expectedHz;
    const int quarter = kPreamblePeriods / 4;
    double low = std::numeric_limits<double>::infinity();
    double high = -std::numeric_limits<double>::infinity();
    for (int k = 0; k < 4; ++k) {
        const CDVec part(preamble.begin() + k * quarter, preamble.begin() + (k + 1) * quarter);
        const double f = coarse.frequencyHz + toneHz(part) - o.expectedHz;
        r.quarterHz.push_back(f);
        low = std::min(low, f);
        high = std::max(high, f);
    }
    r.spreadHz = high - low;
    {
        // Signal power from neighbouring periods only, so that a carrier
        // whose phase wanders over the 1.5 s of the preamble (transmit
        // oscillator, beacon correction) still counts in full.
        cd neighbours(0.0, 0.0);
        double total = 0.0;
        for (std::size_t p = 0; p < preamble.size(); ++p) {
            total += std::norm(preamble[p]);
            if (p > 0) {
                neighbours += preamble[p] * std::conj(preamble[p - 1]);
            }
        }
        total /= double(preamble.size());
        const double signal = std::abs(neighbours) / std::max(1.0, double(preamble.size()) - 1.0);
        const double noise = std::max(total - signal, 1e-3 * total);
        r.cn0DbHz = 10.0 * std::log10(std::max(1e-30, signal) / std::max(1e-30, noise) / kPeriodS);
    }
    // A frame found in pure noise: preamble and sync passed by chance, but the
    // preamble carries no carrier.
    if (r.cn0DbHz < kMinCn0DbHz) {
        return refuse(r, "Kein Echo gefunden: nur Rauschen (C/N0 " + numtext::fixed(r.cn0DbHz, 0) +
                             " dBHz). Mehr Tune-PWR hilft.");
    }
    const double startS = (double(lag) + double(p0) * length) / kWorkRateHz - delay;
    r.delayS = startS - (o.txStartS + kPulseSpanChips / 2.0 / kChipRateHz);

    // 5. Payload: coherent first, the phase carried along by the decisions of
    // the last periods; differential as the fallback.
    std::vector<std::uint8_t> coherentBits;
    {
        constexpr int kMemory = 10;
        std::vector<int> decided;
        CDVec flat;
        // The carrier phase follows the local rotation from step 3.
        double carrier = 0.0;
        for (int p = p0; p < bestQ + kSyncPeriods + kPayloadBits; ++p) {
            if (p > p0) {
                carrier += rotation[std::size_t(p)];
            }
            const cd z = symbols[std::size_t(p)] * std::polar(1.0, -carrier);
            int t = 1;
            if (p >= bestQ) {
                cd reference(0.0, 0.0);
                for (int i = std::max(0, int(flat.size()) - kMemory); i < int(flat.size()); ++i) {
                    reference += double(decided[std::size_t(i)]) * flat[std::size_t(i)];
                }
                t = (z * std::conj(reference)).real() < 0.0 ? -1 : 1;
            }
            if (p >= bestQ + kSyncPeriods) {
                coherentBits.push_back(t * decided.back() < 0 ? 1 : 0);
            }
            decided.push_back(t);
            flat.push_back(z);
        }
    }
    std::vector<std::uint8_t> differentialBits;
    for (int i = 0; i < kPayloadBits; ++i) {
        differentialBits.push_back(e[std::size_t(bestQ + kSyncPeriods + i)] < 0.0 ? 1 : 0);
    }
    const std::string expected = normalizeCallsign(o.callsign);
    {
        const std::vector<std::uint8_t> sent = payloadBits(expected, o.run);
        const auto matches = [&](const std::vector<std::uint8_t>& bits) {
            int n = 0;
            for (std::size_t i = 0; i < sent.size() && i < bits.size(); ++i) {
                n += bits[i] == sent[i] ? 1 : 0;
            }
            return n;
        };
        r.payloadMatches = std::max(matches(coherentBits), matches(differentialBits));
    }
    std::optional<Payload> payload = parsePayload(coherentBits);
    if (!payload) {
        payload = parsePayload(differentialBits);
    }
    r.payloadByCrc = payload.has_value();
    if (o.decode) {
        if (!payload) {
            return refuse(r, "Rahmen gefunden, aber nicht lesbar (CRC falsch)");
        }
        r.callsign = payload->callsign;
        r.run = payload->run;
        r.found = true;
        return r;
    }
    if (!payload) {
        // Too weak to read without errors: compared with what was sent instead.
        if (r.payloadMatches < kMinPayloadMatches) {
            return refuse(r, "Rufzeichen im Echo nicht lesbar: " + std::to_string(r.payloadMatches) + " von " +
                                 std::to_string(kPayloadBits) + " Bits passen, verlangt sind " +
                                 std::to_string(kMinPayloadMatches) + ", C/N0 " + numtext::fixed(r.cn0DbHz, 0) +
                                 " dBHz. Mehr Tune-PWR hilft.");
        }
        payload = Payload{expected, o.run & 0x0F};
    }
    r.callsign = payload->callsign;
    r.run = payload->run;
    if (payload->callsign != expected) {
        return refuse(r, "Im Echo steht „" + payload->callsign + "“ statt „" + expected + "“");
    }
    if (payload->run != (o.run & 0x0F)) {
        return refuse(r, "Echo eines anderen Laufs (" + std::to_string(payload->run) + " statt " +
                             std::to_string(o.run & 0x0F) + ")");
    }
    if (r.delayS < o.delayMinS || r.delayS > o.delayMaxS) {
        return refuse(r, "Echo nach " + numtext::fixed(r.delayS, 2) + " s, erwartet " + numtext::fixed(o.delayMinS, 1) +
                             " bis " + numtext::fixed(o.delayMaxS, 1) + " s");
    }
    if (r.spreadHz > o.maxSpreadHz) {
        r.driftLimitHz = o.maxSpreadHz;
        return refuse(r, "Sendefrequenz wanderte während der Messung (" + hz(r.spreadHz) + ", erlaubt " +
                             hz(o.maxSpreadHz) + "). Messwert verworfen, bitte QTOC wiederholen.");
    }
    r.found = true;
    return r;
}

} // namespace styxmtr::dsp
