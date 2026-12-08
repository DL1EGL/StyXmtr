// Audio files for recording: write WAV, read WAV and MP3 (miniaudio), write MP3
// (LAME, loaded at runtime).
//
// LAME (LGPL) ships as a separate library next to StyXmtr: libmp3lame.dll on
// Windows, libmp3lame.0.dylib in the .app bundle, on the Pi libmp3lame0 from the
// package repositories. Without it, only WAV is available.
#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace styxmtr::app::audiofile {

// Same as LogRunner's recording (audio/recorder.py): the loudest point goes to -1 dBFS,
// at most 40 dB of gain, silence (below -80 dBFS) stays as it is.
inline constexpr double kTargetDbfs = -1.0;
inline constexpr double kMaxGainDb = 40.0;
inline constexpr double kSilenceDbfs = -80.0;

// By how many dB a recording with this peak value (16 bit) is raised.
// 0 if there is nothing to do.
double gainForPeak(int peak);

// Writes a WAV file (16 bit, mono) piece by piece; the header is filled in on
// close.
class WavWriter {
public:
    WavWriter() = default;
    ~WavWriter();
    bool open(const std::filesystem::path& path, int rateHz);
    bool write(const std::int16_t* values, std::size_t count);
    bool close();
    bool isOpen() const { return file_.is_open(); }

private:
    std::ofstream file_;
    int rateHz_ = 0;
    std::uint64_t bytes_ = 0;
};

// Reads WAV or MP3, converted to 16 bit mono at `rateHz`.
class Reader {
public:
    Reader();
    ~Reader();
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;
    // Empty = success, otherwise the reason.
    std::string open(const std::filesystem::path& path, int rateHz);
    // Returns how many values were read (fewer at the end).
    std::size_t read(std::int16_t* out, std::size_t count);
    // Length in samples at the target rate (0 if unknown).
    std::uint64_t length() const { return length_; }
    void close();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::uint64_t length_ = 0;
};

// MP3 via LAME.
class Mp3Encoder {
public:
    // Whether LAME can be loaded; otherwise `why` receives the reason.
    static bool available(std::string* why = nullptr);
    explicit Mp3Encoder(int rateHz);
    ~Mp3Encoder();
    Mp3Encoder(const Mp3Encoder&) = delete;
    Mp3Encoder& operator=(const Mp3Encoder&) = delete;
    bool ok() const { return handle_ != nullptr; }
    std::string encode(const std::int16_t* values, std::size_t count);
    std::string flush();

private:
    void* handle_ = nullptr;
};

// Stores the raw recording (our own WAV, 16 bit mono) as the finished file:
// `gainDb` louder, as WAV or MP3. Empty = success, otherwise the reason.
std::string finish(const std::filesystem::path& raw, const std::filesystem::path& target, bool mp3, double gainDb);

} // namespace styxmtr::app::audiofile
