// Reads the text of the middle beacon. Port of plutotrx/dsp/beacontext.py (the
// Python predecessor in the AdalmPluto project); format, sources and measurements
// are documented there.
//
// The beacon transmits in the AMSAT Phase 3 / AO-40 format: 400 bit/s,
// differential, Manchester, BPSK. Two frame types with the same text:
// uncoded (sync word 0x3915ED30, 512 bytes, CRC-16) and with FEC (5200
// channel bits for 256 bytes: two RS(160,128) words, scrambled,
// convolutionally encoded K=7, interleaved 80 x 65 with a 65-bit sync vector).
//
// Non-coherent reception: per bit, first chip half against second chip half; the
// bit is the sign of the product with the previous bit. The residual offset is
// tracked.
#pragma once

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp {

namespace beacontext {

inline constexpr double kBitRateHz = 400.0;
inline constexpr std::uint32_t kSyncUncoded = 0x3915ED30;
inline constexpr int kSyncBits = 32;
inline constexpr int kUncodedBytes = 514;
inline constexpr int kUncodedData = 512;
inline constexpr int kSyncMaxErrors = 3;
inline constexpr int kFecRows = 80;
inline constexpr int kFecCols = 65;
inline constexpr int kFecFrame = kFecRows * kFecCols;
inline constexpr int kFecData = 256;
inline constexpr int kRsN = 160;
inline constexpr int kRsK = 128;
inline constexpr int kFecCodedBytes = 2 * kRsN;
inline constexpr int kFecTail = 6;
inline constexpr double kFecSyncMin = 0.55;
inline constexpr int kLineChars = 64;
inline constexpr int kTimingAcquireBits = 400;
inline constexpr int kTimingPhases = 20;
inline constexpr double kTimingGain = 0.1;
inline constexpr double kOffsetLagS = 0.001;
inline constexpr double kOffsetSmoothing = 0.3;
inline constexpr double kCoarseMinCoherence = 0.15;
inline constexpr double kOffsetLoopGain = 0.5;
inline constexpr double kOffsetMaxHz = 300.0;
inline constexpr int kSoftKeep = kFecFrame + 1200;

std::uint16_t crc16CcittFalse(const std::vector<std::uint8_t>& data);
std::vector<std::uint8_t> pnSequence(int nbits);
std::vector<std::uint8_t> fecSyncVector();
// Soft channel symbols (positive = 1) to nbits data bits.
std::vector<std::uint8_t> viterbiDecode(const std::vector<double>& soft, int nbits);
// Corrects one RS word (160 bytes): returns the 128 data bytes and the number of
// corrected bytes, or nothing and -1.
std::pair<std::optional<std::vector<std::uint8_t>>, int> rsDecode(const std::vector<std::uint8_t>& word);
// 5200 soft values to 256 bytes.
std::pair<std::optional<std::vector<std::uint8_t>>, int> decodeFecFrame(const std::vector<double>& soft);
std::vector<std::string> textLines(const std::vector<std::uint8_t>& data);

} // namespace beacontext

struct BeaconMessage {
    std::string kind;  // "uncoded" or "fec"
    std::string block; // identifying letter of the block, e.g. "K"
    std::vector<std::string> lines;
    int corrected = 0;
    double receivedAt = 0.0; // Unix time
};

struct BeaconTextStatus {
    bool timing = false;
    std::int64_t framesUncoded = 0;
    std::int64_t framesFec = 0;
    std::int64_t failed = 0;
    std::optional<BeaconMessage> latest;
    std::map<std::string, BeaconMessage> blocks;
};

class BeaconTextDecoder {
public:
    explicit BeaconTextDecoder(double rateHz);

    void reset();
    // A chunk of the narrow stream (beacon around 0 Hz). Returns what was completed in it.
    std::vector<BeaconMessage> feed(const CDVec& narrow);
    bool timingLocked() const { return timing_; }
    double offsetHz() const { return offsetHz_; }
    // For the UI; callable from any thread (own lock).
    BeaconTextStatus status() const;
    std::int64_t framesUncoded() const;
    std::int64_t framesFec() const;
    std::int64_t failed() const;

private:
    CDVec symbols(const std::vector<double>& starts, const CDVec& csum) const;
    std::optional<double> acquire(const CDVec& csum) const;
    std::vector<float> bitsFromBuffer();
    CDVec derotate(const CDVec& x);
    double coarseResidualHz() const;
    void steer(double residualHz, double weight);
    std::int64_t end() const { return softBase_ + std::int64_t(soft_.size()); }
    void scanUncoded();
    std::vector<BeaconMessage> finishUncoded();
    void scanFecSync();
    std::vector<BeaconMessage> finishFec();

    double rate_;
    double samplesPerBit_;
    std::size_t lag_;
    CDVec x_;
    std::optional<double> t_;
    std::atomic<bool> timing_{false}; // t_ is set; for status() from other threads
    std::optional<cd> lastSym_;
    cd offsetAvg_{0.0, 0.0};
    double offsetPow_ = 0.0;
    double phase_ = 0.0;
    CDVec tail_;
    double offsetHz_ = 0.0;
    std::vector<float> soft_;
    std::int64_t softBase_ = 0;
    std::int64_t scanUnc_ = 0;
    std::int64_t scanFec_ = 0;
    std::vector<std::int64_t> pendingUnc_;
    std::vector<std::pair<std::int64_t, double>> pendingFec_;
    std::int64_t lastFecStart_ = -1'000'000'000;

    mutable std::mutex mutex_; // counters and frames read
    std::int64_t framesUncoded_ = 0;
    std::int64_t framesFec_ = 0;
    std::int64_t failed_ = 0;
    std::map<std::string, BeaconMessage> latest_;
};

} // namespace styxmtr::dsp
