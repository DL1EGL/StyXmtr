#include "app/console_face.h"

#include <QDateTime>
#include <QLocale>
#include <QString>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <sstream>

namespace styxmtr::app::console {

namespace {

// The key names used in the Logitech plugin (Catalog.cs), so the Keypad looks the
// same with and without Options+.
const std::map<std::string, std::string> kOps = {
    {"CPY", "A = B"},
    {"XCHG", "A ⇄ B"},
    {"TOGGLE", "A / B"},
    {"UP", "Step up"},
    {"DOWN", "Step down"},
    {"BAND_UP", "Band up"},
    {"BAND_DOWN", "Band down"},
    {"B_TO_A", "B = A"},
    {"BEACON_AUTO", "Beacon auto"},
    {"EQ_FLAT", "EQ flat"},
    {"MEM_UP", "Memory up"},
    {"MEM_DOWN", "Memory down"},
    {"TX_CAL", "QTOC"},
    {"TX_CAL_APPLY", "QTOC apply"},
    {"AF_UP", "AF UP"},
    {"AF_DOWN", "AF DOWN"},
    {"AF_SET1", "AF-Set 1"},
    {"AF_SET2", "AF-Set 2"},
    {"TUNE_SINE", "TX Tune sine"},
    {"TUNE_TWOTONE", "TX Tune two-tone"},
    {"TUNE_PULSE", "TX Tune pulse"},
    {"TUNE_NOISE", "TX Tune noise"},
    {"TUNE_SPEECH", "TX Tune speech"},
    {"REC", "Record"},
    {"REC_PLAY", "Play"},
    {"IQ_REC", "IQ Record"},
    {"IQ_PLAY", "IQ Play"},
    {"SHOW_BEACON", "Beacon sync"},
    {"SHOW_DETAIL", "Detail"},
    {"SHOW_MM", "MM beacon"},
    {"SHOW_SPLOT", "S-plot"},
    {"SHOW_AUDIO", "Audio"},
    {"SHOW_RX", "Receive"},
    {"SHOW_FREEDV", "FreeDV"},
    {"SHOW_MEMORY", "Memory"},
    {"SHOW_RECORDING", "Recording"},
    {"SHOW_TX", "Transmit"},
    {"SHOW_TUNE", "Tune"},
    {"SHOW_KEYER", "Voice Keyer"},
    {"SHOW_SCOPE", "Bandscope"},
    {"NEXT_DISPLAY", "Display"},
    {"NEXT_SECTION", "Section"},
    {"CLOCK_DATE", "Date"},
    {"CLOCK_UTC", "UTC"},
    {"CLOCK_LOCAL", "Local"},
};

// What the cycle keys show below their name: the open display or the open
// section, in English like all key images.
const std::map<std::string, std::string> kPanelNames = {
    {"beacon", "Beacon sync"},
    {"detail", "Detail"},
    {"mmbeacon", "MM beacon"},
    {"sMeter", "S-plot"},
    {"audioPanel", "Audio"},
    {"rxPanel", "Receive"},
    {"freedvPanel", "FreeDV"},
    {"memories", "Memory"},
    {"recordingPanel", "Recording"},
    {"txPanel", "Transmit"},
    {"tune", "Tune"},
    {"voiceKeyer", "Voice Keyer"},
    {"scopePanel", "Bandscope"},
    {"transcriptionPanel", "Transcription"},
    {"cwPanel", "CW decoder"},
    {"hamdrmPanel", "HamDRM"},
    {"altPanel", "ALT-Modem"},
};

const std::map<std::string, std::string> kSwitches = {
    {"MUTE", "AF mute"},
    {"NR", "NR"},
    {"ANF", "Auto-notch"},
    {"SQL", "Squelch"},
    {"RIT", "RIT"},
    {"XIT", "XIT"},
    {"SPLIT", "Split"},
    {"AUTO_RIT", "Auto-RIT"},
    {"AUTO_VFO", "Auto-VFO"},
    {"COMP", "Compressor"},
    {"CLIP_ENV", "Clip envelope"},
    {"RX_MUTE", "RX mute"},
    {"TX_TUNE", "TX tune"},
    {"MIC_MUTE", "Mic mute"},
    {"MIC_BOOST", "Mic +20 dB"},
    {"VOX", "VOX"},
    {"EQ", "EQ"},
    {"KEYER_REPEAT", "Keyer repeat"},
    {"ROGER", "Roger beep"},
    {"CW_ID", "CW ID"},
    {"QTOC_DECODE", "QTOC decode"},
};

const std::map<std::string, std::string> kChoices = {
    {"MODE", "Mode"},
    {"BAND", "Band"},
    {"FILTER", "Filter"},
    {"AGC", "HW AGC"},
    {"NR_MODE", "NR"},
    {"SQUELCH_MODE", "Squelch mode"},
    {"FM_DEVIATION", "FM deviation"},
    {"TBW", "TBW"},
    {"HIGHPASS", "High-pass"},
    {"ROGER_PEEP", "Roger peep"},
    {"TUNE_SIGNAL", "Tune signal"},
    {"SCOPE_SPAN", "Span"},
    {"SCOPE_MODE", "Scope mode"},
    {"SCOPE_EDGE", "Edges"},
    {"SCOPE_RESOLUTION", "Resolution"},
    {"SCOPE_SPEED", "Speed"},
    {"SCOPE_WINDOW", "Window"},
    {"SCOPE_PEAKS", "Peak"},
    {"SCOPE_ZOOM", "Zoom"},
};

std::string lookup(const std::map<std::string, std::string>& table, const std::string& name) {
    const auto it = table.find(name);
    return it != table.end() ? it->second : name;
}

std::string stepText(int hz) {
    if (hz <= 0) {
        return "–";
    }
    if (hz >= 1'000'000) {
        return std::to_string(hz / 1'000'000) + " MHz";
    }
    if (hz >= 1000) {
        return std::to_string(hz / 1000) + " kHz";
    }
    return std::to_string(hz) + " Hz";
}

// The key images are in English in every language, so the decimal separator is
// also the point: "145.500".
char decimalPoint() {
    return '.';
}

std::string upper(const QString& text) {
    return text.toUpper().toStdString();
}

} // namespace

long long memoryHz(const std::string& slots, int number) {
    std::istringstream in(slots);
    std::string entry;
    while (in >> entry) {
        const std::size_t first = entry.find(':');
        if (first == std::string::npos) {
            continue;
        }
        const std::size_t second = entry.find(':', first + 1);
        try {
            if (std::stoi(entry.substr(0, first)) == number) {
                return std::stoll(entry.substr(first + 1, second - first - 1));
            }
        } catch (...) {
            continue;
        }
    }
    return 0;
}

std::string memoryMHz(long long hz, char point) {
    const long long khz = (hz / 1000) % 1000;
    std::string three = std::to_string(khz);
    three.insert(0, 3 - three.size(), '0');
    return std::to_string(hz / 1'000'000) + point + three;
}

std::string keyLabel(const std::string& id) {
    const std::size_t colon = id.find(':');
    const std::string kind = id.substr(0, colon);
    const std::string arg = colon == std::string::npos ? std::string() : id.substr(colon + 1);
    if (id == "vfo_dyn") {
        return "VFO-DYN";
    }
    if (id == "vfo") {
        return "VFO";
    }
    if (id == "ptt_hold") {
        return "PTT";
    }
    if (id == "ptt_toggle") {
        return "PTT\nlatch";
    }
    if (id == "stepsize:up") {
        return "VFO STEP UP";
    }
    if (id == "stepsize:down") {
        return "VFO STEP DOWN";
    }
    if (kind == "vfo") {
        return "VFO " + arg;
    }
    if (kind == "op") {
        return lookup(kOps, arg);
    }
    if (kind == "switch") {
        return lookup(kSwitches, arg);
    }
    if (kind == "level") {
        return lookup(kChoices, arg);
    }
    if (kind == "step") {
        return "VFO " + stepText(std::stoi(arg));
    }
    if (kind == "mode") {
        return arg;
    }
    if (kind == "voice") {
        return arg == "stop" ? "Keyer stop" : "M" + arg;
    }
    if (kind == "memory") {
        return "Memory " + arg;
    }
    if (kind == "mr" || kind == "mr_audio") {
        return "MR" + arg;
    }
    if (kind == "mr_recall") {
        return "MR" + arg + " > VFO";
    }
    if (kind == "offset") {
        return arg + " offset";
    }
    return id;
}

std::string secondsText(double seconds, char point) {
    const long tenths = std::lround(std::max(seconds, 0.0) * 10.0);
    return std::to_string(tenths / 10) + point + std::to_string(tenths % 10) + " s";
}

bool transmitFunction(const std::string& id) {
    const std::size_t colon = id.find(':');
    const std::string kind = id.substr(0, colon);
    const std::string arg = colon == std::string::npos ? std::string() : id.substr(colon + 1);
    if (kind == "op") {
        const auto op = rigctld::vfoOps().find(arg);
        return op != rigctld::vfoOps().end() && rigctld::transmitAction(op->second);
    }
    if (kind == "switch" || kind == "level") {
        const rigctld::Control* c = rigctld::findControl(
            kind == "switch" ? rigctld::Control::Kind::Func : rigctld::Control::Kind::Level, arg);
        return arg == "SPLIT" || (c != nullptr && rigctld::transmitControl(c->key));
    }
    return id == "ptt_hold" || id == "ptt_toggle" || id == "offset:XIT" || kind == "voice";
}

Face faceOf(midi::Engine& engine, rigctld::RigPort& rig, const midi::Binding* binding) {
    Face face;
    if (binding == nullptr) {
        return face;
    }
    const std::string& id = binding->function;
    const std::size_t colon = id.find(':');
    const std::string kind = id.substr(0, colon);
    const std::string arg = colon == std::string::npos ? std::string() : id.substr(colon + 1);
    face.label = keyLabel(id);
    // Date and time: small at the top what it is, large the value, in English and
    // without a device. Minutes are enough: the key is redrawn when it changes.
    if (id == "op:CLOCK_DATE" || id == "op:CLOCK_UTC" || id == "op:CLOCK_LOCAL") {
        const QDateTime now = QDateTime::currentDateTime();
        const QLocale english = QLocale::c();
        face.tone = Tone::Off;
        if (id == "op:CLOCK_DATE") {
            face.title = "Date";
            face.label = english.toString(now.toUTC().date(), QStringLiteral("d MMM")).toStdString();
            face.value = english.toString(now.toUTC().date(), QStringLiteral("ddd yyyy")).toStdString();
        } else {
            const bool utc = id == "op:CLOCK_UTC";
            face.title = utc ? "UTC" : "Local";
            face.label = (utc ? now.toUTC() : now).toString(QStringLiteral("HH:mm")).toStdString();
        }
        return face;
    }
    if (kind == "memory" || (kind == "voice" && arg != "stop")) {
        face.title = kind == "memory" ? "Memory" : "Voice Keyer";
        face.label = "M" + arg; // also in gray without a device
    }
    if (kind == "mr" || kind == "mr_audio") {
        face.title = kind == "mr" ? "Memory RX" : "Audio";
    }
    if (!rig.reading().connected || (rig.receiveOnly() && transmitFunction(id))) {
        face.tone = Tone::Offline;
        return face;
    }
    face.tone = Tone::Off;
    const std::optional<bool> lit = engine.lit(*binding);
    const bool on = lit.value_or(false);

    // Whatever transmits while lit lights up red (as in the plugin).
    const bool sends = id == "ptt_hold" || id == "ptt_toggle" || id == "switch:TX_TUNE" || id == "op:TX_CAL" ||
                       id.rfind("op:TUNE_", 0) == 0 || id == "op:REC_PLAY" || (kind == "voice" && arg != "stop");
    if (id == "ptt_hold" || id == "ptt_toggle") {
        if (on) {
            face.label = "TX";
        } else if (engine.pttTimedOut()) {
            // The maximum transmit time that released it: "5 min", or seconds
            // if it is not whole minutes.
            const long long s = engine.pttMax().count();
            face.value = s % 60 == 0 ? std::to_string(s / 60) + " min" : std::to_string(s) + " s";
        }
    }
    if (id == "voice:stop") {
        const bool playing = rig.control("keyer/playing").toInt() != 0 || rig.control("keyer/recording").toInt() != 0;
        face.tone = playing ? Tone::OnAir : Tone::Off;
        return face;
    }
    if (lit) {
        face.tone = on ? (sends ? Tone::OnAir : Tone::On) : Tone::Off;
    }

    if (id == "stepsize:up" || id == "stepsize:down") {
        face.value = stepText(engine.vfoStepHz());
    } else if (id == "op:TOGGLE") {
        const QString vfo = rig.control("vfo/vfo").toString().toUpper();
        face.value = vfo.endsWith(QLatin1Char('B')) ? "B" : vfo.endsWith(QLatin1Char('A')) ? "A" : "–";
    } else if (id == "op:MEM_UP" || id == "op:MEM_DOWN") {
        const int active = rig.control("memory/active").toInt();
        face.value = active > 0 ? "M" + std::to_string(active) : "–";
    } else if (id == "op:REC" || id == "op:REC_PLAY" || id == "op:IQ_REC" || id == "op:IQ_PLAY") {
        // During recording the elapsed time, during playback the remaining time,
        // as in the Recording section.
        const std::string area = id.rfind("op:IQ_", 0) == 0 ? "iq/" : "record/";
        const bool rec = id == "op:REC" || id == "op:IQ_REC";
        if (rig.control(area + (rec ? "recording" : "playing")).toBool()) {
            const QString clock = rig.control(area + (rec ? "elapsed" : "left")).toString();
            face.value = clock.isEmpty() ? "0:00" : clock.toStdString();
        }
    } else if (id == "op:NEXT_DISPLAY" || id == "op:NEXT_SECTION") {
        const std::string open =
            rig.control(id == "op:NEXT_DISPLAY" ? "panel/current1" : "panel/current2").toString().toStdString();
        face.value = open.empty() ? "–" : lookup(kPanelNames, open);
    } else if (id == "op:AF_UP" || id == "op:AF_DOWN") {
        const QVariant af = rig.control("rx/af_gain");
        face.value = af.isValid() ? std::to_string(int(std::lround(af.toDouble()))) + " %" : "–";
    } else if (kind == "memory") {
        // "Memory" small, "M1" large, below it small the frequency like the
        // memory buttons above the waterfall; no frequency if the slot is empty.
        face.title = "Memory";
        face.label = "M" + arg;
        const long long hz = memoryHz(rig.control("memory/slots").toString().toStdString(), std::stoi(arg));
        if (hz > 0) {
            face.value = memoryMHz(hz, decimalPoint());
        }
    } else if (kind == "mr_audio") {
        face.value = on ? "ON" : "OFF";
    } else if (kind == "mr" || kind == "mr_recall") {
        // The frequency the receiver holds; none if it is empty.
        const QVariantMap receiver = rig.control("mr/" + arg).toMap();
        const double hz = receiver.value(QStringLiteral("hz")).toDouble();
        if (hz > 0.0) {
            face.value = memoryMHz(std::llround(hz), decimalPoint());
        }
    } else if (kind == "voice") {
        // "Voice Keyer" small, "M1" large, below it small the length of the recording.
        face.title = "Voice Keyer";
        face.label = "M" + arg;
        const int slot = std::stoi(arg);
        for (const QVariant& entry : rig.control("keyer/slots").toList()) {
            const QVariantMap m = entry.toMap();
            if (m.value(QStringLiteral("slot")).toInt() == slot && m.value(QStringLiteral("filled")).toBool()) {
                face.value = secondsText(m.value(QStringLiteral("seconds")).toDouble(), decimalPoint());
            }
        }
    } else if (kind == "level") {
        // A selection on a key: each press moves one step on, the value below.
        const rigctld::Control* c = rigctld::findControl(rigctld::Control::Kind::Level, arg);
        const QVariant value = c != nullptr ? rig.control(c->key) : QVariant();
        face.value = value.isValid() ? upper(value.toString()) : "–";
    }
    return face;
}

} // namespace styxmtr::app::console
