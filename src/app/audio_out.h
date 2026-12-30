// The receive audio at the sound card, via miniaudio.
//
// Two threads: `plutotrx-audio-feed` fetches the audio from the chain (16 bit,
// mono, 48 kHz) and puts it into a ring; miniaudio's audio thread takes it out
// of there. The audio thread never waits. When audio is missing, it plays
// silence and first collects a new buffer before it continues; this turns a
// gap into a short dropout instead of crackling.
#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "app/spsc_ring.h"
#include "dsp/volume.h"

namespace styxmtr::app {

// Keeps the audio buffer close to the prebuffer without changing the playback
// speed: playing faster or slower would shift the tones, and FT8 tones are only
// 6.25 Hz apart. On the Pi, no audio arrived for 240 ms at startup and then all
// of it at once; the ring filled up to its ceiling and afterwards cut off at
// every new block, giving a click every second.
// Three measures:
// - At playback start (end of prebuffering) only the prebuffer is kept, the rest
//   is dropped. None of it has been played yet, so there is no jump.
// - If the buffer stays above the high-water mark for `holdFrames` during
//   playback, trim it once down to the prebuffer (with a short fade).
// - After every underrun the prebuffer grows by one step until it covers the
//   delivery pauses (on the Pi over the network to the Pluto up to 245 ms).
// The high-water mark lies one prebuffer above the prebuffer, at least `margin`,
// at most at `ceiling`.
class FillGuard {
public:
    FillGuard(std::size_t target, std::size_t margin, std::size_t ceiling, std::size_t holdFrames)
        : target_(target), margin_(margin), ceiling_(ceiling), holdFrames_(holdFrames) {}

    std::size_t target() const { return target_; }
    std::size_t highWater() const { return std::min(target_ + std::max(target_, margin_), ceiling_); }

    // After an underrun: prebuffer larger by `step`, at most `limit`.
    void grow(std::size_t step, std::size_t limit) { target_ = std::max(target_, std::min(target_ + step, limit)); }

    // At playback start: how many samples to discard. Without a prebuffer, none.
    std::size_t atStart(std::size_t fill) {
        above_ = 0;
        return target_ > 0 && fill > target_ ? fill - target_ : 0;
    }

    // Per request of `frames` samples during playback, `fill` = buffer before the
    // request: true if the buffer should be trimmed now. A request below the mark
    // restarts the count, so a short burst triggers nothing.
    bool whilePlaying(std::size_t fill, std::size_t frames) {
        if (fill <= highWater()) {
            above_ = 0;
            return false;
        }
        above_ += frames;
        if (above_ < holdFrames_) {
            return false;
        }
        above_ = 0;
        return true;
    }

private:
    std::size_t target_;
    std::size_t margin_;
    std::size_t ceiling_;
    std::size_t holdFrames_;
    std::size_t above_ = 0;
};

class AudioOut {
public:
    // Fetches audio, waiting up to `timeoutS`: bytes, int16 little endian, 48 kHz.
    using Source = std::function<std::string(double timeoutS)>;

    static constexpr int kRateHz = 48'000;
    // Safety net: this long above the mark, then trim; fade length per side.
    static constexpr int kHoldMs = 2000;
    static constexpr int kFadeFrames = kRateHz * 5 / 1000;
    // After an underrun the prebuffer grows by this much, up to 60 % of the ring.
    static constexpr int kGrowMs = 60;

    struct Stats {
        std::int64_t played = 0;     // samples at the sound card
        std::int64_t underruns = 0;  // gaps in which silence was played
        std::int64_t dropped = 0;    // samples for which there was no room in the ring
        std::int64_t trimmed = 0;    // discarded at playback start (never played)
        std::int64_t resets = 0;     // trims down to the prebuffer during playback
        double targetMs = 0.0;       // current prebuffer (grows after underruns)
        double bufferedMs = 0.0;
        // Longest pause between two audio deliveries from the rig since the
        // last query (takeLongestFeedGapMs).
        double longestFeedGapMs = 0.0;
        std::string device;
    };

    // `nullDevice`: miniaudio's null device instead of the sound card, for tests
    // and computers without audio. It runs at the same rate but outputs nothing.
    // `deviceName`: empty = the system default.
    explicit AudioOut(Source source, bool nullDevice = false, int prebufferMs = 120, int capacityMs = 500,
                      std::string deviceName = {});
    ~AudioOut();
    AudioOut(const AudioOut&) = delete;
    AudioOut& operator=(const AudioOut&) = delete;

    // Before start(): fail if the selected sound card is missing instead of taking
    // the system default.
    void setDeviceRequired(bool required) { deviceRequired_ = required; }
    // Throws std::runtime_error if no sound card can be opened.
    void start();
    void stop();
    bool running() const { return running_; }

    void setMuted(bool muted) { muted_ = muted; }
    bool muted() const { return muted_; }
    // The rig's AF Mute: silent at the speaker, the source (Recording) keeps listening.
    void setAfMuted(bool muted) { afMuted_ = muted; }
    bool afMuted() const { return afMuted_; }
    // AF gain (factor from dsp::volumeFactor): applied after the source, i.e. after
    // the tap for Recording, so the recording stays as it arrived.
    void setVolume(double factor) { volume_.setFactor(factor); }
    double volume() const { return volume_.factor(); }
    // The selected sound card (empty = system default), also with the null device.
    const std::string& wantedDevice() const { return wantedDevice_; }
    Stats stats() const;
    // What was played at the speaker, at 16 kHz (average of every three samples),
    // for the anti-VOX. Single reader only; returns at most `count` samples.
    std::size_t takeMonitor(std::int16_t* out, std::size_t count) { return monitor_.pop(out, count); }
    // Monitor: the microphone as it would go out, already at 48 kHz, mixed into the
    // receive audio. Single writer only (microphone thread).
    // Playback starts once kMicPrimeMs are buffered; if the buffer exceeds kMicMaxMs it
    // is trimmed so the delay does not grow (microphone and sound card have separate clocks).
    static constexpr int kMicPrimeMs = 40;
    static constexpr int kMicMaxMs = 150;
    void pushMicMonitor(const std::int16_t* data, std::size_t count) { micRing_.push(data, count); }
    // The longest delivery pause since the last call, then reset it.
    double takeLongestFeedGapMs() { return longestFeedGapMs_.exchange(0.0); }
    // RMS of the receive audio over the last 50 ms in dBFS (for the AF VU meter),
    // measured before muting. -120 = silence.
    double levelDbfs() const { return levelDbfs_; }

    // Called from miniaudio's audio thread; do not call it yourself.
    void render(std::int16_t* out, std::uint32_t frames);

private:
    struct Device;

    void feedLoop();
    // Opens the sound card; empty = success, otherwise the error.
    std::string openDevice();
    // The thread that opens, holds and closes the sound card.
    void controlLoop(std::promise<std::string>& opened);
    // In the audio thread: mix in the monitor (microphone).
    void mixMicMonitor(std::int16_t* out, std::uint32_t frames);

    Source source_;
    const bool nullDevice_;
    const std::size_t prebuffer_;
    SpscRing<std::int16_t> ring_;
    std::unique_ptr<Device> device_;
    std::thread feeder_;
    std::thread control_;
    std::mutex controlMutex_;
    std::condition_variable controlWake_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopping_{false};
    std::atomic<bool> muted_{false};
    std::atomic<bool> afMuted_{false};
    dsp::VolumeStage volume_; // applied in the feed thread
    bool priming_ = true; // audio thread only
    FillGuard guard_;     // audio thread only
    std::uint32_t fadeIn_ = 0; // samples still to fade in, audio thread only
    std::atomic<std::int64_t> trimmed_{0};
    std::atomic<std::int64_t> resets_{0};
    std::atomic<std::size_t> target_{0}; // copy of guard_.target() for stats()
    std::atomic<std::int64_t> played_{0};
    std::atomic<std::int64_t> underruns_{0};
    std::atomic<std::int64_t> dropped_{0};
    std::atomic<double> longestFeedGapMs_{0.0};
    std::string deviceName_;
    std::string wantedDevice_;
    bool deviceRequired_ = false;
    SpscRing<std::int16_t> monitor_{16'000};
    SpscRing<std::int16_t> micRing_{static_cast<std::size_t>(kRateHz) / 2}; // Monitor, 500 ms
    bool micPriming_ = true; // audio thread only
    int monitorSum_ = 0;    // audio thread only
    int monitorCount_ = 0;  // audio thread only
    double levelSum_ = 0.0;    // audio thread only
    std::uint32_t levelCount_ = 0; // audio thread only
    std::atomic<double> levelDbfs_{-120.0};
};

} // namespace styxmtr::app
