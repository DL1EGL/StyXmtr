#include "device/calibrate.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "core/bands.h"
#include "core/numtext.h"
#include "device/rtl_backend.h"
#include "device/safety.h"
#include "device/startup.h"
#include "device/synth_backend.h"
#include "dsp/npy.h"
#include "iq/measure.h"
#include "base/log.h"

namespace styxmtr::device {

using wire::Value;

namespace {

double roundTo(double x, int digits) {
    const double scale = std::pow(10.0, digits);
    return std::nearbyint(x * scale) / scale;
}

std::pair<iq::LevelReport, iq::NoiseFloor> measureOnce(Backend& backend, const core::Config& config, double rateHz,
                                                       double gainDb, double seconds) {
    StreamPlan plan;
    plan.sampleRateHz = rateHz;
    plan.loHz = config.effectiveRxLoHz();
    plan.bandwidthHz = std::min(rateHz * 0.9, 20e6);
    plan.bufferSamples = 65'536;
    plan.gainMode = "manual";
    plan.gainDb = gainDb;
    iq::IqMeta meta;
    meta.sampleRateHz = rateHz;
    meta.loHz = plan.loHz;
    meta.lnbLoHz = config.number("lnb_lo_hz");
    meta.rxGainDb = gainDb;
    meta.rxGainMode = "manual";
    const auto wanted = static_cast<std::size_t>(seconds * rateHz);
    backend.startRx(plan);
    dsp::CVec data;
    try {
        backend.readRx(); // the first buffer is the start-up
        while (data.size() < wanted) {
            const Samples block = backend.readRx();
            data.insert(data.end(), block.begin(), block.end());
        }
    } catch (...) {
        backend.stopRx();
        throw;
    }
    backend.stopRx();
    return {iq::measureLevels(data), iq::measureNoiseFloor(data, meta, gainDb)};
}

} // namespace

Value Calibration::asValue() const {
    Value out = Value::map();
    out.set("gain_db", Value::number(roundTo(gainDb, 1)));
    out.set("noise_dbfs_per_hz", Value::number(roundTo(noiseDbfsPerHz, 2)));
    out.set("rate_hz", Value::integer(static_cast<std::int64_t>(std::nearbyint(rateHz))));
    out.set("headroom_db", Value::number(roundTo(headroomDb, 1)));
    out.set("scatter_db", Value::number(roundTo(scatterDb, 2)));
    out.set("usable", Value::boolean(usable));
    out.set("scatter_limit_db", Value::number(kScatterLimitDb));
    out.set("headroom_miss", Value::string(headroomMiss));
    out.set("chosen_headroom_db", Value::number(roundTo(chosenHeadroomDb, 1)));
    out.set("headroom_target_db", Value::number(kPeakHeadroomDb));
    out.set("noise_profile", Value::string(profile.text()));
    std::vector<Value> noteList;
    for (const std::string& note : notes) {
        noteList.push_back(Value::string(note));
    }
    out.set("notes", Value::list(std::move(noteList)));
    std::vector<Value> stepList;
    for (const GainStep& s : steps) {
        Value step = Value::map();
        step.set("gain_db", Value::number(roundTo(s.gainDb, 1)));
        step.set("peak_dbfs", Value::number(roundTo(s.peakDbfs, 2)));
        step.set("headroom_db", Value::number(roundTo(s.headroomDb, 1)));
        step.set("rms_dbfs", Value::number(roundTo(s.rmsDbfs, 2)));
        step.set("clipped_percent", Value::number(roundTo(s.clippedFraction * 100.0, 3)));
        step.set("noise_dbfs_per_hz", Value::number(roundTo(s.noiseDbfsPerHz, 2)));
        stepList.push_back(std::move(step));
    }
    out.set("steps", Value::list(std::move(stepList)));
    std::vector<Value> runList;
    for (const double v : runs) {
        runList.push_back(Value::number(roundTo(v, 2)));
    }
    out.set("runs", Value::list(std::move(runList)));
    return out;
}

Calibration calibrate(Backend& backend, const core::Config& config, const CalibrationOptions& options) {
    const double rate = config.number("rx_sample_rate_hz");
    const auto say = [&](const std::string& text) {
        if (options.progress) {
            options.progress(text);
        }
    };
    Calibration result;
    result.rateHz = rate;
    double gain = 0.0;
    double headroom = 0.0;
    if (!options.gainDb) {
        std::string failure;
        for (const double g : options.gainsDb) {
            say("Verstärkung " + numtext::fixed(g, 0) + " dB");
            try {
                const auto [level, floor] = measureOnce(backend, config, rate, g, options.seconds);
                GainStep step;
                step.gainDb = backend.isPluto() ? g : backend.rxHardwaregainDb(); // a stick has a coarse table
                step.peakDbfs = level.peakDbfs;
                step.headroomDb = level.headroomDb();
                step.rmsDbfs = level.rmsDbfs;
                step.clippedFraction = level.clippedFraction;
                step.noiseDbfsPerHz = floor.dbfsPerHz;
                result.steps.push_back(step);
            } catch (const DeviceError& error) {
                log::warning(log::kRig, "Kalibrierung: " + numtext::fixed(g, 0) + " dB nicht messbar: " + error.what());
                failure = error.what();
            }
        }
        if (result.steps.empty() && !failure.empty()) {
            throw CalibrationFailed("Keine Messung möglich: " + failure);
        }
        const GainStep* chosen = nullptr;
        for (const GainStep& s : result.steps) {
            if (s.clipping()) {
                continue;
            }
            if (chosen == nullptr ||
                std::abs(s.headroomDb - kPeakHeadroomDb) < std::abs(chosen->headroomDb - kPeakHeadroomDb)) {
                chosen = &s;
            }
        }
        if (chosen == nullptr) {
            throw CalibrationFailed("Keine Verstärkung ohne Begrenzung: Der Eingang ist überfahren. "
                                    "Steht ein Dämpfungsglied zu wenig in der Kette?");
        }
        headroom = chosen->headroomDb;
        gain = chosen->gainDb;
        result.chosenHeadroomDb = headroom;
        if (headroom - kPeakHeadroomDb > 3.0) {
            result.headroomMiss = "weak";
            result.notes.push_back("Signal schwach: Bei " + numtext::fixed(gain, 0) + " dB Verstärkung bleiben " +
                                   numtext::fixed(headroom, 1) + " dB Luft (Ziel " +
                                   numtext::fixed(kPeakHeadroomDb, 0) + " dB). Empfang geht trotzdem.");
        } else if (kPeakHeadroomDb - headroom > 3.0) {
            result.headroomMiss = "strong";
            result.notes.push_back("Signal stark: Schon bei " + numtext::fixed(gain, 0) + " dB Verstärkung nur " +
                                   numtext::fixed(headroom, 1) + " dB Luft (Ziel " +
                                   numtext::fixed(kPeakHeadroomDb, 0) + " dB). Ein Dämpfungsglied hilft.");
        }
    } else {
        gain = *options.gainDb;
    }

    say("Rauschboden bei " + numtext::fixed(gain, 0) + " dB");
    const int runs = std::max(1, options.runs);
    std::vector<core::NoiseProfile> profiles;
    for (int run = 1; run <= runs; ++run) {
        try {
            const auto [level, floor] = measureOnce(backend, config, rate, gain, options.seconds);
            result.runs.push_back(floor.dbfsPerHz);
            if (!floor.profile.empty()) {
                profiles.push_back(floor.profile);
            }
            headroom = level.headroomDb();
            say("Lauf " + std::to_string(run) + " von " + std::to_string(options.runs) + ": " +
                numtext::fixed(floor.dbfsPerHz, 2) + " dBFS/Hz");
        } catch (const DeviceError& error) {
            throw CalibrationFailed("Lauf " + std::to_string(run) + " abgebrochen: " + error.what());
        }
    }
    result.gainDb = backend.isPluto() ? gain : backend.rxHardwaregainDb();
    result.headroomDb = headroom;
    result.noiseDbfsPerHz = dsp::npy::mean(result.runs);
    // The profile only if every run brought one on the same grid.
    if (!profiles.empty() && profiles.size() == result.runs.size()) {
        result.profile = profiles.front();
        bool same = true;
        for (std::size_t r = 1; r < profiles.size(); ++r) {
            same = same && profiles[r].db.size() == result.profile.db.size() &&
                   profiles[r].startHz == result.profile.startHz && profiles[r].stepHz == result.profile.stepHz;
        }
        if (same) {
            for (std::size_t k = 0; k < result.profile.db.size(); ++k) {
                double sum = 0.0;
                for (const core::NoiseProfile& p : profiles) {
                    sum += p.db[k];
                }
                result.profile.db[k] = sum / double(profiles.size());
            }
        } else {
            result.profile = {};
        }
    }
    if (result.runs.size() > 1) {
        const auto [low, high] = std::minmax_element(result.runs.begin(), result.runs.end());
        result.scatterDb = *high - *low;
    }
    result.usable = result.scatterDb <= kScatterLimitDb;
    if (!result.usable) {
        result.notes.push_back("Messung unruhig: Die Läufe streuen um " + numtext::fixed(result.scatterDb, 2) +
                               " dB (Grenze " + numtext::fixed(kScatterLimitDb, 1) +
                               " dB). Besser später noch einmal kalibrieren.");
    }
    return result;
}

Calibration calibrateDevice(const core::Config& config, const CalibrationOptions& options, bool synth) {
    std::unique_ptr<Backend> backend;
    if (synth || config.uri().rfind("synth:", 0) == 0) {
        backend = std::make_unique<SynthBackend>();
    } else {
        const bands::Reach reach = bands::reachOf(config.uri());
        if (const double lo = config.effectiveRxLoHz(); !reach.contains(lo)) {
            throw CalibrationFailed("Diese Messung braucht den QO-100-Transponder. Er liegt am Gerät bei " +
                                    numtext::fixed(lo / 1e6, 0) + " MHz, und dieses Radio empfängt nur " +
                                    reach.text() + ". Den Pegel stellen Sie hier unter „Pegel ohne Bake“ ein.");
        }
        backend = openBackend(config.uri(), 5.0, config.text("libiio_dir"));
        // Mute first, then the target state - like open_backend in Python.
        if (backend->isPluto()) {
            assertQuiet(*backend, config);
        }
    }
    bringUp(*backend, config);
    Calibration result = calibrate(*backend, config, options);
    backend->close();
    return result;
}

Value applyCalibration(const Value& values, const Calibration& result) {
    Value out = values;
    out.set("rx_gain_db", Value::number(roundTo(result.gainDb, 1)));
    out.set("rx_gain_mode", Value::string("manual"));
    out.set("noise_floor_dbfs_per_hz", Value::number(roundTo(result.noiseDbfsPerHz, 2)));
    out.set("noise_floor_gain_db", Value::number(roundTo(result.gainDb, 1)));
    out.set("noise_floor_rate_hz", Value::number(result.rateHz));
    out.set("noise_floor_profile", Value::string(result.profile.text()));
    return out;
}

} // namespace styxmtr::device
