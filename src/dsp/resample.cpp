#include "core/numtext.h"
#include "dsp/resample.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>

// SSE2 belongs to every x86-64 processor, so no check at run time is needed.
// _M_X64 is also set for ARM64EC, where the intrinsics are only emulated.
#if (defined(_M_X64) && !defined(_M_ARM64EC)) || defined(__SSE2__)
#define STYXMTR_FIR_SSE2 1
#include <emmintrin.h>
#endif

namespace styxmtr::dsp {

// -- NCO ----------------------------------------------------------------------

Nco::Nco(double rateHz, double shiftHz) : rate_(rateHz) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    setShift(shiftHz);
}

void Nco::setShift(double hz) {
    const double limit = rate_ / 2.0;
    if (std::abs(hz) > limit) {
        throw std::invalid_argument("Verschiebung " + numtext::fixed(hz / 1000.0, 1) + " kHz liegt ausserhalb von +-" +
                                    numtext::fixed(limit / 1000.0, 1) + " kHz (halbe Abtastrate)");
    }
    shift_ = hz;
}

const CVec& Nco::rotation(double step, std::size_t size) {
    const auto key = std::make_pair(step, size);
    auto found = rotations_.find(key);
    if (found == rotations_.end()) {
        if (rotations_.size() >= 4) {
            rotations_.clear();
        }
        CVec table(size);
        for (std::size_t i = 0; i < size; ++i) {
            const cd value = std::exp(cd(0.0, step * double(i)));
            table[i] = cf(static_cast<float>(value.real()), static_cast<float>(value.imag()));
        }
        found = rotations_.emplace(key, std::move(table)).first;
    }
    return found->second;
}

std::pair<double, double> Nco::advance(std::size_t size) {
    const double step = 2.0 * kPi * shift_ / rate_;
    const double phase = phase_;
    phase_ = std::fmod(phase + step * double(size), 2.0 * kPi);
    if (phase_ < 0) {
        phase_ += 2.0 * kPi; // Python's % is never negative
    }
    return {phase, step};
}

CVec Nco::operator()(const CVec& block) {
    if (block.empty()) {
        return block;
    }
    const auto [phase, step] = advance(block.size());
    const cd start64 = std::exp(cd(0.0, phase));
    const cf start(static_cast<float>(start64.real()), static_cast<float>(start64.imag()));
    const CVec& table = rotation(step, block.size());
    CVec out(block.size());
    for (std::size_t i = 0; i < block.size(); ++i) {
        out[i] = block[i] * table[i];
        out[i] *= start;
    }
    return out;
}

// -- FIR ------------------------------------------------------------------------

// The compiler must not reorder float additions and therefore computes the plain
// loop value by value; the four partial sums have to be written out.
void firPoint(const float* taps, const float* re, const float* im, std::size_t size, float& outRe, float& outIm) {
    float ar = 0.0f;
    float ai = 0.0f;
    std::size_t j = 0;
#ifdef STYXMTR_FIR_SSE2
    __m128 sumRe = _mm_setzero_ps();
    __m128 sumIm = _mm_setzero_ps();
    for (; j + 4 <= size; j += 4) {
        const __m128 tap = _mm_loadu_ps(taps + j);
        sumRe = _mm_add_ps(sumRe, _mm_mul_ps(tap, _mm_loadu_ps(re + j)));
        sumIm = _mm_add_ps(sumIm, _mm_mul_ps(tap, _mm_loadu_ps(im + j)));
    }
    alignas(16) float partRe[4];
    alignas(16) float partIm[4];
    _mm_store_ps(partRe, sumRe);
    _mm_store_ps(partIm, sumIm);
    ar = (partRe[0] + partRe[1]) + (partRe[2] + partRe[3]);
    ai = (partIm[0] + partIm[1]) + (partIm[2] + partIm[3]);
#endif
    for (; j < size; ++j) {
        ar += taps[j] * re[j];
        ai += taps[j] * im[j];
    }
    outRe = ar;
    outIm = ai;
}

// -- Decimator -------------------------------------------------------------------

std::vector<int> splitFactors(int n) {
    std::vector<int> out;
    int rest = n;
    for (int f : {7, 5, 4, 3, 2}) {
        while (rest % f == 0) {
            out.push_back(f);
            rest /= f;
        }
    }
    if (rest == 1 && !out.empty()) {
        return out;
    }
    return n == 1 ? std::vector<int>{1} : std::vector<int>{};
}

std::vector<int> planStages(double rateHz, double targetHz) {
    const int most = static_cast<int>(std::floor(rateHz / targetHz));
    if (most < 1) {
        throw std::invalid_argument("Abtastrate liegt schon unter der Zielrate");
    }
    for (int total = most; total > 0; --total) {
        const auto stages = splitFactors(total);
        if (!stages.empty()) {
            return stages;
        }
    }
    return {1};
}

Decimator::Decimator(double rateHz, double targetHz, double finalCutoffHz, double transition)
    : rateIn_(rateHz), stages_(planStages(rateHz, targetHz)) {
    build(finalCutoffHz, transition);
}

Decimator::Decimator(double rateHz, std::vector<int> stages, double finalCutoffHz, double transition)
    : rateIn_(rateHz), stages_(std::move(stages)) {
    build(finalCutoffHz, transition);
}

namespace {
std::atomic<int> contractStages{0};
} // namespace

ContractStages::ContractStages() {
    ++contractStages;
}

ContractStages::~ContractStages() {
    --contractStages;
}

bool ContractStages::on() {
    return contractStages.load() > 0;
}

// An intermediate stage only has to keep the output band of the whole decimator
// (0 to half the final rate) free of aliases: everything above it is removed by
// the stages after it. Its transition may therefore run from that band up to
// where the first alias would land on it (newRate - band), instead of only the
// last fifth below its own Nyquist limit. The Blackman-Harris lowpass needs
// about 4/3 of the width windowTaps is given, hence the factor 1.5. At 768 kS/s
// to 48 kS/s the first stage shrinks from 241 to 49 taps (measured on 17 Dec
// 2026: 2.5 instead of 0.8 % of a core per chain). The old width stays when it is
// the larger one.
void Decimator::build(double finalCutoffHz, double transition) {
    double outRate = rateIn_;
    for (const int factor : stages_) {
        if (factor >= 1) {
            outRate /= factor;
        }
    }
    const double keptBand = outRate / 2.0;
    double rate = rateIn_;
    for (std::size_t i = 0; i < stages_.size(); ++i) {
        const int factor = stages_[i];
        if (factor < 1) {
            throw std::invalid_argument("Stufenfaktor " + std::to_string(factor) + " ist unbrauchbar");
        }
        if (factor == 1) {
            continue;
        }
        const double newRate = rate / factor;
        const bool last = i == stages_.size() - 1;
        double cutoff = last ? finalCutoffHz : newRate / 2.0 * (1.0 - transition);
        if (cutoff >= newRate / 2.0) {
            throw std::invalid_argument("Grenzfrequenz liegt nicht unter der neuen Nyquistgrenze");
        }
        double width = newRate / 2.0 - cutoff;
        if (!last && !ContractStages::on()) {
            const double free = (newRate - 2.0 * keptBand) / 1.5;
            if (free > width) {
                width = free;
                cutoff = newRate / 2.0; // in the middle between kept band and first alias
            }
        }
        const DVec h = lowpass(cutoff, rate, windowTaps(width, rate));
        Stage stage;
        stage.factor = factor;
        stage.taps.resize(h.size());
        for (std::size_t j = 0; j < h.size(); ++j) {
            stage.taps[j] = static_cast<float>(h[h.size() - 1 - j]);
        }
        stage.re.assign(h.size() - 1, 0.0f);
        stage.im.assign(h.size() - 1, 0.0f);
        firs_.push_back(std::move(stage));
        rate = newRate;
    }
    rateOut_ = rate;
}

double Decimator::delayIn() const {
    double delay = 0.0;
    double factor = 1.0;
    for (const Stage& stage : firs_) {
        delay += (double(stage.taps.size()) - 1.0) / 2.0 * factor;
        factor *= stage.factor;
    }
    return delay;
}

void Decimator::reset() {
    for (Stage& stage : firs_) {
        std::fill(stage.re.begin(), stage.re.end(), 0.0f);
        std::fill(stage.im.begin(), stage.im.end(), 0.0f);
        stage.phase = 0;
    }
}

CVec Decimator::operator()(const CVec& block) {
    if (block.empty()) {
        return {};
    }
    FVec inRe(block.size());
    FVec inIm(block.size());
    for (std::size_t i = 0; i < block.size(); ++i) {
        inRe[i] = block[i].real();
        inIm[i] = block[i].imag();
    }
    for (Stage& s : firs_) {
        const std::size_t keep = s.taps.size() - 1;
        const std::size_t n = inRe.size();
        s.re.resize(keep);
        s.im.resize(keep);
        s.re.insert(s.re.end(), inRe.begin(), inRe.end());
        s.im.insert(s.im.end(), inIm.begin(), inIm.end());
        FVec outRe;
        FVec outIm;
        const std::size_t L = s.taps.size();
        for (std::size_t i = static_cast<std::size_t>(s.phase); i < n; i += static_cast<std::size_t>(s.factor)) {
            float ar = 0.0f;
            float ai = 0.0f;
            firPoint(s.taps.data(), s.re.data() + i, s.im.data() + i, L, ar, ai);
            outRe.push_back(ar);
            outIm.push_back(ai);
        }
        // History: keep the last `keep` samples.
        FVec newRe(s.re.end() - static_cast<std::ptrdiff_t>(keep), s.re.end());
        FVec newIm(s.im.end() - static_cast<std::ptrdiff_t>(keep), s.im.end());
        s.re.swap(newRe);
        s.im.swap(newIm);
        s.phase = static_cast<int>(
            ((static_cast<long long>(s.phase) - static_cast<long long>(n)) % s.factor + s.factor) % s.factor);
        inRe.swap(outRe);
        inIm.swap(outIm);
        if (inRe.empty()) {
            break;
        }
    }
    CVec out(inRe.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = cf(inRe[i], inIm[i]);
    }
    return out;
}

// -- Fractional-rate resampler ----------------------------------------------------

FractionalResampler::FractionalResampler(double rateInHz, double rateOutHz, int half, int phases)
    : step_(rateInHz / rateOutHz), half_(half), phases_(phases), pos_(double(half)) {
    const DVec window = hanning(2 * half + 2);
    kernel_.resize(static_cast<std::size_t>(phases));
    for (int p = 0; p < phases; ++p) {
        const double fraction = double(p) / phases;
        DVec row(static_cast<std::size_t>(2 * half));
        double sum = 0.0;
        for (int k = 0; k < 2 * half; ++k) {
            const double n = double(-half + 1 + k);
            row[static_cast<std::size_t>(k)] = sinc(n - fraction) * window[static_cast<std::size_t>(k + 1)];
            sum += row[static_cast<std::size_t>(k)];
        }
        for (double& v : row) {
            v /= sum;
        }
        kernel_[static_cast<std::size_t>(p)] = std::move(row);
    }
    hist_.assign(static_cast<std::size_t>(2 * half), cd(0.0, 0.0));
}

void FractionalResampler::reset() {
    std::fill(hist_.begin(), hist_.end(), cd(0.0, 0.0));
    pos_ = double(half_);
}

CVec FractionalResampler::operator()(const CVec& block) {
    if (block.empty()) {
        return {};
    }
    CDVec data(hist_);
    for (const cf& v : block) {
        data.emplace_back(v.real(), v.imag());
    }
    const double limit = double(data.size()) - half_;
    // np.arange(pos, limit, step): count = ceil((limit - pos) / step)
    const double span = limit - pos_;
    const std::size_t count = span > 0 ? static_cast<std::size_t>(std::ceil(span / step_)) : 0;
    const std::size_t histSize = static_cast<std::size_t>(2 * half_);
    if (count == 0) {
        hist_.assign(data.end() - static_cast<std::ptrdiff_t>(histSize), data.end());
        pos_ -= double(block.size());
        return {};
    }
    CVec out(count);
    double last = pos_;
    for (std::size_t i = 0; i < count; ++i) {
        const double where = pos_ + double(i) * step_;
        last = where;
        const auto whole = static_cast<long long>(std::floor(where));
        const double fraction = where - double(whole);
        const int phase = std::min(static_cast<int>(fraction * phases_), phases_ - 1);
        const DVec& k = kernel_[static_cast<std::size_t>(phase)];
        cd acc(0.0, 0.0);
        for (int j = 0; j < 2 * half_; ++j) {
            acc += data[static_cast<std::size_t>(whole - half_ + 1 + j)] * k[static_cast<std::size_t>(j)];
        }
        out[i] = cf(static_cast<float>(acc.real()), static_cast<float>(acc.imag()));
    }
    pos_ = last + step_ - double(block.size());
    hist_.assign(data.end() - static_cast<std::ptrdiff_t>(histSize), data.end());
    return out;
}

} // namespace styxmtr::dsp
