// What the error report says about the machine: processor, cores, memory,
// power, and how much of the processor StyXmtr itself takes.
//
// The load comes from a sampler that runs in the GUI process from the start:
// every 5 s it notes the CPU time of the process and of the whole machine, and
// keeps the last 10 minutes. A report taken after a transmission therefore
// still shows the peak, even if the user is receiving again by then.
#pragma once

#include <QString>

#include <cstdint>
#include <optional>

namespace styxmtr::app::machine {

struct Info {
    QString cpu;            // model name as the system gives it; empty if unknown
    int cores = 0;          // physical cores; 0 if unknown
    int efficiencyCores = 0; // of those, efficiency cores (Intel hybrid); Windows only
    int threads = 0;        // logical processors
    std::uint64_t memoryTotal = 0;     // bytes; 0 if unknown
    std::uint64_t memoryAvailable = 0; // bytes; 0 if unknown
    QString power;          // "Netz", "Akku 63 %", plus the power plan on Windows; empty if unknown
};

Info info();

// Seconds of processor time this process has used so far (all threads).
std::optional<double> processCpuSeconds();

// Busy and total time of all processors of the machine, in seconds, since an
// arbitrary point; the difference of two readings gives the load in between.
struct SystemTimes {
    double busy = 0.0;
    double total = 0.0;
};
std::optional<SystemTimes> systemTimes();

// Starts the sampler (GUI process only; idempotent).
void startLoadSampling();

// Load over roughly the last 10 s, as shares of the whole machine (0..1):
// StyXmtr itself and all programs (if known). Empty without running sampler or
// before 2 s of history.
struct Load {
    double own = 0.0;
    std::optional<double> all;
};
std::optional<Load> recentLoad();

// The text lines about load for the report; without running sampler a note.
QString loadText();

// "16,0 GB" with one decimal.
QString gigabytes(std::uint64_t bytes);

} // namespace styxmtr::app::machine
