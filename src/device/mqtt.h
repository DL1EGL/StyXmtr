// Status of the PlutoDVB2 firmware via MQTT. Port of plutotrx/device/mqtt.py
// (the Python predecessor in the AdalmPluto project).
//
// Reading always happens, sending commands only with explicit permission: per
// the wiki, a command like tx/mute touches the TX path and the PTT GPIO. MQTT
// 3.1.1 directly on the socket; for "connect, subscribe, listen" a library is
// no gain (and Qt MQTT is not under the LGPL).
#pragma once

#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/callsign.h"

class QTcpSocket;

namespace styxmtr::device::mqtt {

inline constexpr int kPort = 1883;
inline const std::string kDefaultRoot = "nocall";
inline constexpr std::size_t kMaxCallLen = core::kMaxCallsignLength;

class MqttError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The callsign checks live in core (core/callsign.h).
using core::checkCallsign;
using core::normaliseCallsign;

struct PlutoStatus {
    std::string root = kDefaultRoot;
    std::map<std::string, std::string> values;

    std::optional<std::string> get(const std::string& path) const;
    bool passthrough() const;
    bool callsignSet() const { return root != kDefaultRoot; }
    std::optional<std::string> rootMismatch(const std::string& callsign) const;
    std::vector<std::string> problems() const;
    std::string text() const;
};

class Session {
public:
    Session(const std::string& host, int port = kPort, double timeoutS = 5.0, const std::string& clientId = "plutotrx",
            bool allowCommands = false);
    ~Session();
    void subscribe(const std::string& topicFilter = "dt/#");
    void publish(const std::string& topic, const std::string& payload);
    std::map<std::string, std::string> poll(double seconds = 0.2);
    void close();

private:
    std::unique_ptr<QTcpSocket> socket_;
    bool allowCommands_;
    int packetId_ = 0;
    std::string buffer_;
};

// Listens to the status tree dt/# and summarises it. Sends no commands.
PlutoStatus readStatus(const std::string& host, int port = kPort, double seconds = 3.0);
// Sets the callsign (takes effect after the next restart). Does not touch
// the TX path. Returns the topics it was sent to.
std::vector<std::string> sendCallsign(const std::string& host, const std::string& callsign, int port = kPort);
// Restarts the device. Returns the topic used.
std::string sendReboot(const std::string& host, const std::string& root = kDefaultRoot, int port = kPort);
// Root and paths from dt/pluto/<root>/<path>.
PlutoStatus summarise(const std::map<std::string, std::string>& raw);

} // namespace styxmtr::device::mqtt
