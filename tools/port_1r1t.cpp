// Measure the second antenna connector of a Pluto in 1r1t mode (factory firmware).
//
// The AD936x can route its single data channel to receiver/transmitter 2
// while the firmware stays on 1r1t. Two ways are compared:
//   a  register only: 0x003 (RX) or 0x002 (TX), bit 6 = channel 1, bit 7 = channel 2.
//      Fast, but the driver does not know about it: does hardwaregain on
//      voltage0 still reach the channel in use?
//   b  debug attribute adi,1rx-1tx-mode-use-rx-num / -tx-num plus "initialize".
//      The driver maps voltage0 to the chosen channel itself, but the chip is
//      reset to the driver defaults (LO, rate, FIR, calibration).
//
// Reported per step: the enable register, the gain registers of both
// channels and the level. For RX, put a signal on one connector only.
//
// Never transmits on purpose. The TX LO must be off at the start, both
// transmitters are closed through their attenuation registers, and the TX
// part opens no stream. Way b re-initialises the whole chip: the driver may
// power up the TX LO for a moment. The program switches it off again at once
// and reports what it found; that is why way b needs the extra argument
// "init-ok". Use a dummy load or no antenna on the TX connectors for way b.
// StyXmtr must not be connected to the Pluto.
//
// Usage: styxmtr-port-1r1t <uri> <rx|tx> <a|b> [init-ok] [rate_hz] [lo_hz] [gain_db] [seconds] [switches]
//   Default: 768000 S/s, LO 739.75 MHz (QO-100 IF), gain 40 dB manual, 5 s per step, 10 switches.
#include "device/iio_backend.h"

#include <algorithm>
#include <chrono>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace styxmtr;
using Clock = std::chrono::steady_clock;

namespace {

// AD9361 registers (data sheet / register map UG-671).
constexpr int kTxEnable = 0x002; // bit 6 TX1, bit 7 TX2
constexpr int kRxEnable = 0x003; // bit 6 RX1, bit 7 RX2
constexpr int kChannel1 = 0x40;
constexpr int kChannel2 = 0x80;
constexpr int kTx1Atten0 = 0x073; // attenuation in 0.25 dB, 9 bits over two registers
constexpr int kTx1Atten1 = 0x074;
constexpr int kTx2Atten0 = 0x075;
constexpr int kTx2Atten1 = 0x076;
constexpr int kRx1ManualGain = 0x109; // gain index in manual gain mode
constexpr int kRx2ManualGain = 0x10C;
constexpr int kRx1Gain = 0x2B0; // gain index in use (read only)
constexpr int kRx2Gain = 0x2B5;
constexpr int kAgcConfig1 = 0x0FA; // bits 0-1 gain mode RX1, bits 2-3 RX2 (0 = manual)
constexpr int kClosedQuarterDb = 359; // 89.75 dB

struct Options {
    std::string uri;
    bool tx = false;
    bool init = false;
    double rate = 768'000.0;
    double lo = 739'750'000.0;
    double gain = 40.0;
    double seconds = 5.0;
    int switches = 10;
};

double msBetween(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}

double levelDbfs(const device::Samples& s) {
    if (s.empty()) {
        return -200.0;
    }
    double sum = 0.0;
    for (const auto& v : s) {
        sum += double(std::norm(v));
    }
    return 10.0 * std::log10(std::max(sum / double(s.size()), 1e-20));
}

double median(std::vector<double> v) {
    if (v.empty()) {
        return 0.0;
    }
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

int reg(device::IioBackend& b, int address) {
    return b.readRegister(address);
}

void writeReg(device::IioBackend& b, int address, int value) {
    char text[32];
    std::snprintf(text, sizeof text, "0x%x 0x%x", address, value & 0xff);
    b.writeDebugAttr(device::kPhy, "direct_reg_access", text);
}

std::string debugAttr(device::IioBackend& b, const std::string& name) {
    try {
        std::string v = b.readDebugAttr(device::kPhy, name);
        while (!v.empty() && (v.back() == '\n' || v.back() == ' ')) {
            v.pop_back();
        }
        return v;
    } catch (const device::DeviceError&) {
        return "?";
    }
}

const char* channels(int enable) {
    switch (enable & (kChannel1 | kChannel2)) {
    case kChannel1:
        return "Kanal 1";
    case kChannel2:
        return "Kanal 2";
    case kChannel1 | kChannel2:
        return "beide";
    default:
        return "keiner";
    }
}

double txAttenDb(device::IioBackend& b, int low, int high) {
    return double(((reg(b, high) & 1) << 8) | reg(b, low)) * 0.25;
}

// Both transmitters closed and the TX LO off; returns whether the LO was running.
bool closeTx(device::IioBackend& b) {
    const bool wasOn = !b.txLoPowerdown();
    b.setTxLoPowerdown(true);
    for (const auto& [low, high] : {std::pair{kTx1Atten0, kTx1Atten1}, std::pair{kTx2Atten0, kTx2Atten1}}) {
        writeReg(b, low, kClosedQuarterDb & 0xff);
        writeReg(b, high, kClosedQuarterDb >> 8);
    }
    return wasOn;
}

bool txQuiet(device::IioBackend& b, const char* step) {
    const bool loOff = b.txLoPowerdown();
    const double a1 = txAttenDb(b, kTx1Atten0, kTx1Atten1);
    const double a2 = txAttenDb(b, kTx2Atten0, kTx2Atten1);
    if (!loOff || a1 < 89.0 || a2 < 89.0) {
        std::fprintf(stderr, "NICHT STILL nach %s: LO %s, TX1 -%.2f dB, TX2 -%.2f dB\n", step, loOff ? "aus" : "AN",
                     a1, a2);
        return false;
    }
    return true;
}

void printState(device::IioBackend& b, const char* label) {
    const int rx = reg(b, kRxEnable);
    const int tx = reg(b, kTxEnable);
    std::printf("  [%s] 0x003=0x%02x (RX %s), 0x002=0x%02x (TX %s), use-rx-num %s, use-tx-num %s\n", label, rx,
                channels(rx), tx, channels(tx), debugAttr(b, "adi,1rx-1tx-mode-use-rx-num").c_str(),
                debugAttr(b, "adi,1rx-1tx-mode-use-tx-num").c_str());
}

std::string rxGainRegs(device::IioBackend& b) {
    char text[160];
    std::snprintf(text, sizeof text, "Index RX1 manuell %d / aktiv %d, RX2 manuell %d / aktiv %d",
                  reg(b, kRx1ManualGain) & 0x7f, reg(b, kRx1Gain) & 0x7f, reg(b, kRx2ManualGain) & 0x7f,
                  reg(b, kRx2Gain) & 0x7f);
    return text;
}

double measureRx(device::IioBackend& b, double seconds) {
    std::vector<double> levels;
    const auto t0 = Clock::now();
    while (msBetween(t0, Clock::now()) < seconds * 1e3) {
        levels.push_back(levelDbfs(b.readRx()));
    }
    return median(levels);
}

void reportRx(device::IioBackend& b, const char* label, double seconds) {
    const double level = measureRx(b, seconds);
    const int rx = reg(b, kRxEnable);
    std::printf("%-28s Pegel %6.1f dBFS, 0x003 %s, %s\n", label, level, channels(rx), rxGainRegs(b).c_str());
}

// Does hardwaregain on voltage0 still reach the receiver in use?
void rxGainSweep(device::IioBackend& b, const Options& o) {
    std::printf("Verstaerkung an voltage0 (je %.0f s):\n", std::min(o.seconds, 2.0));
    for (const double g : {o.gain, o.gain - 10.0, o.gain - 20.0}) {
        b.writeAttr(device::kPhy, "hardwaregain", device::fixed(g, 2), "voltage0", false);
        char label[40];
        std::snprintf(label, sizeof label, "  %.0f dB", g);
        reportRx(b, label, std::min(o.seconds, 2.0));
    }
    b.writeAttr(device::kPhy, "hardwaregain", device::fixed(o.gain, 2), "voltage0", false);
}

device::StreamPlan rxPlan(const Options& o) {
    device::StreamPlan plan;
    plan.sampleRateHz = o.rate;
    plan.loHz = o.lo;
    plan.bandwidthHz = std::min(o.rate * 0.9, 20e6);
    plan.bufferSamples = 16'384;
    plan.gainMode = "manual";
    plan.gainDb = o.gain;
    plan.rxPort = 0;
    return plan;
}

// Way b: the driver gets the channel numbers and initialises the chip anew.
// Returns the duration of "initialize" in ms.
double reinitialise(device::IioBackend& b, int rxNum, int txNum) {
    b.writeDebugAttr(device::kPhy, "adi,1rx-1tx-mode-use-rx-num", std::to_string(rxNum));
    b.writeDebugAttr(device::kPhy, "adi,1rx-1tx-mode-use-tx-num", std::to_string(txNum));
    const auto t0 = Clock::now();
    b.writeDebugAttr(device::kPhy, "initialize", "1");
    const auto t1 = Clock::now();
    const bool loWasOn = closeTx(b);
    const auto t2 = Clock::now();
    std::printf("  initialize (RX%d, TX%d): %.0f ms; TX-LO danach %s, nach %.1f ms wieder zu\n", rxNum, txNum,
                msBetween(t0, t1), loWasOn ? "LIEF" : "aus", msBetween(t1, t2));
    return msBetween(t0, t1);
}

int runRxA(device::IioBackend& b, const Options& o) {
    const device::StreamPlan plan = rxPlan(o);
    const double blockMs = plan.secondsPerBuffer() * 1e3;
    b.startRx(plan);
    const int original = reg(b, kRxEnable);
    reportRx(b, "RX1 (Ausgang):", o.seconds);
    writeReg(b, kRxEnable, (original & ~kChannel1) | kChannel2);
    reportRx(b, "RX2 per Register:", o.seconds);
    rxGainSweep(b, o);
    // The driver does not reach RX2 here: set its gain index directly.
    const int agc = reg(b, kAgcConfig1);
    const int rx2Index = reg(b, kRx2ManualGain) & 0x7f;
    std::printf("Verstaerkung von RX2 direkt im Register 0x10C (0x0FA=0x%02x, RX2 %s):\n", agc,
                (agc & 0x0c) == 0 ? "manuell" : "AGC");
    // RX2 to manual gain (bits 2-3 = 0), as the driver would for voltage1.
    writeReg(b, kAgcConfig1, agc & ~0x0c);
    for (const int index : {rx2Index, rx2Index - 10, rx2Index - 20}) {
        writeReg(b, kRx2ManualGain, (reg(b, kRx2ManualGain) & 0x80) | std::max(index, 0));
        char label[40];
        std::snprintf(label, sizeof label, "  Index %d", index);
        reportRx(b, label, std::min(o.seconds, 2.0));
    }
    writeReg(b, kRx2ManualGain, (reg(b, kRx2ManualGain) & 0x80) | rx2Index);
    writeReg(b, kAgcConfig1, agc);

    std::printf("Haelt die Wahl? (0x003 nach dem Schreiben)\n");
    b.setSampleRateHz(o.rate, false);
    std::printf("  nach sampling_frequency: %s\n", channels(reg(b, kRxEnable)));
    b.writeAttr(device::kPhy, "rf_bandwidth", std::to_string(static_cast<long long>(plan.bandwidthHz)), "voltage0",
                false);
    std::printf("  nach rf_bandwidth:       %s\n", channels(reg(b, kRxEnable)));
    b.setLoHz(o.lo + 1'000.0, false);
    b.setLoHz(o.lo, false);
    std::printf("  nach LO:                 %s\n", channels(reg(b, kRxEnable)));
    b.stopRx();
    b.startRx(plan);
    std::printf("  nach stopRx/startRx:     %s\n", channels(reg(b, kRxEnable)));

    std::printf("%d Wechsel per Register im laufenden Strom:\n", o.switches);
    std::vector<double> gaps;
    std::vector<double> levels[2];
    int port = (reg(b, kRxEnable) & kChannel2) != 0 ? 1 : 0;
    b.readRx();
    for (int i = 0; i < o.switches; ++i) {
        b.readRx();
        const auto last = Clock::now();
        port = 1 - port;
        writeReg(b, kRxEnable, (original & ~(kChannel1 | kChannel2)) | (port == 0 ? kChannel1 : kChannel2));
        const auto written = Clock::now();
        // The block in flight still holds old samples; the second one is new.
        b.readRx();
        const double level = levelDbfs(b.readRx());
        levels[port].push_back(level);
        gaps.push_back(msBetween(last, written));
        std::printf("  %2d -> RX%d: Schreiben %.1f ms, Pegel %.1f dBFS\n", i + 1, port + 1, gaps.back(), level);
    }
    const device::StreamStats st = b.rxStats();
    writeReg(b, kRxEnable, original);
    b.stopRx();
    std::printf("Registerschreiben Median %.1f ms (Block %.1f ms); Pegel RX1 %.1f, RX2 %.1f dBFS; "
                "%lld Bloecke, %lld spaet, %zu Fehler\n",
                median(gaps), blockMs, median(levels[0]), median(levels[1]), (long long)st.buffers,
                (long long)st.lateBuffers, st.errors.size());
    return 0;
}

int runRxB(device::IioBackend& b, const Options& o) {
    const device::StreamPlan plan = rxPlan(o);
    b.startRx(plan);
    reportRx(b, "RX1 (Ausgang):", o.seconds);
    b.stopRx();
    std::vector<double> switchMs;
    for (int cycle = 0; cycle < 2; ++cycle) {
        for (const int num : {2, 1}) {
            const auto t0 = Clock::now();
            reinitialise(b, num, 1);
            b.startRx(plan);
            b.readRx();
            switchMs.push_back(msBetween(t0, Clock::now()));
            printState(b, num == 2 ? "nach use-rx-num 2" : "nach use-rx-num 1");
            reportRx(b, num == 2 ? "RX2 per initialize:" : "RX1 per initialize:", o.seconds);
            if (cycle == 0 && num == 2) {
                rxGainSweep(b, o);
            }
            b.stopRx();
        }
    }
    std::printf("Wechsel mit initialize bis zum ersten Block: Median %.0f ms, Max %.0f ms\n", median(switchMs),
                *std::max_element(switchMs.begin(), switchMs.end()));
    std::printf("Hinweis: Der Pluto steht jetzt auf den Vorgaben des Treibers (FIR, Rate). Vor dem naechsten "
                "StyXmtr-Start am besten neu starten.\n");
    return 0;
}

// Which transmitter does hardwaregain on voltage0 reach? Read from the
// attenuation registers; the LO stays off, no stream.
bool txGainCheck(device::IioBackend& b) {
    for (const double g : {-80.0, device::kTxClosedDb}) {
        b.writeAttr(device::kPhy, "hardwaregain", device::fixed(g, 2), "voltage0", true);
        std::printf("  voltage0 auf %.2f dB: TX1 -%.2f dB, TX2 -%.2f dB, LO %s\n", g,
                    txAttenDb(b, kTx1Atten0, kTx1Atten1), txAttenDb(b, kTx2Atten0, kTx2Atten1),
                    b.txLoPowerdown() ? "aus" : "AN");
        if (!b.txLoPowerdown()) {
            closeTx(b);
            return false;
        }
    }
    return true;
}

int runTx(device::IioBackend& b, const Options& o, bool wayB) {
    closeTx(b);
    if (!txQuiet(b, "dem Zudrehen")) {
        return 3;
    }
    const int original = reg(b, kTxEnable);
    std::printf("TX1 (Ausgang):\n");
    if (!txGainCheck(b) || !txQuiet(b, "dem Test an TX1")) {
        return 3;
    }
    if (wayB) {
        reinitialise(b, 1, 2);
        printState(b, "nach use-tx-num 2");
    } else {
        writeReg(b, kTxEnable, (original & ~kChannel1) | kChannel2);
        printState(b, "nach Register");
    }
    if (!txQuiet(b, "dem Umschalten")) {
        return 3;
    }
    std::printf("TX2:\n");
    if (!txGainCheck(b) || !txQuiet(b, "dem Test an TX2")) {
        return 3;
    }
    if (!wayB) {
        std::printf("Haelt die Wahl? (0x002)\n");
        const double rate = b.sampleRateHz(true);
        b.setSampleRateHz(rate, true);
        std::printf("  nach sampling_frequency: %s\n", channels(reg(b, kTxEnable)));
        b.writeAttr(device::kPhy, "rf_bandwidth", std::to_string(static_cast<long long>(o.rate)), "voltage0", true);
        std::printf("  nach rf_bandwidth:       %s\n", channels(reg(b, kTxEnable)));
        writeReg(b, kTxEnable, original);
    } else {
        reinitialise(b, 1, 1);
    }
    printState(b, "zurueck");
    return txQuiet(b, "dem Zurueckstellen") ? 0 : 3;
}

} // namespace

int main(int argc, char** argv) {
    std::setlocale(LC_NUMERIC, "C");
    if (argc < 4) {
        std::fprintf(stderr,
                     "Aufruf: %s <uri> <rx|tx> <a|b> [init-ok] [rate_hz] [lo_hz] [gain_db] [sekunden] [wechsel]\n",
                     argv[0]);
        return 2;
    }
    Options o;
    o.uri = argv[1];
    const std::string part = argv[2];
    const std::string way = argv[3];
    int next = 4;
    if (argc > next && std::string(argv[next]) == "init-ok") {
        o.init = true;
        ++next;
    }
    if (argc > next) o.rate = std::atof(argv[next++]);
    if (argc > next) o.lo = std::atof(argv[next++]);
    if (argc > next) o.gain = std::atof(argv[next++]);
    if (argc > next) o.seconds = std::atof(argv[next++]);
    if (argc > next) o.switches = std::atoi(argv[next++]);
    if ((part != "rx" && part != "tx") || (way != "a" && way != "b")) {
        std::fprintf(stderr, "Teil rx oder tx, Weg a oder b\n");
        return 2;
    }
    o.tx = part == "tx";
    if (way == "b" && !o.init) {
        std::fprintf(stderr, "Weg b initialisiert den ganzen Chip neu, der TX-LO kann dabei kurz anlaufen. "
                             "Kunstlast oder keine Antenne an den TX-Buchsen, dann mit init-ok aufrufen.\n");
        return 2;
    }
    try {
        auto backend = device::IioBackend::open(o.uri);
        device::IioBackend& b = *backend;
        for (const auto& [key, value] : b.contextAttrs()) {
            if (key == "hw_model" || key == "fw_version" || key == "hw_model_variant" || key == "ad9361-phy,model") {
                std::printf("%s = %s\n", key.c_str(), value.c_str());
            }
        }
        if (b.hasRx2() || b.hasTx2()) {
            std::printf("Firmware steht auf 2r2t: dieser Test gilt fuer 1r1t (fw_setenv mode 1r1t, dann Neustart).\n");
            return 4;
        }
        if (!b.txLoPowerdown()) {
            std::fprintf(stderr, "TX-LO laeuft - Abbruch. StyXmtr beenden, dann erneut.\n");
            return 3;
        }
        std::printf("Teil %s, Weg %s, Rate %.0f S/s, LO %.3f MHz, Verstaerkung %.1f dB\n", part.c_str(), way.c_str(),
                    o.rate, o.lo / 1e6, o.gain);
        printState(b, "Ausgang");
        const int rc = o.tx ? runTx(b, o, way == "b") : (way == "a" ? runRxA(b, o) : runRxB(b, o));
        closeTx(b);
        b.close();
        return rc;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fehler: %s\n", e.what());
        return 1;
    }
}
