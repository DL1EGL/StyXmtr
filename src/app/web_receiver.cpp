#include "app/web_receiver.h"

#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTimer>
#include <QUrlQuery>

#include <algorithm>
#include <stdexcept>

#include "app/web_kiwi.h"
#include "app/web_openwebrx.h"
#include "app/web_ubersdr.h"

namespace styxmtr::app::web {

namespace {

constexpr int kKiwiPort = 8073;
constexpr qint64 kMostBytes = 2'000'000; // a page that never ends is not one of them

constexpr std::array<int, 89> kSteps = {
    7,    8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,   28,
    31,   34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,  118,
    130,  143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,  494,
    544,  598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878, 2066,
    2272, 2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr std::array<int, 8> kIndexSteps = {-1, -1, -1, -1, 2, 4, 6, 8};

QUrl plainBase(QUrl url) {
    url.setUserInfo({});
    url.setQuery(QString());
    url.setFragment({});
    QString path = url.path();
    while (path.endsWith(QLatin1Char('/'))) {
        path.chop(1);
    }
    url.setPath(path);
    return url;
}

QJsonObject jsonOf(const QByteArray& body) {
    return QJsonDocument::fromJson(body).object();
}

enum class Outcome { Answer, Nothing, Silent, Unreachable };

struct Page {
    Outcome outcome = Outcome::Nothing; // Nothing: an error page, such as 404
    QByteArray body;
    QUrl url; // after redirections
    QString error;
};

// Asks for one page. A KiwiSDR does not answer at all to a path it does not know.
Page fetch(QNetworkAccessManager& net, const QUrl& base, const QString& path, int timeoutMs) {
    QUrl url = base;
    url.setPath(base.path() + path);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent());
    QNetworkReply* reply = net.get(request);
    QEventLoop loop;
    bool late = false;
    bool tooLong = false;
    bool connected = false;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::requestSent, &loop, [&] { connected = true; });
    QObject::connect(reply, &QNetworkReply::downloadProgress, &loop, [&](qint64 got, qint64) {
        if (got > kMostBytes) {
            tooLong = true;
            reply->abort();
        }
    });
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
        late = true;
        reply->abort();
    });
    timer.start(timeoutMs);
    if (!reply->isFinished()) {
        loop.exec();
    }
    Page page;
    page.url = reply->url();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (!reply->isFinished()) { // the thread is ending
        page.outcome = Outcome::Unreachable;
        reply->abort();
    } else if (late) {
        page.outcome = connected ? Outcome::Silent : Outcome::Unreachable;
        page.error = QStringLiteral("keine Antwort");
    } else if (tooLong) {
        page.outcome = Outcome::Nothing;
    } else if (status >= 500 || status == 0) {
        page.outcome = Outcome::Unreachable;
        page.error = status != 0 ? QStringLiteral("HTTP %1").arg(status) : reply->errorString();
    } else if (reply->error() == QNetworkReply::NoError) {
        page.outcome = Outcome::Answer;
        page.body = reply->readAll();
    }
    reply->deleteLater();
    return page;
}

// Which program answers at this one address. Empty: none that is known, `why` says more.
std::optional<Found> detectAt(QNetworkAccessManager& net, const QUrl& typed, int timeoutMs, QString& why) {
    QUrl base = typed;
    const auto kiwi = [&](const QString& name) { return Found{Kind::Kiwi, base, name, {}}; };
    // First of all: the others answer to /VER at once with 404.
    const Page version = fetch(net, base, QStringLiteral("/VER"), timeoutMs);
    if (version.outcome == Outcome::Unreachable) {
        why = QStringLiteral("nicht erreichbar (%1)").arg(version.error);
        return std::nullopt;
    }
    if (version.outcome == Outcome::Silent) { // an old KiwiSDR
        const Page status = fetch(net, base, QStringLiteral("/status"), timeoutMs);
        if (status.outcome == Outcome::Answer && status.body.contains("KiwiSDR")) {
            return kiwi(QStringLiteral("KiwiSDR"));
        }
        why = QStringLiteral("antwortet nicht");
        return std::nullopt;
    }
    if (version.url.path().endsWith(QLatin1String("/VER")) && version.url.host() == typed.host()) {
        QUrl moved = version.url; // from http to https
        moved.setPath(moved.path().chopped(4));
        base = plainBase(moved);
    }
    if (const QJsonObject answer = jsonOf(version.body);
        answer.contains(QLatin1String("maj")) && answer.contains(QLatin1String("min"))) {
        return kiwi(QStringLiteral("KiwiSDR v%1.%2")
                        .arg(answer.value(QLatin1String("maj")).toVariant().toString(),
                             answer.value(QLatin1String("min")).toVariant().toString()));
    }
    // UberSDR has a /status.json as well, so it has to be told apart before.
    const Page description = fetch(net, base, QStringLiteral("/api/description"), timeoutMs);
    if (const QJsonObject answer = jsonOf(description.body);
        description.body.contains("UberSDR") ||
        (answer.contains(QLatin1String("public_uuid")) && answer.contains(QLatin1String("tuning_range")))) {
        return Found{Kind::UberSdr, base,
                     QStringLiteral("UberSDR %1").arg(answer.value(QLatin1String("version")).toString()).trimmed(),
                     description.body};
    }
    const Page status = fetch(net, base, QStringLiteral("/status.json"), timeoutMs);
    if (const QJsonObject answer = jsonOf(status.body);
        answer.contains(QLatin1String("receiver")) || answer.contains(QLatin1String("sdrs"))) {
        return Found{Kind::OpenWebRx, base,
                     QStringLiteral("OpenWebRX %1").arg(answer.value(QLatin1String("version")).toString()).trimmed(),
                     status.body};
    }
    const Page bands = fetch(net, base, QStringLiteral("/tmp/bandinfo.js"), timeoutMs);
    if (bands.body.contains("bandinfo")) {
        throw std::runtime_error("Dort läuft die WebSDR-Software von PA3FWM. Deren Autor erlaubt andere Programme "
                                 "nicht, StyXmtr empfängt nur über KiwiSDR, OpenWebRX und UberSDR.");
    }
    const Page old = fetch(net, base, QStringLiteral("/status"), timeoutMs);
    if (old.body.contains("KiwiSDR")) {
        return kiwi(QStringLiteral("KiwiSDR"));
    }
    why = QStringLiteral("weder KiwiSDR noch OpenWebRX oder UberSDR");
    return std::nullopt;
}

} // namespace

QString userAgent() {
    return QStringLiteral("StyXmtr/" STYXMTR_VERSION);
}

Address parseAddress(const QString& typed) {
    const QString text = typed.trimmed();
    const bool scheme = text.contains(QLatin1String("://"));
    QUrl url(scheme ? text : QStringLiteral("http://") + text);
    static const QStringList known = {QStringLiteral("http"), QStringLiteral("https")};
    if (url.scheme() == QLatin1String("ws")) {
        url.setScheme(QStringLiteral("http"));
    } else if (url.scheme() == QLatin1String("wss")) {
        url.setScheme(QStringLiteral("https"));
    }
    if (!url.isValid() || url.host().isEmpty() || !known.contains(url.scheme())) {
        throw std::invalid_argument("In \"" + withoutPassword(typed).toStdString() +
                                    "\" steckt keine Internetadresse.");
    }
    Address out;
    out.password = url.password(QUrl::FullyDecoded);
    if (const QUrlQuery query(url); query.hasQueryItem(QStringLiteral("pw"))) {
        out.password = query.queryItemValue(QStringLiteral("pw"), QUrl::FullyDecoded);
    }
    const QUrl base = plainBase(url);
    out.shown = base.port() > 0 ? QStringLiteral("%1:%2").arg(base.host()).arg(base.port()) : base.host();
    if (scheme || base.port() > 0) {
        out.candidates = {base};
        return out;
    }
    QUrl secure = base;
    secure.setScheme(QStringLiteral("https"));
    QUrl kiwi = base;
    kiwi.setPort(kKiwiPort);
    out.candidates = {secure, base, kiwi};
    return out;
}

QString withoutPassword(const QString& typed) {
    QString text = typed.trimmed();
    static const QRegularExpression user(QStringLiteral("^(\\w+://)?[^/@?#]*:[^/@?#]*@"));
    text.replace(user, QStringLiteral("\\1"));
    static const QRegularExpression query(QStringLiteral("([?&])pw=[^&#]*&?"));
    text.replace(query, QStringLiteral("\\1"));
    while (text.endsWith(QLatin1Char('?')) || text.endsWith(QLatin1Char('&'))) {
        text.chop(1);
    }
    return text;
}

Found detect(const Address& address, int timeoutMs) {
    QNetworkAccessManager net;
    QStringList reasons;
    for (const QUrl& candidate : address.candidates) {
        QString why;
        if (auto found = detectAt(net, candidate, timeoutMs, why)) {
            return *found;
        }
        reasons << QStringLiteral("%1: %2").arg(candidate.toString(), why);
    }
    throw std::runtime_error("Kein Web-SDR unter dieser Adresse. " + reasons.join(QStringLiteral("; ")).toStdString() +
                             ".");
}

std::unique_ptr<Receiver> makeReceiver(const Found& found, const QString& password, Events events) {
    if (found.kind == Kind::Kiwi) {
        return std::make_unique<KiwiReceiver>(found.base, password, std::move(events));
    }
    if (found.kind == Kind::UberSdr) {
        return std::make_unique<UberSdrReceiver>(found.base, found.status, password, std::move(events));
    }
    return std::make_unique<OpenWebRxReceiver>(found.base, found.status, std::move(events));
}

void ImaAdpcm::set(int index, int previous) {
    index_ = std::clamp(index, 0, int(kSteps.size()) - 1);
    previous_ = std::clamp(previous, -32768, 32767);
}

void ImaAdpcm::decode(const std::uint8_t* data, std::size_t size, std::vector<std::int16_t>& out) {
    out.reserve(out.size() + 2 * size);
    for (std::size_t i = 0; i < size; ++i) {
        for (const unsigned code : {unsigned(data[i]) & 0x0FU, unsigned(data[i]) >> 4U}) {
            const int step = kSteps[std::size_t(index_)];
            int diff = step >> 3;
            diff += (code & 1U) != 0 ? step >> 2 : 0;
            diff += (code & 2U) != 0 ? step >> 1 : 0;
            diff += (code & 4U) != 0 ? step : 0;
            set(index_ + kIndexSteps[code & 7U], (code & 8U) != 0 ? previous_ - diff : previous_ + diff);
            out.push_back(std::int16_t(previous_));
        }
    }
}

void SyncAdpcm::decode(const std::uint8_t* data, std::size_t size, std::vector<std::int16_t>& out) {
    constexpr std::array<std::uint8_t, 4> kMark = {'S', 'Y', 'N', 'C'};
    constexpr std::size_t kBlock = 1001;
    std::size_t i = 0;
    while (i < size) {
        if (phase_ == Phase::Mark) {
            have_ = data[i] == kMark[have_] ? have_ + 1 : (data[i] == kMark[0] ? 1 : 0);
            ++i;
            if (have_ == kMark.size()) {
                phase_ = Phase::State;
                have_ = 0;
            }
        } else if (phase_ == Phase::State) {
            state_[have_++] = data[i++];
            if (have_ == state_.size()) {
                const auto word = [this](std::size_t at) {
                    return int(std::int16_t(std::uint16_t(state_[at] | (state_[at + 1] << 8U))));
                };
                codec_.set(word(0), word(2));
                phase_ = Phase::Data;
                left_ = kBlock;
                have_ = 0;
            }
        } else {
            const std::size_t take = std::min(left_, size - i);
            codec_.decode(data + i, take, out);
            i += take;
            left_ -= take;
            if (left_ == 0) {
                phase_ = Phase::Mark;
            }
        }
    }
}

std::optional<Range> rangeFromName(const QString& name) {
    static const QString number = QStringLiteral("(\\d+(?:[.,]\\d+)?)");
    static const QRegularExpression span(number + QStringLiteral("\\s*(?:-|–|bis)\\s*") + number +
                                             QStringLiteral("\\s*([GMk])Hz"),
                                         QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression middle(QStringLiteral("\\(\\s*") + number + QStringLiteral("\\s*([GMk])Hz\\s*\\)"),
                                           QRegularExpression::CaseInsensitiveOption);
    const auto hz = [](QString value, const QString& unit) {
        const double factor = unit.toUpper() == QLatin1String("G")   ? 1e9
                              : unit.toUpper() == QLatin1String("M") ? 1e6
                                                                     : 1e3;
        return value.replace(QLatin1Char(','), QLatin1Char('.')).toDouble() * factor;
    };
    if (const auto m = span.match(name); m.hasMatch()) {
        const Range out{hz(m.captured(1), m.captured(3)), hz(m.captured(2), m.captured(3))};
        return out.lowHz < out.highHz ? std::optional(out) : std::nullopt;
    }
    if (const auto m = middle.match(name); m.hasMatch()) {
        const double at = hz(m.captured(1), m.captured(2));
        return Range{at - 1e6, at + 1e6};
    }
    return std::nullopt;
}

} // namespace styxmtr::app::web
