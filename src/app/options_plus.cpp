#include "app/options_plus.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <cwchar>
#elif defined(__APPLE__)
#include <IOKit/hidsystem/IOHIDLib.h>
#include <libproc.h>
#include <signal.h>
#include <unistd.h>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#endif

namespace styxmtr::app {

#if defined(_WIN32) || defined(__APPLE__)

namespace {

// The parts of Options+ that talk to the console (measured on Windows): the
// agent redirects keys and rotary encoders, the plugin service draws the display
// keys. When only the agent was no longer running, StyXmtr's image flashed up
// briefly and the plugin service immediately painted its own over it.
#if defined(_WIN32)
const wchar_t* const kNames[] = {L"logioptionsplus_agent.exe", L"LogiPluginService.exe", L"LogiPluginServiceExt.exe"};
#else
// macOS (measured on the Mac mini): LogiPluginServiceNative in addition.
const char* const kNames[] = {"logioptionsplus_agent", "LogiPluginService", "LogiPluginServiceExt",
                              "LogiPluginServiceNative"};
#endif

// Calls `each` for every running process of Options+ with its ID.
template <typename Each>
void forEachProcess(Each each) {
#if defined(_WIN32)
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof entry;
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) {
        for (const wchar_t* name : kNames) {
            if (_wcsicmp(entry.szExeFile, name) == 0) {
                each(entry.th32ProcessID);
            }
        }
    }
    CloseHandle(snapshot);
#else
    const int count = proc_listallpids(nullptr, 0);
    if (count <= 0) {
        return;
    }
    std::vector<pid_t> pids(std::size_t(count) + 32);
    const int filled = proc_listallpids(pids.data(), int(pids.size() * sizeof(pid_t)));
    char found[2 * MAXCOMLEN + 1];
    for (int i = 0; i < filled; ++i) {
        const pid_t pid = pids[std::size_t(i)];
        if (pid <= 0 || proc_name(pid, found, sizeof found) <= 0) {
            continue;
        }
        for (const char* name : kNames) {
            if (std::strcmp(found, name) == 0) {
                each(pid);
            }
        }
    }
#endif
}

} // namespace

bool optionsPlusRunning() {
    bool running = false;
    forEachProcess([&](auto) { running = true; });
    return running;
}

bool stopOptionsPlus() {
#if defined(__APPLE__)
    // launchd (com.logi.cp-dev-mgr, KeepAlive on unsuccessful exit) restarts the
    // agent immediately if it only gets a signal. Removed from the session, it
    // stays off until the next login; that needs no administrator rights.
    const std::string bootout = "launchctl bootout gui/" + std::to_string(getuid()) +
                                "/com.logi.cp-dev-mgr >/dev/null 2>&1";
    std::system(bootout.c_str());
#endif
    forEachProcess([](auto pid) {
#if defined(_WIN32)
        HANDLE process = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
        if (process != nullptr) {
            TerminateProcess(process, 0);
            WaitForSingleObject(process, 2000);
            CloseHandle(process);
        }
#else
        kill(pid, SIGTERM);
#endif
    });
#if defined(__APPLE__)
    // SIGTERM does not act immediately: wait up to 2 s for it to end.
    for (int i = 0; i < 20 && optionsPlusRunning(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
#endif
    return !optionsPlusRunning();
}

#else

bool optionsPlusRunning() {
    return false;
}

bool stopOptionsPlus() {
    return true;
}

#endif

#if defined(__APPLE__)

bool inputMonitoringGranted() {
    return IOHIDCheckAccess(kIOHIDRequestTypeListenEvent) == kIOHIDAccessTypeGranted;
}

void requestInputMonitoring() {
    IOHIDRequestAccess(kIOHIDRequestTypeListenEvent);
}

#else

bool inputMonitoringGranted() {
    return true;
}

void requestInputMonitoring() {}

#endif

} // namespace styxmtr::app
