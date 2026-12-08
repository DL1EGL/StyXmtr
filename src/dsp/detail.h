// The detail view. Port of plutotrx/dsp/detail.py (the Python predecessor in the
// AdalmPluto project): IF spectrum around the VFO, audio spectrum and oscilloscope
// of the audio. It only computes while someone is asking (2 s after the last read).
#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <utility>
#include <optional>
#include <string>

#include "dsp/resample.h"
#include "dsp/types.h"
#include "wire/value.h"

namespace styxmtr::dsp {

double detailAudioSpanHz(const std::string& family); // ssb, am, fm, cw
double detailIfSpanHz(const std::string& family);
// The detail view delivers the audio at least this wide: the span slider of the
// UI goes up to 6 kHz.
inline constexpr double kDetailSpanMaxHz = 6000.0;
// Finer sampling at small spans: the rate before the FFT is divided by at most 4.
// More would be finer but sluggish (at 4 one frame already covers about 0.34 s).
inline constexpr int kDetailMaxDecimation = 4;
// The shown section should have at least this many points; only below that is the rate divided.
inline constexpr double kDetailWantedPoints = 400.0;
// Decimation factor for a section: viewHz is the shown width (IF: half, around the
// VFO; audio: from 0 up), widthHz the full width. 1, 2 or 4; never so far that the
// section reaches beyond 80 % of the new Nyquist limit.
int detailDecimation(double viewHz, double widthHz, double rateHz);

class DetailView {
public:
    explicit DetailView(double rateHz = 48'000.0, const std::string& ifWindow = "hann");
    void setIfWindow(const std::string& name);
    bool wanted() const;
    // What the UI currently shows (span slider): IF +-ifViewHz around the VFO,
    // audio 0 to audioViewHz. 0 = not given, then the full width.
    void setViews(double ifViewHz, double audioViewHz);
    int ifDecimation() const { return ifD_; }
    int audioDecimation() const { return audioD_; }
    // rateHz: the rate of iq; 0 = that of the view (48 kHz). WFM delivers its
    // IF at 336 kHz so that the whole station is visible.
    void feedIf(const CVec& iq, double vfoHz, double spanHz, double rateHz = 0.0);
    // passbandHz: the passband of the channel filter in the audio. If it is known,
    // the scale measures the noise floor only there.
    void feedAudio(const FVec& audio, double spanHz, std::optional<std::pair<double, double>> passbandHz = {});
    // Like read() in Python: a dictionary, or null as long as there is nothing.
    wire::Value read(int waveDivMs = 300);
    // Tests only: pretend that someone has just asked.
    void markAsked() { asked_ = std::chrono::steady_clock::now(); }

private:
    struct Scale {
        std::optional<double> floorDb;
        std::string operator()(DVec db, std::size_t from = 0, std::size_t to = SIZE_MAX);
    };
    void feedWave(const FVec& audio);
    std::size_t binsFor(double spanHz) const;
    void fillIfFreqs(double rateHz);
    void fillAudioFreqs(double rateHz);
    template <typename Vec>
    static void keepRaw(Vec& raw, const Vec& block);

    double rate_;
    DVec window_;
    double gain_;
    std::string ifWindowName_;
    DVec ifWindow_;
    double ifGain_;
    DVec ifFreqs_;
    double ifRate_ = 0.0;
    DVec audioFreqs_;
    double audioSpanHz_;
    std::size_t audioBins_;
    CVec ifBuf_;
    FVec audioBuf_;
    Scale ifScale_;
    Scale audioScale_;
    std::string ifPoints_;
    double ifCenterHz_ = 0.0;
    double ifSpanHz_;
    std::string audioPoints_;
    FVec waveRing_;
    std::size_t wavePos_ = 0;
    long long seq_ = 0;
    // Counted per view: this lets the curve recognise a new frame even when it
    // equals the previous one (silence in RADE).
    long long ifSeq_ = 0;
    long long audioSeq_ = 0;
    std::chrono::steady_clock::time_point asked_{};
    // Finer sampling: decimation factor, decimator and mixer phase per half (IF, audio).
    double ifViewHz_ = 0.0;
    double audioViewHz_ = 0.0;
    int ifD_ = 1;
    int audioD_ = 1;
    std::unique_ptr<Decimator> ifDecim_;
    std::unique_ptr<Decimator> audioDecim_;
    double ifPhase_ = 0.0;
    // The latest input values per half: a new decimation factor recomputes them at once.
    CVec ifRaw_;
    FVec audioRaw_;
};

} // namespace styxmtr::dsp
