// A serial port as a byte stream: for the ESP32 CW keyer on native USB
// (USB CDC). The baud rate is meaningless there.
//
// DTR and RTS are "on": the ESP32's USB CDC only sends once DTR is set
// (otherwise Arduino Serial reports "not connected").
//
// Reading from one thread and writing from another works; on Windows a write
// waits at most until the running read has returned.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace styxmtr::device {

// A byte stream as the keyer thread needs it. Tests put a keyer without
// hardware behind it.
class ByteStream {
public:
    virtual ~ByteStream() = default;
    // Up to `max` bytes; waits at most timeoutMs for the first one. 0 = nothing there.
    // Throws if the stream is gone (unplugged).
    virtual std::size_t read(std::uint8_t* out, std::size_t max, int timeoutMs) = 0;
    virtual void write(const std::vector<std::uint8_t>& bytes) = 0;
    virtual std::string port() const = 0;
};

class SerialStream : public ByteStream {
public:
    // Opens; throws DeviceError with the reason.
    explicit SerialStream(const std::string& port);
    ~SerialStream() override;
    SerialStream(const SerialStream&) = delete;
    SerialStream& operator=(const SerialStream&) = delete;

    // Throws DeviceError if the port is gone (unplugged).
    std::size_t read(std::uint8_t* out, std::size_t max, int timeoutMs) override;
    void write(const std::vector<std::uint8_t>& bytes) override;
    std::string port() const override { return port_; }

private:
    struct Handle;
    std::string port_;
    std::unique_ptr<Handle> handle_;
};

} // namespace styxmtr::device
