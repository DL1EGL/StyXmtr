// Peak hold as in OBS, after LogRunner's meterScale.js (createPeakHold):
// the highest segment that was recently lit stays bright for 20 seconds,
// even when the deflection has already dropped again. Then the mark jumps
// to the current level and rises with it again from there.
// Counting is in segments, not in dB: the same calculation for all bars.
import QtQuick

QtObject {
    id: root
    // How many segments from the left (or bottom) are currently lit.
    property int count: 0
    // The held count: 0 means no mark, otherwise segment held - 1 is the mark.
    property int held: 0
    property int holdMs: 20000

    onCountChanged: {
        if (count >= held) {
            held = count
            expiry.restart()
        }
    }
    property Timer expiry: Timer {
        interval: root.holdMs
        onTriggered: {
            root.held = root.count
            if (root.count > 0)
                restart()
        }
    }
}
