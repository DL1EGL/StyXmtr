// The serial port on Linux and macOS: /sys/class/tty or /dev/cu.* for the
// list, ioctl(TIOCMGET) for the status lines.
#include "device/serial_lines.h"
#include "device/serial_lines_internal.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <thread>

#include "device/backend.h"

#include <fcntl.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

namespace styxmtr::device {

using detail::lower;
using detail::startsWith;

#ifndef __APPLE__
namespace {

std::string firstLine(const std::filesystem::path& path) {
    std::ifstream in(path);
    std::string line;
    std::getline(in, line);
    return lower(line);
}

} // namespace
#endif

std::vector<SerialPortEntry> detail::scanSerialPorts() {
    std::vector<SerialPortEntry> out;
#ifdef __APPLE__
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator("/dev", error)) {
        const std::string name = entry.path().filename().string();
        if (!startsWith(name, "cu.") || name.find("Bluetooth") != std::string::npos ||
            name.find("debug-console") != std::string::npos || name.find("wlan") != std::string::npos) {
            continue;
        }
        SerialPortEntry port{entry.path().string(), {}, {}};
        if (startsWith(name, "cu.wchusbserial")) {
            port.vid = "1a86";
            port.pid = "7523";
        }
        out.push_back(port);
    }
#else
    // Linux: /sys/class/tty/<name>/device points to the interface. idVendor
    // is at the USB device: for ttyACM one level up, for ttyUSB two (the
    // interface 1-1:1.0 lies in between). So search upwards.
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator("/sys/class/tty", error)) {
        const std::string name = entry.path().filename().string();
        if (!startsWith(name, "ttyUSB") && !startsWith(name, "ttyACM")) {
            continue;
        }
        SerialPortEntry port{"/dev/" + name, {}, {}};
        std::error_code ignored;
        auto dir = std::filesystem::canonical(entry.path() / "device", ignored);
        for (int up = 0; !ignored && up < 4 && !dir.empty(); ++up, dir = dir.parent_path()) {
            if (std::filesystem::exists(dir / "idVendor", ignored)) {
                port.vid = firstLine(dir / "idVendor");
                port.pid = firstLine(dir / "idProduct");
                break;
            }
        }
        out.push_back(port);
    }
#endif
    return out;
}

struct ModemLines::Handle {
    bool watch = false;
    int fd = -1;
    ~Handle() {
        if (fd >= 0) {
            ::close(fd);
        }
    }
};

ModemLines::ModemLines(const std::string& port, bool watch) : port_(port), handle_(std::make_unique<Handle>()) {
    handle_->watch = watch;
    handle_->fd = ::open(port_.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (handle_->fd < 0) {
        const int code = errno;
        throw DeviceError(port_ + " lässt sich nicht öffnen: " + std::strerror(code) +
                          (code == EACCES ? " (Linux: Benutzer in die Gruppe dialout)" : ""));
    }
    termios tio{};
    if (tcgetattr(handle_->fd, &tio) != 0) {
        throw DeviceError(port_ + " ist keine serielle Schnittstelle");
    }
    cfmakeraw(&tio);
    cfsetispeed(&tio, B9600);
    cfsetospeed(&tio, B9600);
    tio.c_cflag |= CLOCAL | CREAD;
    tio.c_cflag &= ~static_cast<tcflag_t>(CRTSCTS);
    tcsetattr(handle_->fd, TCSANOW, &tio);
    int bits = TIOCM_RTS | TIOCM_DTR;
    if (ioctl(handle_->fd, TIOCMBIS, &bits) != 0) {
        throw DeviceError(port_ + ": RTS und DTR lassen sich nicht setzen");
    }
}

ModemLines::~ModemLines() = default;

ModemLineState ModemLines::readAll() {
    int status = 0;
    if (ioctl(handle_->fd, TIOCMGET, &status) != 0) {
        throw DeviceError(port_ + " antwortet nicht mehr (Adapter abgezogen?)");
    }
    return {(status & TIOCM_CTS) != 0, (status & TIOCM_DSR) != 0, (status & TIOCM_CAR) != 0};
}

bool ModemLines::waitChange(int timeoutMs) {
    if (!handle_->watch) {
        throw std::logic_error("ModemLines ohne watch");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(std::clamp(timeoutMs, 0, 1)));
    return true;
}

bool ModemLines::read(ModemLine line) {
    int status = 0;
    if (ioctl(handle_->fd, TIOCMGET, &status) != 0) {
        throw DeviceError(port_ + " antwortet nicht mehr (Adapter abgezogen?)");
    }
    switch (line) {
    case ModemLine::Cts:
        return (status & TIOCM_CTS) != 0;
    case ModemLine::Dsr:
        return (status & TIOCM_DSR) != 0;
    case ModemLine::Dcd:
        return (status & TIOCM_CAR) != 0;
    }
    return false;
}

} // namespace styxmtr::device
