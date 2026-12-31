// The plutotrx configuration (Config.to_dict(); plutotrx is the Python predecessor
// in the AdalmPluto project), as LogRunner sends it.
//
// Deliberately not a struct with ~75 fields: the values stay a dictionary with the
// plutotrx factory defaults underneath (src/core/config_defaults.json,
// tools/make_core_vectors.py). Typed accessors exist for what the device layer
// reads. Unknown keys are carried along and not evaluated, like `extra` in
// Config.from_dict.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "wire/value.h"

namespace styxmtr::core {

inline constexpr double kPttOffDbm = -40.0;
inline constexpr double kRelayFloorHardwaregainDb = -40.0;

// The folder of the plutotrx configuration (config_path().parent): mmbeacon/ and
// known_hosts live next to it.
std::string configDir();
// The configuration file itself (config_path() in plutotrx).
std::string configPath();

class Config {
public:
    // Factory defaults of plutotrx.
    Config();
    // Like Config.from_dict: factory defaults, with `data` on top.
    static Config fromDict(const wire::Value& data);

    const wire::Value& values() const { return values_; }
    double number(const std::string& key) const;
    std::int64_t integer(const std::string& key) const;
    std::string text(const std::string& key) const;
    bool flag(const std::string& key) const;
    // Python representation of a value for messages (repr for floating-point numbers).
    std::string repr(const std::string& key) const;

    // With scheme: "192.168.2.1" becomes "ip:192.168.2.1" as when opening
    // (IioBackend::normalizeUri), otherwise the TX check rejects the address.
    std::string uri() const;
    double clampedTxPowerDbm() const;
    std::string mqttHost() const;
    // What ptt_output switches besides the firmware of the Pluto.
    bool pttByMio() const;
    bool pttByRelays() const;
    std::string redactedUri() const;

    double effectiveRxLoHz(double beaconOffsetHz = 0.0, std::optional<double> rateHz = {}) const;
    // The LO at the Pluto: with an up-converter that much below the uplink.
    double effectiveTxLoHz(std::optional<double> uplinkHz = {}) const;
    // Oscillator of the external up-converter on QO-100, 0 = the Pluto transmits
    // the uplink itself.
    double txConverterLoHz() const { return number("tx_converter_lo_hz"); }

    // What blocks transmitting. Checks connection, PTT and PTT output; the
    // checks of the chains (audio, TX chain, VOX, filter) are not included yet.
    std::vector<std::string> problems() const;
    std::vector<std::string> problemsConnection() const;
    std::vector<std::string> problemsPtt() const;
    std::vector<std::string> problemsPttOutput() const;
    std::vector<std::string> warningsTxPower() const;

private:
    wire::Value values_;
};

} // namespace styxmtr::core
