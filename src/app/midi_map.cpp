#include "app/midi_map.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace styxmtr::app::midi {

namespace {

// The names of the user interface mapped to the names at the rigctld output.
const std::map<std::string, std::string> kLevelLabels = {
    {"AF", "Lautstärke"},
    {"RF", "HF-Verstärkung"},
    {"SQL", "Rauschsperre"},
    {"NR", "NR-Level"},
    {"AGC", "AGC"},
    {"RFPOWER", "Leistung"},
    {"MICGAIN", "Mikrofon"},
    {"COMP", "Kompression"},
    {"VOXDELAY", "VOX-Delay"},
    {"ANTIVOX", "Anti-VOX"},
    {"MODE", "Betriebsart"},
    {"BAND", "Band"},
    {"FILTER", "Filter"},
    {"FILTER_WIDTH", "Filterbreite"},
    {"NR_MODE", "NR-Art"},
    {"SQUELCH_MODE", "Squelch-Art"},
    {"FM_DEVIATION", "FM-Hub"},
    {"POWER_MAX", "Höchstleistung"},
    {"CLIP", "Clipping"},
    {"TBW", "TBW"},
    {"PRESENCE", "Präsenz"},
    {"HIGHPASS", "Hochpass"},
    {"RX_MUTE_DEPTH", "Mute-Tiefe"},
    {"ROGER_PEEP", "Roger-Peep-Art"},
    {"ROGER_LEVEL", "Roger-Peep-Pegel"},
    {"CW_ID_LEVEL", "CW-ID-Pegel"},
    {"TUNE_SIGNAL", "Tune-Signal"},
    {"TUNE_POWER", "Tune-PWR"},
    {"VOX_THRESHOLD", "VOX-Schwelle"},
    {"EQ_LOWCUT", "EQ Low Cut"},
    {"KEYER_PAUSE", "Voice-Keyer-Pause"},
    {"SCOPE_MODE", "Scope-Modus"},
    {"SCOPE_SPAN", "Span"},
    {"SCOPE_EDGE", "Kanten"},
    {"SCOPE_REF", "Ref.-Pegel"},
    {"SCOPE_RANGE", "Umfang"},
    {"SCOPE_RESOLUTION", "Auflösung"},
    {"SCOPE_SPEED", "Speed"},
    {"SCOPE_WINDOW", "Fenster"},
    {"SCOPE_PEAKS", "Peak"},
    {"SCOPE_ZOOM", "Zoom"},
    {"SCOPE_ZOOM_POS", "Zoom-Lage"},
};

const std::map<std::string, std::string> kSwitchLabels = {
    {"NR", "NR"},
    {"ANF", "Auto-Notch"},
    {"SQL", "Squelch"},
    {"MUTE", "AF Mute"},
    {"COMP", "Kompressor"},
    {"VOX", "VOX"},
    {"RIT", "RIT"},
    {"XIT", "XIT"},
    {"AUTO_RIT", "Auto-RIT"},
    {"AUTO_VFO", "Auto-VFO"},
    {"TX_TUNE", "TX-Tune"},
    {"CLIP_ENV", "Clip auf Hüllkurve"},
    {"RX_MUTE", "RX-Mute"},
    {"MIC_BOOST", "Mic +20 dB"},
    {"MIC_MUTE", "Mic-Mute"},
    {"EQ", "EQ"},
    {"KEYER_REPEAT", "Voice-Keyer Wiederholen"},
    {"ROGER", "Roger-Peep"},
    {"CW_ID", "CW-ID"},
    {"QTOC_DECODE", "QTOC-Decode"},
};

const std::map<std::string, std::string> kOpLabels = {
    {"CPY", "A = B"},
    {"XCHG", "A ⇄ B"},
    {"TOGGLE", "VFO A/B"},
    {"UP", "Schritt höher"},
    {"DOWN", "Schritt tiefer"},
    {"BAND_UP", "Band auf"},
    {"BAND_DOWN", "Band ab"},
    {"B_TO_A", "B = A"},
    {"BEACON_AUTO", "Bake automatisch"},
    {"EQ_FLAT", "EQ flach"},
    {"MEM_UP", "Speicher auf"},
    {"MEM_DOWN", "Speicher ab"},
    {"TX_CAL", "QTOC senden"},
    {"TX_CAL_APPLY", "QTOC Apply"},
    {"AF_UP", "Lautstärke +5 %"},
    {"AF_DOWN", "Lautstärke −5 %"},
    {"AF_SET1", "AF-Set 1"},
    {"AF_SET2", "AF-Set 2"},
    {"TUNE_SINE", "Tune 1000-Hz-Ton"},
    {"TUNE_TWOTONE", "Tune zwei Töne"},
    {"TUNE_PULSE", "Tune Pulston"},
    {"TUNE_NOISE", "Tune Rauschen"},
    {"TUNE_SPEECH", "Tune Sprachrauschen"},
    {"REC", "Record"},
    {"REC_PLAY", "Play"},
    {"IQ_REC", "IQ Record"},
    {"IQ_PLAY", "IQ Play"},
    {"SHOW_BEACON", "Baken-Sync."},
    {"SHOW_DETAIL", "Detail"},
    {"SHOW_MM", "MM-Bake"},
    {"SHOW_SPLOT", "S-Plot"},
    {"SHOW_AUDIO", "Audio"},
    {"SHOW_RX", "Empfang"},
    {"SHOW_FREEDV", "FreeDV"},
    {"SHOW_MEMORY", "Memory"},
    {"SHOW_RECORDING", "Recording"},
    {"SHOW_TX", "Senden"},
    {"SHOW_TUNE", "Tune"},
    {"SHOW_KEYER", "Voice-Keyer"},
    {"SHOW_SCOPE", "Bandscope"},
    {"NEXT_DISPLAY", "Anzeigen durchschalten"},
    {"NEXT_SECTION", "Bereiche durchschalten"},
    {"CLOCK_DATE", "Datum"},
    {"CLOCK_UTC", "Uhrzeit UTC"},
    {"CLOCK_LOCAL", "Ortszeit"},
};

std::string groupOf(const std::string& key) {
    const std::string area = key.substr(0, key.find('/'));
    if (area == "rx") {
        return "Empfang";
    }
    if (area == "tx") {
        return "Senden";
    }
    if (area == "mic" || area == "vox" || area == "eq" || area == "peep") {
        return "Audio";
    }
    if (area == "scope") {
        return "Scope";
    }
    if (area == "keyer") {
        return "Voice-Keyer";
    }
    if (area == "tune") {
        return "Tune";
    }
    return "VFO";
}

std::string labelOf(const std::map<std::string, std::string>& labels, const std::string& name) {
    const auto it = labels.find(name);
    if (it != labels.end()) {
        return it->second;
    }
    if (name.rfind("EQ_", 0) == 0) {
        return "EQ Band " + name.substr(3);
    }
    return name;
}

std::string stepLabel(int hz) {
    if (hz >= 1'000'000) {
        return std::to_string(hz / 1'000'000) + " MHz";
    }
    if (hz >= 1000) {
        return std::to_string(hz / 1000) + " kHz";
    }
    return std::to_string(hz) + " Hz";
}

std::vector<Function> buildFunctions() {
    std::vector<Function> out;
    const auto add = [&out](std::string id, std::string label, std::string group, bool button, bool relative,
                            bool absolute) {
        out.push_back({std::move(id), std::move(label), std::move(group), button, relative, absolute});
    };
    // VFO first: the most important function on a rotary encoder.
    add("vfo_dyn", "VFO-DYN (1 Hz bis 1 kHz nach Drehtempo)", "VFO", false, true, true);
    add("vfo", "VFO (eigener Schritt)", "VFO", false, true, true);
    add("stepsize:up", "VFO STEP UP", "VFO", true, false, false);
    add("stepsize:down", "VFO STEP DOWN", "VFO", true, false, false);
    add("ptt_hold", "PTT (halten)", "Senden", true, false, false);
    add("ptt_toggle", "PTT (rastend)", "Senden", true, false, false);
    add("vfo:A", "VFO A", "VFO", true, false, false);
    add("vfo:B", "VFO B", "VFO", true, false, false);
    add("offset:RIT", "RIT-Ablage", "VFO", false, true, true);
    add("offset:XIT", "XIT-Ablage", "VFO", false, true, true);
    add("switch:SPLIT", "Split", "VFO", true, false, false);
    for (const auto& [name, action] : rigctld::vfoOps()) {
        if (name == "TO_VFO" || name == "MEM_STORE") {
            continue; // need E; the memory keys are listed individually below
        }
        const std::string group = name == "EQ_FLAT"                                                  ? "Audio"
                                  : name == "BEACON_AUTO"                                            ? "Scope"
                                  : name.rfind("MEM_", 0) == 0                                       ? "Speicher"
                                  : name.rfind("AF_SET", 0) == 0                                     ? "Audio"
                                  : name.rfind("AF_", 0) == 0                                        ? "Empfang"
                                  : name.rfind("TUNE_", 0) == 0 || name.rfind("TX_CAL", 0) == 0      ? "Tune"
                                  : name == "REC" || name == "REC_PLAY" || name.rfind("IQ_", 0) == 0 ? "Recording"
                                  : name.rfind("SHOW_", 0) == 0 || name.rfind("NEXT_", 0) == 0       ? "Bereiche"
                                  : name.rfind("CLOCK_", 0) == 0                                     ? "Uhr"
                                                                                                     : "VFO";
        add("op:" + name, labelOf(kOpLabels, name), group, true, false, false);
    }
    for (int hz = 1; hz <= 100'000'000; hz *= 10) {
        add("step:" + std::to_string(hz), "Schritt " + stepLabel(hz), "VFO", true, false, false);
    }
    for (const char* mode :
         {"USB", "LSB", "CW", "CW-R", "USB-D", "LSB-D", "CW-D", "CW-R-D", "AM", "FM", "WFM", "RADE", "RADE2"}) {
        add(std::string("mode:") + mode, std::string("Betriebsart ") + mode, "Betriebsart", true, false, false);
    }
    for (const rigctld::Control& c : rigctld::controls()) {
        if (c.readOnly) {
            continue;
        }
        if (c.kind == rigctld::Control::Kind::Func) {
            add("switch:" + c.name, labelOf(kSwitchLabels, c.name), groupOf(c.key), true, false, false);
            continue;
        }
        const bool choice = c.type == rigctld::Control::Type::Choice;
        add("level:" + c.name, labelOf(kLevelLabels, c.name), groupOf(c.key), choice, true, true);
    }
    for (int slot = 1; slot <= 8; ++slot) {
        add("voice:" + std::to_string(slot), "Voice-Keyer M" + std::to_string(slot), "Voice-Keyer", true, false, false);
    }
    add("voice:stop", "Voice-Keyer Stopp", "Voice-Keyer", true, false, false);
    for (int key = 1; key <= 10; ++key) {
        add("memory:" + std::to_string(key), "Speicher " + std::to_string(key), "Speicher", true, false, false);
    }
    for (int key = 1; key <= 10; ++key) {
        add("store:" + std::to_string(key), "Speicher " + std::to_string(key) + " ablegen", "Speicher", true, false,
            false);
    }
    // The memory receivers have a storage of their own, apart from the memory keys.
    for (int n = 1; n <= 8; ++n) {
        const std::string slot = std::to_string(n);
        add("mr:" + slot, "MR" + slot + " an/aus (lang: Ton halten)", "Memory-Receiver", true, false, false);
        add("mr_store:" + slot, "VFO > MR" + slot, "Memory-Receiver", true, false, false);
        add("mr_recall:" + slot, "MR" + slot + " > VFO", "Memory-Receiver", true, false, false);
    }
    return out;
}

bool pressedOf(const Message& message) {
    return message.kind == Kind::Note || message.kind == Kind::Console ? message.pressed : message.value >= 64;
}

// A button of the console (rotary encoders report steps, buttons value 0).
bool consoleButton(const Message& message) {
    return message.kind == Kind::Console && message.value == 0;
}

QVariant snapped(double value, double low, double high, double step) {
    if (step > 0.0) {
        value = low + std::round((value - low) / step) * step;
    }
    value = std::clamp(value, low, high);
    if (step >= 1.0 && std::floor(step) == step && std::floor(low) == low) {
        return QVariant(static_cast<int>(std::llround(value)));
    }
    return QVariant(value);
}

double fraction(const Message& message) {
    return message.kind == Kind::PitchBend ? message.value / 16383.0 : message.value / 127.0;
}

} // namespace

std::optional<Message> parse(const std::vector<unsigned char>& bytes) {
    if (bytes.size() < 3) {
        return std::nullopt;
    }
    Message m;
    m.channel = (bytes[0] & 0x0F) + 1;
    switch (bytes[0] & 0xF0) {
    case 0x90:
        m.kind = Kind::Note;
        m.number = bytes[1] & 0x7F;
        m.value = bytes[2] & 0x7F;
        m.pressed = m.value > 0;
        return m;
    case 0x80:
        m.kind = Kind::Note;
        m.number = bytes[1] & 0x7F;
        m.value = 0;
        m.pressed = false;
        return m;
    case 0xB0:
        m.kind = Kind::Control;
        m.number = bytes[1] & 0x7F;
        m.value = bytes[2] & 0x7F;
        return m;
    case 0xE0:
        m.kind = Kind::PitchBend;
        m.number = 0;
        m.value = (bytes[1] & 0x7F) | ((bytes[2] & 0x7F) << 7);
        return m;
    default:
        return std::nullopt;
    }
}

Element elementOf(const Message& message) {
    if (message.kind == Kind::Console) {
        // Channel = page of the display keys; all other elements page 1.
        return Element{Kind::Console, std::max(1, message.channel), message.number};
    }
    return Element{message.kind, message.channel, message.kind == Kind::PitchBend ? 0 : message.number};
}

std::string describe(const Element& e) {
    const std::string channel = ", Kanal " + std::to_string(e.channel);
    switch (e.kind) {
    case Kind::Note:
        return "Note " + std::to_string(e.number) + channel;
    case Kind::PitchBend:
        return "Pitch Bend" + channel;
    case Kind::Console:
        return "Konsole " + std::to_string(e.number) + (e.channel > 1 ? ", Seite " + std::to_string(e.channel) : "");
    default:
        return "CC " + std::to_string(e.number) + channel;
    }
}

std::string modeName(Mode mode) {
    switch (mode) {
    case Mode::Button:
        return "button";
    case Mode::Absolute:
        return "absolute";
    case Mode::TwosComplement:
        return "twos";
    case Mode::Offset64:
        return "offset64";
    case Mode::Delta:
        return "delta";
    default:
        return "signbit";
    }
}

std::optional<Mode> modeFromName(const std::string& name) {
    for (Mode m : {Mode::Button, Mode::Absolute, Mode::TwosComplement, Mode::Offset64, Mode::SignBit, Mode::Delta}) {
        if (modeName(m) == name) {
            return m;
        }
    }
    return std::nullopt;
}

bool isRelative(Mode mode) {
    return mode == Mode::TwosComplement || mode == Mode::Offset64 || mode == Mode::SignBit || mode == Mode::Delta;
}

int relativeSteps(Mode mode, int value) {
    switch (mode) {
    case Mode::Delta:
        return value;
    case Mode::TwosComplement:
        return value < 64 ? value : value - 128;
    case Mode::Offset64:
        return value - 64;
    case Mode::SignBit:
        return value < 64 ? value : -(value - 64);
    default:
        return 0;
    }
}

Mode detectMode(Kind kind, const std::vector<int>& values) {
    if (kind == Kind::Note) {
        return Mode::Button;
    }
    if (kind == Kind::Console) {
        // Buttons come with value 0, rotary encoders never do.
        return std::any_of(values.begin(), values.end(), [](int v) { return v != 0; }) ? Mode::Delta : Mode::Button;
    }
    if (kind == Kind::PitchBend || values.empty()) {
        return Mode::Absolute;
    }
    if (std::all_of(values.begin(), values.end(), [](int v) { return v == 0 || v == 127; })) {
        return Mode::Button;
    }
    // An absolute knob delivers many different, steadily rising values;
    // a relative one repeats small values (one detent = the same value).
    const std::set<int> distinct(values.begin(), values.end());
    const bool rising = std::is_sorted(values.begin(), values.end()) && distinct.size() == values.size();
    if (values.size() >= 3 && rising && distinct.size() >= 3) {
        return Mode::Absolute;
    }
    const auto all = [&values](int low, int high) {
        return std::all_of(values.begin(), values.end(), [=](int v) { return v >= low && v <= high; });
    };
    if (all(1, 15) || all(113, 127)) {
        return Mode::TwosComplement;
    }
    if (all(65, 79) || all(49, 63)) {
        return Mode::Offset64;
    }
    return Mode::Absolute;
}

const std::vector<Function>& functions() {
    static const std::vector<Function> table = buildFunctions();
    return table;
}

const Function* findFunction(const std::string& id) {
    for (const Function& f : functions()) {
        if (f.id == id) {
            return &f;
        }
    }
    return nullptr;
}

bool fits(const Function& function, Mode mode) {
    if (mode == Mode::Button) {
        return function.button;
    }
    if (mode == Mode::Absolute) {
        return function.absolute;
    }
    return function.relative;
}

// -- Mapping --------------------------------------------------------------------

namespace {

// VFO-DYN (like StepSelector in the Logitech plugin): step per detent according
// to the turning speed, measured in detents per second over the last 200 ms.
// The thresholds are estimated for MIDI rotary encoders with 24 to 32 detents
// per revolution and not yet verified on the device.
struct DynStage {
    double rate; // from this many detents per second upwards
    int stepHz;
};
constexpr DynStage kDynCurve[] = {{0.0, 1}, {15.0, 10}, {35.0, 100}, {70.0, 1000}};
constexpr double kDynWindowS = 0.2;
// The step only gets smaller once the knob has been turned more slowly for this
// long, and only below 60 % of its entry threshold - otherwise it oscillates while cranking.
constexpr std::chrono::milliseconds kDynHoldDown{600};
constexpr double kDynKeepFraction = 0.6;

int dynStepFor(double rate) {
    int step = kDynCurve[0].stepHz;
    for (const DynStage& s : kDynCurve) {
        if (rate >= s.rate) {
            step = s.stepHz;
        }
    }
    return step;
}

double dynKeepRate(int stepHz) {
    for (const DynStage& s : kDynCurve) {
        if (s.stepHz == stepHz) {
            return s.rate * kDynKeepFraction;
        }
    }
    return 0.0;
}

int dynKeepStepFor(double rate, int below) {
    int step = kDynCurve[0].stepHz;
    for (const DynStage& s : kDynCurve) {
        if (s.stepHz < below && rate >= s.rate * kDynKeepFraction) {
            step = s.stepHz;
        }
    }
    return step;
}

// Buttons with a long press: memories (short = recall, long = store) and voice
// keyer M1 to M8 (short = play, long = record). They trigger only on release.
// Buttons with short and long: memories (recall/store), voice keyer (play/
// record), RIT and XIT (toggle/offset to 0 like the button in StyXmtr), memory
// receivers (on or off/hold the audio).
bool isLongKey(const std::string& function) {
    return function.rfind("memory:", 0) == 0 || (function.rfind("voice:", 0) == 0 && function != "voice:stop") ||
           function.rfind("mr:", 0) == 0 || function == "switch:RIT" || function == "switch:XIT";
}

std::string argOf(const std::string& function) {
    return function.substr(function.find(':') + 1);
}

} // namespace

int Engine::nextStepSize(int current, bool up) {
    constexpr int kLowest = 1;
    constexpr int kHighest = 100'000'000;
    int step = kLowest;
    if (up) {
        while (step <= current && step < kHighest) {
            step *= 10;
        }
        return step;
    }
    while (step * 10 < current && step < kHighest) {
        step *= 10;
    }
    return step;
}

std::int64_t Engine::tuneTarget(std::int64_t hz, int steps, int stepHz) {
    if (steps == 0 || stepHz <= 0) {
        return hz;
    }
    const double raster = steps > 0 ? std::floor(double(hz) / stepHz) : std::ceil(double(hz) / stepHz);
    return std::llround((raster + steps) * double(stepHz));
}

std::chrono::milliseconds Engine::repeatInterval(const std::string& function) {
    using std::chrono::milliseconds;
    // As on the keypad (KeyActions.RepeatMs in the Logitech plugin).
    if (function == "op:UP" || function == "op:DOWN") {
        return milliseconds(100);
    }
    if (function == "op:AF_UP" || function == "op:AF_DOWN") {
        return milliseconds(150);
    }
    if (function == "op:MEM_UP" || function == "op:MEM_DOWN" || function == "stepsize:up" ||
        function == "stepsize:down") {
        return milliseconds(400);
    }
    if (function == "op:BAND_UP" || function == "op:BAND_DOWN") {
        return milliseconds(500);
    }
    return milliseconds(0);
}

void Engine::bind(const Binding& binding) {
    releaseAll();
    bindings_.erase(std::remove_if(bindings_.begin(), bindings_.end(),
                                   [&](const Binding& b) { return b.element == binding.element; }),
                    bindings_.end());
    bindings_.push_back(binding);
}

void Engine::unbind(std::size_t index) {
    releaseAll();
    if (index < bindings_.size()) {
        bindings_.erase(bindings_.begin() + std::ptrdiff_t(index));
    }
}

void Engine::setMode(std::size_t index, Mode mode) {
    releaseAll();
    if (index < bindings_.size()) {
        bindings_[index].mode = mode;
    }
}

void Engine::learn(const std::string& function) {
    releaseAll(); // learning never transmits, not even a PTT that is still held
    learnFunction_ = function;
    learnElement_.reset();
    learnValues_.clear();
}

void Engine::cancelLearn() {
    learnFunction_.clear();
    learnElement_.reset();
    learnValues_.clear();
}

void Engine::releaseAll() {
    held_.clear();
    if (ptt_ || pttLatched_) {
        ptt_ = false;
        pttLatched_ = false;
        rig_.setPtt(false);
    }
}

void Engine::feed(const Message& message, Clock::time_point now) {
    if (learning()) {
        // Learning never transmits: the message belongs to learning only.
        const Element element = elementOf(message);
        if (message.kind == Kind::Note || consoleButton(message)) {
            if (message.pressed) {
                learnElement_ = element;
                learnValues_ = {message.value};
                finishLearn();
            }
            return;
        }
        if (!learnElement_) {
            learnElement_ = element;
            learnSince_ = now;
        }
        if (*learnElement_ == element) {
            learnValues_.push_back(message.value);
        }
        return;
    }
    const Element element = elementOf(message);
    auto touched = std::find_if(touched_.begin(), touched_.end(),
                                [&](const auto& entry) { return entry.first == element; });
    if (touched == touched_.end()) {
        touched_.emplace_back(element, now);
    } else {
        touched->second = now;
    }
    for (const Binding& binding : bindings_) {
        if (binding.element == element) {
            run(binding, message, now);
            return;
        }
    }
}

void Engine::tick(Clock::time_point now) {
    if (learning() && learnElement_ && now - learnSince_ >= kLearnWindow) {
        finishLearn();
    }
    const bool limited = pttMax_.count() > 0;
    if (ptt_ && limited && now - pttSince_ >= pttMax_) {
        // At most pttMax_ in one go, even if the release never arrives.
        held_.erase(
            std::remove_if(held_.begin(), held_.end(), [](const Held& h) { return h.binding.function == "ptt_hold"; }),
            held_.end());
        ptt_ = false;
        pttTimedOut_ = true;
        rig_.setPtt(false);
    }
    // Latching PTT: if the rig switches off by itself (TX guard after 900 s), the
    // next press would otherwise not key but only clear the flag. Without a report
    // of transmitting after 2 s, keying counts as failed.
    if (pttLatched_ && limited && now - latchSince_ >= pttMax_) {
        // Latching too: the same maximum, then receive.
        pttLatched_ = false;
        latchSeen_ = false;
        pttTimedOut_ = true;
        rig_.setPtt(false);
    }
    if (pttLatched_) {
        const bool tx = rig_.reading().tx.value_or(false);
        if (tx) {
            latchSeen_ = true;
        } else if (latchSeen_ || now - latchSince_ >= kLatchConfirm) {
            pttLatched_ = false;
            latchSeen_ = false;
        }
    }
    // VFO-DYN of the console: once released, the step falls level by level.
    if (consoleDyn_.fall(now)) {
        dynStep_ = consoleDyn_.stepHz();
    }
    if (const std::string line = consoleDyn_.gesture(); !line.empty() && onLog) {
        onLog(line);
    }
    // fire() does not change held_; the reference stays valid.
    for (std::size_t i = 0; i < held_.size(); ++i) {
        Held& h = held_[i];
        if (now - h.since < kHoldDelay) {
            continue;
        }
        if (isLongKey(h.binding.function)) {
            if (!h.stored) {
                h.stored = true;
                storeLong(h.binding);
            }
            continue;
        }
        const std::chrono::milliseconds interval = repeatInterval(h.binding.function);
        if (interval.count() > 0 && now - h.last >= interval) {
            h.last = now;
            const Binding binding = h.binding;
            fire(binding);
        }
    }
}

void Engine::finishLearn() {
    const Function* function = findFunction(learnFunction_);
    if (function == nullptr || !learnElement_) {
        cancelLearn();
        return;
    }
    Mode mode = detectMode(learnElement_->kind, learnValues_);
    if (!fits(*function, mode)) {
        // If the kind does not fit, StyXmtr takes the next best one of the function.
        const Mode relative = learnElement_->kind == Kind::Console ? Mode::Delta : Mode::TwosComplement;
        mode = function->button ? Mode::Button : function->relative ? relative : Mode::Absolute;
    }
    const Binding binding{learnFunction_, *learnElement_, mode};
    cancelLearn();
    bind(binding);
    if (onLearned) {
        onLearned(binding);
    }
}

// VFO tunes with this step (like RigLink.StepForVfo in the plugin): the
// remembered one, unless someone has chosen something other than 1 Hz in StyXmtr itself.
int Engine::stepForVfo() {
    const int shown = rig_.control("radio/step").toInt();
    if (shown > 0 && (vfoStepHz_ <= 0 || (shown != 1 && shown != vfoStepHz_))) {
        vfoStepHz_ = shown;
    }
    return vfoStepHz_;
}

// Set StyXmtr's step (underline) if it is not already in effect.
void Engine::showStep(int hz) {
    if (hz > 0 && rig_.control("radio/step").toInt() != hz) {
        rig_.setControl("radio/step", QVariant(hz));
    }
}

void Engine::tuneBy(int steps, int stepHz) {
    const rigctld::Reading reading = rig_.reading();
    if (!reading.connected || !reading.freqHz || *reading.freqHz <= 0 || steps == 0) {
        return;
    }
    rig_.setFrequency(tuneTarget(*reading.freqHz, steps, stepHz));
    rig_.tunedByStep(stepHz);
}

int Engine::dynNext(int steps, Clock::time_point now) {
    if (steps == 0) {
        return dynStep_;
    }
    const int direction = steps > 0 ? 1 : -1;
    if (direction != dynDirection_) {
        // Turning back means searching for the spot: finest step at once.
        dynRecent_.clear();
        dynDirection_ = direction;
        dynStep_ = kDynCurve[0].stepHz;
        dynConfirmed_ = now;
    }
    dynRecent_.emplace_back(now, std::abs(steps));
    const auto window = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(kDynWindowS));
    dynRecent_.erase(std::remove_if(dynRecent_.begin(), dynRecent_.end(),
                                    [&](const auto& entry) { return now - entry.first > window; }),
                     dynRecent_.end());
    int sum = 0;
    for (const auto& entry : dynRecent_) {
        sum += entry.second;
    }
    const double rate = sum / kDynWindowS;
    const int wanted = dynStepFor(rate);
    if (wanted >= dynStep_ || rate >= dynKeepRate(dynStep_)) {
        dynStep_ = std::max(wanted, dynStep_);
        dynConfirmed_ = now;
    } else if (now - dynConfirmed_ > kDynHoldDown) {
        dynStep_ = dynKeepStepFor(rate, dynStep_);
        dynConfirmed_ = now;
    }
    return dynStep_;
}

void Engine::setPtt(bool on, Clock::time_point now) {
    if (on) {
        pttTimedOut_ = false;
        if (rig_.setPtt(true).empty()) {
            ptt_ = true;
            pttSince_ = now;
        }
        return;
    }
    if (ptt_) {
        ptt_ = false;
        rig_.setPtt(false);
    }
}

void Engine::run(const Binding& binding, const Message& message, Clock::time_point now) {
    const std::string& id = binding.function;

    if (binding.mode == Mode::Button) {
        button(binding, pressedOf(message), now);
        return;
    }

    // How many detents (relative); absolute knobs on the VFO: change = detents.
    int steps = 0;
    const bool vfo = id == "vfo" || id == "vfo_dyn";
    if (isRelative(binding.mode)) {
        steps = relativeSteps(binding.mode, message.value);
    } else if (binding.mode == Mode::Absolute && vfo) {
        const Element element = binding.element;
        auto it = std::find_if(lastAbsolute_.begin(), lastAbsolute_.end(),
                               [&](const auto& entry) { return entry.first == element; });
        if (it == lastAbsolute_.end()) {
            lastAbsolute_.emplace_back(element, message.value);
            return; // first value: only remember it
        }
        steps = message.value - it->second;
        it->second = message.value;
    }

    if (id == "vfo") {
        // One detent = one step of VFO; the underline in StyXmtr jumps there
        // (after VFO-DYN it was on 1 Hz).
        const int step = stepForVfo();
        showStep(step);
        const int count = std::min(std::abs(steps), 50);
        for (int i = 0; i < count; ++i) {
            rig_.act(steps > 0 ? "tune_up" : "tune_down", {});
        }
        return;
    }
    if (id == "vfo_dyn" && binding.element.kind == Kind::Console) {
        // Console: the device's counter, levels as in plugin 0.48.
        if (message.value == 0) {
            return;
        }
        stepForVfo(); // remember the step of VFO before the underline changes
        showStep(1);  // underline on 1 Hz: VFO-DYN tunes
        dynStep_ = consoleDyn_.next(message.value, now);
        const int detents = consoleDyn_.detents(message.value);
        if (detents != 0) {
            tuneBy(std::clamp(detents, -50, 50), dynStep_);
        }
        return;
    }
    if (id == "vfo_dyn") {
        if (steps == 0) {
            return;
        }
        if (now - dynLast_ > kDynRest) {
            // After a pause, back to finest.
            dynRecent_.clear();
            dynDirection_ = 0;
            dynStep_ = kDynCurve[0].stepHz;
        }
        dynLast_ = now;
        stepForVfo(); // remember the step of VFO before the underline changes
        showStep(1);  // underline on 1 Hz: VFO-DYN tunes
        const int step = dynNext(steps, now);
        tuneBy(std::clamp(steps, -50, 50), step);
        return;
    }
    adjust(binding, message, steps);
}

// Buttons: press and release. Most trigger on press and repeat while held where
// that makes sense; memory keys and voice keyer M1-M8 trigger only on release
// (short = recall/play, long = store/record), PTT transmits only while held.
void Engine::button(const Binding& binding, bool pressed, Clock::time_point now) {
    const std::string& id = binding.function;
    const auto heldIt = std::find_if(held_.begin(), held_.end(),
                                     [&](const Held& h) { return h.binding.element == binding.element; });
    if (!pressed) {
        if (heldIt == held_.end()) {
            return;
        }
        const Held h = *heldIt;
        held_.erase(heldIt);
        if (id == "ptt_hold") {
            setPtt(false, now);
        } else if (isLongKey(id) && !h.stored) {
            // The hold time decides, not whether tick() came in between: under
            // load, press and release sometimes arrive together.
            if (now - h.since >= kHoldDelay) {
                storeLong(binding);
            } else {
                fire(binding); // short press: recall or play
            }
        }
        return;
    }
    if (heldIt != held_.end()) {
        return; // already down (duplicate Note On): do not trigger anything twice
    }
    if (id == "ptt_hold") {
        held_.push_back({binding, now, now, false});
        setPtt(true, now);
        return;
    }
    if (id == "ptt_toggle") {
        // Latching: if the rig is transmitting it goes to receive, otherwise to
        // transmit - like the PTT button in StyXmtr. The maximum transmit time
        // counts from here, like with the hold PTT.
        // pttLatched_ first: the rig's display comes one cycle later.
        if (pttLatched_ || rig_.reading().tx.value_or(false)) {
            pttLatched_ = false;
            ptt_ = false;
            rig_.setPtt(false);
        } else if (rig_.setPtt(true).empty()) {
            pttLatched_ = true;
            pttTimedOut_ = false;
            latchSeen_ = false;
            latchSince_ = now;
        }
        return;
    }
    if (isLongKey(id)) {
        // If this memory is currently recording, the next press stops the
        // recording at once; the release then does nothing more.
        const bool stopRecording = id.rfind("voice:", 0) == 0 &&
                                   rig_.control("keyer/recording").toInt() == std::stoi(argOf(id));
        if (stopRecording) {
            rig_.act("keyer_record", argOf(id));
        }
        held_.push_back({binding, now, now, stopRecording});
        return;
    }
    fire(binding);
    if (repeatInterval(id).count() > 0) {
        held_.push_back({binding, now, now, false});
    }
}

// Long press: frequency and mode onto this memory key; for the voice keyer the
// recording into this memory; for RIT/XIT the offset to 0 (the switch stays
// as it is); for a memory receiver its audio is held or let go.
void Engine::storeLong(const Binding& binding) {
    if (binding.function == "switch:RIT" || binding.function == "switch:XIT") {
        rig_.setControl(binding.function == "switch:RIT" ? "vfo/rit_offset" : "vfo/xit_offset", QVariant(0));
        return;
    }
    if (binding.function.rfind("mr:", 0) == 0) {
        rig_.act("mr_hold", argOf(binding.function));
        return;
    }
    const bool voice = binding.function.rfind("voice:", 0) == 0;
    rig_.act(voice ? "keyer_record" : "memory_store", argOf(binding.function));
}

// What a button does when triggered.
void Engine::fire(const Binding& binding) {
    const std::string& id = binding.function;
    const std::string kind = id.substr(0, id.find(':'));
    const std::string arg = id.find(':') == std::string::npos ? std::string() : id.substr(id.find(':') + 1);
    if (kind == "vfo" && arg == "A") {
        rig_.act("vfo_a", {});
    } else if (kind == "vfo" && arg == "B") {
        rig_.act("vfo_b", {});
    } else if (kind == "op") {
        const auto op = rigctld::vfoOps().find(arg);
        if (op != rigctld::vfoOps().end()) {
            rig_.act(op->second, {});
        }
    } else if (kind == "step") {
        vfoStepHz_ = std::stoi(arg);
        rig_.setControl("radio/step", QVariant(vfoStepHz_));
    } else if (kind == "stepsize") {
        vfoStepHz_ = nextStepSize(stepForVfo(), arg == "up");
        showStep(vfoStepHz_);
    } else if (kind == "mode") {
        rig_.setControl("radio/mode", QVariant(QString::fromStdString(arg)));
    } else if (kind == "voice") {
        if (arg == "stop") {
            rig_.act("keyer_stop", {});
        } else {
            rig_.act("keyer_play", arg);
        }
    } else if (kind == "memory") {
        rig_.act("memory_recall", arg);
    } else if (kind == "mr") {
        rig_.act("mr_toggle", arg);
    } else if (kind == "mr_store" || kind == "mr_recall") {
        rig_.act(kind, arg);
    } else if (kind == "store") {
        rig_.act("memory_store", arg);
    } else if (kind == "switch") {
        const rigctld::Control* c = arg == "SPLIT" ? nullptr : rigctld::findControl(rigctld::Control::Kind::Func, arg);
        const std::string key = arg == "SPLIT" ? "vfo/split" : c != nullptr ? c->key : std::string();
        if (!key.empty()) {
            rig_.setControl(key, QVariant(!rig_.control(key).toBool()));
        }
    } else if (kind == "level") {
        adjust(binding, Message{}, 1); // a selection on a button: one further
    }
}

// Levels, selections, offsets: range and grid from the same table as rigctld.
void Engine::adjust(const Binding& binding, const Message& message, int steps) {
    const std::string& id = binding.function;
    const std::string kind = id.substr(0, id.find(':'));
    const std::string arg = id.find(':') == std::string::npos ? std::string() : id.substr(id.find(':') + 1);

    std::string key;
    double low = 0.0, high = 0.0, step = 1.0;
    bool choice = false;
    bool numericChoice = false;
    std::vector<std::string> choices;
    if (kind == "offset") {
        key = arg == "RIT" ? "vfo/rit_offset" : "vfo/xit_offset";
        low = -2500;
        high = 2500;
        step = 10;
    } else if (kind == "level") {
        const rigctld::Control* c = rigctld::findControl(rigctld::Control::Kind::Level, arg);
        if (c == nullptr || c->readOnly) {
            return;
        }
        key = c->key;
        low = c->low;
        high = c->high;
        step = c->scale == rigctld::Control::Scale::Tenths ? 0.1 : c->step;
        choice = c->type == rigctld::Control::Type::Choice;
        numericChoice = c->numericChoice;
        choices = c->choices;
        if (choice && choices.empty()) {
            for (const QString& entry : rig_.control(key + "#choices").toStringList()) {
                choices.push_back(entry.toStdString());
            }
        }
    } else {
        return;
    }

    if (choice) {
        if (choices.empty()) {
            return;
        }
        const int count = int(choices.size());
        int index;
        if (binding.mode == Mode::Absolute) {
            index = int(std::lround(fraction(message) * (count - 1)));
        } else {
            const QString now = rig_.control(key).toString();
            const auto found = std::find_if(choices.begin(), choices.end(), [&](const std::string& c) {
                return QString::fromStdString(c).compare(now, Qt::CaseInsensitive) == 0;
            });
            const int current = found == choices.end() ? 0 : int(found - choices.begin());
            const int direction = steps > 0 ? 1 : steps < 0 ? -1 : 0;
            if (direction == 0) {
                return;
            }
            index = ((current + direction) % count + count) % count;
        }
        const std::string& value = choices[std::size_t(index)];
        rig_.setControl(key, numericChoice ? QVariant(std::stoi(value)) : QVariant(QString::fromStdString(value)));
        return;
    }

    double target;
    if (binding.mode == Mode::Absolute) {
        target = low + fraction(message) * (high - low);
    } else {
        if (steps == 0) {
            return;
        }
        const QVariant now = rig_.control(key);
        target = (now.isValid() ? now.toDouble() : low) + steps * step;
    }
    rig_.setControl(key, snapped(target, low, high, step));
}

// -- Feedback ---------------------------------------------------------------------

int Engine::vfoStepShown() {
    const int shown = rig_.control("radio/step").toInt();
    if (shown > 0 && (vfoStepHz_ <= 0 || (shown != 1 && shown != vfoStepHz_))) {
        return shown;
    }
    return vfoStepHz_;
}

std::optional<bool> Engine::lit(const Binding& binding) {
    const std::string& id = binding.function;
    const std::string kind = id.substr(0, id.find(':'));
    const std::string arg = id.find(':') == std::string::npos ? std::string() : id.substr(id.find(':') + 1);
    if (id == "ptt_hold" || id == "ptt_toggle") {
        const rigctld::Reading reading = rig_.reading();
        return reading.tx.value_or(false);
    }
    if (kind == "switch") {
        if (arg == "SPLIT") {
            return rig_.control("vfo/split").toBool();
        }
        const rigctld::Control* c = rigctld::findControl(rigctld::Control::Kind::Func, arg);
        return c != nullptr ? std::optional<bool>(rig_.control(c->key).toBool()) : std::nullopt;
    }
    if (kind == "vfo" && (arg == "A" || arg == "B")) {
        const QString vfo = rig_.control("vfo/vfo").toString();
        return vfo.compare(QString::fromStdString(arg), Qt::CaseInsensitive) == 0;
    }
    if (kind == "mode") {
        return rig_.control("radio/mode").toString().compare(QString::fromStdString(arg), Qt::CaseInsensitive) == 0;
    }
    if (kind == "memory") {
        return rig_.control("memory/active").toInt() == std::stoi(arg);
    }
    if (kind == "mr") {
        return rig_.control("mr/" + arg).toMap().value(QStringLiteral("on")).toBool();
    }
    if (kind == "voice" && arg != "stop") {
        const int slot = std::stoi(arg);
        return rig_.control("keyer/playing").toInt() == slot || rig_.control("keyer/recording").toInt() == slot;
    }
    if (id == "op:AF_SET1" || id == "op:AF_SET2") {
        return rig_.control("audio/af_set").toInt() == (id == "op:AF_SET1" ? 1 : 2);
    }
    if (kind == "step") {
        return vfoStepShown() == std::stoi(arg);
    }
    static const std::map<std::string, std::string> stateOps = {
        {"op:REC", "record/recording"},        {"op:TX_CAL", "txcal/running"},
        {"op:REC_PLAY", "record/playing"},     {"op:IQ_REC", "iq/recording"},
        {"op:IQ_PLAY", "iq/playing"},          {"op:SHOW_BEACON", "panel/beacon"},
        {"op:SHOW_DETAIL", "panel/detail"},    {"op:SHOW_MM", "panel/mmbeacon"},
        {"op:SHOW_SPLOT", "panel/sMeter"},     {"op:SHOW_AUDIO", "panel/audioPanel"},
        {"op:SHOW_RX", "panel/rxPanel"},       {"op:SHOW_FREEDV", "panel/freedvPanel"},
        {"op:SHOW_MEMORY", "panel/memories"},  {"op:SHOW_RECORDING", "panel/recordingPanel"},
        {"op:SHOW_TX", "panel/txPanel"},       {"op:SHOW_TUNE", "panel/tune"},
        {"op:SHOW_KEYER", "panel/voiceKeyer"}, {"op:SHOW_SCOPE", "panel/scopePanel"},
        {"op:NEXT_DISPLAY", "panel/next1"},    {"op:NEXT_SECTION", "panel/next2"}};
    if (const auto op = stateOps.find(id); op != stateOps.end()) {
        return rig_.control(op->second).toBool();
    }
    if (id == "op:BEACON_AUTO") {
        const QVariant pinned = rig_.control("beacon/pinned");
        return pinned.isValid() && !pinned.toBool();
    }
    static const std::map<std::string, std::string> tuneOps = {{"op:TUNE_SINE", "sine1000"},
                                                               {"op:TUNE_TWOTONE", "twotone"},
                                                               {"op:TUNE_PULSE", "pulse"},
                                                               {"op:TUNE_NOISE", "noise"},
                                                               {"op:TUNE_SPEECH", "speech"}};
    if (const auto op = tuneOps.find(id); op != tuneOps.end()) {
        const std::string& signal = op->second;
        return rig_.control("tx/tx_tune").toBool() &&
               rig_.control("tx/tx_tune_signal").toString() == QString::fromStdString(signal);
    }
    return std::nullopt;
}

std::optional<double> Engine::ring(const Binding& binding) {
    const std::string& id = binding.function;
    const std::string kind = id.substr(0, id.find(':'));
    const std::string arg = id.find(':') == std::string::npos ? std::string() : id.substr(id.find(':') + 1);
    if (kind == "offset") {
        const QVariant value = rig_.control(arg == "RIT" ? "vfo/rit_offset" : "vfo/xit_offset");
        if (!value.isValid()) {
            return std::nullopt;
        }
        return std::clamp((value.toDouble() + 2500.0) / 5000.0, 0.0, 1.0);
    }
    if (kind != "level") {
        return std::nullopt;
    }
    const rigctld::Control* c = rigctld::findControl(rigctld::Control::Kind::Level, arg);
    if (c == nullptr) {
        return std::nullopt;
    }
    const QVariant value = rig_.control(c->key);
    if (!value.isValid()) {
        return std::nullopt;
    }
    if (c->type == rigctld::Control::Type::Choice) {
        std::vector<std::string> choices = c->choices;
        if (choices.empty()) {
            for (const QString& entry : rig_.control(c->key + "#choices").toStringList()) {
                choices.push_back(entry.toStdString());
            }
        }
        if (choices.size() < 2) {
            return std::nullopt;
        }
        const QString now = value.toString();
        const auto found = std::find_if(choices.begin(), choices.end(), [&](const std::string& entry) {
            return QString::fromStdString(entry).compare(now, Qt::CaseInsensitive) == 0;
        });
        if (found == choices.end()) {
            return std::nullopt;
        }
        return double(found - choices.begin()) / double(choices.size() - 1);
    }
    if (c->high <= c->low) {
        return std::nullopt;
    }
    return std::clamp((value.toDouble() - c->low) / (c->high - c->low), 0.0, 1.0);
}

std::vector<unsigned char> Engine::bytesOf(const Element& element, int value) {
    const auto channel = static_cast<unsigned char>((element.channel - 1) & 0x0F);
    const auto number = static_cast<unsigned char>(element.number & 0x7F);
    switch (element.kind) {
    case Kind::Note:
        return {static_cast<unsigned char>(0x90 | channel), number, static_cast<unsigned char>(value & 0x7F)};
    case Kind::PitchBend:
        return {static_cast<unsigned char>(0xE0 | channel), static_cast<unsigned char>(value & 0x7F),
                static_cast<unsigned char>((value >> 7) & 0x7F)};
    default:
        return {static_cast<unsigned char>(0xB0 | channel), number, static_cast<unsigned char>(value & 0x7F)};
    }
}

std::vector<std::vector<unsigned char>> Engine::feedback(Clock::time_point now) {
    std::vector<std::vector<unsigned char>> out;
    for (const Binding& binding : bindings_) {
        if (binding.element.kind == Kind::Console) {
            continue; // the console shows its keys itself, not via MIDI
        }
        const auto touched = std::find_if(touched_.begin(), touched_.end(),
                                          [&](const auto& entry) { return entry.first == binding.element; });
        if (binding.mode != Mode::Button && touched != touched_.end() && now - touched->second < kFeedbackQuiet) {
            continue; // knob is being moved right now; buttons light up at once
        }
        int value;
        if (binding.mode == Mode::Button) {
            const std::optional<bool> on = lit(binding);
            if (!on) {
                continue;
            }
            value = *on ? onValue_ : 0;
        } else {
            const std::optional<double> position = ring(binding);
            if (!position) {
                continue;
            }
            const int full = binding.element.kind == Kind::PitchBend ? 16383 : 127;
            value = int(std::lround(*position * full));
        }
        auto sent = std::find_if(sent_.begin(), sent_.end(),
                                 [&](const auto& entry) { return entry.first == binding.element; });
        if (sent != sent_.end() && sent->second == value) {
            continue;
        }
        if (sent == sent_.end()) {
            sent_.emplace_back(binding.element, value);
        } else {
            sent->second = value;
        }
        out.push_back(bytesOf(binding.element, value));
    }
    return out;
}

// -- Templates --------------------------------------------------------------------

std::optional<Template> parseTemplate(const std::string& json, std::string* error) {
    const auto fail = [error](const std::string& why) -> std::optional<Template> {
        if (error != nullptr) {
            *error = why;
        }
        return std::nullopt;
    };
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(json), &parseError);
    if (doc.isNull() || !doc.isObject()) {
        return fail(parseError.error != QJsonParseError::NoError ? parseError.errorString().toStdString()
                                                                 : std::string("kein JSON-Objekt"));
    }
    const QJsonObject root = doc.object();
    Template tpl;
    tpl.name = root.value(QStringLiteral("name")).toString().trimmed().toStdString();
    if (tpl.name.empty()) {
        return fail("ohne Namen");
    }
    tpl.match = root.value(QStringLiteral("match")).toString().trimmed().toStdString();
    tpl.onValue = std::clamp(root.value(QStringLiteral("on")).toInt(127), 1, 127);
    const std::optional<Mode> encoder = modeFromName(
        root.value(QStringLiteral("encoder")).toString(QStringLiteral("absolute")).toStdString());
    for (const QJsonValue& value : root.value(QStringLiteral("map")).toArray()) {
        const QJsonObject entry = value.toObject();
        const std::string id = entry.value(QStringLiteral("function")).toString().toStdString();
        const Function* function = findFunction(id);
        if (function == nullptr) {
            continue;
        }
        Element element;
        element.channel = std::clamp(entry.value(QStringLiteral("channel")).toInt(1), 1, 16);
        if (entry.contains(QStringLiteral("note"))) {
            element.kind = Kind::Note;
            element.number = entry.value(QStringLiteral("note")).toInt();
        } else if (entry.contains(QStringLiteral("cc"))) {
            element.kind = Kind::Control;
            element.number = entry.value(QStringLiteral("cc")).toInt();
        } else if (entry.contains(QStringLiteral("pitch"))) {
            element.kind = Kind::PitchBend;
            element.number = 0;
        } else {
            continue;
        }
        if (element.number < 0 || element.number > 127) {
            continue;
        }
        std::optional<Mode> mode = modeFromName(entry.value(QStringLiteral("mode")).toString().toStdString());
        if (!mode) {
            // Notes are buttons, Pitch Bend absolute, a CC a button if the
            // function is one, otherwise a knob in the template's counting scheme.
            mode = element.kind == Kind::Note                                       ? Mode::Button
                   : element.kind == Kind::PitchBend                                ? Mode::Absolute
                   : function->button && !function->relative && !function->absolute ? Mode::Button
                                                                                    : encoder.value_or(Mode::Absolute);
        }
        if (!fits(*function, *mode) || (element.kind == Kind::Note && *mode != Mode::Button) ||
            (element.kind == Kind::PitchBend && *mode != Mode::Absolute)) {
            continue;
        }
        tpl.bindings.erase(std::remove_if(tpl.bindings.begin(), tpl.bindings.end(),
                                          [&](const Binding& b) { return b.element == element; }),
                           tpl.bindings.end());
        tpl.bindings.push_back({id, element, *mode});
    }
    return tpl;
}

std::string templateJson(const Template& tpl) {
    QJsonArray map;
    for (const Binding& b : tpl.bindings) {
        QJsonObject entry;
        entry.insert(QStringLiteral("function"), QString::fromStdString(b.function));
        if (b.element.kind == Kind::Note) {
            entry.insert(QStringLiteral("note"), b.element.number);
        } else if (b.element.kind == Kind::Control) {
            entry.insert(QStringLiteral("cc"), b.element.number);
        } else {
            entry.insert(QStringLiteral("pitch"), 0);
        }
        entry.insert(QStringLiteral("channel"), b.element.channel);
        entry.insert(QStringLiteral("mode"), QString::fromStdString(modeName(b.mode)));
        map.append(entry);
    }
    QJsonObject root;
    root.insert(QStringLiteral("name"), QString::fromStdString(tpl.name));
    root.insert(QStringLiteral("match"), QString::fromStdString(tpl.match));
    root.insert(QStringLiteral("on"), tpl.onValue);
    root.insert(QStringLiteral("map"), map);
    return QJsonDocument(root).toJson(QJsonDocument::Indented).toStdString();
}

const Template* matchTemplate(const std::vector<Template>& templates, const std::string& device) {
    const QString name = QString::fromStdString(device);
    for (const Template& tpl : templates) {
        if (!tpl.match.empty() && name.contains(QString::fromStdString(tpl.match), Qt::CaseInsensitive)) {
            return &tpl;
        }
    }
    return nullptr;
}

} // namespace styxmtr::app::midi
