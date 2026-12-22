// The transmit chain: from the microphone (or the key) to the I/Q block for the Pluto.
// Port of plutotrx/dsp/txchain.py (the Python predecessor in the AdalmPluto project).
//
//     TX audio -> sideband -> (envelope) -> ALC -> upsampling + NCO -> limiter
//
// Tuning is done only via the NCO; the TX LO stays fixed. The chain does not key
// (the TxGuard does that) and repeats nothing: if there is not enough audio, fill
// returns zeros. The device rate must be an integer multiple of the audio rate
// (to within 2 Hz).
#pragma once

#include <chrono>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "core/config.h"
#include "dsp/alc.h"
#include "dsp/envelope.h"
#include "dsp/keyclock.h"
#include "dsp/limiter.h"
#include "dsp/modulator.h"
#include "dsp/resample.h"
#include "dsp/txaudio.h"
#include "dsp/types.h"
#include "dsp/upconv.h"

namespace styxmtr::dsp {

inline constexpr double kNcoUsableFraction = 0.8;
inline constexpr double kSignalMarginHz = 500.0;
inline constexpr double kRateToleranceHz = 2.0;
// CW: how far ahead of its due time an edge is placed on the sample grid (s).
inline constexpr double kCwPlaceAheadS = 0.05;
// CW: how far the clock may pull an edge away from its spacing to the previous edge (s);
// from kCwJumpS on, the edge jumps to the clock.
inline constexpr double kCwSlewS = 0.0001;
inline constexpr double kCwJumpS = 0.005;

// The speech chain settings from the configuration (TxAudioChain.from_config).
TxAudioSettings txAudioSettings(const core::Config& config);

class TxChain {
public:
    TxChain(double deviceRateHz, double loHz, const std::string& mode, const core::Config& config,
            double audioRateHz = 48'000.0);

    // One block of audio to I/Q: real in, complex out. In CW only the length
    // matters. bypassSpeech: bypass the speech chain (tuning signals).
    CVec operator()(const FVec& audio, bool bypassSpeech = false);
    // Tunes to a downlink frequency; returns the NCO shift. downlinkHz is where
    // the signal lands, offsetHz the TX offset compensation: the Pluto tunes to
    // downlinkHz + offsetHz, the band limits and the beacons are checked at
    // downlinkHz.
    double tune(double downlinkHz, double offsetHz = 0.0);
    double setLoHz(double loHz, bool retune = true);
    void setMode(const std::string& mode);
    void setBandwidth(const std::string& bandwidth);
    void setFmDeviation(double deviationHz) { fm_.setDeviation(deviationHz); }
    void setPassband(double lowHz, double highHz, const std::string& bandwidth = {});
    void key(bool on) { keyer_.key(on); }
    bool keyed() const { return keyer_.keyed(); }
    // CW: the envelope is fully down (the ramp after key release has finished).
    bool silent() const { return keyer_.silent(); }
    // CW with timestamp: the edge from instant t goes out delayS later, accurate to
    // the audio sample. It is placed as soon as the chain has an anchor (cwAnchor);
    // until then it waits.
    void keyAt(bool on, KeyClock::Clock::time_point t, double delayS);
    // Before each block the TX thread computes: the current time is `now`. Whatever
    // is still in the buffer goes out before the new block. CW only.
    void cwAnchor(KeyClock::Clock::time_point now);
    // Edges that arrived too late to be placed at their position.
    std::int64_t cwLate() const { return keyer_.late(); }
    void reset();

    // Put into the output buffer, and fetch exactly `samples` values, missing ones as zeros.
    std::size_t feed(const FVec& audio, bool bypassSpeech = false);
    CVec fill(std::size_t samples);
    std::size_t pending() const { return buffer_.size(); }
    std::int64_t underruns() const { return underruns_; }

    // Envelope peak (0 to 1) and ALC reduction in dB, then reset to zero.
    std::pair<double, double> readMeter();
    double latencyS() const;

    const std::string& mode() const { return mode_; }
    double downlinkHz() const { return downlinkHz_; }
    double loHz() const { return lo_; }
    double ncoShiftHz() const { return nco_.shift(); }
    double deviceRateHz() const { return deviceRate_; }
    double audioRateHz() const { return audioRate_; }
    TxAudioChain& audio() { return audio_; }
    const SsbModulator& modulator() const { return *modulator_; }
    const Interpolator& interpolator() const { return *interpolator_; }
    const Alc* alc() const { return alc_.get(); }
    // The frequency at the Pluto's output: on QO-100 the uplink, minus the
    // oscillator of an up-converter; on a direct band the displayed one.
    double rfHz(double downlinkHz) const;

private:
    CVec ssb(const FVec& audio, bool bypassSpeech);
    void selectInterpolator();
    void checkModulator();
    void placeEdges();

    core::Config config_;
    double audioRate_;
    double deviceRate_;
    double lo_;
    int factor_;
    TxAudioChain audio_;
    EnvelopeClipper envelope_;
    std::unique_ptr<SsbModulator> modulator_;
    AmModulator am_;
    FmModulator fm_;
    CwKeyer keyer_;
    KeyClock keyClock_;
    std::deque<std::pair<KeyClock::Clock::time_point, bool>> timedEdges_; // waiting for an anchor
    std::optional<std::pair<KeyClock::Clock::time_point, std::int64_t>> lastEdge_; // last placed
    std::unique_ptr<Interpolator> narrow_;
    std::unique_ptr<Interpolator> wide_;
    Interpolator* interpolator_ = nullptr;
    std::unique_ptr<Alc> alc_;
    Nco nco_;
    Limiter limiter_;
    double drive_;
    double compensation_; // the headroom before the band-pass, given back
    std::string mode_;
    double downlinkHz_ = 0.0;
    double offsetHz_ = 0.0;
    CVec buffer_;
    std::int64_t underruns_ = 0;
    double peak_ = 0.0;
};

} // namespace styxmtr::dsp
