// TX audio from the source up to the modulator. Port of plutotrx/dsp/txaudio.py
// (the Python predecessor in the AdalmPluto project):
//
//     highpass -> presence -> compressor -> clipper -> bandpass -> safety limiter
//
// The bandpass comes after compressor and clipper because both generate
// harmonics; the safety limiter after it catches the peaks the bandpass raises
// again. The three TX bandwidths are presets as on the IC-7300, each with its
// own edges.
#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "dsp/compressor.h"
#include "dsp/filters.h"
#include "dsp/limiter.h"
#include "dsp/types.h"

namespace styxmtr::dsp {

using Passband = std::pair<double, double>;

// The presets (IC-7300 manual, p. 4-14): wide, mid, narrow.
const std::map<std::string, Passband>& txBandwidths();
inline const std::string kDefaultTxBandwidth = "mid";
inline constexpr double kMinPassbandLowHz = 50.0;
inline constexpr double kMinPassbandWidthHz = 500.0;
inline constexpr double kBandplanLimitHz = 2'700.0;
inline constexpr double kDefaultTxHighpassHz = 200.0;
inline constexpr double kPresenceLowHz = 1'000.0;
inline constexpr double kPresenceHighHz = 3'000.0;
inline constexpr double kBandpassHeadroomDb = 4.0;

// Checks a pair of edges: returns the reason if it is not valid, otherwise nothing.
std::optional<std::string> checkPassband(double lowHz, double highHz);

struct TxAudioSettings {
    int compLevel = 0;
    std::string bandwidth = kDefaultTxBandwidth;
    double highpassHz = kDefaultTxHighpassHz;
    double presenceDb = 0.0;
    double clipDb = 0.0;
    double limitDbfs = kDefaultLimitDbfs;
    double transitionHz = 150.0;
    double attenuationDb = 60.0;
    std::map<std::string, Passband> passbands; // custom edges per preset
};

class TxAudioChain {
public:
    explicit TxAudioChain(double rateHz, const TxAudioSettings& settings = {});

    // Processes one block of TX audio; the compressor may hold back a
    // remainder, so the length can vary by one compressor block.
    FVec operator()(const FVec& audio);
    void reset();

    void setBandwidth(const std::string& bandwidth);
    void setPassband(double lowHz, double highHz, const std::string& bandwidth = {});
    void setCompLevel(int level) { compressor_.setLevel(level); }
    void setHighpass(double hz);
    void setPresence(double db);
    void setClip(double db);

    const std::string& bandwidth() const { return bandwidth_; }
    Passband passbandHz() const { return passbands_.at(bandwidth_); }
    const std::map<std::string, Passband>& passbands() const { return passbands_; }
    double lowestLowHz() const;
    double effectiveLowHz() const;
    bool overBandplan() const;
    double highpassHz() const { return highpassHz_; }
    double presenceDb() const { return presenceDb_; }
    double clipDb() const { return clipDb_; }
    double envelopeClipDb() const { return clipOnEnvelope ? clipDb_ : 0.0; }
    bool neutral() const { return compressor_.level() == 0 && clipDb_ == 0.0; }
    double rateHz() const { return rate_; }

    Compressor& compressor() { return compressor_; }
    const Limiter& clipper() const { return clipper_; }
    const Limiter& limiter() const { return limiter_; }

    // Apply clip_db to the envelope instead of the waveform (envelope.py); the
    // clipper here then only acts as a safety limiter.
    bool clipOnEnvelope = false;
    double crestInDb = 0.0;
    double crestOutDb = 0.0;

private:
    void buildHighpass();
    void buildPresence();
    void buildBandpass();

    double rate_;
    std::map<std::string, Passband> passbands_;
    double transition_;
    double attenuation_;
    Compressor compressor_;
    Limiter clipper_;
    Limiter limiter_;
    double clipDb_;
    double highpassHz_;
    double presenceDb_;
    std::string bandwidth_;
    std::unique_ptr<Fir> hp_;
    std::unique_ptr<Fir> presence_;
    std::unique_ptr<Fir> bp_;
};

} // namespace styxmtr::dsp
