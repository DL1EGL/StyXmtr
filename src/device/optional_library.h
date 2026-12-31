// A library that StyXmtr does not bring along and loads when a device needs it
// (librtlsdr, libairspyhf).
#pragma once

#include <string>
#include <vector>

namespace styxmtr::device {

struct OptionalLibrary {
    std::string name;               // for messages
    const char* folderVariable;     // environment variable naming a folder to look in first
    std::vector<std::string> files; // file names of this system, the best first
    std::vector<std::string> symbols; // what it must have
    std::string installHint;
};

struct LoadedLibrary {
    void* handle = nullptr;
    std::string file;
};

// Throws DeviceError with the reason and the hint.
LoadedLibrary loadOptionalLibrary(const OptionalLibrary& wanted);

// The function of this name into the pointer; nullptr if the library lacks it.
void* librarySymbol(void* handle, const char* name);
template <typename T>
void bindSymbol(void* handle, T& target, const char* name) {
    target = reinterpret_cast<T>(librarySymbol(handle, name));
}

} // namespace styxmtr::device
