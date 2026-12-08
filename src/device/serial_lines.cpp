// Port list and foot switch lookup for all platforms; the serial port itself
// is in serial_lines_win.cpp or serial_lines_posix.cpp.
#include "device/serial_lines.h"
#include "device/serial_lines_internal.h"

#include <algorithm>
#include <cctype>

#include "device/backend.h"

namespace styxmtr::device {

using detail::lower;

std::string modemLineName(ModemLine line) {
    switch (line) {
    case ModemLine::Cts:
        return "cts";
    case ModemLine::Dsr:
        return "dsr";
    case ModemLine::Dcd:
        return "dcd";
    }
    return "cts";
}

std::optional<ModemLine> modemLineFromName(const std::string& name) {
    const std::string key = lower(name);
    if (key == "cts") {
        return ModemLine::Cts;
    }
    if (key == "dsr") {
        return ModemLine::Dsr;
    }
    if (key == "dcd") {
        return ModemLine::Dcd;
    }
    return std::nullopt;
}

std::vector<SerialPortEntry> listSerialPorts() {
    std::vector<SerialPortEntry> out = detail::scanSerialPorts();
    std::sort(out.begin(), out.end(), [](const SerialPortEntry& a, const SerialPortEntry& b) {
#ifdef _WIN32
        // COM2 before COM10.
        if (a.port.size() != b.port.size()) {
            return a.port.size() < b.port.size();
        }
#endif
        return a.port < b.port;
    });
    return out;
}

std::vector<std::string> findFootSwitchPorts() {
    std::vector<std::string> out;
    for (const SerialPortEntry& entry : listSerialPorts()) {
#ifdef __APPLE__
        const bool ftdi = entry.port.find("/cu.usbserial-") != std::string::npos;
#else
        const bool ftdi = entry.vid == kFtdiVid;
#endif
        if (ftdi) {
            out.push_back(entry.port);
        }
    }
    return out;
}

std::string resolveFootSwitchPort(const std::string& wanted) {
    if (!wanted.empty() && wanted != kFootSwitchAuto) {
        return wanted;
    }
    const auto found = findFootSwitchPorts();
    if (found.empty()) {
        throw DeviceError("kein FTDI-Adapter gefunden");
    }
    if (found.size() > 1) {
        std::string list;
        for (const auto& port : found) {
            list += (list.empty() ? "" : ", ") + port;
        }
        throw DeviceError("mehrere FTDI-Adapter (" + list + "), bitte einen wählen");
    }
    return found.front();
}

} // namespace styxmtr::device

namespace styxmtr::device::detail {

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.rfind(prefix, 0) == 0;
}

} // namespace styxmtr::device::detail
