// Sharing the rig: the service on the rig hub, so that guests (LogRunner,
// a second StyXmtr) can use the rig this user interface has open.
#pragma once

#include <QString>
#include <QtGlobal>

#include <memory>

class QThread;

namespace styxmtr::rig {
class RigHub;
}

namespace styxmtr::service {
class Server;
}

namespace styxmtr::app {

// The service runs in a thread of its own: a busy user interface must not
// hold up a guest while logging in. Radio decides when it runs; this class
// owns the server and its thread.
class ShareHost {
public:
    // Start the service on `hub` with the key of the network service
    // (pluto-service/schluessel.txt), on 0.0.0.0 with `lan`, else 127.0.0.1.
    // On failure error() says why and nothing runs. Does nothing while running.
    void start(const std::shared_ptr<rig::RigHub>& hub, bool lan, quint16 port);

    // Stop in the service's thread; only when all sessions are closed may it
    // go away, and the thread with it. True when it stopped, false when
    // nothing ran or the sessions did not end within 5 s.
    bool stop();

    bool running() const { return server_ != nullptr; }
    int sessions() const;
    quint16 port() const { return port_; }
    // The key of the last start; it stays after stop().
    const QString& token() const { return token_; }
    const QString& error() const { return error_; }

private:
    QThread* thread_ = nullptr;
    service::Server* server_ = nullptr;
    quint16 port_ = 0;
    QString token_;
    QString error_;
};

} // namespace styxmtr::app
