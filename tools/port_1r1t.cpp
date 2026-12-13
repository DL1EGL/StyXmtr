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
//
// Safeguards (after 09.12.2026: a run while StyXmtr was connected left the
// GPO register 0x027 at 0x67, and QTOC no longer got through until the Pluto
// was unplugged):
//   - The program refuses to start while another StyXmtr program runs on this
//     computer or this computer holds a connection to port 30431 (iiod).
//     Connections from other computers cannot be seen from here.
//   - At the start it reads every register it will touch, plus 0x027, the
//     receive gain of voltage0, the TX LO and the two debug attributes. At the
//     end it writes them back: after a normal run, after an error and after
//     Ctrl+C or closing the console window.
//   - It then reads everything again and reports whether 0x027 and the TX
//     attenuation are as they were at the start (exit code 5 if not).
//
// Usage: styxmtr-port-1r1t <uri> <rx|tx> <a|b> [init-ok] [rate_hz] [lo_hz] [gain_db] [seconds] [switches]
//   Default: 768000 S/s, LO 739.75 MHz (QO-100 IF), gain 40 dB manual, 5 s per step, 10 switches.
#include "device/iio_backend.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <tlhelp32.h>
#else
#include <csignal>
#include <unistd.h>
#endif

using namespace styxmtr;
using Clock = std::chrono::steady_clock;

namespace {

// -- Stop on Ctrl+C -----------------------------------------------------------
// The handler only raises a flag; the measurement checks it between blocks and
// leaves through an exception, so the registers are put back from the main
// thread and never while a stream is still running on the context.
std::atomic<bool> gStop{false};
std::atomic<bool> gRestored{false};

struct Interrupted : std::runtime_error {
    Interrupted() : std::runtime_error("abgebrochen (Strg+C oder Fenster geschlossen)") {}
};

void checkStop() {
    if (gStop.load()) {
        throw Interrupted();
    }
}

#if defined(_WIN32)
BOOL WINAPI onConsoleEvent(DWORD event) {
    gStop.store(true);
    if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT) {
        return TRUE;
    }
    // Closing the window: Windows ends the process once this handler returns
    // (at the latest after about 5 s). Wait for the restore until then.
    const auto t0 = Clock::now();
    while (!gRestored.load() && Clock::now() - t0 < std::chrono::milliseconds(4500)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return TRUE;
}

void installStopHandler() {
    SetConsoleCtrlHandler(onConsoleEvent, TRUE);
}
#else
void onSignal(int) {
    gStop.store(true);
}

void installStopHandler() {
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    std::signal(SIGHUP, onSignal);
}
#endif

// -- Nobody else on the Pluto -------------------------------------------------
constexpr unsigned kIiodPort = 30431;

std::string lower(std::string s) {
    for (char& c : s) {
        c = char(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

// Any StyXmtr program except this one: the application, the service and the
// other measuring tools all open the Pluto.
bool isStyxmtrName(const std::string& name) {
    const std::string n = lower(name);
    return n.rfind("styxmtr", 0) == 0 && n.rfind("styxmtr-port-1r1t", 0) != 0;
}

#if defined(_WIN32)
std::string processName(DWORD pid) {
    std::string result = "?";
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return result;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof entry;
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) {
        if (entry.th32ProcessID == pid) {
            char text[MAX_PATH * 3] = {};
            WideCharToMultiByte(CP_UTF8, 0, entry.szExeFile, -1, text, int(sizeof text), nullptr, nullptr);
            result = text;
            break;
        }
    }
    CloseHandle(snapshot);
    return result;
}

void findProcesses(std::vector<std::string>& found) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        found.push_back("Prozessliste nicht lesbar");
        return;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof entry;
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) {
        char text[MAX_PATH * 3] = {};
        WideCharToMultiByte(CP_UTF8, 0, entry.szExeFile, -1, text, int(sizeof text), nullptr, nullptr);
        if (isStyxmtrName(text)) {
            found.push_back(std::string("laufendes Programm ") + text + " (PID " +
                            std::to_string(entry.th32ProcessID) + ")");
        }
    }
    CloseHandle(snapshot);
}

bool openState(DWORD state) {
    return state == MIB_TCP_STATE_ESTAB || state == MIB_TCP_STATE_SYN_SENT;
}

void findConnections(std::vector<std::string>& found) {
    ULONG size = 0;
    GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
    std::vector<unsigned char> buffer(size + 4096);
    size = ULONG(buffer.size());
    if (GetExtendedTcpTable(buffer.data(), &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0) != NO_ERROR) {
        found.push_back("TCP-Tabelle (IPv4) nicht lesbar");
    } else {
        const auto* table = reinterpret_cast<const MIB_TCPTABLE_OWNER_PID*>(buffer.data());
        for (DWORD i = 0; i < table->dwNumEntries; ++i) {
            const MIB_TCPROW_OWNER_PID& row = table->table[i];
            if (ntohs(u_short(row.dwRemotePort)) == kIiodPort && openState(row.dwState)) {
                char address[INET_ADDRSTRLEN] = {};
                in_addr remote{};
                remote.s_addr = row.dwRemoteAddr;
                inet_ntop(AF_INET, &remote, address, sizeof address);
                found.push_back(std::string("Verbindung zu ") + address + ":" + std::to_string(kIiodPort) +
                                " von " + processName(row.dwOwningPid) + " (PID " +
                                std::to_string(row.dwOwningPid) + ")");
            }
        }
    }
    size = 0;
    GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_ALL, 0);
    buffer.assign(size + 4096, 0);
    size = ULONG(buffer.size());
    if (GetExtendedTcpTable(buffer.data(), &size, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_ALL, 0) != NO_ERROR) {
        return; // no IPv6 stack: nothing to find there
    }
    const auto* table6 = reinterpret_cast<const MIB_TCP6TABLE_OWNER_PID*>(buffer.data());
    for (DWORD i = 0; i < table6->dwNumEntries; ++i) {
        const MIB_TCP6ROW_OWNER_PID& row = table6->table[i];
        if (ntohs(u_short(row.dwRemotePort)) == kIiodPort && openState(row.dwState)) {
            found.push_back("IPv6-Verbindung zu Port " + std::to_string(kIiodPort) + " von " +
                            processName(row.dwOwningPid) + " (PID " + std::to_string(row.dwOwningPid) + ")");
        }
    }
}
#else
std::string runCommand(const char* command, bool& ok) {
    std::string out;
    FILE* pipe = popen(command, "r");
    ok = pipe != nullptr;
    if (!pipe) {
        return out;
    }
    char line[512];
    while (std::fgets(line, sizeof line, pipe)) {
        out += line;
    }
    pclose(pipe);
    return out;
}

void findProcesses(std::vector<std::string>& found) {
    bool ok = false;
    std::istringstream lines(runCommand("ps -axo pid=,comm=", ok));
    if (!ok) {
        found.push_back("Prozessliste nicht lesbar");
        return;
    }
    std::string line;
    while (std::getline(lines, line)) {
        std::istringstream fields(line);
        long pid = 0;
        std::string command;
        fields >> pid;
        std::getline(fields >> std::ws, command);
        const std::string base = command.substr(command.find_last_of('/') + 1);
        if (pid != long(getpid()) && isStyxmtrName(base)) {
            found.push_back("laufendes Programm " + base + " (PID " + std::to_string(pid) + ")");
        }
    }
}

void findConnections(std::vector<std::string>& found) {
#if defined(__linux__)
    // Remote address column "ADDR:PORT" in hex, state 01 = established, 02 = SYN sent.
    char port[8];
    std::snprintf(port, sizeof port, ":%04X", kIiodPort);
    for (const char* path : {"/proc/net/tcp", "/proc/net/tcp6"}) {
        std::ifstream file(path);
        std::string line;
        std::getline(file, line); // header
        while (std::getline(file, line)) {
            std::istringstream fields(line);
            std::string slot, local, remote, state;
            fields >> slot >> local >> remote >> state;
            if (remote.size() > 5 && remote.compare(remote.size() - 5, 5, port) == 0 &&
                (state == "01" || state == "02")) {
                found.push_back(std::string("Verbindung zu Port ") + std::to_string(kIiodPort) + " (" + path + ")");
            }
        }
    }
#else
    bool ok = false;
    const std::string out = runCommand("lsof -nP -iTCP:30431 -sTCP:ESTABLISHED 2>/dev/null", ok);
    if (!ok) {
        found.push_back("lsof nicht ausfuehrbar, Verbindungen nicht pruefbar");
        return;
    }
    std::istringstream lines(out);
    std::string line;
    std::getline(lines, line); // header
    while (std::getline(lines, line)) {
        found.push_back("Verbindung: " + line);
    }
#endif
}
#endif

// Empty when nothing on this computer uses the Pluto.
std::vector<std::string> otherUsers() {
    std::vector<std::string> found;
    findProcesses(found);
    findConnections(found);
    return found;
}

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

// -- Snapshot and restore -----------------------------------------------------
constexpr int kGpo = 0x027; // GPO outputs; found at 0x67 instead of 0x00 after the run of 09.12.

// Every register the program writes, plus 0x027. In the order they are written
// back: gain first, then attenuation, then the channel enables, 0x027 last.
// 0x109 (RX1 gain) is not among them: it follows hardwaregain of voltage0,
// which is restored through the driver.
constexpr int kSavedRegisters[] = {kAgcConfig1, kRx2ManualGain, kTx1Atten0, kTx1Atten1, kTx2Atten0,
                                   kTx2Atten1,  kTxEnable,      kRxEnable,  kGpo};

struct Snapshot {
    std::vector<std::pair<int, int>> registers;
    bool txLoPowerdown = true;
    std::string rxGainMode;
    std::string rxGain;
    std::string useRxNum;
    std::string useTxNum;
};

std::string trimmed(std::string v) {
    while (!v.empty() && (v.back() == '\n' || v.back() == ' ')) {
        v.pop_back();
    }
    return v;
}

Snapshot takeSnapshot(device::IioBackend& b) {
    Snapshot s;
    for (const int address : kSavedRegisters) {
        s.registers.emplace_back(address, reg(b, address));
    }
    s.txLoPowerdown = b.txLoPowerdown();
    s.rxGainMode = trimmed(b.readAttr(device::kPhy, "gain_control_mode", "voltage0", false));
    s.rxGain = trimmed(b.readAttr(device::kPhy, "hardwaregain", "voltage0", false));
    s.useRxNum = debugAttr(b, "adi,1rx-1tx-mode-use-rx-num");
    s.useTxNum = debugAttr(b, "adi,1rx-1tx-mode-use-tx-num");
    std::printf("Gesichert:");
    for (const auto& [address, value] : s.registers) {
        std::printf(" 0x%03x=0x%02x", address, value);
    }
    std::printf("\n  TX-LO %s, RX voltage0 %s %s, use-rx-num %s, use-tx-num %s\n", s.txLoPowerdown ? "aus" : "AN",
                s.rxGainMode.c_str(), s.rxGain.c_str(), s.useRxNum.c_str(), s.useTxNum.c_str());
    return s;
}

// hardwaregain answers "40.000000 dB"; only the number goes back.
std::string gainNumber(const std::string& text) {
    const auto end = text.find(' ');
    return end == std::string::npos ? text : text.substr(0, end);
}

// Writes the snapshot back and reads it again. Returns false if a value
// differs afterwards; then only unplugging the Pluto helps reliably.
bool restoreSnapshot(device::IioBackend& b, const Snapshot& s) {
    std::printf("Stelle den Ausgangszustand wieder her ...\n");
    // Safety first: TX LO off, both transmitters closed, whatever happened before.
    closeTx(b);
    // The debug attributes only take effect with "initialize", which is not
    // repeated here; they are put back so that a later initialize does no harm.
    if (s.useRxNum != "?") {
        b.writeDebugAttr(device::kPhy, "adi,1rx-1tx-mode-use-rx-num", s.useRxNum);
    }
    if (s.useTxNum != "?") {
        b.writeDebugAttr(device::kPhy, "adi,1rx-1tx-mode-use-tx-num", s.useTxNum);
    }
    if (!s.rxGainMode.empty()) {
        b.writeAttr(device::kPhy, "gain_control_mode", s.rxGainMode, "voltage0", false);
    }
    if (s.rxGainMode == "manual" && !s.rxGain.empty()) {
        b.writeAttr(device::kPhy, "hardwaregain", gainNumber(s.rxGain), "voltage0", false);
    }
    for (const auto& [address, value] : s.registers) {
        writeReg(b, address, value);
    }
    b.setTxLoPowerdown(s.txLoPowerdown);

    bool same = true;
    for (const auto& [address, value] : s.registers) {
        const int now = reg(b, address);
        if (now != value) {
            std::fprintf(stderr, "  ABWEICHUNG 0x%03x: Anfang 0x%02x, jetzt 0x%02x\n", address, value, now);
            same = false;
        }
    }
    if (b.txLoPowerdown() != s.txLoPowerdown) {
        std::fprintf(stderr, "  ABWEICHUNG TX-LO: Anfang %s, jetzt %s\n", s.txLoPowerdown ? "aus" : "AN",
                     b.txLoPowerdown() ? "aus" : "AN");
        same = false;
    }
    const auto at = [&](int address) {
        for (const auto& [a, v] : s.registers) {
            if (a == address) {
                return v;
            }
        }
        return -1;
    };
    const double atten1 = double(((at(kTx1Atten1) & 1) << 8) | at(kTx1Atten0)) * 0.25;
    const double atten2 = double(((at(kTx2Atten1) & 1) << 8) | at(kTx2Atten0)) * 0.25;
    std::printf("Ende: 0x027 Anfang 0x%02x, jetzt 0x%02x; TX1 Anfang -%.2f dB, jetzt -%.2f dB; "
                "TX2 Anfang -%.2f dB, jetzt -%.2f dB; TX-LO %s\n",
                at(kGpo), reg(b, kGpo), atten1, txAttenDb(b, kTx1Atten0, kTx1Atten1), atten2,
                txAttenDb(b, kTx2Atten0, kTx2Atten1), b.txLoPowerdown() ? "aus" : "AN");
    std::printf(same ? "Alles wie am Anfang.\n"
                     : "NICHT wie am Anfang: Pluto vom Strom trennen, bevor StyXmtr wieder verbindet.\n");
    return same;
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
        checkStop();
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
        checkStop();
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
    // initialize drops the FIR (0x003 went from 0x6f to 0x5c on 12.12.), but the
    // backend still remembers loading it and would not load it again: then
    // 768 kS/s is refused with EINVAL. Forget it, so startRx loads it anew.
    b.ownFir.reset();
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
        checkStop();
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
        checkStop();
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
            checkStop();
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
        checkStop();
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
    installStopHandler();
    const std::vector<std::string> others = otherUsers();
    if (!others.empty()) {
        std::fprintf(stderr, "Abbruch, auf diesem Rechner greift noch etwas auf den Pluto zu:\n");
        for (const auto& line : others) {
            std::fprintf(stderr, "  %s\n", line.c_str());
        }
        std::fprintf(stderr, "StyXmtr und alle anderen Programme am Pluto beenden, dann erneut.\n");
        gRestored.store(true);
        return 6;
    }
    std::printf("Kein anderes StyXmtr-Programm, keine Verbindung zu Port %u auf diesem Rechner. "
                "Andere Rechner sieht diese Pruefung nicht.\n",
                kIiodPort);
    std::unique_ptr<device::IioBackend> backend;
    try {
        backend = device::IioBackend::open(o.uri);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fehler beim Verbinden: %s\n", e.what());
        gRestored.store(true);
        return 1;
    }
    device::IioBackend& b = *backend;
    Snapshot snapshot;
    bool haveSnapshot = false;
    int rc = 0;
    try {
        for (const auto& [key, value] : b.contextAttrs()) {
            if (key == "hw_model" || key == "fw_version" || key == "hw_model_variant" || key == "ad9361-phy,model") {
                std::printf("%s = %s\n", key.c_str(), value.c_str());
            }
        }
        if (b.hasRx2() || b.hasTx2()) {
            std::printf("Firmware steht auf 2r2t: dieser Test gilt fuer 1r1t (fw_setenv mode 1r1t, dann Neustart).\n");
            b.close();
            gRestored.store(true);
            return 4;
        }
        if (!b.txLoPowerdown()) {
            // After power-on the TX LO runs with both transmitters at the
            // firmware's start value of about -89 dB (lab notes): that is no
            // transmission, the LO goes off and stays off. With one
            // transmitter open somebody else may be sending: stop.
            const double a1 = txAttenDb(b, kTx1Atten0, kTx1Atten1);
            const double a2 = txAttenDb(b, kTx2Atten0, kTx2Atten1);
            if (a1 < 89.0 || a2 < 89.0) {
                std::fprintf(stderr,
                             "TX-LO laeuft und ein Sender ist offen (TX1 -%.2f dB, TX2 -%.2f dB) - Abbruch. "
                             "StyXmtr beenden, auch auf anderen Rechnern, dann erneut.\n",
                             a1, a2);
                b.close();
                gRestored.store(true);
                return 3;
            }
            b.setTxLoPowerdown(true);
            std::printf("TX-LO lief, beide Sender zu (TX1 -%.2f dB, TX2 -%.2f dB): Zustand nach dem Einschalten. "
                        "LO jetzt aus, er bleibt auch am Ende aus.\n",
                        a1, a2);
        }
        snapshot = takeSnapshot(b);
        haveSnapshot = true;
        if (snapshot.registers.back().second != 0x00) {
            std::printf("Hinweis: 0x027 steht schon am Anfang auf 0x%02x statt 0x00. Der Pluto war wohl seit dem "
                        "letzten Lauf nicht stromlos.\n",
                        snapshot.registers.back().second);
        }
        checkStop();
        std::printf("Teil %s, Weg %s, Rate %.0f S/s, LO %.3f MHz, Verstaerkung %.1f dB\n", part.c_str(), way.c_str(),
                    o.rate, o.lo / 1e6, o.gain);
        printState(b, "Ausgang");
        rc = o.tx ? runTx(b, o, way == "b") : (way == "a" ? runRxA(b, o) : runRxB(b, o));
    } catch (const Interrupted& e) {
        std::fprintf(stderr, "Messung %s.\n", e.what());
        rc = 130;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fehler: %s\n", e.what());
        rc = 1;
    }
    // From here on Ctrl+C no longer interrupts: the restore runs to the end.
    try {
        b.stopRx();
        if (haveSnapshot) {
            if (!restoreSnapshot(b, snapshot)) {
                rc = 5;
            }
        } else {
            closeTx(b);
        }
        b.close();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Zurueckstellen fehlgeschlagen: %s\nPluto vom Strom trennen, bevor StyXmtr wieder "
                             "verbindet.\n",
                     e.what());
        rc = 5;
    }
    gRestored.store(true);
    return rc;
}
