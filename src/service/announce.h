// The network announcement via mDNS/DNS-SD as `_plutotrx._tcp.local.`, so that
// LogRunner finds the service without an IP address (button *Suchen*).
//
// As in the Python service: if it does not work (no multicast in the network),
// the service runs anyway, then with a typed-in address.
#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>

namespace styxmtr::service {

inline constexpr const char* kServiceType = "_plutotrx._tcp.local.";

class Announcement {
public:
    ~Announcement();
    // Returns false if it does not work (then noted in the log).
    bool start(std::uint16_t port, const std::string& version);
    void stop();
    const std::string& instance() const { return instance_; }

private:
    void run();

    std::thread thread_;
    std::atomic<bool> stopping_{false};
    int socket_ = -1;
    std::uint16_t port_ = 0;
    std::string version_;
    std::string host_;
    std::string hostLocal_;
    std::string instance_;
    std::uint32_t address_ = 0; // IPv4, network byte order
};

} // namespace styxmtr::service
