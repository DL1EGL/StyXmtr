#include "app/update_check.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QTimer>

#include <array>
#include <limits>

#include "base/log.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "plutotrx.update";
const QString kAutoCheckKey = QStringLiteral("updates/auto_check");
// After startup, let the device open first, then ask.
constexpr int kStartDelayMs = 8000;
constexpr int kListTimeoutMs = 15000;

// major, minor, patch, beta number (full release = very large). nullopt if
// the text is not a version.
std::optional<std::array<qint64, 4>> parseVersion(const QString& text) {
    static const QRegularExpression re(QStringLiteral(R"(^v?(\d+)\.(\d+)\.(\d+)(?:b(\d+))?$)"),
                                       QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = re.match(text.trimmed());
    if (!m.hasMatch())
        return std::nullopt;
    const qint64 beta = m.capturedLength(4) > 0 ? m.captured(4).toLongLong() : std::numeric_limits<qint64>::max();
    return std::array<qint64, 4>{m.captured(1).toLongLong(), m.captured(2).toLongLong(), m.captured(3).toLongLong(),
                                 beta};
}

QString withoutV(const QString& tag) {
    return tag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive) ? tag.mid(1) : tag;
}

} // namespace

namespace updates {

int compareVersions(const QString& a, const QString& b) {
    const auto va = parseVersion(a);
    const auto vb = parseVersion(b);
    if (!va || !vb)
        return (va ? 1 : 0) - (vb ? 1 : 0);
    for (std::size_t i = 0; i < 4; ++i) {
        if ((*va)[i] != (*vb)[i])
            return (*va)[i] < (*vb)[i] ? -1 : 1;
    }
    return 0;
}

QString platformSuffix() {
#if defined(_WIN32)
    return QStringLiteral("-win64-setup.exe");
#elif defined(__APPLE__)
    return QStringLiteral("-macos-arm64.zip");
#elif defined(__linux__)
    const QString arch = QSysInfo::currentCpuArchitecture();
    QString platform;
    if (arch == QLatin1String("arm64"))
        platform = QStringLiteral("linux-arm64");
    else if (arch == QLatin1String("x86_64"))
        platform = QStringLiteral("linux-x64");
    else
        return {};
    // An archive with its own Qt (for systems whose Qt is too old, such as Linux
    // Mint 22) has lib/ next to the program and updates to the same kind.
    if (QFileInfo::exists(QCoreApplication::applicationDirPath() + QStringLiteral("/lib/libQt6Core.so.6")))
        platform += QStringLiteral("-qt");
    return QLatin1Char('-') + platform + QStringLiteral(".tar.gz");
#else
    return {};
#endif
}

std::optional<Release> pickRelease(const QByteArray& json, const QString& suffix) {
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isArray())
        return std::nullopt;
    std::optional<Release> best;
    for (const QJsonValue& entry : doc.array()) {
        const QJsonObject rel = entry.toObject();
        if (rel.value(QStringLiteral("draft")).toBool())
            continue;
        const QString version = withoutV(rel.value(QStringLiteral("tag_name")).toString());
        if (!parseVersion(version))
            continue;
        if (best && compareVersions(version, best->version) <= 0)
            continue;
        Release r;
        r.version = version;
        r.pageUrl = rel.value(QStringLiteral("html_url")).toString();
        if (!suffix.isEmpty()) {
            for (const QJsonValue& a : rel.value(QStringLiteral("assets")).toArray()) {
                const QJsonObject asset = a.toObject();
                const QString name = asset.value(QStringLiteral("name")).toString();
                if (!name.endsWith(suffix, Qt::CaseInsensitive))
                    continue;
                r.assetName = name;
                r.assetUrl = asset.value(QStringLiteral("browser_download_url")).toString();
                r.assetSize = asset.value(QStringLiteral("size")).toInteger();
                const QString digest = asset.value(QStringLiteral("digest")).toString();
                if (digest.startsWith(QLatin1String("sha256:")))
                    r.sha256 = QByteArray::fromHex(digest.mid(7).toLatin1());
                break;
            }
        }
        best = r;
    }
    return best;
}

} // namespace updates

UpdateCheck::UpdateCheck(QObject* parent)
    : QObject(parent), net_(new QNetworkAccessManager(this)), current_(QStringLiteral(STYXMTR_VERSION)) {}

UpdateCheck::~UpdateCheck() {
    if (downloadReply_)
        downloadReply_->abort();
    if (file_)
        file_->remove();
    if (unpack_) {
        // Closed while unpacking: nothing was handed over yet.
        unpack_->disconnect(this);
        unpack_->kill();
        unpack_->waitForFinished(2000);
        QDir(workDir_).removeRecursively();
    }
}

QVariantMap UpdateCheck::state() const {
    QVariantMap s;
    s.insert(QStringLiteral("current"), current_);
    s.insert(QStringLiteral("checking"), checking_);
    s.insert(QStringLiteral("checked"), checked_);
    const bool newer = release_ && updates::compareVersions(release_->version, current_) > 0;
    s.insert(QStringLiteral("available"), newer);
    s.insert(QStringLiteral("latest"), release_ ? release_->version : QString());
    s.insert(QStringLiteral("page_url"), release_ && !release_->pageUrl.isEmpty()
                                             ? release_->pageUrl
                                             : QString::fromLatin1(updates::kReleasesPage));
    s.insert(QStringLiteral("asset_name"), release_ ? release_->assetName : QString());
    s.insert(QStringLiteral("asset_size"), release_ ? release_->assetSize : 0);
    s.insert(QStringLiteral("downloading"), downloading_);
    s.insert(QStringLiteral("received"), received_);
    s.insert(QStringLiteral("saved_path"), QDir::toNativeSeparators(savedPath_));
#if defined(_WIN32)
    s.insert(QStringLiteral("can_install"), !savedPath_.isEmpty());
#elif defined(__linux__)
    // tar unpacks, bash runs the helper; both are on every Linux with a desktop.
    static const bool tools = !QStandardPaths::findExecutable(QStringLiteral("tar")).isEmpty() &&
                              !QStandardPaths::findExecutable(QStringLiteral("bash")).isEmpty();
    s.insert(QStringLiteral("can_install"), tools && !unpack_ && savedPath_.endsWith(QLatin1String(".tar.gz")));
#else
    s.insert(QStringLiteral("can_install"), false);
#endif
    s.insert(QStringLiteral("unpacking"), !unpack_.isNull());
    s.insert(QStringLiteral("error"), error_);
    s.insert(QStringLiteral("error_detail"), errorDetail_);
    return s;
}

bool UpdateCheck::autoCheck() const {
    return QSettings().value(kAutoCheckKey, true).toBool();
}

void UpdateCheck::setAutoCheck(bool on) {
    if (on == autoCheck())
        return;
    QSettings().setValue(kAutoCheckKey, on);
    Q_EMIT autoCheckChanged();
}

void UpdateCheck::setCurrentVersion(const QString& version) {
    current_ = version;
    Q_EMIT stateChanged();
}

void UpdateCheck::checkSoonIfWanted() {
    if (autoCheck())
        QTimer::singleShot(kStartDelayMs, this, &UpdateCheck::check);
}

void UpdateCheck::check() {
    if (checking_ || downloading_)
        return;
    checking_ = true;
    error_.clear();
    errorDetail_.clear();
    Q_EMIT stateChanged();

    QNetworkRequest req{QUrl(QString::fromLatin1(updates::kReleasesApi))};
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("StyXmtr/") + current_);
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setTransferTimeout(kListTimeoutMs);
    QNetworkReply* reply = net_->get(req);
    listReply_ = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] { onListReady(reply); });
}

void UpdateCheck::onListReady(QNetworkReply* reply) {
    reply->deleteLater();
    checking_ = false;
    if (reply->error() != QNetworkReply::NoError) {
        const bool offline = reply->error() == QNetworkReply::HostNotFoundError ||
                             reply->error() == QNetworkReply::TimeoutError ||
                             reply->error() == QNetworkReply::OperationCanceledError ||
                             reply->error() == QNetworkReply::ConnectionRefusedError ||
                             reply->error() == QNetworkReply::TemporaryNetworkFailureError ||
                             reply->error() == QNetworkReply::NetworkSessionFailedError ||
                             reply->error() == QNetworkReply::UnknownNetworkError;
        fail(offline ? QStringLiteral("offline") : QStringLiteral("http"), reply->errorString());
        return;
    }
    const std::optional<updates::Release> rel = updates::pickRelease(reply->readAll(), updates::platformSuffix());
    if (!rel) {
        fail(QStringLiteral("parse"));
        return;
    }
    // A finished file of the old version no longer counts if a newer one is there.
    if (!release_ || release_->version != rel->version)
        savedPath_.clear();
    release_ = rel;
    checked_ = true;
    log::info(kLog, "GitHub: neueste Version " + rel->version.toStdString() + ", diese " + current_.toStdString());
    Q_EMIT stateChanged();
}

QString UpdateCheck::targetPath() const {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dir.isEmpty())
        dir = QDir::homePath();
    return QDir(dir).filePath(release_->assetName);
}

void UpdateCheck::download() {
    if (downloading_ || !release_)
        return;
    if (release_->assetName.isEmpty() || release_->assetUrl.isEmpty()) {
        fail(QStringLiteral("no_asset"));
        return;
    }
    error_.clear();
    errorDetail_.clear();
    savedPath_.clear();
    file_ = std::make_unique<QFile>(targetPath() + QStringLiteral(".part"));
    if (!file_->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString why = file_->errorString();
        file_.reset();
        fail(QStringLiteral("write"), why);
        return;
    }
    hash_.reset();
    received_ = 0;
    shownReceived_ = 0;
    downloading_ = true;
    Q_EMIT stateChanged();

    QNetworkRequest req{QUrl(release_->assetUrl)};
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("StyXmtr/") + current_);
    req.setRawHeader("Accept", "application/octet-stream");
    // If the connection stalls completely for 30 s, the download aborts.
    req.setTransferTimeout(30000);
    QNetworkReply* reply = net_->get(req);
    downloadReply_ = reply;
    connect(reply, &QNetworkReply::readyRead, this, [this, reply] {
        if (!file_)
            return;
        const QByteArray chunk = reply->readAll();
        hash_.addData(chunk);
        if (file_->write(chunk) != chunk.size()) {
            errorDetail_ = file_->errorString();
            reply->abort();
            return;
        }
        received_ += chunk.size();
        // Not on every chunk: every 256 KiB is enough for the progress.
        if (received_ - shownReceived_ >= 256 * 1024) {
            shownReceived_ = received_;
            Q_EMIT stateChanged();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] { onDownloadReady(reply); });
}

void UpdateCheck::onDownloadReady(QNetworkReply* reply) {
    reply->deleteLater();
    downloading_ = false;
    if (!file_)
        return;
    const QString part = file_->fileName();
    file_->close();
    const bool writeFailed = !errorDetail_.isEmpty();
    if (reply->error() != QNetworkReply::NoError || writeFailed) {
        const bool cancelled = reply->error() == QNetworkReply::OperationCanceledError && !writeFailed;
        QFile::remove(part);
        file_.reset();
        if (cancelled) {
            received_ = 0;
            Q_EMIT stateChanged();
            return;
        }
        fail(writeFailed ? QStringLiteral("write") : QStringLiteral("http"),
             writeFailed ? errorDetail_ : reply->errorString());
        return;
    }
    file_.reset();
    if ((!release_->sha256.isEmpty() && hash_.result() != release_->sha256) ||
        (release_->assetSize > 0 && received_ != release_->assetSize)) {
        QFile::remove(part);
        fail(QStringLiteral("checksum"));
        return;
    }
    const QString target = targetPath();
    QFile::remove(target);
    if (!QFile::rename(part, target)) {
        QFile::remove(part);
        fail(QStringLiteral("write"), target);
        return;
    }
    savedPath_ = target;
    log::info(kLog, "Heruntergeladen: " + target.toStdString());
    Q_EMIT stateChanged();
}

void UpdateCheck::cancelDownload() {
    if (downloadReply_)
        downloadReply_->abort();
}

void UpdateCheck::install() {
#if defined(_WIN32)
    if (savedPath_.isEmpty() || !QFileInfo::exists(savedPath_)) {
        fail(QStringLiteral("write"), savedPath_);
        return;
    }
    // ShellExecute instead of CreateProcess: if the installer wants admin rights,
    // Windows asks instead of refusing to start it.
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(savedPath_))) {
        fail(QStringLiteral("start"), savedPath_);
        return;
    }
    log::info(kLog, "Installer gestartet, StyXmtr beendet sich");
    Q_EMIT quitForInstall();
#elif defined(__linux__)
    if (unpack_)
        return;
    if (savedPath_.isEmpty() || !QFileInfo::exists(savedPath_)) {
        fail(QStringLiteral("write"), savedPath_);
        return;
    }
    error_.clear();
    errorDetail_.clear();
    // Kept after StyXmtr exits: the helper works in it and removes it at the end.
    QTemporaryDir dir(QDir::tempPath() + QStringLiteral("/styxmtr-update-XXXXXX"));
    if (!dir.isValid()) {
        fail(QStringLiteral("unpack"), dir.errorString());
        return;
    }
    dir.setAutoRemove(false);
    workDir_ = dir.path();
    // Asynchronous: unpacking 170 MB takes a few seconds, the window stays alive.
    auto* tar = new QProcess(this);
    unpack_ = tar;
    connect(tar, &QProcess::finished, this, [this, tar](int code, QProcess::ExitStatus status) {
        tar->deleteLater();
        onUnpacked(code, status != QProcess::NormalExit);
    });
    connect(tar, &QProcess::errorOccurred, this, [this, tar](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            tar->deleteLater();
            onUnpacked(-1, true);
        }
    });
    log::info(kLog, "Entpacke " + savedPath_.toStdString() + " nach " + workDir_.toStdString());
    tar->start(QStringLiteral("tar"), {QStringLiteral("-xzf"), savedPath_, QStringLiteral("-C"), workDir_});
    Q_EMIT stateChanged();
#else
    showFolder();
#endif
}

void UpdateCheck::onUnpacked(int exitCode, bool crashed) {
    const QString why = unpack_ ? QString::fromLocal8Bit(unpack_->readAllStandardError()).trimmed() : QString();
    unpack_ = nullptr;
    const auto giveUp = [this](const QString& code, const QString& detail) {
        QDir(workDir_).removeRecursively();
        workDir_.clear();
        fail(code, detail);
    };
    const QString source = workDir_ + QStringLiteral("/StyXmtr");
    if (crashed || exitCode != 0) {
        giveUp(QStringLiteral("unpack"), why.isEmpty() ? QStringLiteral("tar: %1").arg(exitCode) : why);
        return;
    }
    if (!QFileInfo::exists(source + QStringLiteral("/install.sh"))) {
        giveUp(QStringLiteral("unpack"), QStringLiteral("StyXmtr/install.sh"));
        return;
    }
    // From the resource, so the running version decides how the new one is installed.
    const QString helper = workDir_ + QStringLiteral("/update_helper.sh");
    if (!QFile::copy(QStringLiteral(":/linux/update_helper.sh"), helper)) {
        giveUp(QStringLiteral("start"), helper);
        return;
    }
    const QStringList args{helper, QString::number(QCoreApplication::applicationPid()), workDir_};
    if (!QProcess::startDetached(QStringLiteral("bash"), args)) {
        giveUp(QStringLiteral("start"), QStringLiteral("bash ") + helper);
        return;
    }
    log::info(kLog, "Update-Helfer gestartet, StyXmtr beendet sich");
    Q_EMIT quitForInstall();
}

void UpdateCheck::showFolder() {
    const QString path = savedPath_.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)
                                              : QFileInfo(savedPath_).absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void UpdateCheck::fail(const QString& code, const QString& detail) {
    error_ = code;
    errorDetail_ = detail;
    checking_ = false;
    downloading_ = false;
    log::warning(kLog, "Neue Version: " + code.toStdString() + (detail.isEmpty() ? "" : " - " + detail.toStdString()));
    Q_EMIT stateChanged();
}

} // namespace styxmtr::app
