// Lists serial ports and reads their status lines.
//
// For the foot switch on a USB serial adapter (FTDI): the computer can only
// read CTS, DSR and DCD (and RI). RTS and DTR are outputs. They are kept
// permanently "on" here, so that a switch between RTS and CTS (or DTR and DSR)
// supplies the voltage for the input at the same time.
//
// Reading happens without data traffic: Windows GetCommModemStatus, Linux and
// macOS ioctl(TIOCMGET). If reading fails (adapter unplugged), read() throws
// DeviceError; the caller closes and reopens later.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace styxmtr::device {

// The inputs that are suitable for a foot switch.
enum class ModemLine { Cts, Dsr, Dcd };

// "cts", "dsr", "dcd": what is in the settings.
std::string modemLineName(ModemLine line);
std::optional<ModemLine> modemLineFromName(const std::string& name);

struct SerialPortEntry {
    std::string port; // "COM5", "/dev/ttyUSB0", "/dev/cu.usbserial-A50285BI"
    std::string vid;  // four lower-case hex digits ("0403"), empty = unknown
    std::string pid;
};

// What is currently plugged in: Windows all COM ports, Linux ttyUSB* and
// ttyACM*, macOS /dev/cu.* without Bluetooth and console. Sorted by name.
std::vector<SerialPortEntry> listSerialPorts();

inline const std::string kFtdiVid = "0403";
inline const std::string kFootSwitchAuto = "auto";

// The ports with an FTDI chip. macOS does not put the vendor in the name;
// there all cu.usbserial-* count (CH340 with Apple's driver as well).
std::vector<std::string> findFootSwitchPorts();

// "auto": the single FTDI port found, otherwise DeviceError with the reason.
std::string resolveFootSwitchPort(const std::string& wanted);

// All three inputs read at once.
struct ModemLineState {
    bool cts = false;
    bool dsr = false;
    bool dcd = false;
    bool operator==(const ModemLineState&) const = default;
};

class ModemLines {
public:
    // Opens and sets RTS and DTR to "on". Throws DeviceError. With `watch`,
    // waitChange can wait for a change (CW key).
    explicit ModemLines(const std::string& port, bool watch = false);
    ~ModemLines();
    ModemLines(const ModemLines&) = delete;
    ModemLines& operator=(const ModemLines&) = delete;

    // true = the line is "on" (RS-232 positive, TTL CTS# to ground).
    bool read(ModemLine line);
    ModemLineState readAll();
    // Waits at most timeoutMs for a change of CTS, DSR or DCD;
    // true = maybe changed, read again. Windows waits for the driver's event
    // (WaitCommEvent); Linux and macOS sleep 1 ms and return true, because
    // TIOCMIWAIT could not be cancelled cleanly. Throws DeviceError if the
    // adapter is gone. Only with `watch`.
    bool waitChange(int timeoutMs);
    const std::string& port() const { return port_; }

private:
    struct Handle;
    std::string port_;
    std::unique_ptr<Handle> handle_;
};

} // namespace styxmtr::device
