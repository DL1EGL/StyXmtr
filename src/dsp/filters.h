// Filter design and FIR. Port of plutotrx/dsp/filters.py (the Python predecessor in the AdalmPluto project).
#pragma once

#include <map>
#include <string>

#include "dsp/types.h"

namespace styxmtr::dsp {

double kaiserBeta(double attenuationDb);
int kaiserTaps(double transitionHz, double rateHz, double attenuationDb = 80.0);
int windowTaps(double transitionHz, double rateHz, int minTaps = 15);
double besselI0(double x);
double sinc(double x);
DVec kaiserWindow(int n, double beta);
DVec hanning(int n); // np.hanning
DVec blackmanHarris(int n);

// window: "blackmanharris" or "kaiser" (then beta applies).
DVec lowpass(double cutoffHz, double rateHz, int numtaps, const std::string& window = "blackmanharris",
             double beta = 0.0);
// Real high-pass derived from the low-pass by spectral inversion (odd length).
DVec highpass(double cutoffHz, double rateHz, int numtaps, const std::string& window = "blackmanharris",
              double beta = 0.0);
DVec bandpass(double lowHz, double highHz, double rateHz, int numtaps, const std::string& window, double beta);
CDVec bandpassComplex(double lowHz, double highHz, double rateHz, int numtaps, const std::string& window, double beta);

// FIR with FFT convolution (overlap-save), optionally decimating. Same as Fir in
// filters.py, with the same choice of FFT length (short for small blocks).
class Fir {
public:
    Fir(CDVec taps, int decimation = 1, std::size_t nfft = 0);
    explicit Fir(const DVec& taps, int decimation = 1, std::size_t nfft = 0);

    CVec operator()(const CVec& block);
    // For real inputs (FM audio filter): the convolution is done in complex.
    CDVec process(const CDVec& block);
    // Real input through real taps: half the FFT work of operator(). Shares the
    // history with it. Throws std::logic_error if the taps are complex or decimate.
    FVec real(const FVec& block);
    void reset();
    std::size_t size() const { return taps_.size(); }
    double groupDelay() const { return (double(taps_.size()) - 1.0) / 2.0; }
    const CDVec& taps() const { return taps_; }

private:
    const CDVec& shortSpectrum(std::size_t n);

    CDVec taps_;
    int decimation_;
    CDVec tail_;
    int phase_ = 0;
    std::size_t nfft_;
    std::size_t chunk_;
    CDVec spectrum_;
    std::map<std::size_t, CDVec> shortSpectra_;
};

} // namespace styxmtr::dsp
