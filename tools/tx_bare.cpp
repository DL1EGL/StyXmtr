// Bare TX link test: does the network carry the transmit stream?
//
// Pushes zeros into the TX stream of the Pluto without service, chain or user
// interface, and by default reads the RX stream at the same rate in parallel,
// because StyXmtr always keeps both open. What is left is the path PC - network -
// iiod on the Pluto. Gaps here cannot come from the DSP of StyXmtr.
//
// Nothing is radiated: both transmitters are closed (kTxClosedDb), the TX LO is
// switched off before the first block and checked again every second. If it
// runs anyway, the test aborts. If the TX LO is already running at the start,
// something else holds the Pluto (StyXmtr, LogRunner) and the test does not start.
//
// Each rate runs as its own step: open, 1 s warm-up, then `seconds` measured.
// Measured per step:
//   TX: samples taken by the Pluto against the rate, seconds with an underflow
//       (register 0x80000088, as in StyXmtr in a thread of its own), pushes
//       slower than 1.8 blocks.
//   RX: samples received against the rate (like the link check in the footer),
//       refills slower than 1.8 blocks.
// A step counts as clean with no underflow second and both directions at
// 98.5 % or more (the threshold at which the footer warning clears).
//
// Usage: styxmtr-tx-bare <uri> [seconds] [tx|duplex] [puffer=<ms>] [rate_hz ...]
//   seconds: measured time per rate, default 15
//   mode:    duplex (default, like StyXmtr) or tx (transmit stream only)
//   puffer:  TX buffer like tx/buffer_ms in StyXmtr; the number of kernel
//            buffers then follows from rate and block size as in StyXmtr.
//            Without it: 4 kernel buffers (about 28 ms at 2.304 MS/s).
//   rates:   default 768000 1344000 2304000 3072000
// StyXmtr must not be running.
#include "device/iio_backend.h"
#include "rig/pluto_rig_util.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

using namespace styxmtr;
using Clock = std::chrono::steady_clock;

namespace {

constexpr double kTxLoHz = 2'400'250'000.0;
constexpr double kRxLoHz = 739'750'000.0;
constexpr std::int64_t kTxBlock = 16'384;
constexpr std::int64_t kRxBlock = 65'536;
constexpr int kTxKernelBuffers = 4;
constexpr double kWarmupS = 1.0;
constexpr double kCleanRatio = 0.985;

double seconds(Clock::duration d) {
    return std::chrono::duration<double>(d).count();
}

// Closes both transmitters and the TX LO. TX2 only exists with 2r2t firmware.
void closeTx(device::IioBackend& backend) {
    backend.setTxLoPowerdown(true);
    for (int port = 0; port < 2; ++port) {
        try {
            backend.writeAttr(device::kPhy, "hardwaregain", device::fixed(device::kTxClosedDb, 2),
                              "voltage" + std::to_string(port), true);
        } catch (const device::DeviceError&) {
        }
    }
}

bool quiet(device::IioBackend& backend, const char* step) {
    const bool loOff = backend.txLoPowerdown();
    const double g0 = backend.readFloat(device::kPhy, "hardwaregain", "voltage0", true);
    const bool ok = loOff && g0 <= device::kTxClosedDb + 0.01;
    if (!ok) {
        std::fprintf(stderr, "NICHT STILL nach %s: LO %s, TX1 %.2f dB - Abbruch\n", step, loOff ? "aus" : "AN", g0);
    }
    return ok;
}

struct StepResult {
    double rateHz = 0.0;
    double txRatio = 0.0;
    double rxRatio = -1.0; // -1: not measured (mode tx)
    int underflowSeconds = 0;
    std::int64_t txLate = 0;
    std::int64_t rxLate = 0;
    double txPushMaxMs = 0.0;
    double rxRefillMaxMs = 0.0;
    bool aborted = false;
    int kernelBuffers = 0;
    bool clean() const {
        return !aborted && underflowSeconds == 0 && txRatio >= kCleanRatio && (rxRatio < 0 || rxRatio >= kCleanRatio);
    }
};

StepResult runStep(const std::string& uri, double rate, double measureS, bool duplex, double bufferMs) {
    StepResult r;
    r.rateHz = rate;
    auto backend = device::IioBackend::open(uri);
    closeTx(*backend);
    if (!quiet(*backend, "dem Zudrehen")) {
        r.aborted = true;
        return r;
    }

    std::atomic<bool> stop{false};
    std::atomic<std::int64_t> rxSamples{0};
    std::atomic<std::int64_t> rxLate{0};
    std::atomic<double> rxMaxMs{0.0};
    std::thread rxThread;
    if (duplex) {
        device::StreamPlan rx;
        rx.sampleRateHz = rate;
        rx.loHz = kRxLoHz;
        rx.bandwidthHz = std::min(rate * 0.9, 20e6);
        rx.bufferSamples = kRxBlock;
        rx.gainMode = "manual";
        rx.gainDb = 40.0;
        backend->startRx(rx);
        const double lateMs = device::kLateFactor * rx.secondsPerBuffer() * 1e3;
        rxThread = std::thread([&, lateMs] {
            while (!stop) {
                const auto a = Clock::now();
                const device::Samples s = backend->readRx();
                const double ms = seconds(Clock::now() - a) * 1e3;
                rxSamples += std::int64_t(s.size());
                if (ms > lateMs) {
                    ++rxLate;
                }
                if (ms > rxMaxMs) {
                    rxMaxMs = ms;
                }
            }
        });
    }

    device::StreamPlan tx;
    tx.sampleRateHz = rate;
    tx.loHz = kTxLoHz;
    tx.bandwidthHz = rate;
    tx.bufferSamples = kTxBlock;
    tx.kernelBuffers =
        bufferMs > 0 ? rig::kernelBuffersFor(bufferMs, double(kTxBlock) / rate) : kTxKernelBuffers;
    r.kernelBuffers = tx.kernelBuffers;
    backend->startTx(tx);
    // startTx sets the LO: switch it off again before a block goes out.
    closeTx(*backend);
    if (!quiet(*backend, "startTx")) {
        stop = true;
        if (rxThread.joinable()) {
            rxThread.join();
        }
        backend->stopTx();
        r.aborted = true;
        return r;
    }

    const device::Samples zeros(std::size_t(tx.bufferSamples), {0.0f, 0.0f});
    const double txLateMs = device::kLateFactor * tx.secondsPerBuffer() * 1e3;
    const auto t0 = Clock::now();
    const auto warmupEnd = t0 + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(kWarmupS));

    // Once a second: underflow register and LO check, in their own thread as in
    // StyXmtr. The register access sometimes waits ~220 ms in the Pluto; in the
    // push loop that wait would run the stream empty.
    std::atomic<bool> loRunning{false};
    std::atomic<int> underflows{0};
    std::thread monitor([&] {
        auto next = warmupEnd;
        bool warmup = true;
        while (!stop) {
            if (Clock::now() < next) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            next += std::chrono::seconds(1);
            const bool underflow = backend->pollTxUnderflow();
            if (!backend->txLoPowerdown()) {
                loRunning = true;
                return;
            }
            if (warmup) {
                warmup = false; // forget what happened while filling the buffers
            } else if (underflow) {
                ++underflows;
            }
        }
    });

    bool measuring = false;
    Clock::time_point m0;
    std::int64_t txAt0 = 0;
    std::int64_t txSamples = 0;
    std::int64_t rxAt0 = 0;
    while (true) {
        const auto a = Clock::now();
        backend->writeTx(zeros);
        const auto b = Clock::now();
        txSamples += tx.bufferSamples;
        const double ms = seconds(b - a) * 1e3;
        if (measuring) {
            r.txPushMaxMs = std::max(r.txPushMaxMs, ms);
            if (ms > txLateMs) {
                ++r.txLate;
            }
        }
        if (loRunning) {
            std::fprintf(stderr, "TX-LO laeuft - Abbruch\n");
            r.aborted = true;
            break;
        }
        if (!measuring) {
            if (b >= warmupEnd) {
                // End of warm-up: forget what happened while filling the buffers.
                measuring = true;
                m0 = b;
                txAt0 = txSamples;
                rxAt0 = rxSamples;
                rxLate = 0;
                rxMaxMs = 0.0;
            }
            continue;
        }
        if (seconds(b - m0) >= measureS) {
            const double span = seconds(b - m0);
            r.txRatio = double(txSamples - txAt0) / (rate * span);
            if (duplex) {
                r.rxRatio = double(rxSamples - rxAt0) / (rate * span);
            }
            break;
        }
    }
    stop = true;
    monitor.join();
    if (rxThread.joinable()) {
        rxThread.join();
    }
    r.underflowSeconds = underflows;
    r.rxLate = rxLate;
    r.rxRefillMaxMs = rxMaxMs;
    closeTx(*backend);
    backend->stopTx();
    if (duplex) {
        backend->stopRx();
    }
    backend->close();
    return r;
}

} // namespace

int main(int argc, char** argv) {
    std::setlocale(LC_NUMERIC, "C");
    if (argc < 2) {
        std::fprintf(stderr, "Aufruf: %s <uri> [sekunden] [tx|duplex] [puffer=<ms>] [rate_hz ...]\n", argv[0]);
        return 2;
    }
    const std::string uri = argv[1];
    const double measureS = argc > 2 ? std::max(3.0, std::atof(argv[2])) : 15.0;
    bool duplex = true;
    if (argc > 3) {
        if (std::strcmp(argv[3], "tx") == 0) {
            duplex = false;
        } else if (std::strcmp(argv[3], "duplex") != 0) {
            std::fprintf(stderr, "Modus '%s' unbekannt: tx oder duplex\n", argv[3]);
            return 2;
        }
    }
    std::vector<double> rates;
    double bufferMs = 0.0;
    for (int i = 4; i < argc; ++i) {
        if (std::strncmp(argv[i], "puffer=", 7) == 0) {
            bufferMs = std::atof(argv[i] + 7);
            if (bufferMs <= 0) {
                std::fprintf(stderr, "puffer=%s: erwartet Millisekunden > 0\n", argv[i] + 7);
                return 2;
            }
            continue;
        }
        rates.push_back(std::atof(argv[i]));
    }
    if (rates.empty()) {
        rates = {768'000.0, 1'344'000.0, 2'304'000.0, 3'072'000.0};
    }

    try {
        {
            auto probe = device::IioBackend::open(uri);
            if (!probe->txLoPowerdown()) {
                std::fprintf(stderr, "TX-LO laeuft - haelt StyXmtr oder LogRunner den Pluto? Bitte beenden.\n");
                return 3;
            }
            probe->close();
        }
        std::printf("Sendeweg-Test %s, %s, je %.0f s, LO aus, beide Sender zu\n", uri.c_str(),
                    duplex ? "Senden + Empfang wie StyXmtr" : "nur Sendestrom", measureS);
        if (bufferMs > 0) {
            std::printf("TX-Puffer %.0f ms wie tx/buffer_ms in StyXmtr\n", bufferMs);
        }
        std::printf("%10s %8s %8s %9s %8s %8s %10s %10s %10s  %s\n", "Rate S/s", "MB/s", "TX %", "Unterlauf",
                    "TX spaet", "RX %", "RX spaet", "Push max", "Pluto-Vorr", "Ergebnis");
        double lastClean = 0.0;
        bool brokeBelow = false;
        for (double rate : rates) {
            const StepResult r = runStep(uri, rate, measureS, duplex, bufferMs);
            if (r.aborted) {
                return 3;
            }
            const double mbs = rate * 4.0 * (duplex ? 2.0 : 1.0) / 1e6;
            char rx[16] = "-";
            char rxLate[16] = "-";
            if (r.rxRatio >= 0) {
                std::snprintf(rx, sizeof rx, "%.1f", r.rxRatio * 100.0);
                std::snprintf(rxLate, sizeof rxLate, "%lld", (long long)r.rxLate);
            }
            // Kernel buffers in time: what the Pluto can play while the PC stalls.
            const double reserveMs = r.kernelBuffers * double(kTxBlock) / rate * 1e3;
            std::printf("%10.0f %8.1f %8.1f %7d s %8lld %8s %10s %7.0f ms %7.0f ms  %s\n", rate, mbs,
                        r.txRatio * 100.0, r.underflowSeconds, (long long)r.txLate, rx, rxLate, r.txPushMaxMs,
                        reserveMs, r.clean() ? "sauber" : "LUECKEN");
            std::fflush(stdout);
            if (r.clean() && !brokeBelow) {
                lastClean = rate;
            } else if (!r.clean()) {
                brokeBelow = true;
            }
        }
        if (lastClean > 0) {
            std::printf("\nSauber bis %.3f MS/s. Diese Abtastrate oder weniger in StyXmtr einstellen.\n",
                        lastClean / 1e6);
        } else {
            std::printf("\nSchon die kleinste Rate hat Luecken: Netzweg zum Pluto pruefen (Kabel statt WLAN, "
                        "Adapter mit 1 Gbit/s, Energiesparen am Adapter aus).\n");
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fehler: %s\n", e.what());
        return 1;
    }
    return 0;
}
