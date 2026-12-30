// Key images of the MX Creative Console: what is shown on a display key and in
// which color, as in the Logitech plugin: label at the top, value below,
// switches that are on in orange, transmitting in red. No drawing here, so that
// tst_app can test it; drawing happens in console.cpp (QPainter -> JPEG).
#pragma once

#include <string>

#include "app/midi_map.h"
#include "app/rigctld.h"

namespace styxmtr::app::console {

enum class Tone {
    Empty,   // not assigned: black, no text
    Offline, // no device connected, or a transmit function on a receiver: gray
    Off,     // assigned, off: dark blue
    On,      // switched on, currently active: orange
    OnAir,   // transmitting (PTT, Tune, voice keyer): red
};

struct Face {
    std::string label; // one or two lines, short and in English as in the plugin
    std::string value; // below it, e.g. "100 Hz" or "USB"; empty = none
    Tone tone = Tone::Empty;
    std::string page;  // small at the bottom, e.g. "2/3"; empty if there is only one page
    // Small at the top left, e.g. "Memory". When set, `label` is shown large
    // in the middle ("M1") and `value` small at the bottom left.
    std::string title;
    bool operator==(const Face& other) const = default;
};

// Short label of a function for a key ("A = B", "Band up" ...).
std::string keyLabel(const std::string& function);

// Whether a function only serves transmitting: gray and without effect on a receiver.
bool transmitFunction(const std::string& function);

// The image for an assignment; nullptr = key unassigned.
Face faceOf(midi::Engine& engine, rigctld::RigPort& rig, const midi::Binding* binding);

// "1:145500000:USB 3:432100000:FM" (memory/slots) -> Hz of the slot; 0 = empty.
long long memoryHz(const std::string& slots, int number);
// 145500000 -> "145.500" with the decimal separator `point` (like the memory buttons).
std::string memoryMHz(long long hz, char point);
// 4.24 -> "4.2 s" with the decimal separator `point` (as in the voice keyer section).
std::string secondsText(double seconds, char point);

} // namespace styxmtr::app::console
