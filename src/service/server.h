// Accept, log in, start sessions: in its own process (one connection, then
// end) and on the network (one session at a time, a new caller takes over).
// Port of serve() and NetworkService in pluto_service.py (the Python service
// in the AdalmPluto project).
#pragma once

#include <QHostAddress>
#include <QObject>
#include <QPointer>
#include <QTcpServer>
#include <QTimer>

#include <atomic>
#include <memory>
#include <string>

#include "service/session.h"

#include <QList>

namespace styxmtr::service {

// Times as in pluto_service.py.
inline constexpr int kAcceptTimeoutMs = 30'000;
inline constexpr int kHelloTimeoutMs = 10'000;
inline constexpr int kTakeoverWaitMs = 30'000;
inline constexpr double kPttWatchdogS = 2.0;
inline constexpr double kLinkTimeoutS = 15.0;
inline constexpr int kNetSweepCredits = 2;
inline constexpr quint16 kNetPort = 52100;
// Before login: a connection may buffer this many bytes until the login is
// complete (the login itself is a few hundred bytes), and this many
// connections may wait for their login at the same time. Otherwise anyone on
// the network could fill the memory without a key.
inline constexpr std::size_t kMaxHelloBytes = 64 * 1024;
inline constexpr int kMaxPendingHellos = 8;

struct ServerSettings {
    bool net = false;
    QHostAddress host = QHostAddress::LocalHost;
    quint16 port = 0;
    std::string token;
    std::string filesDir;
    bool forceFake = false;
    // Share the application's rig: several sessions at once, no takeover
    // (rig/hub.h).
    std::shared_ptr<rig::RigHub> hub;
    double watchdogS = kPttWatchdogS;
    double linkTimeoutS = kLinkTimeoutS;
};

class Server : public QObject {
    Q_OBJECT

public:
    explicit Server(ServerSettings settings, QObject* parent = nullptr);
    ~Server() override;

    // Listen; returns the port or 0 (then the reason is in `error`).
    quint16 listen(QString* error);
    // Close the port, disconnect the running session (release PTT, close the
    // device). Afterwards `idle` comes as soon as no session is running.
    void stop();
    bool hasSession() const { return !session_.isNull() || !shared_.isEmpty(); }
    // How many sessions are currently running; readable from any thread.
    int sessions() const { return sessionCount_.load(); }

Q_SIGNALS:
    // In its own process: the one session has ended, and so has the program.
    void sessionEnded();
    // In its own process: nobody connected within 30 s.
    void nobodyCame();
    // No session any more (after stop).
    void idle();

private:
    struct Waiting {
        QPointer<QTcpSocket> socket;
        wire::Value helloId;
        std::string peer;
        std::string pending;
    };

    void onNewConnection();
    void greeted(QTcpSocket* socket, wire::Message hello, std::string pending, std::string peer);
    void refuse(QTcpSocket* socket, const wire::Value& id, const std::string& message);
    void startSession(Waiting waiting);
    void sessionFinished();

    ServerSettings settings_;
    QTcpServer server_;
    QTimer acceptTimer_;
    QTimer takeoverTimer_;
    QPointer<Session> session_;
    QList<QPointer<Session>> shared_; // with hub: all running sessions
    std::optional<Waiting> waiting_;
    bool stopping_ = false;
    bool localDone_ = false;
    std::atomic<int> sessionCount_{0};
    // Connections still waiting for their login. Shared, because the counter
    // can still go down when a socket is torn down after the server is gone.
    std::shared_ptr<int> greeting_ = std::make_shared<int>(0);
};

// Where the MM beacon files are: next to the plutotrx configuration
// (like config_path() in plutotrx.config), folder mmbeacon.
std::string multimediaDir();
// Where the network service stores key and log: ~/StyXmtr/PlutoService (STYXMTR_HOME
// redirects it). A key from the old place ~/LogRunner/pluto-service is copied over once.
std::string serviceDir();

} // namespace styxmtr::service
