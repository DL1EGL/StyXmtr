#include "dsp/hamdrm_bsr.h"

#include <algorithm>
#include <charconv>
#include <cstddef>

#include "dsp/hamdrm.h"

namespace styxmtr::dsp::hamdrm {

namespace {

constexpr std::size_t kMaxBytes = 65'536;
constexpr int kMaxSegment = 8'191; // 13 bits in the data group
constexpr int kEnd = -99;

std::optional<int> number(const std::string& line) {
    int value = 0;
    const char* end = line.data() + line.size();
    const auto [stop, error] = std::from_chars(line.data(), end, value);
    return error == std::errc() && stop == end ? std::optional<int>(value) : std::nullopt;
}

std::vector<std::string> linesOf(const std::vector<std::uint8_t>& data) {
    std::vector<std::string> lines(1);
    for (const std::uint8_t c : data) {
        if (c == '\n') {
            lines.emplace_back();
        } else if (c != '\r' && c != '\0') {
            lines.back() += char(c);
        }
    }
    std::erase_if(lines, [](const std::string& line) { return line.empty(); });
    return lines;
}

// Mode, width, protection, QAM and interleaver as five digits, like QSSTV.
std::string modeDigits(const TxFormat& f) {
    std::string digits;
    digits += f.mode == 'E' ? '2' : f.mode == 'B' ? '1' : '0';
    digits += f.bandwidthKhz > 2.4 ? '1' : '0';
    digits += f.highProtection ? '0' : '1';
    digits += f.qam == 64 ? '2' : f.qam == 16 ? '1' : '0';
    digits += '0';
    return digits;
}

} // namespace

std::vector<std::uint8_t> writeRequest(const Request& request, const TxFormat& format) {
    std::string text = std::to_string(request.transportId) + "\nH_OK\n" + std::to_string(request.segmentBytes) + "\n";
    for (const int segment : request.missing) {
        text += std::to_string(segment) + "\n";
    }
    text += std::to_string(kEnd) + "\n";
    if (!request.name.empty()) {
        text += request.name + "\n" + modeDigits(format);
    }
    return {text.begin(), text.end()};
}

std::optional<Request> readRequest(const std::vector<std::uint8_t>& data) {
    if (data.size() > kMaxBytes) {
        return std::nullopt;
    }
    const std::vector<std::string> lines = linesOf(data);
    if (lines.size() < 4 || lines[1] != "H_OK") {
        return std::nullopt;
    }
    const std::optional<int> id = number(lines[0]);
    const std::optional<int> bytes = number(lines[2]);
    if (!id || *id < 0 || *id > 0xFFFF || !bytes || *bytes < 1 || *bytes > kMaxSegment) {
        return std::nullopt;
    }
    Request request;
    request.transportId = *id;
    request.segmentBytes = *bytes;
    bool run = false;
    std::size_t at = 3;
    for (; at < lines.size(); ++at) {
        const std::optional<int> value = number(lines[at]);
        if (!value || *value > kMaxSegment) {
            return std::nullopt;
        }
        if (*value == kEnd) {
            break;
        }
        if (*value < 0) {
            run = !request.missing.empty();
            continue;
        }
        // Not ascending means damaged; it also keeps the list below 8192 entries.
        if (!request.missing.empty() && *value <= request.missing.back()) {
            return std::nullopt;
        }
        for (int i = run ? request.missing.back() + 1 : *value; i <= *value; ++i) {
            request.missing.push_back(i);
        }
        run = false;
    }
    if (request.missing.empty()) {
        return std::nullopt;
    }
    if (at + 1 < lines.size()) {
        request.name = safeFileName(lines[at + 1]);
    }
    return request;
}

} // namespace styxmtr::dsp::hamdrm
