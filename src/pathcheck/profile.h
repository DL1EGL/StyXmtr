// Test signal sequence and target values of the path checker. Port of
// plutotrx/pathcheck/profile.py (the Python predecessor in the AdalmPluto project).
// A profile as a JSON file overrides any values; those not named keep their defaults.
#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace styxmtr::pathcheck {

// The segments. Levels in dBFS at the input of the TX chain.
struct Sequence {
    double rateHz = 48'000.0;
    double gapS = 0.2;
    double fadeS = 0.005; // soft edges: a click would be broadband
    double leadS = 0.3;   // silence so the chains can settle
    double tailS = 0.5;

    double chirpS = 0.5;
    double chirpF1Hz = 200.0;
    double chirpF2Hz = 3'400.0;
    double chirpDbfs = -6.0;

    double pilotS = 2.0;
    double pilotHz = 1'000.0;
    double pilotDbfs = -12.0;

    double sweepS = 5.0;
    double sweepF1Hz = 100.0;
    double sweepF2Hz = 3'500.0;
    double sweepDbfs = -12.0;

    double noiseS = 3.0;
    double noiseF1Hz = 100.0;
    double noiseF2Hz = 3'500.0;
    double noiseDbfsRms = -20.0;
    long long noiseSeed = 0x5EED;

    double twotoneS = 2.0;
    std::array<double, 2> twotoneHz{700.0, 1'900.0};
    double twotoneDbfsEach = -18.0;

    double stairHz = 1'000.0;
    double stairFromDbfs = -42.0;
    double stairToDbfs = -6.0;
    int stairSteps = 7;
    double stairStepS = 0.5;

    double silenceS = 1.0;

    // "eingebaut" (built-in): the bundled German sample (CC0); empty: no speech;
    // otherwise the path to a 16-bit WAV at the sample rate of the sequence.
    std::string speechWav = "eingebaut";
    double speechPeakDbfs = -6.0;

    // What runs between the two chirps, in this order.
    std::vector<std::string> parts{"pilot", "sweep", "noise", "twotone", "stair", "silence"};
};

// Target values of one level. Empty means: informational value, no traffic light.
struct Targets {
    std::optional<double> amplitudeDb = 1.0;
    std::optional<double> groupDelayMs = 3.0;
    std::optional<double> thdPercent = 1.0;
    std::optional<double> imd3Db = -40.0;
    std::optional<double> freqErrorHz = 1.0;
    std::optional<double> linearityDb = 1.0;
    std::optional<double> carrierDb = 40.0;
    std::optional<double> sidebandDb = 40.0;
    std::optional<double> imageDb = 40.0;
    std::optional<double> snrDb;
    std::optional<double> speechNsim;
    std::optional<double> latencyMs;
    std::optional<double> driftPpm;

    // The target value for a name such as "amplitude_db" (as in Python).
    std::optional<double> byName(const std::string& name) const;
};

struct Profile {
    std::string name = "standard";
    Sequence sequence;
    std::array<double, 2> bandHz{300.0, 3'000.0};
    double minCoherence = 0.9;
    // Amplitude response from power spectra (for a path with phase noise).
    bool powerResponse = false;
    std::map<std::string, Targets> targets = defaultTargets();

    static std::map<std::string, Targets> defaultTargets();
};

// Defaults, or a JSON file laid over them. Unknown keys are an error
// (std::invalid_argument), as in Python. The "safety" section belongs to level C
// and is only skipped here.
Profile loadProfile(const std::string& path = {});
// The same from a JSON text.
Profile profileFromJson(const std::string& text);

} // namespace styxmtr::pathcheck
