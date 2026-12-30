#include "core/numtext.h"
#include "device/startup.h"

#include <cmath>
#include <functional>
#include <sstream>

#include "core/xo_clock.h"
#include "device/fir.h"
#include "device/safety.h"
#include "base/log.h"

namespace styxmtr::device {

namespace {

struct BaselineItem {
    std::string attr;
    std::function<std::string(const core::Config&)> value;
    std::string why;
    std::string channel; // empty = device attribute
    bool output = false;
    bool compareFloat = false;
    bool required = true;

    std::string where() const { return channel.empty() ? attr : channel + (output ? "/out" : "/in") + ":" + attr; }
};

std::function<std::string(const core::Config&)> fixedValue(std::string text) {
    return [text](const core::Config&) { return text; };
}

const std::vector<BaselineItem>& baseline() {
    static const std::vector<BaselineItem> items = {
        {"ensm_mode", fixedValue("fdd"),
         "Beide Richtungen zugleich. In 'alert' oder 'sleep' kommt kein Abtastwert, und 'pinctrl' "
         "gibt die Umschaltung an Pins ab, die hier niemand bedient.",
         "", false, false, true},
        {"powerdown", fixedValue("0"),
         "Der Empfangs-LO. Ein anderes Programm kann ihn abgeschaltet hinterlassen, dann kommt nur Rauschen.",
         kRxLoChannel, true, false, true},
        {"trx_rate_governor", fixedValue("nominal"),
         "'highest_osr' rechnet die Taktkette anders aus. Damit sind andere Raten möglich und andere "
         "nicht. Die gemessenen Grenzen gelten für 'nominal'.",
         "", false, false, true},
        {"quadrature_tracking_en", fixedValue("1"),
         "Gegen das Spiegelsignal. Aus heisst: ein Spiegel mitten im Transponder.", kRfChannel, false, false, true},
        {"rf_dc_offset_tracking_en", fixedValue("1"),
         "Gegen den Gleichanteil auf der LO-Frequenz. Mit ihm war der DC-Rest gemessen 0,9 dB über "
         "dem Rauschsockel, also unsichtbar.",
         kRfChannel, false, false, true},
        {"bb_dc_offset_tracking_en", fixedValue("1"),
         "Derselbe Gleichanteil, eine Stufe weiter im Basisband. Bei 768 kS/s liegt der Empfangs-LO "
         "**im** Band, und dort wäre jeder Rest ein Strich mitten im Wasserfall.",
         kRfChannel, false, false, false},
        {"gain_control_mode", [](const core::Config& c) { return c.text("rx_gain_mode"); },
         "Eine fremde Regelung (slow_attack) verstellt die Verstärkung, während gemessen wird. "
         "Damit ist jede Kalibrierung hinfällig.",
         kRfChannel, false, false, true},
        {"hardwaregain", [](const core::Config& c) { return fixed(c.number("rx_gain_db"), 0); },
         "Die Verstärkung, für die der Rauschboden kalibriert ist.", kRfChannel, false, true, true},
    };
    return items;
}

struct Observed {
    std::string attr;
    std::string channel;
    bool output;
};

const std::vector<Observed>& observedItems() {
    static const std::vector<Observed> items = {
        {"calib_mode", "", false},
        {"sampling_frequency", kRfChannel, false},
        {"rf_bandwidth", kRfChannel, false},
        {"adi,gpo-manual-mode-enable", "", false},
    };
    return items;
}

std::string trim(std::string text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.pop_back();
    }
    std::size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    return text.substr(start);
}

std::optional<std::string> readTrimmed(Backend& backend, const std::string& attr, const std::string& channel,
                                       bool output) {
    try {
        return trim(backend.readAttr(kPhy, attr, channel, output));
    } catch (const DeviceError&) {
        return std::nullopt;
    }
}

bool same(const std::string& a, const std::string& b, bool asFloat) {
    if (!asFloat) {
        return a == b;
    }
    try {
        std::istringstream sa(a);
        std::istringstream sb(b);
        std::string wa;
        std::string wb;
        sa >> wa;
        sb >> wb;
        return std::abs(numtext::parseDouble(wa) - numtext::parseDouble(wb)) < 0.01;
    } catch (const std::exception&) {
        return false;
    }
}

std::string quoted(const std::optional<std::string>& value) {
    return value ? "'" + *value + "'" : "None";
}

std::optional<ItemResult> applyItem(Backend& backend, const BaselineItem& item, const core::Config& config) {
    const std::string wanted = item.value(config);
    const std::optional<std::string> found = readTrimmed(backend, item.attr, item.channel, item.output);
    if (!found) {
        if (!item.required) {
            return std::nullopt;
        }
        return ItemResult{item.where(), wanted, std::nullopt, false, "Attribut fehlt"};
    }
    if (same(*found, wanted, item.compareFloat)) {
        return ItemResult{item.where(), wanted, found, true, "war schon so"};
    }
    try {
        backend.writeAttr(kPhy, item.attr, wanted, item.channel, item.output);
    } catch (const DeviceError& error) {
        return ItemResult{item.where(), wanted, found, false, std::string("nicht setzbar: ") + error.what()};
    }
    const std::optional<std::string> after = readTrimmed(backend, item.attr, item.channel, item.output);
    const bool good = after && same(*after, wanted, item.compareFloat);
    log::warning(log::kRig, "Ausgangszustand: " + item.where() + " stand auf " + quoted(found) + ", gesetzt auf '" +
                                wanted + "' (" + item.why + ")");
    return ItemResult{item.where(), wanted, found, good,
                      good ? "gesetzt" : "gesetzt, liest sich aber als " + quoted(after)};
}

} // namespace

std::string StartupReport::summary() const {
    std::string text = std::to_string(results.size()) + " Sollwerte";
    std::size_t changedCount = 0;
    std::size_t failedCount = 0;
    for (const ItemResult& result : results) {
        changedCount += result.changed() ? 1 : 0;
        failedCount += result.ok ? 0 : 1;
    }
    if (changedCount > 0) {
        text += ", **" + std::to_string(changedCount) + " davon vorgefunden wie nicht gewollt**";
    }
    if (!fir.empty()) {
        text += ", " + fir;
    }
    if (failedCount > 0) {
        text += ", " + std::to_string(failedCount) + " nicht gesetzt";
    }
    return "Ausgangszustand: " + text;
}

std::string StartupReport::text() const {
    std::string out = summary();
    for (const ItemResult& result : results) {
        const char mark = result.ok && !result.changed() ? ' ' : (!result.ok ? '!' : '*');
        out += "\n  " + std::string(1, mark) + " " + result.where + " soll '" + result.wanted + "', war " +
               quoted(result.found) + (result.note.empty() ? "" : " - " + result.note);
    }
    for (const auto& [name, value] : observed) {
        out += "\n    " + name + " = '" + value + "'  (nur gelesen)";
    }
    for (const std::string& error : errors) {
        out += "\n  ! " + error;
    }
    return out;
}

StartupReport bringUp(Backend& backend, const core::Config& config, bool withFir) {
    StartupReport report;
    if (!backend.isPluto()) {
        return report;
    }
    try {
        snapshotTxState(backend);
        assertQuiet(backend, config);
    } catch (const DeviceError& error) {
        report.errors.push_back(std::string("Ruhezustand nicht herstellbar: ") + error.what());
    }
    for (const BaselineItem& item : baseline()) {
        if (auto result = applyItem(backend, item, config)) {
            report.results.push_back(*result);
        }
    }
    for (const Observed& item : observedItems()) {
        if (auto value = readTrimmed(backend, item.attr, item.channel, item.output)) {
            report.observed[item.attr] = *value;
        }
    }
    if (withFir) {
        const int txGain = static_cast<int>(config.integer("tx_fir_gain_db"));
        backend.firTxGainDb = txGain;
        try {
            const auto state = fir::enforce(backend, config.number("rx_sample_rate_hz"), txGain);
            if (!state) {
                report.fir = "FIR unverändert";
            } else {
                // Including the switch: the coefficients stay loaded when the FIR is off,
                // and were once read back like an enabled FIR.
                const std::string on = !state->enabled ? std::string() : *state->enabled ? " (an)" : " (aus)";
                report.fir = "FIR: " + (state->summary ? trim(*state->summary) : std::string("ohne Rückmeldung")) + on;
            }
        } catch (const DeviceError& error) {
            report.errors.push_back(std::string("FIR nicht in den Sollzustand zu bringen: ") + error.what());
        }
    }
    log::info(log::kRig, report.summary());
    return report;
}

std::string applyClockCorrection(Backend& backend, const core::Config& config) {
    const ClockEvidence clock = readClockEvidence(backend);
    if (clock.attrs.find("xo_correction") == clock.attrs.end()) {
        return "Referenztakt: xo_correction nicht lesbar, keine Taktkorrektur";
    }
    const double nominal = core::xo::nominalHz(clock.expectedHz, clock.external);
    const auto describe = [&](double hz) {
        return numtext::fixed(hz, 0) + " Hz (" + numtext::fixed(core::xo::ppmOf(hz, nominal), 3) + " ppm gegen " +
               numtext::fixed(nominal / 1e6, 0) + " MHz)";
    };
    if (!config.flag("xo_correction_write")) {
        return "Referenztakt: " + describe(clock.expectedHz) + ", unverändert";
    }
    const double ppm = config.number("xo_correction_ppm");
    if (!core::xo::ppmAllowed(ppm)) {
        return "Referenztakt: Taktkorrektur " + numtext::fixed(ppm, 3) + " ppm liegt nicht zwischen -100 und +100, " +
               "nicht geschrieben; es bleibt " + describe(clock.expectedHz);
    }
    const double wanted = core::xo::hzFor(ppm, nominal);
    if (std::abs(wanted - clock.expectedHz) < 0.5) {
        return "Referenztakt: " + describe(wanted) + ", war schon so";
    }
    try {
        backend.writeAttr(kPhy, "xo_correction", numtext::fixed(wanted, 0));
        const double now = numtext::parseDouble(trim(backend.readAttr(kPhy, "xo_correction")));
        return "Referenztakt: " + describe(clock.expectedHz) + " -> " + describe(now);
    } catch (const std::exception& error) {
        return std::string("Referenztakt: Taktkorrektur nicht geschrieben: ") + error.what();
    }
}

} // namespace styxmtr::device
