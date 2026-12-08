// The pre-roll for Auto-VFO and Auto-RIT: the last seconds of reception at
// 8 kHz. Port of AutotuneRing from plutotrx/rig_parts/autotune.py (the Python predecessor in the
// AdalmPluto project).
//
// feed comes from the receive chain (processing thread, under the rig's lock).
// When the reception is no longer valid (different frequency, different RIT, different
// mode, transmitted), the buffer starts over. Outside USB
// and LSB and while transmitting nothing is decimated.
#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <string>

#include "dsp/resample.h"
#include "dsp/types.h"

namespace styxmtr::rig {

inline constexpr double kAutotunePreS = 5.0; // PRE_S

// What keeps the pre-roll valid: frequency, mode, transmitting, receive offset.
struct AutotuneStamp {
    std::int64_t freqHz = 0;
    std::string mode;
    bool tx = false;
    double rit = 0.0;
    bool operator==(const AutotuneStamp&) const = default;
};

bool autotuneMode(const std::string& mode); // AUTOTUNE_MODES: USB and LSB

class AutotuneRing {
public:
    AutotuneRing(double rateHz, std::function<AutotuneStamp()> stamp, double seconds = kAutotunePreS);

    void reset();
    void feed(const dsp::CVec& baseband);
    double seconds() const;
    dsp::CVec snapshot() const;
    double rateHz() const { return rate_; }

    // While Auto-VFO or Auto-RIT is listening, it receives every new block here.
    std::function<void(const dsp::CVec&)> listener;

private:
    dsp::Decimator decimator_;
    double rate_;
    std::size_t limit_;
    std::function<AutotuneStamp()> stamp_;
    std::optional<AutotuneStamp> last_;
    std::deque<dsp::CVec> chunks_;
    std::size_t size_ = 0;
};

} // namespace styxmtr::rig
