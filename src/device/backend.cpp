#include "core/numtext.h"
#include "device/backend.h"

#include <algorithm>
#include <cmath>
#include <complex>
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
    if (!isPluto()) {
        return; // the FIR belongs to the AD9361
    }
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

namespace {
// DDS tones of the TX core: altvoltage0..3 belong to TX1 (I F1, I F2, Q F1,
// Q F2), altvoltage4..7 to TX2.
std::string ddsTone(int index) {
    return "altvoltage" + std::to_string(index);
}

std::string slotName(int port) {
    return "TX" + std::to_string(port + 1);
}
} // namespace

LoopbackBlock lookAtLoopback(const Samples& block) {
    LoopbackBlock look;
    double power = 0.0;
    std::complex<double> lag1{0.0, 0.0};
    for (std::size_t n = 0; n < block.size(); ++n) {
        const std::complex<double> v(block[n].real(), block[n].imag());
        power += std::norm(v);
        if (n > 0) {
            const std::complex<double> before(block[n - 1].real(), block[n - 1].imag());
            lag1 += v * std::conj(before);
        }
    }
    look.dbfs = 10.0 * std::log10((block.empty() ? 0.0 : power / double(block.size())) + 1e-30);
    // A pure tone turns by the same angle from sample to sample: |lag1| is then
    // almost the whole power, and the angle is 2*pi/8 for a tone at rate/8.
    // Noise, a transponder or a DC offset fail one of the two.
    look.coherence = power > 0.0 ? std::abs(lag1) / power : 0.0;
    look.turnDeg = std::abs(std::arg(lag1)) * 180.0 / 3.14159265358979323846;
    look.isTone = look.dbfs > -30.0 && look.coherence > kToneCoherence &&
                  std::abs(look.turnDeg - 45.0) < kToneTurnToleranceDeg;
    return look;
}

TxSlotCheck Backend::checkTxSlot(double rateHz) {
    TxSlotCheck result;
    if (!hasTx2()) {
        return result;
    }
    const std::string tx = slotName(txPort_);
    const std::string other = slotName(1 - txPort_);
    const int toneI = 4 * txPort_;
    const int toneQ = toneI + 2;
    // What is changed, as it was; restored whatever happens.
    std::optional<double> gainBefore;
    std::optional<bool> loDownBefore;
    std::vector<std::pair<std::string, std::string>> ddsBefore; // attribute|channel -> value
    auto remember = [&](const std::string& attr, const std::string& channel) {
        ddsBefore.emplace_back(attr + "|" + channel, readAttr(kTxDev, attr, channel, true));
    };
    try {
        gainBefore = txHardwaregainDb();
        loDownBefore = txLoPowerdown();
        for (int i = 0; i < 8; ++i) {
            remember("scale", ddsTone(i));
        }
        for (int i : {toneI, toneQ}) {
            remember("frequency", ddsTone(i));
            remember("phase", ddsTone(i));
        }
        remember("raw", ddsTone(0));

        // Nothing leaves the antenna: the loopback is digital, before the DAC.
        setTxHardwaregainDb(kTxClosedDb);
        setTxLoPowerdown(true);
        // In the loopback, slot n of TX comes back as slot n of RX. RX reads
        // its own slot: the tone belongs there only if both ports are equal.
        const bool toneExpected = rxPort_ == txPort_;
        const std::string toneHz = std::to_string(std::llround(rateHz / 8.0));
        for (int attempt = 1; attempt <= kTxSlotAttempts; ++attempt) {
            result.attempts = attempt;
            if (attempt > 1) {
                setSampleRateHz(rateHz, false);
            }
            // The DDS counts in steps of the rate: set the tone after every rate write.
            for (int i = 0; i < 8; ++i) {
                writeAttr(kTxDev, "scale", "0", ddsTone(i), true);
            }
            writeAttr(kTxDev, "frequency", toneHz, ddsTone(toneI), true);
            writeAttr(kTxDev, "frequency", toneHz, ddsTone(toneQ), true);
            writeAttr(kTxDev, "phase", "90000", ddsTone(toneI), true);
            writeAttr(kTxDev, "phase", "0", ddsTone(toneQ), true);
            writeAttr(kTxDev, "raw", "1", ddsTone(0), true);
            writeAttr(kTxDev, "scale", "0.5", ddsTone(toneI), true);
            writeAttr(kTxDev, "scale", "0.5", ddsTone(toneQ), true);
            writeDebugAttr(kPhy, "loopback", "1");
            // Blocks queued before the loopback came on still carry the antenna
            // signal: read until two blocks in a row agree, at most kTxSlotBlocks.
            enum class Seen { Tone, Silence, Neither };
            Seen last = Seen::Neither;
            Seen seen = Seen::Neither;
            result.blocks.clear();
            for (int i = 0; i < kTxSlotBlocks; ++i) {
                const Samples block = readRx();
                const LoopbackBlock look = lookAtLoopback(block);
                result.loopbackDbfs = look.dbfs;
                result.blocks += (result.blocks.empty() ? "" : " / ") + fixed(std::max(look.dbfs, -199.0), 0) +
                                 (look.dbfs > -30.0 && !look.isTone ? "*" : "");
                // A strong antenna signal is no test tone: the tone also has to sit at rate/8.
                const Seen now = look.isTone          ? Seen::Tone
                                 : look.dbfs < -80.0 ? Seen::Silence
                                                     : Seen::Neither;
                if (now != Seen::Neither && now == last) {
                    seen = now;
                    break;
                }
                last = now;
            }
            writeDebugAttr(kPhy, "loopback", "0");
            if (seen == Seen::Neither) {
                // No verdict: write the rate again all the same, it does no harm.
                result.outcome = TxSlotCheck::Outcome::Unclear;
                continue;
            }
            if ((seen == Seen::Tone) == toneExpected) {
                result.outcome = attempt == 1 ? TxSlotCheck::Outcome::Right : TxSlotCheck::Outcome::Repaired;
                break;
            }
            result.outcome = TxSlotCheck::Outcome::StillSwapped;
        }
    } catch (const DeviceError& error) {
        result.outcome = TxSlotCheck::Outcome::Failed;
        result.note = error.what();
    }
    // Put everything back, each step on its own: one refusal does not keep the rest.
    auto attempt = [&](const auto& step) {
        try {
            step();
        } catch (const DeviceError& error) {
            if (result.note.empty()) {
                result.note = std::string("Rückstellung: ") + error.what();
            }
        }
    };
    attempt([&] { writeDebugAttr(kPhy, "loopback", "0"); });
    for (const auto& [where, value] : ddsBefore) {
        const auto bar = where.find('|');
        attempt([&] { writeAttr(kTxDev, where.substr(0, bar), value, where.substr(bar + 1), true); });
    }
    if (loDownBefore) {
        attempt([&] { setTxLoPowerdown(*loDownBefore); });
    }
    if (gainBefore) {
        attempt([&] { setTxHardwaregainDb(*gainBefore); });
    }

    const std::string head = "Kanalprüfung " + tx + " (2r2t): ";
    const std::string back = "Rückschleife " + result.blocks + " dBFS";
    switch (result.outcome) {
    case TxSlotCheck::Outcome::NotNeeded:
        break;
    case TxSlotCheck::Outcome::Right:
        log::info(log::kRig, head + "Die Sendedaten kommen bei " + tx + " an (" + back + ")");
        break;
    case TxSlotCheck::Outcome::Repaired:
        log::warning(log::kRig, head + "Die Sendedaten lagen auf " + other +
                                    " (Schnittstelle zum FPGA vertauscht). Rate neu geschrieben, nach " +
                                    std::to_string(result.attempts) + " Versuchen richtig (" + back + ")");
        break;
    case TxSlotCheck::Outcome::StillSwapped:
        log::error(log::kRig, head + "Die Sendedaten liegen auch nach " + std::to_string(result.attempts) +
                                  " Versuchen auf " + other + ". " + tx +
                                  " bleibt so stumm. Bitte neu verbinden (" + back + ")");
        break;
    case TxSlotCheck::Outcome::Unclear:
        log::error(log::kRig, head + "Die Rückschleife zeigt auch nach " + std::to_string(result.attempts) +
                                  " Versuchen weder den Prüfton noch Stille. " + tx +
                                  " kann stumm sein. Bitte neu verbinden (" + back + ")");
        break;
    case TxSlotCheck::Outcome::Failed:
        log::warning(log::kRig, head + "nicht möglich: " + result.note);
        break;
    }
    if (result.outcome != TxSlotCheck::Outcome::Failed && !result.note.empty()) {
        log::warning(log::kRig, head + result.note);
    }
    return result;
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
