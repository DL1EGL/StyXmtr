#include "core/relay_channels.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace styxmtr::core {

int relayDelayMinMs(RelayEvent event) {
    return event == RelayEvent::Ptt ? kRelayLeadMinMs : 0;
}

int relayDelayMaxMs(RelayEvent event) {
    return event == RelayEvent::Ptt ? kRelayLeadMaxMs : kRelayConnectDelayMaxMs;
}

RelayEvent relayGpoEvent(int gpo) {
    return RelayEvent(int(RelayEvent::Gpo1) + gpo - 1);
}

int relayGpoOf(RelayEvent event) {
    return event >= RelayEvent::Gpo1 ? int(event) - int(RelayEvent::Gpo1) + 1 : 0;
}

std::string relayEventName(RelayEvent event) {
    const int gpo = relayGpoOf(event);
    return gpo > 0 ? "gpo" + std::to_string(gpo) : event == RelayEvent::Ptt ? "ptt" : "connect";
}

std::string relayEventLabel(RelayEvent event) {
    const int gpo = relayGpoOf(event);
    return gpo > 0 ? "GPO " + std::to_string(gpo) : event == RelayEvent::Ptt ? "PTT" : "CONNECT";
}

std::optional<RelayEvent> relayEventFromName(std::string_view name) {
    for (int i = 0; i <= int(RelayEvent::Gpo8); ++i) {
        const RelayEvent event = RelayEvent(i);
        if (name == relayEventName(event)) {
            return event;
        }
    }
    return std::nullopt;
}

const char* relayKindName(RelayKind kind) {
    return kind == RelayKind::Ch340 ? "ch340" : "tiny45";
}

std::string relayModuleKey(RelayKind kind, std::string_view id) {
    return std::string(relayKindName(kind)) + ":" + std::string(id);
}

std::string relayModuleKey(const RelayModule& module) {
    return relayModuleKey(module.kind, module.id);
}

namespace {

// "ptt:30"
std::optional<RelayChannel> parseChannel(std::string_view entry) {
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
    return RelayChannel{*event, delay};
}

// "ch340:COM7"; without relays yet
std::optional<RelayModule> parseModule(std::string_view entry) {
    for (const RelayKind kind : {RelayKind::Ch340, RelayKind::Tiny45}) {
        const std::string prefix = relayModuleKey(kind, "");
        if (entry.size() > prefix.size() && entry.substr(0, prefix.size()) == prefix) {
            return RelayModule{kind, std::string(entry.substr(prefix.size())), true, {}};
        }
    }
    return std::nullopt;
}

} // namespace

std::optional<std::vector<RelayModule>> parseRelayModules(std::string_view text) {
    std::vector<RelayModule> out;
    while (!text.empty()) {
        const std::size_t end = text.find(' ');
        const std::string_view entry = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        if (entry.empty()) {
            continue;
        }
        if (auto module = parseModule(entry)) {
            if (std::any_of(out.begin(), out.end(), [&](const RelayModule& known) {
                    return relayModuleKey(known) == relayModuleKey(*module);
                })) {
                return std::nullopt;
            }
            out.push_back(std::move(*module));
            continue;
        }
        if (out.empty()) {
            return std::nullopt;
        }
        if (entry == "off" && out.back().enabled && out.back().channels.empty()) {
            out.back().enabled = false;
            continue;
        }
        const auto channel = parseChannel(entry);
        if (!channel) {
            return std::nullopt;
        }
        out.back().channels.push_back(*channel);
    }
    for (const RelayModule& module : out) {
        if (module.channels.empty() || module.channels.size() > std::size_t(kRelayChannelMax)) {
            return std::nullopt;
        }
    }
    return out;
}

std::string formatRelayModules(const std::vector<RelayModule>& modules) {
    std::string out;
    for (const RelayModule& module : modules) {
        out += (out.empty() ? "" : " ") + relayModuleKey(module) + (module.enabled ? "" : " off");
        for (const RelayChannel& channel : module.channels) {
            out += " " + relayEventName(channel.event) + ":" + std::to_string(channel.delayMs);
        }
    }
    return out;
}

} // namespace styxmtr::core
