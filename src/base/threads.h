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

} // namespace styxmtr::threads
