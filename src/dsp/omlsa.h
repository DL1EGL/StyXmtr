// Noise reduction OM-LSA with IMCRA. Port of plutotrx/dsp/omlsa.py (the Python
// predecessor in the AdalmPluto project).
//
// Always runs, even at strength 0 (the attenuation is then exactly 1): the noise
// estimate should already be settled when someone turns the control up, and the audio
// has the same delay in both cases (one frame length).
#pragma once

#include <optional>

#include "dsp/types.h"

namespace styxmtr::dsp {

class OmlsaNr {
public:
    explicit OmlsaNr(double rateHz, double frameMs = 32.0, double overlap = 0.75, double floorDb = -15.0,
                     double alphaDd = 0.96, std::optional<std::pair<double, double>> band = std::pair(300.0, 2800.0));
    FVec operator()(const FVec& audio);
    void setLevel(double percent);
    void reset();
    double level() const { return level_; }
    double floorDb() const { return floorDb_; }
    std::size_t latencySamples() const { return nfft_; }
    const DVec& lastGain() const { return lastGain_; }
    // How certain it is that speech is present right now, 0..1 (speech squelch): the
    // speech probability p of the computation, averaged over 300-3000 Hz and lightly
    // smoothed. Also available at strength 0 and without a band.
    double speechPresence() const { return presence_; }
    bool enabled = true;

private:
    void frame(const DVec& piece);
    DVec attenuation(const DVec& power);
    DVec smoothF(const DVec& values) const;
    void feedMinima(const DVec& s, const DVec& sTilde);

    double rate_;
    std::size_t nfft_;
    std::size_t hop_;
    std::size_t bins_;
    DVec win_;
    double norm_;
    double floorDb_;
    double alphaDd_;
    double level_ = 0.0;
    DVec freqWin_;
    DVec mask_;
    int windowFrames_;

    DVec rest_;
    DVec done_;
    DVec tail_;
    DVec s_, sTilde_, sMin_, sMinTilde_, windowMin_, windowMinTilde_, run_, runTilde_;
    std::vector<DVec> windows_, windowsTilde_;
    int windowIndex_ = 0;
    int windowRest_ = 0;
    DVec lambdaD_, gain_, gamma_, lastGain_;
    int warm_ = 0;
    std::size_t speechLow_ = 0;
    std::size_t speechHigh_ = 0;
    double presence_ = 0.0;
    int presenceFrames_ = 0;
    int presenceWarm_ = 0;
};

} // namespace styxmtr::dsp
