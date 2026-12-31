#include "app/rig_mirror.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDeadlineTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QStringList>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "base/log.h"
#include "core/bands.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "styxmtr.rigmirror";
constexpr const char* kBaseUrl = "https://rigmirror.de";
constexpr int kPairTries = 3;
constexpr int kNameChars = 40;
// The amateur satellite segment QO-100 lies in; the rig itself tunes wider.
constexpr double kQo100BandLowHz = 10'450'000'000.0;
constexpr double kQo100BandHighHz = 10'500'000'000.0;

QByteArray randomHex(int bytes) {
    QByteArray raw(bytes, Qt::Uninitialized);
    for (char& byte : raw) {
        byte = char(QRandomGenerator::system()->bounded(256));
    }
    return raw.toHex();
}

double tenth(double value) {
    return std::round(value * 10.0) / 10.0;
}

std::optional<double> finite(const QVariantMap& map, const char* key) {
    const QVariant value = map.value(QLatin1String(key));
    bool ok = false;
    const double number = value.toDouble(&ok);
    return value.isValid() && ok && std::isfinite(number) ? std::optional(number) : std::nullopt;
}

void putTenth(QJsonObject& out, const char* name, std::optional<double> value) {
    if (value) {
        out.insert(QLatin1String(name), tenth(*value));
    }
}

void putWhole(QJsonObject& out, const char* name, std::optional<double> value) {
    if (value) {
        out.insert(QLatin1String(name), qint64(std::llround(*value)));
    }
}

bool loopback(const QUrl& url) {
    return url.host() == QLatin1String("localhost") || QHostAddress(url.host()).isLoopback();
}

// A request broken off is closed and has nothing to read.
QByteArray bodyOf(QNetworkReply* reply) {
    return reply->isOpen() ? reply->read(16 * 1024) : QByteArray();
}

int statusOf(const QNetworkReply* reply) {
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

// The short name of an error answer, only if it looks like one: it goes into the log.
std::string errorName(const QByteArray& body) {
    static const QRegularExpression name(QStringLiteral("^[A-Za-z0-9_.-]{1,40}$"));
    const QString text = QJsonDocument::fromJson(body).object().value(QStringLiteral("error")).toString();
    return name.match(text).hasMatch() ? " (" + text.toStdString() + ")" : std::string();
}

} // namespace

namespace mirror {

QString publicBand(double hz) {
    if (const auto band = bands::directBand(hz)) {
        return QString::fromStdString(band->key);
    }
    return hz >= kQo100BandLowHz && hz <= kQo100BandHighHz ? QStringLiteral("qo100") : QString();
}

Snapshot snapshotOf(const Inputs& in, const Shares& shares) {
    Snapshot out;
    const auto hidden = [&out](const char* why) {
        out.hidden = QLatin1String(why);
        return out;
    };
    if (!in.connected) {
        return hidden("disconnected");
    }
    // Named explicitly: whatever is unknown counts as simulated. The name alone does not
    // do, the simulated transponder calls itself "ADALM-Pluto synth:".
    static const QRegularExpression real(QStringLiteral("^(ADALM-Pluto |IioBackend\\()(ip|usb|local|serial):"));
    if (!real.match(in.describe).hasMatch()) {
        return hidden("simulated");
    }
    if (in.iqPlayback) {
        return hidden("playback");
    }
    static const QStringList modes = {QStringLiteral("USB"),  QStringLiteral("LSB"),    QStringLiteral("CW"),
                                      QStringLiteral("CW-R"), QStringLiteral("USB-D"),  QStringLiteral("LSB-D"),
                                      QStringLiteral("CW-D"), QStringLiteral("CW-R-D"), QStringLiteral("AM"),
                                      QStringLiteral("FM"),   QStringLiteral("RADE"),   QStringLiteral("RADE2")};
    const QString band = publicBand(in.frequencyHz);
    if (band.isEmpty() || in.band.value(QStringLiteral("band")).toString() != band || !modes.contains(in.mode)) {
        return hidden("band");
    }

    QJsonObject& s = out.state;
    s.insert(QStringLiteral("frequencyHz"), qint64(std::llround(in.frequencyHz)));
    s.insert(QStringLiteral("band"), band);
    s.insert(QStringLiteral("mode"), in.mode);
    s.insert(QStringLiteral("onAir"), in.onAir);

    const bool split = in.vfo.value(QStringLiteral("split")).toBool();
    const QString vfo = in.vfo.value(QStringLiteral("vfo")).toString();
    if (vfo == QLatin1String("a") || vfo == QLatin1String("b")) {
        s.insert(QStringLiteral("vfo"), vfo);
        s.insert(QStringLiteral("split"), split);
        const auto other = finite(in.vfo, vfo == QLatin1String("a") ? "freq_b_hz" : "freq_a_hz");
        if (shares.otherVfo && other && !publicBand(*other).isEmpty()) {
            putWhole(s, "otherVfoHz", other);
        }
    }
    // With split the transmit frequency is that of the other VFO.
    if (in.canTransmit && (!split || shares.otherVfo) && !publicBand(in.txFrequencyHz).isEmpty()) {
        s.insert(QStringLiteral("txFrequencyHz"), qint64(std::llround(in.txFrequencyHz)));
    }
    if (in.vfo.value(QStringLiteral("rit")).toBool()) {
        putWhole(s, "ritHz", finite(in.vfo, "rit_offset"));
    }
    if (in.vfo.value(QStringLiteral("xit")).toBool()) {
        putWhole(s, "xitHz", finite(in.vfo, "xit_offset"));
    }

    putWhole(s, "filterWidthHz", finite(in.rx, "filter_width"));
    const QString agc = in.rx.value(QStringLiteral("agc")).toString();
    if (agc == QLatin1String("off") || agc == QLatin1String("slow") || agc == QLatin1String("fast")) {
        s.insert(QStringLiteral("agc"), agc);
    }
    const QString nr = in.rx.value(QStringLiteral("nr_mode")).toString();
    if (!nr.isEmpty() && nr != QLatin1String("off")) {
        putWhole(s, "nr", finite(in.rx, "nr_level"));
    }
    if (in.rx.contains(QStringLiteral("auto_notch"))) {
        s.insert(QStringLiteral("autoNotch"), in.rx.value(QStringLiteral("auto_notch")).toBool());
    }
    if (band == QLatin1String("qo100")) {
        static const std::array<std::pair<const char*, const char*>, 3> locks = {
            {{"gelockt", "locked"}, {"verloren", "lost"}, {"suchend", "searching"}}};
        const QString lock = in.beacon.value(QStringLiteral("lock")).toString();
        for (const auto& [own, sent] : locks) {
            if (lock == QLatin1String(own)) {
                s.insert(QStringLiteral("beacon"), QLatin1String(sent));
            }
        }
    }

    if (shares.power && in.canTransmit) {
        putTenth(s, "powerDbm", finite(in.txMeter, "power_dbm"));
    }
    if (shares.temperatures) {
        putTenth(s, "fpgaTempC", finite(in.health, "fpga_temp_c"));
        putTenth(s, "rfTempC", finite(in.health, "rf_temp_c"));
    }

    if (const auto value = finite(in.sMeter, "s")) {
        putTenth(out.meters, "s", std::clamp(*value, 1.0, 9.0));
        putTenth(out.meters, "sPlusDb", std::max(0.0, finite(in.sMeter, "plus_db").value_or(0.0)));
    }
    if (std::isfinite(in.snrDb)) {
        putTenth(out.meters, "snrDb", in.snrDb);
    }
    return out;
}

QString normalizedCode(const QString& typed) {
    QString code = typed.toUpper();
    code.remove(QRegularExpression(QStringLiteral("[\\s-]")));
    static const QRegularExpression valid(QStringLiteral("^[A-HJ-NP-Z2-9]{6}$"));
    return valid.match(code).hasMatch() ? code : QString();
}

QByteArray newKey() {
    return randomHex(32);
}

QByteArray keyDigest(const QByteArray& key) {
    return QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex();
}

} // namespace mirror

RigMirror::RigMirror(Source source, const QString& keyFile, bool available, QObject* parent)
    : QObject(parent), available_(available), source_(std::move(source)), keyFile_(keyFile),
      base_(QString::fromLatin1(kBaseUrl)), net_(new QNetworkAccessManager(this)),
      session_(QString::fromLatin1(randomHex(16))) {
    clock_.start();
    timer_.setInterval(timing_.tickMs);
    connect(&timer_, &QTimer::timeout, this, &RigMirror::tick);
    pairRetry_.setSingleShot(true);
    connect(&pairRetry_, &QTimer::timeout, this, &RigMirror::sendPair);

    if (!available_) {
        return; // key file and settings stay as they are, for a build that has it
    }
    const QSettings settings;
    enabled_ = settings.value(QStringLiteral("rigmirror/enabled"), false).toBool();
    callsign_ = settings.value(QStringLiteral("rigmirror/callsign")).toString();
    deviceName_ = settings.value(QStringLiteral("rigmirror/name"), QStringLiteral("StyXmtr")).toString();
    shares_.power = settings.value(QStringLiteral("rigmirror/share_power"), false).toBool();
    shares_.temperatures = settings.value(QStringLiteral("rigmirror/share_temperatures"), false).toBool();
    shares_.otherVfo = settings.value(QStringLiteral("rigmirror/share_other_vfo"), false).toBool();

    QFile file(keyFile_);
    if (file.open(QIODevice::ReadOnly)) {
        static const QRegularExpression valid(QStringLiteral("^[0-9a-f]{64}$"));
        const QByteArray key = file.read(200).trimmed();
        if (valid.match(QString::fromLatin1(key)).hasMatch()) {
            key_ = key;
        } else {
            log::warning(kLog, "RigMirror: Schlüsseldatei unlesbar, bitte neu koppeln");
        }
    }
    enabled_ = enabled_ && paired();
    // A test server on this computer instead of the website.
    if (const QString test = qEnvironmentVariable("STYXMTR_RIGMIRROR_URL"); !test.isEmpty()) {
        if (const QUrl url(test); loopback(url)) {
            setBaseUrl(url);
        }
    }
    run();
}

RigMirror::~RigMirror() {
    drop(reply_);
    drop(pairReply_);
}

bool RigMirror::setBaseUrl(const QUrl& url) {
    if (url.scheme() != QLatin1String("https") && !(url.scheme() == QLatin1String("http") && loopback(url))) {
        return false;
    }
    base_ = url;
    return true;
}

void RigMirror::setTiming(const mirror::Timing& timing) {
    timing_ = timing;
    timer_.setInterval(timing_.tickMs);
}

void RigMirror::setState(const QString& state) {
    if (state_ == state) {
        return;
    }
    state_ = state;
    log::info(kLog, "RigMirror: " + state.toStdString());
    Q_EMIT changed();
}

void RigMirror::setEnabled(bool on) {
    if (on == enabled_ || (on && !paired())) {
        return; // without a key nothing is switched on in advance
    }
    enabled_ = on;
    QSettings().setValue(QStringLiteral("rigmirror/enabled"), on);
    if (state_ != QLatin1String("rate")) {
        notBefore_ = 0; // the operator does not wait for a pause to end
    }
    backoffMs_ = 0;
    halted_ = false;
    sentState_.reset();
    refused_.reset();
    run();
    Q_EMIT changed();
}

void RigMirror::setShare(bool& share, bool on, const char* settingsKey) {
    if (share == on) {
        return;
    }
    share = on;
    QSettings().setValue(QLatin1String(settingsKey), on);
    Q_EMIT changed();
}

void RigMirror::setDeviceName(const QString& name) {
    const QString wanted = name.simplified().left(kNameChars);
    if (wanted.isEmpty() || wanted == deviceName_) {
        Q_EMIT changed(); // the field shows what applies
        return;
    }
    deviceName_ = wanted;
    QSettings().setValue(QStringLiteral("rigmirror/name"), deviceName_);
    Q_EMIT changed();
}

void RigMirror::run() {
    if (!paired()) {
        timer_.stop();
        setState(QStringLiteral("unpaired"));
        return;
    }
    if (!enabled_) {
        setState(QStringLiteral("off"));
    } else if (!halted_) {
        setState(QStringLiteral("starting"));
    }
    // Switched off it still runs until the sign-off is through.
    if (!halted_ && (enabled_ || announced_)) {
        timer_.start();
    } else {
        timer_.stop();
    }
}

void RigMirror::tick() {
    const qint64 now = clock_.elapsed();
    if (reply_ || now < notBefore_) {
        return;
    }
    mirror::Snapshot snapshot;
    if (enabled_) {
        snapshot = source_(shares_);
    }
    if (!enabled_ || !snapshot.hidden.isEmpty()) {
        setState(enabled_ ? snapshot.hidden : QStringLiteral("off"));
        sentState_.reset();
        refused_.reset();
        if (announced_ && now - onlineAt_ > timing_.silenceMs) {
            announced_ = false; // the server has dropped the device by itself
        }
        if (announced_) {
            send({}, false);
        } else if (!enabled_) {
            timer_.stop();
        }
        return;
    }
    // The meters move all the time: a fresh value once a second, the held one in between.
    if (!metersAt_ || now - *metersAt_ >= timing_.meterMs) {
        meters_ = snapshot.meters;
        metersAt_ = now;
    }
    if (refused_) {
        if (*refused_ == snapshot.state) {
            return;
        }
        refused_.reset();
    }
    if (sentState_ && *sentState_ == snapshot.state && sentMeters_ == meters_ &&
        now - onlineAt_ < timing_.heartbeatMs) {
        return;
    }
    send(snapshot.state, true);
}

QNetworkRequest RigMirror::request(const QString& path) const {
    QUrl url = base_;
    url.setPath(path);
    QNetworkRequest out(url);
    out.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    out.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("StyXmtr/") + QStringLiteral(STYXMTR_VERSION));
    // The key must never reach another address.
    out.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    out.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    out.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    return out;
}

QNetworkReply* RigMirror::post(const QNetworkRequest& request, const QByteArray& body) {
    QNetworkReply* reply = net_->post(request, body);
    // A limit for the whole request; Qt's transfer timeout starts anew with every byte.
    QTimer::singleShot(timing_.requestMs, reply, &QNetworkReply::abort);
    return reply;
}

// Breaks a request off without hearing from it again.
void RigMirror::drop(QPointer<QNetworkReply>& reply) {
    if (QNetworkReply* old = reply.data()) {
        reply.clear();
        old->disconnect();
        old->abort();
        old->deleteLater();
    }
}

void RigMirror::send(QJsonObject message, bool online) {
    const QJsonObject state = message;
    const qint64 now = clock_.elapsed();
    if (online) {
        for (auto it = meters_.constBegin(); it != meters_.constEnd(); ++it) {
            message.insert(it.key(), it.value());
        }
        sentMeters_ = meters_;
        sentState_ = state;
        announced_ = true;
        onlineAt_ = now;
    }
    message.insert(QStringLiteral("app"), QStringLiteral("StyXmtr"));
    message.insert(QStringLiteral("version"), QStringLiteral(STYXMTR_VERSION));
    message.insert(QStringLiteral("session"), session_);
    message.insert(QStringLiteral("seq"), ++seq_);
    message.insert(QStringLiteral("online"), online);
    notBefore_ = now + timing_.gapMs;

    QNetworkRequest target = request(QStringLiteral("/api/v1/state"));
    target.setRawHeader("Authorization", "Bearer " + key_);
    QNetworkReply* reply = post(target, QJsonDocument(message).toJson(QJsonDocument::Compact));
    reply_ = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, online, state] { answered(reply, online, state); });
}

void RigMirror::backOff() {
    backoffMs_ = backoffMs_ == 0 ? timing_.backoffFirstMs : std::min(backoffMs_ * 2, timing_.backoffMaxMs);
    notBefore_ = clock_.elapsed() + backoffMs_;
}

void RigMirror::answered(QNetworkReply* reply, bool online, const QJsonObject& state) {
    reply->deleteLater();
    reply_.clear();
    const int status = statusOf(reply);
    if (status >= 200 && status < 300) {
        backoffMs_ = 0;
        if (online) {
            setState(enabled_ ? QStringLiteral("online") : QStringLiteral("off"));
        } else {
            announced_ = false;
        }
        return;
    }
    sentState_.reset();
    const std::string detail = "HTTP " + std::to_string(status) + errorName(bodyOf(reply));
    const auto report = [this, online](const char* what) {
        if (enabled_ && online) {
            setState(QLatin1String(what));
        }
    };
    switch (status) {
    case 400:
    case 422:
        log::warning(kLog, "RigMirror nimmt die Meldung nicht an: " + detail);
        if (online) {
            refused_ = state; // again only with a new state
        } else {
            announced_ = false;
        }
        report("rejected");
        return;
    case 401:
    case 410:
        log::warning(kLog, "RigMirror angehalten: " + detail);
        halted_ = true;
        announced_ = false;
        timer_.stop();
        if (enabled_) {
            setState(status == 401 ? QStringLiteral("key") : QStringLiteral("deleted"));
        }
        return;
    case 409:
        announced_ = false; // the device belongs to another sender at the moment
        notBefore_ = clock_.elapsed() + timing_.occupiedMs;
        report("waiting");
        return;
    case 429: {
        bool ok = false;
        const int seconds = reply->rawHeader("Retry-After").trimmed().toInt(&ok);
        notBefore_ = clock_.elapsed() + (ok ? qint64(std::clamp(seconds, 1, 3'600)) * 1'000 : timing_.backoffMaxMs);
        report("rate");
        return;
    }
    default:
        backOff();
        report(status == 0 ? "offline" : "http");
    }
}

// -- Pairing ------------------------------------------------------------------

void RigMirror::pair(const QString& typed) {
    if (!available_ || pairing()) {
        return;
    }
    pairError_.clear();
    revokeByHand_ = false;
    const QString code = mirror::normalizedCode(typed);
    if (code.isEmpty()) {
        pairError_ = QStringLiteral("code");
        Q_EMIT changed();
        return;
    }
    // The same code goes out with the same key: the answer may have been lost.
    if (code != pairCode_ || pairKey_.isEmpty()) {
        pairCode_ = code;
        pairKey_ = mirror::newKey();
    }
    pairTries_ = 0;
    sendPair();
}

void RigMirror::sendPair() {
    ++pairTries_;
    const QJsonObject message{{QStringLiteral("code"), pairCode_},
                              {QStringLiteral("name"), deviceName_},
                              {QStringLiteral("keySha256"), QString::fromLatin1(mirror::keyDigest(pairKey_))}};
    QNetworkReply* reply = post(request(QStringLiteral("/api/v1/pair")),
                                QJsonDocument(message).toJson(QJsonDocument::Compact));
    pairReply_ = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] { pairAnswered(reply); });
    Q_EMIT changed();
}

void RigMirror::pairAnswered(QNetworkReply* reply) {
    reply->deleteLater();
    pairReply_.clear();
    const int status = statusOf(reply);
    const QByteArray body = bodyOf(reply);
    if (status == 0 && pairTries_ < kPairTries) {
        pairRetry_.start(timing_.backoffFirstMs);
        Q_EMIT changed();
        return;
    }
    if (status == 200) {
        const QByteArray key = std::exchange(pairKey_, {});
        pairCode_.clear();
        if (!storeKey(key)) {
            pairError_ = QStringLiteral("file");
            Q_EMIT changed();
            return;
        }
        drop(reply_);
        key_ = key;
        static const QRegularExpression valid(QStringLiteral("^[A-Z0-9/]{3,15}$"));
        const QString callsign =
            QJsonDocument::fromJson(body).object().value(QStringLiteral("callsign")).toString().toUpper();
        callsign_ = valid.match(callsign).hasMatch() ? callsign : QString();
        QSettings().setValue(QStringLiteral("rigmirror/callsign"), callsign_);
        halted_ = false;
        announced_ = false;
        notBefore_ = 0;
        backoffMs_ = 0;
        sentState_.reset();
        refused_.reset();
        log::info(kLog, "RigMirror: gekoppelt");
        run();
        Q_EMIT changed();
        return;
    }
    log::warning(kLog, "RigMirror: Kopplung fehlgeschlagen, HTTP " + std::to_string(status) + errorName(body));
    pairError_ = status == 404   ? QStringLiteral("unknown")
                 : status == 429 ? QStringLiteral("rate")
                 : status == 0   ? QStringLiteral("offline")
                                 : QStringLiteral("http");
    Q_EMIT changed();
}

bool RigMirror::storeKey(const QByteArray& key) {
    constexpr auto kOwner = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
    QDir().mkpath(QFileInfo(keyFile_).absolutePath());
    QFile::remove(keyFile_); // an old file would keep its permissions
    QFile file(keyFile_);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate, kOwner)) {
        log::error(kLog, "RigMirror: Schlüsseldatei lässt sich nicht schreiben");
        return false;
    }
    file.setPermissions(kOwner);
    const bool written = file.write(key + "\n") == key.size() + 1 && file.flush();
    file.close();
    if (!written) {
        file.remove();
        log::error(kLog, "RigMirror: Schlüsseldatei lässt sich nicht schreiben");
    }
    return written;
}

void RigMirror::unpair() {
    if (!paired()) {
        return;
    }
    drop(reply_);
    QNetworkRequest target = request(QStringLiteral("/api/v1/unpair"));
    target.setRawHeader("Authorization", "Bearer " + key_);
    // The file goes in any case; without the server the operator revokes the key there.
    if (!QFile::remove(keyFile_) && QFile::exists(keyFile_)) {
        log::error(kLog, "RigMirror: Schlüsseldatei lässt sich nicht löschen");
    }
    key_.clear();
    callsign_.clear();
    announced_ = false;
    halted_ = false;
    enabled_ = false;
    QSettings settings;
    settings.remove(QStringLiteral("rigmirror/callsign"));
    settings.setValue(QStringLiteral("rigmirror/enabled"), false);
    run();
    Q_EMIT changed();

    QNetworkReply* reply = post(target, QByteArrayLiteral("{}"));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const int status = statusOf(reply);
        // 401 and 410: the key was no longer valid there anyway.
        if ((status >= 200 && status < 300) || status == 401 || status == 410) {
            log::info(kLog, "RigMirror: getrennt");
            return;
        }
        log::warning(kLog, "RigMirror: getrennt ohne Antwort des Servers, HTTP " + std::to_string(status));
        revokeByHand_ = true;
        Q_EMIT changed();
    });
}

void RigMirror::shutdown(int timeoutMs) {
    timer_.stop();
    pairRetry_.stop();
    drop(pairReply_);
    if (!announced_ || !paired() || halted_) {
        drop(reply_);
        return;
    }
    drop(reply_);
    enabled_ = false; // only for the rest of the program, the setting stays
    send({}, false);
    const QDeadlineTimer deadline(timeoutMs);
    while (reply_ && !deadline.hasExpired()) {
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents | QEventLoop::WaitForMoreEvents,
                                        int(std::max<qint64>(1, deadline.remainingTime())));
    }
    drop(reply_);
}

} // namespace styxmtr::app
