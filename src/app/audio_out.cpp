#include "app/audio_out.h"

#include <miniaudio.h>

#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <vector>

#include "app/audio_devices.h"
#include "app/audio_in.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "plutotrx.audio";

void dataCallback(ma_device* device, void* output, const void* /*input*/, ma_uint32 frames) {
    static_cast<AudioOut*>(device->pUserData)->render(static_cast<std::int16_t*>(output), frames);
}

} // namespace

struct AudioOut::Device {
    ma_context context{};
    ma_device device{};
    bool contextReady = false;
    bool deviceReady = false;

    ~Device() {
        if (deviceReady) {
            ma_device_uninit(&device);
        }
        if (contextReady) {
            ma_context_uninit(&context);
        }
    }
};

AudioOut::AudioOut(Source source, bool nullDevice, int prebufferMs, int capacityMs, std::string deviceName)
    : source_(std::move(source)), nullDevice_(nullDevice || deviceName == kNoAudioDevice),
      prebuffer_(static_cast<std::size_t>(kRateHz) * static_cast<std::size_t>(std::max(prebufferMs, 0)) / 1000U),
      ring_(static_cast<std::size_t>(kRateHz) * static_cast<std::size_t>(std::max(capacityMs, 50)) / 1000U),
      // High-water mark: prebuffer plus 200 ms, over the network (large prebuffer)
      // plus the prebuffer once more; always below the ring's ceiling.
      guard_(prebuffer_, kRateHz / 5, ring_.capacity() * 9 / 10, static_cast<std::size_t>(kRateHz) * kHoldMs / 1000U),
      target_(prebuffer_), wantedDevice_(std::move(deviceName)) {}

AudioOut::~AudioOut() {
    stop();
}

// The sound card lives in a separate thread (`plutotrx-audio-ctl`): under WASAPI
// miniaudio calls CoUninitialize when opening, even if its own CoInitializeEx
// did not take effect (miniaudio.h, "weird COM init/uninit"). In the GUI thread
// Qt has already set up COM as STA; miniaudio took away Qt's initialization, and
// StyXmtr crashed on exit. In a fresh thread COM is unused, and setup and
// teardown stay together there.
void AudioOut::start() {
    if (running_) {
        return;
    }
    stopping_ = false;
    priming_ = true;
    std::promise<std::string> opened;
    std::future<std::string> result = opened.get_future();
    control_ = std::thread([this, &opened] { controlLoop(opened); });
    const std::string error = result.get();
    if (!error.empty()) {
        control_.join();
        throw std::runtime_error(error);
    }
    running_ = true;
    log::info(kLog, "Ton an " + (deviceName_.empty() ? std::string("der Soundkarte") : deviceName_) + ", " +
                        std::to_string(kRateHz) + " Hz");
}

void AudioOut::controlLoop(std::promise<std::string>& opened) {
    threads::nameCurrentThread("plutotrx-audio-ctl");
    const std::string error = openDevice();
    if (!error.empty()) {
        device_.reset();
        opened.set_value(error);
        return;
    }
    feeder_ = std::thread([this] { feedLoop(); });
    const ma_result startResult = ma_device_start(&device_->device);
    if (startResult != MA_SUCCESS) {
        stopping_ = true;
        feeder_.join();
        device_.reset();
        opened.set_value(std::string("Soundkarte startet nicht: ") + ma_result_description(startResult));
        return;
    }
    opened.set_value({}); // from here on `opened` no longer belongs to us
    {
        std::unique_lock lock(controlMutex_);
        controlWake_.wait(lock, [this] { return stopping_.load(); });
    }
    ma_device_stop(&device_->device);
    if (feeder_.joinable()) {
        feeder_.join();
    }
    device_.reset();
}

std::string AudioOut::openDevice() {
#if defined(__linux__)
    // Otherwise PipeWire (via pipewire-pulse) takes miniaudio's 10 ms literally
    // and clocks the whole graph with 128 samples (2.7 ms). The Pi could not
    // always keep up: every 2 to 3 s a block was late (pw-top ERR), with a click
    // in the headphones. With 40 ms it runs with 480 samples without errors.
    // A value already set by the user is kept.
    setenv("PULSE_LATENCY_MSEC", "40", 0);
#endif
    auto device = std::make_unique<Device>();
    ma_backend nullBackend[] = {ma_backend_null};
    const ma_result contextResult = nullDevice_ ? ma_context_init(nullBackend, 1, nullptr, &device->context)
                                                : ma_context_init(nullptr, 0, nullptr, &device->context);
    if (contextResult != MA_SUCCESS) {
        return std::string("Tonausgabe: ") + ma_result_description(contextResult);
    }
    device->contextReady = true;

    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_s16;
    config.playback.channels = 1; // miniaudio spreads mono to all channels
    config.sampleRate = kRateHz;
    config.periodSizeInMilliseconds = 10;
    config.dataCallback = dataCallback;
    config.pUserData = this;
    // A selected sound card by its name; if it is missing, the system default.
    ma_device_id chosen{};
    if (!wantedDevice_.empty() && !nullDevice_) {
        ma_device_info* infos = nullptr;
        ma_uint32 count = 0;
        if (ma_context_get_devices(&device->context, &infos, &count, nullptr, nullptr) == MA_SUCCESS) {
            // First the exact name, then the same name without the Windows number
            // (a USB sound card plugged in again, as with the microphone).
            const std::string wantedBare = withoutWindowsNumber(wantedDevice_);
            for (int pass = 0; pass < 2 && config.playback.pDeviceID == nullptr; ++pass) {
                for (ma_uint32 i = 0; i < count; ++i) {
                    const std::string name = infos[i].name;
                    if (pass == 0 ? name == wantedDevice_ : withoutWindowsNumber(name) == wantedBare) {
                        chosen = infos[i].id;
                        config.playback.pDeviceID = &chosen;
                        break;
                    }
                }
            }
        }
        if (config.playback.pDeviceID == nullptr) {
            if (deviceRequired_) {
                return "Soundkarte '" + wantedDevice_ + "' nicht gefunden";
            }
            log::warning(kLog, "Soundkarte '" + wantedDevice_ + "' nicht gefunden - es gilt die Vorgabe des Systems");
        }
    }
    const ma_result deviceResult = ma_device_init(&device->context, &config, &device->device);
    if (deviceResult != MA_SUCCESS) {
        return std::string("Soundkarte: ") + ma_result_description(deviceResult);
    }
    device->deviceReady = true;
    char name[MA_MAX_DEVICE_NAME_LENGTH + 1] = {};
    std::size_t length = 0;
    if (wantedDevice_ != kNoAudioDevice &&
        ma_device_get_name(&device->device, ma_device_type_playback, name, sizeof(name), &length) == MA_SUCCESS) {
        deviceName_ = name;
    }
    device_ = std::move(device);
    return {};
}

void AudioOut::stop() {
    {
        std::lock_guard lock(controlMutex_);
        stopping_ = true;
    }
    controlWake_.notify_all();
    if (control_.joinable()) {
        control_.join();
    }
    running_ = false;
}

void AudioOut::feedLoop() {
    threads::nameCurrentThread("plutotrx-audio-feed");
    threads::setPriority(threads::Priority::Stream);
    std::vector<std::int16_t> values;
    dsp::FVec loud;
    auto lastArrival = std::chrono::steady_clock::now();
    while (!stopping_) {
        std::string pcm;
        try {
            pcm = source_(0.1);
        } catch (const std::exception& error) {
            log::warning(kLog, std::string("Ton vom Rig: ") + error.what());
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        if (pcm.empty()) {
            continue;
        }
        const auto now = std::chrono::steady_clock::now();
        const double gapMs = std::chrono::duration<double, std::milli>(now - lastArrival).count();
        lastArrival = now;
        if (gapMs > longestFeedGapMs_.load()) {
            longestFeedGapMs_ = gapMs;
        }
        values.resize(pcm.size() / 2);
        std::memcpy(values.data(), pcm.data(), values.size() * 2); // little endian like the wire protocol
        // Volume after the source (and therefore after Recording).
        loud.resize(values.size());
        for (std::size_t i = 0; i < values.size(); ++i) {
            loud[i] = float(values[i]) / 32768.0f;
        }
        loud = volume_(loud);
        for (std::size_t i = 0; i < values.size(); ++i) {
            values[i] = std::int16_t(std::clamp(std::lround(double(loud[i]) * 32768.0), -32768L, 32767L));
        }
        const std::size_t written = ring_.push(values.data(), values.size());
        dropped_ += static_cast<std::int64_t>(values.size() - written);
    }
}

void AudioOut::render(std::int16_t* out, std::uint32_t frames) {
    std::size_t done = 0;
    if (priming_ && ring_.size() >= std::max<std::size_t>(guard_.target(), 1)) {
        priming_ = false;
        // Playback start: whatever arrived beyond the prebuffer was never played.
        trimmed_ += static_cast<std::int64_t>(ring_.skip(guard_.atStart(ring_.size())));
    }
    if (!priming_) {
        const std::size_t fill = ring_.size();
        done = ring_.pop(out, frames);
        if (done < frames) {
            priming_ = true;
            fadeIn_ = 0;
            ++underruns_;
            // The pause was longer than the prebuffer: more next time.
            guard_.grow(static_cast<std::size_t>(kRateHz) * kGrowMs / 1000U, ring_.capacity() * 6 / 10);
            target_ = guard_.target();
        }
        // Fade in after a trim (may span several requests).
        for (std::size_t i = 0; i < done && fadeIn_ > 0; ++i, --fadeIn_) {
            const double gain = 1.0 - double(fadeIn_) / double(kFadeFrames);
            out[i] = static_cast<std::int16_t>(std::lround(double(out[i]) * gain));
        }
        if (!priming_ && guard_.whilePlaying(fill, frames)) {
            // Too full for too long: fade out, trim to the prebuffer, fade in.
            const std::size_t fade = std::min<std::size_t>(done, kFadeFrames);
            for (std::size_t i = 0; i < fade; ++i) {
                const double gain = double(fade - 1 - i) / double(fade);
                out[done - fade + i] = static_cast<std::int16_t>(std::lround(double(out[done - fade + i]) * gain));
            }
            const std::size_t left = ring_.size();
            if (left > guard_.target()) {
                ring_.skip(left - guard_.target());
            }
            fadeIn_ = kFadeFrames;
            ++resets_;
        }
    }
    std::fill(out + done, out + frames, std::int16_t{0});
    // AF VU: the receive audio as it arrives, even when muted.
    for (std::uint32_t i = 0; i < frames; ++i) {
        const double v = double(out[i]) / 32768.0;
        levelSum_ += v * v;
    }
    levelCount_ += frames;
    if (levelCount_ >= std::uint32_t(kRateHz / 20)) {
        const double rms = std::sqrt(levelSum_ / double(levelCount_));
        levelDbfs_ = rms > 1e-6 ? 20.0 * std::log10(rms) : -120.0;
        levelSum_ = 0.0;
        levelCount_ = 0;
    }
    if (muted_ || afMuted_) {
        std::fill(out, out + done, std::int16_t{0});
    }
    // Tap for the anti-VOX: what actually goes out, at 16 kHz.
    for (std::uint32_t i = 0; i < frames; ++i) {
        monitorSum_ += out[i];
        if (++monitorCount_ == 3) {
            const auto v = static_cast<std::int16_t>(monitorSum_ / 3);
            monitor_.push(&v, 1);
            monitorSum_ = 0;
            monitorCount_ = 0;
        }
    }
    // Only after the tap: the anti-VOX must not see our own microphone as
    // speaker output, and the AF VU keeps showing only the received audio.
    mixMicMonitor(out, frames);
    played_ += static_cast<std::int64_t>(done);
}

void AudioOut::mixMicMonitor(std::int16_t* out, std::uint32_t frames) {
    const std::size_t prime = static_cast<std::size_t>(kRateHz) * kMicPrimeMs / 1000U;
    const std::size_t fill = micRing_.size();
    if (micPriming_) {
        if (fill < prime) {
            return;
        }
        micPriming_ = false;
    }
    if (fill > static_cast<std::size_t>(kRateHz) * kMicMaxMs / 1000U) {
        micRing_.skip(fill - prime);
    }
    // Same volume as the receive audio (AF), so the control applies here too.
    const double gain = volume_.factor();
    std::int16_t chunk[512];
    std::uint32_t done = 0;
    while (done < frames) {
        const std::size_t want = std::min<std::size_t>(frames - done, std::size(chunk));
        const std::size_t got = micRing_.pop(chunk, want);
        for (std::size_t i = 0; i < got; ++i) {
            const long mixed = long(out[done + i]) + std::lround(double(chunk[i]) * gain);
            out[done + i] = static_cast<std::int16_t>(std::clamp(mixed, -32768L, 32767L));
        }
        done += static_cast<std::uint32_t>(got);
        if (got < want) {
            micPriming_ = true; // monitor off or gap: collect a buffer again
            break;
        }
    }
}

AudioOut::Stats AudioOut::stats() const {
    Stats stats;
    stats.played = played_;
    stats.underruns = underruns_;
    stats.dropped = dropped_;
    stats.trimmed = trimmed_;
    stats.resets = resets_;
    stats.targetMs = 1000.0 * double(target_.load()) / kRateHz;
    stats.bufferedMs = 1000.0 * double(ring_.size()) / kRateHz;
    stats.device = deviceName_;
    return stats;
}

} // namespace styxmtr::app
