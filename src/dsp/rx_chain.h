// The receive chain. Port of RxChain in plutotrx/dsp/chain.py (the Python predecessor
// in the AdalmPluto project). The narrow branch (SSB, CW, AM, FM): NCO, decimator,
// resampler, channel filter, AGC, demodulation, noise reduction, limiter, output. WFM
// has its own wide branch (dsp/wfm.h) between the NCO and the noise reduction.
//
// Not here yet: RADE, fine correction from the beacon.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "core/config.h"
#include "core/noise_profile.h"
#include "dsp/channel.h"
#include "dsp/detail.h"
#include "dsp/finebeacon.h"
#include "dsp/notch.h"
#include "dsp/omlsa.h"
#include "dsp/resample.h"
#include "dsp/wfm.h"

namespace styxmtr::dsp {

inline constexpr double kSnrShownTauS = 0.3; // averaging of the S/N display

// Modes that are receive-only (RX_ONLY_MODES): WFM, FM broadcast.
bool receiveOnlyMode(const std::string& mode);

// "cw", "am", "fm" or "ssb"; CW-R counts as CW (mode_family).
std::string modeFamily(const std::string& mode);

class RxChain {
public:
    RxChain(double rateHz, double loHz, const core::Config& config, const std::string& mode = "USB",
            double audioRateHz = kAudioRateHz);

    // index: position of the first sample in the device stream; the time-aligned
    // beacon correction only works with it.
    FVec operator()(const CVec& iq, std::optional<std::int64_t> index = std::nullopt);
    // Only what the display needs: level, S/N (through the AGC) and the IF of the
    // detail view, no audio (an auxiliary receiver nobody listens to). Returns
    // nothing; with WFM it computes the whole chain as before.
    void measure(const CVec& iq, std::optional<std::int64_t> index = std::nullopt);
    void setMode(const std::string& mode);
    double tune(double downlinkHz, std::optional<double> beaconOffsetHz = {});
    // New LO position and new LNB on a band change (retarget in chain.py): the chain
    // keeps its filters and AGC, only the conversion to baseband changes. Tune with
    // tune() afterwards. The time-aligned beacon correction starts over, because its
    // scale depends on the LNB.
    void retarget(double loHz, double lnbLoHz, double beaconOffsetHz = 0.0);
    double loHz() const { return lo_; }
    double lnbLoHz() const { return lnbLo_; }
    // Sets the beacon correction; it only acts here, never on the uplink.
    void setBeaconOffset(double hz) { tune(downlinkHz_, hz); }
    double beaconOffsetHz() const { return beaconOffsetHz_; }
    // The loop locked on the beacon: returns its support points while it is locked,
    // otherwise nothing. The chain then follows it in every mode (_fine_source in
    // chain.py, without RADE).
    using PllTrackSource = std::function<std::shared_ptr<const std::vector<std::pair<double, double>>>()>;
    void setPllSource(PllTrackSource source) { pllSource_ = std::move(source); }
    // RADE: the raw beacon measurements and how long audio is held back
    // (fine_track, fine_delay_s in chain.py).
    void setFineSource(PllTrackSource source, std::optional<double> delayS) {
        fineSource_ = std::move(source);
        fineDelayS_ = delayS;
    }
    // The voice codec after the noise reduction (RADE): modem audio in, the same
    // amount of speech out. Empty = none.
    using VoiceDecoder = std::function<FVec(const FVec&)>;
    void setVoiceDecoder(VoiceDecoder decoder) { voiceDecoder_ = std::move(decoder); }
    // The feed for Auto-VFO and Auto-RIT (chain.ring): receives every block of
    // baseband at the audio rate, 0 Hz = receive frequency.
    using Ring = std::function<void(const CVec&)>;
    void setRing(Ring ring) { ring_ = std::move(ring); }
    double audioRateHz() const { return audioRate_; }
    void setNr(double percent) { nr_.setLevel(percent); }
    void setFmDeviation(double deviationHz) { fm_.setDeviation(deviationHz); }
    void setAutoNotch(bool on);
    std::vector<double> notchesHz() const { return notch_.notchesHz(); }
    void setFilterPreset(const std::string& preset, std::optional<double> bandwidthHz = {});
    void setBandwidth(double hz);
    void setVolume(double factor) { output_.setVolume(factor); }
    void setSquelchDb(std::optional<double> db) { output_.setThresholdDb(db); }
    void setSquelchVoice(bool on) { output_.setVoice(on); }
    double speechPresence() const { return nr_.speechPresence(); }
    void reset();

    const std::string& mode() const { return mode_; }
    double downlinkHz() const { return downlinkHz_; }
    double levelDbfs() const { return levelDbfs_; }
    // S/N in the channel: (S+N)/N, the total channel power against the noise
    // reference. With calibration the reference follows the receive gain.
    std::optional<double> snrDb() const;
    // What the S/N instrument shows: snrDb() averaged over kSnrShownTauS and
    // never below 0 dB (see smoothSnr).
    std::optional<double> snrShownDb() const;
    // The receive gain now (RF gain slider, or what the Pluto's AGC set). With a
    // calibrated noise floor it shifts that floor by the difference to the
    // calibration gain; without calibration it changes nothing.
    void setRxGainDb(double gainDb);
    // Read before every block, so the noise reference follows the gain live.
    using GainSource = std::function<double()>;
    void setGainSource(GainSource source) { gainSource_ = std::move(source); }
    // Another antenna: what the AGC knows of the noise no longer holds.
    void forgetNoise() { agc_.forgetNoise(); }
    // The gain behind the channel filter, set by hand or by the AGC (empty).
    void setManualGain(std::optional<double> db) { agc_.setManualGain(db); }
    double gainDb() const { return agc_.gainDb(); }
    ChannelFilter& channel() { return channel_; }
    // Start and end of the filter in Hz around the VFO, as the detail view shows it
    // (USB +200..+2600, LSB -2600..-200, CW and AM/FM symmetric).
    std::pair<double, double> passbandAroundVfoHz() const {
        const auto [low, high] = channel_.basebandPassband();
        const double vfo = vfoInBasebandHz();
        return {low - vfo, high - vfo};
    }
    // The detail view, fed with IF before the channel filter and AF before the
    // volume control, only if one is set (chain.detail).
    void setDetail(std::shared_ptr<DetailView> detail) { detail_ = std::move(detail); }
    DetailView* detail() const { return detail_.get(); }
    Agc& agc() { return agc_; }

private:
    void applyNoiseFloor(); // calibrated floor + gain + profile at downlinkHz_
    void smoothSnr(double seconds);
    std::string presetFor(const std::string& mode) const;
    std::string agcModeFor(const std::string& mode) const;
    void afterFilterChange();
    void applyNotch();
    CVec baseband(const CVec& iq);
    FVec narrowAudio(const CVec& iq, std::optional<std::int64_t> index, bool audible = true);
    CVec fineApply(const CVec& z, std::size_t sizeIn, std::optional<std::int64_t> index);
    FVec wfmAudio(const CVec& iq);
    double vfoInBasebandHz() const;

    const core::Config config_;
    double rate_;
    double lo_;
    double lnbLo_;
    double audioRate_;
    Nco nco_;
    Nco fineNco_;
    double coarseBeaconHz_ = 0.0;
    Decimator decimator_;
    std::unique_ptr<FractionalResampler> resampler_;
    Agc agc_;
    Limiter limiter_;
    Limiter volumeLimiter_;
    OmlsaNr nr_;
    Output output_;
    AmDemodulator am_;
    FmDemodulator fm_;
    // Only created when WFM is selected: it runs at the device rate.
    std::unique_ptr<WfmReceiver> wfm_;
    PllTrackSource pllSource_;
    PllTrackSource fineSource_;
    std::optional<double> fineDelayS_;
    std::optional<double> fineKey_; // hold-back delay of the current corrector
    VoiceDecoder voiceDecoder_;
    Ring ring_;
    std::unique_ptr<FineBeaconCorrector> fine_;
    AutoNotch notch_;
    bool notchWanted_ = false;
    ChannelFilter channel_;
    std::shared_ptr<DetailView> detail_;
    std::string mode_;
    double downlinkHz_ = 0.0;
    double beaconOffsetHz_ = 0.0;
    double shiftHz_ = 0.0;
    double levelDbfs_ = -300.0;
    std::optional<double> snrShown_; // power ratio, smoothed
    // Calibrated noise floor (dBFS/Hz, two-sided) and the gain it was measured at.
    std::optional<double> calibratedFloor_;
    std::optional<double> calibrationGainDb_;
    core::NoiseProfile noiseProfile_;
    double rxGainDb_;
    GainSource gainSource_;
};

} // namespace styxmtr::dsp
