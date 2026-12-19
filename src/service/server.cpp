#include "service/server.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <memory>

#include "core/config.h"
#include "base/log.h"
#include "service/token.h"

namespace styxmtr::service {

using wire::Value;

namespace {

std::string peerOf(const QTcpSocket* socket) {
    QString address = socket->peerAddress().toString();
    if (address.startsWith(QStringLiteral("::ffff:"))) {
        address = address.mid(7);
    }
    return address.toStdString() + ":" + std::to_string(socket->peerPort());
}

std::string replyBytes(const Value& id, Value ok) {
    Value header = Value::map();
    header.set("id", id);
    header.set("ok", std::move(ok));
    return wire::pack(header, {});
}

} // namespace

std::string multimediaDir() {
    return QDir(QString::fromStdString(core::configDir())).filePath(QStringLiteral("mmbeacon")).toStdString();
}

std::string serviceDir() {
    // Next to StyXmtr.ini: ~/StyXmtr/PlutoService, or $STYXMTR_HOME/StyXmtr/...
    // (tests, test runs). Until b12 it lay in ~/LogRunner/pluto-service also
    // without LogRunner (author, 19 Dec 2026: "in das StyXmtr-Verzeichnis").
    const QByteArray env = qgetenv("STYXMTR_HOME");
    const QString base = env.isEmpty() ? QDir::homePath() : QString::fromLocal8Bit(env);
    const QString folder = QDir(base).filePath(QStringLiteral("StyXmtr/PlutoService"));
    // Take the key along from the old place once, so PCs paired before keep working.
    const QString key = QDir(folder).filePath(QStringLiteral("schluessel.txt"));
    const QByteArray oldEnv = qgetenv("LOGRUNNER_HOME");
    const QString oldHome = oldEnv.isEmpty() ? QDir::home().filePath(QStringLiteral("LogRunner"))
                                             : QString::fromLocal8Bit(oldEnv);
    const QString oldKey = QDir(oldHome).filePath(QStringLiteral("pluto-service/schluessel.txt"));
    if (!QFileInfo::exists(key) && QFileInfo::exists(oldKey) && QDir().mkpath(folder) &&
        QFile::copy(oldKey, key)) {
        QFile::setPermissions(key, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }
    return folder.toStdString();
}

Server::Server(ServerSettings settings, QObject* parent) : QObject(parent), settings_(std::move(settings)) {
    connect(&server_, &QTcpServer::newConnection, this, &Server::onNewConnection);
    acceptTimer_.setSingleShot(true);
    connect(&acceptTimer_, &QTimer::timeout, this, [this] {
        if (!settings_.net && !session_) {
            log::error(log::kService, "PlutoTRX-Dienst: niemand hat sich verbunden");
            Q_EMIT nobodyCame();
        }
    });
    takeoverTimer_.setSingleShot(true);
    connect(&takeoverTimer_, &QTimer::timeout, this, [this] {
        if (waiting_) {
            log::error(log::kService,
                       "PlutoTRX-Dienst: " + waiting_->peer + " - der vorige gibt das Geraet nicht frei");
            refuse(waiting_->socket, waiting_->helloId, "PlutoTRX-Dienst ist belegt");
            waiting_.reset();
        }
    });
}

Server::~Server() = default;

quint16 Server::listen(QString* error) {
    server_.setMaxPendingConnections(settings_.net ? 4 : 1);
    if (!server_.listen(settings_.host, settings_.port)) {
        if (error != nullptr) {
            *error = server_.errorString();
        }
        return 0;
    }
    if (!settings_.net) {
        acceptTimer_.start(kAcceptTimeoutMs);
    }
    return server_.serverPort();
}

void Server::onNewConnection() {
    while (QTcpSocket* socket = server_.nextPendingConnection()) {
        if (stopping_ || localDone_) {
            socket->abort();
            socket->deleteLater();
            continue;
        }
        socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
        const std::string peer = peerOf(socket);
        if (*greeting_ >= kMaxPendingHellos) {
            log::warning(log::kService,
                         "PlutoTRX-Dienst: " + peer + " abgewiesen, zu viele Verbindungen ohne Anmeldung");
            socket->abort();
            socket->deleteLater();
            continue;
        }
        ++*greeting_;
        auto counted = std::make_shared<bool>(true);
        const auto doneGreeting = [greeting = greeting_, counted] {
            if (*counted) {
                *counted = false;
                --*greeting;
            }
        };
        connect(socket, &QObject::destroyed, doneGreeting);
        // One login per connection; a silent caller does not hold anyone up.
        auto reader = std::make_shared<wire::FrameReader>();
        auto* timer = new QTimer(socket);
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, socket, [socket] { socket->abort(); });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket, reader, timer, peer, doneGreeting] {
            const QByteArray data = socket->readAll();
            reader->feed(data.constData(), static_cast<std::size_t>(data.size()));
            std::optional<wire::Message> hello;
            try {
                hello = reader->next();
            } catch (const std::exception&) {
                // Not only WireError: an exception that escapes this slot
                // terminates the whole process, even in the middle of transmitting.
                socket->abort();
                return;
            }
            if (!hello) {
                if (reader->buffered() > kMaxHelloBytes) {
                    socket->abort();
                }
                return;
            }
            doneGreeting();
            timer->stop();
            timer->deleteLater();
            disconnect(socket, &QTcpSocket::readyRead, this, nullptr);
            greeted(socket, std::move(*hello), reader->takeRemaining(), peer);
        });
        timer->start(kHelloTimeoutMs);
    }
}

void Server::refuse(QTcpSocket* socket, const Value& id, const std::string& message) {
    if (socket == nullptr) {
        return;
    }
    Value err = Value::map();
    err.set("type", Value::string("RuntimeError"));
    err.set("original", Value::string("RuntimeError"));
    err.set("message", Value::string(message));
    Value header = Value::map();
    header.set("id", id);
    header.set("err", err);
    socket->write(QByteArray::fromStdString(wire::pack(header, {})));
    socket->disconnectFromHost();
}

void Server::greeted(QTcpSocket* socket, wire::Message hello, std::string pending, std::string peer) {
    const Value& tokenValue = hello.header.get("token");
    const std::string given = tokenValue.kind() == Value::Kind::String ? tokenValue.asString() : "";
    const bool valid = hello.header.get("op").kind() == Value::Kind::String &&
                       hello.header.get("op").asString() == "hello" && token::equalConstantTime(given, settings_.token);
    const Value id = hello.header.get("id");
    if (!settings_.net) {
        if (!valid) {
            // Silent in its own process, like the Python service.
            log::warning(log::kService, "PlutoTRX-Dienst: Verbindung ohne gueltigen Schluessel abgewiesen");
            socket->abort();
            acceptTimer_.start(kAcceptTimeoutMs);
            return;
        }
        acceptTimer_.stop();
        localDone_ = true;
        server_.close();
        startSession({socket, id, std::move(peer), std::move(pending)});
        return;
    }
    if (!valid) {
        log::warning(log::kService, "PlutoTRX-Dienst: " + peer + " ohne gueltigen Schluessel abgewiesen");
        // Say so explicitly instead of hanging up silently: otherwise a typo
        // in the key looks like a crashing service.
        refuse(socket, id, "Schluessel passt nicht");
        return;
    }
    if (settings_.hub) {
        // Shared: every caller gets its own session on the same rig.
        startSession({socket, id, std::move(peer), std::move(pending)});
        return;
    }
    if (waiting_) {
        // Whoever is already waiting loses their turn now too; the newest wins.
        log::warning(log::kService, "PlutoTRX-Dienst: " + peer + " uebernimmt, " + waiting_->peer + " wird getrennt");
        refuse(waiting_->socket, waiting_->helloId, "PlutoTRX-Dienst: ein anderer hat uebernommen");
        waiting_.reset();
    }
    Waiting newcomer{socket, id, std::move(peer), std::move(pending)};
    if (session_ && !session_->isFinished()) {
        log::warning(log::kService,
                     "PlutoTRX-Dienst: " + newcomer.peer + " uebernimmt, " + session_->peer() + " wird getrennt");
        waiting_ = std::move(newcomer);
        takeoverTimer_.start(kTakeoverWaitMs);
        session_->drop();
        return;
    }
    if (session_) {
        // The previous session is closed, but its end has not arrived here yet.
        waiting_ = std::move(newcomer);
        takeoverTimer_.start(kTakeoverWaitMs);
        return;
    }
    startSession(std::move(newcomer));
}

void Server::startSession(Waiting waiting) {
    QTcpSocket* socket = waiting.socket;
    if (socket == nullptr || socket->state() != QAbstractSocket::ConnectedState) {
        return;
    }
    Value ok = Value::map();
    ok.set("pid", Value::integer(QCoreApplication::applicationPid()));
    if (settings_.net) {
        ok.set("version", Value::string(STYXMTR_VERSION));
        ok.set("net", Value::boolean(true));
    }
    socket->write(QByteArray::fromStdString(replyBytes(waiting.helloId, std::move(ok))));
    socket->flush();
    disconnect(socket, nullptr, this, nullptr);
    disconnect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);

    SessionOptions options;
    options.net = settings_.net;
    options.filesDir = settings_.filesDir;
    options.forceFake = settings_.forceFake;
    options.hub = settings_.hub;
    if (settings_.net) {
        options.watchdogS = settings_.watchdogS;
        options.linkTimeoutS = settings_.linkTimeoutS;
        options.sweepCredits = kNetSweepCredits;
    }
    if (!settings_.net) {
        // From now on the log goes over the wire protocol, no longer over
        // stderr; otherwise every line would appear twice in LogRunner's log.
        log::stopStderr();
    }
    auto* session = new Session(socket, std::move(waiting.pending), options, waiting.peer);
    if (settings_.hub) {
        shared_.append(session);
    } else {
        session_ = session;
    }
    ++sessionCount_;
    connect(session, &Session::finished, this, &Server::sessionFinished, Qt::QueuedConnection);
    if (settings_.net) {
        log::info(log::kService, "PlutoTRX-Dienst: verbunden mit " + waiting.peer);
    }
    session->start();
}

void Server::sessionFinished() {
    Session* session = qobject_cast<Session*>(sender());
    if (session == nullptr) {
        return;
    }
    if (settings_.net) {
        log::info(log::kService, "PlutoTRX-Dienst: " + session->peer() + " getrennt, Geraet zurueckgegeben");
    }
    if (session_ == session) {
        session_.clear();
    }
    shared_.removeAll(QPointer<Session>(session));
    shared_.removeAll(QPointer<Session>());
    --sessionCount_;
    session->deleteLater();
    if (!settings_.net) {
        Q_EMIT sessionEnded();
        return;
    }
    if (waiting_ && !stopping_) {
        takeoverTimer_.stop();
        Waiting next = std::move(*waiting_);
        waiting_.reset();
        startSession(std::move(next));
        return;
    }
    if (stopping_ && shared_.isEmpty()) {
        Q_EMIT idle();
    }
}

void Server::stop() {
    // The port closes first: whoever connects now should get "unreachable"
    // and not hang on a service that no longer serves anyone.
    stopping_ = true;
    server_.close();
    acceptTimer_.stop();
    if (waiting_) {
        refuse(waiting_->socket, waiting_->helloId, "PlutoTRX-Dienst wird beendet");
        waiting_.reset();
    }
    bool any = false;
    for (const QPointer<Session>& s : shared_) {
        if (!s.isNull()) {
            s->drop();
            any = true;
        }
    }
    if (session_) {
        session_->drop();
    } else if (!any) {
        QMetaObject::invokeMethod(this, [this] { Q_EMIT idle(); }, Qt::QueuedConnection);
    }
}

} // namespace styxmtr::service
