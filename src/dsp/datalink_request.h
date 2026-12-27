// The request for missing parts of a file sent with dsp/datalink.h. It travels like a
// file, named kRequestName, with this content, numbers with the high byte first:
//
//     1  format, 0x01
//     4  id of the transfer it is about
//     3  bytes of the whole transfer
//     n  the missing parts, ascending: 3 position, 3 bytes
//
// Who asks stands in the block. No Qt.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "dsp/datalink.h"

namespace styxmtr::dsp::datalink {

inline constexpr const char* kRequestName = "req.alt";
// More parts than that become one from there on, so that a request stays short.
inline constexpr std::size_t kRequestParts = 100;

struct Request {
    std::uint32_t id = 0;
    int bytes = 0;
    std::vector<Range> missing; // ascending, never touching, never empty
};

std::vector<std::uint8_t> writeRequest(const Request& request);

// Nothing if it is no request. The content comes from the air: every number is checked.
std::optional<Request> readRequest(const std::vector<std::uint8_t>& data);

} // namespace styxmtr::dsp::datalink
