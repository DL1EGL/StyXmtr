#include "core/numtext.h"
#include "device/backend.h"

#include <cmath>
#include <cstdio>
#include <sstream>

#include "device/fir.h"
#include "base/log.h"

namespace styxmtr::device {

Backend::~Backend() = default;

std::string fixed(double value, int digits) {
    return numtext::fixed(value, digits);
}

void Backend::startTx(const StreamPlan&) {
    throw DeviceError(describe() + " kann nicht senden");
}

void Backend::writeTx(const Samples&) {
    throw DeviceError(describe() + " kann nicht senden");
}

double Backend::readFloat(const std::string& device, const std::string& attr, const std::string& channel, bool output) {
    const std::string raw = readAttr(device, attr, channel, output);
    std::istringstream words(raw);
    std::string first;
    words >> first;
    try {
        std::size_t used = 0;
        const double value = numtext::parseDouble(first, &used);
        if (used == first.size()) {
            return value;
        }
    } catch (const std::exception&) {
    }
    throw DeviceError(device + "/" + attr + " ist keine Zahl: '" + raw + "'");
}

double Backend::sampleRateHz(bool output) {
    return readFloat(kPhy, "sampling_frequency", kRfChannel, output);
}

double Backend::loHz(bool output) {
    return readFloat(kPhy, "frequency", output ? kTxLoChannel : kRxLoChannel, true);
}

void Backend::setLoHz(double hz, bool output) {
    const std::string value = std::to_string(std::llround(hz));
    if (!output) {
        writeAttr(kPhy, "frequency", value, kRxLoChannel, true);
        return;
    }
    // The TX LO is powered down while not transmitting. A frequency written to a
    // powered-down synthesizer may not lock once it is powered up again (suspected
    // after a restart of StyXmtr: TX silent until the Pluto lost power). So it is
    // switched on for the change and returns to its previous state afterwards.
    bool wasDown = false;
    try {
        wasDown = txLoPowerdown();
    } catch (const DeviceError&) {
    }
    if (!wasDown) {
        writeAttr(kPhy, "frequency", value, kTxLoChannel, true);
        return;
    }
    setTxLoPowerdown(false);
    try {
        writeAttr(kPhy, "frequency", value, kTxLoChannel, true);
    } catch (...) {
        setTxLoPowerdown(true);
        throw;
    }
    setTxLoPowerdown(true);
}

void Backend::setTxLoPowerdown(bool down) {
    writeAttr(kPhy, "powerdown", down ? "1" : "0", kTxLoChannel, true);
}

bool Backend::txLoPowerdown() {
    const std::string raw = readAttr(kPhy, "powerdown", kTxLoChannel, true);
    return raw.find('1') == 0;
}

double Backend::setSampleRateHz(double hz, bool output) {
    const long long target = std::llround(hz);
    try {
        writeAttr(kPhy, "sampling_frequency", std::to_string(target), kRfChannel, output);
    } catch (const DeviceError&) {
        writeAttr(kPhy, "sampling_frequency", std::to_string(target + 1), kRfChannel, output);
        log::info(log::kRig, "Rate " + std::to_string(target) + " Hz abgelehnt, " + std::to_string(target + 1) +
                                 " Hz angenommen (Off-by-one des Treibers)");
    }
    return sampleRateHz(output);
}

void Backend::prepareRate(double hz) {
    fir::ensure(*this, hz, firTxGainDb);
}

double Backend::negotiateRate(double hz, bool output) {
    prepareRate(hz);
    return setSampleRateHz(hz, output);
}

double Backend::rxHardwaregainDb() {
    return readFloat(kPhy, "hardwaregain", rxGainChannel(), false);
}

void Backend::setRxHardwaregainDb(double db) {
    const double limited = std::min(std::max(db, 0.0), 70.0);
    writeAttr(kPhy, "hardwaregain", fixed(limited, 2), rxGainChannel(), false);
}

bool Backend::holdOtherTxClosed() {
    const std::string other = otherTxChannel();
    double now = 0.0;
    try {
        now = readFloat(kPhy, "hardwaregain", other, true);
    } catch (const DeviceError&) {
        return true; // no second transmitter
    }
    if (now <= kTxClosedDb + 0.01) {
        return true;
    }
    try {
        writeAttr(kPhy, "hardwaregain", fixed(kTxClosedDb, 2), other, true);
        now = readFloat(kPhy, "hardwaregain", other, true);
    } catch (const DeviceError& error) {
        log::error(log::kRig,
                   std::string("TX" + std::to_string(2 - txPort_) + " liess sich nicht zudrehen: ") + error.what());
        return false;
    }
    if (now > kTxClosedDb + 0.01) {
        log::error(log::kRig,
                   "TX" + std::to_string(2 - txPort_) + " liest sich nach dem Zudrehen als " + fixed(now, 2) + " dB");
        return false;
    }
    log::info(log::kRig, "TX" + std::to_string(2 - txPort_) + " auf " + fixed(kTxClosedDb, 2) +
                             " dB gesetzt (gesendet wird ueber TX" + std::to_string(txPort_ + 1) + ")");
    return true;
}

void Backend::switchTxPort(int port) {
    if (port != 0) {
        throw DeviceError("TX2 gibt es an " + describe() + " nicht");
    }
}

void Backend::switchRxPort(int port) {
    if (port != 0) {
        throw DeviceError("RX2 gibt es an " + describe() + " nicht");
    }
}

double Backend::txHardwaregainDb() {
    return readFloat(kPhy, "hardwaregain", txGainChannel(), true);
}

void Backend::setTxHardwaregainDb(double db) {
    writeAttr(kPhy, "hardwaregain", fixed(db, 2), txGainChannel(), true);
}

double Backend::rfTemperatureC() {
    return readFloat(kPhy, "input", "temp0") / 1000.0;
}

double Backend::fpgaTemperatureC() {
    const double raw = readFloat(kXadc, "raw", "temp0");
    const double offset = readFloat(kXadc, "offset", "temp0");
    const double scale = readFloat(kXadc, "scale", "temp0");
    return (raw + offset) * scale / 1000.0;
}

std::optional<bool> Backend::externalReference() {
    try {
        std::string raw = readDebugAttr(kPhy, "adi,xo-disable-use-ext-refclk-enable");
        while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.back()))) {
            raw.pop_back();
        }
        return raw == "1";
    } catch (const DeviceError&) {
        return std::nullopt;
    }
}

int Backend::readRegister(int address, const std::string& device) {
    char hex[32];
    std::snprintf(hex, sizeof hex, "0x%x", address);
    std::string raw;
    {
        std::lock_guard lock(registerMutex_);
        writeDebugAttr(device, "direct_reg_access", hex);
        raw = readDebugAttr(device, "direct_reg_access");
    }
    try {
        return static_cast<int>(std::stol(raw, nullptr, 0));
    } catch (const std::exception&) {
        throw DeviceError("Register " + std::string(hex) + " nicht lesbar: '" + raw + "'");
    }
}

std::int64_t blockSamplesFor(double rateHz, double seconds) {
    const double wanted = std::max(rateHz, 1.0) * seconds;
    const auto power = std::int64_t(1) << static_cast<int>(std::lround(std::log2(std::max(wanted, 1.0))));
    return std::min<std::int64_t>(std::max<std::int64_t>(power, 4096), 65536);
}

} // namespace styxmtr::device
