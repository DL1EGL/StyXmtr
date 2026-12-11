// MIDI controller: read MIDI messages, map them to functions, learn; VFO-DYN,
// VFO with its own step, repeat while held, hold-to-talk PTT. Without RtMidi and
// without a user interface, so that tst_app can test everything with made-up
// messages.
//
// The functions are the same as at the rigctld output (rigctld::controls(),
// vfoOps()); they are executed through the same RigPort as there, in the units
// of the user interface.
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "app/rigctld.h"
#include "app/vfo_dyn.h"

namespace styxmtr::app::midi {

using Clock = std::chrono::steady_clock;

// Console: an element of the MX Creative Console without Logitech software
// (console.h). number names the element (console::kKey1 ...), channel the page
// of the display keys (1..8); all other elements of the console have 1.
enum class Kind { Note, Control, PitchBend, Console };

// A MIDI message, reduced to what is needed. Channel 1 to 16; value 0..127
// (Pitch Bend 0..16383). pressed: Note On with velocity > 0.
// From the console: keys with pressed and value 0, rotary encoders with value =
// signed steps (never 0).
struct Message {
    Kind kind = Kind::Control;
    int channel = 1;
    int number = 0;
    int value = 0;
    bool pressed = false;
};

// Raw bytes of a message; nothing StyXmtr does not need (SysEx, clock ...).
std::optional<Message> parse(const std::vector<unsigned char>& bytes);

// An element of the controller: button, knob or fader.
struct Element {
    Kind kind = Kind::Control;
    int channel = 1;
    int number = 0;
    bool operator==(const Element& other) const {
        return kind == other.kind && channel == other.channel && number == other.number;
    }
};

Element elementOf(const Message& message);
std::string describe(const Element& element); // "CC 1, Kanal 1"

// How an element counts. Relative encoders know three counting schemes.
enum class Mode {
    Button,         // button: Note On/Off or CC 127/0
    Absolute,       // knob/fader with a fixed range (CC 0..127, Pitch Bend)
    TwosComplement, // relative: 1 right, 127 left
    Offset64,       // relative: 65 right, 63 left
    SignBit,        // relative: 1 right, 65 left
    Delta,          // relative: value already holds the signed steps (console)
};

std::string modeName(Mode mode); // "button", "absolute", "twos", "offset64", "signbit", "delta"
std::optional<Mode> modeFromName(const std::string& name);
bool isRelative(Mode mode);

// Detents from a relative value (positive = right).
int relativeSteps(Mode mode, int value);

// Which counting scheme the collected values of a knob show that was turned to
// the right while learning: only small values -> two's complement, values just
// above 64 -> offset 64, otherwise absolute. Sign bit cannot be told apart from
// two's complement when turned right - can be switched in the selection list.
Mode detectMode(Kind kind, const std::vector<int>& values);

// A function as it appears in the selection list.
struct Function {
    std::string id;    // "switch:NR", "level:AF", "op:XCHG", "vfo" ...
    std::string label; // German, as in StyXmtr
    std::string group;
    bool button = false;   // fits a button
    bool relative = false; // fits a rotary encoder
    bool absolute = false; // fits a knob with a fixed range
};

const std::vector<Function>& functions();
const Function* findFunction(const std::string& id);
bool fits(const Function& function, Mode mode);

struct Binding {
    std::string function;
    Element element;
    Mode mode = Mode::Button;
};

// A template: a ready-made binding set for a device, as JSON.
//   {"name": "...", "match": "X-TOUCH MINI", "encoder": "absolute", "on": 127,
//    "map": [{"function": "vfo_dyn", "cc": 1, "channel": 1, "mode": "offset64"},
//            {"function": "switch:NR", "note": 8, "channel": 1}, ...]}
// match: part of the device name (case-insensitive), selects the template automatically.
// encoder: counting scheme of the knobs where an entry names no "mode".
// on: velocity or CC value for "LED on" (some devices want 1 instead of 127).
// Entries with an unknown function or an unsuitable kind are skipped.
struct Template {
    std::string name;
    std::string match;
    int onValue = 127;
    std::vector<Binding> bindings;
};

// Nothing if this is not usable JSON; `error` then says why.
std::optional<Template> parseTemplate(const std::string& json, std::string* error = nullptr);
std::string templateJson(const Template& tpl);
// The first template whose match is contained in the device name.
const Template* matchTemplate(const std::vector<Template>& templates, const std::string& device);

// The mapping: messages in, functions executed through the RigPort.
// Runs in the UI thread, like the rigctld server.
class Engine {
public:
    explicit Engine(rigctld::RigPort& rig) : rig_(rig) {}

    void setBindings(std::vector<Binding> bindings) {
        releaseAll();
        bindings_ = std::move(bindings);
    }
    const std::vector<Binding>& bindings() const { return bindings_; }
    // Bind an element to a function; if it was bound elsewhere, it moves.
    void bind(const Binding& binding);
    void unbind(std::size_t index);
    void setMode(std::size_t index, Mode mode);

    // Learning: the next fitting movement is bound to `function`.
    // While learning, nothing goes to the rig.
    void learn(const std::string& function);
    void cancelLearn();
    bool learning() const { return !learnFunction_.empty(); }
    const std::string& learnFunction() const { return learnFunction_; }
    // Called as soon as something has been learned (for the user interface).
    std::function<void(const Binding&)> onLearned;
    // A line for the log (VFO-DYN of the console: one per turn).
    std::function<void(const std::string&)> onLog;

    // Process a message. `now` for learning (tests supply the time).
    void feed(const Message& message, Clock::time_point now = Clock::now());
    // Call regularly (about every 20 ms): finishes a running learn after the
    // collection time, repeats held buttons, stores memories after a long
    // press and releases the PTT after pttMax() (held and latching alike).
    void tick(Clock::time_point now = Clock::now());

    // Release all held buttons without triggering anything; a held PTT goes
    // back. For: device gone, input changed, bindings changed.
    void releaseAll();
    bool pttHeld() const { return ptt_; }
    // This engine keyed the PTT, holding or latching (pttMax() applies).
    bool pttActive() const { return ptt_ || pttLatched_; }
    // The PTT ran for pttMax() in one go and was released.
    bool pttTimedOut() const { return pttTimedOut_; }
    // Maximum transmit time of the PTT functions (hold and latch), set in the
    // settings for foot switch, MIDI and console together; 0 = none of its own,
    // only the TX guard of the rig applies.
    void setPttMax(std::chrono::seconds max) { pttMax_ = std::max(max, std::chrono::seconds(0)); }
    std::chrono::seconds pttMax() const { return pttMax_; }
    // The current step of VFO-DYN (1, 10, 100 or 1000 Hz).
    int dynStepHz() const { return dynStep_; }
    // The step VFO is currently tuning with (for key images).
    int vfoStepHz() { return vfoStepShown(); }

    // -- Feedback to LEDs and light rings --
    // Buttons: on/off with 127/0 on the same note or the same CC; knobs:
    // the level as 0..127 (Pitch Bend 0..16383). Only what has changed since the
    // last call, as raw bytes. A knob that is currently being moved gets nothing
    // back for 300 ms (motor faders would otherwise fight against the hand).
    std::vector<std::vector<unsigned char>> feedback(Clock::time_point now = Clock::now());
    // Send everything again on the next feedback() (output reopened).
    void resetFeedback() { sent_.clear(); }
    // Value for "LED on" (from the template; factory default 127).
    void setOnValue(int value) {
        onValue_ = std::clamp(value, 1, 127);
        sent_.clear();
    }
    int onValue() const { return onValue_; }
    // Is the button lit? nullopt = it has no state (step up ...).
    std::optional<bool> lit(const Binding& binding);
    // Position of the light ring 0..1; nullopt = none (VFO).
    std::optional<double> ring(const Binding& binding);
    static std::vector<unsigned char> bytesOf(const Element& element, int value);
    static constexpr std::chrono::milliseconds kFeedbackQuiet{300};

    // Next step size (1 Hz to 100 MHz, decades) like VFO STEP UP/DOWN on the keypad.
    static int nextStepSize(int current, bool up);
    // Like Radio::tuneSteps: off the grid, the first step counts up to the
    // next grid point in the direction of rotation.
    static std::int64_t tuneTarget(std::int64_t hz, int steps, int stepHz);
    // How often a held button repeats; 0 = not at all.
    static std::chrono::milliseconds repeatInterval(const std::string& function);

    static constexpr std::chrono::milliseconds kLearnWindow{600};
    // From here on a button counts as held (like LongPress of the Logitech console).
    static constexpr std::chrono::milliseconds kHoldDelay{500};
    // Factory value of pttMax(): 5 minutes, as in the settings.
    static constexpr std::chrono::seconds kPttMaxDefault{300};
    // This is how long the rig may take to report transmitting for the latching PTT.
    static constexpr std::chrono::seconds kLatchConfirm{2};
    // VFO-DYN: after this pause, back to finest.
    static constexpr std::chrono::milliseconds kDynRest{400};

private:
    // A pressed button that does something when held or released.
    struct Held {
        Binding binding;
        Clock::time_point since{};
        Clock::time_point last{};
        bool stored = false; // memory key: long-pressed, already stored
    };

    void run(const Binding& binding, const Message& message, Clock::time_point now);
    void button(const Binding& binding, bool pressed, Clock::time_point now);
    void fire(const Binding& binding);
    void storeLong(const Binding& binding);
    void adjust(const Binding& binding, const Message& message, int steps);
    void finishLearn();
    int stepForVfo();
    int vfoStepShown(); // like stepForVfo, without remembering anything
    void showStep(int hz);
    void tuneBy(int steps, int stepHz);
    int dynNext(int steps, Clock::time_point now);
    void setPtt(bool on, Clock::time_point now);

    rigctld::RigPort& rig_;
    std::vector<Binding> bindings_;
    std::string learnFunction_;
    std::optional<Element> learnElement_;
    std::vector<int> learnValues_;
    Clock::time_point learnSince_{};
    // Last value of absolute knobs, for knobs on the VFO (change = detents).
    std::vector<std::pair<Element, int>> lastAbsolute_;
    std::vector<Held> held_;
    // The step of VFO, remembered by MIDI (like VfoStepHz in the Logitech plugin):
    // after VFO-DYN StyXmtr is at 1 Hz, VFO still tunes with its own step.
    int vfoStepHz_ = 0;
    // VFO-DYN: detents of the last 200 ms, direction, level, when it was confirmed.
    std::vector<std::pair<Clock::time_point, int>> dynRecent_;
    int dynDirection_ = 0;
    int dynStep_ = 1;
    Clock::time_point dynConfirmed_{};
    Clock::time_point dynLast_{};
    // VFO-DYN on the large knob of the dialpad: the method from plugin 0.48.
    DynSelector consoleDyn_;
    // Feedback: last value sent per element, last movement per element.
    std::vector<std::pair<Element, int>> sent_;
    int onValue_ = 127;
    std::vector<std::pair<Element, Clock::time_point>> touched_;
    bool ptt_ = false;
    bool pttLatched_ = false; // latching PTT has keyed; device gone -> receive
    // The rig has already reported transmitting for the latching PTT; if it reports
    // receive afterwards (guard), the button is free again.
    bool latchSeen_ = false;
    Clock::time_point latchSince_{};
    bool pttTimedOut_ = false;
    Clock::time_point pttSince_{};
    std::chrono::seconds pttMax_ = kPttMaxDefault;
};

} // namespace styxmtr::app::midi
