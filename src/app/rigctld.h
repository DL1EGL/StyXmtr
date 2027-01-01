// A rigctld-compatible output: WSJT-X, FreeDV and other programs tune and key
// through StyXmtr - counterpart of LogRunner's cat/rigctld_server.py.
//
// WSJT-X selects "Hamlib NET rigctl" with 127.0.0.1:4532 as its rig and then
// speaks the text protocol of Hamlib's rigctld. Implemented is what Hamlib's
// netrigctl uses: f/F, m/M, t/T, v/V, s/S, i, \chk_vfo, \dump_state, q, plus
// \get_vfo_info, \get_powerstat, \get_lock_mode. The answers follow
// rigctld 4.7.1. Whatever does not work gets a Hamlib error code instead of
// silence.
//
// The controls and buttons of the user interface for control surfaces such as
// the Logitech MX Creative Console - L/l, U/u, J/j, Z/z, N/n, E/e, G,
// \send_voice_mem, \stop_voice_mem, plus the own \rec_voice_mem,
// \load_eq_preset and \dump_controls. Hamlib names with Hamlib's units, own
// names with those of the user interface; the list is in docs/RIGCTLD.md.
//
// Only 127.0.0.1. If the connection drops while it has keyed, the server
// releases the PTT.
#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class QTcpServer;
class QTcpSocket;
class QTimer;

namespace styxmtr::app::rigctld {

inline constexpr std::uint16_t kDefaultPort = 4532;
inline constexpr int kRigOk = 0;
inline constexpr int kRigEinval = -1;
inline constexpr int kRigEio = -6;
inline constexpr int kRigErjcted = -9;
inline constexpr int kRigEnavail = -11;

// What the server can say about the device; mode in Hamlib's notation.
struct Reading {
    bool connected = false;
    std::optional<std::int64_t> freqHz;
    std::optional<std::string> mode;
    std::optional<bool> tx;
    // Where it would transmit, split and XIT included; in the scale of freqHz
    // (on QO-100 the downlink). Nothing: the radio does not say.
    std::optional<std::int64_t> txFreqHz;
};

// How a control or button answers a request.
enum class Outcome {
    Ok,
    Unavailable, // does not exist here (or not right now): RPRT -11
    Rejected,    // exists, but the rig refuses: RPRT -9
};

// What the server needs from the device; an empty string means: it worked.
//
// The controls and buttons of the user interface (for the Logitech MX Creative
// Console and other control surfaces) go through three general entry points
// with internal keys such as "rx/af_gain" or "vfo/rit" - which ones exist is
// listed in controls() in rigctld.cpp. The defaults answer "does not exist
// here", so a stub without them remains a pure WSJT-X output.
class RigPort {
public:
    virtual ~RigPort() = default;
    virtual Reading reading() = 0;
    // The radio is a receiver: whatever only serves transmitting does not exist.
    virtual bool receiveOnly() const { return false; }
    virtual std::string setFrequency(std::int64_t hz) = 0;
    // The same for a turn of the VFO, which may pass over a gap in the receive range.
    virtual std::string turnTo(std::int64_t hz) { return setFrequency(hz); }
    // The last setFrequency was a turn by this step (VFO encoder of MIDI or
    // the console), not a frequency set from outside.
    virtual void tunedByStep(int /*stepHz*/) {}
    virtual std::string setMode(const std::string& hamlibMode) = 0;
    virtual std::string setPtt(bool on) = 0;
    // CW key: edge that happened ageUs microseconds ago.
    virtual std::string cwKey(bool down, std::int64_t ageUs) {
        (void)down;
        (void)ageUs;
        return "Keine CW-Taste an diesem Rig.";
    }
    // The value in the units of the user interface; invalid = does not exist (right now).
    virtual QVariant control(const std::string& key) {
        (void)key;
        return {};
    }
    virtual Outcome setControl(const std::string& key, const QVariant& value) {
        (void)key;
        (void)value;
        return Outcome::Unavailable;
    }
    // A button without a position, e.g. "vfo_swap" or "keyer_play" with "2".
    virtual Outcome act(const std::string& action, const std::string& argument) {
        (void)action;
        (void)argument;
        return Outcome::Unavailable;
    }
};

// A control or switch as it is named in the protocol.
//   Level: L/l (\set_level, \get_level), Func: U/u (\set_func, \get_func).
// Hamlib names (AF, NR, COMP ...) carry Hamlib's units: 0..1 over the range of
// the user interface, VOXDELAY in tenths of a second, AGC as a Hamlib number.
// Own names (FILTER_WIDTH, SCOPE_SPAN ...) carry the units of the user
// interface, selections their keys ("fil2", "s100").
struct Control {
    enum class Kind { Level, Func };
    enum class Type { Number, Bool, Choice };
    enum class Scale {
        Native,     // like the user interface
        Unit,       // Hamlib 0..1 over [low, high]
        Tenths,     // Hamlib tenths of a second
        AgcEnum,    // Hamlib's AGC numbers
        S9Db,       // Hamlib's STRENGTH: dB above S9
    };
    std::string name;
    Kind kind = Kind::Level;
    std::string key;
    Type type = Type::Number;
    Scale scale = Scale::Native;
    double low = 0.0;
    double high = 0.0;
    double step = 1.0;           // 0 = continuous
    std::vector<std::string> choices; // empty for a selection: the rig decides
    bool numericChoice = false;  // the selection goes to the rig as a number
    bool readOnly = false;
    bool hamlib = false;         // a name from Hamlib
};

// All controls and switches in a fixed order.
const std::vector<Control>& controls();
const Control* findControl(Control::Kind kind, const std::string& name);
// G operations: name in the protocol -> button for RigPort::act ("XCHG" -> "vfo_swap").
const std::map<std::string, std::string>& vfoOps();
// Whether a key for RigPort::control ("tx/rf_power") or a button for RigPort::act
// ("keyer_play") only serves transmitting.
bool transmitControl(const std::string& key);
bool transmitAction(const std::string& action);

// Hamlib's names <-> the mode of the Pluto (data modes as a mode of their own,
// like DATA_AS_MODE in LogRunner).
const std::map<std::string, std::pair<std::string, bool>>& hamlibToRig();
std::string hamlibName(const std::string& rigMode);
// The mode the rig gets for a Hamlib name - or nothing.
std::optional<std::string> rigModeFor(const std::string& hamlibMode);
int passbandHz(const std::string& hamlibMode);
// A receiver reports no transmit range and no PTT.
const std::string& dumpState(bool receiveOnly = false);

// A connection: line in, answer out. Remembers whether it has keyed.
class Session {
public:
    explicit Session(RigPort& rig) : rig_(rig) {}
    // The answer to a line; nothing means: end the connection.
    std::optional<std::string> answer(const std::string& line);
    bool keyed() const { return keyed_; }

    // Dead-man timer for control surfaces: with \set_ptt_lease <ms>, whoever has
    // keyed must report with \ptt_alive (or T 1) within that many milliseconds at
    // the latest, otherwise the server releases. 0 = off.
    using Clock = std::chrono::steady_clock;
    bool leaseExpired(Clock::time_point now) const { return keyed_ && leaseMs_ > 0 && now > deadline_; }
    // The server has released: the session no longer counts as keyed.
    void released() { keyed_ = false; }
    static constexpr int kLeaseMinMs = 200;
    static constexpr int kLeaseMaxMs = 10'000;

private:
    std::string getLevel(Control::Kind kind, const std::vector<std::string>& args);
    std::string setLevel(Control::Kind kind, const std::vector<std::string>& args);
    std::string vfoOp(const std::vector<std::string>& args);
    std::string listNames(Control::Kind kind, bool settable) const;

    RigPort& rig_;
    bool keyed_ = false;
    int memoryChannel_ = 1; // E/e: which memory key G TO_VFO recalls
    int leaseMs_ = 0;
    Clock::time_point deadline_{};
};

// The server in the caller's event loop.
class Server : public QObject {
    Q_OBJECT

public:
    explicit Server(RigPort& rig, QObject* parent = nullptr);
    ~Server() override;
    // Listens on 127.0.0.1:port (0 = assigned by the system). False and error() if in use.
    bool start(std::uint16_t port = kDefaultPort);
    void stop();
    bool running() const;
    std::uint16_t port() const { return port_; }
    int clients() const { return int(sessions_.size()); }
    QString error() const { return error_; }
    QVariantMap status() const;

Q_SIGNALS:
    void changed();

private:
    void accept();
    void read(QTcpSocket* socket);
    void gone(QTcpSocket* socket);
    void checkLeases(); // every 100 ms: an expired lease means release

    RigPort& rig_;
    QTcpServer* server_ = nullptr;
    QTimer* leaseTimer_ = nullptr;
    std::uint16_t port_ = kDefaultPort;
    QString error_;
    struct Connection {
        std::unique_ptr<Session> session;
        std::string buffer;
    };
    std::map<QTcpSocket*, Connection> sessions_;
};

} // namespace styxmtr::app::rigctld
