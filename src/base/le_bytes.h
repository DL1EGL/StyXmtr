// Little-endian integers appended to a byte string, for WAV headers.
#pragma once

#include <cstdint>
#include <string>

namespace styxmtr::base {

inline void put16(std::string& out, std::uint16_t v) {
    out.push_back(char(v & 0xFF));
    out.push_back(char(v >> 8));
}

inline void put32(std::string& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(char((v >> (8 * i)) & 0xFF));
    }
}

} // namespace styxmtr::base
