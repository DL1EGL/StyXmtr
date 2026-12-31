// An RTL2832 stick (RTL-SDR) as a receive-only device, through librtlsdr.
//
// librtlsdr is loaded at run time, like libiio. The rig speaks to every device
// in the attributes of the AD9361; this backend answers the handful that make
// sense for a receiver (rate, bandwidth, gain, gain mode, LO, clock) and has no
// others. There is no transmitter: startTx throws, and the rig is created
// without permission to transmit (rig.cpp).
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "device/backend.h"
#include "dsp/resample.h"

namespace styxmtr::device {

// The part of librtlsdr that is needed; the device is opaque. Tests fill the
// table with functions of their own.
struct RtlApi {
    using Callback = void (*)(unsigned char* bytes, std::uint32_t count, void* context);
    std::uint32_t (*get_device_count)() = nullptr;
    const char* (*get_device_name)(std::uint32_t) = nullptr;
    int (*get_index_by_serial)(const char*) = nullptr;
    int (*open)(void**, std::uint32_t) = nullptr;
    int (*close)(void*) = nullptr;
    int (*set_center_freq)(void*, std::uint32_t) = nullptr;
    int (*set_freq_correction)(void*, int) = nullptr;
    int (*get_tuner_type)(void*) = nullptr;
    int (*get_tuner_gains)(void*, int*) = nullptr;
    int (*set_tuner_gain)(void*, int) = nullptr;
    int (*set_tuner_gain_mode)(void*, int) = nullptr;
    int (*set_agc_mode)(void*, int) = nullptr;
    int (*set_sample_rate)(void*, std::uint32_t) = nullptr;
    std::uint32_t (*get_sample_rate)(void*) = nullptr;
    int (*reset_buffer)(void*) = nullptr;
    int (*read_async)(void*, Callback, void*, std::uint32_t, std::uint32_t) = nullptr;
    int (*cancel_async)(void*) = nullptr;
    // Missing in very old builds.
    int (*set_tuner_bandwidth)(void*, std::uint32_t) = nullptr;
};

// Whether an address names an RTL stick: "rtl:0", "rtl:<serial number>", "rtl:".
bool isRtlUri(const std::string& uri);

// The opened stick with its USB stream (rtl_backend.cpp).
class RtlStream;

class RtlBackend : public Backend {
public:
    // Loads librtlsdr and opens the stick.
    static std::unique_ptr<RtlBackend> open(const std::string& uri);
    // keepRunning: closing leaves the stream running unheard, and the next open takes it
    // over. On Windows librtlsdr crashed in about one of twenty stops (measured with
    // rtlsdr.dll alone, 30 Dec 2026): it frees its transfers before Windows returned them.
    static std::unique_ptr<RtlBackend> open(const std::string& uri, const RtlApi& api, bool keepRunning = false);
    // Ends what keepRunning left behind; for the tests.
    static void stopKept();
    ~RtlBackend() override;

    // The library file in use, or the reason why there is none.
    static std::string libraryText();
    // The sticks found, as (address, name). Throws DeviceError without librtlsdr.
    static std::vector<std::pair<std::string, std::string>> scan();

    // The RTL2832 has a gap between 300 and 900 kS/s. A rate inside it is taken
    // at a whole multiple and decimated here. 0 = not possible at all.
    static int decimationFor(double rateHz);
    // The receiver's own AGC: the next step of the gain table for the peak of a
    // block (0..1). The tuner's automatic does not say what it does, and then
    // the level and S/N readings would have no reference.
    static std::size_t nextGainStep(const std::vector<int>& tenthsDb, std::size_t step, double peak, double quietS,
                                    bool fast);

    std::vector<std::pair<std::string, std::string>> contextAttrs() override;
    std::vector<std::string> listDevices() override { return {kPhy, kRxDev}; }
    std::string readAttr(const std::string& device, const std::string& attr, const std::string& channel = {},
                         bool output = false) override;
    void writeAttr(const std::string& device, const std::string& attr, const std::string& value,
                   const std::string& channel = {}, bool output = false) override;
    std::string readDebugAttr(const std::string& device, const std::string& attr) override;
    void writeDebugAttr(const std::string& device, const std::string& attr, const std::string& value) override;

    void startRx(const StreamPlan& plan) override;
    Samples readRx() override;
    void stopRx() override;
    StreamStats rxStats() override;
    void close() override;
    std::string describe() const override;
    bool isPluto() const override { return false; }
    std::string label() const override { return "RTL-SDR"; }

private:
    friend class RtlStream;
    RtlBackend(const RtlApi& api, std::unique_ptr<RtlStream> stream, std::string uri, std::string name);
    void take(const unsigned char* bytes, std::uint32_t count); // from the stream's thread
    // All with controlMutex_ held.
    void needOpen() const;
    void setRate(double hz);
    void setLo(double hz);
    void setClock(double xoHz);
    void setGainStep(std::size_t step);
    std::size_t stepFor(double db) const;
    void followLevel(double peak, double seconds);

    const RtlApi api_;
    std::unique_ptr<RtlStream> stream_;
    void* device_;
    const std::string uri_;
    const std::string name_;
    int tuner_ = 0;
    std::vector<int> gains_; // tenths of a dB, ascending

    // Commands to the stick, from the rig's threads and the AGC.
    mutable std::mutex controlMutex_;
    double rateHz_ = 0.0;
    int factor_ = 1;
    double loHz_ = 0.0;
    double bandwidthHz_ = 0.0;
    std::string gainMode_ = "manual";
    std::size_t gainStep_ = 0;
    double xoHz_ = 40e6;
    double restPpm_ = 0.0; // what whole ppm in the stick leave over
    double quietS_ = 0.0;

    // What the stream delivers.
    std::mutex streamMutex_;
    std::condition_variable wake_;
    std::vector<unsigned char> bytes_;
    bool running_ = false;
    StreamPlan plan_;
    std::unique_ptr<dsp::Decimator> decimator_;
    int streamFactor_ = 1;
    StreamStats stats_;
    std::chrono::steady_clock::time_point t0_{};
};

// The backend for an address: the RTL stick, the Airspy HF+ or the Pluto (libiio).
std::unique_ptr<Backend> openBackend(const std::string& uri, double timeoutS, const std::string& libiioDir);

} // namespace styxmtr::device
