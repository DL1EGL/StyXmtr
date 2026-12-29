#include "base/threads.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <timeapi.h>
#elif defined(__APPLE__)
// macOS does not know pthread_getcpuclockid; the time per thread comes from Mach.
#include <mach/mach.h>
#include <pthread.h>
#else
#include <pthread.h>
#include <time.h>
#endif

namespace styxmtr::threads {

namespace {

struct Entry {
    std::string name;
#ifdef _WIN32
    HANDLE handle = nullptr;
#elif defined(__APPLE__)
    mach_port_t thread = MACH_PORT_NULL;
#else
    clockid_t clock{};
#endif
    double finishedSeconds = -1.0; // >= 0: thread has ended, value frozen
};

std::mutex registryMutex;
std::vector<Entry>& registry() {
    static std::vector<Entry> instance;
    return instance;
}

double secondsOf(const Entry& entry) {
    if (entry.finishedSeconds >= 0.0) {
        return entry.finishedSeconds;
    }
#ifdef _WIN32
    FILETIME created, exited, kernel, user;
    if (!GetThreadTimes(entry.handle, &created, &exited, &kernel, &user)) {
        return 0.0;
    }
    auto ticks = [](const FILETIME& t) {
        return (static_cast<unsigned long long>(t.dwHighDateTime) << 32) | t.dwLowDateTime;
    };
    return static_cast<double>(ticks(kernel) + ticks(user)) / 1e7;
#elif defined(__APPLE__)
    thread_basic_info_data_t info{};
    mach_msg_type_number_t count = THREAD_BASIC_INFO_COUNT;
    if (thread_info(entry.thread, THREAD_BASIC_INFO, reinterpret_cast<thread_info_t>(&info), &count) != KERN_SUCCESS) {
        return 0.0;
    }
    return static_cast<double>(info.user_time.seconds + info.system_time.seconds) +
           static_cast<double>(info.user_time.microseconds + info.system_time.microseconds) / 1e6;
#else
    timespec spec{};
    if (clock_gettime(entry.clock, &spec) != 0) {
        return 0.0;
    }
    return static_cast<double>(spec.tv_sec) + static_cast<double>(spec.tv_nsec) / 1e9;
#endif
}

// Unregisters the thread at its end and freezes its time.
struct Guard {
    std::size_t index = static_cast<std::size_t>(-1);
    ~Guard() {
        if (index == static_cast<std::size_t>(-1)) {
            return;
        }
        std::lock_guard lock(registryMutex);
        Entry& entry = registry()[index];
        entry.finishedSeconds = secondsOf(entry);
#ifdef _WIN32
        CloseHandle(entry.handle);
        entry.handle = nullptr;
#endif
    }
};

thread_local Guard guard;

} // namespace

void nameCurrentThread(const std::string& name) {
#ifdef _WIN32
    const std::wstring wide(name.begin(), name.end());
    SetThreadDescription(GetCurrentThread(), wide.c_str());
#elif defined(__APPLE__)
    pthread_setname_np(name.substr(0, 63).c_str());
#else
    pthread_setname_np(pthread_self(), name.substr(0, 15).c_str());
#endif
    std::lock_guard lock(registryMutex);
    if (guard.index != static_cast<std::size_t>(-1)) {
        registry()[guard.index].name = name;
        return;
    }
    Entry entry;
    entry.name = name;
#ifdef _WIN32
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &entry.handle,
                    THREAD_QUERY_LIMITED_INFORMATION, FALSE, 0);
#elif defined(__APPLE__)
    entry.thread = pthread_mach_thread_np(pthread_self());
#else
    pthread_getcpuclockid(pthread_self(), &entry.clock);
#endif
    registry().push_back(entry);
    guard.index = registry().size() - 1;
}

wire::Value cpuSeconds() {
    std::map<std::string, double> sums;
    std::vector<std::string> order;
    {
        std::lock_guard lock(registryMutex);
        for (const Entry& entry : registry()) {
            if (!sums.count(entry.name)) {
                order.push_back(entry.name);
            }
            sums[entry.name] += secondsOf(entry);
        }
    }
    wire::Value out = wire::Value::map();
    for (const std::string& name : order) {
        out.set(name, wire::Value::number(sums[name]));
    }
    return out;
}

void noPowerThrottling() {
#ifdef _WIN32
    static std::once_flag once;
    std::call_once(once, [] {
        // Named in ControlMask and clear in StateMask: off for this process. Each call
        // replaces the one before, so the second names both. Windows 10 may refuse the
        // timer bit together with the whole call; then the first one stands.
        for (const ULONG mask :
             {ULONG(PROCESS_POWER_THROTTLING_EXECUTION_SPEED),
              ULONG(PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION)}) {
            PROCESS_POWER_THROTTLING_STATE state{};
            state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
            state.ControlMask = mask;
            state.StateMask = 0;
            SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state));
        }
    });
#endif
}

void fineTimer() {
#ifdef _WIN32
    static std::once_flag once;
    std::call_once(once, [] {
        // Windows 11 ignores the request of a process whose windows are hidden or
        // minimised unless it opts out of this throttling.
        noPowerThrottling();
        timeBeginPeriod(1); // released by the system when the process ends
    });
#endif
}

void setPriority(Priority priority) {
#ifdef _WIN32
    int level = THREAD_PRIORITY_NORMAL;
    switch (priority) {
    case Priority::Background:
        level = THREAD_PRIORITY_BELOW_NORMAL;
        break;
    case Priority::Normal:
        break;
    case Priority::Processing:
        level = THREAD_PRIORITY_ABOVE_NORMAL;
        break;
    case Priority::Stream:
        level = THREAD_PRIORITY_HIGHEST;
        break;
    }
    SetThreadPriority(GetCurrentThread(), level);
#else
    (void)priority;
#endif
}

Priority priority() {
#ifdef _WIN32
    const int level = GetThreadPriority(GetCurrentThread());
    if (level == THREAD_PRIORITY_ERROR_RETURN || level == THREAD_PRIORITY_NORMAL) {
        return Priority::Normal;
    }
    if (level < THREAD_PRIORITY_NORMAL) {
        return Priority::Background;
    }
    return level >= THREAD_PRIORITY_HIGHEST ? Priority::Stream : Priority::Processing;
#else
    return Priority::Normal;
#endif
}

BackgroundScope::BackgroundScope(bool active) : active_(active), before_(priority()) {
    if (active_) {
        setPriority(Priority::Background);
    }
}

BackgroundScope::~BackgroundScope() {
    if (active_) {
        setPriority(before_);
    }
}

int physicalCores() {
    const int logical = (std::max)(1,
                                   int(std::thread::hardware_concurrency())); // in brackets: windows.h has a macro max
#ifdef _WIN32
    DWORD length = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &length);
    std::vector<char> data(length);
    if (length == 0 ||
        !GetLogicalProcessorInformationEx(
            RelationProcessorCore, reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(data.data()), &length)) {
        return logical;
    }
    int cores = 0;
    for (DWORD at = 0; at < length;) {
        const auto* entry = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(data.data() + at);
        ++cores;
        at += entry->Size;
    }
    return std::clamp(cores, 1, logical);
#else
    return logical;
#endif
}

} // namespace styxmtr::threads
