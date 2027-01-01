#include "app/web_ubersdr.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QUrlQuery>
#include <QUuid>
#include <QtEndian>

#include <algorithm>
#include <cmath>

#include "base/log.h"
#include "dsp/zipread.h"
#include "zstddec.h"

namespace styxmtr::app::web {

namespace {

constexpr int kConnectMs = 20'000;
constexpr int kSilenceMs = 20'000;
constexpr int kKeepAliveMs = 30'000;
constexpr int kPaceMs = 120;
constexpr std::size_t kMostUnpacked = std::size_t(1) << 20;
constexpr int kMostBandwidthHz = 12'000; // more is refused

bool isGzip(const QByteArray& data) {
    return data.startsWith("\x1f\x8b");
}

// The messages of the server are packed with gzip, without the optional fields in its head.
QJsonObject controlOf(const QByteArray& message) {
    constexpr qsizetype kHead = 10;
    constexpr qsizetype kTail = 8;
    if (message.size() < kHead + kTail || message.at(3) != 0) {
        return {};
    }
    const auto plain = dsp::zipread::inflate(dsp::zipread::Bytes(message.begin() + kHead, message.end() - kTail),
                                             kMostUnpacked);
    return plain ? QJsonDocument::fromJson(
                       QByteArray(reinterpret_cast<const char*>(plain->data()), qsizetype(plain->size())))
                       .object()
                 : QJsonObject();
}

// The widths of a bin the server takes for a zoom; it rounds others, downwards too, and the
// edges of the view would be missing. Above them it takes any.
double zoomStep(double binHz) {
    for (const double step : {1.0, 2.0, 5.0, 10.0, 20.0, 50.0, 100.0, 200.0, 300.0, 500.0, 1e3, 2e3, 5e3}) {
        if (step >= binHz) {
            return step;
        }
    }
    return std::max(binHz, 7'500.0);
}

} // namespace

// -- Spectrum ------------------------------------------------------------------------

void UberSpectrum::configure(const QJsonObject& config) {
    const int count = config.value(QLatin1String("binCount")).toInt(count_);
    const double binHz = config.value(QLatin1String("binBandwidth")).toDouble(binHz_);
    if (count < 2 || count > 65'536 || !(binHz > 0.0)) {
        return;
    }
    if (count != count_) {
        bins_.clear();
    }
    count_ = count;
    binHz_ = binHz;
}

std::optional<Frame> UberSpectrum::decode(const QByteArray& message) {
    constexpr qsizetype kHead = 22;
    if (message.size() < kHead || !message.startsWith("SPEC") || binHz_ <= 0.0) {
        return std::nullopt;
    }
    const auto* data = reinterpret_cast<const std::uint8_t*>(message.constData());
    const auto level = [](std::uint8_t value) { return double(value) - 256.0; };
    if (data[5] == 3) {
        if (message.size() != kHead + count_) {
            return std::nullopt; // of the view before; the configuration decides
        }
        bins_.resize(std::size_t(count_));
        std::transform(data + kHead, data + message.size(), bins_.begin(), level);
    } else if (data[5] == 4 && !bins_.empty() && message.size() >= kHead + 2) {
        const qsizetype changes = qFromLittleEndian<quint16>(data + kHead);
        if (message.size() < kHead + 2 + 3 * changes) {
            return std::nullopt;
        }
        for (qsizetype i = 0; i < changes; ++i) {
            const auto* change = data + kHead + 2 + 3 * i;
            const std::size_t at = qFromLittleEndian<quint16>(change);
            if (at < bins_.size()) {
                bins_[at] = level(change[2]);
            }
        }
    } else {
        return std::nullopt;
    }
    const double centre = double(qFromLittleEndian<quint64>(data + 14));
    Frame frame{centre - widthHz() / 2.0, centre + widthHz() / 2.0, bins_};
    std::rotate(frame.db.begin(), frame.db.begin() + std::ptrdiff_t(frame.db.size() / 2), frame.db.end());
    return frame;
}

// -- Connection ----------------------------------------------------------------------

UberSdrReceiver::UberSdrReceiver(const QUrl& base, const QByteArray& description, const QString& password,
                                 Events events)
    : base_(base), password_(password), session_(QUuid::createUuid().toString(QUuid::WithoutBraces)),
      events_(std::move(events)) {
    const QJsonObject span =
        QJsonDocument::fromJson(description).object().value(QLatin1String("tuning_range")).toObject();
    const Range told{span.value(QLatin1String("min_frequency")).toDouble(),
                     span.value(QLatin1String("max_frequency")).toDouble()};
    if (told.lowHz > 0.0 && told.highHz > told.lowHz) {
        range_ = told;
    }
    connect(&audio_, &QWebSocket::disconnected, this, [this] {
        const QString said = !refusal_.isEmpty() ? refusal_ : audio_.closeReason();
        const QString why = ready_ ? QStringLiteral("UberSDR hat die Verbindung beendet. Viele begrenzen die Hörzeit.")
                                   : QStringLiteral("UberSDR trennt sofort wieder.");
        fail(said.isEmpty() ? why : why + QStringLiteral(" Meldung: %1").arg(said));
    });
    connect(&audio_, &QWebSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (!ready_ && refusal_.isEmpty()) {
            fail(QStringLiteral("UberSDR nimmt die Verbindung nicht an: %1").arg(audio_.errorString()));
        }
    });
    connect(&audio_, &QWebSocket::binaryMessageReceived, this, &UberSdrReceiver::onAudioMessage);
    connect(&audio_, &QWebSocket::textMessageReceived, this,
            [this](const QString& text) { onControl(QJsonDocument::fromJson(text.toUtf8()).object()); });
    connect(&spectrum_, &QWebSocket::binaryMessageReceived, this, &UberSdrReceiver::onSpectrumMessage);
    connect(&spectrum_, &QWebSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (!failed_) {
            events_.notice(QStringLiteral("UberSDR liefert keinen Wasserfall, es gibt nur Ton."));
        }
    });

    limit_.setSingleShot(true);
    connect(&limit_, &QTimer::timeout, this, [this] { fail(QStringLiteral("UberSDR antwortet nicht.")); });
    silence_.setSingleShot(true);
    silence_.setInterval(kSilenceMs);
    connect(&silence_, &QTimer::timeout, this, [this] { fail(QStringLiteral("UberSDR liefert nichts mehr.")); });
    keepAlive_.setInterval(kKeepAliveMs);
    connect(&keepAlive_, &QTimer::timeout, this, [this] {
        for (QWebSocket* socket : {&audio_, &spectrum_}) {
            if (socket->state() == QAbstractSocket::ConnectedState) {
                socket->sendTextMessage(QStringLiteral(R"({"type":"ping"})"));
            }
        }
    });
    pace_.setSingleShot(true);
    pace_.setInterval(kPaceMs);
    connect(&pace_, &QTimer::timeout, this, &UberSdrReceiver::sendPending);
}

UberSdrReceiver::~UberSdrReceiver() {
    audio_.disconnect(this);
    spectrum_.disconnect(this);
    spectrum_.close();
    audio_.close();
}

void UberSdrReceiver::fail(const QString& why) {
    if (failed_) {
        return;
    }
    failed_ = true;
    for (QTimer* timer : {&limit_, &silence_, &keepAlive_, &pace_}) {
        timer->stop();
    }
    spectrum_.close();
    audio_.close();
    events_.failed(why);
}

// First the question whether there is a place. Some want a check in the browser or only let in
// programs they know: that is for the operator of the receiver to decide, so it ends here.
void UberSdrReceiver::start() {
    limit_.start(kConnectMs);
    QUrl url = base_;
    url.setPath(base_.path() + QStringLiteral("/connection"));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QJsonObject body{{QStringLiteral("user_session_id"), session_}};
    if (!password_.isEmpty()) {
        body.insert(QStringLiteral("password"), password_);
    }
    QNetworkReply* reply = net_.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (failed_) {
            return;
        }
        const QJsonObject answer = QJsonDocument::fromJson(reply->readAll()).object();
        if (answer.value(QLatin1String("allowed")).toBool()) {
            openAudio();
            return;
        }
        const QString code = answer.value(QLatin1String("code")).toString();
        const QString reason = answer.value(QLatin1String("reason")).toString();
        if (code == QLatin1String("human_check_required")) {
            fail(QStringLiteral("Dieser UberSDR verlangt eine Prüfung im Browser. Programme lässt er nicht zu."));
        } else if (code == QLatin1String("program_not_approved")) {
            fail(QStringLiteral("Dieser UberSDR lässt nur Browser und freigegebene Programme zu."));
        } else if (reason.contains(QLatin1String("bypass password"))) {
            fail(QStringLiteral("UberSDR lehnt das Kennwort ab."));
        } else if (reason.contains(QLatin1String("requires a password"))) {
            fail(QStringLiteral("Dieser UberSDR verlangt ein Kennwort."));
        } else if (reason.startsWith(QLatin1String("Maximum unique users reached"))) {
            fail(QStringLiteral("An diesem UberSDR sind alle Plätze belegt."));
        } else {
            fail(QStringLiteral("UberSDR lehnt ab: %1").arg(reason.isEmpty() ? reply->errorString() : reason));
        }
    });
}

QUrl UberSdrReceiver::urlOf(const QString& path, const std::vector<std::pair<QString, QString>>& query) const {
    QUrl url = base_;
    url.setScheme(base_.scheme() == QLatin1String("https") ? QStringLiteral("wss") : QStringLiteral("ws"));
    url.setPath(base_.path() + path);
    QUrlQuery all;
    all.addQueryItem(QStringLiteral("user_session_id"), session_);
    for (const auto& [key, value] : query) {
        all.addQueryItem(key, value);
    }
    if (!password_.isEmpty()) { // the protocol wants it here once more
        all.addQueryItem(QStringLiteral("password"), QString::fromLatin1(QUrl::toPercentEncoding(password_)));
    }
    url.setQuery(all);
    return url;
}

QJsonObject UberSdrReceiver::demodulator() const {
    const auto limited = [](int hz) { return std::clamp(hz, -kMostBandwidthHz, kMostBandwidthHz); };
    return {{QStringLiteral("frequency"), qint64(std::llround(std::clamp(tuning_.hz, range_.lowHz, range_.highHz)))},
            {QStringLiteral("mode"), tuning_.mod == "fm" ? QStringLiteral("nfm") : QString::fromStdString(tuning_.mod)},
            {QStringLiteral("bandwidthLow"), limited(tuning_.lowHz)},
            {QStringLiteral("bandwidthHigh"), limited(tuning_.highHz)}};
}

void UberSdrReceiver::openAudio() {
    std::vector<std::pair<QString, QString>> query = {{QStringLiteral("format"), QStringLiteral("pcm-zstd")},
                                                      {QStringLiteral("version"), QStringLiteral("3")}};
    const QJsonObject now = demodulator();
    for (auto it = now.begin(); it != now.end(); ++it) {
        query.emplace_back(it.key(), it.value().toVariant().toString());
    }
    tuningSent_ = tuning_;
    QNetworkRequest request(urlOf(QStringLiteral("/ws"), query));
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent());
    audio_.open(request);
}

void UberSdrReceiver::onControl(const QJsonObject& message) {
    if (message.value(QLatin1String("type")).toString() == QLatin1String("error")) {
        refusal_ = message.value(QLatin1String("error")).toString();
        log::info(log::kRig, "UberSDR: " + refusal_.toStdString());
    }
}

// -- Audio ---------------------------------------------------------------------------

void UberSdrReceiver::onAudioMessage(const QByteArray& message) {
    if (isGzip(message)) {
        onControl(controlOf(message));
        return;
    }
    onSound(message);
}

void UberSdrReceiver::onSound(const QByteArray& packed) {
    std::vector<std::uint8_t> plain(kMostUnpacked);
    const std::size_t size = ZSTD_decompress(plain.data(), plain.size(), packed.constData(),
                                             std::size_t(packed.size()));
    if (ZSTD_isError(size) != 0) {
        return;
    }
    constexpr std::size_t kFull = 37;
    constexpr std::size_t kShort = 13;
    const auto* data = plain.data();
    std::size_t head = 0;
    if (size >= kFull && data[0] == 'C' && data[1] == 'P' && data[2] >= 2) { // now and then
        head = kFull;
        const double rate = qFromLittleEndian<quint32>(data + 20);
        if (rate >= 4'000.0 && rate <= 192'000.0) {
            rateHz_ = rate;
        }
        channels_ = std::clamp(int(data[24]), 1, 2);
        // While it tunes, the server has no value and says -999.
        if (const double level = qFromLittleEndian<float>(data + 25); level > -200.0 && level < 100.0) {
            events_.level(level);
        }
    } else if (size >= kShort && data[0] == 'M' && data[1] == 'P') {
        head = kShort;
    } else {
        return;
    }
    if (!ready_) {
        ready_ = true;
        limit_.stop();
        keepAlive_.start();
        events_.ranges({range_}, range_);
        events_.ready();
        openSpectrum();
    }
    silence_.start();
    const std::size_t step = 2 * std::size_t(channels_);
    dsp::FVec audio((size - head) / step);
    for (std::size_t i = 0; i < audio.size(); ++i) { // the left one of two
        audio[i] = float(qFromBigEndian<qint16>(data + head + step * i)) / 32768.0F;
    }
    events_.audio(audio, rateHz_);
}

// -- Commands ------------------------------------------------------------------------

void UberSdrReceiver::tune(const Tuning& tuning) {
    tuning_ = tuning;
    if (!pace_.isActive()) {
        sendPending();
    }
}

void UberSdrReceiver::setView(const Range& view) {
    view_ = view;
    if (!pace_.isActive()) {
        sendPending();
    }
}

void UberSdrReceiver::sendPending() {
    if (!ready_ || failed_) {
        return;
    }
    sendTuning();
    sendZoom();
}

void UberSdrReceiver::sendTuning() {
    if (tuningSent_ == tuning_) {
        return;
    }
    tuningSent_ = tuning_;
    QJsonObject message = demodulator();
    message.insert(QStringLiteral("type"), QStringLiteral("tune"));
    audio_.sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
    pace_.start();
}

void UberSdrReceiver::openSpectrum() {
    const double width = std::max(view_.highHz - view_.lowHz, 1.0);
    QNetworkRequest request(
        urlOf(QStringLiteral("/ws/user-spectrum"),
              {{QStringLiteral("mode"), QStringLiteral("binary8")},
               {QStringLiteral("frequency"), QString::number(std::llround((view_.lowHz + view_.highHz) / 2.0))},
               {QStringLiteral("bin_bandwidth"), QString::number(zoomStep(width / lines_.count()))}}));
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent());
    spectrum_.open(request);
}

void UberSdrReceiver::sendZoom() {
    if (spectrum_.state() != QAbstractSocket::ConnectedState) {
        return;
    }
    const double width = std::max(view_.highHz - view_.lowHz, 1.0);
    const double centre = std::clamp((view_.lowHz + view_.highHz) / 2.0, range_.lowHz, range_.highHz);
    const QJsonObject message{{QStringLiteral("type"), QStringLiteral("zoom")},
                              {QStringLiteral("frequency"), qint64(std::llround(centre))},
                              {QStringLiteral("binBandwidth"), zoomStep(width / lines_.count())}};
    if (message != zoomSent_) {
        zoomSent_ = message;
        spectrum_.sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
        pace_.start();
    }
}

void UberSdrReceiver::onSpectrumMessage(const QByteArray& message) {
    if (isGzip(message)) {
        const QJsonObject control = controlOf(message);
        if (control.value(QLatin1String("type")).toString() == QLatin1String("config")) {
            lines_.configure(control);
            if (!pace_.isActive()) {
                sendPending(); // the number of bins decides the step
            }
        } else if (control.contains(QLatin1String("error"))) {
            log::info(log::kRig,
                      "UberSDR, Spektrum: " + control.value(QLatin1String("error")).toString().toStdString());
        }
        return;
    }
    if (auto frame = lines_.decode(message)) {
        events_.spectrum(std::move(*frame));
    }
}

} // namespace styxmtr::app::web
