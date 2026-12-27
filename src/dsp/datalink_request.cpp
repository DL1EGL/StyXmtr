#include "dsp/datalink_request.h"

#include <algorithm>
#include <cstddef>

namespace styxmtr::dsp::datalink {

namespace {

constexpr std::uint8_t kRequestFormat = 0x01;
constexpr std::size_t kHeader = 8;
constexpr std::size_t kPart = 6;

void put(std::vector<std::uint8_t>& out, std::uint32_t value, int bytes) {
    for (int i = bytes - 1; i >= 0; --i) {
        out.push_back(std::uint8_t(value >> (8 * i)));
    }
}

std::uint32_t get(const std::vector<std::uint8_t>& data, std::size_t at, int bytes) {
    std::uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) {
        value = value << 8U | data[at + std::size_t(i)];
    }
    return value;
}

} // namespace

std::vector<std::uint8_t> writeRequest(const Request& request) {
    std::vector<std::uint8_t> out{kRequestFormat};
    put(out, request.id, 4);
    put(out, std::uint32_t(request.bytes), 3);
    const std::size_t parts = std::min(request.missing.size(), kRequestParts);
    for (std::size_t i = 0; i < parts; ++i) {
        Range r = request.missing[i];
        if (i + 1 == parts) {
            r.bytes = request.missing.back().from + request.missing.back().bytes - r.from;
        }
        put(out, std::uint32_t(r.from), 3);
        put(out, std::uint32_t(r.bytes), 3);
    }
    return out;
}

std::optional<Request> readRequest(const std::vector<std::uint8_t>& data) {
    if (data.size() < kHeader + kPart || (data.size() - kHeader) % kPart != 0 || data[0] != kRequestFormat ||
        (data.size() - kHeader) / kPart > kRequestParts) {
        return std::nullopt;
    }
    Request out;
    out.id = get(data, 1, 4);
    out.bytes = int(get(data, 5, 3));
    int end = -1; // of the part before; the next one must leave a gap
    for (std::size_t at = kHeader; at < data.size(); at += kPart) {
        const Range r{int(get(data, at, 3)), int(get(data, at + 3, 3))};
        if (r.from <= end || r.bytes < 1 || r.from + r.bytes > out.bytes) {
            return std::nullopt;
        }
        end = r.from + r.bytes;
        out.missing.push_back(r);
    }
    return out;
}

} // namespace styxmtr::dsp::datalink
