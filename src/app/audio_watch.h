// Watches the computer's sound cards while StyXmtr runs. Every two seconds a
// thread of its own (`styxmtr-audio-watch`) reads the list again and reports a
// change, so that plugging a USB sound card in or out needs no restart: Radio
// updates the selection lists and reopens the audio paths (checkAudioRoute).
#pragma once

#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "app/audio_devices.h"

namespace styxmtr::app {

// The same device: the same name, or the same name without the number Windows
// puts in front of a USB device that reappears ("Line (3- ZOOM L6max Audio)").
bool sameAudioDevice(const std::string& a, const std::string& b);
// Is `name` among `names` (sameAudioDevice)?
bool hasAudioDevice(const std::vector<std::string>& names, const std::string& name);

// What the audio paths need after the list changed.
struct AudioRouteCheck {
    bool restartSpeaker = false; // reopen the speaker (gone, or the chosen one is back)
    bool reopenMic = false;      // reopen the microphone (gone, or available again)
    bool micLost = false;        // the open microphone has vanished
};

// `wantedOut`/`wantedIn`: the chosen sound cards (empty = system default).
// `openOut`/`openIn`: the device names actually open, empty with `speakerOpen`/
// `micOpen` false when that path is closed. The speaker falls back to the system
// default when the chosen card is missing and returns to it when it is back; the
// microphone never falls back (AudioIn), it waits for the chosen one.
AudioRouteCheck checkAudioRoute(const AudioDevices& now, const std::string& wantedOut, bool speakerOpen,
                                const std::string& openOut, const std::string& wantedIn, bool micOpen,
                                const std::string& openIn);

class AudioWatch {
public:
    using Lister = std::function<AudioDevices()>;
    using Changed = std::function<void(const AudioDevices&)>;

    static constexpr int kPeriodMs = 2000;

    // `changed` runs in the watch thread: once with the first list, then after
    // every change (names or system default). `lister` replaces the query in tests.
    explicit AudioWatch(Changed changed, Lister lister = listAudioDevices, int periodMs = kPeriodMs);
    ~AudioWatch();
    AudioWatch(const AudioWatch&) = delete;
    AudioWatch& operator=(const AudioWatch&) = delete;

    void start();
    void stop();

private:
    void loop();

    Changed changed_;
    Lister lister_;
    const int periodMs_;
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable wake_;
    bool stopping_ = false;
};

} // namespace styxmtr::app
