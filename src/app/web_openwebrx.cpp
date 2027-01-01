#include "app/web_openwebrx.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkRequest>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "base/log.h"

namespace styxmtr::app::web {

namespace {

// Some need more than 12 s until their receiver runs (measured 12 Oct 2026).
constexpr int kConnectMs = 30'000;
constexpr int kSilenceMs = 30'000;
constexpr double kRateHz = 12'000.0;
constexpr double kWideRateHz = 48'000.0;
constexpr double kEdgeShare = 0.05;
constexpr std::size_t kSpectrumPad = 10; // values in front of every ADPCM line
// The level is relative to full scale; this puts it roughly where dBm would be.
constexpr double kLevelOffsetDb = -50.0;
// The upper edge of the waterfall lies this much above the noise. Its noise lies anywhere,
// differently in every profile: the first lines after a change decide, then the scale stays.
constexpr double kAboveNoiseDb = 48.0;
constexpr int kLinesForNoise = 15;

Range narrowed(const Range& range) {
    const double edge = (range.highHz - range.lowHz) * kEdgeShare / 2.0;
    return {range.lowHz + edge, range.highHz - edge};
}

dsp::FVec toAudio(const std::vector<std::int16_t>& pcm) {
    dsp::FVec out(pcm.size());
    std::transform(pcm.begin(), pcm.end(), out.begin(), [](std::int16_t v) { return float(v) / 32768.0F; });
    return out;
}

} // namespace

QMap<QString, Range> profileRanges(const QByteArray& status) {
    QMap<QString, Range> out;
    const QJsonObject all = QJsonDocument::fromJson(status).object();
    for (const QJsonValue& sdr : all.value(QLatin1String("sdrs")).toArray()) {
        const QString name = sdr.toObject().value(QLatin1String("name")).toString();
        for (const QJsonValue& entry : sdr.toObject().value(QLatin1String("profiles")).toArray()) {
            const QJsonObject profile = entry.toObject();
            const double centre = profile.value(QLatin1String("center_freq")).toDouble();
            const double rate = profile.value(QLatin1String("sample_rate")).toDouble();
            if (centre > 0.0 && rate > 0.0) {
                out.insert((name + QLatin1Char(' ') + profile.value(QLatin1String("name")).toString()).trimmed(),
                           narrowed({centre - rate / 2.0, centre + rate / 2.0}));
            }
        }
    }
    return out;
}

OpenWebRxReceiver::OpenWebRxReceiver(const QUrl& base, const QByteArray& status, Events events)
    : base_(base), named_(profileRanges(status)), events_(std::move(events)) {
    connect(&socket_, &QWebSocket::connected, this, [this] {
        open_ = true;
        socket_.sendTextMessage(QStringLiteral("SERVER DE CLIENT client=openwebrx.js type=receiver"));
    });
    const auto gone = [this] {
        fail(ready_ ? QStringLiteral("OpenWebRX hat die Verbindung beendet.")
                    : QStringLiteral("OpenWebRX nimmt die Verbindung nicht an: %1").arg(socket_.errorString()));
    };
    connect(&socket_, &QWebSocket::disconnected, this, gone);
    connect(&socket_, &QWebSocket::errorOccurred, this, [this, gone](QAbstractSocket::SocketError) {
        if (!open_) {
            gone();
        }
    });
    connect(&socket_, &QWebSocket::textMessageReceived, this, &OpenWebRxReceiver::onText);
    connect(&socket_, &QWebSocket::binaryMessageReceived, this, &OpenWebRxReceiver::onBinary);
    limit_.setSingleShot(true);
    connect(&limit_, &QTimer::timeout, this, [this] { fail(QStringLiteral("OpenWebRX antwortet nicht.")); });
    silence_.setSingleShot(true);
    silence_.setInterval(kSilenceMs);
    connect(&silence_, &QTimer::timeout, this, [this] { fail(QStringLiteral("OpenWebRX liefert nichts mehr.")); });
}

OpenWebRxReceiver::~OpenWebRxReceiver() {
    socket_.disconnect(this);
    socket_.close();
}

void OpenWebRxReceiver::start() {
    QUrl url = base_;
    url.setScheme(base_.scheme() == QLatin1String("https") ? QStringLiteral("wss") : QStringLiteral("ws"));
    url.setPath(base_.path() + QStringLiteral("/ws/"));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent());
    limit_.start(kConnectMs);
    socket_.open(request);
}

void OpenWebRxReceiver::fail(const QString& why) {
    if (failed_) {
        return;
    }
    failed_ = true;
    limit_.stop();
    silence_.stop();
    socket_.close();
    events_.failed(why);
}

void OpenWebRxReceiver::send(const QJsonObject& message) {
    if (!failed_) {
        socket_.sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
    }
}

void OpenWebRxReceiver::startAudio() {
    send({{QStringLiteral("type"), QStringLiteral("dspcontrol")}, {QStringLiteral("action"), QStringLiteral("start")}});
}

void OpenWebRxReceiver::onText(const QString& text) {
    if (ready_) {
        silence_.start();
    }
    if (text.startsWith(QLatin1String("CLIENT DE SERVER"))) {
        send({{QStringLiteral("type"), QStringLiteral("connectionproperties")},
              {QStringLiteral("params"), QJsonObject{{QStringLiteral("output_rate"), int(kRateHz)},
                                                     {QStringLiteral("hd_output_rate"), int(kWideRateHz)}}}});
        startAudio();
        return;
    }
    const QJsonObject message = QJsonDocument::fromJson(text.toUtf8()).object();
    const QString type = message.value(QLatin1String("type")).toString();
    const QJsonValue value = message.value(QLatin1String("value"));
    if (type == QLatin1String("config")) {
        onConfig(value.toObject());
    } else if (type == QLatin1String("profiles")) {
        onProfiles(value.toArray());
    } else if (type == QLatin1String("smeter")) {
        events_.level(10.0 * std::log10(std::max(value.toDouble(), 1e-20)) + kLevelOffsetDb);
    } else if (type == QLatin1String("backoff")) {
        fail(QStringLiteral("An diesem OpenWebRX sind alle Plätze belegt."));
    } else if (type == QLatin1String("sdr_error")) {
        fail(QStringLiteral("OpenWebRX meldet: %1").arg(value.toString()));
    }
}

QString OpenWebRxReceiver::profileId() const {
    return config_.value(QLatin1String("sdr_id")).toVariant().toString() + QLatin1Char('|') +
           config_.value(QLatin1String("profile_id")).toVariant().toString();
}

std::optional<Range> OpenWebRxReceiver::window() const {
    const double centre = config_.value(QLatin1String("center_freq")).toDouble();
    const double rate = config_.value(QLatin1String("samp_rate")).toDouble();
    if (centre <= 0.0 || rate <= 0.0) {
        return std::nullopt;
    }
    return Range{centre - rate / 2.0, centre + rate / 2.0};
}

std::optional<Range> OpenWebRxReceiver::usable() const {
    const auto range = window();
    return range ? std::optional(narrowed(*range)) : std::nullopt;
}

// The configuration comes in parts, each with what has changed.
void OpenWebRxReceiver::onConfig(const QJsonObject& value) {
    const auto before = window();
    const QString profileBefore = profileId();
    for (auto it = value.begin(); it != value.end(); ++it) {
        config_.insert(it.key(), it.value());
    }
    const auto now = window();
    if (!now ||
        (before && before->lowHz == now->lowHz && before->highHz == now->highHz && profileBefore == profileId())) {
        return;
    }
    profiles_.insert(profileId(), *usable());
    linesSeen_ = 0;
    const bool wanted = !switchingTo_.isEmpty();
    switchingTo_.clear();
    reportRanges();
    if (wanted) {
        startAudio(); // another receiver: its audio has to be started anew
    }
    const double middle = config_.value(QLatin1String("center_freq")).toDouble() +
                          config_.value(QLatin1String("start_offset_freq")).toDouble();
    if (!ready_) {
        ready_ = true;
        limit_.stop();
        silence_.start();
        tuning_.hz = middle;
        events_.moved(middle);
        sendDemodulator();
        events_.ready();
        return;
    }
    if (usable()->contains(tuning_.hz)) {
        sendDemodulator();
    } else if (wanted) {
        retune(); // its name promised more than it covers: the next one
    } else {
        tuning_.hz = middle; // another listener chose this profile, it holds for all
        events_.moved(middle);
        sendDemodulator();
    }
}

void OpenWebRxReceiver::onProfiles(const QJsonArray& list) {
    names_.clear();
    for (const QJsonValue& entry : list) {
        const QString id = entry.toObject().value(QLatin1String("id")).toString();
        const QString name = entry.toObject().value(QLatin1String("name")).toString();
        if (id.isEmpty()) {
            continue;
        }
        names_.insert(id, name);
        if (profiles_.contains(id)) {
            continue;
        }
        if (named_.contains(name)) {
            profiles_.insert(id, named_.value(name));
        } else if (const auto range = rangeFromName(name)) {
            profiles_.insert(id, *range);
        }
    }
    reportRanges();
    if (ready_ && tuned_ && switchingTo_.isEmpty() && !usable()->contains(tuning_.hz)) {
        retune(); // the list comes seconds after the first tuning
    }
}

void OpenWebRxReceiver::reportRanges() {
    std::vector<Range> all;
    if (names_.isEmpty()) { // the list of the profiles follows; until then what /status.json says
        all.assign(named_.begin(), named_.end());
    }
    for (auto it = profiles_.begin(); it != profiles_.end(); ++it) {
        // A profile that is no longer offered cannot be chosen.
        if (names_.isEmpty() || names_.contains(it.key()) || it.key() == profileId()) {
            all.push_back(it.value());
        }
    }
    events_.ranges(std::move(all), window().value_or(Range{}));
}

void OpenWebRxReceiver::tune(const Tuning& tuning) {
    if (tuning.hz != tuning_.hz) {
        tried_.clear();
    }
    tuning_ = tuning;
    tuned_ = true;
    if (ready_) {
        retune();
    }
}

void OpenWebRxReceiver::retune() {
    if (usable()->contains(tuning_.hz)) {
        sendDemodulator();
        return;
    }
    if (!switchingTo_.isEmpty()) {
        return; // the answer to the last change decides
    }
    QString best;
    double width = 0.0;
    for (auto it = names_.begin(); it != names_.end(); ++it) {
        const auto range = profiles_.constFind(it.key());
        if (range == profiles_.constEnd() || !range->contains(tuning_.hz) || it.key() == profileId() ||
            tried_.contains(it.key())) {
            continue;
        }
        if (best.isEmpty() || range->highHz - range->lowHz < width) {
            best = it.key();
            width = range->highHz - range->lowHz;
        }
    }
    if (best.isEmpty()) {
        return;
    }
    switchingTo_ = best;
    tried_.insert(best);
    log::info(log::kRig, "OpenWebRX: wechselt zum Profil " + names_.value(best).toStdString());
    send({{QStringLiteral("type"), QStringLiteral("selectprofile")},
          {QStringLiteral("params"), QJsonObject{{QStringLiteral("profile"), best}}}});
}

void OpenWebRxReceiver::sendDemodulator() {
    const bool narrowFm = tuning_.mod == "fm";
    const double offset = tuning_.hz - config_.value(QLatin1String("center_freq")).toDouble();
    send({{QStringLiteral("type"), QStringLiteral("dspcontrol")},
          {QStringLiteral("params"),
           QJsonObject{{QStringLiteral("mod"), narrowFm ? QStringLiteral("nfm") : QString::fromStdString(tuning_.mod)},
                       {QStringLiteral("low_cut"), tuning_.lowHz},
                       {QStringLiteral("high_cut"), tuning_.highHz},
                       {QStringLiteral("squelch_level"), -150},
                       {QStringLiteral("offset_freq"), qint64(std::llround(offset))}}}});
}

void OpenWebRxReceiver::onBinary(const QByteArray& message) {
    if (ready_) {
        silence_.start();
    }
    if (message.size() < 2) {
        return;
    }
    const char kind = message.at(0);
    if (kind == 1) {
        onSpectrum(message.mid(1));
        return;
    }
    if (kind != 2 && kind != 4) { // the second decoder and other data
        return;
    }
    const auto* data = reinterpret_cast<const std::uint8_t*>(message.constData()) + 1;
    const std::size_t size = std::size_t(message.size() - 1);
    std::vector<std::int16_t> pcm;
    if (config_.value(QLatin1String("audio_compression")).toString() == QLatin1String("adpcm")) {
        (kind == 2 ? audio_ : wideAudio_).decode(data, size, pcm);
    } else {
        pcm.resize(size / 2);
        for (std::size_t i = 0; i < pcm.size(); ++i) {
            pcm[i] = qFromLittleEndian<qint16>(data + 2 * i);
        }
    }
    if (!pcm.empty()) {
        events_.audio(toAudio(pcm), kind == 2 ? kRateHz : kWideRateHz);
    }
}

void OpenWebRxReceiver::onSpectrum(const QByteArray& data) {
    const auto range = window();
    if (!range || !switchingTo_.isEmpty()) {
        return;
    }
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(data.constData());
    Frame frame{range->lowHz, range->highHz, {}};
    if (config_.value(QLatin1String("fft_compression")).toString() == QLatin1String("adpcm")) {
        ImaAdpcm codec; // every line begins anew
        std::vector<std::int16_t> values;
        codec.decode(bytes, std::size_t(data.size()), values);
        for (std::size_t i = kSpectrumPad; i < values.size(); ++i) {
            frame.db.push_back(double(values[i]) / 100.0);
        }
    } else {
        for (qsizetype i = 0; i + 4 <= data.size(); i += 4) {
            const float value = qFromLittleEndian<float>(bytes + i);
            frame.db.push_back(std::isfinite(value) ? double(value) : -200.0);
        }
    }
    if (frame.db.size() > 1) {
        if (linesSeen_ < kLinesForNoise) {
            dsp::DVec sorted = frame.db;
            const auto middle = sorted.begin() + std::ptrdiff_t(sorted.size() / 4);
            std::nth_element(sorted.begin(), middle, sorted.end());
            ++linesSeen_;
            referenceDb_ += (*middle + kAboveNoiseDb - referenceDb_) / linesSeen_; // their mean
        }
        events_.spectrum(std::move(frame));
    }
}

} // namespace styxmtr::app::web
