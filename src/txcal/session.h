// One run of the TX offset calibration, step by step.
//
// 1. Up front, without transmitting: callsign, frequency window, duration.
// 2. Pause since the previous run: wait it out (control run) or refuse.
// 3. Wait for the beacon; without the beacon there is no calibration.
// 4. Listen on the channel the measuring signal is meant for. Busy: no run.
// 5. Capture on, measuring frame out, the watch every 50 ms: abort,
//    transmit time, beacon, power per hertz of the own echo against the
//    beacon. One reason is enough.
// 6. After the frame keep capturing until the echo is complete.
// 7. Afterwards **always**: transmitter off, capture closed (also on errors).
// 8. Search the echo (dsp/pskcal.h); the suggested TX offset is the current one
//    minus the measured deviation. It is not applied here; the user decides.
//
// The run reaches the device only through Port: the rig in the program, a fake
// in the tests.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "dsp/pskcal.h"
#include "dsp/types.h"
#include "txcal/safety.h"

namespace styxmtr::txcal {

// Tick of the watch.
inline constexpr double kTickS = 0.05;
// Pictures for the level against the beacon: this many of the latest are averaged.
inline constexpr std::size_t kLevelFrames = 4;
// Limit of the TX offset, like Radio::kOffsetLimitHz.
inline constexpr double kOffsetLimitHz = 100'000.0;
// The transmitter stays keyed this long after the frame, so that the end of the
// frame leaves the transmit buffer before the PTT drops.
inline constexpr double kTxTailS = 1.0;

struct Capture {
    dsp::CVec iq;
    double rateHz = 0.0;
    // Where the echo centre would lie without a transmit error in the baseband
    // of the capture: beacon-corrected, as reception shows it.
    double expectedHz = 0.0;
};

class Port {
public:
    virtual ~Port() = default;
    virtual bool beaconLocked() = 0;
    virtual double beaconDownlinkHz() = 0;
    virtual double binHz() = 0;
    // One picture: the bins around downlinkHz (width widthHz) and the median of
    // the surroundings aroundHz. Empty if there is none (yet).
    virtual std::optional<Snapshot> snapshot(double downlinkHz, double widthHz, double aroundHz) = 0;
    // On: key the transmitter and start the measuring frame from its beginning.
    // Off must always work and must not throw.
    virtual void transmit(bool on) = 0;
    virtual void startCapture() = 0;
    virtual Capture stopCapture() = 0;
    virtual double nowS() = 0; // monotonic
    virtual void waitS(double seconds) = 0;
    virtual bool abortRequested() = 0;
    // Where the run is: "pause", "beacon", "listen", "transmit", "echo", "evaluate".
    virtual void phase(const std::string& /*key*/) {}
    // One line for the log: what the watch measures per tick.
    virtual void trace(const std::string& /*line*/) {}
};

struct Request {
    double centreDownlinkHz = 0.0; // where the centre of the measuring signal should land
    double currentOffsetHz = 0.0;  // the TX offset it is transmitted with
    std::string callsign;
    int run = 0;
    Settings settings;
    std::optional<double> lastTxEndS; // end of the previous run (nowS time)
    bool waitForPause = false;        // control run: wait instead of refusing
};

struct Outcome {
    bool ok = false;
    std::string reason;           // empty if ok
    bool transmitted = false;     // whether the transmitter was ever keyed
    std::optional<double> txEndS; // when it was last released, for the pause
    double txSeconds = 0.0;
    std::optional<double> listenDb;
    std::optional<double> ownMaxDb;
    dsp::PskEchoResult echo;
    double suggestedOffsetHz = 0.0;
    std::vector<std::string> notes;
};

Outcome runCalibration(Port& port, const Request& request);

} // namespace styxmtr::txcal
