#include "app/audio_devices.h"

#include <miniaudio.h>

#include <thread>

namespace styxmtr::app {

AudioDevices listAudioDevices() {
    AudioDevices out;
    std::thread worker([&out] {
        ma_context context;
        if (ma_context_init(nullptr, 0, nullptr, &context) != MA_SUCCESS) {
            return;
        }
        ma_device_info* playback = nullptr;
        ma_uint32 playbackCount = 0;
        ma_device_info* capture = nullptr;
        ma_uint32 captureCount = 0;
        if (ma_context_get_devices(&context, &playback, &playbackCount, &capture, &captureCount) == MA_SUCCESS) {
            for (ma_uint32 i = 0; i < playbackCount; ++i) {
                out.playback.emplace_back(playback[i].name);
                if (playback[i].isDefault) {
                    out.defaultPlayback = playback[i].name;
                }
            }
            for (ma_uint32 i = 0; i < captureCount; ++i) {
                out.capture.emplace_back(capture[i].name);
                if (capture[i].isDefault) {
                    out.defaultCapture = capture[i].name;
                }
            }
        }
        ma_context_uninit(&context);
    });
    worker.join();
    return out;
}

} // namespace styxmtr::app
