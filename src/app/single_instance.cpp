#include "app/single_instance.h"

#include <QCryptographicHash>
#include <QDeadlineTimer>
#include <QDir>
#include <QFileInfo>
#include <QLocalSocket>
#include <QThread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace styxmtr::app {

namespace {

const QByteArray kWake = QByteArrayLiteral("show\n");

} // namespace

SingleInstance::SingleInstance(const QString& folder, QObject* parent)
    : QObject(parent),
      lock_(std::make_unique<QLockFile>(QDir(folder).absoluteFilePath(QStringLiteral("StyXmtr.lock")))) {
    // One channel per folder and user; the folder path shortened to a checksum.
    const QByteArray key = QDir(folder).absolutePath().toLower().toUtf8() + '|' + qgetenv("USERNAME") + qgetenv("USER");
    channel_ = QStringLiteral("StyXmtr-") +
               QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex().left(16));
    // Only the process ID decides whether an old lock still applies, not its age.
    lock_->setStaleLockTime(0);
    connect(&server_, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket* socket = server_.nextPendingConnection()) {
            connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
                if (socket->readAll().contains("show")) {
                    Q_EMIT activated();
                }
                socket->disconnectFromServer();
            });
            connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        }
    });
}

SingleInstance::~SingleInstance() {
    server_.close();
    if (lock_->isLocked()) {
        lock_->unlock();
    }
}

bool SingleInstance::claim() {
    QDir().mkpath(QFileInfo(lock_->fileName()).absolutePath());
    if (!lock_->tryLock(0)) {
        return false;
    }
    QLocalServer::removeServer(channel_); // a leftover after a crash (Linux, macOS)
    server_.setSocketOptions(QLocalServer::UserAccessOption);
    server_.listen(channel_); // if that fails, the lock still applies, only without waking
    return true;
}

bool SingleInstance::wakeOther(int timeoutMs) const {
#ifdef _WIN32
    // Windows only lets the foreground process bring a window to the front: the
    // new start has it right now and hands it over to the running StyXmtr.
    AllowSetForegroundWindow(ASFW_ANY);
#endif
    const QDeadlineTimer deadline(timeoutMs);
    while (!deadline.hasExpired()) {
        QLocalSocket socket;
        socket.connectToServer(channel_);
        if (socket.waitForConnected(200)) {
            socket.write(kWake);
            // The first one may read the call and close the line before the wait
            // reports back (Windows pipe, seen in a release test run 19 Dec 2026):
            // nothing left to write counts as sent.
            const bool sent = socket.waitForBytesWritten(500) || socket.bytesToWrite() == 0;
            socket.disconnectFromServer();
            return sent;
        }
        QThread::msleep(100); // the first one may not be listening yet
    }
    return false;
}

} // namespace styxmtr::app
