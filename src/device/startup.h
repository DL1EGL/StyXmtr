// Brings the Pluto into a known initial state, before anything else.
// Port of plutotrx/device/startup.py (the Python predecessor in the AdalmPluto
// project): what we have not set ourselves, we must not assume.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "core/config.h"
#include "device/backend.h"

namespace styxmtr::device {

struct ItemResult {
    std::string where;
    std::string wanted;
    std::optional<std::string> found;
    bool ok = true;
    std::string note;
    bool changed() const { return found && note.rfind("war schon", 0) != 0; }
};

struct StartupReport {
    std::vector<ItemResult> results;
    std::map<std::string, std::string> observed;
    std::string fir;
    std::vector<std::string> errors;
    std::string summary() const;
    std::string text() const;
};

StartupReport bringUp(Backend& backend, const core::Config& config, bool withFir = true);

// The clock correction (Settings > TRX control): with xo_correction_write it
// writes xo_correction_ppm into the Pluto, before LOs and sample rate are set,
// so they are computed with the corrected clock. Without it the Pluto keeps
// what is in it, possibly from another program. Returns the line for the log.
std::string applyClockCorrection(Backend& backend, const core::Config& config);

} // namespace styxmtr::device
