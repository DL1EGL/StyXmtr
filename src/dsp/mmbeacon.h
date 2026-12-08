// Receives the QO-100 multimedia beacon. Port of plutotrx/dsp/mmbeacon.py (the
// Python predecessor in the AdalmPluto project); measurements and reasoning are
// documented there.
//
// A separate branch next to the beacon measurement: NCO and decimator on the
// device's I/Q stream, demodulated block by block (6 s with 1 s overlap) in its
// own thread: matched filter RRC 0.2, symbol timing after Oerder-Meyr, residual
// frequency from the 7th power (two passes), phase from the 7th power, header
// search in all seven rotations, then hsframe::decodeFrame.
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#include "dsp/hsframe.h"
#include "dsp/resample.h"

namespace styxmtr::dsp::mmbeacon {

inline constexpr double kCenterHz = 10'489'994'960.0;
inline constexpr double kBaud = 2400.0;
inline constexpr double kRrcBeta = 0.2;
inline constexpr int kRrcSpan = 8;
inline constexpr double kTargetRateHz = 8 * kBaud;
inline constexpr double kCutoffHz = 3'600.0;
inline constexpr int kTimingBlock = 512;
inline constexpr int kFreqBlock = 4096;
inline constexpr int kFreqHop = 1024;
inline constexpr double kFreqMinPeak = 5.0;
inline constexpr int kPhaseWindow = 32;
inline constexpr int kNormalizeWindow = 2048;
inline constexpr int kMaxHeaderErrors = 2;
inline constexpr double kBlockS = 6.0;
inline constexpr double kOverlapS = 1.0;
inline constexpr double kEdgeGuardHz = 10'000.0;
inline constexpr double kSyncHoldS = 15.0;
inline constexpr double kCoarseSearchHz = 2'000.0;
inline constexpr int kCoarseNfft = 4096;
inline constexpr double kCoarseMinRatio = 2.0;

std::vector<float> rrcTaps(double sps, double beta = kRrcBeta, int span = kRrcSpan);
std::optional<double> coarseOffset(const CVec& x, double rateHz);

struct BlockResult {
    std::vector<std::pair<double, hsframe::Frame>> frames; // position in the block (baseband sample)
    int candidates = 0;
    std::optional<double> merDb;
    std::optional<double> freqHz;
};

// One block of baseband (beacon roughly in the middle) to frames.
BlockResult demodulate(const CVec& x, double rateHz);

struct ReceiverStatus {
    bool inBand = false;
    bool active = false;
    bool synced = false;
    std::optional<double> lastFrameAgeS;
    std::optional<double> merDb;
    std::optional<double> freqHz;
    std::int64_t blocks = 0;
    std::int64_t droppedBlocks = 0;
    std::int64_t candidates = 0;
    double computeS = 0.0;
};

// The branch next to the beacon measurement: feed runs in the beacon measurement
// thread and does only the cheap work; once a block is full, it goes to the own
// thread. If that thread cannot keep up, the block is dropped and counted.
class Receiver {
public:
    using FrameSink = std::function<void(const hsframe::Frame&)>;
    Receiver(double rateHz, FrameSink sink, bool synchronous = false);
    ~Receiver();

    // One I/Q block of the device; shiftHz moves the beacon to 0 Hz.
    void feed(const CVec& iq, double shiftHz);
    // Break: not locked, not in range, or blocks lost.
    void pause();
    void stop();
    ReceiverStatus status() const;
    double outRateHz() const { return outRate_; }
    // Evaluate one block (tests); returns the newly reported frames.
    std::vector<hsframe::Frame> process(std::int64_t epoch, std::int64_t start, const CVec& data);

private:
    void handOver();
    void run();

    double rate_;
    FrameSink sink_;
    bool synchronous_;
    Nco nco_;
    Decimator decimator_;
    double outRate_;
    std::size_t block_;
    std::size_t overlap_;
    CVec held_;
    std::int64_t start_ = 0;
    std::int64_t epoch_ = 0;
    bool inBand_ = false;
    bool active_ = false;

    // The worker thread and its queue (at most two blocks).
    struct Job {
        std::int64_t epoch;
        std::int64_t start;
        CVec data;
    };
    std::thread thread_;
    std::mutex queueMutex_;
    std::condition_variable queueReady_;
    std::deque<Job> queue_;
    bool stopping_ = false;

    mutable std::mutex mutex_;
    double reportedUntil_ = -1.0;
    std::int64_t seenEpoch_ = 0;
    std::int64_t blocks_ = 0;
    std::int64_t droppedBlocks_ = 0;
    std::int64_t candidates_ = 0;
    std::optional<double> merDb_;
    std::optional<double> freqHz_;
    std::optional<double> lastFrameAt_;
    double computeS_ = 0.0;
    std::atomic<bool> inBandFlag_{false};
    std::atomic<bool> activeFlag_{false};
};

} // namespace styxmtr::dsp::mmbeacon
