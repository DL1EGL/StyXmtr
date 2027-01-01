#include "app/web_kiwi.h"

#include <QDateTime>
#include <QNetworkRequest>
#include <QtEndian>

#include <algorithm>
#include <cmath>

namespace styxmtr::app::web {

namespace {

constexpr int kConnectMs = 10'000;
constexpr int kSilenceMs = 20'000;
constexpr int kKeepAliveMs = 5'000;
constexpr double kLowestHz = 10'000.0;
constexpr int kBins = 1024;
// What the web page of a KiwiSDR subtracts from the bytes of the waterfall as delivered.
constexpr double kWaterfallCalDb = -13.0;
// 13 lines per second, about as many as the chain of the Pluto computes; 4 would be 23.
constexpr int kWaterfallSpeed = 3;
constexpr std::uint8_t kFlagStereo = 0x08;
constexpr std::uint8_t kFlagCompressed = 0x10;

} // namespace

KiwiReceiver::KiwiReceiver(const QUrl& base, const QString& password, Events events)
    : base_(base), password_(password), events_(std::move(events)) {
    connect(&audio_, &QWebSocket::connected, this, [this] {
        open_ = true;
        audio_.sendTextMessage(authLine());
    });
    connect(&audio_, &QWebSocket::disconnected, this, &KiwiReceiver::onAudioGone);
    connect(&audio_, &QWebSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (!open_) {
            onAudioGone();
        }
    });
    connect(&audio_, &QWebSocket::binaryMessageReceived, this, &KiwiReceiver::onAudioMessage);
    connect(&waterfall_, &QWebSocket::connected, this, [this] { waterfall_.sendTextMessage(authLine()); });
    connect(&waterfall_, &QWebSocket::disconnected, this, [this] { waterfallReady_ = false; });
    connect(&waterfall_, &QWebSocket::binaryMessageReceived, this, &KiwiReceiver::onWaterfallMessage);

    keepAlive_.setInterval(kKeepAliveMs);
    connect(&keepAlive_, &QTimer::timeout, this, [this] {
        for (QWebSocket* socket : {&audio_, &waterfall_}) {
            if (socket->state() == QAbstractSocket::ConnectedState) {
                socket->sendTextMessage(QStringLiteral("SET keepalive"));
            }
        }
    });
    limit_.setSingleShot(true);
    connect(&limit_, &QTimer::timeout, this, [this] { fail(QStringLiteral("Der KiwiSDR antwortet nicht.")); });
    silence_.setSingleShot(true);
    silence_.setInterval(kSilenceMs);
    connect(&silence_, &QTimer::timeout, this, [this] { fail(QStringLiteral("Der KiwiSDR liefert nichts mehr.")); });
}

KiwiReceiver::~KiwiReceiver() {
    // Both at once: a KiwiSDR ends the audio when the waterfall closes.
    audio_.disconnect(this);
    waterfall_.disconnect(this);
    audio_.close();
    waterfall_.close();
}

QUrl KiwiReceiver::urlOf(const QString& channel) const {
    QUrl url = base_;
    url.setScheme(base_.scheme() == QLatin1String("https") ? QStringLiteral("wss") : QStringLiteral("ws"));
    url.setPath(
        QStringLiteral("%1/%2/%3").arg(oldPaths_ ? QString() : QStringLiteral("/kiwi")).arg(stamp_).arg(channel));
    return url;
}

// Encoded as its web page does it: a blank would end the password.
QString KiwiReceiver::authLine() const {
    return QStringLiteral("SET auth t=kiwi p=") + QString::fromLatin1(QUrl::toPercentEncoding(password_));
}

void KiwiReceiver::start() {
    stamp_ = QDateTime::currentSecsSinceEpoch();
    limit_.start(kConnectMs);
    connectAudio();
}

void KiwiReceiver::connectAudio() {
    QNetworkRequest request(urlOf(QStringLiteral("SND")));
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent());
    audio_.open(request);
}

void KiwiReceiver::onAudioGone() {
    if (failed_) {
        return;
    }
    if (!open_ && !oldPaths_) {
        oldPaths_ = true; // the firmware before the /kiwi/ paths
        QMetaObject::invokeMethod(this, [this] { connectAudio(); }, Qt::QueuedConnection);
        return;
    }
    if (!open_) {
        fail(QStringLiteral("Der KiwiSDR ist nicht erreichbar: %1").arg(audio_.errorString()));
    } else if (!ready_) {
        // Measured 11 Oct 2026: some turn away a second listener from the same address this way.
        fail(QStringLiteral("Der KiwiSDR trennt sofort wieder. Vielleicht ist von diesem Internetanschluss schon "
                            "jemand verbunden, ein anderer Rechner oder ein Browser."));
    } else {
        fail(QStringLiteral("Der KiwiSDR hat die Verbindung beendet. Viele begrenzen die Hörzeit."));
    }
}

void KiwiReceiver::fail(const QString& why) {
    if (failed_) {
        return;
    }
    failed_ = true;
    limit_.stop();
    silence_.stop();
    keepAlive_.stop();
    audio_.close();
    waterfall_.close();
    events_.failed(why);
}

void KiwiReceiver::onAudioMessage(const QByteArray& message) {
    if (ready_) {
        silence_.start();
    }
    if (message.startsWith("MSG")) {
        onAudioInfo(QString::fromUtf8(message.mid(3)).trimmed());
    } else if (message.startsWith("SND")) {
        onSound(message.mid(3));
    }
}

void KiwiReceiver::onAudioInfo(const QString& text) {
    for (const QString& item : text.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        const QString key = item.section(QLatin1Char('='), 0, 0);
        const QString value = item.section(QLatin1Char('='), 1);
        if (key == QLatin1String("too_busy")) {
            return fail(QStringLiteral("Am KiwiSDR sind alle Plätze belegt."));
        }
        if (key == QLatin1String("badp") && value != QLatin1String("0")) {
            return fail(password_.isEmpty() ? QStringLiteral("Der KiwiSDR verlangt ein Kennwort.")
                                            : QStringLiteral("Der KiwiSDR lehnt das Kennwort ab."));
        }
        if (key == QLatin1String("down") || key == QLatin1String("redirect")) {
            return fail(QStringLiteral("Der KiwiSDR ist gerade nicht verfügbar."));
        }
        if (key == QLatin1String("badp")) {
            authorized_ = true;
        } else if (key == QLatin1String("audio_rate")) {
            authorized_ = true; // old firmware never sends badp=0
            audio_.sendTextMessage(QStringLiteral("SET AR OK in=%1 out=44100").arg(value.toInt()));
        } else if (key == QLatin1String("sample_rate")) {
            rateHz_ = value.toDouble();
        }
    }
    // The sample rate comes before the refusals: only both together mean there is a place.
    if (ready_ || !authorized_ || !(rateHz_ >= 4'000.0 && rateHz_ <= 96'000.0)) {
        return;
    }
    ready_ = true;
    limit_.stop();
    silence_.start();
    keepAlive_.start();
    for (const char* line : {"SET ident_user=StyXmtr", "SET compression=0",
                             "SET agc=1 hang=0 thresh=-100 slope=6 decay=1000 manGain=50", "SET squelch=0 max=0"}) {
        audio_.sendTextMessage(QString::fromLatin1(line));
    }
    reportRange();
    tune(tuning_);
    events_.ready();
    openWaterfall();
}

void KiwiReceiver::reportRange() {
    const Range all{kLowestHz, bandwidthHz_};
    events_.ranges({all}, all);
}

void KiwiReceiver::tune(const Tuning& tuning) {
    tuning_ = tuning;
    if (!ready_ || failed_) {
        return;
    }
    audio_.sendTextMessage(QStringLiteral("SET mod=%1 low_cut=%2 high_cut=%3 freq=%4")
                               .arg(tuning.mod == "fm" ? QStringLiteral("nbfm") : QString::fromStdString(tuning.mod))
                               .arg(tuning.lowHz)
                               .arg(tuning.highHz)
                               .arg(tuning.hz / 1000.0, 0, 'f', 3));
}

void KiwiReceiver::onSound(const QByteArray& body) {
    constexpr qsizetype kHead = 7; // flags, number of the packet, S-meter
    if (body.size() <= kHead) {
        return;
    }
    const auto* data = reinterpret_cast<const std::uint8_t*>(body.constData());
    events_.level(0.1 * double(qFromBigEndian<quint16>(data + 5)) - 127.0);
    if ((data[0] & kFlagStereo) != 0) {
        return;
    }
    const std::size_t size = std::size_t(body.size() - kHead);
    std::vector<std::int16_t> pcm;
    if ((data[0] & kFlagCompressed) != 0) {
        codec_.decode(data + kHead, size, pcm);
    } else {
        pcm.resize(size / 2);
        for (std::size_t i = 0; i < pcm.size(); ++i) {
            pcm[i] = qFromBigEndian<qint16>(data + kHead + 2 * i);
        }
    }
    dsp::FVec audio(pcm.size());
    std::transform(pcm.begin(), pcm.end(), audio.begin(), [](std::int16_t v) { return float(v) / 32768.0F; });
    events_.audio(audio, rateHz_);
}

// -- Waterfall -------------------------------------------------------------------

void KiwiReceiver::openWaterfall() {
    QNetworkRequest request(urlOf(QStringLiteral("W/F")));
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent());
    waterfall_.open(request);
}

void KiwiReceiver::onWaterfallMessage(const QByteArray& message) {
    if (message.startsWith("MSG")) {
        for (const QByteArray& item : message.mid(3).split(' ')) {
            const qsizetype at = item.indexOf('=');
            const QByteArray key = at < 0 ? item : item.left(at);
            const QByteArray value = at < 0 ? QByteArray() : item.mid(at + 1);
            if (key == "too_busy" || (key == "badp" && value != "0")) {
                reportNoWaterfall(); // not closed here: that would end the audio too
            } else if (key == "rx_chan") {
                place_ = value.toInt();
            } else if (key == "wf_chans") {
                // Some have fewer waterfalls than places; the later places never get a line.
                if (place_ >= 0 && place_ >= value.toInt()) {
                    reportNoWaterfall();
                }
            } else if (key == "zoom_max") {
                zoomMax_ = std::clamp(value.toInt(), 0, 20);
            } else if (key == "bandwidth") {
                if (const double hz = value.toDouble(); hz > 1e5 && hz <= 1e9) {
                    bandwidthHz_ = hz;
                    reportRange();
                }
            } else if (key == "wf_setup") {
                setUpWaterfall();
            }
        }
        return;
    }
    constexpr qsizetype kHead = 3 + 1 + 12;
    if (!message.startsWith("W/F") || message.size() < kHead + kBins) {
        return;
    }
    setUpWaterfall(); // old firmware: the first line is the sign
    const auto* data = reinterpret_cast<const std::uint8_t*>(message.constData());
    const double start = double(qFromLittleEndian<quint32>(data + 4));
    const int zoom = int(qFromLittleEndian<quint32>(data + 8) & 0xFFFFU);
    Frame frame;
    frame.lowHz = start * bandwidthHz_ / (double(kBins) * std::exp2(zoomMax_));
    frame.highHz = frame.lowHz + bandwidthHz_ / std::exp2(std::clamp(zoom, 0, zoomMax_));
    frame.db.resize(kBins);
    for (int i = 0; i < kBins; ++i) {
        frame.db[std::size_t(i)] = double(data[kHead + i]) - 255.0 + kWaterfallCalDb;
    }
    events_.spectrum(std::move(frame));
}

void KiwiReceiver::reportNoWaterfall() {
    events_.notice(QStringLiteral("Dieser KiwiSDR hat gerade keinen Wasserfall frei, es gibt nur Ton. Später noch "
                                  "einmal verbinden kann helfen."));
}

void KiwiReceiver::setUpWaterfall() {
    if (waterfallReady_) {
        return;
    }
    waterfallReady_ = true;
    waterfall_.sendTextMessage(QStringLiteral("SET maxdb=0 mindb=-100"));
    waterfall_.sendTextMessage(QStringLiteral("SET wf_speed=%1").arg(kWaterfallSpeed));
    waterfall_.sendTextMessage(QStringLiteral("SET wf_comp=0"));
    zoomSent_.clear();
    sendZoom();
}

void KiwiReceiver::setView(const Range& view) {
    view_ = view;
    if (waterfallReady_) {
        sendZoom();
    }
}

// The narrowest step that still shows the whole part: each one halves the width.
void KiwiReceiver::sendZoom() {
    const double width = std::max(view_.highHz - view_.lowHz, 1.0);
    const int zoom = std::clamp(int(std::floor(std::log2(bandwidthHz_ / width) + 1e-9)), 0, zoomMax_);
    const QString line =
        QStringLiteral("SET zoom=%1 cf=%2").arg(zoom).arg((view_.lowHz + view_.highHz) / 2000.0, 0, 'f', 3);
    if (line != zoomSent_) {
        zoomSent_ = line;
        waterfall_.sendTextMessage(line);
    }
}

} // namespace styxmtr::app::web
