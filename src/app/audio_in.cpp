#include "app/audio_in.h"

#include <miniaudio.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <stdexcept>

#include "app/audio_devices.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "plutotrx.audio";

void captureCallback(ma_device* device, void* /*output*/, const void* input, ma_uint32 frames) {
    static_cast<AudioIn*>(device->pUserData)
        ->capture(static_cast<const std::int16_t*>(input), frames, device->capture.channels);
}

std::string formatText(ma_format format, ma_uint32 channels, ma_uint32 rate) {
    return std::string(ma_get_format_name(format)) + ", " + std::to_string(channels) + " Kanal/Kanäle, " +
           std::to_string(rate) + " Hz";
}

} // namespace

std::string withoutWindowsNumber(const std::string& name) {
    // "(<digits>- " directly after an opening parenthesis
    const std::size_t open = name.find('(');
    if (open == std::string::npos) {
        return name;
    }
    std::size_t pos = open + 1;
    while (pos < name.size() && name[pos] >= '0' && name[pos] <= '9') {
        ++pos;
    }
    if (pos == open + 1 || name.compare(pos, 2, "- ") != 0) {
        return name;
    }
    return name.substr(0, open + 1) + name.substr(pos + 2);
}

struct AudioIn::Device {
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

// One second of buffer: if the consumer stalls, the newest samples are dropped.
AudioIn::AudioIn(Sink sink, bool nullDevice, std::string deviceName)
    : sink_(std::move(sink)), nullDevice_(nullDevice || deviceName == kNoAudioDevice), ring_(kRateHz),
      wantedDevice_(std::move(deviceName)) {}

AudioIn::~AudioIn() {
    stop();
}

// Like AudioOut: setup and teardown in a separate thread (COM under WASAPI).
void AudioIn::start() {
    if (running_) {
        return;
    }
    stopping_ = false;
    missing_ = false;
    std::promise<std::string> opened;
    std::future<std::string> result = opened.get_future();
    control_ = std::thread([this, &opened] { controlLoop(opened); });
    const std::string error = result.get();
    if (!error.empty()) {
        control_.join();
        throw std::runtime_error(error);
    }
    running_ = true;
    log::info(kLog, "Mikrofon " + (deviceName_.empty() ? std::string("der Soundkarte") : deviceName_) + ", " +
                        std::to_string(kRateHz) + " Hz (Gerät liefert " + deviceFormat_ + ", genommen " +
                        (channels_ >= 2 ? "Mitte aus Kanal 1 und 2" : "Kanal 1") + ")");
}

void AudioIn::controlLoop(std::promise<std::string>& opened) {
    threads::nameCurrentThread("plutotrx-mic-ctl");
    const std::string error = openDevice();
    if (!error.empty()) {
        device_.reset();
        opened.set_value(error);
        return;
    }
    deliver_ = std::thread([this] { deliverLoop(); });
    const ma_result startResult = ma_device_start(&device_->device);
    if (startResult != MA_SUCCESS) {
        stopping_ = true;
        dataWake_.notify_all();
        deliver_.join();
        device_.reset();
        opened.set_value(std::string("Mikrofon startet nicht: ") + ma_result_description(startResult));
        return;
    }
    opened.set_value({});
    {
        std::unique_lock lock(controlMutex_);
        controlWake_.wait(lock, [this] { return stopping_.load(); });
    }
    ma_device_stop(&device_->device);
    dataWake_.notify_all();
    if (deliver_.joinable()) {
        deliver_.join();
    }
    device_.reset();
}

std::string AudioIn::openDevice() {
    auto device = std::make_unique<Device>();
    ma_backend nullBackend[] = {ma_backend_null};
    const ma_result contextResult = nullDevice_ ? ma_context_init(nullBackend, 1, nullptr, &device->context)
                                                : ma_context_init(nullptr, 0, nullptr, &device->context);
    if (contextResult != MA_SUCCESS) {
        return std::string("Toneingang: ") + ma_result_description(contextResult);
    }
    device->contextReady = true;
    ma_device_config config = ma_device_config_init(ma_device_type_capture);
    // As many channels as the device has: from multichannel mixers (Zoom LiveTrak)
    // we take channels 1 and 2 ourselves instead of mixing all of them to mono. The
    // rate is converted by miniaudio, not by Windows (AUTOCONVERTPCM): its conversion
    // produced pure noise on an L6max while the mixer itself was silent.
    config.capture.format = ma_format_s16;
    config.capture.channels = 0;
    config.sampleRate = kRateHz;
    config.wasapi.noAutoConvertSRC = MA_TRUE;
    config.resampling.algorithm = ma_resample_algorithm_linear;
    config.resampling.linear.lpfOrder = MA_MAX_FILTER_ORDER; // 48 -> 16 kHz without aliasing into the voice band
    config.periodSizeInMilliseconds = 10;
    config.dataCallback = captureCallback;
    config.pUserData = this;
    ma_device_id chosen{};
    if (!wantedDevice_.empty() && !nullDevice_) {
        ma_device_info* infos = nullptr;
        ma_uint32 count = 0;
        if (ma_context_get_devices(&device->context, nullptr, nullptr, &infos, &count) == MA_SUCCESS) {
            // First the exact name, then the same name without the Windows number.
            const std::string wantedBare = withoutWindowsNumber(wantedDevice_);
            for (int pass = 0; pass < 2 && config.capture.pDeviceID == nullptr; ++pass) {
                for (ma_uint32 i = 0; i < count; ++i) {
                    const std::string name = infos[i].name;
                    if (pass == 0 ? name == wantedDevice_ : withoutWindowsNumber(name) == wantedBare) {
                        chosen = infos[i].id;
                        config.capture.pDeviceID = &chosen;
                        if (pass == 1) {
                            log::info(kLog, "Mikrofon '" + wantedDevice_ + "' heißt jetzt '" + name + "'");
                        }
                        break;
                    }
                }
            }
        }
        // No fallback to the system default: otherwise a different microphone would
        // go on air unnoticed (this happened: a microHAM instead of the Zoom).
        if (config.capture.pDeviceID == nullptr) {
            missing_ = true;
            return "Mikrofon '" + wantedDevice_ +
                   "' nicht gefunden - Senden gesperrt, bis es wieder da ist "
                   "oder im Bereich Audio ein anderes gewählt ist";
        }
    }
    const ma_result deviceResult = ma_device_init(&device->context, &config, &device->device);
    if (deviceResult != MA_SUCCESS) {
        return std::string("Mikrofon: ") + ma_result_description(deviceResult);
    }
    device->deviceReady = true;
    channels_ = device->device.capture.channels;
    deviceFormat_ = formatText(device->device.capture.internalFormat, device->device.capture.internalChannels,
                               device->device.capture.internalSampleRate);
    char name[MA_MAX_DEVICE_NAME_LENGTH + 1] = {};
    std::size_t length = 0;
    if (wantedDevice_ != kNoAudioDevice &&
        ma_device_get_name(&device->device, ma_device_type_capture, name, sizeof(name), &length) == MA_SUCCESS) {
        deviceName_ = name;
    }
    device_ = std::move(device);
    return {};
}

void AudioIn::stop() {
    {
        std::lock_guard lock(controlMutex_);
        stopping_ = true;
    }
    controlWake_.notify_all();
    dataWake_.notify_all();
    if (control_.joinable()) {
        control_.join();
    }
    running_ = false;
}

void AudioIn::capture(const std::int16_t* in, std::uint32_t frames, std::uint32_t channels) {
    if (in == nullptr || channels == 0) {
        return;
    }
    if (channels == 1) {
        dropped_ += static_cast<std::int64_t>(frames - ring_.push(in, frames));
    } else {
        // In pieces through a fixed buffer: the audio thread allocates nothing.
        constexpr std::uint32_t kPiece = 512;
        std::array<std::int16_t, kPiece> mono{};
        for (std::uint32_t done = 0; done < frames;) {
            const std::uint32_t count = std::min(frames - done, kPiece);
            for (std::uint32_t i = 0; i < count; ++i) {
                const std::int16_t* frame = in + std::size_t(done + i) * channels;
                mono[i] = static_cast<std::int16_t>((int(frame[0]) + int(frame[1])) / 2);
            }
            dropped_ += static_cast<std::int64_t>(count - ring_.push(mono.data(), count));
            done += count;
        }
    }
    if (ring_.size() >= kChunk) {
        dataWake_.notify_one();
    }
}

void AudioIn::deliverLoop() {
    threads::nameCurrentThread("plutotrx-mic");
    threads::setPriority(threads::Priority::Stream);
    std::vector<std::int16_t> chunk(kChunk);
    while (!stopping_) {
        {
            std::unique_lock lock(dataMutex_);
            dataWake_.wait_for(lock, std::chrono::milliseconds(50),
                               [this] { return stopping_ || ring_.size() >= kChunk; });
        }
        while (!stopping_ && ring_.size() >= kChunk) {
            ring_.pop(chunk.data(), kChunk);
            try {
                sink_(chunk);
            } catch (const std::exception& error) {
                log::warning(kLog, std::string("Mikrofon: ") + error.what());
            }
        }
    }
}

} // namespace styxmtr::app
