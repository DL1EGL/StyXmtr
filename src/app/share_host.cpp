#include "app/share_host.h"

#include "base/log.h"
#include "service/server.h"
#include "service/token.h"

#include <QDir>
#include <QMetaObject>
#include <QObject>
#include <QThread>

#include <exception>
#include <string>

namespace styxmtr::app {

namespace {

const std::string kLog = "plutotrx.app";

} // namespace

int ShareHost::sessions() const {
    return server_ != nullptr ? server_->sessions() : 0;
}

void ShareHost::start(const std::shared_ptr<rig::RigHub>& hub, bool lan, quint16 port) {
    if (server_ != nullptr || !hub) {
        return;
    }
    error_.clear();
    service::ServerSettings settings;
    settings.net = true;
    settings.hub = hub;
    settings.host = lan ? QHostAddress::AnyIPv4 : QHostAddress::LocalHost;
    settings.port = port;
    settings.filesDir = service::multimediaDir();
    try {
        const std::string tokenFile = QDir(QString::fromStdString(service::serviceDir()))
                                          .filePath(QStringLiteral("schluessel.txt"))
                                          .toStdString();
        settings.token = token::loadOrCreate(tokenFile).first;
    } catch (const std::exception& error) {
        error_ = QString::fromStdString(error.what());
        return;
    }
    token_ = QString::fromStdString(settings.token);
    auto* thread = new QThread();
    thread->setObjectName(QStringLiteral("plutotrx-freigabe"));
    thread->start();
    service::Server* server = nullptr;
    QString error;
    quint16 listening = 0;
    // Create and listen in the service's thread - that is where it belongs.
    auto* context = new QObject();
    context->moveToThread(thread);
    QMetaObject::invokeMethod(
        context,
        [&] {
            server = new service::Server(settings);
            listening = server->listen(&error);
            if (listening == 0) {
                delete server;
                server = nullptr;
            }
        },
        Qt::BlockingQueuedConnection);
    context->deleteLater();
    if (server == nullptr) {
        thread->quit();
        thread->wait();
        delete thread;
        error_ = QStringLiteral("Port %1 nicht frei: %2").arg(settings.port).arg(error);
        log::warning(kLog, error_.toStdString());
        return;
    }
    port_ = listening;
    thread_ = thread;
    server_ = server;
    log::info(kLog, "Rig freigegeben auf " + settings.host.toString().toStdString() + ":" + std::to_string(port_));
}

bool ShareHost::stop() {
    if (server_ == nullptr) {
        return false;
    }
    service::Server* server = server_;
    QThread* thread = thread_;
    server_ = nullptr;
    thread_ = nullptr;
    port_ = 0;
    QMetaObject::invokeMethod(
        server,
        [server, thread] {
            QObject::connect(server, &service::Server::idle, server, [server, thread] {
                delete server;
                thread->quit();
            });
            server->stop();
        },
        Qt::QueuedConnection);
    // Nobody waits longer than the sessions need to clean up.
    if (!thread->wait(5000)) {
        log::warning(kLog, "Freigabe: Sitzungen enden nicht binnen 5 s");
        return false;
    }
    delete thread;
    return true;
}

} // namespace styxmtr::app
