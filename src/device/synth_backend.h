// A Pluto with a synthetic transponder. Port of FakeBackend and SynthSource in
// plutotrx (device/fake.py, iq/synth.py; plutotrx is the Python predecessor in
// the AdalmPluto project).
//
// It delivers I/Q at the sample rate: noise, the four beacons and optionally
// further signals (carrier, SSB tones). With it the real rig runs with chain,
// waterfall and audio without a device; uri "synth:".
//
// Not bit-identical with Python: noise and symbol sequences come from a
// separate random generator. Anyone who needs reference values uses the golden data.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <cstdint>
#include <mutex>
#include <random>
#include <string>
#include <vector>

#include "device/memory_backend.h"

namespace styxmtr::device {

struct SynthSignal {
    // On QO-100 the downlink (after the LNB); below that, the frequency at the
    // antenna (direct bands).
    double downlinkHz = 0.0;
    double snrDb = 20.0;
    // carrier, cw, manchester, psk8, ssb_usb, ssb_lsb
    std::string kind = "carrier";
    double symbolRateHz = 400.0;
    std::vector<double> tonesHz = {700.0, 1300.0};
    double keyingHz = 0.0;
};

// The beacons like beacon_signals(): lower CW (keyed at 2 Hz), middle
// Manchester, multimedia 8PSK, upper continuous carrier.
std::vector<SynthSignal> beaconSignals(double middleSnrDb = 25.0, bool includeUpper = true,
                                       bool includeMultimedia = true);

class SynthBackend : public MemoryBackend {
public:
    explicit SynthBackend(std::vector<SynthSignal> signals = beaconSignals(), double noiseRms = 0.01,
                          bool realtime = true, double lnbLoHz = 9'750'000'000.0, std::uint32_t seed = 0);

    void startRx(const StreamPlan& plan) override;
    Samples readRx() override;
    void stopRx() override;
    StreamStats rxStats() override;
    void startTx(const StreamPlan& plan) override;
    void writeTx(const Samples& samples) override;
    void stopTx() override;
    StreamStats txStats() override;
    std::string describe() const override { return "SynthBackend"; }
    // The RX LO follows the attribute, as on the device, even in mid-stream.
    void writeAttr(const std::string& dev, const std::string& attr, const std::string& value, const std::string& ch,
                   bool out) override;

    // Sees every TX block (tests); called from the TX thread, without lock.
    std::function<void(const Samples&)> txTap;

    // Transponder loopback (tests): what is transmitted on QO-100 comes back in
    // the downlink delayS later, errorHz off and scaled by gain. 0 switches it off.
    void setTransponderEcho(double gain, double delayS, double errorHz);

    // Samples of a block from position `start`; for tests, also without a stream.
    Samples synth(std::int64_t start, std::size_t samples);

private:
    std::vector<std::complex<double>> envelope(const SynthSignal& signal, std::int64_t start, std::size_t samples,
                                               double rate);

    std::vector<SynthSignal> signals_;
    double noiseRms_;
    bool realtime_;
    double lnbLoHz_;
    std::atomic<double> rxLoHz_{739'750'000.0}; // like the factory default attribute
    std::mt19937_64 rng_;

    std::mutex mutex_;
    std::condition_variable wake_;
    bool rxRunning_ = false;
    bool txRunning_ = false;
    StreamPlan rxPlan_;
    StreamPlan txPlan_;
    std::int64_t pos_ = 0;
    std::chrono::steady_clock::time_point rxT0_;
    std::chrono::steady_clock::time_point rxDue_;
    std::chrono::steady_clock::time_point txDue_;
    StreamStats rxStats_;
    StreamStats txStats_;
    double echoGain_ = 0.0; // under mutex_, like the rest of the loopback
    double echoDelayS_ = 0.0;
    double echoErrorHz_ = 0.0;
    std::vector<std::pair<std::int64_t, Samples>> echo_; // RX position, TX samples
};

} // namespace styxmtr::device
