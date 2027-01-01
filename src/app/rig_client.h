// What the user interface knows about the rig (RigClient).
//
// The user interface calls the rig by the same names that LogRunner uses over
// the wire protocol. Behind it is `LocalRig` (the core in the own process) or
// `RemoteRig` (a service on the network, e.g. the Pi in the case) - the user
// interface does not notice the difference.
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "rig/rig.h"
#include "wire/value.h"

namespace styxmtr::app {

// Comes from the rig's processing thread - must not block.
using SweepCallback = std::function<void(wire::Value sweep)>;

class RigClient {
public:
    virtual ~RigClient() = default;
    // May take a while (find the device, initial state). Throws rig::RigException.
    virtual void open() = 0;
    virtual wire::Value call(const std::string& name, std::vector<wire::Value> args = {}) = 0;
    // Without waiting for the answer (CW key): on the network without
    // acknowledgement, in the order of the wire protocol; `kw` goes along (sent_us,
    // buffer_us). A refusal then only appears in the service's log. Locally like
    // call, without kw. Throws rig::RigException.
    virtual void post(const std::string& name, std::vector<wire::Value> args, const wire::Value& kw) {
        (void)kw;
        call(name, std::move(args));
    }
    virtual wire::Value get(const std::string& name) = 0;
    virtual bool has(const std::string& name) const = 0;
    // Audio of the chain: int16 little endian, mono, 48 kHz.
    virtual std::string readAudio(double timeoutS) = 0;
    // Transmit audio across (16 bit, mono, little endian); on the network without acknowledgement.
    virtual void writeTx(const std::string& pcm, int rateHz) = 0;
    virtual void close() = 0;
    // Empty while the connection is up; otherwise why it no longer is.
    virtual std::string gone() const { return {}; }
};

// The core in the own process. Transmitting only with `allowTx` (--allow-tx);
// otherwise the rig rejects set_ptt.
class LocalRig : public RigClient {
public:
    LocalRig(const wire::Value& config, SweepCallback onSweep, bool allowTx = false);
    // An already built rig - e.g. the view of a shared rig (rig/hub.h).
    explicit LocalRig(std::shared_ptr<rig::Rig> rig);
    ~LocalRig() override;

    void open() override;
    wire::Value call(const std::string& name, std::vector<wire::Value> args = {}) override;
    wire::Value get(const std::string& name) override;
    bool has(const std::string& name) const override;
    std::string readAudio(double timeoutS) override;
    void writeTx(const std::string& pcm, int rateHz) override;
    void close() override;
    std::string gone() const override { return rig_->gone(); }

private:
    std::shared_ptr<rig::Rig> rig_;
    std::shared_ptr<rig::Audio> audio_;
    rig::Names names_;
};

class TcpLink;

// A PlutoTRX service on the network - C++ (`styxmtr-service --net`) or Python
// (`LogRunner --pluto-service --net`). Counterpart of LogRunner's
// RemoteTrx/RemoteAudio (cat/pluto_remote.py) with the same timeouts.
class RemoteRig : public RigClient {
public:
    static constexpr std::uint16_t kDefaultPort = 52100; // NET_PORT
    static constexpr double kConnectTimeoutS = 10.0;     // CONNECT_TIMEOUT_S
    static constexpr double kCallTimeoutS = 20.0;        // CALL_TIMEOUT_S
    static constexpr double kOpenTimeoutS = 90.0;        // SLOW_CALLS["open"]
    static constexpr double kCloseTimeoutS = 30.0;       // SLOW_CALLS["close"]
    static constexpr double kCalibrateTimeoutS = 180.0;  // the measurement itself takes about 30 s
    static constexpr double kAudioSlackS = 5.0;          // AUDIO_SLACK_S
    static constexpr double kPingEveryS = 0.5;           // PING_EVERY_S
    static constexpr double kLinkTimeoutS = 15.0;        // LINK_TIMEOUT_S

    // `address`: "host" or "host:port". `config` goes across with `create`
    // and determines which device the service opens.
    RemoteRig(std::string address, std::string token, wire::Value config, SweepCallback onSweep, bool allowTx = false);
    ~RemoteRig() override;

    void open() override;
    // Instead of open(): the service measures gain and noise floor at its Pluto and returns
    // the report (device::Calibration::asValue). `options`: seconds, runs, gains_db.
    // `progress` is called from the reader thread. Afterwards only close() is left.
    wire::Value calibrate(const wire::Value& options, std::function<void(const std::string&)> progress);
    wire::Value call(const std::string& name, std::vector<wire::Value> args = {}) override;
    void post(const std::string& name, std::vector<wire::Value> args, const wire::Value& kw) override;
    wire::Value get(const std::string& name) override;
    bool has(const std::string& name) const override;
    std::string readAudio(double timeoutS) override;
    void writeTx(const std::string& pcm, int rateHz) override;
    void close() override;

    // What the service reported on `hello`.
    std::string serviceVersion() const;
    std::int64_t servicePid() const;
    std::string gone() const override;
    // The files of the multimedia beacon on the service (op files / file).
    wire::Value listFiles();
    std::string readFile(const std::string& name, std::int64_t offset, std::int64_t size);

private:
    struct Pending {
        bool done = false;
        wire::Value header;
        std::vector<std::string> blobs;
    };

    // Send a request and wait for the answer. `values` are packed in
    // (args, kw, config). Throws rig::RigException.
    wire::Value ask(wire::Value header, const std::vector<std::pair<std::string, wire::Value>>& values,
                    double timeoutS);
    // Connects, starts the reader and runs `session`; if that throws, the link is closed.
    void connectAnd(const std::function<void(const std::string& where)>& session);
    void hello(const std::string& where);
    // create, open, names, audio_open - after hello.
    void openRig(const std::string& where);
    void send(const std::string& message);
    void readLoop();
    void pingLoop();
    void lost(const std::string& why);
    void learn(const wire::Value& names);

    const std::string address_;
    const std::string token_;
    const wire::Value config_;
    SweepCallback onSweep_;
    std::function<void(const std::string&)> onProgress_; // set before the reader starts
    const bool allowTx_;

    std::unique_ptr<TcpLink> link_;
    std::mutex sendMutex_;
    std::thread reader_;
    std::thread pinger_;

    mutable std::mutex mutex_; // pending_, gone_, names, version
    std::condition_variable answered_;
    std::map<std::int64_t, std::shared_ptr<Pending>> pending_;
    std::int64_t nextId_ = 1;
    std::string gone_;
    std::string version_;
    std::int64_t pid_ = 0;
    std::vector<std::string> methods_;
    std::vector<std::string> attrs_;
    std::int64_t audioHandle_ = -1;
    std::atomic<bool> closing_{false};
};

} // namespace styxmtr::app
