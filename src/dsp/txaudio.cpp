#include "dsp/txaudio.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "core/numtext.h"
#include "base/log.h"

namespace styxmtr::dsp {

namespace {

std::string hz(double value) {
    return numtext::fixed(value, 0);
}

std::string known(const std::map<std::string, Passband>& bands) {
    std::string out;
    for (const auto& entry : bands) {
        out += (out.empty() ? "" : ", ") + entry.first;
    }
    return out;
}

// Keeps only the real part of a convolution computed in complex (float32).
FVec realFir(Fir& fir, const FVec& x) {
    CVec in(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        in[i] = cf(x[i], 0.0f);
    }
    const CVec y = fir(in);
    FVec out(y.size());
    for (std::size_t i = 0; i < y.size(); ++i) {
        out[i] = y[i].real();
    }
    return out;
}

// Like y * python_float in numpy: the factor becomes float32.
void scale(FVec& y, double gain) {
    const auto g = static_cast<float>(gain);
    for (float& v : y) {
        v *= g;
    }
}

} // namespace

const std::map<std::string, Passband>& txBandwidths() {
    static const std::map<std::string, Passband> bands = {
        {"wide", {100.0, 2'900.0}},
        {"mid", {300.0, 2'700.0}},
        {"narrow", {500.0, 2'500.0}},
    };
    return bands;
}

std::optional<std::string> checkPassband(double lowHz, double highHz) {
    if (highHz <= lowHz) {
        return "die obere Kante " + hz(highHz) + " Hz muss über der unteren " + hz(lowHz) + " Hz liegen";
    }
    if (lowHz < kMinPassbandLowHz) {
        return "die untere Kante " + hz(lowHz) + " Hz liegt unter " + hz(kMinPassbandLowHz) +
               " Hz. Dort ist keine Sprache mehr, und die Flanke des Seitenbandfilters wird doppelt so breit wie "
               "die Kante";
    }
    if (highHz - lowHz < kMinPassbandWidthHz) {
        return hz(highHz - lowHz) + " Hz Bandbreite ist zu schmal für Sprache (mindestens " + hz(kMinPassbandWidthHz) +
               " Hz)";
    }
    return std::nullopt;
}

TxAudioChain::TxAudioChain(double rateHz, const TxAudioSettings& s)
    : rate_(rateHz), passbands_(txBandwidths()), transition_(s.transitionHz), attenuation_(s.attenuationDb),
      compressor_(rateHz, s.compLevel), clipper_(s.limitDbfs), limiter_(s.limitDbfs), clipDb_(s.clipDb),
      highpassHz_(s.highpassHz), presenceDb_(s.presenceDb) {
    for (const auto& [name, edges] : s.passbands) {
        if (passbands_.count(name) == 0) {
            throw std::invalid_argument("unbekannte Sendebandbreite '" + name + "', bekannt: " + known(passbands_));
        }
        if (const auto why = checkPassband(edges.first, edges.second)) {
            throw std::invalid_argument("Sendebandbreite '" + name + "': " + *why);
        }
        passbands_[name] = edges;
    }
    buildHighpass();
    buildPresence();
    setBandwidth(s.bandwidth);
}

double TxAudioChain::lowestLowHz() const {
    double low = passbands_.begin()->second.first;
    for (const auto& entry : passbands_) {
        low = std::min(low, entry.second.first);
    }
    return low;
}

double TxAudioChain::effectiveLowHz() const {
    return std::max(highpassHz_, passbandHz().first);
}

bool TxAudioChain::overBandplan() const {
    const auto [low, high] = passbandHz();
    return high - low > kBandplanLimitHz;
}

void TxAudioChain::setClip(double db) {
    if (db < 0.0) {
        throw std::invalid_argument("clip_db darf nicht negativ sein");
    }
    clipDb_ = db;
}

void TxAudioChain::setBandwidth(const std::string& bandwidth) {
    if (passbands_.count(bandwidth) == 0) {
        throw std::invalid_argument("unbekannte Sendebandbreite '" + bandwidth + "', bekannt: " + known(passbands_));
    }
    bandwidth_ = bandwidth;
    buildBandpass();
}

void TxAudioChain::setPassband(double lowHz, double highHz, const std::string& bandwidth) {
    const std::string name = bandwidth.empty() ? bandwidth_ : bandwidth;
    if (passbands_.count(name) == 0) {
        throw std::invalid_argument("unbekannte Sendebandbreite '" + name + "', bekannt: " + known(passbands_));
    }
    if (const auto why = checkPassband(lowHz, highHz)) {
        throw std::invalid_argument(*why);
    }
    passbands_[name] = {lowHz, highHz};
    if (name == bandwidth_) {
        buildBandpass();
    }
}

void TxAudioChain::setHighpass(double hzValue) {
    if (!std::isfinite(hzValue) || hzValue < 0.0) {
        throw std::invalid_argument("der Hochpass braucht 0 Hz (aus) oder eine Frequenz darueber");
    }
    highpassHz_ = hzValue;
    buildHighpass();
}

void TxAudioChain::setPresence(double db) {
    presenceDb_ = db;
    buildPresence();
}

void TxAudioChain::buildBandpass() {
    const auto [low, high] = passbands_.at(bandwidth_);
    const int taps = kaiserTaps(transition_, rate_, attenuation_);
    bp_ = std::make_unique<Fir>(bandpass(low, high, rate_, taps, "kaiser", kaiserBeta(attenuation_)));
    if (high - low > kBandplanLimitHz) {
        log::warning(log::kRig, "Sendebandbreite " + bandwidth_ + " ist " + hz(high - low) + " Hz breit (" + hz(low) +
                                    " bis " + hz(high) +
                                    " Hz) - der Bandplan des QO-100-Schmalbandtransponders erlaubt höchstens " +
                                    hz(kBandplanLimitHz) + " Hz");
    }
    // Two highpasses in series, and the higher one wins. We report it, we do not change it.
    if (highpassHz_ > low + 1e-9) {
        log::warning(log::kRig, "Der Hochpass vor dem Kompressor steht auf " + hz(highpassHz_) +
                                    " Hz und damit über der unteren Kante der Stufe " + bandwidth_ + " (" + hz(low) +
                                    " Hz) - gesendet wird ab " + hz(highpassHz_) + " Hz, nicht ab " + hz(low) + " Hz");
    }
}

void TxAudioChain::buildHighpass() {
    if (highpassHz_ <= 0.0) {
        hp_.reset(); // off: no filter and none of its delay
        return;
    }
    const int taps = kaiserTaps(transition_, rate_, attenuation_);
    hp_ = std::make_unique<Fir>(highpass(highpassHz_, rate_, taps, "kaiser", kaiserBeta(attenuation_)));
}

// Boost between 1 and 3 kHz: Dirac impulse plus a scaled bandpass.
void TxAudioChain::buildPresence() {
    if (std::abs(presenceDb_) < 0.01) {
        presence_.reset();
        return;
    }
    const int taps = kaiserTaps(300.0, rate_, 40.0);
    DVec kernel = bandpass(kPresenceLowHz, kPresenceHighHz, rate_, taps, "kaiser", kaiserBeta(40.0));
    const double gain = std::pow(10.0, presenceDb_ / 20.0) - 1.0;
    for (double& v : kernel) {
        v *= gain;
    }
    kernel[(kernel.size() - 1) / 2] += 1.0;
    presence_ = std::make_unique<Fir>(kernel);
}

void TxAudioChain::reset() {
    for (Fir* stage : {hp_.get(), presence_.get(), bp_.get()}) {
        if (stage != nullptr) {
            stage->reset();
        }
    }
    compressor_.reset();
    limiter_.reset();
}

FVec TxAudioChain::operator()(const FVec& audio) {
    if (audio.empty()) {
        return {};
    }
    crestInDb = crestFactorDb(audio);
    FVec y = hp_ ? realFir(*hp_, audio) : audio;
    if (presence_) {
        y = realFir(*presence_, y);
    }
    y = compressor_(y);
    if (y.empty()) {
        return {};
    }
    // Clipper: drive into it on purpose; the bandpass removes the harmonics.
    if (clipDb_ != 0.0 && !clipOnEnvelope) {
        scale(y, std::pow(10.0, clipDb_ / 20.0));
    }
    y = clipper_(y);
    scale(y, std::pow(10.0, -kBandpassHeadroomDb / 20.0));
    y = realFir(*bp_, y);
    // The safety limiter: the bandpass has raised the peaks again.
    y = limiter_(y);
    crestOutDb = crestFactorDb(y);
    return y;
}

} // namespace styxmtr::dsp
