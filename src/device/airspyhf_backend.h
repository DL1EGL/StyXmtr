// An Airspy HF+ Discovery as a receive-only device, through libairspyhf.
//
// Like the RTL-SDR stick (rtl_backend.h): the library is loaded at run time, and the
// backend answers the attributes of the AD9361 that make sense for a receiver.
#pragma once

#include <atomic>
#include <chrono>
#include <complex>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "device/backend.h"

namespace styxmtr::device {

// The part of libairspyhf that is needed; the device is opaque. Tests fill the table
// with functions of their own. All functions return 0 for success.
struct AirspyHfApi {
    // The layout of airspyhf_transfer_t.
    struct Transfer {
        void* device;
        void* context;
        std::complex<float>* samples;
        int count;
        std::uint64_t dropped;
    };
    using Callback = int (*)(Transfer*); // anything but 0 ends the stream
    int (*list_devices)(std::uint64_t* serials, int count) = nullptr; // returns how many there are
    int (*open_sn)(void**, std::uint64_t) = nullptr;
    int (*close)(void*) = nullptr;
    int (*start)(void*, Callback, void*) = nullptr;
    int (*stop)(void*) = nullptr; // returns once the threads of the library have ended
    int (*is_streaming)(void*) = nullptr;
    int (*set_freq)(void*, std::uint32_t) = nullptr;
    int (*get_samplerates)(void*, std::uint32_t*, std::uint32_t) = nullptr;
    int (*set_samplerate)(void*, std::uint32_t) = nullptr;
    int (*get_calibration)(void*, std::int32_t*) = nullptr; // ppb
    int (*set_calibration)(void*, std::int32_t) = nullptr;  // until it is closed
    int (*set_hf_agc)(void*, std::uint8_t) = nullptr;
    int (*set_hf_att)(void*, std::uint8_t) = nullptr; // 0 to 8, 6 dB each
    int (*set_hf_lna)(void*, std::uint8_t) = nullptr;
    // Missing in old builds.
    int (*set_freq_double)(void*, double) = nullptr;
};

// Whether an address names an Airspy HF+: "airspyhf:0", "airspyhf:<serial number>".
bool isAirspyHfUri(const std::string& uri);

class AirspyHfBackend : public Backend {
public:
    // Loads libairspyhf and opens the receiver.
    static std::unique_ptr<AirspyHfBackend> open(const std::string& uri);
    static std::unique_ptr<AirspyHfBackend> open(const std::string& uri, const AirspyHfApi& api);
    ~AirspyHfBackend() override;

    // The library file in use, or the reason why there is none.
    static std::string libraryText();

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
    std::string label() const override { return "Airspy HF+"; }

private:
    AirspyHfBackend(const AirspyHfApi& api, void* device, std::string uri, std::uint64_t serial);
    static int onSamples(AirspyHfApi::Transfer* transfer); // from a thread of the library
    // All with controlMutex_ held.
    void needOpen() const;
    void setRate(double hz);
    void setLo(double hz);
    void setClock(double xoHz);
    void applyGain();
    double gainDb() const;

    const AirspyHfApi api_;
    void* device_;
    const std::string uri_;
    const std::uint64_t serial_;
    std::vector<std::uint32_t> rates_;
    std::int32_t factoryPpb_ = 0; // from its own memory; the correction adds to it

    mutable std::mutex controlMutex_;
    double rateHz_ = 0.0;
    double loHz_ = 0.0;
    double bandwidthHz_ = 0.0;
    std::string gainMode_ = "manual";
    int gainStep_ = 0;
    double xoHz_ = 40e6;

    // Its digital gain takes back what the preamplifier adds; this undoes that.
    std::atomic<float> scale_{1.0f};

    std::mutex streamMutex_;
    std::condition_variable wake_;
    Samples waiting_;
    bool running_ = false;
    StreamPlan plan_;
    StreamStats stats_;
    std::chrono::steady_clock::time_point t0_{};
};

} // namespace styxmtr::device
