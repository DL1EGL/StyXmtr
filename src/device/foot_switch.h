// Foot switch as PTT: what follows for the PTT from the state of a status line
// (CTS, DSR or DCD on the FTDI adapter). Pure computation without serial port
// and without Qt, so that it can be tested completely (tests/tst_ptt.cpp).
// The line is read by app/foot_switch.
//
// - Debouncing: a new state only applies once it has been stable for kDebounce.
// - Hold: pressing keys, releasing unkeys. Latching: each press toggles,
//   judged by what the rig is currently doing (if it switched off by itself,
//   the next press keys again).
// - Invert for switches with a normally closed contact.
// - Armed only after one "released": a foot that is already on the pedal at
//   start, when plugging in or after a change does not transmit.
// - At most maxKeyed() in one go, holding and latching alike (one setting for
//   foot switch, MIDI and console); 0 = none of its own, the TX guard applies.
// - Line gone (adapter unplugged) or switched off: a PTT given by the foot
//   switch is withdrawn.
#pragma once

#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>

namespace styxmtr::device {

class FootSwitchLogic {
public:
    using Clock = std::chrono::steady_clock;
    enum class Mode { Hold, Toggle };

    static constexpr std::chrono::milliseconds kDebounce{20};
    // Factory value of maxKeyed(): 2 minutes.
    static constexpr std::chrono::seconds kMaxKeyedDefault{120};

    // setPtt: key or unkey, true = succeeded. tx: is the rig transmitting right now?
    FootSwitchLogic(std::function<bool(bool)> setPtt, std::function<bool()> tx);

    void setMode(Mode mode);
    void setInverted(bool inverted);
    void setMaxKeyed(std::chrono::seconds max) { maxKeyed_ = std::max(max, std::chrono::seconds(0)); }
    std::chrono::seconds maxKeyed() const { return maxKeyed_; }
    Mode mode() const { return mode_; }
    bool inverted() const { return inverted_; }

    // Reports the raw state of the line (nullopt = line gone), regularly about
    // every 10 ms, even if it does not change: this drives debouncing and the
    // maximum duration.
    void update(std::optional<bool> line, Clock::time_point now = Clock::now());
    // Switched off: withdraws a given PTT; afterwards armed again only after
    // one release.
    void release();

    // Debounced and inverted: is the foot on the pedal right now?
    bool pressed() const { return pressed_; }
    // Is the line there (adapter open and readable)?
    bool present() const { return present_; }
    // Has the foot been on the pedal since start/plug-in (and therefore does not transmit)?
    bool waitingForRelease() const { return present_ && !armed_; }
    // Has the foot switch given the PTT right now?
    bool keyed() const { return keyed_; }
    // Keyed for maxKeyed() and withdrawn (until the next press).
    bool timedOut() const { return timedOut_; }

private:
    void edge(bool down, Clock::time_point now);
    void unkey();

    std::function<bool(bool)> setPtt_;
    std::function<bool()> tx_;
    Mode mode_ = Mode::Hold;
    bool inverted_ = false;
    bool present_ = false;
    bool armed_ = false;
    bool pressed_ = false;
    std::optional<bool> stable_;    // debounced, nullopt = none yet
    std::optional<bool> candidate_; // the last one read, not yet debounced
    Clock::time_point candidateSince_{};
    bool keyed_ = false;
    Clock::time_point keyedSince_{};
    bool timedOut_ = false;
    std::chrono::seconds maxKeyed_ = kMaxKeyedDefault;
};

} // namespace styxmtr::device
