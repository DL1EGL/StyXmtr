// The waterfall. Port of plutotrx/dsp/spectrum.py (the Python predecessor in the
// AdalmPluto project).
//
// Averaged FFT over the whole stream, distributed onto the display columns
// (peak and mean per column mixed), as bytes 0..160 like the Icom display.
// One pass goes over the wire protocol as a "Sweep" record.
#pragma once

#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "dsp/resample.h"
#include "dsp/types.h"
#include "wire/value.h"

namespace styxmtr::dsp {

inline constexpr int kMaxLevel = 160;
inline constexpr int kDefaultPoints = 2000;
inline constexpr double kDefaultRefDbfs = -10.0;
inline constexpr double kDefaultRangeDb = 60.0;

FVec windowValues(const std::string& name, int n);

struct Sweep {
    double centerHz = 0.0;
    double spanHz = 0.0; // half the width, as in LogRunner
    std::string points;
    std::string scopeMode = "fixed";
    double rangeDb = kDefaultRangeDb;
    bool outOfRange = false;
    std::vector<std::pair<std::string, int>> beacons;
    std::vector<int> peaks;
    std::optional<double> s9BelowRefDb;
    // How long the samples of this pass last, in seconds (hop x averages / rate):
    // the display smooths per time, not per pass (requested by the author, 20 Dec
    // 2026: at 1.344 MS/s the curve was more restless than at 0.768).
    double frameSeconds = 0.0;

    double lowHz() const { return centerHz - spanHz; }
    double highHz() const { return centerHz + spanHz; }
    // As a record for the wire protocol, with the properties that pluto_wire
    // packs in as well (low_hz, high_hz, edges, width_hz, hz_per_point); frame_s.
    wire::Value toRecord() const;
};

class Spectrum {
public:
    Spectrum(double rateHz, double loHz, double lnbLoHz, int points = kDefaultPoints, double spanHz = 0.0,
             std::optional<double> centerHz = {}, int nfft = 8192, int averages = 8, double refDbfs = kDefaultRefDbfs,
             double rangeDb = kDefaultRangeDb, double beaconOffsetHz = 0.0, const std::string& window = "hann",
             bool dcBlock = true);

    // Feed one block; returns a finished pass if one was completed.
    std::optional<Sweep> feed(const CVec& block);
    // All frames this block completes. Like Python, feed returns only the last
    // one; when blocks arrive less often than frames, that capped the frame
    // rate (Speed fast = medium, measured).
    std::vector<Sweep> feedAll(const CVec& block);
    void discard();
    void reset();

    void setView(std::optional<double> centerHz, std::optional<double> spanHz);
    void setRef(double refDbfs) {
        refDbfs_ = refDbfs;
        if (zoomed_) {
            zoomed_->setRef(this->refDbfs());
        }
    }
    void setRange(double rangeDb);
    void setBeaconOffset(double hz);
    void setWindow(const std::string& name);
    void setAverages(int averages);
    // FFT length, i.e. the resolution; the averaging in progress is discarded.
    void setNfft(int nfft);
    void setEdges(double lowHz, double highHz);
    // Edges and zoom level in one go.
    void setEdges(double lowHz, double highHz, int zoom);
    // Zoom FFT: from zoom level 2 on, the image no longer comes from the FFT over
    // the whole window but from a second one: the centre of the visible section is
    // mixed to 0 Hz, the rate divided by up to `zoom`, then the same FFT. This way
    // the bins get finer with the zoom. The power over the whole window
    // (lastPower, bandPower, peakDbfs: beacon, S-meter, path checker) is computed
    // as before. 1 = off.
    void setZoom(int zoom);
    int zoom() const { return zoom_; }
    // The factor by which the zoom FFT divides the rate; 1 = no zoom FFT.
    int decimation() const { return zoomed_ ? decimation_ : 1; }
    // Width of one bin in the image (finer than binHz with the zoom FFT).
    double displayBinHz() const { return zoomed_ ? zoomed_->binHz() : binHz(); }
    int nfft() const { return nfft_; }
    int averages() const { return averages_; }
    int hop() const { return hop_.value_or(nfft_); }
    double rateHz() const { return rate_; }
    // Reference level of the image. With the zoom FFT it is lower by zoomLiftDb:
    // the bins are narrower by the decimation factor, so the noise per bin is
    // lower by 10*log10(factor). This keeps the noise floor at its height in the
    // image while zooming; a tone keeps its level on the scale.
    double refDbfs() const { return refDbfs_ - zoomLiftDb(); }
    double zoomLiftDb() const { return zoomed_ ? 10.0 * std::log10(double(decimation_)) : 0.0; }
    void setHop(std::optional<int> hop);
    void setPeaks(int count) {
        peakCount_ = count;
        if (zoomed_) {
            zoomed_->setPeaks(count);
        }
    }
    void retarget(double loHz, double lnbLoHz, double beaconOffsetHz);

    double binHz() const { return rate_ / nfft_; }
    double hzPerPoint() const { return span_ / points_; }
    double basebandOf(double downlinkHz) const;
    // For the path checker and S-meter: power above the base level, peak.
    std::optional<double> bandPower(double downlinkHz, double widthHz) const;
    std::optional<double> peakDbfs(double downlinkHz, double widthHz) const;
    std::optional<double> bandPowerLocal(double downlinkHz, double widthHz, double aroundHz = 40'000.0) const;
    // How many dB the signal at aHz lies above the one at bHz (level_ratio_db).
    std::optional<double> levelRatioDb(double aHz, double aWidthHz, double bHz, double bWidthHz) const;
    // The total power in the window including noise, as the level of a tone in
    // dBFS (divided by the noise bandwidth of the window): a full-scale tone
    // gives 0 dBFS. For the S-meter without beacon.
    std::optional<double> channelDbfs(double downlinkHz, double widthHz) const;
    // The power in the window spread evenly over it, as the level one bin shows:
    // the sum of the bins divided by widthHz / binHz. For the S9 reference on the
    // beacon: unlike the peak bin it does not follow the modulation, because the
    // channel power of a PSK beacon stays constant while its spectrum changes shape.
    std::optional<double> channelPerBinDbfs(double downlinkHz, double widthHz) const;
    // Track reference level and range from one pass (beacon image).
    void autoscale(const Sweep& sweep, double headroomDb = 10.0);
    double beaconOffsetHz() const { return beaconOffset_; }
    double centerHz() const { return center_; }
    double spanHz() const { return span_; }
    std::vector<std::pair<std::string, int>> beaconColumns() const;
    const DVec& lastPower() const { return power_; }

private:
    void computeEdges();
    void takePower();
    Sweep sweep();
    // Set up the zoom FFT again (level, section, geometry or timing changed).
    void configureZoom();
    // Timing of the zoom FFT derived from our own: the same number of frames per second.
    void zoomClock();
    // Put mixer and zoom spectrum onto the centre of the visible section.
    bool aimZoom();
    // Swap LO and beacon offset without discarding the averaging.
    void relocate(double loHz, double lnbLoHz, double beaconOffsetHz);
    void dropZoom();
    DVec columnValues(const DVec& power) const;
    std::vector<int> peakColumns(const DVec& db) const;
    std::optional<std::pair<int, int>> bins(double downlinkHz, double widthHz) const;

    double rate_;
    double lo_;
    double lnbLo_;
    int points_;
    double span_;
    double center_;
    int nfft_;
    int averages_;
    std::optional<int> hop_;
    double refDbfs_;
    double rangeDb_;
    double beaconOffset_;
    std::string window_;
    int peakCount_ = 0;
    FVec win_;
    double windowPower_;
    CVec rest_;
    DVec sum_;
    DVec power_;
    int count_ = 0;
    std::vector<long long> edges_;
    bool dcBlock_;
    std::optional<cd> dc_;
    int zoom_ = 1;
    int decimation_ = 1;
    double zoomShiftHz_ = 0.0; // baseband of the section centre
    std::unique_ptr<Nco> nco_;
    std::unique_ptr<Decimator> decimator_;
    std::unique_ptr<Spectrum> zoomed_;
};

} // namespace styxmtr::dsp
