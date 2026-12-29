// The TCI server: WSJT-X, JTDX and other programs tune, key, listen and transmit
// over one WebSocket, without a virtual sound card. The protocol itself is in
// tci_protocol.h.
//
// What is there: frequency, mode, PTT, RIT, XIT, power, receive audio and transmit
// audio. IQ, spots and CW are not. One receiver with one channel; split can only be
// switched off from outside, because the client cannot see or set the other VFO.
//
// Threads: the sockets and the audio live in a thread of their own (`styxmtr-tci`).
// The user interface may stall while a window is moved, the audio must not. The rig
// is operated in the user interface's thread like everything from outside (RigPort);
// the two only exchange queued calls, and the TCI thread never waits for the other.
//
// Transmit audio: the client sends only what it is asked for (TX_CHRONO). The
// requests run ahead of real time by the client's TX_STREAM_AUDIO_BUFFERING plus a
// reserve, and follow the fill level of the rig's buffer, since the Pluto's clock
// sets the pace. On release the audio still on its way goes out first.
//
// Transmit protection: whoever keyed and disappears releases, and so does a client
// that no longer delivers audio. Only 127.0.0.1, and no connections from web pages:
// TCI knows no login, and a browser would let any page reach the local port.
#pragma once

#include <QObject>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QVariantMap>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

#include "app/rigctld.h"
#include "app/tci_protocol.h"

namespace styxmtr::app {
class Transmit;
}

namespace styxmtr::app::tci {

inline constexpr std::uint16_t kDefaultPort = 50001;

class Worker;

class Server : public QObject {
    Q_OBJECT

public:
    Server(rigctld::RigPort& rig, Transmit& transmit, QObject* parent = nullptr);
    ~Server() override;

    // Listens on 127.0.0.1:port (0 = assigned by the system). False and error() if in use.
    bool start(std::uint16_t port = kDefaultPort);
    // The clients leave; whoever keyed releases.
    void stop();
    bool running() const { return worker_ != nullptr; }
    std::uint16_t port() const { return port_; }
    int clients() const { return clients_; }
    QString error() const { return error_; }
    QVariantMap status() const;
    // Whether the rig is at the other end of a network (larger reserve for the audio).
    void setNetwork(bool network) { network_ = network; }

    // Fixed levels of the audio in dB: to the programs and from the program. They apply
    // at once; what exceeds full scale is limited (tci_protocol).
    void setLevelsDb(double rxDb, double txDb);

    // Receive audio of the rig: 16 bit little endian, mono, 48 kHz. From any thread.
    void feedRx(const std::string& pcm);

Q_SIGNALS:
    void changed();

private:
    friend class Worker;

    // From the worker, already in this thread.
    void apply(int client, const std::string& key, const Command& command, bool audio);
    void release(int client, const std::string& why);
    void setClients(int count);

    void applyPtt(int client, const Command& command, bool audio);
    Station station() const;
    void announce();
    // Runs `action(worker)` in the worker's thread.
    template <typename Action>
    void post(Action action);

    rigctld::RigPort& rig_;
    Transmit& transmit_;
    QTimer watch_; // state of the station, in the protocol's 30 ms tick
    Station last_;
    std::mutex workerMutex_; // feedRx against stop()
    std::unique_ptr<QThread> thread_;
    Worker* worker_ = nullptr;
    std::atomic<bool> listening_{false}; // a client wants audio
    std::atomic<bool> network_{false};
    std::atomic<double> rxGain_{1.0};
    std::atomic<double> txGain_{1.0};
    std::uint16_t port_ = kDefaultPort;
    int clients_ = 0;
    int keyedBy_ = 0;       // client that keyed, 0 = none
    bool streaming_ = false; // it transmits its own audio
    QString error_;
};

} // namespace styxmtr::app::tci
