// Test switching between TX1 and TX2 without transmitting (antenna selection).
//
// Needs firmware 2r2t. The TX LO is switched off and read back after every step;
// both transmitters are fully closed (-89.75 dB), and only zeros go into the
// stream. If the LO runs anyway, the program aborts immediately.
// Tested: channel change in the running TX stream, both closed afterwards, the
// stream keeps accepting blocks, and how long a switch takes.
// StyXmtr must not be running.
//
// Usage: styxmtr-tx-port <uri> [switches] [rate_hz]
#include "device/iio_backend.h"

#include <algorithm>
#include <chrono>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace styxmtr;
using Clock = std::chrono::steady_clock;

namespace {

double gainOf(device::IioBackend& backend, int port) {
    return backend.readFloat(device::kPhy, "hardwaregain", "voltage" + std::to_string(port), true);
}

bool quiet(device::IioBackend& backend, const char* step) {
    const bool loOff = backend.txLoPowerdown();
    const double g0 = gainOf(backend, 0);
    const double g1 = gainOf(backend, 1);
    const bool ok = loOff && g0 <= device::kTxClosedDb + 0.01 && g1 <= device::kTxClosedDb + 0.01;
    if (!ok) {
        std::fprintf(stderr, "NICHT STILL nach %s: LO %s, TX1 %.2f dB, TX2 %.2f dB\n", step, loOff ? "aus" : "AN", g0,
                     g1);
    }
    return ok;
}

} // namespace

int main(int argc, char** argv) {
    std::setlocale(LC_NUMERIC, "C");
    if (argc < 2) {
        std::fprintf(stderr, "Aufruf: %s <uri> [wechsel] [rate_hz]\n", argv[0]);
        return 2;
    }
    const std::string uri = argv[1];
    const int switches = argc > 2 ? std::atoi(argv[2]) : 20;
    const double rate = argc > 3 ? std::atof(argv[3]) : 768'000.0;
    try {
        auto backend = device::IioBackend::open(uri);
        // Close everything first, only then check.
        backend->setTxLoPowerdown(true);
        for (int port = 0; port < 2; ++port) {
            try {
                backend->writeAttr(device::kPhy, "hardwaregain", device::fixed(device::kTxClosedDb, 2),
                                   "voltage" + std::to_string(port), true);
            } catch (const device::DeviceError&) {
            }
        }
        if (!backend->hasTx2()) {
            std::printf("Kein TX2: Firmware nicht 2r2t. Am Pluto: fw_setenv mode 2r2t, dann Neustart.\n");
            return 4;
        }
        if (!quiet(*backend, "dem Zudrehen")) {
            return 3;
        }
        device::StreamPlan plan;
        plan.sampleRateHz = rate;
        plan.loHz = 2'400'250'000.0;
        plan.bandwidthHz = rate;
        plan.bufferSamples = 16'384;
        plan.txPort = 0;
        backend->startTx(plan);
        // startTx sets the LO; switch it off and check before a block goes out.
        backend->setTxLoPowerdown(true);
        if (!quiet(*backend, "startTx")) {
            backend->stopTx();
            return 3;
        }
        const device::Samples zeros(std::size_t(plan.bufferSamples));
        std::printf("Sendestrom offen (LO aus, beide zu), %d Wechsel:\n", switches);
        std::vector<double> took;
        int port = 0;
        for (int i = 0; i < switches; ++i) {
            backend->writeTx(zeros);
            backend->writeTx(zeros);
            port = 1 - port;
            const auto a = Clock::now();
            backend->switchTxPort(port);
            const auto b = Clock::now();
            backend->writeTx(zeros);
            took.push_back(std::chrono::duration<double, std::milli>(b - a).count());
            if (backend->txPort() != port || !quiet(*backend, "dem Wechsel")) {
                backend->stopTx();
                return 3;
            }
            std::printf("  %2d -> TX%d: %.1f ms, TX1 %.2f dB, TX2 %.2f dB\n", i + 1, port + 1, took.back(),
                        gainOf(*backend, 0), gainOf(*backend, 1));
        }
        const device::StreamStats st = backend->txStats();
        backend->stopTx();
        backend->switchTxPort(0);
        backend->close();
        std::sort(took.begin(), took.end());
        std::printf("\nWechsel: Median %.1f ms, Max %.1f ms; %lld Bloecke, %lld Unterlaeufe, %zu Fehler\n",
                    took[took.size() / 2], took.back(), (long long)st.buffers, (long long)st.underflows,
                    st.errors.size());
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fehler: %s\n", e.what());
        return 1;
    }
    return 0;
}
