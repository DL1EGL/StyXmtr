// Beacon tracking against an unsteady LNB, without a device. The synthetic
// transponder (SynthBackend) is bent by an LNB error e(t): a static part, a
// drift, a sine wobble and random frequency noise. The real BeaconTracker
// follows it block by block, like the rig does. Prints per second the true
// LNB error, the tracker's offset and its state, and at the end a summary.
//
// Usage: styxmtr-beacon-wobble [seconds] [drift_hz_s] [wobble_hz] [wobble_period_s]
//                              [noise_hz] [noise_tau_s] [jump_limit_hz] [seed]
//   noise_hz: standard deviation of the random frequency error (Ornstein-Uhlenbeck),
//   noise_tau_s: its correlation time. jump_limit_hz: BeaconOptions::jumpLimitHz.
#include "base/log.h"
#include "core/qo100.h"
#include "device/backend.h"
#include "device/synth_backend.h"
#include "dsp/beacon.h"

#include <algorithm>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <random>
#include <string>
#include <vector>

using namespace styxmtr;

namespace {

constexpr double kPi = 3.14159265358979323846;

double percentile(std::vector<double> v, double p) {
    if (v.empty()) {
        return 0.0;
    }
    std::sort(v.begin(), v.end());
    const auto i = static_cast<std::size_t>(std::min(double(v.size() - 1), p / 100.0 * double(v.size() - 1)));
    return v[i];
}

} // namespace

int run(int argc, char** argv) {
    const double seconds = argc > 1 ? std::atof(argv[1]) : 240.0;
    const double driftHzS = argc > 2 ? std::atof(argv[2]) : 0.0;
    const double wobbleHz = argc > 3 ? std::atof(argv[3]) : 0.0;
    const double wobblePeriodS = argc > 4 ? std::atof(argv[4]) : 2.0;
    const double noiseHz = argc > 5 ? std::atof(argv[5]) : 0.0;
    const double noiseTauS = argc > 6 ? std::atof(argv[6]) : 0.3;
    const double jumpLimitHz = argc > 7 ? std::atof(argv[7]) : 50.0;
    const auto seed = static_cast<std::uint32_t>(argc > 8 ? std::atoi(argv[8]) : 1);

    const double rate = 768'000.0;
    const double lnbNominal = qo100::kLnbLoNominal;
    const double lnbStatic = -400.0;
    const std::size_t block = 16'384;
    const double lo = qo100::planRxLo(rate, lnbNominal).loHz;

    int rejectedLines = 0;
    int coarseLines = 0;
    int pllLines = 0;
    const int sink = log::addSink([&](int, const std::string&, const std::string& text) {
        if (text.find("verworfen") != std::string::npos) {
            ++rejectedLines;
        } else if (text.find("zurück zur Grobsuche") != std::string::npos) {
            ++coarseLines;
        } else if (text.find("Schleife widersprach") != std::string::npos) {
            ++pllLines;
        }
    });

    device::SynthBackend synth(device::beaconSignals(), 0.01, false, lnbNominal + lnbStatic, seed);
    synth.writeAttr(device::kPhy, "frequency", std::to_string(std::llround(lo)), device::kRxLoChannel, true);
    // Below 2.08 MS/s the device needs the FIR; the synthetic one only needs the number.
    synth.set(device::kPhy, "sampling_frequency", device::kRfChannel, false, std::to_string(std::llround(rate)));

    dsp::BeaconOptions options;
    options.lnbLoHz = lnbNominal;
    options.searchHz = 1'200'000.0 / 2.0;
    options.timeConstantS = 7.0;
    options.measureSeconds = 1.0;
    options.pllBandwidthHz = 50.0;
    options.jumpLimitHz = jumpLimitHz;
    dsp::BeaconTracker tracker(rate, lo, options);

    std::mt19937_64 rng(seed + 1000);
    std::normal_distribution<double> gauss(0.0, 1.0);
    double noise = 0.0;
    double phase = 0.0;
    const double dt = 1.0 / rate;
    // Ornstein-Uhlenbeck per sample: x += -x dt/tau + sigma sqrt(2 dt/tau) N.
    const double ouA = dt / std::max(noiseTauS, 1e-6);
    const double ouB = noiseHz * std::sqrt(2.0 * ouA);

    const auto blocks = static_cast<std::int64_t>(seconds * rate / double(block));
    std::vector<double> slowErrors; // tracker minus the slow part (static + drift), signed
    std::vector<double> errorsAll;
    int lockedSeconds = 0;
    int secondsAfterLock = 0;
    bool everLocked = false;
    double nextPrint = 1.0;
    double lastAccepted = 0.0;
    double longestHold = 0.0;
    int lastMeasurements = 0;
    // LNB error every kEvery samples, to compare the loop's track point by point.
    constexpr std::int64_t kEvery = 64;
    std::vector<float> history;
    history.reserve(static_cast<std::size_t>(seconds * rate / double(kEvery)) + 16);
    std::vector<double> pllErrors;
    std::vector<double> trackerErrors; // tracker offset at the same points, for comparison
    double lastTrackPos = -1.0;
    int pllLockedBlocks = 0;
    std::printf("    t    LNB-Fehler  langsam  Tracker   Abstand  Zustand   PLL  gemessen\n");
    for (std::int64_t b = 0; b < blocks; ++b) {
        const std::int64_t start = b * std::int64_t(block);
        device::Samples iq = synth.synth(start, block);
        double eSum = 0.0;
        for (std::size_t i = 0; i < block; ++i) {
            const double t = double(start + std::int64_t(i)) * dt;
            noise += -noise * ouA + ouB * gauss(rng);
            const double e = driftHzS * t + wobbleHz * std::sin(2.0 * kPi * t / wobblePeriodS) + noise;
            eSum += e;
            if ((start + std::int64_t(i)) % kEvery == 0) {
                history.push_back(float(lnbStatic + e));
            }
            // A higher LNB LO lowers the IF: everything moves by -e.
            phase -= 2.0 * kPi * e * dt;
            if (phase < -kPi) {
                phase += 2.0 * kPi;
            }
            iq[i] *= std::complex<float>(std::polar(1.0, phase));
        }
        tracker.collect(iq, start);
        tracker.work();
        const double tEnd = double(start + std::int64_t(block)) * dt;
        const double truth = lnbStatic + eSum / double(block);
        const dsp::BeaconState s = tracker.state();
        {
            const dsp::PllStatus ps = tracker.pllStatus(true);
            if (ps.locked) {
                ++pllLockedBlocks;
            }
            for (const auto& [pos, value] : ps.track) {
                if (pos <= lastTrackPos) {
                    continue;
                }
                lastTrackPos = pos;
                const auto k = static_cast<std::size_t>(std::llround(pos / double(kEvery)));
                if (ps.locked && k < history.size()) {
                    pllErrors.push_back(std::abs(value - double(history[k])));
                    trackerErrors.push_back(std::abs(s.offsetHz - double(history[k])));
                }
            }
        }
        if (s.measurements != lastMeasurements) {
            lastMeasurements = s.measurements;
            lastAccepted = tEnd;
        }
        if (tEnd >= nextPrint) {
            nextPrint += 1.0;
            const double err = s.offsetHz - truth;
            const double slow = lnbStatic + driftHzS * tEnd;
            const dsp::PllStatus pll = tracker.pllStatus(false);
            if (s.locked()) {
                everLocked = true;
            }
            if (everLocked) {
                ++secondsAfterLock;
                errorsAll.push_back(std::abs(err));
                longestHold = std::max(longestHold, tEnd - lastAccepted);
                if (s.locked()) {
                    ++lockedSeconds;
                }
                slowErrors.push_back(s.offsetHz - slow);
            }
            std::printf("%6.0f %10.1f %8.1f %9.1f %9.1f  %-8s %4s %9s\n", tEnd, truth, slow, s.offsetHz, err,
                        s.lock.c_str(), pll.locked ? "ja" : "-",
                        s.rawOffsetHz ? std::to_string(std::lround(*s.rawOffsetHz)).c_str() : "-");
        }
    }
    log::removeSink(sink);
    const dsp::BeaconState s = tracker.state();
    std::printf("\nZusammenfassung (%.0f s, Drift %.2f Hz/s, Wackeln +-%.0f Hz / %.1f s, Rauschen %.0f Hz / %.2f s, "
                "Sprunggrenze %.0f Hz)\n",
                seconds, driftHzS, wobbleHz, wobblePeriodS, noiseHz, noiseTauS, jumpLimitHz);
    std::printf("  Messungen angenommen %d (davon begrenzt %d), verworfen %d (Zeilen %d), zurueck zur Grobsuche %d, "
                "PLL neu %d (Zeilen %d)\n",
                s.measurements, s.limited, s.rejected, rejectedLines, coarseLines, tracker.pllStatus(false).restarts,
                pllLines);
    std::printf("  gelockt %d von %d s nach dem ersten Einrasten, laengste Zeit ohne angenommene Messung %.0f s\n",
                lockedSeconds, secondsAfterLock, longestHold);
    std::printf("  |Tracker - LNB| alle Sekunden: p50 %.1f  p95 %.1f  max %.1f Hz\n", percentile(errorsAll, 50),
                percentile(errorsAll, 95), percentile(errorsAll, 100));
    std::printf("  PLL eingerastet %.0f %% der Zeit; an ihren Punkten |PLL - LNB jetzt|: p50 %.1f  p95 %.1f Hz, "
                "|Tracker - LNB jetzt|: p50 %.1f  p95 %.1f Hz\n",
                100.0 * pllLockedBlocks / double(std::max<std::int64_t>(1, blocks)), percentile(pllErrors, 50),
                percentile(pllErrors, 95), percentile(trackerErrors, 50), percentile(trackerErrors, 95));
    std::vector<double> slowAbs;
    double slowSum = 0.0;
    for (double v : slowErrors) {
        slowAbs.push_back(std::abs(v));
        slowSum += v;
    }
    std::printf("  |Tracker - langsamer Verlauf|: p50 %.1f  p95 %.1f  max %.1f Hz, Mittel mit Vorzeichen %.1f Hz\n",
                percentile(slowAbs, 50), percentile(slowAbs, 95), percentile(slowAbs, 100),
                slowErrors.empty() ? 0.0 : slowSum / double(slowErrors.size()));
    return 0;
}

int main(int argc, char** argv) {
    std::setlocale(LC_NUMERIC, "C");
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fehler: %s\n", e.what());
        return 1;
    }
}
