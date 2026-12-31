#include "device/optional_library.h"

#include <cstdlib>
#include <filesystem>

#include "base/dynlib.h"
#include "core/exe_dir.h"
#include "device/backend.h"

namespace styxmtr::device {

namespace fs = std::filesystem;

namespace {

std::vector<fs::path> candidates(const OptionalLibrary& wanted) {
    std::vector<fs::path> folders;
    if (const char* env = std::getenv(wanted.folderVariable); env != nullptr && *env != '\0') {
        folders.emplace_back(env);
    }
    if (const fs::path here = core::exeDir(); !here.empty()) {
        folders.push_back(here);
#ifdef __APPLE__
        folders.push_back(here.parent_path() / "Frameworks");
#endif
    }
#ifdef __APPLE__
    folders.emplace_back("/opt/homebrew/lib");
    folders.emplace_back("/usr/local/lib");
#endif
    std::vector<fs::path> out;
    for (const fs::path& folder : folders) {
        for (const std::string& name : wanted.files) {
            out.push_back(folder / name);
        }
    }
#if !defined(_WIN32) && !defined(__APPLE__)
    // The package of the system, by name alone.
    out.insert(out.end(), wanted.files.begin(), wanted.files.end());
#endif
    return out;
}

} // namespace

LoadedLibrary loadOptionalLibrary(const OptionalLibrary& wanted) {
    std::string incomplete;
    for (const fs::path& path : candidates(wanted)) {
        std::error_code error;
        if (path.has_parent_path() && !fs::exists(path, error)) {
            continue;
        }
        void* handle = dynlib::open(path);
        if (handle == nullptr) {
            if (path.has_parent_path()) {
                incomplete = path.string() +
                             " lässt sich nicht laden (falsche Bitbreite, oder eine Datei daneben fehlt)";
            }
            continue;
        }
        std::string missing;
        for (const std::string& symbol : wanted.symbols) {
            if (dynlib::symbol(handle, symbol.c_str()) == nullptr) {
                missing += (missing.empty() ? "" : ", ") + symbol;
            }
        }
        if (missing.empty()) {
            return {handle, path.string()};
        }
        incomplete = path.string() + " ist keine brauchbare " + wanted.name + " (es fehlen: " + missing + ")";
    }
    throw DeviceError((incomplete.empty() ? wanted.name + " nicht gefunden" : incomplete) + ". " + wanted.installHint);
}

void* librarySymbol(void* handle, const char* name) {
    return dynlib::symbol(handle, name);
}

} // namespace styxmtr::device
