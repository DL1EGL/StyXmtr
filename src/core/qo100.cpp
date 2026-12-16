#include "core/numtext.h"
#include "core/qo100.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace styxmtr::qo100 {

namespace {

using numtext::mhz;

std::string fixed(double value, int digits) {
    return numtext::fixed(value, digits);
}

double occupiedLow() {
    return beacons().front().downlinkHz;
}
double occupiedHigh() {
    return beacons().back().downlinkHz;
}

double minimumRxSampleRate(double guardHz, double usableFraction, const std::string& side) {
    const double span = occupiedHigh() - occupiedLow();
    if (side == "inside") {
        return span / usableFraction;
    }
    return 2.0 * (span + guardHz) / usableFraction;
}

std::vector<std::pair<double, double>> freeLoSlots(double loMin, double loMax, double lnbLoHz, double beaconOffsetHz,
                                                   double beaconGuardHz) {
    std::vector<std::pair<double, double>> free;
    if (loMax > loMin) {
        free.emplace_back(loMin, loMax);
    }
    for (const Beacon& b : beacons()) {
        const double low = std::min(b.downlinkHz, b.allocatedLowHz != 0.0 ? b.allocatedLowHz : b.downlinkHz);
        const double high = std::max(b.downlinkHz, b.allocatedHighHz != 0.0 ? b.allocatedHighHz : b.downlinkHz);
        const double half = std::max(b.bandwidthHz, 0.0) / 2.0 + beaconGuardHz;
        const double a = downlinkToIf(low, lnbLoHz, beaconOffsetHz) - half;
        const double e = downlinkToIf(high, lnbLoHz, beaconOffsetHz) + half;
        std::vector<std::pair<double, double>> rest;
        for (const auto& [s, t] : free) {
            if (e <= s || a >= t) {
                rest.emplace_back(s, t);
                continue;
            }
            if (a > s) {
                rest.emplace_back(s, std::min(a, t));
            }
            if (e < t) {
                rest.emplace_back(std::max(e, s), t);
            }
        }
        free.clear();
        for (const auto& [s, t] : rest) {
            if (t > s) {
                free.emplace_back(s, t);
            }
        }
    }
    return free;
}

double minimumTxSampleRate(double guardHz, double usableFraction, const std::string& side) {
    const double band = kNbUplinkHigh - kNbUplinkLow;
    if (side == "both") {
        return (band + 2.0 * guardHz) / usableFraction;
    }
    return 2.0 * (band + guardHz) / usableFraction;
}

double txLoSwitchHz(double guardHz, double usableFraction, double sampleRateHz) {
    const double reach = sampleRateHz * usableFraction / 2.0;
    const double upToLow = std::min(kNbUplinkHigh, kNbUplinkLow - guardHz + reach);
    const double fromHigh = std::max(kNbUplinkLow, kNbUplinkHigh + guardHz - reach);
    return (upToLow + fromHigh) / 2.0;
}

} // namespace

const std::vector<Beacon>& beacons() {
    static const std::vector<Beacon> list = {
        {"lower", "Untere Bake", 10'489'500'000.0, 0.0, 10'489'500'000.0, 10'489'505'000.0, "carrier", true, false,
         "CW (F1A)"},
        {"middle", "Mittlere Bake (Telemetrie)", 10'489'750'000.0, 800.0, 10'489'745'000.0, 10'489'755'000.0, "square",
         true, true, "BPSK 400 bit/s"},
        {"multimedia", "Multimedia-Bake", 10'489'993'500.0, 2700.0, 10'489'992'150.0, 10'489'994'850.0, "eighth", true,
         true, "8APSK 7200 bit/s"},
        {"upper", "Obere Bake", 10'490'000'000.0, 0.0, 10'489'990'000.0, 10'490'000'000.0, "carrier", false, false,
         "CW (F1A)"},
    };
    return list;
}

const Beacon& beaconMiddle() {
    return beacons()[1];
}

namespace {

constexpr double kBeaconViewHz = 20'000.0;

const std::vector<std::pair<std::string, std::pair<double, double>>>& edgeTable() {
    static const auto table = [] {
        const auto& b = beacons();
        const auto around = [](const Beacon& beacon) {
            return std::make_pair(beacon.downlinkHz - kBeaconViewHz / 2.0, beacon.downlinkHz + kBeaconViewHz / 2.0);
        };
        return std::vector<std::pair<std::string, std::pair<double, double>>>{
            {"edge1", {b[0].downlinkHz, b[3].downlinkHz}},
            {"edge2", {10'489'505'000.0, 10'489'540'000.0}},
            {"edge3", {10'489'540'000.0, 10'489'650'000.0}},
            {"edge4", {10'489'650'000.0, 10'489'990'000.0}},
            {"edge5", around(b[0])},
            {"edge6", around(b[1])},
            {"edge7", around(b[3])},
        };
    }();
    return table;
}

} // namespace

std::pair<double, double> nbEdges(const std::string& key) {
    for (const auto& [name, edges] : edgeTable()) {
        if (name == key) {
            return edges;
        }
    }
    throw std::out_of_range("unbekanntes Kantenpaar: '" + key + "'");
}

const std::vector<std::string>& nbEdgeKeys() {
    static const std::vector<std::string> keys = [] {
        std::vector<std::string> out;
        for (const auto& entry : edgeTable()) {
            out.push_back(entry.first);
        }
        return out;
    }();
    return keys;
}

const Beacon& beacon(const std::string& key) {
    for (const Beacon& b : beacons()) {
        if (b.key == key) {
            return b;
        }
    }
    std::string known;
    for (const Beacon& b : beacons()) {
        known += (known.empty() ? "'" : ", '") + b.key + "'";
    }
    // Wording as in qo100.beacon (KeyError).
    throw std::out_of_range("unbekannte Bake: '" + key + "' (bekannt: [" + known + "])");
}

double downlinkToIf(double downlinkHz, double lnbLoHz, double beaconOffsetHz) {
    return downlinkHz - lnbLoHz - beaconOffsetHz;
}

double downlinkToUplink(double downlinkHz) {
    return downlinkHz - kTransponderShift;
}

bool inNbDownlink(double downlinkHz) {
    return kNbDownlinkLow <= downlinkHz && downlinkHz <= kNbDownlinkHigh;
}

std::optional<std::string> uplinkVeto(double downlinkHz) {
    if (!inNbDownlink(downlinkHz)) {
        return mhz(downlinkHz, 3) + " MHz liegt ausserhalb des NB-Uplinks (" + mhz(kNbDownlinkLow, 3) + "-" +
               mhz(kNbDownlinkHigh, 3) + " MHz Downlink)";
    }
    for (const Beacon& b : beacons()) {
        const double half = std::max(b.bandwidthHz, 500.0) / 2.0;
        if (std::abs(downlinkHz - b.downlinkHz) <= half) {
            return mhz(downlinkHz, 3) + " MHz liegt auf der " + b.name;
        }
    }
    return std::nullopt;
}

std::optional<std::string> lockedBeaconVeto(double downlinkHz) {
    const Beacon& b = beaconMiddle();
    if (downlinkHz >= b.allocatedLowHz && downlinkHz <= b.allocatedHighHz) {
        return mhz(downlinkHz, 3) + " MHz liegt im Bereich der mittleren Bake (" + mhz(b.allocatedLowHz, 3) +
               " bis " + mhz(b.allocatedHighHz, 3) + " MHz). Bei eingerasteter Bake sendet StyXmtr dort nicht.";
    }
    return std::nullopt;
}

LoPlan planRxLo(double sampleRateHz, double lnbLoHz, double beaconOffsetHz, double guardHz, double usableFraction,
                const std::string& sideIn, double beaconGuardHz) {
    if (sideIn != "auto" && sideIn != "below" && sideIn != "above" && sideIn != "inside") {
        throw std::invalid_argument("side muss 'auto', 'below', 'above' oder 'inside' sein");
    }
    const double low = downlinkToIf(occupiedLow(), lnbLoHz, beaconOffsetHz);
    const double high = downlinkToIf(occupiedHigh(), lnbLoHz, beaconOffsetHz);
    std::string side = sideIn;
    if (side == "auto") {
        side = sampleRateHz >= minimumRxSampleRate(guardHz, usableFraction, "below") ? "below" : "inside";
    }
    const double need = minimumRxSampleRate(guardHz, usableFraction, side);
    if (sampleRateHz < need) {
        std::string how = "der belegte Bereich (" + fixed((high - low) / 1e3, 0) + " kHz)";
        if (side != "inside") {
            how += " und ein LO " + fixed(guardHz / 1e3, 0) + " kHz daneben";
        }
        throw std::invalid_argument("Abtastrate " + fixed(sampleRateHz / 1e6, 3) + " MS/s reicht nicht: " + how +
                                    " braucht mindestens " + fixed(need / 1e6, 3) + " MS/s (nutzbar " +
                                    fixed(usableFraction * 100.0, 0) + "% der Rate)");
    }
    double lo = 0.0;
    if (side == "inside") {
        const double usable = sampleRateHz * usableFraction;
        const auto free = freeLoSlots(high - usable / 2.0, low + usable / 2.0, lnbLoHz, beaconOffsetHz, beaconGuardHz);
        if (free.empty()) {
            throw std::invalid_argument("Kein Platz fuer den LO im Transponder: bei " + fixed(sampleRateHz / 1e6, 3) +
                                        " MS/s bleibt nach " + fixed(beaconGuardHz / 1e3, 0) +
                                        " kHz Abstand zu jeder Bake nichts uebrig. Rate erhoehen oder rx_lo_hz von "
                                        "Hand setzen.");
        }
        // max() in Python takes the first one on a tie.
        auto best = free.front();
        for (const auto& slot : free) {
            if (slot.first + slot.second > best.first + best.second) {
                best = slot;
            }
        }
        lo = (best.first + best.second) / 2.0;
    } else {
        lo = side == "below" ? low - guardHz : high + guardHz;
    }
    return {lo, sampleRateHz, low, high, guardHz, side};
}

namespace {
// The smaller of the two reserves of a LO below or above the band (IF, Hz).
double rxLoReserve(double loHz, const LoPlan& plan) {
    const double reach = plan.sampleRateHz * 0.4;
    if (plan.side == "below") {
        return std::min(loHz + reach - plan.spanHighHz, plan.spanLowHz - loHz);
    }
    return std::min(plan.spanLowHz - (loHz - reach), loHz - plan.spanHighHz);
}
} // namespace

std::optional<double> rxLoRecenter(double currentLoHz, double sampleRateHz, double lnbLoHz, double beaconOffsetHz,
                                   double guardHz, const std::string& side, double marginHz) {
    LoPlan plan;
    try {
        plan = planRxLo(sampleRateHz, lnbLoHz, beaconOffsetHz, guardHz, 0.8, side);
    } catch (const std::invalid_argument&) {
        return std::nullopt;
    }
    if (plan.side == "inside") {
        return std::nullopt;
    }
    const double now = rxLoReserve(currentLoHz, plan);
    if (now >= marginHz || rxLoReserve(plan.loHz, plan) < now + marginHz) {
        return std::nullopt;
    }
    return plan.loHz;
}

LoPlan planTxLo(double sampleRateHz, double guardHz, double usableFraction, const std::string& sideIn,
                std::optional<double> uplinkHz) {
    if (sideIn != "auto" && sideIn != "below" && sideIn != "above") {
        throw std::invalid_argument("side muss 'auto', 'below' oder 'above' sein - 'inside' verbietet Abschnitt 6.2, "
                                    "der LO-Rest landete mitten im Transponder");
    }
    const double low = kNbUplinkLow;
    const double high = kNbUplinkHigh;
    const double reach = sampleRateHz * usableFraction / 2.0;
    if (reach <= guardHz) {
        throw std::invalid_argument(
            "Abtastrate " + fixed(sampleRateHz / 1e6, 3) + " MS/s reicht fuer keinen einzigen Kanal: nutzbar sind +/-" +
            fixed(reach / 1e3, 1) + " kHz, und der LO liegt schon " + fixed(guardHz / 1e3, 0) + " kHz neben dem Band");
    }
    const bool whole = sampleRateHz >= minimumTxSampleRate(guardHz, usableFraction, "below");
    std::string side = sideIn;
    if (side == "auto") {
        if (whole || !uplinkHz) {
            side = "below";
        } else {
            side = *uplinkHz <= txLoSwitchHz(guardHz, usableFraction, sampleRateHz) ? "below" : "above";
        }
    }
    LoPlan plan;
    if (side == "below") {
        const double lo = low - guardHz;
        plan = {lo, sampleRateHz, low, std::min(high, lo + reach), guardHz, "below"};
    } else {
        const double lo = high + guardHz;
        plan = {lo, sampleRateHz, std::max(low, lo - reach), high, guardHz, "above"};
    }
    if (uplinkHz && !plan.covers(*uplinkHz)) {
        throw std::invalid_argument("Uplink " + mhz(*uplinkHz, 6) + " MHz liegt nicht in dem Bereich, den ein LO " +
                                    side + " erreicht (" + mhz(plan.spanLowHz, 6) + " bis " + mhz(plan.spanHighHz, 6) +
                                    " MHz)");
    }
    return plan;
}

std::optional<LoPlan> keepTxLo(double sampleRateHz, double guardHz, double usableFraction, double currentLoHz,
                               double uplinkHz, double marginHz) {
    for (const char* side : {"below", "above"}) {
        LoPlan plan;
        try {
            plan = planTxLo(sampleRateHz, guardHz, usableFraction, side);
        } catch (const std::invalid_argument&) {
            return std::nullopt;
        }
        if (std::abs(plan.loHz - currentLoHz) > 0.5) {
            continue;
        }
        // The margin only applies at the edge that sets the reach, not at the band edge.
        const double low = plan.spanLowHz > kNbUplinkLow ? plan.spanLowHz + marginHz : plan.spanLowHz;
        const double high = plan.spanHighHz < kNbUplinkHigh ? plan.spanHighHz - marginHz : plan.spanHighHz;
        if (low - 0.5 <= uplinkHz && uplinkHz <= high + 0.5) {
            return plan;
        }
        return std::nullopt;
    }
    return std::nullopt;
}

} // namespace styxmtr::qo100
