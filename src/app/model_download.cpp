#include "app/model_download.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

#include "base/log.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "styxmtr.models";
// No data for this long: the transfer is given up.
constexpr int kStallMs = 60'000;

} // namespace

ModelDownload::ModelDownload(QObject* parent) : QObject(parent), net_(new QNetworkAccessManager(this)) {}

ModelDownload::~ModelDownload() {
    cancel();
}

QList<ModelDownload::Pack> ModelDownload::catalog() {
    QFile file(QStringLiteral(":/models/catalog.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QList<Pack> out;
    const QJsonArray packs = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("packs")).toArray();
    for (const QJsonValue& p : packs) {
        Pack pack;
        pack.id = p[QStringLiteral("id")].toString();
        for (const QJsonValue& f : p[QStringLiteral("files")].toArray()) {
            pack.files.append({f[QStringLiteral("path")].toString(), QUrl(f[QStringLiteral("url")].toString()),
                               qint64(f[QStringLiteral("size")].toDouble()),
                               f[QStringLiteral("sha256")].toString().toLatin1()});
        }
        out.append(pack);
    }
    return out;
}

ModelDownload::Pack ModelDownload::pack(const QString& id) {
    for (const Pack& p : catalog()) {
        if (p.id == id) {
            return p;
        }
    }
    return {};
}

QList<ModelDownload::File> ModelDownload::missing(const Pack& pack, const QStringList& folders) {
    QList<File> out;
    for (const File& f : pack.files) {
        bool there = false;
        for (const QString& folder : folders) {
            const QFileInfo info(QDir(folder).filePath(f.path));
            if (info.isFile() && info.size() == f.size) {
                there = true;
                break;
            }
        }
        if (!there) {
            out.append(f);
        }
    }
    return out;
}

qint64 ModelDownload::bytes(const QList<File>& files) {
    qint64 n = 0;
    for (const File& f : files) {
        n += f.size;
    }
    return n;
}

QString ModelDownload::hosts(const QList<File>& files) {
    QStringList out;
    for (const File& f : files) {
        if (!out.contains(f.url.host())) {
            out << f.url.host();
        }
    }
    return out.join(QStringLiteral(", "));
}

void ModelDownload::start(const QString& folder, const QList<File>& files) {
    if (running()) {
        return;
    }
    folder_ = folder;
    queue_ = files;
    done_ = 0;
    currentBytes_ = 0;
    total_ = bytes(files);
    error_.clear();
    log::info(kLog, "Modelle laden: " + std::to_string(files.size()) + " Dateien, " + std::to_string(total_) +
                        " Bytes nach " + folder.toStdString());
    next();
}

void ModelDownload::cancel() {
    if (reply_ == nullptr) {
        return;
    }
    QNetworkReply* r = reply_;
    reply_ = nullptr;
    r->disconnect(this);
    r->abort();
    r->deleteLater();
    if (part_) {
        part_->remove();
        part_.reset();
    }
    queue_.clear();
    log::info(kLog, "Modelle laden abgebrochen");
    Q_EMIT progress();
    Q_EMIT finished(false);
}

void ModelDownload::next() {
    if (queue_.isEmpty()) {
        log::info(kLog, "Modelle geladen");
        Q_EMIT progress();
        Q_EMIT finished(true);
        return;
    }
    const File& f = queue_.first();
    const QString target = QDir(folder_).filePath(f.path);
    if (!QDir().mkpath(QFileInfo(target).absolutePath())) {
        fail(QStringLiteral("Ordner nicht anzulegen: %1").arg(QFileInfo(target).absolutePath()));
        return;
    }
    part_ = std::make_unique<QFile>(target + QStringLiteral(".part"));
    if (!part_->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fail(QStringLiteral("Datei nicht zu schreiben: %1").arg(part_->fileName()));
        return;
    }
    hash_ = std::make_unique<QCryptographicHash>(QCryptographicHash::Sha256);
    currentBytes_ = 0;
    QNetworkRequest req(f.url);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("StyXmtr/") + QCoreApplication::applicationVersion());
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(kStallMs);
    reply_ = net_->get(req);
    connect(reply_, &QNetworkReply::readyRead, this, &ModelDownload::onData);
    connect(reply_, &QNetworkReply::finished, this, &ModelDownload::onDone);
    Q_EMIT progress();
}

void ModelDownload::onData() {
    if (reply_ == nullptr || !part_) {
        return;
    }
    const QByteArray data = reply_->readAll();
    if (part_->write(data) != data.size()) {
        fail(QStringLiteral("Datei nicht zu schreiben: %1").arg(part_->fileName()));
        return;
    }
    hash_->addData(data);
    currentBytes_ += data.size();
    Q_EMIT progress();
}

void ModelDownload::onDone() {
    if (reply_ == nullptr) {
        return;
    }
    onData();
    if (reply_ == nullptr) {
        return; // onData failed
    }
    QNetworkReply* r = reply_;
    reply_ = nullptr;
    r->deleteLater();
    const File f = queue_.first();
    const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (r->error() != QNetworkReply::NoError || status >= 400) {
        fail(QStringLiteral("%1: %2").arg(f.url.host(),
                                          status >= 400 ? QStringLiteral("HTTP %1").arg(status) : r->errorString()));
        return;
    }
    part_->close();
    const QByteArray digest = hash_->result().toHex();
    if (currentBytes_ != f.size || digest != f.sha256) {
        fail(QStringLiteral("%1 kam beschädigt an (Größe oder Prüfsumme falsch)").arg(QFileInfo(f.path).fileName()));
        return;
    }
    const QString target = QDir(folder_).filePath(f.path);
    QFile::remove(target);
    if (!part_->rename(target)) {
        fail(QStringLiteral("Datei nicht umzubenennen: %1").arg(target));
        return;
    }
    part_.reset();
    done_ += f.size;
    currentBytes_ = 0;
    queue_.removeFirst();
    next();
}

void ModelDownload::fail(const QString& why) {
    error_ = why;
    log::warning(kLog, why.toStdString());
    if (reply_ != nullptr) {
        QNetworkReply* r = reply_;
        reply_ = nullptr;
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }
    if (part_) {
        part_->close();
        part_->remove();
        part_.reset();
    }
    queue_.clear();
    Q_EMIT progress();
    Q_EMIT finished(false);
}

} // namespace styxmtr::app
