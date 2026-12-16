#include "app/audio_watch.h"

#include <algorithm>
#include <chrono>

#include "app/audio_in.h"
#include "base/threads.h"

namespace styxmtr::app {

bool sameAudioDevice(const std::string& a, const std::string& b) {
    return a == b || withoutWindowsNumber(a) == withoutWindowsNumber(b);
}

bool hasAudioDevice(const std::vector<std::string>& names, const std::string& name) {
    return std::any_of(names.begin(), names.end(), [&](const std::string& n) { return sameAudioDevice(n, name); });
}

AudioRouteCheck checkAudioRoute(const AudioDevices& now, const std::string& wantedOut, bool speakerOpen,
                                const std::string& openOut, const std::string& wantedIn, bool micOpen,
                                const std::string& openIn) {
    AudioRouteCheck check;
    if (!speakerOpen) {
        // It did not open (no sound card at all): try again once there is one.
        check.restartSpeaker = !now.playback.empty();
    } else if (!openOut.empty() && !hasAudioDevice(now.playback, openOut)) {
        check.restartSpeaker = true; // gone: the chosen card or the system default
    } else if (!wantedOut.empty() && hasAudioDevice(now.playback, wantedOut) && !sameAudioDevice(openOut, wantedOut)) {
        check.restartSpeaker = true; // the chosen card is back
    }
    if (micOpen) {
        if (!openIn.empty() && !hasAudioDevice(now.capture, openIn)) {
            check.micLost = true;
            check.reopenMic = true;
        }
    } else if (wantedIn.empty() ? !now.capture.empty() : hasAudioDevice(now.capture, wantedIn)) {
        check.reopenMic = true;
    }
    return check;
}

namespace {

// Order does not count, the system default does.
bool sameList(AudioDevices a, AudioDevices b) {
    std::sort(a.playback.begin(), a.playback.end());
    std::sort(a.capture.begin(), a.capture.end());
    std::sort(b.playback.begin(), b.playback.end());
    std::sort(b.capture.begin(), b.capture.end());
    return a.playback == b.playback && a.capture == b.capture && a.defaultPlayback == b.defaultPlayback &&
           a.defaultCapture == b.defaultCapture;
}

} // namespace

AudioWatch::AudioWatch(Changed changed, Lister lister, int periodMs)
    : changed_(std::move(changed)), lister_(std::move(lister)), periodMs_(periodMs) {}

AudioWatch::~AudioWatch() {
    stop();
}

void AudioWatch::start() {
    if (thread_.joinable()) {
        return;
    }
    {
        std::lock_guard lock(mutex_);
        stopping_ = false;
    }
    thread_ = std::thread([this] { loop(); });
}

void AudioWatch::stop() {
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    wake_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
}

void AudioWatch::loop() {
    threads::nameCurrentThread("styxmtr-audio-watch");
    AudioDevices last;
    bool first = true;
    while (true) {
        const AudioDevices now = lister_();
        if (first || !sameList(now, last)) {
            first = false;
            last = now;
            changed_(now);
        }
        std::unique_lock lock(mutex_);
        if (wake_.wait_for(lock, std::chrono::milliseconds(periodMs_), [this] { return stopping_; })) {
            return;
        }
    }
}

} // namespace styxmtr::app
