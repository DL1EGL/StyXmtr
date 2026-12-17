// SSB estimation for Auto-VFO and Auto-RIT: finds the carrier position of a
// USB/LSB signal. Port of plutotrx/dsp/autotune.py (the Python predecessor in the
// AdalmPluto project).
//
// Two steps in the complex baseband around the VFO (0 Hz = VFO): coarse via the
// steep lower edge of the transmit filter, fine via the harmonics of the voice,
// summed over many frames. Better to reject than to guess: without a clear peak
// and without an edge there is no result.
//
// Computed in double like numpy on complex128 (np.fft via pocketfft).
#pragma once

#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp::autotune {

inline constexpr double kRateHz = 8000.0;
inline constexpr double kEdgeOffsetHz = 222.0;
inline constexpr double kSearchHz = 500.0;
inline constexpr double kFineSpanHz = 250.0;
inline constexpr double kCombLowHz = 350.0;
inline constexpr double kCombHighHz = 2400.0;
inline constexpr double kCoarseAfterS = 3.0;
inline constexpr double kMinMargin = 0.2;
inline constexpr int kMinVoiced = 20;
// Real voices come out too high in the fine step (USB view): +6.0 Hz median on
// 572 Paderborn HF recordings (5.6 to 6.2 Hz over all offsets), +2.5 and +8 Hz on
// two speech samples with an exact offset (17.12.2026). Auto-RIT stopped 6 Hz above
// the carrier and the voice sounded too low. Synthetic voices with a smooth
// harmonic comb hardly show it (0 to +1 Hz).
inline constexpr double kSpeechBiasHz = 6.0;

struct Result {
    std::optional<double> offsetHz; // carrier relative to the VFO; the shift to apply
    bool accepted = false;
    double margin = 0.0;
    int voiced = 0;
    std::optional<double> coarseHz;
    double seconds = 0.0;
};

// Carrier position from the lower edge (USB view), or nothing without an edge.
std::optional<double> coarseCarrier(const CDVec& z, double rateHz = kRateHz);

// The per-frame computation: voicing, f0, smoothed spectrum.
class Frames {
public:
    explicit Frames(double rateHz);
    struct Found {
        double weight;
        double f0;
        DVec spectrum;
    };
    std::optional<Found> analyse(const CDVec& frame) const;
    double binHz() const { return binHz_; }

private:
    double rate_;
    DVec win_;
    DVec winAuto_;
    std::vector<bool> band_;
    double binHz_;
    int tauMin_;
    int tauMax_;
    CDVec smoothF_;
};

// Mean over all teeth k*f0+d within the fixed range, for each d from grid.
DVec comb(const DVec& spectrum, double f0, const DVec& grid, double binHz);

// Running estimate: push from the DSP thread (append only), update computes on
// the caller's thread. With windowS (Auto-RIT) only the frames of the last
// windowS seconds count.
class Estimator {
public:
    // Throws std::invalid_argument for anything other than USB and LSB.
    Estimator(const std::string& sideband, double rateHz = kRateHz, std::optional<double> windowS = std::nullopt);

    void push(const CVec& samples);
    void push(const CDVec& samples);
    double seconds();
    Result update();
    const std::string& sideband() const { return sideband_; }

private:
    void consume();
    void forget();
    Result result() const;

    std::string sideband_;
    double rate_;
    std::mutex mutex_;
    std::vector<CDVec> chunks_; // guarded by mutex_
    CDVec samples_;
    std::int64_t base_ = 0;
    std::int64_t done_ = 0;
    std::optional<std::int64_t> window_;
    std::deque<std::pair<std::int64_t, DVec>> kept_;
    std::optional<double> coarse_;
    bool coarseFixed_ = false;
    DVec grid_;
    DVec acc_;
    int voiced_ = 0;
    Frames frames_;
};

} // namespace styxmtr::dsp::autotune
