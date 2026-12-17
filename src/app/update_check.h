// New version on GitHub
//
// Queries the releases of github.com/DL1EGL/StyXmtr, compares the highest
// version with the own one and, on request, downloads the file for this
// platform into the Downloads folder:
//
//   Windows  StyXmtr-<v>-win64-setup.exe     "Install" starts the installer
//   macOS    StyXmtr-<v>-macos-arm64.zip     then shown in the Finder
//   Pi       StyXmtr-<v>-linux-arm64.tar.gz  "Install" unpacks and installs it
//   Linux PC StyXmtr-<v>-linux-x64.tar.gz    "Install" unpacks and installs it
//
// On Linux, "Install" unpacks the archive into a temporary folder and hands
// over to packaging/linux/update_helper.sh (resource :/linux): it waits until
// StyXmtr has exited, runs install.sh --update and starts the new version. If
// that needs the sudo password, it opens a terminal with the normal install.sh.
//
// All betas are marked as pre-release on GitHub. /releases/latest does not
// return them, so the list is fetched and the highest version taken from it.
// If GitHub has a SHA-256 for the file (field "digest"), it is verified.
//
// Without a network everything stays quiet: the footer only shows something if
// there is a newer version. Errors appear only on the "About" page, as a keyword
// (offline, http, parse, no_asset, write, checksum, unpack, start); the QML translates
// the text for it.
#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QFile>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <optional>

class QNetworkAccessManager;
class QNetworkReply;
class QProcess;

namespace styxmtr::app {

namespace updates {

inline constexpr const char* kReleasesApi = "https://api.github.com/repos/DL1EGL/StyXmtr/releases?per_page=20";
inline constexpr const char* kReleasesPage = "https://github.com/DL1EGL/StyXmtr/releases";

// "0.7.0b83" versus "v0.7.0b84": <0, 0, >0. A full release ranks above every
// beta of the same number. Whatever cannot be read is smaller than everything.
int compareVersions(const QString& a, const QString& b);

// File suffix for this platform, empty where there is none.
QString platformSuffix();

struct Release {
    QString version;      // without "v"
    QString pageUrl;      // html_url
    QString assetName;    // empty if there is no file for the platform
    QString assetUrl;     // browser_download_url
    qint64 assetSize = 0;
    QByteArray sha256;    // raw, empty without "digest"
};

// The highest version from the /releases response (drafts do not count), with
// the file ending in `suffix`. nullopt if the JSON does not fit or contains no
// version.
std::optional<Release> pickRelease(const QByteArray& json, const QString& suffix);

} // namespace updates

class UpdateCheck : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("UpdateCheck kommt aus Radio")

    // checking, checked, available, current, latest, page_url, asset_name,
    // asset_size, downloading, received, saved_path, can_install, unpacking, error
    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    // Check at startup (QSettings updates/auto_check, on by default).
    Q_PROPERTY(bool autoCheck READ autoCheck WRITE setAutoCheck NOTIFY autoCheckChanged)

public:
    explicit UpdateCheck(QObject* parent = nullptr);
    ~UpdateCheck() override;

    QVariantMap state() const;
    bool autoCheck() const;
    void setAutoCheck(bool on);

    // For tests: own version instead of STYXMTR_VERSION.
    void setCurrentVersion(const QString& version);

    Q_INVOKABLE void check();
    Q_INVOKABLE void download();
    Q_INVOKABLE void cancelDownload();
    // Windows: start the installer, StyXmtr then exits. Linux: unpack, hand over
    // to the update helper, then exit. macOS: show the folder.
    Q_INVOKABLE void install();
    Q_INVOKABLE void showFolder();

    // Called from main(): a few seconds after startup, if autoCheck is on.
    void checkSoonIfWanted();

Q_SIGNALS:
    void stateChanged();
    void autoCheckChanged();
    // install() has started the installer or the update helper, the program should exit.
    void quitForInstall();

private:
    void onListReady(QNetworkReply* reply);
    void onDownloadReady(QNetworkReply* reply);
    void onUnpacked(int exitCode, bool crashed);
    void fail(const QString& code, const QString& detail = {});
    QString targetPath() const;

    QNetworkAccessManager* net_ = nullptr;
    QPointer<QNetworkReply> listReply_;
    QPointer<QNetworkReply> downloadReply_;
    std::unique_ptr<QFile> file_;
    QCryptographicHash hash_{QCryptographicHash::Sha256};

    QString current_;
    std::optional<updates::Release> release_;
    bool checking_ = false;
    bool checked_ = false;
    bool downloading_ = false;
    qint64 received_ = 0;
    qint64 shownReceived_ = 0;
    QString savedPath_;
    // Linux: tar unpacking the archive into workDir_ (install()).
    QPointer<QProcess> unpack_;
    QString workDir_;
    QString error_;
    QString errorDetail_;
};

} // namespace styxmtr::app
