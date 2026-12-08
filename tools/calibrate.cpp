// Calibrate gain and noise floor - port of AdalmPluto/tools/pluto_calibrate.py
// (the Python predecessor in the AdalmPluto project). Reception only: the Pluto
// is muted first, and it never transmits.
//
// Usage: styxmtr-calibrate --config <file.json> [--uri <uri>]
//           [--gains 30,34,38] [--gain <dB>] [--runs <n>] [--seconds <s>] [--apply] [--json]
//
// Without --apply nothing is written, only shown. With --apply,
// rx_gain_db, rx_gain_mode and noise_floor_* go into the configuration file;
// all other keys stay as they are.
//
// With --json (for LogRunner) the progress lines stay, and
// instead of the table there is exactly one line of JSON at the end: {"report": {...}} like
// Calibration.as_dict() in Python, or {"error": "..."}. With --apply,
// "written" (path) or "problems" (list) is added.
#include <clocale>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <QtGlobal>

#include "core/config.h"
#include "core/numtext.h"
#include "device/calibrate.h"
#include "device/iio_backend.h"
#include "device/safety.h"
#include "device/startup.h"
#include "wire/json.h"

using namespace styxmtr;

namespace {

std::string option(const std::vector<std::string>& args, const std::string& name) {
    for (std::size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] == name) {
            return args[i + 1];
        }
    }
    return {};
}

bool flag(const std::vector<std::string>& args, const std::string& name) {
    for (const std::string& a : args) {
        if (a == name) {
            return true;
        }
    }
    return false;
}

std::string fmt(double value, int digits) {
    return numtext::fixed(value, digits);
}

} // namespace

int main(int argc, char** argv) {
    // The configuration defaults are a Qt resource in the core.
    // Without this line Config::fromDict threw "config_defaults.json fehlt im
    // Programm", and the program aborted without a word.
    Q_INIT_RESOURCE(core_resources);
    std::setlocale(LC_NUMERIC, "C");
    // Unbuffered: whoever calls the program (LogRunner) reads the progress
    // as it happens, and on an abort everything said so far would otherwise be lost.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const std::vector<std::string> args(argv + 1, argv + argc);
    const std::string configFile = option(args, "--config");
    const bool asJson = flag(args, "--json");
    // One line of JSON on stdout, the last thing the program says.
    const auto answer = [](const wire::Value& value) {
        std::printf("%s\n", wire::writeJson(value).c_str());
        std::fflush(stdout);
    };
    const auto failure = [&](const std::string& text, int code) {
        if (asJson) {
            wire::Value out = wire::Value::map();
            out.set("error", wire::Value::string(text));
            answer(out);
        }
        return code;
    };
    if (configFile.empty() || flag(args, "--help")) {
        std::fprintf(stderr, "Aufruf: styxmtr-calibrate --config <datei.json> [--uri <uri>] [--gains 30,34,38]\n"
                             "        [--gain <dB>] [--runs <n>] [--seconds <s>] [--apply] [--json]\n"
                             "Nur Empfang - der Pluto sendet dabei nie.\n");
        return 2;
    }
    wire::Value values = wire::Value::map();
    {
        std::ifstream in(configFile, std::ios::binary);
        if (!in) {
            std::fprintf(stderr, "Konfiguration %s lässt sich nicht lesen\n", configFile.c_str());
            return failure("Konfiguration " + configFile + " lässt sich nicht lesen", 2);
        }
        std::stringstream text;
        text << in.rdbuf();
        try {
            values = wire::parseJson(text.str());
        } catch (const std::exception& error) {
            std::fprintf(stderr, "Konfiguration %s: %s\n", configFile.c_str(), error.what());
            return failure("Konfiguration " + configFile + ": " + error.what(), 2);
        }
    }
    wire::Value effective = values;
    const std::string uri = option(args, "--uri");
    if (!uri.empty()) {
        effective.set("uri", wire::Value::string(uri));
    }
    const core::Config config = core::Config::fromDict(effective);

    device::CalibrationOptions options;
    const std::string gains = option(args, "--gains");
    if (!gains.empty()) {
        options.gainsDb.clear();
        std::stringstream list(gains);
        std::string item;
        while (std::getline(list, item, ',')) {
            options.gainsDb.push_back(std::stod(item));
        }
    }
    if (const std::string gain = option(args, "--gain"); !gain.empty()) {
        options.gainDb = std::stod(gain);
    }
    if (const std::string runs = option(args, "--runs"); !runs.empty()) {
        options.runs = std::stoi(runs);
    }
    if (const std::string seconds = option(args, "--seconds"); !seconds.empty()) {
        options.seconds = std::stod(seconds);
    }
    options.progress = [](const std::string& text) {
        std::printf("  %s\n", text.c_str());
        std::fflush(stdout);
    };

    std::printf("Gerät: %s\n", config.redactedUri().c_str());
    std::printf("Rate : %s Hz, LO %s MHz (ZF)\n", fmt(config.number("rx_sample_rate_hz"), 0).c_str(),
                fmt(config.effectiveRxLoHz() / 1e6, 3).c_str());

    device::Calibration result;
    try {
        auto backend = device::IioBackend::open(config.uri(), 5.0, config.text("libiio_dir"));
        // Mute first, then the target state - like open_backend in Python.
        device::assertQuiet(*backend, config);
        device::bringUp(*backend, config);
        result = device::calibrate(*backend, config, options);
        backend->close();
    } catch (const device::CalibrationFailed& error) {
        if (!asJson) {
            std::printf("\n%s\n", error.what());
        }
        return failure(error.what(), 2);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "Fehler: %s\n", error.what());
        return failure(error.what(), 1);
    }

    if (asJson) {
        wire::Value out = wire::Value::map();
        out.set("report", result.asValue());
        if (!flag(args, "--apply")) {
            answer(out);
            return 0;
        }
        const wire::Value updated = device::applyCalibration(values, result);
        const std::vector<std::string> problems = core::Config::fromDict(updated).problems();
        if (!problems.empty()) {
            std::vector<wire::Value> list;
            for (const std::string& p : problems) {
                list.push_back(wire::Value::string(p));
            }
            out.set("problems", wire::Value::list(std::move(list)));
            answer(out);
            return 2;
        }
        std::ofstream file(configFile, std::ios::binary | std::ios::trunc);
        file << wire::writeJson(updated) << "\n";
        out.set("written", wire::Value::string(configFile));
        answer(out);
        return 0;
    }

    if (!result.steps.empty()) {
        std::printf("\n   Gain    Spitze    Luft  Effektiv  begrenzt      Boden\n");
        for (const device::GainStep& s : result.steps) {
            std::printf("  %5.1f %+9.2f %7.1f %+9.2f %8.3f%% %10.2f\n", s.gainDb, s.peakDbfs, s.headroomDb, s.rmsDbfs,
                        s.clippedFraction * 100.0, s.noiseDbfsPerHz);
        }
        std::printf("\nGewählt: %.1f dB - angestrebt sind %.0f dB Luft\n", result.gainDb, device::kPeakHeadroomDb);
    }
    std::printf("\nRauschboden bei %.1f dB, %zu Läufe\n", result.gainDb, result.runs.size());
    for (std::size_t i = 0; i < result.runs.size(); ++i) {
        std::printf("  Lauf %zu: %8.2f dBFS/Hz\n", i + 1, result.runs[i]);
    }
    std::printf("\n  Mittel  : %.2f dBFS je Hz\n", result.noiseDbfsPerHz);
    std::printf("  Streuung: %.2f dB über %zu Läufe\n", result.scatterDb, result.runs.size());
    for (const std::string& note : result.notes) {
        std::printf("  ! %s\n", note.c_str());
    }

    if (!flag(args, "--apply")) {
        std::printf("\nMit --apply in die Konfiguration schreiben:\n");
        std::printf("  \"rx_gain_db\": %.1f\n  \"noise_floor_dbfs_per_hz\": %.2f\n  \"noise_floor_gain_db\": %.1f\n"
                    "  \"noise_floor_rate_hz\": %.0f\n",
                    result.gainDb, result.noiseDbfsPerHz, result.gainDb, result.rateHz);
        return 0;
    }
    const wire::Value updated = device::applyCalibration(values, result);
    const std::vector<std::string> problems = core::Config::fromDict(updated).problems();
    if (!problems.empty()) {
        std::printf("\nKonfiguration wäre damit unbrauchbar - nichts geschrieben:\n");
        for (const std::string& p : problems) {
            std::printf("  - %s\n", p.c_str());
        }
        return 2;
    }
    std::ofstream out(configFile, std::ios::binary | std::ios::trunc);
    out << wire::writeJson(updated) << "\n";
    std::printf("\nGeschrieben: %s\n", configFile.c_str());
    return 0;
}
