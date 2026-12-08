// A TCP connection with blocking calls - for RemoteRig.
//
// Deliberately without Qt: reading happens in a thread of its own, writing from
// several (GUI, audio thread, heartbeat). QTcpSocket belongs to exactly one
// thread with an event loop and does not fit that.
#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace styxmtr::app {

class LinkError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class TcpLink {
public:
    TcpLink() = default;
    ~TcpLink();
    TcpLink(const TcpLink&) = delete;
    TcpLink& operator=(const TcpLink&) = delete;

    // Connect with a timeout. Throws LinkError. Afterwards TCP_NODELAY and SO_KEEPALIVE.
    void connect(const std::string& host, std::uint16_t port, double timeoutS);
    // Timeout for recv: if nothing arrives for this long, recv throws LinkError.
    void setReceiveTimeout(double seconds);
    // Write everything. Throws LinkError.
    void sendAll(const std::string& data);
    // At most `size` bytes; 0 = the other side has closed. Throws LinkError.
    std::size_t recv(char* buffer, std::size_t size);
    // Shut down both directions - a waiting recv returns.
    void shutdown();
    void close();
    bool isOpen() const { return socket_ != kInvalid; }

private:
#ifdef _WIN32
    using Handle = std::uintptr_t;
    static constexpr Handle kInvalid = ~Handle(0);
#else
    using Handle = int;
    static constexpr Handle kInvalid = -1;
#endif
    Handle socket_ = kInvalid;
};

// "host", "host:port" or "[v6]:port"; without a port, `defaultPort` applies.
void splitHostPort(const std::string& text, std::uint16_t defaultPort, std::string& host, std::uint16_t& port);

} // namespace styxmtr::app
