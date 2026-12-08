// Bare RX reader: opens the Pluto via IioBackend, sets up RX like
// PlutoRig (rate, LO, bandwidth, block 65536) and only reads - without
// service, without chain, without network to the PC. Measures the duration of
// refill per block and counts late blocks like the service (> 1.8 block durations).
// Python counterpart: tools/rx_bare.py. Never transmits: TX is not
// touched, and if the TX LO is running, the reader aborts before reading.
//
// Usage: styxmtr-rx-bare <uri> [rate_hz] [seconds] [work_ms]
//   work_ms: compute this long per block (to emulate load), default 0.
#include "device/iio_backend.h"

#include <algorithm>
#include <chrono>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace styxmtr;
using Clock = std::chrono::steady_clock;

int main(int argc, char** argv) {
    std::setlocale(LC_NUMERIC, "C");
    if (argc < 2) {
        std::fprintf(stderr, "Aufruf: %s <uri> [rate_hz] [sekunden] [arbeit_ms]\n", argv[0]);
        return 2;
    }
    const std::string uri = argv[1];
    const double rate = argc > 2 ? std::atof(argv[2]) : 1'344'000.0;
    const double seconds = argc > 3 ? std::atof(argv[3]) : 120.0;
    const double workMs = argc > 4 ? std::atof(argv[4]) : 0.0;
    try {
        auto backend = device::IioBackend::open(uri);
        if (!backend->txLoPowerdown()) {
            std::fprintf(stderr, "TX-LO laeuft - Abbruch, der Leser fasst TX nicht an.\n");
            return 3;
        }
        device::StreamPlan plan;
        plan.sampleRateHz = rate;
        plan.loHz = 739'750'000.0;
        plan.bandwidthHz = std::min(rate * 0.9, 20e6);
        plan.bufferSamples = 65'536;
        plan.gainMode = "manual";
        plan.gainDb = 40.0;
        backend->startRx(plan);
        const double blockS = plan.secondsPerBuffer();
        std::printf("C++ nackt: %.0f S/s, Block %.1f ms, spaet ab %.1f ms, Arbeit %.0f ms\n", rate, blockS * 1e3,
                    device::kLateFactor * blockS * 1e3, workMs);

        std::vector<double> took;
        std::vector<double> lateAt;
        const auto t0 = Clock::now();
        double sink = 0.0;
        while (std::chrono::duration<double>(Clock::now() - t0).count() < seconds) {
            const auto a = Clock::now();
            const device::Samples s = backend->readRx();
            const auto b = Clock::now();
            const double ms = std::chrono::duration<double, std::milli>(b - a).count();
            took.push_back(ms);
            if (ms > device::kLateFactor * blockS * 1e3) {
                lateAt.push_back(std::chrono::duration<double>(a - t0).count());
            }
            if (workMs > 0) {
                while (std::chrono::duration<double, std::milli>(Clock::now() - b).count() < workMs) {
                    sink += std::sqrt(sink + 1.0);
                }
            }
            sink += s.empty() ? 0.0 : s[0].real();
        }
        const device::StreamStats st = backend->rxStats();
        backend->stopRx();
        backend->close();

        std::vector<double> sorted = took;
        std::sort(sorted.begin(), sorted.end());
        auto pct = [&](double p) { return sorted[std::min(sorted.size() - 1, std::size_t(p * sorted.size()))]; };
        std::printf("Bloecke %lld, spaet %lld, Rate gemessen %.0f S/s\n", (long long)st.buffers,
                    (long long)st.lateBuffers, st.rateHz());
        std::printf("refill ms: Median %.1f, 99 %% %.1f, Max %.1f\n", pct(0.5), pct(0.99), sorted.back());
        std::printf("spaet bei s:");
        for (double t : lateAt) {
            std::printf(" %.1f", t);
        }
        std::printf("\n(%g)\n", sink > 1e300 ? 1.0 : 0.0);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fehler: %s\n", e.what());
        return 1;
    }
    return 0;
}
