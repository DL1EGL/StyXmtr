// Interface to the Pluto, deliberately thin, like plutotrx/device/backend.py
// (the Python predecessor in the AdalmPluto project): read and write attributes,
// fetch and deliver I/Q blocks. All device knowledge on top of that (rate, LO,
// power, FIR) lives here as helper functions, so that every binding (libiio,
// fake for tests) has it the same way.
#pragma once

#include <complex>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace styxmtr::device {

inline const std::string kPhy = "ad9361-phy";
inline const std::string kXadc = "xadc";
inline const std::string kRxDev = "cf-ad9361-lpc";
inline const std::string kTxDev = "cf-ad9361-dds-core-lpc";
inline const std::string kRxLoChannel = "altvoltage0";
inline const std::string kTxLoChannel = "altvoltage1";
inline const std::string kRfChannel = "voltage0";

inline constexpr double kRxFullScale = 2048.0;
inline constexpr double kTxFullScale = 32767.0;
// A block that takes longer than this many block durations counts as late.
inline constexpr double kLateFactor = 1.8;
// The maximum attenuation of the AD9361 transmitter: as far closed as possible.
inline constexpr double kTxClosedDb = -89.75;
inline constexpr int kTxSlotAttempts = 4;
inline constexpr int kTxSlotBlocks = 8;
// The loopback test tone at rate/8: how pure and how close to 45 degrees per sample.
inline constexpr double kToneCoherence = 0.9;
inline constexpr double kToneTurnToleranceDeg = 10.0;

// Minimum gap between two refills over the network. If the next request
// comes immediately after the last acknowledgement, the Pluto in the case
// (network via USB Ethernet adapter) loses packets from the Pi in the middle of
// its own transmitting; each glitch costs the TCP wait of a good 200 ms.
// Measured on the Pi: without the gap 19 to 41 late blocks in 60 to 120 s,
// with 2 ms none. With 4 kernel buffers of 48.8 ms the gap costs nothing.
inline constexpr double kNetRefillGapMs = 2.0;

// How long to wait before the next refill when `sinceLastMs` have passed
// since the last one. Never over USB (no TCP).
inline double refillWaitMs(double sinceLastMs, bool network) {
    if (!network || sinceLastMs >= kNetRefillGapMs || sinceLastMs < 0.0) {
        return 0.0;
    }
    return kNetRefillGapMs - sinceLastMs;
}

class DeviceError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

using Samples = std::vector<std::complex<float>>;

struct StreamPlan {
    double sampleRateHz = 0.0;
    double loHz = 0.0;
    double bandwidthHz = 0.0;
    std::int64_t bufferSamples = 65536;
    std::string gainMode = "manual"; // RX only
    double gainDb = 40.0;            // RX only
    int kernelBuffers = 0;           // 0 = library default
    // Receive channel of the AD9363: 0 = RX1, 1 = RX2. RX2 only exists when the
    // Pluto firmware is in 2r2t mode (fw_setenv mode 2r2t). RX only; the fakes
    // ignore it.
    int rxPort = 0;
    // Transmit channel: 0 = TX1, 1 = TX2 (also only with 2r2t). TX only.
    int txPort = 0;
    // TX only: before the TX buffer is created, check with the digital loopback
    // that the samples reach the chosen transmitter (Backend::checkTxSlot). Only
    // when opening: the RX buffer must exist and nobody else may read it yet.
    bool checkTxSlot = false;
    double secondsPerBuffer() const { return double(bufferSamples) / sampleRateHz; }
};

// Result of Backend::checkTxSlot.
// One block read during the slot check.
struct LoopbackBlock {
    double dbfs = -300.0;
    double coherence = 0.0; // |sum x[n] conj(x[n-1])| / sum |x[n]|^2, 1 for a pure tone
    double turnDeg = 0.0;   // phase step per sample, 45 for the test tone at rate/8
    bool isTone = false;
};
LoopbackBlock lookAtLoopback(const Samples& block);

struct TxSlotCheck {
    enum class Outcome {
        NotNeeded,    // no second transmitter: only one slot, nothing to swap
        Right,        // the samples reached the chosen transmitter at once
        Repaired,     // they went to the other one; rewriting the rate fixed it
        StillSwapped, // still the other one after every attempt
        Unclear,      // neither the test tone nor silence came back, on any attempt
        Failed,       // the check itself could not run
    };
    Outcome outcome = Outcome::NotNeeded;
    int attempts = 0;
    double loopbackDbfs = -300.0; // what came back on the last attempt
    std::string blocks;           // dBFS of each block read on the last attempt
    std::string note;
};

struct StreamStats {
    std::int64_t buffers = 0;
    std::int64_t samples = 0;
    std::int64_t overflows = 0;
    std::int64_t underflows = 0;
    std::int64_t lateBuffers = 0;
    double seconds = 0.0;
    std::vector<std::string> errors;
    double rateHz() const { return seconds > 0 ? double(samples) / seconds : 0.0; }
};

struct FirFilter; // fir.h

class Backend {
public:
    virtual ~Backend();

    // -- raw ----------------------------------------------------------------
    virtual std::vector<std::pair<std::string, std::string>> contextAttrs() = 0;
    virtual std::vector<std::string> listDevices() = 0;
    virtual std::string readAttr(const std::string& device, const std::string& attr, const std::string& channel = {},
                                 bool output = false) = 0;
    virtual void writeAttr(const std::string& device, const std::string& attr, const std::string& value,
                           const std::string& channel = {}, bool output = false) = 0;
    virtual std::string readDebugAttr(const std::string& device, const std::string& attr) = 0;
    virtual void writeDebugAttr(const std::string& device, const std::string& attr, const std::string& value) = 0;

    virtual void startRx(const StreamPlan& plan) = 0;
    virtual Samples readRx() = 0;
    virtual void stopRx() = 0;
    virtual StreamStats rxStats() = 0;
    virtual void startTx(const StreamPlan& plan);
    virtual void writeTx(const Samples& samples);
    virtual void stopTx() {}
    virtual StreamStats txStats() { return {}; }
    // Whether the device has reported an underrun since the last query (and counts
    // it in txStats); never by default, a backend without a reporter has nothing to say.
    virtual bool pollTxUnderflow() { return false; }
    virtual void close() = 0;
    virtual std::string describe() const = 0;
    // The AD9361 with its FIR, transmitter and target state (startup.h). false for a
    // plain receiver: then none of that is touched, and nothing is keyed.
    virtual bool isPluto() const { return true; }
    // What messages call the device.
    virtual std::string label() const { return "Pluto"; }

    // -- helpers (as in backend.py) ------------------------------------------
    double readFloat(const std::string& device, const std::string& attr, const std::string& channel = {},
                     bool output = false);
    double sampleRateHz(bool output = false);
    double loHz(bool output = false);
    void setLoHz(double hz, bool output = false);
    void setTxLoPowerdown(bool down);
    bool txLoPowerdown();
    // Sets the rate and reads it back; if rejected, once more with 1 Hz more
    // (off-by-one in the driver, measured).
    double setSampleRateHz(double hz, bool output = false);
    // Makes sure the rate is possible at all (FIR), then sets it.
    void prepareRate(double hz);
    double negotiateRate(double hz, bool output = false);
    double rxHardwaregainDb();
    void setRxHardwaregainDb(double db);

    // Receive channel (0 = RX1, 1 = RX2) and the ad9361-phy channel its gain and
    // AGC are attached to. Rate, bandwidth and FIR apply to the whole chip and
    // stay on kRfChannel.
    int rxPort() const { return rxPort_; }
    std::string rxGainChannel() const { return "voltage" + std::to_string(rxPort_); }
    // Whether RX2 exists (Pluto firmware in 2r2t mode); no by default.
    virtual bool hasRx2() { return false; }
    // Switches to the other channel while receiving. Gain, AGC and tracking move
    // along. Without RX2 only 0 works.
    virtual void switchRxPort(int port);

    // Transmit channel (0 = TX1, 1 = TX2); power and muting apply to it.
    int txPort() const { return txPort_; }
    std::string txGainChannel() const { return "voltage" + std::to_string(txPort_); }
    std::string otherTxChannel() const { return "voltage" + std::to_string(1 - txPort_); }
    virtual bool hasTx2() { return false; }
    // Switches to the other transmitter, only while not keyed (TxGuard::switchPort).
    // Afterwards both are fully closed; the TX guard sets the idle value.
    virtual void switchTxPort(int port);
    double txHardwaregainDb();
    void setTxHardwaregainDb(double db);
    // Keeps the transmitter that is not currently transmitting fully closed
    // (kTxClosedDb). With 2r2t firmware the second one runs along, after boot
    // at -10 dB on the same TX LO (read from the device). Without a second
    // transmitter nothing happens. false if it exists but could not be closed.
    bool holdOtherTxClosed();
    // With 2r2t firmware the FPGA sometimes hands the TX samples to the other
    // transmitter's slot after rate or FIR changes, so the chosen one stays
    // silent although everything reads right (Pluto .141, 16.12.2026: 61 of 80
    // replayed starts; only writing the rate again repaired it). Checks with the
    // AD9361 digital loopback while the transmitter is closed and its LO off,
    // and rewrites the rate until the samples come back on the right slot, at
    // most kTxSlotAttempts times. Reads up to kTxSlotBlocks blocks per attempt through readRx: call it
    // only while nobody else reads RX. Logs its result in one line.
    TxSlotCheck checkTxSlot(double rateHz);
    double rfTemperatureC();
    double fpgaTemperatureC();
    std::optional<bool> externalReference();
    int readRegister(int address, const std::string& device = kPhy);

    // The FIR that StyXmtr itself loaded in this run; only that one counts.
    std::shared_ptr<FirFilter> ownFir;
    int firTxGainDb = -6;

protected:
    int rxPort_ = 0;
    int txPort_ = 0;

private:
    // readRegister writes the address and then reads the value through the same
    // debug attribute; two threads in between would read each other's register.
    std::mutex registerMutex_;
};

// How many samples a block should have so that it lasts `seconds`;
// a power of two, like block_samples_for.
std::int64_t blockSamplesFor(double rateHz, double seconds = 0.025);

// Text with a fixed number of decimal places (Python's f"{x:.2f}").
std::string fixed(double value, int digits);

} // namespace styxmtr::device
