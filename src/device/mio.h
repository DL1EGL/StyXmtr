// PTT to the power amplifier via a MIO pin of the Zynq, for the Pluto Plus.
// Port of plutotrx/device/mio.py (the Python predecessor in the AdalmPluto project).
//
// libiio cannot reach this pin; it lives under /sys/class/gpio and is only
// reachable via SSH. **One** connection is kept open (a new login per key press
// took about one second), and a small shell program runs on the Pluto
// (remoteScript). **The watchdog sits on the Pluto:** if no line arrives for
// two seconds, the program sets the pin to the idle level. That is why a thread
// here sends a "p" every 0.5 s.
//
// Login is by key only (BatchMode), never by password. dropbear 2019.78 on the
// Pluto does not know Ed25519; use ECDSA.
#pragma once

#include <condition_variable>
#include <deque>
#include <future>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "device/ptt_switch.h"

namespace styxmtr::device {

inline constexpr int kMioRemoteTimeoutS = 2;
inline constexpr double kMioHeartbeatS = 0.5;

std::string mioRemoteScript(int pin, int idleLevel, int timeoutS = kMioRemoteTimeoutS);
std::vector<std::string> mioSshArguments(const std::string& host, const std::string& user, const std::string& key,
                                         const std::string& knownHosts, const std::string& script);

struct MioOptions {
    std::string host;
    int pin = 0;
    bool activeHigh = true;
    std::string user = "root";
    std::string key = "~/.ssh/pluto_ecdsa";
    std::string knownHosts; // empty: next to the plutotrx configuration
    double heartbeatS = kMioHeartbeatS;
    int remoteTimeoutS = kMioRemoteTimeoutS;
    // Tests only: instead of ssh, this program with these arguments; the
    // script is appended.
    std::vector<std::string> command;
};

class MioPtt : public PttSwitch {
public:
    explicit MioPtt(MioOptions options);
    ~MioPtt() override;

    void set(bool keyed) override;
    std::optional<bool> keyedAtDevice() override;
    std::string describe() const override;
    void close() override;

private:
    struct Request {
        int level = 0;
        bool closing = false;
        std::promise<std::string> done; // empty = good, otherwise the error
    };
    void run();

    const MioOptions options_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<std::shared_ptr<Request>> requests_;
    std::optional<int> level_;
    bool connected_ = false;
    bool finished_ = false;
    std::thread worker_;
};

} // namespace styxmtr::device
