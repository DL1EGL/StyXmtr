// TX audio from outside: PCM converted to the chain's rate. Port of
// TxAudioFeed in plutotrx/rig_parts/audio.py (the Python predecessor in the AdalmPluto project).
//
// LogRunner sends 16-bit PCM at 8 or 16 kHz; for each rate one upsampler
// to 48 kHz is created once. Audio is always accepted, even when not keyed; after
// one second the oldest falls out. It is pulled at the Pluto's pace,
// missing samples as silence, never as repetition. When keyed, the
// hand-over first waits for a pre-fill (set_prefill), and again after a gap.
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "dsp/types.h"
#include "dsp/upconv.h"

namespace styxmtr::rig {

inline constexpr double kTxSignalHz = 3'400.0;
inline constexpr double kTxBufferS = 1.0;

class TxAudioFeed {
public:
    explicit TxAudioFeed(int audioRateHz = 48'000, double signalHz = kTxSignalHz, double bufferS = kTxBufferS);

    // Upsampling factor for the rate; throws std::invalid_argument if there is no integer one.
    int factorFor(int rateHz) const;
    // Accepts PCM; returns the number of samples after conversion.
    std::int64_t submit(const std::string& pcm, int rateHz);
    void setPrefill(double seconds);
    // Exactly `samples` values; missing ones as silence.
    dsp::FVec pull(std::size_t samples, bool keyed = true);
    std::size_t pending() const;
    void reset();

    std::int64_t dropped() const;
    std::int64_t underruns() const;
    std::int64_t gaps() const;

private:
    dsp::Interpolator* interpolator(int rateHz);

    int audioRate_;
    double signal_;
    std::size_t maxSamples_;
    std::map<int, std::unique_ptr<dsp::Interpolator>> interpolators_; // nullptr for factor 1
    mutable std::mutex mutex_;
    dsp::FVec buffer_;
    std::int64_t dropped_ = 0;
    std::int64_t underruns_ = 0;
    std::int64_t gaps_ = 0;
    std::size_t prefill_ = 0;
    bool primed_ = false;
};

} // namespace styxmtr::rig
