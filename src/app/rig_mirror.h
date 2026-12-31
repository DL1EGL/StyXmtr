// RigMirror: shows the state of the rig on rigmirror.de, live and public.
//
// One direction only: StyXmtr posts its state as JSON over HTTPS, nothing that comes
// back operates the rig. Off by default; the operator pairs the device with a code
// from the website and then switches it on.
//
// What goes out is an allowlist (snapshotOf). Whole maps of the rig are never passed
// on, because addresses, keys or callsigns may turn up in them. The callsign comes
// from the RigMirror account only.
//
// Only the latest state counts: one request at a time, no queue, growing pauses when
// the server does not answer. The network part runs in Qt's own network thread, so
// nothing here waits, except shutdown() for a moment at the very end.
//
// The key is made here and lies in a file of its own that only the user may read, not
// in StyXmtr.ini, which is meant to be copied and attached to bug reports. The server
// only ever gets its SHA-256 when pairing.
#pragma once

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <limits>
#include <optional>

class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;

namespace styxmtr::app {

namespace mirror {

// What the operator releases on top; all off by default.
struct Shares {
    bool power = false;
    bool temperatures = false;
    bool otherVfo = false;
};

// The values of the Radio a snapshot is made from.
struct Inputs {
    bool connected = false;
    bool iqPlayback = false;
    bool canTransmit = false;
    bool onAir = false;
    QString describe; // of the rig, tells a real receiver from a simulated one
    double frequencyHz = 0.0;
    double txFrequencyHz = 0.0;
    double snrDb = std::numeric_limits<double>::quiet_NaN();
    QString mode;
    QVariantMap band;
    QVariantMap vfo;
    QVariantMap rx;
    QVariantMap sMeter;
    QVariantMap beacon;
    QVariantMap txMeter;
    QVariantMap health;
};

struct Snapshot {
    // Why nothing is shown: "disconnected", "simulated", "playback" or "band"
    // (outside the five bands, or WFM). Empty = the state goes out.
    QString hidden;
    QJsonObject state;  // without the meters
    QJsonObject meters; // s, sPlusDb, snrDb
};

// The public key of the band of this frequency (qo100, 2m, 70cm, 23cm, 13cm), else empty.
QString publicBand(double hz);
Snapshot snapshotOf(const Inputs& in, const Shares& shares);

// "ab3 k7q" -> "AB3K7Q"; empty if it cannot be a code.
QString normalizedCode(const QString& typed);
// The key as it stands in the header, 64 lower-case hex digits, and what pairing sends.
QByteArray newKey();
QByteArray keyDigest(const QByteArray& key);

struct Timing {
    int tickMs = 100;
    int gapMs = 250;           // at most four messages a second
    int meterMs = 1'000;       // S-meter and S/N at most once a second
    int heartbeatMs = 5'000;   // without a change
    int silenceMs = 15'000;    // after this the server drops the device by itself
    int requestMs = 5'000;     // limit for one request
    int occupiedMs = 5'000;    // another sender is active: ask again
    int backoffFirstMs = 2'000;
    int backoffMaxMs = 60'000;
};

} // namespace mirror

class RigMirror : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("RigMirror kommt aus Radio")

    // False in public builds (CMake option STYXMTR_RIGMIRROR): nothing shown, read or sent.
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(bool paired READ paired NOTIFY changed)
    Q_PROPERTY(bool pairing READ pairing NOTIFY changed)
    Q_PROPERTY(QString callsign READ callsign NOTIFY changed)
    Q_PROPERTY(QString deviceName READ deviceName WRITE setDeviceName NOTIFY changed)
    // A keyword, the QML words it: off, unpaired, starting, online, disconnected,
    // simulated, playback, band, waiting, rejected, key, deleted, rate, offline, http.
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // Of the last pairing: code, unknown, rate, offline, http, file; empty = none.
    Q_PROPERTY(QString pairError READ pairError NOTIFY changed)
    // Unpaired without the server: the key still has to be revoked in the account.
    Q_PROPERTY(bool revokeByHand READ revokeByHand NOTIFY changed)
    Q_PROPERTY(bool sharePower READ sharePower WRITE setSharePower NOTIFY changed)
    Q_PROPERTY(bool shareTemperatures READ shareTemperatures WRITE setShareTemperatures NOTIFY changed)
    Q_PROPERTY(bool shareOtherVfo READ shareOtherVfo WRITE setShareOtherVfo NOTIFY changed)

public:
    using Source = std::function<mirror::Snapshot(const mirror::Shares&)>;

    RigMirror(Source source, const QString& keyFile, bool available = true, QObject* parent = nullptr);
    ~RigMirror() override;

    bool available() const { return available_; }
    bool enabled() const { return enabled_; }
    void setEnabled(bool on);
    bool paired() const { return !key_.isEmpty(); }
    bool pairing() const { return !pairReply_.isNull() || pairRetry_.isActive(); }
    QString callsign() const { return callsign_; }
    QString deviceName() const { return deviceName_; }
    void setDeviceName(const QString& name);
    QString state() const { return state_; }
    QString pairError() const { return pairError_; }
    bool revokeByHand() const { return revokeByHand_; }
    bool sharePower() const { return shares_.power; }
    void setSharePower(bool on) { setShare(shares_.power, on, "rigmirror/share_power"); }
    bool shareTemperatures() const { return shares_.temperatures; }
    void setShareTemperatures(bool on) { setShare(shares_.temperatures, on, "rigmirror/share_temperatures"); }
    bool shareOtherVfo() const { return shares_.otherVfo; }
    void setShareOtherVfo(bool on) { setShare(shares_.otherVfo, on, "rigmirror/share_other_vfo"); }

    Q_INVOKABLE void pair(const QString& code);
    Q_INVOKABLE void unpair();

    // At the end of the program, after the rig is closed: signs off and waits for the
    // answer, at most this long. Works without a running event loop.
    void shutdown(int timeoutMs = 1'000);

    // HTTPS only; plain http is accepted for this computer (tests, test server).
    bool setBaseUrl(const QUrl& url);
    void setTiming(const mirror::Timing& timing);

Q_SIGNALS:
    void changed();

private:
    void setShare(bool& share, bool on, const char* settingsKey);
    void setState(const QString& state);
    void run(); // start or stop the timer, as there is something to do
    void tick();
    void send(QJsonObject message, bool online);
    void answered(QNetworkReply* reply, bool online, const QJsonObject& state);
    void sendPair();
    void pairAnswered(QNetworkReply* reply);
    void backOff();
    QNetworkRequest request(const QString& path) const;
    QNetworkReply* post(const QNetworkRequest& request, const QByteArray& body);
    static void drop(QPointer<QNetworkReply>& reply);
    bool storeKey(const QByteArray& key);

    const bool available_;
    Source source_;
    QString keyFile_;
    QUrl base_;
    mirror::Timing timing_;
    mirror::Shares shares_;
    QNetworkAccessManager* net_ = nullptr;
    QTimer timer_;
    QElapsedTimer clock_;

    bool enabled_ = false;
    QByteArray key_;
    QString callsign_;
    QString deviceName_;
    QString state_;

    QString session_; // new at every start: tells two programs with the same key apart
    qint64 seq_ = 0;
    QPointer<QNetworkReply> reply_;
    bool halted_ = false;     // key refused or device deleted: silent until paired anew
    bool announced_ = false;  // the server may believe the device is online
    qint64 onlineAt_ = 0;     // last message with online: true
    qint64 notBefore_ = 0;
    int backoffMs_ = 0;
    std::optional<QJsonObject> sentState_; // nothing = send in any case
    std::optional<QJsonObject> refused_;   // the server could not read this one
    QJsonObject sentMeters_;
    QJsonObject meters_;
    std::optional<qint64> metersAt_;

    QPointer<QNetworkReply> pairReply_;
    QTimer pairRetry_;
    int pairTries_ = 0;
    QString pairCode_;
    QByteArray pairKey_; // kept for the same code: the answer may have been lost
    QString pairError_;
    bool revokeByHand_ = false;
};

} // namespace styxmtr::app
