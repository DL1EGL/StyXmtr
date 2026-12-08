#include "device/serial_stream.h"

#include "device/backend.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace styxmtr::device {

struct SerialStream::Handle {
#ifdef _WIN32
    HANDLE handle = INVALID_HANDLE_VALUE;
    int timeoutMs = -1; // last read timeout set (SetCommTimeouts)
    ~Handle() {
        if (handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
    }
#else
    int fd = -1;
    ~Handle() {
        if (fd >= 0) {
            ::close(fd);
        }
    }
#endif
};

SerialStream::SerialStream(const std::string& port) : port_(port), handle_(std::make_unique<Handle>()) {
#ifdef _WIN32
    const std::string path = port_.rfind("\\\\.\\", 0) == 0 ? port_ : "\\\\.\\" + port_;
    handle_->handle = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (handle_->handle == INVALID_HANDLE_VALUE) {
        const DWORD code = GetLastError();
        throw DeviceError(port_ + (code == ERROR_ACCESS_DENIED ? " ist von einem anderen Programm belegt"
                                   : code == ERROR_FILE_NOT_FOUND
                                       ? " gibt es nicht (Keyer gesteckt?)"
                                       : " lässt sich nicht öffnen (Fehler " + std::to_string(code) + ")"));
    }
    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    GetCommState(handle_->handle, &dcb);
    dcb.BaudRate = 115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    if (!SetCommState(handle_->handle, &dcb)) {
        throw DeviceError(port_ + " lässt sich nicht einstellen (Fehler " + std::to_string(GetLastError()) + ")");
    }
#else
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
    cfsetispeed(&tio, B115200);
    cfsetospeed(&tio, B115200);
    tio.c_cflag |= CLOCAL | CREAD;
    tio.c_cflag &= ~static_cast<tcflag_t>(CRTSCTS);
    tcsetattr(handle_->fd, TCSANOW, &tio);
    int bits = TIOCM_RTS | TIOCM_DTR;
    ioctl(handle_->fd, TIOCMBIS, &bits);
#endif
}

SerialStream::~SerialStream() = default;

std::size_t SerialStream::read(std::uint8_t* out, std::size_t max, int timeoutMs) {
#ifdef _WIN32
    if (timeoutMs != handle_->timeoutMs) {
        // Return as soon as a byte is there, at the latest after timeoutMs.
        COMMTIMEOUTS timeouts{};
        timeouts.ReadIntervalTimeout = MAXDWORD;
        timeouts.ReadTotalTimeoutMultiplier = MAXDWORD;
        timeouts.ReadTotalTimeoutConstant = DWORD(timeoutMs > 0 ? timeoutMs : 1);
        timeouts.WriteTotalTimeoutConstant = 200;
        if (!SetCommTimeouts(handle_->handle, &timeouts)) {
            throw DeviceError(port_ + " antwortet nicht mehr (abgezogen?)");
        }
        handle_->timeoutMs = timeoutMs;
    }
    DWORD got = 0;
    if (!ReadFile(handle_->handle, out, DWORD(max), &got, nullptr)) {
        throw DeviceError(port_ + " antwortet nicht mehr (abgezogen?)");
    }
    return std::size_t(got);
#else
    pollfd pfd{handle_->fd, POLLIN, 0};
    const int ready = ::poll(&pfd, 1, timeoutMs);
    if (ready < 0) {
        if (errno == EINTR) {
            return 0;
        }
        throw DeviceError(port_ + ": " + std::strerror(errno));
    }
    if (ready == 0) {
        return 0;
    }
    if (pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) {
        throw DeviceError(port_ + " antwortet nicht mehr (abgezogen?)");
    }
    const ssize_t got = ::read(handle_->fd, out, max);
    if (got < 0) {
        if (errno == EAGAIN || errno == EINTR) {
            return 0;
        }
        throw DeviceError(port_ + " antwortet nicht mehr: " + std::strerror(errno));
    }
    if (got == 0) {
        throw DeviceError(port_ + " antwortet nicht mehr (abgezogen?)");
    }
    return std::size_t(got);
#endif
}

void SerialStream::write(const std::vector<std::uint8_t>& bytes) {
#ifdef _WIN32
    DWORD written = 0;
    if (!WriteFile(handle_->handle, bytes.data(), DWORD(bytes.size()), &written, nullptr) || written != bytes.size()) {
        throw DeviceError(port_ + ": Schreiben gescheitert");
    }
#else
    std::size_t done = 0;
    while (done < bytes.size()) {
        const ssize_t n = ::write(handle_->fd, bytes.data() + done, bytes.size() - done);
        if (n < 0) {
            if (errno == EAGAIN || errno == EINTR) {
                pollfd pfd{handle_->fd, POLLOUT, 0};
                if (::poll(&pfd, 1, 200) <= 0) {
                    throw DeviceError(port_ + ": Schreiben gescheitert");
                }
                continue;
            }
            throw DeviceError(port_ + ": Schreiben gescheitert: " + std::strerror(errno));
        }
        done += std::size_t(n);
    }
#endif
}

} // namespace styxmtr::device
