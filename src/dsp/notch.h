// Auto-notch. Port of plutotrx/dsp/notch.py (the Python predecessor in the AdalmPluto
// project): finds narrow, steady carriers in the passband (FFT over 8192 samples,
// recomputed every 2048) and places up to three notches on them. A notch only appears
// after the carrier has persisted for 0.5 s, follows the carrier and is removed 0.4 s
// after it disappears, with a ramp so there are no clicks.
#pragma once

#include <array>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp {

class AutoNotch {
public:
    explicit AutoNotch(double rateHz);
    CVec operator()(const CVec& z);
    void setEnabled(bool on);
    bool enabled() const { return enabled_; }
    void setBand(double lowHz, double highHz);
    std::vector<double> notchesHz() const; // active ones, rounded to 0.1 Hz
    void reset();

private:
    static constexpr int kSections = 2;
    struct Notch {
        double freqHz;
        double anchorHz;
        int hits = 1;
        int misses = 0;
        bool active = false;
        double depth = 0.0;
        std::array<cd, kSections> xPrev{};
        std::array<cd, kSections> yPrev{};
    };

    CDVec apply(const CDVec& x);
    CDVec filter(Notch& notch, const CDVec& x) const;
    std::vector<double> candidates() const;
    void analyse();
    void hit(Notch& notch, double hz);
    int activeCount() const;

    double rate_;
    bool enabled_ = false;
    std::pair<double, double> band_{300.0, 2700.0};
    CDVec buf_;
    int since_ = 0;
    std::vector<Notch> notches_;
    DVec window_;
    DVec freqs_;
    double r_;
    int hold_;
    int release_;
    double ramp_;
};

} // namespace styxmtr::dsp
