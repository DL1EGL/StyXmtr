#include "dsp/mmbeacon.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <map>

#include "dsp/filters.h"
#include "dsp/npy.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::dsp::mmbeacon {

namespace {

using hsframe::kRingThreshold;

double nowWall() {
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// np.interp with arbitrary sample points (ascending).
using npy::interp;

// np.unwrap with period 2 pi.
std::vector<double> unwrap(const std::vector<double>& p) {
    std::vector<double> out(p.size());
    if (p.empty()) {
        return out;
    }
    out[0] = p[0];
    double correction = 0.0;
    for (std::size_t i = 1; i < p.size(); ++i) {
        const double dd = p[i] - p[i - 1];
        double ddmod = std::fmod(dd + kPi, 2 * kPi);
        if (ddmod < 0) {
            ddmod += 2 * kPi;
        }
        ddmod -= kPi;
        if (ddmod == -kPi && dd > 0) {
            ddmod = kPi;
        }
        double fix = ddmod - dd;
        if (std::abs(dd) < kPi) {
            fix = 0.0;
        }
        correction += fix;
        out[i] = p[i] + correction;
    }
    return out;
}

// x ** n for integer n like numpy (npy_cpow): binary, by repeated multiplication.
cd integerPower(cd x, int n) {
    cd result(1.0, 0.0);
    cd p = x;
    for (int mask = 1;; mask <<= 1) {
        if ((n & mask) != 0) {
            result = result * p;
        }
        if (n < (mask << 1)) {
            break;
        }
        p = p * p;
    }
    return result;
}

double abs2(const cd& z) {
    const double a = std::hypot(z.real(), z.imag());
    return a * a;
}

double angle(const cd& z) {
    return std::atan2(z.imag(), z.real());
}

// np.convolve(a, v, "same") in float32 (complex64 with a float32 kernel).
CVec convolveSame(const CVec& a, const std::vector<float>& v) {
    const auto n = long(a.size());
    const auto m = long(v.size());
    const long nLeft = m / 2;
    CVec out(a.size());
    for (long j = 0; j < n; ++j) {
        cf acc(0.0f, 0.0f);
        for (long i = 0; i < m; ++i) {
            const long idx = j - nLeft + i;
            if (idx >= 0 && idx < n) {
                const float tap = v[std::size_t(m - 1 - i)];
                acc += cf(a[std::size_t(idx)].real() * tap, a[std::size_t(idx)].imag() * tap);
            }
        }
        out[std::size_t(j)] = acc;
    }
    return out;
}

// Moving sum with equal weights (np.convolve with np.ones(m) * w, "same").
template <typename T>
std::vector<T> boxSame(const std::vector<T>& a, long m, double w) {
    const auto n = long(a.size());
    const long nLeft = m / 2;
    std::vector<T> out(a.size());
    for (long j = 0; j < n; ++j) {
        T acc{};
        const long from = std::max(0L, j - nLeft);
        const long to = std::min(n, j - nLeft + m);
        for (long idx = from; idx < to; ++idx) {
            acc += a[std::size_t(idx)] * w;
        }
        out[std::size_t(j)] = acc;
    }
    return out;
}

std::vector<double> symbolPositions(const CVec& x, double sps, int block = kTimingBlock) {
    const auto span = static_cast<std::size_t>(pyRound(double(block) * sps));
    const std::size_t count = x.size() / span;
    if (count < 1) {
        return {};
    }
    // Phase per block, referred to the continuous time axis.
    std::vector<cd> rot(span);
    for (std::size_t n = 0; n < span; ++n) {
        const double ph = (-2.0 * kPi * double(n)) * (1.0 / sps);
        rot[n] = cd(std::cos(ph), std::sin(ph));
    }
    std::vector<double> phase(count);
    for (std::size_t k = 0; k < count; ++k) {
        cd acc(0.0, 0.0);
        for (std::size_t n = 0; n < span; ++n) {
            const cf v = x[k * span + n];
            const float a = std::hypot(v.real(), v.imag());
            acc += double(a * a) * rot[n];
        }
        const double sh = ((-2.0 * kPi * double(k)) * double(span)) * (1.0 / sps);
        phase[k] = angle(acc * cd(std::cos(sh), std::sin(sh)));
    }
    const std::vector<double> unwrapped = unwrap(phase);
    std::vector<double> eps(count);
    std::vector<double> centers(count);
    for (std::size_t k = 0; k < count; ++k) {
        eps[k] = unwrapped[k] / (-2.0 * kPi);
        centers[k] = double(k) * block + block / 2.0;
    }
    const auto symbols = static_cast<long>(double(count * span) / sps);
    std::vector<double> pos;
    for (long k = 0; k < symbols; ++k) {
        const double p = (double(k) + interp(double(k), centers, eps)) * sps;
        if (p >= 1 && p < double(x.size()) - 3) {
            pos.push_back(p);
        }
    }
    return pos;
}

// Cubic (Catmull-Rom) between the samples, in float32 like numpy.
CVec interpolate(const CVec& x, const std::vector<double>& pos) {
    CVec out(pos.size());
    for (std::size_t k = 0; k < pos.size(); ++k) {
        const auto i = static_cast<std::size_t>(std::floor(pos[k]));
        const auto mu = static_cast<float>(pos[k] - double(i));
        const cf xm1 = x[i - 1];
        const cf x0 = x[i];
        const cf x1 = x[i + 1];
        const cf x2 = x[i + 2];
        const cf a0 = -0.5f * xm1 + 1.5f * x0 - 1.5f * x1 + 0.5f * x2;
        const cf a1 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const cf a2 = -0.5f * xm1 + 0.5f * x1;
        out[k] = ((a0 * mu + a1) * mu + a2) * mu + x0;
    }
    return out;
}

// Normalised to mean power 1, sliding (matching how APSK8 is laid out in liquid-dsp).
CDVec normalize(const CVec& z, int window = kNormalizeWindow) {
    std::vector<double> power(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        const float a = std::hypot(z[i].real(), z[i].imag());
        power[i] = double(a * a);
    }
    const std::vector<double> smooth = boxSame(power, window, 1.0 / window);
    CDVec out(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        out[i] = npy::divide(cd(z[i].real(), z[i].imag()), std::sqrt(std::max(smooth[i], 1e-20)));
    }
    return out;
}

cd seventh(const cd& z) {
    const double mag = std::hypot(z.real(), z.imag());
    if (!(mag > kRingThreshold)) {
        return cd(0.0, 0.0);
    }
    return integerPower(npy::divide(z, std::max(mag, 1e-20)), 7);
}

// Residual frequency per sub-block: sample points (symbol) and values (Hz), unwrapped.
std::optional<std::pair<std::vector<double>, std::vector<double>>> frequencyTrack(const CDVec& z) {
    CDVec w(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        w[i] = seventh(z[i]);
    }
    constexpr std::size_t nfft = std::size_t(1) << 16;
    const std::vector<double> freqs = npy::fftfreq(nfft, 1.0 / kBaud);
    const DVec window = hanning(kFreqBlock);
    std::vector<double> centers;
    std::vector<double> values;
    const std::size_t last = z.size() > std::size_t(kFreqBlock) ? z.size() - kFreqBlock : 0;
    for (std::size_t start = 0; start <= last; start += kFreqHop) {
        const std::size_t size = std::min<std::size_t>(kFreqBlock, w.size() - std::min(start, w.size()));
        CDVec piece(size);
        for (std::size_t i = 0; i < size; ++i) {
            piece[i] = w[start + i] * window[i];
        }
        const CDVec bins = fft(piece, nfft);
        std::vector<double> spec(nfft);
        for (std::size_t i = 0; i < nfft; ++i) {
            spec[i] = std::hypot(bins[i].real(), bins[i].imag());
        }
        const std::size_t best = npy::argmax(spec);
        if (spec[best] < kFreqMinPeak * npy::median(spec)) {
            continue;
        }
        centers.push_back(double(start) + double(size) / 2.0);
        values.push_back(freqs[best] / 7.0);
    }
    if (values.empty()) {
        return std::nullopt;
    }
    const double ambiguity = kBaud / 7.0;
    for (std::size_t i = 1; i < values.size(); ++i) {
        values[i] -= ambiguity * std::nearbyint((values[i] - values[i - 1]) / ambiguity);
    }
    return std::pair(centers, values);
}

// Phase from the moving-average 7th power (weighted by the magnitude).
CDVec phaseCorrect(const CDVec& z, int window = kPhaseWindow) {
    CDVec w(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        w[i] = seventh(z[i]) * std::hypot(z[i].real(), z[i].imag());
    }
    const CDVec smooth = boxSame(w, window, 1.0);
    std::vector<double> ph(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        ph[i] = angle(smooth[i]);
    }
    const std::vector<double> unwrapped = unwrap(ph);
    CDVec out(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        const double p = unwrapped[i] / 7.0;
        out[i] = z[i] * cd(std::cos(-p), std::sin(-p));
    }
    return out;
}

std::pair<CDVec, std::vector<double>> symbols(const CVec& x, double sps, const std::vector<float>& taps) {
    const CVec filtered = convolveSame(x, taps);
    std::vector<double> pos = symbolPositions(filtered, sps);
    return {normalize(interpolate(filtered, pos)), pos};
}

std::vector<std::pair<int, int>> findHeaders(const std::vector<std::uint8_t>& pts) {
    if (pts.size() < 8) {
        return {};
    }
    std::map<std::size_t, std::pair<int, int>> hits; // position -> (rotation, errors)
    for (int steps = 0; steps < 7; ++steps) {
        const std::vector<std::uint8_t> header = hsframe::rotate(hsframe::headerPoints(), steps);
        for (std::size_t k = 0; k + 8 <= pts.size(); ++k) {
            int errors = 0;
            for (std::size_t i = 0; i < 8; ++i) {
                errors += pts[k + i] != header[i] ? 1 : 0;
            }
            if (errors <= kMaxHeaderErrors) {
                const auto it = hits.find(k);
                if (it == hits.end() || errors < it->second.second) {
                    hits[k] = {steps, errors};
                }
            }
        }
    }
    std::vector<std::pair<int, int>> out;
    for (const auto& [k, hit] : hits) {
        out.emplace_back(int(k), hit.first);
    }
    return out;
}

} // namespace

std::vector<float> rrcTaps(double sps, double beta, int span) {
    const auto half = static_cast<long>(std::ceil(span * sps));
    std::vector<double> h;
    const double special = 1.0 / (4.0 * beta);
    for (long k = -half; k <= half; ++k) {
        const double t = double(k) / sps;
        double v = 0.0;
        if (std::abs(t) < 1e-9) {
            v = 1.0 - beta + 4.0 * beta / kPi;
        } else if (std::abs(std::abs(t) - special) < 1e-9) {
            v = beta / std::sqrt(2.0) *
                ((1 + 2 / kPi) * std::sin(kPi / (4 * beta)) + (1 - 2 / kPi) * std::cos(kPi / (4 * beta)));
        } else {
            const double q = 4 * beta * t;
            v = (std::sin(kPi * t * (1 - beta)) + 4 * beta * t * std::cos(kPi * t * (1 + beta))) /
                (kPi * t * (1 - q * q));
        }
        h.push_back(v);
    }
    std::vector<double> squares(h.size());
    for (std::size_t i = 0; i < h.size(); ++i) {
        squares[i] = h[i] * h[i];
    }
    const double norm = std::sqrt(npy::pairwiseSum(squares.data(), squares.size()));
    std::vector<float> out(h.size());
    for (std::size_t i = 0; i < h.size(); ++i) {
        out[i] = static_cast<float>(h[i] / norm);
    }
    return out;
}

// Where the beacon sits in the baseband, to within a few tens of Hz: via its bandwidth.
std::optional<double> coarseOffset(const CVec& x, double rateHz) {
    if (x.size() < std::size_t(kCoarseNfft)) {
        return std::nullopt;
    }
    const std::size_t count = x.size() / kCoarseNfft;
    const DVec window = hanning(kCoarseNfft);
    std::vector<double> sum(kCoarseNfft, 0.0);
    for (std::size_t s = 0; s < count; ++s) {
        CDVec seg(kCoarseNfft);
        for (std::size_t i = 0; i < std::size_t(kCoarseNfft); ++i) {
            const cf v = x[s * kCoarseNfft + i];
            seg[i] = cd(v.real(), v.imag()) * window[i];
        }
        const CDVec bins = fft(seg, kCoarseNfft);
        for (std::size_t i = 0; i < std::size_t(kCoarseNfft); ++i) {
            const double p = abs2(bins[i]);
            sum[i] = s == 0 ? p : sum[i] + p;
        }
    }
    const std::vector<double> rawFreqs = npy::fftfreq(kCoarseNfft, 1.0 / rateHz);
    std::vector<double> psd(kCoarseNfft);
    std::vector<double> freqs(kCoarseNfft);
    for (std::size_t j = 0; j < std::size_t(kCoarseNfft); ++j) {
        const std::size_t source = (j + kCoarseNfft / 2) % kCoarseNfft;
        psd[j] = sum[source] / double(count);
        freqs[j] = rawFreqs[source];
    }
    const double step = rateHz / kCoarseNfft;
    const long width = pyRound(kBaud * (1.0 + kRrcBeta) / step);
    const std::vector<double> sums = boxSame(psd, width, 1.0);
    std::size_t best = 0;
    double bestValue = -std::numeric_limits<double>::infinity();
    std::vector<double> inner;
    for (std::size_t j = 0; j < psd.size(); ++j) {
        if (std::abs(freqs[j]) <= kCoarseSearchHz && sums[j] > bestValue) {
            bestValue = sums[j];
            best = j;
        }
        if (std::abs(freqs[j]) <= kCutoffHz) {
            inner.push_back(psd[j]);
        }
    }
    const double inside = sums[best] / double(width);
    const double floor = npy::median(inner);
    if (inside < kCoarseMinRatio * floor) {
        return std::nullopt;
    }
    return freqs[best];
}

BlockResult demodulate(const CVec& xIn, double rateHz) {
    BlockResult result;
    CVec x = xIn;
    // First coarse via the spectrum, then fine via the 7th power.
    const double coarse = coarseOffset(x, rateHz).value_or(0.0);
    if (coarse != 0.0) {
        const double k0 = -2.0 * kPi * coarse;
        for (std::size_t i = 0; i < x.size(); ++i) {
            const double ph = (k0 * double(i)) * (1.0 / rateHz);
            x[i] *= cf(static_cast<float>(std::cos(ph)), static_cast<float>(std::sin(ph)));
        }
    }
    const double sps = rateHz / kBaud;
    const std::vector<float> taps = rrcTaps(sps);
    auto [z, pos] = symbols(x, sps, taps);
    std::optional<std::pair<std::vector<double>, std::vector<double>>> track;
    if (z.size() > std::size_t(kFreqBlock / 2)) {
        track = frequencyTrack(z);
    }
    if (!track) {
        return result;
    }
    // Second pass: remove the offset before the matched filter.
    const auto [centers, freqs] = *track;
    double cumulative = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        cumulative += interp(double(i) / sps, centers, freqs);
        const double ph = (-2.0 * kPi * cumulative) * (1.0 / rateHz);
        x[i] *= cf(static_cast<float>(std::cos(ph)), static_cast<float>(std::sin(ph)));
    }
    std::tie(z, pos) = symbols(x, sps, taps);
    const auto second = frequencyTrack(z);
    if (second) {
        double cum = 0.0;
        for (std::size_t i = 0; i < z.size(); ++i) {
            cum += interp(double(i), second->first, second->second);
            const double ph = (-2.0 * kPi * cum) * (1.0 / kBaud);
            z[i] *= cd(std::cos(ph), std::sin(ph));
        }
    }
    result.freqHz = coarse + npy::median(freqs);
    const CDVec y = phaseCorrect(z);
    std::vector<std::uint8_t> pts(y.size());
    std::vector<double> margins(y.size());
    std::vector<double> errs(y.size());
    std::vector<float> refs(y.size());
    const double step = 2 * kPi / 7;
    for (std::size_t i = 0; i < y.size(); ++i) {
        const double mag = std::hypot(y[i].real(), y[i].imag());
        const double ang = angle(y[i]);
        const long ring = ((long(std::nearbyint(ang / (2 * kPi / 7))) % 7) + 7) % 7;
        pts[i] = mag < kRingThreshold ? 0 : std::uint8_t(ring + 1);
        const double tangential = (step / 2 - std::abs(ang - std::nearbyint(ang / step) * step)) * mag;
        const double radial = std::abs(mag - kRingThreshold);
        margins[i] = mag < kRingThreshold ? radial : std::min(tangential, radial);
        const cf ref = hsframe::points()[pts[i]];
        errs[i] = abs2(y[i] - cd(ref.real(), ref.imag()));
        const float r = std::hypot(ref.real(), ref.imag());
        refs[i] = r * r;
    }
    const double err = npy::mean(errs);
    if (err > 0) {
        // numpy computes mean(|ref|**2) in float32.
        result.merDb = 10 * std::log10(double(npy::meanF(refs)) / err);
    }
    int takenUntil = -1;
    for (const auto& [k, steps] : findHeaders(pts)) {
        ++result.candidates;
        if (k < takenUntil || k + hsframe::kFrameSymbols > int(pts.size())) {
            continue;
        }
        const std::vector<std::uint8_t> span(pts.begin() + k, pts.begin() + k + hsframe::kFrameSymbols);
        const std::vector<double> spanMargins(margins.begin() + k, margins.begin() + k + hsframe::kFrameSymbols);
        std::optional<hsframe::Frame> frame = hsframe::decodeFrame(hsframe::rotate(span, -steps), &spanMargins);
        if (!frame) {
            continue;
        }
        frame->symbol = k;
        result.frames.emplace_back(pos[std::size_t(k)], *frame);
        takenUntil = k + hsframe::kFrameSymbols;
    }
    return result;
}

// -- Receiver -----------------------------------------------------------------------

Receiver::Receiver(double rateHz, FrameSink sink, bool synchronous)
    : rate_(rateHz), sink_(std::move(sink)), synchronous_(synchronous), nco_(rateHz),
      decimator_(rateHz, kTargetRateHz, kCutoffHz), outRate_(decimator_.rateOut()),
      block_(std::size_t(kBlockS * outRate_)), overlap_(std::size_t(kOverlapS * outRate_)) {}

Receiver::~Receiver() {
    stop();
}

void Receiver::feed(const CVec& iq, double shiftHz) {
    if (std::abs(shiftHz) > rate_ / 2.0 - kEdgeGuardHz) {
        inBand_ = false;
        inBandFlag_ = false;
        pause();
        return;
    }
    inBand_ = true;
    active_ = true;
    inBandFlag_ = true;
    activeFlag_ = true;
    nco_.setShift(shiftHz);
    const CVec base = decimator_(nco_(iq));
    if (base.empty()) {
        return;
    }
    held_.insert(held_.end(), base.begin(), base.end());
    if (held_.size() >= block_ + overlap_) {
        handOver();
    }
}

void Receiver::pause() {
    if (!active_ && held_.empty()) {
        return;
    }
    active_ = false;
    activeFlag_ = false;
    held_.clear();
    ++epoch_;
    start_ = 0;
}

void Receiver::handOver() {
    CVec data;
    data.swap(held_);
    held_.assign(data.end() - std::ptrdiff_t(overlap_), data.end());
    const std::int64_t start = start_;
    start_ += std::int64_t(data.size() - overlap_);
    if (synchronous_) {
        process(epoch_, start, data);
        return;
    }
    if (!thread_.joinable()) {
        thread_ = std::thread([this] { run(); });
    }
    std::lock_guard lock(queueMutex_);
    if (queue_.size() >= 2) {
        std::lock_guard stats(mutex_);
        ++droppedBlocks_;
        return;
    }
    queue_.push_back({epoch_, start, std::move(data)});
    queueReady_.notify_one();
}

void Receiver::run() {
    while (true) {
        Job job;
        {
            std::unique_lock lock(queueMutex_);
            queueReady_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
            if (stopping_) {
                return;
            }
            job = std::move(queue_.front());
            queue_.pop_front();
        }
        try {
            process(job.epoch, job.start, job.data);
        } catch (const std::exception& error) {
            log::warning(log::kRig, std::string("Multimedia-Bake: Block nicht auszuwerten: ") + error.what());
        }
    }
}

std::vector<hsframe::Frame> Receiver::process(std::int64_t epoch, std::int64_t start, const CVec& data) {
    const auto began = std::chrono::steady_clock::now();
    const BlockResult result = [&] {
        const threads::BackgroundScope background; // not while holding mutex_ below
        return demodulate(data, outRate_);
    }();
    std::vector<hsframe::Frame> fresh;
    {
        std::lock_guard lock(mutex_);
        if (epoch != seenEpoch_) {
            // After a break the baseband count starts over.
            seenEpoch_ = epoch;
            reportedUntil_ = -1.0;
        }
        for (const auto& [local, frame] : result.frames) {
            const double where = double(start) + local;
            // Frames in the overlapping part arrive twice; each is reported
            // only the first time.
            if (where < reportedUntil_) {
                continue;
            }
            reportedUntil_ = where + hsframe::kFrameSymbols * outRate_ / kBaud / 2;
            fresh.push_back(frame);
        }
        ++blocks_;
        candidates_ += result.candidates;
        merDb_ = result.merDb;
        freqHz_ = result.freqHz;
        if (!fresh.empty()) {
            lastFrameAt_ = nowWall();
        }
        computeS_ += std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    }
    if (sink_) {
        for (const hsframe::Frame& frame : fresh) {
            sink_(frame);
        }
    }
    return fresh;
}

void Receiver::stop() {
    {
        std::lock_guard lock(queueMutex_);
        stopping_ = true;
    }
    queueReady_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
}

ReceiverStatus Receiver::status() const {
    std::lock_guard lock(mutex_);
    ReceiverStatus s;
    s.inBand = inBandFlag_;
    s.active = activeFlag_;
    if (lastFrameAt_) {
        s.lastFrameAgeS = nowWall() - *lastFrameAt_;
    }
    s.synced = s.lastFrameAgeS && *s.lastFrameAgeS < kSyncHoldS;
    s.merDb = merDb_;
    s.freqHz = freqHz_;
    s.blocks = blocks_;
    s.droppedBlocks = droppedBlocks_;
    s.candidates = candidates_;
    s.computeS = std::nearbyint(computeS_ * 100.0) / 100.0;
    return s;
}

} // namespace styxmtr::dsp::mmbeacon
