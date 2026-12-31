#include "core/pluto_uri.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <string_view>

namespace styxmtr::core {

namespace {

constexpr std::array<std::string_view, 10> kSchemes = {
    "ip:", "usb:", "serial:", "local:", "xml:", "synth:", "fake:", "replay:", "rtl:", "airspyhf:"};

} // namespace

std::string normalizePlutoUri(const std::string& uri) {
    std::string trimmed = uri;
    while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.back())) != 0) {
        trimmed.pop_back();
    }
    std::size_t start = 0;
    while (start < trimmed.size() && std::isspace(static_cast<unsigned char>(trimmed[start])) != 0) {
        ++start;
    }
    trimmed.erase(0, start);
    if (trimmed.empty()) {
        return trimmed;
    }
    std::string lower = trimmed;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (std::string_view scheme : kSchemes) {
        if (lower.rfind(scheme, 0) == 0) {
            // libiio compares the scheme exactly: it does not know "IP:".
            return std::string(scheme) + trimmed.substr(scheme.size());
        }
    }
    // A foreign scheme ("tcp:1.2.3.4": only letters before the first colon)
    // is left as is, so that the check reports it as unknown.
    // "pluto.local:30431" or "192.168.2.1" are addresses.
    const std::size_t colon = trimmed.find(':');
    if (colon != std::string::npos && colon >= 2 &&
        std::all_of(trimmed.begin(), trimmed.begin() + std::ptrdiff_t(colon),
                    [](unsigned char c) { return std::isalpha(c) != 0; })) {
        return trimmed;
    }
    return "ip:" + trimmed;
}

} // namespace styxmtr::core
