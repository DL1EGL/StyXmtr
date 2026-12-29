// The I/Q stream for other programs (skimmer, panorama), today fetched by the TCI
// server: a section of the window the Pluto delivers, mixed to its centre and
// brought to 48, 96, 192 or 384 kHz.
//
// Like the auxiliary receivers it takes a copy of every block from the processing
// thread and computes in its own thread (styxmtr-iq); while nobody has a stream
// open it costs nothing. A stream nobody fetches from closes by itself, so a
// program that vanished behind the network leaves nothing running.
#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "dsp/resample.h"
#include "dsp/types.h"
#include "wire/value.h"

namespace styxmtr::rig {

// Resampling by a ratio of whole numbers in one step: the 1.344 MS/s of the
// standard rate give 384 kHz only as 2/7. One polyphase low-pass, the effort
// hardly depends on the ratio.
class RationalDecimator {
public:
    // Throws std::invalid_argument if rateOut is above rateIn or the ratio is unwieldy.
    RationalDecimator(std::int64_t rateInHz, std::int64_t rateOutHz);
    dsp::CVec operator()(const dsp::CVec& block);
    // Flat up to here on either side of the centre, and free of aliases.
    static constexpr double kFlatFraction = 0.42;

private:
    std::int64_t up_ = 1;
    std::int64_t down_ = 1;
    std::size_t size_ = 0;          // taps per phase
    std::vector<dsp::FVec> phases_; // reversed
    dsp::FVec re_;                  // history and block
    dsp::FVec im_;
    std::int64_t next_ = 0; // position of the next output in steps of 1/up_ input samples
};

// How the main chain stands for this block (as AuxContext).
struct IqContext {
    double rateHz = 0.0;
    double loHz = 0.0;
    double lnbLoHz = 0.0;
    double beaconOffsetHz = 0.0;
    // Simplex on a direct band while transmitting: zeros, so the time goes on.
    bool resting = false;
};

class IqStreams {
public:
    static constexpr std::array<int, 4> kRatesHz = {48'000, 96'000, 192'000, 384'000};
    static constexpr std::size_t kMaxStreams = 4;
    static constexpr double kKeepSeconds = 1.0;  // unread samples kept
    static constexpr double kAbandonedS = 10.0;  // nobody fetched: closed
    static constexpr std::size_t kQueueBlocks = 8;

    ~IqStreams();

    // The thread runs between start() and stop(); the streams end with stop().
    void start();
    void stop();

    // Returns the number of the stream. Throws std::invalid_argument for another
    // rate, std::runtime_error beyond kMaxStreams.
    int open(int rateHz, double centreHz);
    // Asks for another centre; what was not fetched from before is dropped.
    void tune(int id, double centreHz);
    void close(int id);
    bool anyOpen() const { return open_ > 0; }

    // From the processing thread: one device block. Returns at once.
    void feed(const dsp::CVec& block, const IqContext& context);

    // What came since the last call: `iq` (16 bit little endian, I and Q in turn; a
    // signal above the centre turns forwards), `rate_hz`, `centre_hz` (the true
    // centre of these samples: the section never reaches beyond the sampled window),
    // `state` (waiting, receiving, resting, unsupported) and `lost` (samples dropped
    // so far). Throws std::out_of_range if the stream does not exist (any more).
    wire::Value read(int id, double timeoutS);

private:
    using Clock = std::chrono::steady_clock;
    struct Stream {
        int rateHz = 0;
        double wantedHz = 0.0;
        double centreHz = 0.0;
        const char* state = "waiting";
        std::string data;
        std::int64_t lost = 0;
        Clock::time_point fetched{};
        // Only the computing thread.
        double rateInHz = 0.0;
        std::unique_ptr<dsp::Nco> nco;
        // The beacon correction moves with every block; a new table for the wide rate
        // each time would be expensive. As in RxChain it is applied at the narrow rate
        // until it strays too far.
        std::unique_ptr<dsp::Nco> fine;
        double coarseBeaconHz = 0.0;
        std::unique_ptr<RationalDecimator> down;
    };
    struct Job {
        dsp::CVec block;
        IqContext context;
    };

    void loop();
    void compute(const std::shared_ptr<Stream>& stream, const Job& job);
    std::shared_ptr<Stream> at(int id) const; // under mutex_

    mutable std::mutex mutex_; // everything in the streams except what is marked
    std::condition_variable ready_;
    std::map<int, std::shared_ptr<Stream>> streams_;
    int lastId_ = 0;
    std::atomic<int> open_{0};

    std::mutex queueMutex_;
    std::condition_variable queueReady_;
    std::deque<Job> queue_;
    bool running_ = false; // under queueMutex_
    std::thread thread_;
};

} // namespace styxmtr::rig
