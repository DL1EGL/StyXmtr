// One run of the path checker: generate, send through the path, align, evaluate,
// store. Port of plutotrx/pathcheck/run.py (the Python predecessor in the AdalmPluto
// project); only level A is implemented.
//
// Results are stored under <datadir>/runs/<time>_<level>_<mode>/: tx.wav, rx.wav and
// result.json. The history is history.jsonl, one line per run (Python uses SQLite;
// a text file needs no additional library here).
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "core/config.h"
#include "pathcheck/generator.h"
#include "pathcheck/loopback.h"
#include "pathcheck/profile.h"

namespace styxmtr::pathcheck {

// The pilot must stand this far above its surroundings before it may correct the frequency.
inline constexpr double kMinPilotProminenceDb = 14.0;
// Above this value means "no measurable noise".
inline constexpr double kSnrCapDb = 150.0;

using Values = std::map<std::string, double>;

struct Analysis {
    Values values;
    double pilotProminenceDb = std::nan("");
};

// All measurements from the transmitted signal `sig` and the aligned received signal `y`.
Analysis analyzeRun(const TestSignal& sig, const Profile& profile, DVec y);

// Align and evaluate; remarks go into `notes`.
Values alignAndMeasure(const TestSignal& sig, const Profile& profile, const DVec& rx, const IqTap* tap,
                       const std::string& mode, std::vector<std::string>& notes);

struct Metric {
    const char* key;
    const char* label;
    const char* unit;
    const char* target; // "" = informational value
    const char* rule;   // "max", "max_signed", "min"
    int digits;
};

const std::vector<Metric>& metrics();
// Traffic light against the target value: "gruen" (green), "gelb" (yellow), "rot" (red) or "info".
std::string verdict(const Metric& m, std::optional<double> value, const Targets& targets);
std::string consoleTable(const Values& values, const Targets& targets, const Values* previous, const Values* baseline);

struct RunOptions {
    std::string level = "A";
    std::string mode = "USB";
    int runs = 1;
    std::string dataDir; // empty: defaultDataDir()
    bool asConfigured = false;
    std::string tbw;
    bool baseline = false;
    double downlinkHz = kDefaultDownlinkHz;
    std::map<std::string, DVec> overrides; // segments supplied from outside (cross-check)
};

struct RunResult {
    int runId = 0;
    std::string folder;
    Values values;
    std::string console;
    std::vector<std::string> notes;
};

// <LOGRUNNER_HOME or ~/LogRunner>/styxmtr/pathcheck
std::string defaultDataDir();

// Performs one run. Throws std::invalid_argument for a level that does not exist here.
RunResult run(const Profile& profile, const core::Config& cfg, const RunOptions& options);

} // namespace styxmtr::pathcheck
