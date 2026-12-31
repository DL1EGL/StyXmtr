// Auxiliary receivers: up to four extra receive chains that listen on other
// frequencies inside the window the Pluto already delivers (the memory receive
// windows). They take a copy of every block from the processing thread and
// compute in their own thread (plutotrx-aux), so the main reception never waits
// for them. A slot outside the sampled window waits until the window covers it
// again; WFM has no auxiliary receiver.
#pragma once

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "core/config.h"
#include "dsp/detail.h"
#include "dsp/rx_chain.h"
#include "dsp/types.h"
#include "wire/value.h"

namespace styxmtr::rig {

// What a slot receives. The filter is the chain's preset name (e.g. "ssb_standard"),
// already resolved from the slot key and mode family by the rig.
struct AuxSetup {
    std::int64_t freqHz = 0;
    std::string mode = "USB";
    std::string filterPreset; // empty: the chain's default for the mode
    std::optional<double> filterWidthHz;
    double nrPercent = 0.0; // 0 = off
    std::optional<double> squelchDb; // S/N threshold, empty = no level squelch
    bool squelchVoice = false;       // opens on speech only
    double fmDeviationHz = 2'500.0;
    std::string ifWindow = "hann";
};

// How the main chain stands for this block: the auxiliary chains convert with the
// same LO, LNB and beacon correction.
struct AuxContext {
    double rateHz = 0.0;
    double loHz = 0.0;
    double lnbLoHz = 0.0;
    double beaconOffsetHz = 0.0;
    double rxGainDb = 0.0;
    // Simplex on a direct band while transmitting: the auxiliary chains rest as well.
    bool resting = false;
    dsp::RxChain::PllTrackSource pll;
};

class AuxReceivers {
public:
    static constexpr int kSlots = 8;
    // Audio kept per slot when nobody reads it (seconds at 48 kHz).
    static constexpr double kAudioSeconds = 2.0;
    // Blocks waiting for the auxiliary thread; beyond that the oldest is dropped.
    static constexpr std::size_t kQueueBlocks = 4;

    explicit AuxReceivers(core::Config config);
    ~AuxReceivers();
    AuxReceivers(const AuxReceivers&) = delete;
    AuxReceivers& operator=(const AuxReceivers&) = delete;

    // The thread runs between start() and stop(); the setups of the slots stay
    // across a stop, their chains are built anew.
    void start();
    void stop();

    // slot 0 .. kSlots-1. open() on an open slot replaces its setup.
    void open(int slot, const AuxSetup& setup);
    void close(int slot);
    void closeAll();
    bool anyOpen() const;
    // The frequencies of the open slots that can receive; never waits for a computing slot.
    std::vector<double> frequenciesHz() const;

    // From the processing thread: one device block with its position in the stream.
    // Returns at once; does nothing while no slot is open.
    void feed(const dsp::CVec& block, std::int64_t index, const AuxContext& context);

    // One entry per slot: open, freq_hz, mode, state (off, waiting, receiving,
    // out_of_range, resting, unsupported), audio, filter_low, filter_high,
    // snr_db, level_dbfs.
    wire::Value status() const;
    // The IF half of the detail view around the slot's frequency, or null.
    wire::Value readDetail(int slot, double ifViewHz);
    // Audio of the slot since the last call: 16 bit at 48 kHz.
    std::string readAudio(int slot, double timeoutS);
    std::int64_t lostBlocks() const;

private:
    enum class State { Off, Waiting, Receiving, OutOfRange, Resting, Unsupported };
    struct Slot {
        mutable std::mutex mutex; // the chain computes under it
        std::optional<AuxSetup> setup;
        bool changed = false; // setup not yet applied to the chain
        std::unique_ptr<dsp::RxChain> chain;
        std::shared_ptr<dsp::DetailView> detail;
        // The context the chain was built or retargeted for.
        double rateHz = 0.0;
        double loHz = 0.0;
        double lnbLoHz = 0.0;
        State state = State::Off;
        std::optional<double> snrDb;
        double levelDbfs = -300.0;
        std::deque<float> audio; // under audioMutex_
        // When aux_read_audio last fetched this slot (steady clock, ns): only a slot
        // somebody listens to computes its audio path (demodulator, NR, output).
        std::atomic<std::int64_t> readNs{0};
        // The frequency of the open setup, 0 = closed or without a receiver (WFM).
        std::atomic<std::int64_t> wantedHz{0};
    };
    struct Job {
        dsp::CVec block;
        std::int64_t index = 0;
        AuxContext context;
    };

    void loop();
    void compute(Slot& slot, const Job& job);
    void build(Slot& slot, const AuxContext& context);
    static bool hasAudio(const std::string& mode);
    static const char* stateName(State state);
    Slot& at(int slot);
    const Slot& at(int slot) const;

    const core::Config config_;
    std::array<Slot, kSlots> slots_;
    // One bit per open slot: feed() asks it without waiting for a computing slot.
    std::atomic<unsigned> openMask_{0};

    mutable std::mutex queueMutex_;
    std::condition_variable queueReady_;
    std::deque<Job> queue_;
    std::atomic<bool> running_{false}; // written under queueMutex_
    std::int64_t lost_ = 0; // under queueMutex_
    std::thread thread_;

    std::mutex audioMutex_;
    std::condition_variable audioReady_;
};

} // namespace styxmtr::rig
