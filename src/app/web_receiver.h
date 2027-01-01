// A receiver on the Internet (KiwiSDR, OpenWebRX, UberSDR) as the web page of it would use it:
// it delivers finished audio and a finished spectrum, no I/Q. What StyXmtr makes of
// them is in web_rig.h.
//
// Everything here lives in one thread with an event loop; the events come from it.
#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::app::web {

inline constexpr double kCwPitchHz = 600.0;

// The address as the operator typed it. Without a scheme several are possible: the
// port of a KiwiSDR is 8073, the others mostly answer on 443 or 80.
struct Address {
    std::vector<QUrl> candidates; // to be tried in this order, without a path at the end
    QString shown;                // host and port, without the password
    QString password;             // typed into the address (http://:word@host or ?pw=word)
};
// Throws std::invalid_argument when there is no host in it.
Address parseAddress(const QString& typed);
// What goes into the settings: the address without its password.
QString withoutPassword(const QString& typed);

enum class Kind { Kiwi, OpenWebRx, UberSdr };

struct Found {
    Kind kind = Kind::Kiwi;
    QUrl base;
    QString name;      // "KiwiSDR v1.902"
    QByteArray status; // what it says about its frequencies: /status.json or /api/description
};
// Asks the addresses one after the other which program answers there. Blocks with an
// event loop of its own. Throws std::runtime_error with the reason.
Found detect(const Address& address, int timeoutMs = 6000);

struct Range {
    double lowHz = 0.0;
    double highHz = 0.0;
    bool contains(double hz) const { return lowHz <= hz && hz <= highHz; }
};

// One line of the spectrum, in dB.
struct Frame {
    double lowHz = 0.0;
    double highHz = 0.0;
    dsp::DVec db;
};

// What to demodulate: hz is the carrier of the demodulator, low and high are the filter around it.
struct Tuning {
    double hz = 0.0;
    std::string mod = "usb"; // usb, lsb, am, fm, wfm
    int lowHz = 300;
    int highHz = 2700;
    bool operator==(const Tuning&) const = default;
};

struct Events {
    std::function<void()> ready;
    // Before ready: it cannot be opened. Afterwards: the connection is gone.
    std::function<void(const QString& why)> failed;
    std::function<void(const dsp::FVec& audio, double rateHz)> audio; // full scale is 1.0
    std::function<void(Frame frame)> spectrum;
    std::function<void(double dbm)> level;
    // What can be tuned in, and the part of it the spectrum shows now.
    std::function<void(std::vector<Range> ranges, Range window)> ranges;
    // Somebody else moved the receiver: the frequency of the demodulator is now this one.
    std::function<void(double hz)> moved;
    // Something is missing, the connection goes on.
    std::function<void(const QString& what)> notice;
};

class Receiver : public QObject {
public:
    virtual void start() = 0;
    virtual void tune(const Tuning& tuning) = 0;
    // The part of the spectrum that is shown; a receiver with a fixed one ignores it.
    virtual void setView(const Range& view) = 0;
    virtual bool hasWfm() const = 0;
    // Whether its levels are in dBm.
    virtual bool calibrated() const = 0;
    // The level at the upper edge of the waterfall.
    virtual double referenceDb() const = 0;
};

std::unique_ptr<Receiver> makeReceiver(const Found& found, const QString& password, Events events);

// IMA-ADPCM, low nibble first. The state carries on from block to block.
class ImaAdpcm {
public:
    void decode(const std::uint8_t* data, std::size_t size, std::vector<std::int16_t>& out);
    void set(int index, int previous);
    void reset() { set(0, 0); }

private:
    int index_ = 0;
    int previous_ = 0;
};

// The audio of OpenWebRX: ADPCM with a mark "SYNC" and the state of the decoder in
// front of every 1001 bytes.
class SyncAdpcm {
public:
    void decode(const std::uint8_t* data, std::size_t size, std::vector<std::int16_t>& out);

private:
    enum class Phase { Mark, State, Data } phase_ = Phase::Mark;
    ImaAdpcm codec_;
    std::array<std::uint8_t, 4> state_{};
    std::size_t have_ = 0; // of the mark or of the state
    std::size_t left_ = 0;
};

// "RTL V3 HF 41m (7200-7600 kHz)": the limits a profile of OpenWebRX names itself.
std::optional<Range> rangeFromName(const QString& name);

// What StyXmtr calls itself towards a server.
QString userAgent();

} // namespace styxmtr::app::web
