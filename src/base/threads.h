// Named threads: visible in the system (Task Manager, top -H, pi_rec.py) and
// queryable with their CPU time (request "threads").
#pragma once

#include <string>

#include "wire/value.h"

namespace styxmtr::threads {

// Sets the name and registers the thread for cpuSeconds(). Unregistering
// happens automatically at the end of the thread.
void nameCurrentThread(const std::string& name);

// Name -> CPU seconds of all registered threads; equal names added up.
wire::Value cpuSeconds();

// Asks the system for a 1 ms timer for the rest of the process, once. Without it
// Windows 11 may round every short wait (sleep_for, wait_until, WaitForSingleObject)
// up to 15.6 ms unless some other program happens to ask for a fine timer: CW
// elements, the paddle keyer and the clock of the key edges then jitter by up to
// 15 ms. Also when the window is minimised. No-op on other systems.
void fineTimer();

// Asks Windows never to run this process in its power saving mode, once: it otherwise
// may move a program whose windows are hidden to slower cores and a lower clock, and
// round its waits. Costs some battery while hidden. No-op on other systems.
void noPowerThrottling();

// How urgent a thread is when the processor is full. On Windows the scheduler
// otherwise treats the transmit stream like any background job, and with few cores
// an update running alongside is enough for gaps. The load itself does not change.
// Not Stream for anything that computes for long: it would starve the user interface.
// No-op on other systems, where raising a priority needs special rights.
enum class Priority {
    Background, // may wait: searches, speech recognition
    Normal,
    Processing, // receive chain
    Stream,     // feeds hardware on a deadline: I/Q streams, audio, keying, TX guard
};

void setPriority(Priority priority);

// The current thread's priority as the system reports it (Normal where setPriority does nothing).
Priority priority();

// Lowers the current thread to Background until the end of the scope. Only around
// pure computation: a lowered thread that holds a lock keeps the audio waiting too.
class BackgroundScope {
public:
    explicit BackgroundScope(bool active = true);
    ~BackgroundScope();
    BackgroundScope(const BackgroundScope&) = delete;
    BackgroundScope& operator=(const BackgroundScope&) = delete;

private:
    bool active_;
    Priority before_;
};

// Real processor cores, without the second thread of each core (Windows).
// Other systems: the logical processors. At least 1.
int physicalCores();

} // namespace styxmtr::threads
