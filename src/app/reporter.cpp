#include "app/reporter.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QUrlQuery>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <utility>

#include "base/log.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "styxmtr.reporter";
constexpr const char* kBaseUrl = "https://logrunner.dl1egl.de/StyXmtr-Reporter";
// The narrowband transponder with its beacons, as the server takes it.
constexpr qint64 kLowHz = 10'489'500'000;
constexpr qint64 kHighHz = 10'490'000'000;
// Smaller changes are fine tuning and wait for the next regular report.
constexpr qint64 kSmallStepHz = 100;

QString randomHex(int bytes) {
    QByteArray raw(bytes, Qt::Uninitialized);
    for (char& byte : raw) {
        byte = char(QRandomGenerator::system()->bounded(256));
    }
    return QString::fromLatin1(raw.toHex());
}

bool loopback(const QUrl& url) {
    return url.host() == QLatin1String("localhost") || QHostAddress(url.host()).isLoopback();
}

bool moved(const report::Snapshot& a, const report::Snapshot& b) {
    return std::abs(a.hz - b.hz) >= kSmallStepHz || a.mode != b.mode || a.callsign != b.callsign;
}

} // namespace

namespace report {

Snapshot snapshotOf(const Inputs& in) {
    const auto hidden = [](const char* why) {
        Snapshot out;
        out.hidden = QLatin1String(why);
        return out;
    };
    if (!in.connected) {
        return hidden("disconnected");
    }
    // Named explicitly: whatever is unknown counts as simulated. The name alone does not
    // do, the simulated transponder calls itself "ADALM-Pluto synth:".
    static const QRegularExpression real(
        QStringLiteral("^(ADALM-Pluto (ip|usb|local|serial):|RTL-SDR |Airspy HF\\+ )"));
    if (!real.match(in.describe).hasMatch()) {
        return hidden("simulated");
    }
    if (in.iqPlayback) {
        return hidden("playback");
    }
    Snapshot out;
    // QTOC allows a suffix "-1", the website does not know it.
    out.callsign = in.callsign.trimmed().toUpper().section(QLatin1Char('-'), 0, 0);
    static const QRegularExpression call(QStringLiteral("^(?=.*[0-9])(?=.*[A-Z])[A-Z0-9]+(/[A-Z0-9]+){0,2}$"));
    if (!call.match(out.callsign).hasMatch()) {
        return hidden("callsign");
    }
    out.hz = std::llround(in.frequencyHz);
    if (out.hz < kLowHz || out.hz > kHighHz) {
        return hidden("band");
    }
    out.mode = in.mode;
    return out;
}

} // namespace report

Reporter::Reporter(Source source, QObject* parent)
    : QObject(parent), source_(std::move(source)), base_(QString::fromLatin1(kBaseUrl)),
      net_(new QNetworkAccessManager(this)), session_(randomHex(16)) {
    clock_.start();
    timer_.setInterval(timing_.tickMs);
    connect(&timer_, &QTimer::timeout, this, &Reporter::tick);

    const QSettings settings;
    noticed_ = settings.value(QStringLiteral("reporter/noticed"), false).toBool();
    // Without the confirmed note nothing becomes public, whatever the file says.
    enabled_ = noticed_ && settings.value(QStringLiteral("reporter/enabled"), false).toBool();
    // A test server on this computer instead of the website.
    if (const QUrl test(qEnvironmentVariable("STYXMTR_REPORTER_URL")); loopback(test)) {
        setBaseUrl(test);
    }
    if (enabled_) {
        setState(QStringLiteral("starting"));
        timer_.start();
    }
}

Reporter::~Reporter() {
    dropReply();
}

bool Reporter::setBaseUrl(const QUrl& url) {
    if (url.scheme() != QLatin1String("https") && !(url.scheme() == QLatin1String("http") && loopback(url))) {
        return false;
    }
    base_ = url;
    return true;
}

void Reporter::setTiming(const report::Timing& timing) {
    timing_ = timing;
    timer_.setInterval(timing_.tickMs);
}

void Reporter::setState(const QString& state) {
    if (state_ == state) {
        return;
    }
    state_ = state;
    log::info(kLog, "StyXmtr-Reporter: " + state.toStdString());
    Q_EMIT changed();
}

void Reporter::setNoticed(bool on) {
    if (on == noticed_) {
        return;
    }
    noticed_ = on;
    QSettings().setValue(QStringLiteral("reporter/noticed"), on);
    Q_EMIT changed();
}

void Reporter::setEnabled(bool on) {
    if (on == enabled_ || (on && !noticed_)) {
        return;
    }
    enabled_ = on;
    QSettings().setValue(QStringLiteral("reporter/enabled"), on);
    notBefore_ = 0; // the operator does not wait for a pause to end
    backoffMs_ = 0;
    watched_.reset();
    sent_.reset();
    refused_.reset();
    setState(on ? QStringLiteral("starting") : QStringLiteral("off"));
    timer_.start(); // switched off it still runs until the sign-off is through
    Q_EMIT changed();
}

void Reporter::tick() {
    const qint64 now = clock_.elapsed();
    if (reply_) {
        return;
    }
    const report::Snapshot current = enabled_ ? source_() : report::Snapshot{};
    if (!enabled_ || !current.hidden.isEmpty()) {
        setState(enabled_ ? current.hidden : QStringLiteral("off"));
        watched_.reset();
        sent_.reset();
        refused_.reset();
        signOffIfNeeded(now);
        return;
    }
    if (!watched_ || moved(*watched_, current)) {
        watched_ = current;
        restingSince_ = now;
    }
    if (refused_) {
        if (refusedCallsign_ ? refused_->callsign == current.callsign : !moved(*refused_, current)) {
            return;
        }
        refused_.reset();
    }
    if (now < quietUntil_) {
        setState(QStringLiteral("rate"));
        return;
    }
    if (!sent_ && backoffMs_ == 0) {
        setState(QStringLiteral("starting"));
    }
    if (now >= notBefore_ && due(current, now)) {
        sendReport(current, now);
    }
}

void Reporter::signOffIfNeeded(qint64 now) {
    if (announced_ && lastReportAt_ && now - *lastReportAt_ > timing_.keepMs) {
        announced_ = false; // the server has dropped the entry by itself
    }
    if (announced_) {
        if (now >= notBefore_) {
            sendOff();
        }
    } else if (!enabled_) {
        timer_.stop();
    }
}

bool Reporter::due(const report::Snapshot& current, qint64 now) const {
    const qint64 since = lastReportAt_ ? now - *lastReportAt_ : std::numeric_limits<qint64>::max();
    if (sent_ && since >= timing_.periodMs) {
        return true; // also while someone keeps turning the VFO
    }
    const bool news = !sent_ || moved(*sent_, current);
    return news && since >= timing_.gapMs && now - restingSince_ >= timing_.settleMs;
}

void Reporter::sendReport(const report::Snapshot& current, qint64 now) {
    sent_ = current;
    lastReportAt_ = now;
    announced_ = true; // from now on: the answer alone may get lost
    QUrlQuery fields;
    fields.addQueryItem(QStringLiteral("action"), QStringLiteral("report"));
    fields.addQueryItem(QStringLiteral("call"), current.callsign);
    fields.addQueryItem(QStringLiteral("hz"), QString::number(current.hz));
    fields.addQueryItem(QStringLiteral("mode"), current.mode);
    post(fields, true);
}

void Reporter::sendOff() {
    QUrlQuery fields;
    fields.addQueryItem(QStringLiteral("action"), QStringLiteral("off"));
    post(fields, false);
}

void Reporter::post(const QUrlQuery& fields, bool isReport) {
    QUrlQuery body = fields;
    body.addQueryItem(QStringLiteral("session"), session_);
    QUrl url = base_;
    url.setPath(url.path() + QStringLiteral("/api.php"));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("StyXmtr/") + QStringLiteral(STYXMTR_VERSION));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    QNetworkReply* reply = net_->post(request, body.toString(QUrl::FullyEncoded).toLatin1());
    // A limit for the whole request; Qt's transfer timeout starts anew with every byte.
    QTimer::singleShot(timing_.requestMs, reply, &QNetworkReply::abort);
    reply_ = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, isReport] { answered(reply, isReport); });
}

void Reporter::backOff() {
    backoffMs_ = backoffMs_ == 0 ? timing_.backoffFirstMs : std::min(backoffMs_ * 2, timing_.backoffMaxMs);
    notBefore_ = clock_.elapsed() + backoffMs_;
}

void Reporter::answered(QNetworkReply* reply, bool isReport) {
    reply->deleteLater();
    reply_.clear();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    // A request broken off is closed and has nothing to read.
    const QByteArray text = reply->isOpen() ? reply->read(256 * 1024) : QByteArray();
    const QJsonObject body = QJsonDocument::fromJson(text).object();
    // A login page of a hotspot also answers with 200, but not with this.
    const bool ours = body.value(QStringLiteral("v")).toInt() == 1;
    if (ours && status == 200) {
        backoffMs_ = 0;
        notBefore_ = 0;
        if (isReport) {
            reportedAt_ = QDateTime::fromString(body.value(QStringLiteral("now")).toString(), Qt::ISODate);
            if (enabled_) {
                setState(QStringLiteral("online"));
            }
            Q_EMIT changed();
        } else {
            announced_ = false;
        }
        return;
    }
    if (ours && (status == 400 || status == 403)) {
        if (isReport) {
            refusedWith(body.value(QStringLiteral("error")).toString());
        } else {
            announced_ = false; // trying again would not change the answer
        }
        return;
    }
    log::warning(kLog, "StyXmtr-Reporter: keine brauchbare Antwort, HTTP " + std::to_string(status));
    sent_.reset();
    if (status == 429) {
        quietUntil_ = clock_.elapsed() + timing_.backoffMaxMs;
        notBefore_ = quietUntil_; // the sign-off waits as well
        return;
    }
    backOff();
    if (enabled_ && isReport) {
        setState(status == 0 ? QStringLiteral("offline") : QStringLiteral("http"));
    }
}

void Reporter::refusedWith(const QString& reason) {
    refused_ = sent_;
    sent_.reset();
    refusedCallsign_ = reason == QLatin1String("blocked") || reason == QLatin1String("callsign");
    if (enabled_) {
        setState(refusedCallsign_ ? reason : QStringLiteral("rejected"));
    }
}

// Breaks a request off without hearing from it again.
void Reporter::dropReply() {
    if (QNetworkReply* old = reply_.data()) {
        reply_.clear();
        old->disconnect();
        old->abort();
        old->deleteLater();
    }
}

void Reporter::shutdown(int timeoutMs) {
    timer_.stop();
    enabled_ = false; // only for the rest of the program, the setting stays
    const QDeadlineTimer deadline(timeoutMs);
    const auto wait = [this, &deadline] {
        while (reply_ && !deadline.hasExpired()) {
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents | QEventLoop::WaitForMoreEvents,
                                            int(std::max<qint64>(1, deadline.remainingTime())));
        }
    };
    wait(); // a report under way must not arrive after the sign-off
    dropReply();
    if (announced_) {
        sendOff();
        wait();
        dropReply();
    }
}

} // namespace styxmtr::app
