// Pluto via libiio 0.x (0.25/0.26; iiod in the Pluto reports 0.25).
//
// libiio is loaded **at runtime** (LoadLibrary/dlopen), not linked at build
// time: this way StyXmtr builds without the libiio SDK, and a computer without
// libiio still starts; only the real Pluto then does not work, with a clear
// message. pylibiio (ctypes) does exactly the same in the Python version.
#pragma once

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>

#include "device/backend.h"
#include "device/switch_gate.h"

namespace styxmtr::device {

struct IioApi; // the function pointers, in iio_backend.cpp

class IioBackend : public Backend {
public:
    // uri: "ip:<address>", "usb:" or "local:". libiioDir: where the library is
    // when it is not on the search path (PLUTOTRX_LIBIIO_DIR, libiio_dir).
    static std::unique_ptr<IioBackend> open(const std::string& uri, double timeoutS = 5.0,
                                            const std::string& libiioDir = {});
    ~IioBackend() override;

    // Which libiio is loaded ("0.26 (a0eca0d)"), or the reason why none is.
    static std::string libraryVersion(const std::string& libiioDir = {});

    // What libiio finds, as (uri, description), for the error report.
    // backends: "usb", "ip" or several separated by commas; empty = all that
    // libiio knows. Throws DeviceError if libiio is missing or the scan fails.
    static std::vector<std::pair<std::string, std::string>> scan(const std::string& backends,
                                                                 const std::string& libiioDir = {});

    // An address without a scheme ("192.168.178.20", "pluto.local") gets "ip:"
    // in front; otherwise libiio 0.x rejects it with ENOSYS ("Function not
    // implemented", reported by a user).
    static std::string normalizeUri(const std::string& uri);

    // The text when iio_create_context_from_uri fails. On ENOSYS libiio only
    // says "Function not implemented": what it means is that the loaded libiio
    // does not know the address scheme, usually a foreign libiio.dll without
    // network support. That is then added in plain words.
    static std::string openFailureText(const std::string& uri, int error, const std::string& libiioText);

    // A value as one line of the error report: trailing white space removed,
    // a multi-line table cut to its first line plus the line count, anything
    // longer than 200 characters shortened.
    static std::string reportValue(const std::string& raw);

    // The whole device state for the error report, one line per value: every
    // attribute of every device and channel, the debug attributes of the
    // transceiver and its key registers (channel enables, GPO, TX attenuation,
    // synthesizer lock). Only reads; two reports, one with TX silent and one
    // with TX working, show the difference line by line.
    std::vector<std::string> stateLines();

    std::vector<std::pair<std::string, std::string>> contextAttrs() override;
    std::vector<std::string> listDevices() override;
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
    void startTx(const StreamPlan& plan) override;
    void writeTx(const Samples& samples) override;
    void stopTx() override;
    StreamStats txStats() override;
    bool pollTxUnderflow() override;
    bool hasRx2() override;
    void switchRxPort(int port) override;
    bool hasTx2() override;
    void switchTxPort(int port) override;
    void close() override;
    std::string describe() const override { return "IioBackend(" + redactedUri_ + ")"; }

private:
    IioBackend(const IioApi* api, void* context, std::string uri);
    void* device(const std::string& name);
    void* channel(const std::string& device, const std::string& channel, bool output);
    std::string errorText(long code) const;
    void releaseBuffer(void* buffer, std::atomic<int>& users, const StreamPlan& plan);
    // Enables only the I/Q pair of receive channel `port`, all others off.
    void selectRxChannels(int port);
    void selectTxChannels(int port);
    // Moves gain control, gain and tracking from one phy channel to the other.
    void copyRxChannelState(const std::string& from, const std::string& to);

    const IioApi* api_;
    void* context_;
    std::string redactedUri_;
    std::mutex streamMutex_;
    // Held by readRx for the whole refill; with it switchRxPort waits for the
    // running block and rebuilds the buffer between two blocks, with priority
    // over the next block (switch_gate.h).
    SwitchGate rxSwitch_;
    SwitchGate txSwitch_; // the same for writeTx and switchTxPort
    // Who is currently inside refill/push: a buffer is only destroyed once
    // nobody is inside any more (otherwise stopRx would pull it away from under
    // the reader thread).
    std::atomic<int> rxUsers_{0};
    std::atomic<int> txUsers_{0};
    void* rxBuffer_ = nullptr;
    void* txBuffer_ = nullptr;
    StreamPlan rxPlan_;
    StreamPlan txPlan_;
    StreamStats rxStats_;
    StreamStats txStats_;
    std::chrono::steady_clock::time_point rxT0_{};
    // End of the last refill, for the minimum gap (kNetRefillGapMs).
    std::chrono::steady_clock::time_point lastRefillEnd_{};
    bool network_ = false;
    std::chrono::steady_clock::time_point txT0_{};
    bool underflowReadable_ = true; // false after the first failure
};

} // namespace styxmtr::device
