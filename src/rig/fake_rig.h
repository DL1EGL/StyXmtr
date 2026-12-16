// The fake rig: behaves towards LogRunner like PlutoRig with uri "fake:".
//
// Its answers come from src/rig/fake_defaults.json, read off the
// Python fake (tools/make_fake_defaults.py). What LogRunner sets is
// changeable: frequency, mode, PTT, the settings of set_rx/set_tx/
// set_scope/set_vfo. The waterfall is the template with some noise and
// a wandering carrier; audio is a tone with noise.
#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

#include "rig/rig.h"

namespace styxmtr::rig {

class FakeRig : public Rig {
public:
    FakeRig(bool allowTx, SweepSink onSweep);
    ~FakeRig() override;

    Names names() const override;
    wire::Value call(const std::string& name, const Args& args) override;
    wire::Value get(const std::string& name) override;
    std::shared_ptr<Audio> openAudio(int rateHz, bool withoutVolume = false) override;
    bool transmitting() override;
    void releasePtt() override;
    void close() override;

    // The stored answer of a reading method (for the tests).
    static const wire::Value& defaultOf(const std::string& method);

private:
    using Clock = std::chrono::steady_clock;

    void open();
    void setPtt(bool on);
    bool keyedLocked() const;
    wire::Value readState();
    wire::Value makeSweep();
    void sweepLoop();
    void setSetting(wire::Value& settings, const char* what, const std::string& key, const wire::Value& value);
    void setVfo(const std::string& key, const wire::Value& value);
    void setFrequency(std::int64_t hz);
    // Auxiliary receivers (aux_*): the fake keeps frequency and mode per slot.
    wire::Value auxCall(const std::string& name, const Args& args);
    wire::Value auxEntry(int slot) const; // under mutex_

    const bool allowTx_;
    SweepSink onSweep_;

    mutable std::mutex mutex_;
    bool open_ = false;
    std::int64_t freqHz_;
    std::string mode_ = "USB";
    bool ptt_ = false;
    Clock::time_point pttSince_{};
    wire::Value rx_;
    wire::Value tx_;
    wire::Value scope_;
    wire::Value vfo_;
    std::optional<double> pinnedOffset_;
    bool autoRit_ = false;
    std::string autoVfo_ = "idle";
    double txScopeInterval_ = 0.0;
    wire::Value lastSweep_;
    std::uint64_t sweepCount_ = 0;
    Clock::time_point openedAt_{};
    struct AuxSlot {
        std::int64_t freqHz = 0;
        std::string mode;
    };
    static constexpr int kAuxSlots = 4; // like AuxReceivers::kSlots
    std::array<std::optional<AuxSlot>, kAuxSlots> aux_;

    std::condition_variable stopWake_;
    bool stopping_ = false;
    std::thread sweepThread_;
};

} // namespace styxmtr::rig
