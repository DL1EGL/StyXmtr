// A Pluto in memory, for tests and the synthetic transponder: attributes as a
// table, the rule "below 2 083 333 Hz only with FIR" as on the device
// (measured), register 0x027 follows gpo_set.
#pragma once

#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "core/numtext.h"
#include "device/backend.h"

namespace styxmtr::device {

class MemoryBackend : public Backend {
public:
    MemoryBackend() {
        const std::string phy = kPhy;
        set(phy, "ensm_mode", "", false, "alert");
        set(phy, "trx_rate_governor", "", false, "nominal");
        set(phy, "calib_mode", "", false, "auto");
        set(phy, "filter_fir_config", "", false, "FIR Rx: 0,0 Tx: 0,0");
        set(phy, "voltage_filter_fir_en", "out", false, "0");
        set(phy, "quadrature_tracking_en", "voltage0", false, "1");
        set(phy, "rf_dc_offset_tracking_en", "voltage0", false, "0");
        set(phy, "bb_dc_offset_tracking_en", "voltage0", false, "1");
        set(phy, "gain_control_mode", "voltage0", false, "slow_attack");
        set(phy, "hardwaregain", "voltage0", false, "71.000000 dB");
        set(phy, "hardwaregain", "voltage0", true, "-10.000000 dB");
        set(phy, "sampling_frequency", "voltage0", false, "30720000");
        set(phy, "sampling_frequency", "voltage0", true, "30720000");
        set(phy, "sampling_frequency_available", "voltage0", false, "[2083333 1 61440000]");
        set(phy, "rf_bandwidth", "voltage0", false, "18000000");
        set(phy, "rf_bandwidth", "voltage0", true, "18000000");
        set(phy, "frequency", "altvoltage0", true, "2400000000");
        set(phy, "frequency", "altvoltage1", true, "2450000000");
        set(phy, "powerdown", "altvoltage0", true, "0");
        set(phy, "powerdown", "altvoltage1", true, "0");
        set(phy, "xo_correction", "", false, "40000000");
        debug["adi,xo-disable-use-ext-refclk-enable"] = "1";
        debug["adi,gpo-manual-mode-enable"] = "0";
        debug["gpo_set"] = "";
        debug["direct_reg_access"] = "0x0";
    }

    static std::string key(const std::string& dev, const std::string& attr, const std::string& ch, bool out) {
        return dev + "|" + ch + (out ? "|out|" : "|in|") + attr;
    }
    void set(const std::string& dev, const std::string& attr, const std::string& ch, bool out, std::string value) {
        attrs[key(dev, attr, ch, out)] = std::move(value);
    }

    std::vector<std::pair<std::string, std::string>> contextAttrs() override {
        return {{"hw_model", "Analog Devices PlutoSDR Rev.C (Z7010-AD9363A)"}};
    }
    std::vector<std::string> listDevices() override { return {kPhy, kRxDev, kTxDev}; }

    std::string readAttr(const std::string& dev, const std::string& attr, const std::string& ch, bool out) override {
        const auto found = attrs.find(key(dev, attr, ch, out));
        if (found == attrs.end()) {
            throw DeviceError(dev + " hat kein Attribut '" + attr + "'");
        }
        return found->second;
    }

    void writeAttr(const std::string& dev, const std::string& attr, const std::string& value, const std::string& ch,
                   bool out) override {
        const std::string k = key(dev, attr, ch, out);
        if (attrs.find(k) == attrs.end()) {
            throw DeviceError(dev + " hat kein Attribut '" + attr + "'");
        }
        writes.push_back(k + "=" + value.substr(0, 40));
        if (attr == "sampling_frequency") {
            const double rate = numtext::parseDouble(value);
            const double floor = firOn() ? 2083333.0 / firFactor() : 2083334.0;
            if (rate < floor) {
                throw DeviceError("Invalid argument");
            }
            set(dev, attr, "voltage0", false, std::to_string(static_cast<long long>(rate)));
            set(dev, attr, "voltage0", true, std::to_string(static_cast<long long>(rate)));
            return;
        }
        if (attr == "filter_fir_config") {
            firText = value;
            const auto dec = value.find("DEC ");
            factor = dec == std::string::npos ? 1 : std::stoi(value.substr(dec + 4));
            attrs[k] = "FIR Rx: 128," + std::to_string(factor) + " Tx: 128," + std::to_string(factor);
            return;
        }
        if (attr == "voltage_filter_fir_en") {
            attrs[k] = value;
            const double low = value == "1" ? 2083333.0 / factor : 2083333.0;
            set(kPhy, "sampling_frequency_available", "voltage0", false,
                "[" + std::to_string(static_cast<long long>(low)) + " 1 61440000]");
            return;
        }
        attrs[k] = value;
    }

    std::string readDebugAttr(const std::string&, const std::string& attr) override {
        if (attr == "direct_reg_access") {
            const int address = std::stoi(debug["direct_reg_access"], nullptr, 0);
            int value = 0;
            if (address == 0x027) {
                value = gpoLevels << 4;
            }
            char hex[16];
            std::snprintf(hex, sizeof hex, "0x%X", value);
            return hex;
        }
        const auto found = debug.find(attr);
        if (found == debug.end()) {
            throw DeviceError("kein Debug-Attribut '" + attr + "'");
        }
        return found->second;
    }

    void writeDebugAttr(const std::string&, const std::string& attr, const std::string& value) override {
        if (debug.find(attr) == debug.end()) {
            throw DeviceError("kein Debug-Attribut '" + attr + "'");
        }
        debug[attr] = value;
        if (attr == "gpo_set") {
            const int pin = value[0] - '0';
            const bool high = value.size() > 2 && value[2] == '1';
            gpoLevels = high ? (gpoLevels | (1 << pin)) : (gpoLevels & ~(1 << pin));
        }
    }

    void startRx(const StreamPlan&) override {}
    // RX2 as with 2r2t firmware: set rx2 before opening (creates the
    // attributes of voltage1); every switch is recorded in rxPortSwitches.
    bool hasRx2() override { return rx2; }
    void switchRxPort(int port) override {
        if (port != 0 && !rx2) {
            Backend::switchRxPort(port);
        }
        if (port != rxPort_) {
            rxPort_ = port;
            rxPortSwitches.push_back(port);
        }
    }
    void enableRx2() {
        rx2 = true;
        for (const char* attr : {"gain_control_mode", "hardwaregain"}) {
            const auto found = attrs.find(key(kPhy, attr, "voltage0", false));
            if (found != attrs.end()) {
                set(kPhy, attr, "voltage1", false, found->second);
            }
        }
    }
    // TX2 as with 2r2t firmware: enableTx2 before opening (creates the
    // attenuation of voltage1 out); every switch is recorded in txPortSwitches.
    bool hasTx2() override { return tx2; }
    void switchTxPort(int port) override {
        if (port != 0 && !tx2) {
            Backend::switchTxPort(port);
        }
        if (port != txPort_) {
            for (const char* ch : {"voltage0", "voltage1"}) {
                set(kPhy, "hardwaregain", ch, true, "-89.750000 dB");
            }
            txPort_ = port;
            txPortSwitches.push_back(port);
        }
    }
    void enableTx2() {
        tx2 = true;
        set(kPhy, "hardwaregain", "voltage1", true, "-10.000000 dB");
    }
    double txGainOf(int port) {
        return numtext::parseDouble(attrs[key(kPhy, "hardwaregain", "voltage" + std::to_string(port), true)]);
    }
    Samples readRx() override { return Samples(4096); }
    void stopRx() override {}
    StreamStats rxStats() override { return {}; }
    void close() override {}
    std::string describe() const override { return "MemoryBackend"; }

    bool firOn() { return attrs[key(kPhy, "voltage_filter_fir_en", "out", false)] == "1"; }
    int firFactor() const { return factor; }
    double txGain() { return numtext::parseDouble(attrs[key(kPhy, "hardwaregain", "voltage0", true)]); }

    std::map<std::string, std::string> attrs;
    bool rx2 = false;
    std::vector<int> rxPortSwitches;
    bool tx2 = false;
    std::vector<int> txPortSwitches;
    std::map<std::string, std::string> debug;
    std::vector<std::string> writes;
    std::string firText;
    int factor = 1;
    int gpoLevels = 0;
};

} // namespace styxmtr::device
