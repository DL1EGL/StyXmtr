#include "device/usb_relay.h"

#include <chrono>
#include <stdexcept>
#include <thread>

#include "device/backend.h"
#include "device/serial_lines.h"
#include "base/log.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace styxmtr::device {

std::vector<std::uint8_t> relayFrame(int channel, bool on) {
    if (channel < 1 || channel > kRelayChannelMax) {
        throw std::invalid_argument("Relais-Kanal " + std::to_string(channel) + " gibt es nicht, nur 1 bis " +
                                    std::to_string(kRelayChannelMax));
    }
    const auto start = std::uint8_t{0xA0};
    const auto address = static_cast<std::uint8_t>(channel);
    const auto operation = static_cast<std::uint8_t>(on ? 0x01 : 0x00);
    const auto sum = static_cast<std::uint8_t>((start + address + operation) & 0xFF);
    return {start, address, operation, sum};
}

std::vector<std::string> findRelayPorts() {
    std::vector<std::string> out;
    for (const SerialPortEntry& entry : listSerialPorts()) {
#ifdef __APPLE__
        // macOS (built-in driver since Big Sur, or the one from WCH): cu.wchusbserial*
        // or cu.usbserial-*. FTDI cables also use the latter; then the user chooses.
        const bool ch340 = entry.port.find("/cu.wchusbserial") != std::string::npos ||
                           entry.port.find("/cu.usbserial-") != std::string::npos;
#else
        const bool ch340 = entry.vid == "1a86" && entry.pid == "7523";
#endif
        if (ch340) {
            out.push_back(entry.port);
        }
    }
    return out;
}

// -- the serial port ---------------------------------------------------------

struct UsbRelayPtt::Port {
#ifdef _WIN32
    HANDLE handle = INVALID_HANDLE_VALUE;
    ~Port() {
        if (handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
    }
#else
    int fd = -1;
    ~Port() {
        if (fd >= 0) {
            ::close(fd);
        }
    }
#endif
};

std::string UsbRelayPtt::resolvePort(const std::string& wanted) {
    if (!wanted.empty() && wanted != kRelayAuto) {
        return wanted;
    }
    const auto found = findRelayPorts();
    if (found.empty()) {
        throw DeviceError("kein USB-Relais (CH340) gefunden");
    }
    if (found.size() > 1) {
        std::string list;
        for (const auto& port : found) {
            list += (list.empty() ? "" : ", ") + port;
        }
        throw DeviceError("mehrere CH340-Schnittstellen (" + list + "), bitte eine wählen");
    }
    return found.front();
}

UsbRelayPtt::UsbRelayPtt(UsbRelayOptions options) : options_(std::move(options)) {
    relayFrame(options_.count, false); // checks the number of relays
    if (options_.sink) {
        resolved_ = "Test";
        writeAll(false);
        return;
    }
    // Try right away and bring it to idle; if the module is missing, report only when keying.
    try {
        ensureOpen();
        writeAll(false);
    } catch (const std::exception& error) {
        port_.reset();
        log::warning(log::kRig, std::string("PTT über USB-Relais: ") + error.what() + " - neuer Versuch beim Tasten");
    }
}

UsbRelayPtt::~UsbRelayPtt() {
    close();
}

void UsbRelayPtt::ensureOpen() {
    if (port_ || options_.sink) {
        return;
    }
    resolved_ = resolvePort(options_.port);
    auto port = std::make_unique<Port>();
#ifdef _WIN32
    const std::string path = resolved_.rfind("\\\\.\\", 0) == 0 ? resolved_ : "\\\\.\\" + resolved_;
    port->handle = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (port->handle == INVALID_HANDLE_VALUE) {
        const DWORD code = GetLastError();
        throw DeviceError(resolved_ + (code == ERROR_ACCESS_DENIED
                                           ? " ist von einem anderen Programm belegt"
                                           : " lässt sich nicht öffnen (Fehler " + std::to_string(code) + ")"));
    }
    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    GetCommState(port->handle, &dcb);
    dcb.BaudRate = kRelayBaud;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    if (!SetCommState(port->handle, &dcb)) {
        throw DeviceError(resolved_ + ": 9600 Bd lassen sich nicht einstellen");
    }
    COMMTIMEOUTS timeouts{};
    timeouts.WriteTotalTimeoutConstant = 500;
    SetCommTimeouts(port->handle, &timeouts);
#else
    port->fd = ::open(resolved_.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (port->fd < 0) {
        const int code = errno;
        throw DeviceError(resolved_ + " lässt sich nicht öffnen: " + std::strerror(code) +
                          (code == EACCES ? " (Linux: Benutzer in die Gruppe dialout)" : ""));
    }
    termios tio{};
    if (tcgetattr(port->fd, &tio) != 0) {
        throw DeviceError(resolved_ + " ist keine serielle Schnittstelle");
    }
    cfmakeraw(&tio);
    cfsetispeed(&tio, B9600);
    cfsetospeed(&tio, B9600);
    tio.c_cflag |= CLOCAL | CREAD;
    tio.c_cflag &= ~static_cast<tcflag_t>(CRTSCTS | CSTOPB | PARENB);
    if (tcsetattr(port->fd, TCSANOW, &tio) != 0) {
        throw DeviceError(resolved_ + ": 9600 Bd lassen sich nicht einstellen");
    }
    fcntl(port->fd, F_SETFL, fcntl(port->fd, F_GETFL) & ~O_NONBLOCK);
#endif
    port_ = std::move(port);
    log::info(log::kRig, "PTT über USB-Relais an " + resolved_ + ", Relais: " + std::to_string(options_.count));
}

void UsbRelayPtt::write(const std::vector<std::uint8_t>& bytes) {
    if (options_.sink) {
        options_.sink(bytes);
        return;
    }
    if (!port_) {
        throw DeviceError("Schnittstelle nicht offen");
    }
#ifdef _WIN32
    DWORD written = 0;
    if (!WriteFile(port_->handle, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) ||
        written != bytes.size()) {
        port_.reset(); // unplugged? Reopen next time
        throw DeviceError(resolved_ + ": Schreiben gescheitert (Modul abgezogen?)");
    }
    FlushFileBuffers(port_->handle);
#else
    const auto written = ::write(port_->fd, bytes.data(), bytes.size());
    if (written != static_cast<ssize_t>(bytes.size())) {
        port_.reset();
        throw DeviceError(resolved_ + ": Schreiben gescheitert (Modul abgezogen?)");
    }
    tcdrain(port_->fd);
#endif
}

void UsbRelayPtt::writeAll(bool on) {
    for (int channel = 1; channel <= options_.count; ++channel) {
        if (channel > 1 && options_.gapS > 0.0) {
            std::this_thread::sleep_for(std::chrono::duration<double>(options_.gapS));
        }
        write(relayFrame(channel, on));
    }
}

void UsbRelayPtt::set(bool keyed) {
    if (closed_) {
        throw DeviceError("schon geschlossen");
    }
    ensureOpen();
    try {
        writeAll(keyed);
    } catch (...) {
        if (keyed) { // some may have pulled in already: none stays so
            try {
                ensureOpen();
                writeAll(false);
            } catch (const std::exception& error) {
                log::error(log::kRig, std::string("USB-Relais nach einem Fehler nicht gelöst: ") + error.what());
            }
        }
        throw;
    }
    if (keyed && options_.settleS > 0.0) {
        std::this_thread::sleep_for(std::chrono::duration<double>(options_.settleS));
    }
}

std::string UsbRelayPtt::describe() const {
    const std::string where = resolved_.empty() ? options_.port : resolved_;
    return "USB-Relais " + where + (options_.count > 1 ? " (" + std::to_string(options_.count) + " Relais)" : "");
}

void UsbRelayPtt::close() {
    if (closed_) {
        return;
    }
    closed_ = true;
    try {
        if (port_ || options_.sink) {
            writeAll(false);
        }
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("USB-Relais beim Schliessen nicht gelöst: ") + error.what());
    }
    port_.reset();
}

} // namespace styxmtr::device
