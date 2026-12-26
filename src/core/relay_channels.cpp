#include "core/relay_channels.h"

#include <charconv>

namespace styxmtr::core {

int relayDelayMinMs(RelayEvent event) {
    return event == RelayEvent::Ptt ? kRelayLeadMinMs : 0;
}

int relayDelayMaxMs(RelayEvent event) {
    return event == RelayEvent::Ptt ? kRelayLeadMaxMs : kRelayConnectDelayMaxMs;
}

const char* relayEventName(RelayEvent event) {
    return event == RelayEvent::Ptt ? "ptt" : "connect";
}

std::optional<RelayEvent> relayEventFromName(std::string_view name) {
    for (const RelayEvent event : {RelayEvent::Ptt, RelayEvent::Connect}) {
        if (name == relayEventName(event)) {
            return event;
        }
    }
    return std::nullopt;
}

std::optional<std::vector<RelayChannel>> parseRelayChannels(std::string_view text) {
    std::vector<RelayChannel> out;
    while (!text.empty()) {
        const std::size_t end = text.find(' ');
        const std::string_view entry = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        if (entry.empty()) {
            continue;
        }
        const std::size_t colon = entry.find(':');
        const auto event = relayEventFromName(entry.substr(0, colon));
        if (!event || colon == std::string_view::npos) {
            return std::nullopt;
        }
        const std::string_view digits = entry.substr(colon + 1);
        int delay = 0;
        const auto [stop, error] = std::from_chars(digits.data(), digits.data() + digits.size(), delay);
        if (error != std::errc() || stop != digits.data() + digits.size() || delay < relayDelayMinMs(*event) ||
            delay > relayDelayMaxMs(*event)) {
            return std::nullopt;
        }
        out.push_back({*event, delay});
    }
    if (out.empty() || out.size() > std::size_t(kRelayChannelMax)) {
        return std::nullopt;
    }
    return out;
}

std::string formatRelayChannels(const std::vector<RelayChannel>& channels) {
    std::string out;
    for (const RelayChannel& channel : channels) {
        out += (out.empty() ? "" : " ") + std::string(relayEventName(channel.event)) + ":" +
               std::to_string(channel.delayMs);
    }
    return out;
}

} // namespace styxmtr::core
