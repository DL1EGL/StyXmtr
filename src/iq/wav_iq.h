// I/Q as WAV/RF64: the Recording in layout 2, like Data (IQ) Recording in SDR Console.
//
// Two channels: left I, right Q. 16-bit integer (the Pluto's 12-bit value
// shifted left by 4 bits, so lossless) or 32-bit float. Up to 4 GB it is an
// ordinary WAV file; beyond that it becomes RF64 (EBU 3306) on close:
// the space for the ds64 chunk is reserved as JUNK from the start.
//
// The chunk "styx" holds the description as JSON (IqMeta: rate, LO, LNB LO,
// timestamp). We also read foreign files without it; the center frequency then
// comes from the file name (e.g. "..._10489750kHz.wav" or "... 10489.750MHz.wav").
//
// Splitting: parts are named <name>_001.wav, <name>_002.wav ... The reader appends
// the following parts by itself, like SDR Console.
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <memory>
#include <thread>
#include <vector>

#include "dsp/types.h"
#include "iq/recording.h"

namespace styxmtr::iq {

// One part: writes blocks and on close sets the sizes and, if needed, RF64.
class WavIqFile {
public:
    // bits: 16 (integer) or 32 (float). Throws std::runtime_error.
    WavIqFile(const std::filesystem::path& path, int bits, const IqMeta& meta);
    ~WavIqFile();
    WavIqFile(const WavIqFile&) = delete;
    WavIqFile& operator=(const WavIqFile&) = delete;

    void write(const dsp::CVec& samples);
    void close();
    std::uint64_t dataBytes() const { return dataBytes_; }

private:
    std::ofstream out_;
    int bits_;
    std::uint64_t dataStart_ = 0;
    std::uint64_t dataBytes_ = 0;
    std::vector<char> buffer_;
    bool closed_ = false;
};

// The recording with its own writer thread: the processing thread only hands
// blocks in and never waits for the disk.
class WavIqRecorder {
public:
    // base: full path without extension. splitBytes 0 = a single file.
    WavIqRecorder(const std::string& base, int bits, std::uint64_t splitBytes, IqMeta meta);
    ~WavIqRecorder();
    WavIqRecorder(const WavIqRecorder&) = delete;
    WavIqRecorder& operator=(const WavIqRecorder&) = delete;

    void push(const dsp::CVec& block);
    void stop();

    struct Status {
        std::string firstPath;
        std::string currentPath;
        int files = 0;
        std::uint64_t bytes = 0;
        std::int64_t samples = 0;
        std::int64_t dropped = 0; // blocks the disk did not take fast enough
        double seconds = 0.0;
        std::string error;
    };
    Status status() const;
    const std::string& firstPath() const { return firstPath_; }

    // Maximum number of blocks waiting (about 3 s at 1.344 MS/s).
    static constexpr std::size_t kMaxQueued = 64;

private:
    void run();
    std::filesystem::path partPath(int index) const;
    void openPart();

    std::string base_;
    int bits_;
    std::uint64_t splitBytes_;
    IqMeta meta_;
    std::string firstPath_;

    mutable std::mutex mutex_;
    std::condition_variable ready_;
    std::deque<dsp::CVec> queue_;
    bool stopping_ = false;
    Status status_;

    std::unique_ptr<WavIqFile> file_; // writer thread only
    std::thread thread_;
};

// Reads an I/Q file and the parts following it as one stream.
class WavIqReader {
public:
    // Empty = success, otherwise the reason.
    std::string open(const std::string& path);

    double sampleRateHz() const { return rate_; }
    int bits() const { return bits_; }
    bool isFloat() const { return float_; }
    // Center frequency of the recording (downlink or at the antenna), 0 = unknown.
    double centerHz() const { return centerHz_; }
    // From the styx chunk, otherwise empty.
    const std::optional<IqMeta>& meta() const { return meta_; }
    std::int64_t lengthSamples() const { return total_; }
    std::int64_t position() const { return position_; }
    const std::string& path() const { return firstPath_; }

    // Fills out (size stays the same); returns how many samples came from the file.
    std::size_t read(dsp::CVec& out);

    // The center frequency from a file name; 0 if it contains none.
    static double centerFromName(const std::string& fileName);

private:
    struct Part {
        std::filesystem::path path;
        std::uint64_t dataStart = 0;
        std::uint64_t dataBytes = 0;
    };
    std::string readHeader(const std::filesystem::path& path, Part& part, bool first);
    bool openPartAt(std::size_t index);

    std::vector<Part> parts_;
    std::size_t current_ = 0;
    std::ifstream in_;
    std::uint64_t leftInPart_ = 0;
    double rate_ = 0.0;
    int bits_ = 0;
    int format_ = 0;
    bool float_ = false;
    double centerHz_ = 0.0;
    std::optional<IqMeta> meta_;
    std::int64_t total_ = 0;
    std::int64_t position_ = 0;
    std::string firstPath_;
    std::vector<char> buffer_;
};

} // namespace styxmtr::iq
