// I/Q files: format, writer, reader. Port of plutotrx/iq/recording.py (the Python predecessor in
// the AdalmPluto project).
//
// name.iq       Raw data, I and Q alternating, int16 little endian, exactly as
//               the Pluto delivers them: 4 bytes per sample.
// name.iq.json  Description alongside (rate, LO, LNB LO, gain,
//               timestamp, free note). Rewritten on every close,
//               so that even an aborted attempt can still be evaluated.
//
// int16 instead of complex64 because the Pluto delivers 12 bits: the path
// int16 -> float32 -> int16 is lossless, and the file is half the size.
#pragma once

#include <cstdint>
#include <fstream>
#include <optional>
#include <string>
#include <utility>

#include "dsp/types.h"
#include "wire/value.h"

namespace styxmtr::iq {

inline constexpr double kFullScale = 2048.0;
inline const std::string kDataSuffix = ".iq";
inline const std::string kMetaSuffix = ".iq.json";

struct IqMeta {
    double sampleRateHz = 0.0;
    double loHz = 0.0; // Pluto LO at the IF level (after the LNB)
    double lnbLoHz = 9'750'000'000.0;
    double fullScale = kFullScale;
    std::string dtype = "int16";
    std::string layout = "iq_interleaved";
    std::optional<double> rxGainDb;
    std::string rxGainMode;
    std::string startedAt;
    std::int64_t samples = 0;
    wire::Value stats = wire::Value::map();
    wire::Value device = wire::Value::map();
    std::string note;

    double seconds() const { return sampleRateHz > 0.0 ? double(samples) / sampleRateHz : 0.0; }
    double downlinkCenterHz() const { return loHz + lnbLoHz; }
    wire::Value toValue() const;
    static IqMeta fromValue(const wire::Value& data);
};

// (data path, description path) from a name with or without extension.
std::pair<std::string, std::string> pathsFor(const std::string& path);

// The current time (UTC) like datetime.now(UTC).isoformat(timespec="milliseconds").
std::string isoNow();

class IqWriter {
public:
    // Throws std::runtime_error if the file cannot be created.
    IqWriter(const std::string& path, IqMeta meta, std::int64_t maxBytes = 0);
    ~IqWriter();
    IqWriter(const IqWriter&) = delete;
    IqWriter& operator=(const IqWriter&) = delete;

    bool full() const { return maxBytes_ > 0 && bytes_ >= maxBytes_; }
    // Appends a block; returns the number of samples written.
    std::int64_t write(const dsp::CVec& samples);
    void close();
    const std::string& dataPath() const { return dataPath_; }
    const IqMeta& meta() const { return meta_; }

private:
    void writeMeta();

    std::string dataPath_;
    std::string metaPath_;
    IqMeta meta_;
    std::int64_t maxBytes_;
    std::int64_t bytes_ = 0;
    std::ofstream out_;
    bool closed_ = false;
};

class IqReader {
public:
    explicit IqReader(const std::string& path);
    const IqMeta& meta() const { return meta_; }
    std::int64_t samplesInFile() const { return samplesInFile_; }
    dsp::CVec readAll() const;

private:
    std::string dataPath_;
    std::string metaPath_;
    IqMeta meta_;
    std::int64_t samplesInFile_ = 0;
};

// int16 pairs to complex64, normalized to full scale 1.
dsp::CVec toComplex(const std::string& raw, double fullScale);

} // namespace styxmtr::iq
