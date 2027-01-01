#include "dsp/rx_chain.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>

#include "core/qo100.h"
#include "base/log.h"

namespace styxmtr::dsp {

namespace {

constexpr double kCoarseBeaconRangeHz = 20.0;
const std::vector<std::string> kKnownModes = {"USB",    "LSB", "CW", "CW-R", "USB-D", "LSB-D", "CW-D",
                                              "CW-R-D", "AM",  "FM", "RADE", "RADE2", "WFM"};
// How long RADE holds back when there is no per-second measurement with its own hold-back,
// and always in USB-D and LSB-D.
constexpr double kPllVoiceDelayS = 0.15;
// CW-D and CW-R-D: CW offset like CW and CW-R, but the audio goes unprocessed to a
// program (decoder, MorseKeyer), like USB-D.
const std::vector<std::string> kDataModes = {"USB-D", "LSB-D", "CW-D", "CW-R-D", "RADE", "RADE2"};
// Signals without pauses: the AGC keeps its noise estimate while one is there. RADE has
// a rule of its own (estimateCapsGain).
const std::vector<std::string> kHoldNoiseModes = {"USB-D", "LSB-D", "CW-D", "CW-R-D", "AM"};
// Further than the narrow-band transponder is wide: another band with another noise.
constexpr double kOtherBandHz = 500'000.0;

bool upperCw(const std::string& mode) {
    return mode == "CW" || mode == "CW-D";
}

bool lowerCw(const std::string& mode) {
    return mode == "CW-R" || mode == "CW-R-D";
}

bool contains(const std::vector<std::string>& list, const std::string& value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}

// The calibrated noise floor at the calibration gain, without any gain offset.
std::optional<double> calibratedFloor(const core::Config& config) {
    const double floor = config.number("noise_floor_dbfs_per_hz");
    if (floor == 0.0) {
        return std::nullopt; // not calibrated
    }
    // Measured one-sided, computed two-sided: +6 dB (EINSEITIG_DB).
    return floor + 20.0 * std::log10(2.0);
}

std::optional<double> calibrationGain(const core::Config& config) {
    const double gain = config.number("noise_floor_gain_db");
    return gain != 0.0 ? std::optional<double>(gain) : std::nullopt;
}

std::optional<double> noiseFloorFor(const core::Config& config) {
    const auto floor = calibratedFloor(config);
    if (!floor) {
        return std::nullopt;
    }
    const auto gain = calibrationGain(config);
    return *floor + (gain ? config.number("rx_gain_db") - *gain : 0.0);
}

} // namespace

bool receiveOnlyMode(const std::string& mode) {
    return mode == "WFM";
}

std::string modeFamily(const std::string& mode) {
    if (mode.rfind("CW", 0) == 0) {
        return "cw";
    }
    if (mode == "AM") {
        return "am";
    }
    if (mode == "FM") {
        return "fm";
    }
    return "ssb";
}

double RxChain::vfoInBasebandHz() const {
    if (upperCw(mode_)) {
        return config_.number("cw_pitch_hz");
    }
    if (lowerCw(mode_)) {
        return -config_.number("cw_pitch_hz");
    }
    return 0.0;
}

RxChain::RxChain(double rateHz, double loHz, const core::Config& config, const std::string& mode, double audioRateHz)
    : config_(config), rate_(rateHz), lo_(loHz), lnbLo_(config.number("lnb_lo_hz")), audioRate_(audioRateHz),
      nco_(rateHz), fineNco_(audioRateHz), decimator_(rateHz, audioRateHz),
      agc_(audioRateHz, "ssb_mittel", config.number("agc_target_dbfs"), config.number("agc_lookahead_s"), 0.001,
           config.number("agc_max_gain_db"), config.number("agc_threshold_db"), noiseFloorFor(config)),
      limiter_(config.number("limiter_dbfs")), volumeLimiter_(config.number("limiter_dbfs")),
      nr_(audioRateHz, 32.0, 0.75, -15.0, 0.96, std::nullopt), output_(audioRateHz),
      fm_(audioRateHz, 5000.0, std::pow(10.0, config.number("agc_target_dbfs") / 20.0)), notch_(audioRateHz),
      channel_(audioRateHz, "ssb_standard", config.number("cw_pitch_hz"), "USB", std::nullopt,
               config.number("filter_fade_s")),
      calibratedFloor_(calibratedFloor(config)), calibrationGainDb_(calibrationGain(config)),
      noiseProfile_(core::NoiseProfile::parse(config.text("noise_floor_profile"))),
      rxGainDb_(config.number("rx_gain_db")) {
    agc_.setMode(agcModeFor(mode));
    if (std::abs(decimator_.rateOut() - audioRate_) > 1e-6) {
        resampler_ = std::make_unique<FractionalResampler>(decimator_.rateOut(), audioRate_);
    }
    nr_.setLevel(0.0); // off by default, but still runs
    setMode(mode);
    tune(qo100::beaconMiddle().downlinkHz + 50'000.0);
}

std::string RxChain::presetFor(const std::string& mode) const {
    if (mode == "AM") {
        return "am_standard";
    }
    if (mode == "FM") {
        return "fm_standard";
    }
    const std::string wanted = config_.text("filter_preset");
    if (wanted != "auto" && !wanted.empty()) {
        return wanted;
    }
    if (mode.rfind("CW", 0) == 0) {
        return "cw_500";
    }
    if (contains(kDataModes, mode)) {
        return "ssb_breit";
    }
    return "ssb_standard";
}

std::string RxChain::agcModeFor(const std::string& mode) const {
    const std::string wanted = config_.text("agc_mode");
    if (wanted != "auto" && !wanted.empty()) {
        return wanted;
    }
    if (mode == "AM") {
        return "am";
    }
    if (contains(kDataModes, mode)) {
        return "ssb_langsam";
    }
    return mode.rfind("CW", 0) == 0 ? "cw" : "ssb_mittel";
}

void RxChain::setMode(const std::string& modeIn) {
    std::string mode = modeIn;
    std::transform(mode.begin(), mode.end(), mode.begin(), [](unsigned char c) { return char(std::toupper(c)); });
    if (!contains(kKnownModes, mode)) {
        throw std::invalid_argument("Betriebsart '" + mode + "' kennt die Kette nicht");
    }
    mode_ = mode;
    // Not in RADE: after the estimation window the AGC would take the continuous
    // modem carrier for noise and reduce gain by 15 dB (plutotrx a7dbef1).
    agc_.estimateCapsGain = !(mode == "RADE" || mode == "RADE2");
    agc_.setHoldNoise(contains(kHoldNoiseModes, mode));
    std::string side = "USB";
    if (mode == "AM" || mode == "FM") {
        side = "DSB";
    } else if (mode == "LSB" || lowerCw(mode) || mode == "LSB-D") {
        side = "LSB";
    }
    channel_.setSideband(side);
    const std::string preset = presetFor(mode);
    std::optional<double> width;
    if (!filterPreset(preset).twoSided && config_.number("filter_bandwidth_hz") != 0.0) {
        width = config_.number("filter_bandwidth_hz");
    }
    channel_.setPreset(preset, width);
    afterFilterChange();
    if (downlinkHz_ != 0.0) {
        tune(downlinkHz_, beaconOffsetHz_);
    }
}

void RxChain::setFilterPreset(const std::string& preset, std::optional<double> bandwidthHz) {
    channel_.setPreset(preset, bandwidthHz);
    afterFilterChange();
}

void RxChain::setBandwidth(double hz) {
    channel_.setBandwidth(hz);
    afterFilterChange();
}

void RxChain::afterFilterChange() {
    agc_.setBandwidth(channel_.noiseBandwidthHz() != 0.0 ? channel_.noiseBandwidthHz() : channel_.bandwidth());
    agc_.setMode(agcModeFor(mode_));
    applyNotch();
}

void RxChain::setAutoNotch(bool on) {
    notchWanted_ = on;
    applyNotch();
}

// The notch knows the passband; in LSB it is mirrored. It should only act in USB
// and LSB (NOTCH_MODES).
void RxChain::applyNotch() {
    auto [low, high] = channel_.passband();
    if (mode_ == "LSB") {
        std::tie(low, high) = std::pair(-high, -low);
    }
    if (low < high) {
        notch_.setBand(low, high);
    }
    notch_.setEnabled(notchWanted_ && (mode_ == "USB" || mode_ == "LSB"));
}

void RxChain::retarget(double loHz, double lnbLoHz, double beaconOffsetHz) {
    lo_ = loHz;
    lnbLo_ = lnbLoHz;
    beaconOffsetHz_ = beaconOffsetHz;
    coarseBeaconHz_ = beaconOffsetHz;
    fine_.reset();
    fineKey_.reset();
}

double RxChain::tune(double downlinkHz, std::optional<double> beaconOffsetHz) {
    if (beaconOffsetHz) {
        beaconOffsetHz_ = *beaconOffsetHz;
    }
    const bool retuned = downlinkHz != downlinkHz_;
    if (std::abs(downlinkHz - downlinkHz_) > kOtherBandHz) {
        agc_.forgetNoise();
    }
    downlinkHz_ = downlinkHz;
    if (retuned) {
        applyNoiseFloor();
    }
    const double offset = qo100::downlinkToIf(downlinkHz_, lnbLo_, beaconOffsetHz_) - lo_;
    double shift = -offset;
    if (upperCw(mode_)) {
        shift += config_.number("cw_pitch_hz");
    } else if (lowerCw(mode_)) {
        shift -= config_.number("cw_pitch_hz");
    }
    if (retuned || std::abs(beaconOffsetHz_ - coarseBeaconHz_) > kCoarseBeaconRangeHz) {
        coarseBeaconHz_ = beaconOffsetHz_;
    }
    const double coarse = shift + offset - (qo100::downlinkToIf(downlinkHz_, lnbLo_, coarseBeaconHz_) - lo_);
    nco_.setShift(coarse);
    fineNco_.setShift(coarseBeaconHz_ == beaconOffsetHz_ ? 0.0 : shift - coarse);
    shiftHz_ = shift;
    return shift;
}

void RxChain::setRxGainDb(double gainDb) {
    if (gainDb == rxGainDb_) {
        return;
    }
    agc_.shiftNoise(gainDb - rxGainDb_);
    rxGainDb_ = gainDb;
    applyNoiseFloor();
}

// The calibrated floor was measured at the calibration gain: every dB more gain
// lifts the noise in the channel by one dB as well. On top comes the profile of
// the transponder at the tuned frequency (core/noise_profile.h).
void RxChain::applyNoiseFloor() {
    if (!calibratedFloor_) {
        return;
    }
    const double gain = calibrationGainDb_ ? rxGainDb_ - *calibrationGainDb_ : 0.0;
    agc_.setNoiseFloor(*calibratedFloor_ + gain + noiseProfile_.at(downlinkHz_).value_or(0.0));
}

std::optional<double> RxChain::snrDb() const {
    // None in WFM: the AGC's noise floor applies to the narrow channel and still
    // holds the value from the previous mode (chain.py snr_db).
    if (mode_ == "WFM") {
        return std::nullopt;
    }
    const auto noise = agc_.noiseLevelDbfs();
    if (!noise || levelDbfs_ <= -300.0) {
        return std::nullopt;
    }
    return levelDbfs_ - *noise;
}

// For the display only: (S+N)/N averaged over kSnrShownTauS as a power ratio,
// and never below 0 dB. On a free channel the single blocks scatter about
// +-0.3 dB around 0 dB (measured on 16 December 2026), and a value below 0 says
// nothing but that. Squelch and audio control keep the plain snrDb().
void RxChain::smoothSnr(double seconds) {
    const auto snr = snrDb();
    if (!snr) {
        snrShown_.reset();
        return;
    }
    const double ratio = std::pow(10.0, *snr / 10.0);
    if (!snrShown_) {
        snrShown_ = ratio;
        return;
    }
    const double share = 1.0 - std::exp(-std::max(seconds, 0.0) / kSnrShownTauS);
    *snrShown_ += share * (ratio - *snrShown_);
}

std::optional<double> RxChain::snrShownDb() const {
    if (!snrShown_ || !snrDb()) {
        return std::nullopt;
    }
    return std::max(0.0, 10.0 * std::log10(std::max(*snrShown_, 1e-30)));
}

void RxChain::reset() {
    snrShown_.reset();
    nr_.reset();
    output_.reset();
    nco_.reset();
    fineNco_.reset();
    decimator_.reset();
    if (resampler_) {
        resampler_->reset();
    }
    agc_.reset();
    notch_.reset();
    channel_.reset();
    am_.reset();
    fm_.reset();
    if (wfm_) {
        wfm_->reset();
    }
}

CVec RxChain::baseband(const CVec& iq) {
    if (iq.empty()) {
        return {};
    }
    CVec narrow = decimator_(nco_(iq));
    if (!narrow.empty() && resampler_) {
        narrow = (*resampler_)(narrow);
    }
    if (!narrow.empty() && fineNco_.shift() != 0.0) {
        narrow = fineNco_(narrow);
    }
    return narrow;
}

FVec RxChain::operator()(const CVec& iq, std::optional<std::int64_t> index) {
    return mode_ == "WFM" ? wfmAudio(iq) : narrowAudio(iq, index);
}

void RxChain::measure(const CVec& iq, std::optional<std::int64_t> index) {
    if (mode_ == "WFM") {
        wfmAudio(iq);
        return;
    }
    narrowAudio(iq, index, false);
}

// The time-aligned beacon correction: with a locked loop in every mode, otherwise
// only in RADE, and only with a position index (_fine_apply).
// In RADE the hold-back does not depend on the source (PLL_VOICE_DELAY_S): if the
// loop drops out, only the origin of the values changes and the corrector keeps its
// reserve. USB-D and LSB-D wait too: without it the correction lags about 0.1 s behind
// the wobble of the LNB, and HamDRM lost a third of its segments at an S/N of 7 dB
// (measured over QO-100, 23 December 2026). The other modes do not wait.
CVec RxChain::fineApply(const CVec& z, std::size_t sizeIn, std::optional<std::int64_t> index) {
    if (!index) {
        return z;
    }
    const bool voice = mode_ == "RADE" || mode_ == "RADE2";
    const bool data = mode_ == "USB-D" || mode_ == "LSB-D";
    const double delay = voice  ? (fineDelayS_ && *fineDelayS_ > 0.0 ? *fineDelayS_ : kPllVoiceDelayS)
                         : data ? kPllVoiceDelayS
                                : 0.0;
    auto track = pllSource_ ? pllSource_() : nullptr;
    if (!track && voice && fineSource_ && fineDelayS_ && *fineDelayS_ > 0.0) {
        track = fineSource_();
    }
    if (!track && data && fine_ && fineKey_ == delay) {
        // The loop has dropped out: keep the hold-back, otherwise the audio would jump.
        return (*fine_)(z, *index, std::int64_t(sizeIn), beaconOffsetHz_, {});
    }
    if (!track) {
        fine_.reset();
        fineKey_.reset();
        return z;
    }
    if (!fine_ || fineKey_ != delay) {
        const double d = downlinkHz_ != 0.0 ? downlinkHz_ : qo100::beaconMiddle().downlinkHz;
        const double perHz = qo100::downlinkToIf(d, lnbLo_, 1.0) - qo100::downlinkToIf(d, lnbLo_, 0.0);
        fine_ = std::make_unique<FineBeaconCorrector>(audioRate_, rate_, delay, perHz,
                                                      decimator_.delayIn() + channel_.groupDelayS() * rate_);
        fineKey_ = delay;
    }
    return (*fine_)(z, *index, std::int64_t(sizeIn), beaconOffsetHz_, *track);
}

// Detail view in WFM: the IF of the WFM branch with the whole channel (+-100 kHz),
// the AF up to 20 kHz (with the pilot tone at 19 kHz).
constexpr double kWfmDetailAudioSpanHz = 20'000.0;

// WFM: NCO, then its own wide branch. Channel filter, AGC and auto-notch do not apply
// here; noise reduction, limiter, volume and squelch remain (_wfm_audio in chain.py).
FVec RxChain::wfmAudio(const CVec& iq) {
    if (iq.empty()) {
        return {};
    }
    if (!wfm_) {
        wfm_ = std::make_unique<WfmReceiver>(rate_, audioRate_,
                                             std::pow(10.0, config_.number("agc_target_dbfs") / 20.0));
    }
    const CVec shifted = nco_(iq);
    // Detail view: the IF of the WFM branch, only while the view is open.
    DetailView* const detail = detail_.get();
    CVec channel;
    const bool wanted = detail != nullptr && detail->wanted();
    FVec audio = (*wfm_)(shifted, wanted ? &channel : nullptr);
    if (wanted && !channel.empty()) {
        detail->feedIf(channel, 0.0, kWfmChannelHalfHz, wfm_->ifRateHz());
    }
    levelDbfs_ = wfm_->levelDbfs();
    if (audio.empty()) {
        return {};
    }
    audio = nr_(audio);
    if (detail != nullptr) {
        detail->feedAudio(audio, kWfmDetailAudioSpanHz);
    }
    FVec loud = output_(limiter_(audio), snrDb(), nr_.speechPresence());
    if (output_.volume() > 1.0) {
        loud = volumeLimiter_(loud);
    }
    return loud;
}

FVec RxChain::narrowAudio(const CVec& iq, std::optional<std::int64_t> index, bool audible) {
    if (gainSource_) {
        setRxGainDb(gainSource_());
    }
    const CVec audioIq = baseband(iq);
    if (audioIq.empty()) {
        return {};
    }
    if (ring_) {
        ring_(audioIq);
    }
    DetailView* const detail = detail_.get();
    if (detail != nullptr) {
        detail->feedIf(audioIq, vfoInBasebandHz(), detailIfSpanHz(modeFamily(mode_)));
    }
    CVec analytic = channel_(audioIq);
    if (!analytic.empty()) {
        double power = 0.0;
        for (cf& v : analytic) {
            v *= 2.0f;
            power += double(std::norm(v));
        }
        const double rms = std::sqrt(power / double(analytic.size()));
        levelDbfs_ = rms > 0 ? 20.0 * std::log10(rms) : -300.0;
        smoothSnr(double(analytic.size()) / audioRate_);
    }
    // After the level measurement and before the AGC (chain.py).
    analytic = fineApply(analytic, iq.size(), index);
    analytic = notch_(analytic);
    const CVec controlled = agc_(analytic);
    // The AGC keeps running without audio: its noise floor is the S/N reference.
    if (controlled.empty() || !audible) {
        return {};
    }
    FVec audio;
    if (mode_ == "AM") {
        audio = am_(controlled);
    } else if (mode_ == "FM") {
        audio = fm_(controlled);
    } else {
        audio.resize(controlled.size());
        for (std::size_t i = 0; i < controlled.size(); ++i) {
            audio[i] = controlled[i].real();
        }
    }
    // Never apply noise reduction in the data modes (USB-D, LSB-D, CW-D, CW-R-D, RADE):
    // it would process a modem tone, not speech. Measured (tst_rig
    // radeSpeechThroughRig): RADE V1 with NR 50 % gives 0.35 instead of 0.99, with loss
    // of sync. PlutoTRX only switches it off via DATA_MEMO; here the rule also holds if
    // NR is turned on again afterwards.
    if (!contains(kDataModes, mode_)) {
        audio = nr_(audio);
    }
    // The voice codec (RADE) before volume and limiter.
    if (voiceDecoder_) {
        audio = voiceDecoder_(audio);
    }
    if (detail != nullptr) {
        // The passband in the AF, so the scale measures the floor there. In FM and
        // after the voice codec (RADE) the channel filter does not define the AF.
        std::optional<std::pair<double, double>> passband;
        if (mode_ != "FM" && !voiceDecoder_) {
            const auto [low, high] = channel_.passband();
            passband = std::pair(std::max(0.0, low), high);
        }
        detail->feedAudio(audio, std::max(detailAudioSpanHz(modeFamily(mode_)), kDetailSpanMaxHz), passband);
    }
    FVec loud = output_(limiter_(audio), snrDb(), nr_.speechPresence());
    if (output_.volume() > 1.0) {
        loud = volumeLimiter_(loud);
    }
    return loud;
}

} // namespace styxmtr::dsp
