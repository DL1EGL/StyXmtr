// Voice keyer - eight voice memories, as in LogRunner (api/_voicekeyer.py).
//
// * The microphone is recorded before the level control; at most 30 s, anything
//   shorter than 0.3 s is not kept (a double click does not empty a memory).
// * Transmission uses the same path as speech: the recording takes the
//   microphone's place in step with it.
// * A click on a memory transmits immediately, another click aborts; another
//   memory while transmitting is rejected.
// * Repeat (endless) and the pause in between apply to all eight; during the
//   pause, the rig receives.
// * Also aborted by own keying (PTT, VOX) - the transmit section handles that.
//
// The files live in ~/StyXmtr/voicekeyer: m1.wav to m8.wav (WAV, PCM, mono,
// 16 bit, 16 kHz), plus settings.json. A file in another format counts as empty.
#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace styxmtr::app {

class VoiceKeyer {
public:
    static constexpr int kSlots = 8;
    static constexpr int kRateHz = 16'000;
    static constexpr double kMaxRecordS = 30.0;
    static constexpr double kMinRecordS = 0.3;
    static constexpr double kPauseMinS = 1.0;
    static constexpr double kPauseMaxS = 120.0;
    static constexpr double kPauseDefaultS = 5.0;
    static constexpr double kTailS = 0.4; // PTT stays, the audio is still in the pipeline

    enum class Ptt { Keep, On, Off };

    struct SlotInfo {
        int slot = 0;
        bool filled = false;
        double seconds = 0.0;
    };
    struct State {
        std::vector<SlotInfo> slots;
        int recording = 0; // memory currently recording (0 = none)
        int playing = 0;   // memory currently transmitting or pausing
        std::string phase; // "", "tx", "pause"
        double pauseLeftS = 0.0;
        bool repeat = false;
        double pauseS = kPauseDefaultS;
        std::string note;  // last message (e.g. rejected)
    };

    // `folder`: ~/StyXmtr/voicekeyer
    explicit VoiceKeyer(std::filesystem::path folder);

    State state() const;
    // Start or stop recording. Returns the message, empty = good.
    std::string record(int slot);
    // Start or abort transmitting.
    std::string play(int slot);
    void setOptions(bool repeat, double pauseS);
    // Stop everything that is transmitting (abort by own keying).
    void stop();
    bool active() const;

    // Per microphone chunk (sound card clock): feed the recording, and while
    // transmitting replace the chunk with the recording. `ptt` says whether the
    // PTT should now be on or off.
    std::optional<std::vector<std::int16_t>> step(const std::vector<std::int16_t>& mic, Ptt& ptt);

    static bool writeWav(const std::filesystem::path& path, const std::vector<std::int16_t>& samples);
    static std::optional<std::vector<std::int16_t>> readWav(const std::filesystem::path& path);
    // The number of samples of a file in the voice keyer's format, without reading
    // them; nullopt for a missing file or any other format.
    static std::optional<std::size_t> wavSamples(const std::filesystem::path& path);
    // Copies the files of an old folder into `to`, as long as `to` does not exist yet.
    // Returns how many, or -1 if there was nothing to take over. `from` stays as it is.
    static int takeOver(const std::filesystem::path& from, const std::filesystem::path& to);

private:
    std::filesystem::path slotPath(int slot) const;
    void loadOptions();
    void saveOptions();
    void finishRecording(); // under mutex_

    std::filesystem::path folder_;
    mutable std::mutex mutex_;
    bool repeat_ = false;
    double pauseS_ = kPauseDefaultS;
    int recording_ = 0;
    std::vector<std::int16_t> taken_;
    int playing_ = 0;
    std::string phase_;
    std::vector<std::int16_t> samples_;
    std::size_t pos_ = 0;
    std::size_t tailLeft_ = 0;
    std::size_t pauseLeft_ = 0; // in samples
    bool startPending_ = false;
    std::string note_;
};

} // namespace styxmtr::app
