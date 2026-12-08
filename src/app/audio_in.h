// The microphone, via miniaudio, at 16 kHz like LogRunner's audio service.
//
// miniaudio's audio thread only puts the samples into a ring and never waits.
// A separate thread (`plutotrx-mic`) takes them out in 20 ms chunks and hands
// them to the consumer (transmit section: level, VOX, voice keyer, rig). The
// timing of these chunks is the sound card's clock; the voice keyer also runs
// on it, as in LogRunner.
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "app/spsc_ring.h"

namespace styxmtr::app {

// Windows often prefixes a number to a USB device that reappears:
// "Line (3- ZOOM L6max Audio)" is the same device as "Line (ZOOM L6max Audio)".
// Returns the name without this prefix.
std::string withoutWindowsNumber(const std::string& name);

class AudioIn {
public:
    static constexpr int kRateHz = 16'000;
    static constexpr std::size_t kChunk = 320; // 20 ms

    using Sink = std::function<void(const std::vector<std::int16_t>& chunk)>;

    // `nullDevice`: miniaudio's null device; it delivers silence at the proper rate (tests).
    // `deviceName`: empty = the system default.
    explicit AudioIn(Sink sink, bool nullDevice = false, std::string deviceName = {});
    ~AudioIn();
    AudioIn(const AudioIn&) = delete;
    AudioIn& operator=(const AudioIn&) = delete;

    // Throws std::runtime_error if no microphone can be opened.
    void start();
    void stop();
    bool running() const { return running_; }
    std::string deviceName() const { return deviceName_; }
    std::int64_t dropped() const { return dropped_; }
    // After a failed start(): the selected microphone does not exist.
    // In that case there is no fallback to the system default.
    bool missing() const { return missing_; }

    // Called from miniaudio's audio thread; do not call it yourself.
    // `in` is interleaved with `channels` channels; from two channels on, the average of 1 and 2 is used.
    void capture(const std::int16_t* in, std::uint32_t frames, std::uint32_t channels);

private:
    struct Device;
    void controlLoop(std::promise<std::string>& opened);
    std::string openDevice();
    void deliverLoop();

    Sink sink_;
    bool nullDevice_;
    SpscRing<std::int16_t> ring_;
    std::unique_ptr<Device> device_;
    std::string deviceName_;
    std::string wantedDevice_;
    std::string deviceFormat_;
    std::uint32_t channels_ = 1;
    bool missing_ = false;
    std::thread control_;
    std::thread deliver_;
    std::mutex controlMutex_;
    std::condition_variable controlWake_;
    std::mutex dataMutex_;
    std::condition_variable dataWake_;
    std::atomic<bool> stopping_{false};
    std::atomic<bool> running_{false};
    std::atomic<std::int64_t> dropped_{0};
};

} // namespace styxmtr::app
