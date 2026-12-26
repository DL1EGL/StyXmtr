// What the relays of the USB relay modules do: each follows the PTT, the connection
// to the Pluto (CONNECT) or a button (GPO 1 to GPO 8), with a delay of its own. Any number of
// modules, both kinds side by side.
//
// As text, in the configuration (ptt_relays) and in the settings: per module its
// kind and where it is, then one entry per relay,
//     ch340:COM7 ptt:30 connect:0 tiny45:HW348 off ptt:120
// The number of entries is the number of relays on the module. "off": known, but
// not in use.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace styxmtr::core {

enum class RelayEvent {
    Ptt,     // pulled in while transmitting
    Connect, // pulled in while the Pluto is connected
    Gpo1,    // pulled in while the button GPO 1 is on; the others follow in order
    Gpo2,
    Gpo3,
    Gpo4,
    Gpo5,
    Gpo6,
    Gpo7,
    Gpo8,
};

inline constexpr int kRelayChannelMax = 8;
inline constexpr int kGpoCount = 8;
// PTT: from the relay pulling in to the power. The minimum covers the pull-in time
// (SRD-05VDC: up to 10 ms) plus USB and the module's microcontroller, so that no
// contact ever closes under RF.
inline constexpr int kRelayLeadMinMs = 30;
inline constexpr int kRelayLeadMaxMs = 2000;
// CONNECT and GPO: from the connection or the button to the relay pulling in.
inline constexpr int kRelayConnectDelayMaxMs = 60'000;

struct RelayChannel {
    RelayEvent event = RelayEvent::Ptt;
    int delayMs = kRelayLeadMinMs;
    bool operator==(const RelayChannel&) const = default;
};

int relayDelayMinMs(RelayEvent event);
int relayDelayMaxMs(RelayEvent event);

// GPO 1 to 8 as an event and back; 0 for PTT and CONNECT.
RelayEvent relayGpoEvent(int gpo);
int relayGpoOf(RelayEvent event);

std::string relayEventName(RelayEvent event);  // "ptt", "connect", "gpo1"
std::string relayEventLabel(RelayEvent event); // "PTT", "CONNECT", "GPO 1"
std::optional<RelayEvent> relayEventFromName(std::string_view name);

enum class RelayKind {
    Ch340,  // serial port, id = the port ("COM7", "/dev/ttyUSB0") or "auto"
    Tiny45, // USB HID, id = the board's serial or "auto"
};

const char* relayKindName(RelayKind kind); // "ch340", "tiny45"

struct RelayModule {
    RelayKind kind = RelayKind::Ch340;
    std::string id;
    bool enabled = true;
    std::vector<RelayChannel> channels{RelayChannel{}};
    bool operator==(const RelayModule&) const = default;
};

// "ch340:COM7": names a module everywhere (settings, rig command, UI).
std::string relayModuleKey(RelayKind kind, std::string_view id);
std::string relayModuleKey(const RelayModule& module);

// nullopt if anything is off: unknown kind or event, delay out of range, no or too
// many relays, the same module twice. An empty text is an empty list.
std::optional<std::vector<RelayModule>> parseRelayModules(std::string_view text);
std::string formatRelayModules(const std::vector<RelayModule>& modules);

} // namespace styxmtr::core
