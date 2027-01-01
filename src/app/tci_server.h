// The TCI server: WSJT-X, JTDX and other programs tune, key, listen and transmit
// over one WebSocket, without a virtual sound card. The protocol itself is in
// tci_protocol.h.
//
// What is there: frequency, mode, PTT, tune, RIT, XIT, power, filter width, volume, NR,
// notch, squelch, AGC, the meters, receive audio, transmit audio and I/Q. Spots and CW
// are not. One receiver with two channels: channel 0 is the VFO that is heard, channel 1
// the other one. That one is not received, it is there for split. A rig service that
// cannot set the other VFO yet shows no channel 1, and split can only be switched off.
//
// Threads: the sockets and the audio live in a thread of their own (`styxmtr-tci`).
// The user interface may stall while a window is moved, the audio must not. The rig
// is operated in the user interface's thread like everything from outside (RigPort);
// the two only exchange queued calls, and the TCI thread never waits for the other.
//
// I/Q: every client chooses its rate (48 to 384 kHz). The rig delivers one section at
// the highest rate asked for, a thread of its own (`styxmtr-tci-iq`) fetches it, and
// the TCI thread divides it down. The centre (DDS) stands still while the operator
// tunes, as a skimmer needs it; it follows only when the frequency leaves the section
// of the narrowest client. While nobody asks for I/Q the centre is the frequency.
//
// Transmit audio: the client sends only what it is asked for (TX_CHRONO). The
// requests run ahead of real time by the client's TX_STREAM_AUDIO_BUFFERING plus a
// reserve, and follow the fill level of the rig's buffer, since the Pluto's clock
// sets the pace. On release the audio still on its way goes out first.
//
// Transmit protection: whoever keyed or switched Tune on and disappears releases, and so does a client
// that no longer delivers audio. Only 127.0.0.1, and no connections from web pages:
// TCI knows no login, and a browser would let any page reach the local port.
#pragma once

#include <QObject>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QVariantMap>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "app/rigctld.h"
#include "app/tci_protocol.h"

namespace styxmtr::app {
class RigClient;
class Transmit;
} // namespace styxmtr::app

namespace styxmtr::app::tci {

inline constexpr std::uint16_t kDefaultPort = 50001;

class Worker;

class Server : public QObject {
    Q_OBJECT

public:
    Server(rigctld::RigPort& rig, Transmit& transmit, QObject* parent = nullptr);
    // Without a transmitter (a memory receiver): frequency, mode, filter, NR, squelch,
    // S meter and receive audio. PTT, Tune, power, RIT, XIT and I/Q do not exist.
    explicit Server(rigctld::RigPort& rig, QObject* parent = nullptr);
    ~Server() override;

    // Listens on 127.0.0.1:port (0 = assigned by the system). False and error() if in use.
    bool start(std::uint16_t port = kDefaultPort);
    // The clients leave; whoever keyed releases.
    void stop();
    bool running() const { return worker_ != nullptr; }
    bool receiveOnly() const { return transmit_ == nullptr; }
    std::uint16_t port() const { return port_; }
    int clients() const { return clients_; }
    QString error() const { return error_; }
    QVariantMap status() const;
    // Whether the rig is at the other end of a network (larger reserve for the audio).
    void setNetwork(bool network) { network_ = network; }

    // Fixed levels of the audio in dB: to the programs and from the program. They apply
    // at once; what exceeds full scale is limited (tci_protocol).
    void setLevelsDb(double rxDb, double txDb);

    // The open rig the I/Q comes from; detach() before it closes (waits for the reader).
    void attach(RigClient* client);
    void detach();

    // Receive audio of the rig: 16 bit little endian, mono, 48 kHz. From any thread.
    void feedRx(const std::string& pcm);

Q_SIGNALS:
    void changed();

private:
    friend class Worker;

    Server(rigctld::RigPort& rig, Transmit* transmit, QObject* parent);

    // From the worker, already in this thread.
    void apply(int client, const std::string& key, const Command& command, bool audio);
    void release(int client, const std::string& why);
    void setClients(int count);

    void applyPtt(int client, const Command& command, bool audio);
    std::string applyTune(int client, bool on);
    void applyReceiver(const Command& command);
    void tuneOff();
    std::string applyOtherVfo(bool offset, std::int64_t number);
    std::string applySplit(int client, bool on);
    void splitOff();
    void left(int client);
    bool onAir() const;
    Station station();
    Meters meters();
    // From the worker: the highest and the narrowest rate asked for, 0 = nobody.
    void wantIq(int highestHz, int narrowestHz);
    std::int64_t iqCentre(std::int64_t hz); // the centre to announce, 0 = none
    void setIqCentre(std::int64_t centreHz);
    void iqLoop();
    void announce();
    // Runs `action(worker)` in the worker's thread.
    template <typename Action>
    void post(Action action);

    rigctld::RigPort& rig_;
    Transmit* const transmit_; // null: receive only
    QTimer watch_; // state of the station, in the protocol's 30 ms tick
    Station last_;
    Meters lastMeters_;
    std::mutex workerMutex_; // feedRx against stop()
    std::unique_ptr<QThread> thread_;
    Worker* worker_ = nullptr;
    std::atomic<bool> listening_{false}; // a client wants audio
    std::atomic<bool> metering_{false};  // a client wants the meters
    std::atomic<bool> network_{false};
    std::atomic<double> rxGain_{1.0};
    std::atomic<double> txGain_{1.0};
    // I/Q
    std::thread iqThread_;
    std::mutex iqMutex_; // the five below
    std::condition_variable iqWake_;
    RigClient* iqClient_ = nullptr;
    int iqRateHz_ = 0;
    int iqNarrowestHz_ = 0;
    std::int64_t iqWantedHz_ = 0; // centre asked of the rig
    std::int64_t iqTrueHz_ = 0;   // where it really is
    std::atomic<bool> iqPossible_{true}; // false: the service on the network is older
    std::uint16_t port_ = kDefaultPort;
    int clients_ = 0;
    int keyedBy_ = 0;       // client that keyed, 0 = none
    bool streaming_ = false; // it transmits its own audio
    int tunedBy_ = 0;        // client that switched Tune on, 0 = none
    int splitBy_ = 0;        // client that switched split on, 0 = none or the operator
    bool splitEnds_ = false; // it is gone; split goes off as soon as nothing is on the air
    QString error_;
};

} // namespace styxmtr::app::tci
