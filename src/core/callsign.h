// Callsign as the root of the PlutoDVB2 MQTT tree. Pure text checks, used by
// the configuration (core::Config) and by the MQTT client (device::mqtt).
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace styxmtr::core {

inline constexpr std::size_t kMaxCallsignLength = 16;

// Callsign as it should appear in the tree: without whitespace, upper case.
std::string normaliseCallsign(const std::string& text);
// What makes this callsign unusable as a tree root (empty = usable).
std::vector<std::string> checkCallsign(const std::string& text);

} // namespace styxmtr::core
