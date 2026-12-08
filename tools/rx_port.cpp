// Measure switching between RX1 and RX2 (feasibility of antenna selection).
//
// Needs a Pluto with firmware in 2r2t mode (fw_setenv mode 2r2t, then
// reboot). Over the network only one receiver runs at a time, i.e. the same
// amount of data as before. The program
//   1. checks whether RX2 is present (voltage2/voltage3 in cf-ad9361-lpc),
//   2. reads each receiver for `seconds`: arriving rate, late blocks,
//      level in dBFS (an antenna on only one connector shows the difference),
//   3. switches `switches` times back and forth between RX1 and RX2 and measures the
//      gap: from the last block of the old to the first block of the new receiver,
//      minus one block duration (that long the first new block collects),
//   4. the same with switchRxPort in the running stream, the way StyXmtr switches.
// Never transmits: TX is not touched, and if the TX LO is running, it aborts.
// StyXmtr must not be running.
//
// Usage: styxmtr-rx-port <uri> [rate_hz] [seconds] [switches] [block] [lo_hz] [gain_db]
//   Default: 768000 S/s, 10 s per receiver, 20 switches, block 16384,
//   LO 739.75 MHz (QO-100 IF), gain 40 dB manual.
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

namespace {

double msBetween(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}

double levelDbfs(const device::Samples& s) {
    if (s.empty()) {
        return -200.0;
    }
    double sum = 0.0;
    for (const auto& v : s) {
        sum += double(std::norm(v));
    }
    return 10.0 * std::log10(std::max(sum / double(s.size()), 1e-20));
}

double percentile(std::vector<double> v, double p) {
    if (v.empty()) {
        return 0.0;
    }
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, std::size_t(p * double(v.size())))];
}

bool hasChannel(device::IioBackend& backend, const std::string& name) {
    try {
        backend.readAttr(device::kRxDev, "calibscale", name, false);
        return true;
    } catch (const device::DeviceError&) {
        return false;
    }
}

const char* portName(int port) {
    return port == 0 ? "RX1" : "RX2";
}

} // namespace

int main(int argc, char** argv) {
    std::setlocale(LC_NUMERIC, "C");
    if (argc < 2) {
        std::fprintf(stderr, "Aufruf: %s <uri> [rate_hz] [sekunden] [wechsel] [block] [lo_hz] [gain_db]\n", argv[0]);
        return 2;
    }
    const std::string uri = argv[1];
    const double rate = argc > 2 ? std::atof(argv[2]) : 768'000.0;
    const double seconds = argc > 3 ? std::atof(argv[3]) : 10.0;
    const int switches = argc > 4 ? std::atoi(argv[4]) : 20;
    const long long block = argc > 5 ? std::atoll(argv[5]) : 16'384;
    const double lo = argc > 6 ? std::atof(argv[6]) : 739'750'000.0;
    const double gain = argc > 7 ? std::atof(argv[7]) : 40.0;
    try {
        auto backend = device::IioBackend::open(uri);
        if (!backend->txLoPowerdown()) {
            std::fprintf(stderr, "TX-LO laeuft - Abbruch, der Test fasst TX nicht an. StyXmtr beenden.\n");
            return 3;
        }
        // Every I/Q channel of the RX core has "calibscale"; if voltage2 is missing, it is 1r1t.
        const bool twoRx = hasChannel(*backend, "voltage2") && hasChannel(*backend, "voltage3");
        std::printf("Pluto %s: Firmware-Modus %s\n", uri.c_str(), twoRx ? "2r2t (RX2 vorhanden)" : "1r1t (nur RX1)");

        device::StreamPlan plan;
        plan.sampleRateHz = rate;
        plan.loHz = lo;
        plan.bandwidthHz = std::min(rate * 0.9, 20e6);
        plan.bufferSamples = block;
        plan.gainMode = "manual";
        plan.gainDb = gain;
        const double blockMs = plan.secondsPerBuffer() * 1e3;
        std::printf("Rate %.0f S/s, Block %lld (%.1f ms), LO %.3f MHz, Verstaerkung %.1f dB\n\n", rate, block, blockMs,
                    lo / 1e6, gain);

        // 1. Each receiver on its own.
        const int ports = twoRx ? 2 : 1;
        for (int port = 0; port < ports; ++port) {
            plan.rxPort = port;
            backend->startRx(plan);
            const std::string gainRead = backend->readAttr(device::kPhy, "hardwaregain",
                                                           "voltage" + std::to_string(port), false);
            std::vector<double> levels;
            const auto t0 = Clock::now();
            while (msBetween(t0, Clock::now()) < seconds * 1e3) {
                levels.push_back(levelDbfs(backend->readRx()));
            }
            const device::StreamStats st = backend->rxStats();
            backend->stopRx();
            std::printf("%s: %lld Bloecke, %lld spaet, Rate %.0f S/s (%.1f %%), Pegel Median %.1f dBFS, "
                        "Verstaerkung gelesen %s\n",
                        portName(port), (long long)st.buffers, (long long)st.lateBuffers, st.rateHz(),
                        100.0 * st.rateHz() / rate, percentile(levels, 0.5), gainRead.c_str());
            for (const std::string& e : st.errors) {
                std::printf("  Fehler: %s\n", e.c_str());
            }
        }
        if (!twoRx) {
            std::printf("\nKein RX2: Umschalten nicht messbar. Am Pluto: fw_setenv mode 2r2t, dann Neustart.\n");
            backend->close();
            return 4;
        }

        // 2. Switch back and forth.
        std::printf("\n%d Wechsel, je 3 Bloecke lesen:\n", switches);
        std::vector<double> gaps;
        std::vector<double> stopMs;
        std::vector<double> startMs;
        int port = 0;
        plan.rxPort = port;
        backend->startRx(plan);
        backend->readRx();
        Clock::time_point lastBlock = Clock::now();
        for (int i = 0; i < switches; ++i) {
            backend->readRx();
            backend->readRx();
            lastBlock = Clock::now();
            backend->stopRx();
            const auto stopped = Clock::now();
            port = 1 - port;
            plan.rxPort = port;
            backend->startRx(plan);
            const auto started = Clock::now();
            backend->readRx();
            const auto firstBlock = Clock::now();
            const double gap = msBetween(lastBlock, firstBlock) - blockMs;
            gaps.push_back(gap);
            stopMs.push_back(msBetween(lastBlock, stopped));
            startMs.push_back(msBetween(stopped, started));
            std::printf("  %2d -> %s: Luecke %.1f ms (stop %.1f, start %.1f, erster Block %.1f)\n", i + 1,
                        portName(port), gap, stopMs.back(), startMs.back(), msBetween(started, firstBlock));
        }
        backend->stopRx();
        std::printf("\nLuecke beim Umschalten: Median %.1f ms, 90 %% %.1f ms, Max %.1f ms\n", percentile(gaps, 0.5),
                    percentile(gaps, 0.9), percentile(gaps, 1.0));
        std::printf("davon stop Median %.1f ms, start Median %.1f ms\n", percentile(stopMs, 0.5),
                    percentile(startMs, 0.5));

        // 3. Like StyXmtr: switchRxPort in the running stream (LO and rate stay).
        std::printf("\n%d Wechsel mit switchRxPort im laufenden Strom:\n", switches);
        std::vector<double> liveGaps;
        std::vector<double> levelsRx[2];
        port = 0;
        plan.rxPort = port;
        backend->startRx(plan);
        backend->readRx();
        for (int i = 0; i < switches; ++i) {
            levelsRx[port].push_back(levelDbfs(backend->readRx()));
            levelsRx[port].push_back(levelDbfs(backend->readRx()));
            const auto last = Clock::now();
            port = 1 - port;
            backend->switchRxPort(port);
            const device::Samples first = backend->readRx();
            const auto firstBlock = Clock::now();
            liveGaps.push_back(msBetween(last, firstBlock) - blockMs);
            std::printf("  %2d -> %s: Luecke %.1f ms, Pegel %.1f dBFS, Verstaerkung %s\n", i + 1, portName(port),
                        liveGaps.back(), levelDbfs(first),
                        backend->readAttr(device::kPhy, "hardwaregain", backend->rxGainChannel(), false).c_str());
        }
        const device::StreamStats live = backend->rxStats();
        backend->stopRx();
        backend->close();
        std::printf("\nLuecke im laufenden Strom: Median %.1f ms, 90 %% %.1f ms, Max %.1f ms\n",
                    percentile(liveGaps, 0.5), percentile(liveGaps, 0.9), percentile(liveGaps, 1.0));
        std::printf("Pegel RX1 Median %.1f dBFS, RX2 Median %.1f dBFS, Fehler %zu\n", percentile(levelsRx[0], 0.5),
                    percentile(levelsRx[1], 0.5), live.errors.size());
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fehler: %s\n", e.what());
        return 1;
    }
    return 0;
}
