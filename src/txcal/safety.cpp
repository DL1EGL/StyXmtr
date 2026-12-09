#include "txcal/safety.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/numtext.h"

namespace styxmtr::txcal {

namespace {

std::string mhz(double hz, int digits) {
    return numtext::fixed(hz / 1e6, digits);
}

// The pictures averaged (to the shortest length) and the mean floor.
std::optional<std::pair<dsp::DVec, double>> averaged(const std::vector<Snapshot>& snapshots) {
    std::size_t length = 0;
    bool any = false;
    for (const Snapshot& s : snapshots) {
        if (s.bins.empty()) {
            continue;
        }
        length = any ? std::min(length, s.bins.size()) : s.bins.size();
        any = true;
    }
    if (!any) {
        return std::nullopt;
    }
    dsp::DVec mean(length, 0.0);
    double floor = 0.0;
    int count = 0;
    for (const Snapshot& s : snapshots) {
        if (s.bins.empty()) {
            continue;
        }
        for (std::size_t i = 0; i < length; ++i) {
            mean[i] += s.bins[i];
        }
        floor += s.floor;
        ++count;
    }
    for (double& v : mean) {
        v /= count;
    }
    return std::make_pair(std::move(mean), floor / count);
}

// Highest mean of `width` neighbouring values minus the floor.
double strongestStretch(const dsp::DVec& bins, double floor, std::size_t width) {
    width = std::clamp<std::size_t>(width, 1, bins.size());
    double sum = 0.0;
    for (std::size_t i = 0; i < width; ++i) {
        sum += bins[i];
    }
    double best = sum;
    for (std::size_t i = width; i < bins.size(); ++i) {
        sum += bins[i] - bins[i - width];
        best = std::max(best, sum);
    }
    return best / double(width) - floor;
}

} // namespace

Settings effective(const Settings& s, std::vector<std::string>* notes) {
    Settings out = s;
    const auto note = [&](const std::string& text) {
        if (notes) {
            notes->push_back(text);
        }
    };
    if (out.maxVsBeaconDb > kHardLimitVsBeaconDb) {
        note("Pegelgrenze " + numtext::fixed(out.maxVsBeaconDb, 1) + " dB zur Bake auf " +
             numtext::fixed(kHardLimitVsBeaconDb, 1) + " dB begrenzt");
        out.maxVsBeaconDb = kHardLimitVsBeaconDb;
    }
    if (out.maxTxS > kMaxTxS) {
        note("Sendezeit auf " + numtext::fixed(kMaxTxS, 0) + " s begrenzt");
        out.maxTxS = kMaxTxS;
    }
    if (out.minPauseS < kMinPauseS) {
        note("Pause auf " + numtext::fixed(kMinPauseS, 0) + " s verlängert");
        out.minPauseS = kMinPauseS;
    }
    if (out.listenS < kListenS) {
        note("Hören auf " + numtext::fixed(kListenS, 0) + " s verlängert");
        out.listenS = kListenS;
    }
    if (!(out.uncertaintyHz >= kMinUncertaintyHz)) {
        note("Suchfenster auf ±" + numtext::fixed(kMinUncertaintyHz, 0) + " Hz verbreitert");
        out.uncertaintyHz = kMinUncertaintyHz;
    }
    return out;
}

std::pair<double, double> signalWindow(double centreDownlinkHz, double uncertaintyHz) {
    const double reach = std::max(uncertaintyHz, kMinUncertaintyHz) + kSignalReachHz;
    return {centreDownlinkHz - reach, centreDownlinkHz + reach};
}

std::optional<std::string> checkFrequency(double centreDownlinkHz, double uncertaintyHz) {
    const auto [low, high] = signalWindow(centreDownlinkHz, uncertaintyHz);
    for (const auto& [a, b] : kSsbRangesHz) {
        if (a <= low && high <= b) {
            return std::nullopt;
        }
    }
    std::string ranges;
    for (const auto& [a, b] : kSsbRangesHz) {
        ranges += (ranges.empty() ? "" : ", ") + mhz(a, 3) + "-" + mhz(b, 3);
    }
    return "Das Messsignal kann zwischen " + mhz(low, 4) + " und " + mhz(high, 4) +
           " MHz landen, und das liegt nicht ganz in einem freien SSB-Bereich (" + ranges +
           " MHz). Nie auf oder neben einer Bake, nie auf Notfunk. Liegt der Sender weit daneben, erst grob "
           "einen TX-Offset eintragen, dann wird das Fenster kleiner";
}

std::optional<std::string> checkDuration(double seconds, double maxS) {
    if (seconds > maxS) {
        return "Das Messsignal dauert " + numtext::fixed(seconds, 1) + " s, erlaubt sind höchstens " +
               numtext::fixed(maxS, 0) + " s";
    }
    return std::nullopt;
}

std::optional<std::string> checkPause(std::optional<double> lastEndS, double nowS, double minPauseS) {
    if (!lastEndS) {
        return std::nullopt;
    }
    const double rest = minPauseS - (nowS - *lastEndS);
    if (rest > 0.0) {
        return "Pause zum letzten Abgleich zu kurz, noch " + numtext::fixed(std::ceil(rest), 0) + " s warten";
    }
    return std::nullopt;
}

std::optional<double> subbandExcessDb(const std::vector<Snapshot>& snapshots, double binHz, double subHz) {
    const auto avg = averaged(snapshots);
    if (!avg || avg->second <= 0.0) {
        return std::nullopt;
    }
    const dsp::DVec& window = avg->first;
    const std::size_t width = std::max<std::size_t>(1, std::size_t(std::lround(subHz / std::max(binHz, 1e-9))));
    const std::size_t stride = std::max<std::size_t>(1, width / 2);
    double best = 0.0;
    bool any = false;
    const auto take = [&](std::size_t from, std::size_t to) {
        double sum = 0.0;
        for (std::size_t i = from; i < to; ++i) {
            sum += window[i];
        }
        const double mean = sum / double(to - from);
        best = any ? std::max(best, mean) : mean;
        any = true;
    };
    for (std::size_t i = 0; i + width <= window.size(); i += stride) {
        take(i, i + width);
    }
    if (!any) {
        take(0, window.size());
    }
    return 10.0 * std::log10(std::max(best, 1e-300) / avg->second);
}

std::optional<std::string> listenVerdict(const std::vector<std::optional<double>>& levelsDb, double thresholdDb) {
    std::optional<double> highest;
    for (const auto& v : levelsDb) {
        if (v) {
            highest = highest ? std::max(*highest, *v) : *v;
        }
    }
    if (!highest) {
        return std::string("Hören vor dem Senden ohne eine einzige Messung, das ist kein Hören");
    }
    if (*highest >= thresholdDb) {
        return "Frequenz belegt: " + numtext::fixed(*highest, 1) + " dB über dem Rauschen im Kanal (Schwelle " +
               numtext::fixed(thresholdDb, 1) + " dB)";
    }
    return std::nullopt;
}

std::optional<double> densityVsBeaconDb(const std::vector<Snapshot>& own, const std::vector<Snapshot>& beacon,
                                        double binHz, double signalWidthHz) {
    const auto ownAvg = averaged(own);
    const auto beaconAvg = averaged(beacon);
    if (!ownAvg || !beaconAvg || ownAvg->first.empty() || beaconAvg->first.empty()) {
        return std::nullopt;
    }
    const auto width = std::size_t(std::max(1L, std::lround(signalWidthHz / std::max(binHz, 1e-9))));
    const double ownExcess = strongestStretch(ownAvg->first, ownAvg->second, width);
    const double beaconExcess = strongestStretch(beaconAvg->first, beaconAvg->second, beaconAvg->first.size());
    if (beaconExcess <= 0.0) {
        return std::nullopt;
    }
    if (ownExcess <= 0.0) {
        return -99.0;
    }
    return 10.0 * std::log10(ownExcess / beaconExcess);
}

std::optional<PeakDetail> peakDetail(const std::vector<Snapshot>& snapshots) {
    const auto avg = averaged(snapshots);
    if (!avg || avg->first.empty()) {
        return std::nullopt;
    }
    const auto& bins = avg->first;
    const auto top = std::max_element(bins.begin(), bins.end());
    return PeakDetail{std::size_t(top - bins.begin()), *top, avg->second};
}

TxWatch::TxWatch(const Settings& settings, std::function<std::optional<double>()> ownLevelDb,
                 std::function<bool()> beaconLocked, std::function<bool()> abort, double startedS)
    : s_(settings), own_(std::move(ownLevelDb)), locked_(std::move(beaconLocked)), abort_(std::move(abort)),
      started_(startedS) {}

std::optional<std::string> TxWatch::check(double nowS) {
    if (abort_()) {
        return std::string("abgebrochen");
    }
    if (nowS - started_ > s_.maxTxS) {
        return "Sendezeit " + numtext::fixed(s_.maxTxS, 0) + " s erreicht, hart abgeschaltet";
    }
    if (!locked_()) {
        return std::string("Bakensynchronisation verloren, sicherer Zustand");
    }
    if (nowS - started_ >= s_.settleS) {
        if (const std::optional<double> level = own_()) {
            ownMax_ = ownMax_ ? std::max(*ownMax_, *level) : *level;
            if (*level > s_.maxVsBeaconDb) {
                return "Eigenes Echo " + numtext::fixed(*level, 1) +
                       " dB zur Bake (Leistung pro Hertz), über der Grenze " + numtext::fixed(s_.maxVsBeaconDb, 0) +
                       " dB, abgeschaltet";
            }
        }
    }
    return std::nullopt;
}

} // namespace styxmtr::txcal
