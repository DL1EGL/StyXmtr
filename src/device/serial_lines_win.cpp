// The serial port on Windows: SetupAPI for the list, GetCommModemStatus and
// WaitCommEvent for the status lines.
#include "device/serial_lines.h"
#include "device/serial_lines_internal.h"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "device/backend.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <setupapi.h>
#include <devguid.h>

namespace styxmtr::device {

using detail::lower;
using detail::startsWith;

namespace {

// "...vid_0403&pid_6001..." -> the four digits after key.
std::string hexAfter(const std::string& ids, const std::string& key) {
    const auto at = ids.find(key);
    if (at == std::string::npos || at + key.size() + 4 > ids.size()) {
        return {};
    }
    return ids.substr(at + key.size(), 4);
}

} // namespace

std::vector<SerialPortEntry> detail::scanSerialPorts() {
    std::vector<SerialPortEntry> out;
    // Device class "Ports", only what is currently plugged in. For USB adapters
    // the hardware ID carries VID and PID ("FTDIBUS\COMPORT&VID_0403&PID_6001").
    HDEVINFO set = SetupDiGetClassDevsA(&GUID_DEVCLASS_PORTS, nullptr, nullptr, DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE) {
        return out;
    }
    SP_DEVINFO_DATA info{};
    info.cbSize = sizeof(info);
    for (DWORD index = 0; SetupDiEnumDeviceInfo(set, index, &info); ++index) {
        char ids[1024] = {};
        SetupDiGetDeviceRegistryPropertyA(set, &info, SPDRP_HARDWAREID, nullptr, reinterpret_cast<PBYTE>(ids),
                                          sizeof(ids) - 2, nullptr);
        HKEY key = SetupDiOpenDevRegKey(set, &info, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
        if (key == INVALID_HANDLE_VALUE) {
            continue;
        }
        char name[64] = {};
        DWORD size = sizeof(name) - 1;
        DWORD type = 0;
        if (RegQueryValueExA(key, "PortName", nullptr, &type, reinterpret_cast<LPBYTE>(name), &size) == ERROR_SUCCESS &&
            type == REG_SZ && startsWith(lower(name), "com")) {
            const std::string hardware = lower(ids);
            out.push_back({name, hexAfter(hardware, "vid_"), hexAfter(hardware, "pid_")});
        }
        RegCloseKey(key);
    }
    SetupDiDestroyDeviceInfoList(set);
    return out;
}

struct ModemLines::Handle {
    HANDLE handle = INVALID_HANDLE_VALUE;
    bool watch = false;
    OVERLAPPED overlapped{};
    DWORD mask = 0;
    bool pending = false; // WaitCommEvent still running
    ~Handle() {
        if (handle != INVALID_HANDLE_VALUE) {
            if (pending) { // cancel first, then overlapped belongs to us again
                CancelIo(handle);
                DWORD ignored = 0;
                GetOverlappedResult(handle, &overlapped, &ignored, TRUE);
            }
            CloseHandle(handle);
        }
        if (overlapped.hEvent != nullptr) {
            CloseHandle(overlapped.hEvent);
        }
    }
};

ModemLines::ModemLines(const std::string& port, bool watch) : port_(port), handle_(std::make_unique<Handle>()) {
    handle_->watch = watch;
    const std::string path = startsWith(port_, "\\\\.\\") ? port_ : "\\\\.\\" + port_;
    handle_->handle = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                  watch ? FILE_FLAG_OVERLAPPED : 0, nullptr);
    if (handle_->handle == INVALID_HANDLE_VALUE) {
        const DWORD code = GetLastError();
        throw DeviceError(port_ + (code == ERROR_ACCESS_DENIED ? " ist von einem anderen Programm belegt"
                                   : code == ERROR_FILE_NOT_FOUND
                                       ? " gibt es nicht (Adapter gesteckt?)"
                                       : " lässt sich nicht öffnen (Fehler " + std::to_string(code) + ")"));
    }
    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    GetCommState(handle_->handle, &dcb);
    dcb.BaudRate = 9600;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fOutxCtsFlow = FALSE; // CTS is a switch here, not flow control
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    if (!SetCommState(handle_->handle, &dcb)) {
        throw DeviceError(port_ + " lässt sich nicht einstellen (Fehler " + std::to_string(GetLastError()) + ")");
    }
    if (watch) {
        handle_->overlapped.hEvent = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        if (handle_->overlapped.hEvent == nullptr || !SetCommMask(handle_->handle, EV_CTS | EV_DSR | EV_RLSD)) {
            throw DeviceError(port_ + ": Meldeleitungen lassen sich nicht beobachten (Fehler " +
                              std::to_string(GetLastError()) + ")");
        }
    }
}

ModemLines::~ModemLines() = default;

ModemLineState ModemLines::readAll() {
    DWORD status = 0;
    DWORD errors = 0;
    if (!ClearCommError(handle_->handle, &errors, nullptr) || !GetCommModemStatus(handle_->handle, &status)) {
        throw DeviceError(port_ + " antwortet nicht mehr (Adapter abgezogen?)");
    }
    return {(status & MS_CTS_ON) != 0, (status & MS_DSR_ON) != 0, (status & MS_RLSD_ON) != 0};
}

bool ModemLines::waitChange(int timeoutMs) {
    if (!handle_->watch) {
        throw std::logic_error("ModemLines ohne watch");
    }
    Handle& h = *handle_;
    if (!h.pending) {
        ResetEvent(h.overlapped.hEvent);
        h.mask = 0;
        if (WaitCommEvent(h.handle, &h.mask, &h.overlapped)) {
            return true;
        }
        if (GetLastError() != ERROR_IO_PENDING) {
            throw DeviceError(port_ + " antwortet nicht mehr (Adapter abgezogen?)");
        }
        h.pending = true;
    }
    if (WaitForSingleObject(h.overlapped.hEvent, DWORD(std::max(0, timeoutMs))) == WAIT_TIMEOUT) {
        return false;
    }
    h.pending = false;
    DWORD ignored = 0;
    if (!GetOverlappedResult(h.handle, &h.overlapped, &ignored, FALSE)) {
        throw DeviceError(port_ + " antwortet nicht mehr (Adapter abgezogen?)");
    }
    return true;
}

bool ModemLines::read(ModemLine line) {
    // After unplugging both fail; ClearCommError is more reliable.
    DWORD status = 0;
    DWORD errors = 0;
    if (!ClearCommError(handle_->handle, &errors, nullptr) || !GetCommModemStatus(handle_->handle, &status)) {
        throw DeviceError(port_ + " antwortet nicht mehr (Adapter abgezogen?)");
    }
    switch (line) {
    case ModemLine::Cts:
        return (status & MS_CTS_ON) != 0;
    case ModemLine::Dsr:
        return (status & MS_DSR_ON) != 0;
    case ModemLine::Dcd:
        return (status & MS_RLSD_ON) != 0;
    }
    return false;
}

} // namespace styxmtr::device
