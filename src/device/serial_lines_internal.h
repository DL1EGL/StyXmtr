// Shared by serial_lines.cpp and the platform part (serial_lines_win.cpp or
// serial_lines_posix.cpp, chosen by CMake).
#pragma once

#include <string>
#include <vector>

#include "device/serial_lines.h"

namespace styxmtr::device::detail {

std::string lower(std::string text);
bool startsWith(const std::string& text, const std::string& prefix);

// The ports as the system lists them, unsorted (see listSerialPorts).
std::vector<SerialPortEntry> scanSerialPorts();

} // namespace styxmtr::device::detail
