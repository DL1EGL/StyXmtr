// The folder of the running program, without Qt (the core also runs in the service).
// On macOS the program lives in the bundle under Contents/MacOS; bundled
// libraries are next to it in Contents/Frameworks.
#pragma once

#include <filesystem>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <cstdint>
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

namespace styxmtr::core {

inline std::filesystem::path exeDir() {
    namespace fs = std::filesystem;
#ifdef _WIN32
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return n > 0 ? fs::path(std::wstring(buf, n)).parent_path() : fs::path();
#elif defined(__APPLE__)
    char buf[4096] = {};
    std::uint32_t size = sizeof buf;
    if (_NSGetExecutablePath(buf, &size) != 0) {
        return {};
    }
    std::error_code error;
    const fs::path real = fs::canonical(fs::path(buf), error);
    return (error ? fs::path(buf) : real).parent_path();
#else
    char buf[4096] = {};
    const ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    return n > 0 ? fs::path(std::string(buf, std::size_t(n))).parent_path() : fs::path();
#endif
}

} // namespace styxmtr::core
