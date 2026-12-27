#include "dsp/modulator.h"

#include <algorithm>
#include <stdexcept>

#include "dsp/channel.h"
#include "dsp/npy.h"

namespace styxmtr::dsp {

const std::vector<std::string>& txModes() {
    static const std::vector<std::string> modes = {"USB", "LSB", "CW", "AM", "FM"};
    return modes;
}

bool isTxMode(const std::string& mode) {
    const auto& modes = txModes();
    return std::find(modes.begin(), modes.end(), mode) != modes.end();
}

bool isCarrierMode(const std::string& mode) {
    return mode == "AM" || mode == "FM";
}

int sidebandTaps(double lowHz, double rateHz, double attenuationDb) {
    if (lowHz <= 0) {
        throw std::invalid_argument("die untere Bandkante muss grösser als 0 Hz sein");
    }
    return kaiserTaps(2.0 * lowHz, rateHz, attenuationDb);
}

// -- SSB -------------------------------------------------------------------------

SsbModulator::SsbModulator(double rateHz, const std::string& mode, double lowHz, double attenuationDb)
    : rate_(rateHz), low_(lowHz) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    const int taps = sidebandTaps(lowHz, rateHz, attenuationDb);
    upper_ = bandpassComplex(0.0, rateHz / 2.0, rateHz, taps, "kaiser", kaiserBeta(attenuationDb));
    for (cd& v : upper_) {
        v *= kAnalyticGain;
    }
    setMode(mode);
}

void SsbModulator::setMode(const std::string& mode) {
    if (mode != "USB" && mode != "LSB") {
        throw std::invalid_argument("'" + mode + "' ist keine SSB-Betriebsart (USB oder LSB)");
    }
    mode_ = mode;
    kernel_ = upper_;
    if (mode == "LSB") {
        for (cd& v : kernel_) {
            v = std::conj(v);
        }
    }
    spectra_.clear();
}

CVec SsbModulator::operator()(const FVec& audio) {
    if (audio.empty()) {
        return {};
    }
    const std::size_t keep = kernel_.size() - 1;
    if (tail_.size() != keep) {
        tail_.assign(keep, cd(0.0, 0.0));
    }
    const std::size_t total = keep + audio.size();
    const std::size_t nfft = std::size_t(1) << npy::ceilLog2(double(total));
    DVec data(nfft, 0.0);
    for (std::size_t i = 0; i < keep; ++i) {
        data[i] = tail_[i].real();
    }
    std::copy(audio.begin(), audio.end(), data.begin() + std::ptrdiff_t(keep));
    for (std::size_t i = 0; i < keep; ++i) {
        tail_[i] = cd(data[total - keep + i], 0.0);
    }
    auto it = spectra_.find(nfft);
    if (it == spectra_.end()) {
        it = spectra_.emplace(nfft, fft(kernel_, nfft)).first;
    }
    // The audio is real: the upper half of its spectrum mirrors the lower one.
    const CDVec half = rfft(data);
    CDVec spectrum(nfft);
    for (std::size_t i = 0; i < nfft; ++i) {
        spectrum[i] = (i < half.size() ? half[i] : std::conj(half[nfft - i])) * it->second[i];
    }
    const CDVec y = ifft(spectrum);
    CVec out(audio.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        const cd& v = y[keep + i];
        out[i] = cf(float(v.real()), float(v.imag()));
    }
    return out;
}

// -- CW --------------------------------------------------------------------------

CwKeyer::CwKeyer(double rateHz, double riseS) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    if (riseS <= 0) {
        throw std::invalid_argument("die Flankenzeit muss grösser als 0 sein");
    }
    steps_ = int(std::max(1L, pyRound(riseS * rateHz)));
    curve_.resize(std::size_t(steps_) + 1);
    for (int i = 0; i <= steps_; ++i) {
        curve_[std::size_t(i)] = 0.5 * (1.0 - std::cos(kPi * double(i) / double(steps_)));
    }
}

void CwKeyer::reset() {
    pos_ = 0;
    down_ = true;
    edges_.clear();
}

void CwKeyer::keyAt(bool on, std::int64_t at) {
    if (at < produced_) {
        ++late_;
        at = produced_;
    }
    // Insert after all edges at the same sample: the order of the reports counts.
    const auto where = std::upper_bound(edges_.begin(), edges_.end(), at,
                                        [](std::int64_t v, const auto& edge) { return v < edge.first; });
    edges_.insert(where, {at, on});
}

FVec CwKeyer::operator()(std::size_t samples) {
    FVec out(samples);
    for (std::size_t i = 0; i < samples; ++i) {
        while (!edges_.empty() && edges_.front().first <= produced_) {
            down_ = !edges_.front().second;
            edges_.pop_front();
        }
        pos_ = std::clamp(pos_ + (down_ ? -1LL : 1LL), 0LL, (long long)steps_);
        out[i] = float(curve_[std::size_t(pos_)]);
        ++produced_;
    }
    return out;
}

// -- AM --------------------------------------------------------------------------

CVec AmModulator::operator()(const FVec& audio) const {
    CVec out(audio.size());
    for (std::size_t i = 0; i < audio.size(); ++i) {
        const double a = std::clamp(double(audio[i]), -1.0, 1.0);
        out[i] = cf(float(0.5 * (1.0 + a)), 0.0f);
    }
    return out;
}

// -- FM --------------------------------------------------------------------------

namespace {

constexpr double kFmLowpassEdgeHz = 500.0;

// np.mod on float32: remainder with the sign of the divisor.
float pyModF(float a, float b) {
    float m = std::fmod(a, b);
    if (m != 0.0f && ((m < 0.0f) != (b < 0.0f))) {
        m += b;
    }
    return m;
}

} // namespace

FmModulator::FmModulator(double rateHz, double deviationHz)
    : rate_(rateHz), deviation_(deviationHz), preEmphasis_(emphasisTaps(rateHz, true, kFmEmphasisTauS)),
      lowpass_(lowpass(kFmAudioHighHz + kFmLowpassEdgeHz / 2.0, rateHz, kaiserTaps(kFmLowpassEdgeHz, rateHz, 60.0),
                       "kaiser", kaiserBeta(60.0))) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    if (deviationHz <= 0) {
        throw std::invalid_argument("der Hub muss grösser als 0 sein");
    }
}

void FmModulator::setDeviation(double deviationHz) {
    if (deviationHz != kFmDeviationHz && deviationHz != kFmDeviationNarrowHz) {
        throw std::invalid_argument("FM-Hub nur 2500 oder 5000 Hz");
    }
    deviation_ = deviationHz;
}

void FmModulator::reset() {
    preEmphasis_.reset();
    lowpass_.reset();
    phase_ = 0.0;
}

// Everything in float32, as in numpy 2: Python numbers are "weak" and take on
// the array's type; cumsum runs sequentially.
CVec FmModulator::operator()(const FVec& audio) {
    if (audio.empty()) {
        return {};
    }
    CVec in(audio.size());
    for (std::size_t i = 0; i < audio.size(); ++i) {
        in[i] = cf(audio[i], 0.0f);
    }
    const CVec emphasized = preEmphasis_(in);
    CVec limited(emphasized.size());
    for (std::size_t i = 0; i < emphasized.size(); ++i) {
        limited[i] = cf(std::clamp(emphasized[i].real(), -1.0f, 1.0f), 0.0f);
    }
    const CVec tone = lowpass_(limited);
    const auto k = static_cast<float>(2.0 * kPi * deviation_ / rate_);
    const auto start = static_cast<float>(phase_);
    CVec out(tone.size());
    float sum = 0.0f;
    float phase = start;
    for (std::size_t i = 0; i < tone.size(); ++i) {
        sum += k * tone[i].real();
        phase = start + sum;
        out[i] = cf(std::cos(phase), std::sin(phase));
    }
    phase_ = double(pyModF(phase, static_cast<float>(2.0 * kPi)));
    return out;
}

} // namespace styxmtr::dsp
