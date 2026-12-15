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

} // namespace styxmtr::threads
