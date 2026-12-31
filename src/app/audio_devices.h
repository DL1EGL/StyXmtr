// The computer's sound cards, via miniaudio, for selection in the user
// interface. The query runs in a separate thread: under WASAPI miniaudio
// starts by initializing COM, and in the GUI thread Qt has already set up COM
// (see audio_out.cpp).
#pragma once

#include <string>
#include <vector>

namespace styxmtr::app {

struct AudioDevices {
    std::vector<std::string> playback;
    std::vector<std::string> capture;
    std::string defaultPlayback;
    std::string defaultCapture;
};

// Chosen in the settings instead of a sound card: no cable. The path runs on miniaudio's
// null device, so recording, HamDRM, ALT modem and TCI go on; its device name is empty.
inline constexpr char kNoAudioDevice[] = "(none)";

AudioDevices listAudioDevices();

} // namespace styxmtr::app
