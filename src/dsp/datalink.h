// Own data mode for files in an SSB channel, made for a satellite transponder: one
// carrier with 2100 symbols a second, 2520 Hz wide around 1550 Hz, BPSK to 16APSK with
// LDPC codes. Against HamDRM it needs about 5 dB less for the same speed, has lower
// peaks and stands phase noise. datalink_frame.h describes what goes on the air.
//
// A file travels in blocks. Each says by itself to which file it belongs, where in it
// its bytes go and who sends it, so blocks may come in any order, twice, or later at
// another stage. Spare blocks at the end may follow: each stands in for any one that got
// lost. No Qt.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp::datalink {

// Slow and robust to fast; the numbers go on the air.
enum class Stage : std::uint8_t { Bpsk1_2 = 0, Qpsk1_2 = 1, Qpsk3_4 = 2, Psk8_2_3 = 3, Apsk16_2_3 = 4, Apsk16_3_4 = 5 };
inline constexpr int kStages = 6;

const char* stageName(Stage stage); // "QPSK 1/2"
// Bits of the file per second in full blocks.
double netRate(Stage stage);

// Bytes of the transfer, which is the file with its name in front of it.
struct Range {
    int from = 0;
    int bytes = 0;
    bool operator==(const Range&) const = default;
};

struct TxFile {
    std::string name;     // characters outside plain ASCII become "_"
    std::string callsign; // the first twelve characters go out: A-Z, 0-9 and "/"
    std::vector<std::uint8_t> data;
};

struct Transmission {
    FVec audio;           // -1..1 at kTxRateHz, the highest envelope peak at kTxPeak
    double seconds = 0.0; // with the silence at both ends
    int blocks = 0;
    int bytes = 0;            // of the whole transfer
    std::uint32_t id = 0;     // of the transfer; the same file always has the same
    double crestDb = 0.0;     // envelope of the SSB signal: peak over mean
};

inline constexpr int kTxRateHz = 16'000; // like the microphone path
inline constexpr double kTxPeak = 0.891; // -1 dBFS
inline constexpr double kTxLeadS = 0.4;  // silence while the rig keys
inline constexpr double kTxTailS = 0.2;
inline constexpr std::size_t kMaxFileBytes = 4U << 20U;

// The spare blocks for a transfer, that is, as many blocks may get lost: `percent` of its
// long blocks, rounded. None below half a block, and none from 256 blocks on.
int spareBlocks(Stage stage, std::size_t transferBytes, int percent);

// How long it takes, without making the audio.
double txSeconds(Stage stage, const std::string& name, std::size_t bytes, const std::vector<Range>& only = {},
                 int sparePercent = 0);

// `only`: send just these bytes of the transfer again, without spare blocks; empty =
// everything. Throws std::invalid_argument for an empty file, one that is too large, or a
// range outside.
Transmission transmission(Stage stage, const TxFile& file, const std::vector<Range>& only = {}, int sparePercent = 0);

struct File {
    std::uint32_t id = 0;
    std::string name; // as sent, after hamdrm::safeFileName(); never empty
    std::string callsign;
    std::vector<std::uint8_t> data;
};

// A file that is still arriving: its bytes up to the last one received. Those inside
// `missing` are not known.
struct Partial {
    std::vector<std::uint8_t> data;
    std::vector<Range> missing; // of the file, ascending
};

// A transfer with gaps.
struct Unfinished {
    std::uint32_t id = 0;
    std::string name; // empty without its first block
    int bytes = 0;
    std::vector<Range> missing; // never empty, ascending
    Stage stage = Stage::Bpsk1_2; // of its last block
};

struct Status {
    bool receiving = false; // a block is coming in
    // Of the current or the last block; 0 as long as there was none.
    Stage stage = Stage::Bpsk1_2;
    double snrDb = 0.0; // in 3 kHz, of the last good block
    double offsetHz = 0.0;
    std::uint64_t blocksOk = 0;
    std::uint64_t blocksBad = 0;
    // The current or the last file.
    std::uint32_t id = 0;
    std::string name; // empty until its first block is in
    std::string callsign;
    int bytes = 0; // 0 = none yet
    int bytesReceived = 0;
    std::vector<Range> missing; // all, ascending
    bool fileDone = false;
};

// Not thread safe: feed() and the queries belong to one thread.
class Receiver {
public:
    // Any rate from 8 kHz on whose ratio to 8.4 kHz is not too odd (48000, 44100,
    // 16000, 12000, 8000 ...); otherwise std::invalid_argument.
    explicit Receiver(double rateHz);
    ~Receiver();
    Receiver(const Receiver&) = delete;
    Receiver& operator=(const Receiver&) = delete;

    // Decodes a block as soon as it is complete, on this thread.
    void feed(const float* samples, std::size_t count);
    // After tuning: forgets the signal, keeps the parts of files.
    void reset();
    Status status() const;
    // The current file as far as it is there; empty without its first block and once it
    // is complete.
    Partial partial() const;
    // All transfers with gaps among the last ones, the latest heard first.
    std::vector<Unfinished> unfinished() const;
    // Called from feed() for every completed file.
    void onFile(std::function<void(const File&)> callback);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace styxmtr::dsp::datalink
