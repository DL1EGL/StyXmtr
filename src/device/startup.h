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

} // namespace styxmtr::device
