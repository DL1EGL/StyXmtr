// Level A: the real TX chain fed into the real RX chain, without a Pluto.
// Port of plutotrx/pathcheck/loopback.py (the Python predecessor in the
// AdalmPluto project).
//
// The TX chain places the signal next to its LO, offset by the NCO shift; the RX
// chain gets an LO that is offset by exactly the same amount from the IF of the
// downlink frequency. Beacon correction zero, no noise: whatever deviates from
// the ideal here comes from our own code.
#pragma once

#include <memory>
#include <string>

#include "core/config.h"
#include "pathcheck/iqtap.h"
#include "pathcheck/numeric.h"

namespace styxmtr::pathcheck {

// A frequency in the SSB section of the narrowband transponder, far away from the beacons.
inline constexpr double kDefaultDownlinkHz = 10'489'650'000.0;
// As much audio per call as LogRunner delivers (20 ms at 48 kHz).
inline constexpr std::size_t kBlock = 960;

// What was active in the chains; recorded in the result and in the history.
struct Stages {
    std::string mode;
    std::string tbw;
    int compLevel = 0;
    double clipDb = 0.0;
    double presenceDb = 0.0;
    double highpassHz = 0.0;
    bool alc = false;
    double driveDbfs = 0.0;
    std::string rxAgc;
    std::string rxFilter;
    std::string rxNr;
    double txRateHz = 0.0;
};

// The chain that is meant to be neutral: everything that shapes the signal is off.
core::Config neutralConfig(const core::Config& cfg);

struct LevelARun {
    DVec audio;
    Stages stages;
    std::unique_ptr<IqTap> tap;
};

// Runs `audio` (48 kHz) through transmit and receive. Throws std::invalid_argument
// if the frequency is not on QO-100 or the chain rejects it.
LevelARun runLevelA(const FVec& audio, const core::Config& cfg, const std::string& mode = "USB",
                    double downlinkHz = kDefaultDownlinkHz, const std::string& tbw = {}, double pilotHz = 1'000.0);

} // namespace styxmtr::pathcheck
