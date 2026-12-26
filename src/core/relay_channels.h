// What each relay of a USB relay module does: it follows either the PTT or the
// connection to the Pluto (CONNECT), each with a delay of its own.
//
// As text, in the configuration (ptt_relay_channels) and in the settings: one
// entry per relay, "ptt:30 connect:0 ptt:120". The number of entries is the
// number of relays on the module.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace styxmtr::core {

enum class RelayEvent {
    Ptt,     // pulled in while transmitting
    Connect, // pulled in while the Pluto is connected
};

inline constexpr int kRelayChannelMax = 8;
// PTT: from the relay pulling in to the power. The minimum covers the pull-in time
// (SRD-05VDC: up to 10 ms) plus USB and the module's microcontroller, so that no
// contact ever closes under RF.
inline constexpr int kRelayLeadMinMs = 30;
inline constexpr int kRelayLeadMaxMs = 2000;
// CONNECT: from the connection to the relay pulling in.
inline constexpr int kRelayConnectDelayMaxMs = 60'000;

struct RelayChannel {
    RelayEvent event = RelayEvent::Ptt;
    int delayMs = kRelayLeadMinMs;
    bool operator==(const RelayChannel&) const = default;
};

int relayDelayMinMs(RelayEvent event);
int relayDelayMaxMs(RelayEvent event);

const char* relayEventName(RelayEvent event); // "ptt", "connect"
std::optional<RelayEvent> relayEventFromName(std::string_view name);

// nullopt if anything is off: unknown event, delay out of range, no or too many relays.
std::optional<std::vector<RelayChannel>> parseRelayChannels(std::string_view text);
std::string formatRelayChannels(const std::vector<RelayChannel>& channels);

} // namespace styxmtr::core
