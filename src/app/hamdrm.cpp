#include "app/hamdrm.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QTimeZone>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <exception>
#include <iterator>
#include <optional>
#include <type_traits>
#include <utility>

#include "app/data_file.h"
#include "app/recorder.h"
#include "base/log.h"
#include "base/threads.h"
#include "dsp/hamdrm_bsr.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "styxmtr.hamdrm";

// Shorter transmissions go out without Reed-Solomon: EasyPal unpacks before the last
// segments are in and does not try again, so it often loses short ones (measured
// 23 Dec 2026). It leaves Reed-Solomon away for small pictures itself.
constexpr int kRsFromSegments = 45;

std::int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

QString extensionOf(sstvimage::Format format) {
    switch (format) {
    case sstvimage::Format::Jpeg:
        return QStringLiteral("jpg");
    case sstvimage::Format::Png:
        return QStringLiteral("png");
    case sstvimage::Format::Gif:
        return QStringLiteral("gif");
    case sstvimage::Format::Bmp:
        return QStringLiteral("bmp");
    case sstvimage::Format::Jpeg2000:
        return QStringLiteral("jp2");
    case sstvimage::Format::Avif:
        return QStringLiteral("avif");
    case sstvimage::Format::Unknown:
        break;
    }
    return {};
}

QString errorName(sstvimage::Error error) {
    switch (error) {
    case sstvimage::Error::None:
        return {};
    case sstvimage::Error::Unsupported:
        return QStringLiteral("unsupported");
    case sstvimage::Error::TooLarge:
        return QStringLiteral("tooLarge");
    case sstvimage::Error::NotAPicture:
    case sstvimage::Error::Damaged:
        break;
    }
    return QStringLiteral("damaged");
}

QVariantMap infoOf(const QString& path, bool partial, sstvimage::Error error, bool loading = false) {
    return {{QStringLiteral("path"), path},
            {QStringLiteral("partial"), partial},
            {QStringLiteral("error"), errorName(error)},
            {QStringLiteral("loading"), loading},
            {QStringLiteral("file"), !datafile::extensionOf(path).isEmpty()}};
}

QVariantMap ownInfo(bool partial) {
    QVariantMap info = infoOf({}, partial, sstvimage::Error::None);
    info[QStringLiteral("own")] = true;
    return info;
}

QStringList pictureFilters() {
    return {QStringLiteral("*.jp2"), QStringLiteral("*.jpg"), QStringLiteral("*.png"),
            QStringLiteral("*.gif"), QStringLiteral("*.bmp"), QStringLiteral("*.avif")};
}

// The entry for a file in the folder; time and callsign are read from its name.
QVariantMap entryOf(const QFileInfo& file) {
    static const QRegularExpression pattern(
        QStringLiteral("^(\\d{8}_\\d{6})UTC_\\d+kHz(?:_([A-Z0-9-]+?))?(?:\\.\\d+)?\\.\\w+$"));
    const QRegularExpressionMatch match = pattern.match(file.fileName());
    QDateTime utc = file.lastModified().toUTC();
    if (match.hasMatch()) {
        utc = QDateTime::fromString(match.captured(1), QStringLiteral("yyyyMMdd_HHmmss"));
        utc.setTimeZone(QTimeZone::UTC);
    }
    return {{QStringLiteral("path"), file.absoluteFilePath()},
            {QStringLiteral("name"), file.fileName()},
            {QStringLiteral("utc"), utc},
            {QStringLiteral("callsign"), match.captured(2)},
            {QStringLiteral("kind"), datafile::extensionOf(file.fileName()).toUpper()}};
}

constexpr QSize kThumbnailBox(180, 120); // 60 x 40 in the lists, sharp up to a scale of 300 %

constexpr double kQo100LowHz = 10'489.5e6;
constexpr double kQo100HighHz = 10'490.0e6;

bool onQo100(double hz) {
    return hz >= kQo100LowHz && hz <= kQo100HighHz;
}

QString settingKey(const QString& key) {
    return QStringLiteral("hamdrm/tx/") + key;
}

// Whether a value is one of those the panel offers.
bool allowed(const QString& key, const QVariant& value) {
    if (key == QLatin1String("mode")) {
        return QStringList{QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("E")}.contains(value.toString());
    }
    if (key == QLatin1String("quality")) {
        return QStringList{QStringLiteral("low"), QStringLiteral("normal"), QStringLiteral("high")}.contains(
            value.toString());
    }
    if (key == QLatin1String("khz")) {
        return value.toDouble() == 2.3 || value.toDouble() == 2.5;
    }
    const int number = value.toInt();
    if (key == QLatin1String("qam")) {
        return number == 4 || number == 16 || number == 64;
    }
    if (key == QLatin1String("rs")) {
        return number >= 0 && number <= 4;
    }
    return key == QLatin1String("size") && QList<int>{320, 480, 640, 800, 854, 960, 1'024, 1'280}.contains(number);
}

double bitsPerPixel(const QString& quality) {
    return quality == QLatin1String("low") ? 0.3 : quality == QLatin1String("high") ? 1.0 : 0.6;
}

// The name on the air: the own one, and four digits from content and settings.
// Receivers put segments together by a number made from the name, so the same
// picture in another size must not come under the same name.
std::string airName(const QString& path, const sstvimage::Prepared& file, const dsp::hamdrm::TxFormat& format) {
    QByteArray all(reinterpret_cast<const char*>(file.data.data()), qsizetype(file.data.size()));
    all += QByteArray::number(int(format.mode)) + ' ' + QByteArray::number(format.qam) + ' ' +
           QByteArray::number(format.bandwidthKhz) + ' ' + QByteArray::number(format.reedSolomon);
    const auto digits = QString::number(qChecksum(all), 16).rightJustified(4, QLatin1Char('0'));
    return (QFileInfo(path).completeBaseName().left(40) + QLatin1Char('-') + digits + QLatin1Char('.')).toStdString() +
           file.extension;
}

// Date and time as EasyPal names its messages. A new one each time, so that the
// receiver does not take it for the last message once more.
std::string messageName() {
    return QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyMMddHHmmss")).toStdString() + "-.txt";
}

// What goes on the air for a file of the list: the file as it is.
sstvimage::Prepared prepareFile(const QString& extension, const QByteArray& bytes) {
    sstvimage::Prepared out;
    out.data.assign(bytes.begin(), bytes.end());
    out.extension = extension.toStdString();
    if (!datafile::fits(extension, out.data)) {
        out.data.clear();
        out.error = sstvimage::Error::Unsupported;
    }
    return out;
}

} // namespace

HamDrm::HamDrm(QObject* parent) : QObject(parent) {
    pool_.setMaxThreadCount(1);
    thumbnailPool_.setMaxThreadCount(1);
    thumbnailPool_.setThreadPriority(QThread::LowPriority);
    // Not every station from 0 on: two that ask with the same number are taken for one.
    requestNumber_ = QRandomGenerator::global()->bounded(3);
    const QSettings settings;
    const auto read = [&](const char* key, auto& value) {
        const QVariant stored = settings.value(settingKey(QLatin1String(key)));
        if (stored.isValid() && allowed(QLatin1String(key), stored)) {
            value = stored.value<std::decay_t<decltype(value)>>();
        }
    };
    read("mode", format_.mode);
    read("qam", format_.qam);
    read("khz", format_.khz);
    read("rs", format_.rs);
    read("size", format_.size);
    read("quality", format_.quality);
    repeat_ = settings.value(QStringLiteral("hamdrm/repeat"), false).toBool();
    repeatMinutes_ = std::clamp(settings.value(QStringLiteral("hamdrm/repeatMinutes"), repeatMinutes_).toInt(), 1, 60);
    monitor_ = settings.value(QStringLiteral("hamdrm/monitor"), false).toBool();
    const QStringList paths = settings.value(QStringLiteral("hamdrm/sendFiles")).toStringList();
    const QStringList checked = settings.value(QStringLiteral("hamdrm/sendChecked")).toStringList();
    for (const QString& path : paths) {
        if (sendFiles_.size() < kMaxSendFiles) {
            sendFiles_ << QVariantMap{{QStringLiteral("path"), path},
                                      {QStringLiteral("name"), QFileInfo(path).fileName()},
                                      {QStringLiteral("checked"), checked.contains(path)}};
        }
    }
    progress_.setInterval(250);
    connect(&progress_, &QTimer::timeout, this, &HamDrm::showProgress);
    connect(this, &HamDrm::sendFilesChanged, this, &HamDrm::updateSendInfo);
    connect(this, &HamDrm::sendSettingsChanged, this, &HamDrm::updateSendInfo);
    connect(this, &HamDrm::sendSettingsChanged, this, &HamDrm::updateAdvice);
    setPicture({}, {});
    take({});
    finishSending({});
    updateAdvice();
}

HamDrm::~HamDrm() {
    ++sendRun_;
    stop();
    thumbnailPool_.clear();
    thumbnailPool_.waitForDone();
    pool_.waitForDone();
}

void HamDrm::setFolderSource(std::function<QString()> source) {
    folder_ = std::move(source);
    refresh();
}

QString HamDrm::pictureFolder() const {
    const QString base = folder_ ? folder_() : QString();
    return base.isEmpty() ? QString() : QDir(base).filePath(QStringLiteral("HamDRM"));
}

QString HamDrm::fileFolder() const {
    const QString pictures = pictureFolder();
    return pictures.isEmpty() ? QString() : QDir(pictures).filePath(QStringLiteral("Files"));
}

QString HamDrm::fileName(const QDateTime& utc, double frequencyHz, const QString& callsign, const QString& extension) {
    // The callsign comes from the air too.
    static const QRegularExpression foreign(QStringLiteral("[^A-Z0-9]+"));
    QString call = callsign.toUpper().replace(foreign, QStringLiteral("-")).left(12);
    while (call.startsWith(QLatin1Char('-'))) {
        call.remove(0, 1);
    }
    while (call.endsWith(QLatin1Char('-'))) {
        call.chop(1);
    }
    return Recorder::baseName(utc, frequencyHz) + (call.isEmpty() ? QString() : QLatin1Char('_') + call) +
           QLatin1Char('.') + extension;
}

void HamDrm::feed(const std::string& pcm) {
    if (!running_ || pcm.empty()) {
        return;
    }
    {
        const std::lock_guard lock(mutex_);
        const bool own = transmitting_ || nowMs() - txEndMs_ < std::int64_t(kAfterTxS * 1000);
        queue_.push_back({pcm, own, own && watched_});
        queuedBytes_ += pcm.size();
        const auto limit = std::size_t(kMaxBacklogS * kFeedRateHz * 2);
        while (queuedBytes_ > limit && queue_.size() > 1) {
            queuedBytes_ -= queue_.front().pcm.size();
            droppedS_ = droppedS_ + double(queue_.front().pcm.size()) / 2.0 / kFeedRateHz;
            queue_.pop_front();
        }
    }
    wake_.notify_one();
}

void HamDrm::setTransmitting(bool on) {
    if (!on && transmitting_) {
        txEndMs_ = nowMs();
    }
    if (on) {
        // Only HamDRM, only through the satellite. A request goes out because a picture
        // of another station is on the display with gaps: it stays there.
        const Station s = sender_.station ? sender_.station() : Station();
        watched_ = monitor_ && playing_ && job_ != Job::Request && onQo100(s.frequencyHz);
    }
    transmitting_ = on;
    autoAtMs_ = 0; // counted anew afterwards
    autoResendAtMs_ = 0;
}

void HamDrm::start() {
    if (running_) {
        return;
    }
    {
        const std::lock_guard lock(mutex_);
        queue_.clear();
        queuedBytes_ = 0;
        stopWanted_ = false;
    }
    droppedS_ = 0.0;
    showsOwn_ = false;
    running_ = true;
    worker_ = std::thread(&HamDrm::work, this);
    state_[QStringLiteral("rejected")] = QString();
    state_[QStringLiteral("error")] = QString();
    take({});
}

void HamDrm::stop() {
    {
        const std::lock_guard lock(mutex_);
        stopWanted_ = true;
    }
    wake_.notify_one();
    if (worker_.joinable()) {
        worker_.join();
    }
    finishMeasuring();
    autoAtMs_ = 0;
    autoResendAtMs_ = 0;
    state_[QStringLiteral("autoS")] = 0;
    state_[QStringLiteral("autoResendS")] = 0;
    if (running_.exchange(false)) {
        state_[QStringLiteral("running")] = false;
        state_[QStringLiteral("own")] = false;
        state_[QStringLiteral("signal")] = QStringLiteral("searching");
        Q_EMIT stateChanged();
    }
}

void HamDrm::work() {
    threads::nameCurrentThread("plutotrx-hamdrm");
    using Clock = std::chrono::steady_clock;
    // Counted in audio, so that a receiver catching up reports as often as one in time.
    constexpr std::size_t kReportEvery = kFeedRateHz / 4;
    // The picture so far at most once a second, and never more than a tenth of the time.
    constexpr Clock::duration kPictureEvery = std::chrono::seconds(1);
    try {
        dsp::hamdrm::Receiver receiver(kFeedRateHz);
        receiver.onFile([this](const dsp::hamdrm::File& file) {
            if (QString::fromStdString(file.name).startsWith(QLatin1String("bsr."), Qt::CaseInsensitive)) {
                QMetaObject::invokeMethod(this, [this, file] { takeRequest(file); }, Qt::QueuedConnection);
                return;
            }
            const sstvimage::Picture picture = sstvimage::decode(file.data);
            QString extension = extensionOf(picture.format); // from the content
            if (extension.isEmpty()) {
                const QString named = datafile::extensionOf(QString::fromStdString(file.name));
                extension = datafile::fits(named, file.data) ? named : QString();
            }
            QMetaObject::invokeMethod(
                this, [this, file, picture, extension] { takeFile(file, picture, extension); }, Qt::QueuedConnection);
        });
        // For the own transmission a new one each time, so that every one starts empty.
        std::unique_ptr<dsp::hamdrm::Receiver> monitor;
        struct Shown {
            int file = -1;
            std::size_t bytes = 0;
        };
        Shown shownOther;
        Shown shownOwn;
        std::vector<float> samples;
        bool wasOwn = false;
        std::size_t unreported = 0;
        Clock::time_point nextPicture{};
        while (true) {
            Chunk chunk;
            {
                std::unique_lock lock(mutex_);
                wake_.wait(lock, [this] { return stopWanted_ || !queue_.empty(); });
                if (stopWanted_) {
                    return;
                }
                chunk = std::move(queue_.front());
                queue_.pop_front();
                queuedBytes_ -= chunk.pcm.size();
            }
            if (chunk.own) {
                if (!wasOwn) {
                    receiver.reset(); // the signal is cut here; segments stay
                    monitor.reset();
                }
                wasOwn = true;
                if (!chunk.watched) {
                    continue;
                }
                if (!monitor) {
                    monitor = std::make_unique<dsp::hamdrm::Receiver>(kFeedRateHz);
                    monitor->onFile([this](const dsp::hamdrm::File& file) {
                        const sstvimage::Picture picture = sstvimage::decode(file.data);
                        QMetaObject::invokeMethod(
                            this, [this, picture] { takeOwnFile(picture); }, Qt::QueuedConnection);
                    });
                    shownOwn = {};
                }
            } else {
                wasOwn = false;
                monitor.reset();
            }
            dsp::hamdrm::Receiver& ear = chunk.own ? *monitor : receiver;
            Shown& shown = chunk.own ? shownOwn : shownOther;
            samples.resize(chunk.pcm.size() / 2);
            for (std::size_t i = 0; i < samples.size(); ++i) {
                std::int16_t value = 0;
                std::memcpy(&value, chunk.pcm.data() + 2 * i, 2);
                samples[i] = float(value) / 32'768.0F;
            }
            ear.feed(samples.data(), samples.size());

            unreported += samples.size();
            if (unreported < kReportEvery) {
                continue;
            }
            unreported = 0;
            Report report;
            report.own = chunk.own;
            report.status = ear.status();
            dsp::hamdrm::Progress progress = ear.progress();
            report.segments = std::move(progress.segments);
            report.gap = receiver.gap();
            if (report.status.transportId != shown.file && report.status.transportId >= 0) {
                shown.file = report.status.transportId;
                report.newFile = !report.status.fileDone;
                shown.bytes = 0;
            }
            if (progress.start.size() > shown.bytes && Clock::now() >= nextPicture) {
                const Clock::time_point begun = Clock::now();
                report.start = sstvimage::decodeStart(progress.start).image;
                shown.bytes = progress.start.size();
                const Clock::time_point ready = Clock::now();
                nextPicture = ready + std::max(kPictureEvery, 10 * (ready - begun));
            }
            QMetaObject::invokeMethod(this, [this, report] { take(report); }, Qt::QueuedConnection);
        }
    } catch (const std::exception& failure) {
        const QString why = QString::fromUtf8(failure.what());
        QMetaObject::invokeMethod(
            this,
            [this, why] {
                stop();
                state_[QStringLiteral("error")] = why;
                Q_EMIT stateChanged();
            },
            Qt::QueuedConnection);
    }
}

void HamDrm::take(const Report& report) {
    using State = dsp::hamdrm::Status::State;
    const dsp::hamdrm::Status& s = report.status;
    if (!running_) {
        showsOwn_ = false;
    } else if (report.own && !showsOwn_) {
        showsOwn_ = true;
        before_ = {picture_, pictureInfo_};
        setPicture({}, ownInfo(true));
    } else if (!report.own && showsOwn_) {
        leaveOwn(s.state == State::Receiving);
    }
    if (report.own && running_ && s.state == State::Receiving && s.qam > 0) {
        if (ownSnr_.empty()) {
            ownPower_ = sender_.station ? sender_.station().power : QString();
        }
        ownSnr_.push_back(s.snrDb);
    } else if (!report.own) {
        finishMeasuring();
    }
    state_[QStringLiteral("own")] = report.own;
    gap_ = report.gap;
    state_[QStringLiteral("missing")] = int(gap_.missing.size());
    updateAutoRequest(report);
    updateAutoResend(report);
    if (showsOwn_ && !report.own) {
        // Nothing new since: the result of the own transmission stays to be read.
        state_[QStringLiteral("signal")] = QStringLiteral("searching");
        state_[QStringLiteral("droppedS")] = droppedS_.load();
        Q_EMIT stateChanged();
        return;
    }
    QString segments;
    segments.reserve(qsizetype(report.segments.size()));
    for (const std::uint8_t there : report.segments) {
        segments += QLatin1Char(there != 0 ? '1' : '0');
    }
    state_[QStringLiteral("running")] = running_.load();
    state_[QStringLiteral("signal")] = !running_ || s.state == State::Searching ? QStringLiteral("searching")
                                       : s.state == State::Receiving            ? QStringLiteral("receiving")
                                                                                : QStringLiteral("ended");
    state_[QStringLiteral("mode")] = s.mode != '\0' ? QString(QLatin1Char(s.mode)) : QString();
    state_[QStringLiteral("bandwidthKhz")] = s.bandwidthKhz;
    state_[QStringLiteral("qam")] = s.qam;
    state_[QStringLiteral("highProtection")] = s.highProtection;
    state_[QStringLiteral("snrDb")] = s.snrDb;
    state_[QStringLiteral("offsetHz")] = s.offsetHz;
    state_[QStringLiteral("name")] = QString::fromStdString(s.name);
    state_[QStringLiteral("file")] = !datafile::extensionOf(QString::fromStdString(s.name)).isEmpty();
    state_[QStringLiteral("callsign")] = QString::fromLatin1(s.callsign.data(), qsizetype(s.callsign.size()));
    state_[QStringLiteral("received")] = s.segmentsReceived;
    state_[QStringLiteral("total")] = s.segmentsTotal;
    state_[QStringLiteral("done")] = s.fileDone;
    state_[QStringLiteral("segments")] = segments;
    state_[QStringLiteral("droppedS")] = droppedS_.load();
    if (report.own || report.newFile) {
        state_[QStringLiteral("path")] = QString();
    }
    const QVariantMap arriving = report.own ? ownInfo(true) : infoOf({}, true, sstvimage::Error::None);
    if (report.newFile) {
        state_[QStringLiteral("rejected")] = QString();
        setPicture({}, arriving);
    }
    // Whoever looks at an older picture keeps it until the next file begins.
    if (!report.start.isNull() && pictureInfo_.value(QStringLiteral("partial")).toBool()) {
        setPicture(report.start, arriving);
    }
    Q_EMIT stateChanged();
}

// Called with every report, four times a second. Asks for the missing segments once the
// transmission is over, the frequency still the same and the station free.
void HamDrm::updateAutoRequest(const Report& report) {
    const auto pending = [this](std::int64_t at) {
        autoAtMs_ = at;
        state_[QStringLiteral("autoS")] = at == 0 ? 0 : int(std::max<std::int64_t>(1, (at - nowMs() + 999) / 1'000));
    };
    const Station s = sender_.station ? sender_.station() : Station();
    const bool receiving = report.status.state == dsp::hamdrm::Status::State::Receiving;
    if (receiving && !report.own) {
        autoHz_ = s.frequencyHz;
    }
    const std::array<int, 3> picture{gap_.transportId, gap_.segmentBytes, gap_.segmentsTotal};
    if (!gap_.missing.empty() && picture != autoPicture_) {
        autoPicture_ = picture;
        autoCount_ = 0;
        autoNotBeforeMs_ = 0;
    }
    const QString phase = sending_.value(QStringLiteral("phase")).toString();
    if (!autoRequest_ || !running_ || report.own || receiving || transmitting_ || gap_.missing.empty() ||
        autoCount_ >= kMaxAutoRequests || std::abs(s.frequencyHz - autoHz_) > kAutoToleranceHz ||
        !problem().isEmpty() || (!phase.isEmpty() && phase != QLatin1String("waiting"))) {
        pending(0);
        return;
    }
    const std::int64_t now = nowMs();
    if (gap_.missing.size() == autoMissing_ && now < autoNotBeforeMs_) {
        pending(0); // nothing new came since the last request
        return;
    }
    if (autoAtMs_ == 0) {
        const double wait = autoTiming_.waitS + autoTiming_.spreadS * QRandomGenerator::global()->generateDouble();
        pending(now + std::int64_t(wait * 1'000.0));
        return;
    }
    pending(autoAtMs_);
    if (now >= autoAtMs_) {
        pending(0);
        ++autoCount_;
        log::info(kLog, "Fehlende Segmente automatisch angefordert, " + std::to_string(autoCount_) + ". Mal");
        requestMissing();
    }
}

void HamDrm::setAutoRequest(bool on) {
    if (on == autoRequest_) {
        return;
    }
    autoRequest_ = on;
    autoAtMs_ = 0;
    autoCount_ = 0;
    state_[QStringLiteral("autoS")] = 0;
    Q_EMIT autoRequestChanged();
    Q_EMIT stateChanged();
}

void HamDrm::cancelAutoRequest() {
    autoAtMs_ = 0;
    autoCount_ = kMaxAutoRequests;
    state_[QStringLiteral("autoS")] = 0;
    Q_EMIT stateChanged();
}

// Called with every report, too. Sends requested segments again once nobody is heard any
// more, the frequency still the one of the picture and the station free.
void HamDrm::updateAutoResend(const Report& report) {
    const auto pending = [this](std::int64_t at) {
        autoResendAtMs_ = at;
        state_[QStringLiteral("autoResendS")] = at == 0 ? 0
                                                        : int(std::max<std::int64_t>(1, (at - nowMs() + 999) / 1'000));
    };
    const Station s = sender_.station ? sender_.station() : Station();
    const auto wanted = std::find_if(sent_.begin(), sent_.end(), [&](const Sent& sent) {
        return !sent.missing.empty() && sent.autoResends < kMaxAutoResends &&
               std::abs(s.frequencyHz - sent.frequencyHz) <= kAutoToleranceHz;
    });
    const QString phase = sending_.value(QStringLiteral("phase")).toString();
    if (!autoResend_ || !running_ || report.own || report.status.state == dsp::hamdrm::Status::State::Receiving ||
        transmitting_ || wanted == sent_.end() || !problem().isEmpty() ||
        (!phase.isEmpty() && phase != QLatin1String("waiting"))) {
        pending(0);
        return;
    }
    const std::int64_t now = nowMs();
    pending(autoResendAtMs_ == 0 ? now + std::int64_t(autoTiming_.resendS * 1'000.0) : autoResendAtMs_);
    if (now >= autoResendAtMs_) {
        pending(0);
        ++wanted->autoResends;
        log::info(kLog, "Segmente automatisch nachgesendet, " + std::to_string(wanted->autoResends) + ". Mal");
        resend(*wanted);
    }
}

void HamDrm::setAutoResend(bool on) {
    if (on == autoResend_) {
        return;
    }
    autoResend_ = on;
    autoResendAtMs_ = 0;
    for (Sent& sent : sent_) {
        sent.autoResends = 0;
    }
    state_[QStringLiteral("autoResendS")] = 0;
    Q_EMIT autoResendChanged();
    Q_EMIT stateChanged();
}

void HamDrm::cancelAutoResend() {
    autoResendAtMs_ = 0;
    for (Sent& sent : sent_) {
        if (!sent.missing.empty()) {
            sent.autoResends = kMaxAutoResends;
        }
    }
    state_[QStringLiteral("autoResendS")] = 0;
    Q_EMIT stateChanged();
}

// The own transmission is over. Its result stays on the display until another station is
// heard, unless a picture with gaps was there before: that one comes back at once.
void HamDrm::leaveOwn(bool receiving) {
    if (!receiving && gap_.missing.empty()) {
        return;
    }
    showsOwn_ = false;
    if (pictureInfo_.value(QStringLiteral("own")).toBool()) { // otherwise one from the list was chosen
        setPicture(before_.picture, before_.info);
    }
    before_ = {};
}

// Complete, only to look at. A file or a message has no picture.
// The own transmission is over: its median S/N counts from now on.
void HamDrm::finishMeasuring() {
    constexpr std::size_t kEnough = 8; // two seconds
    std::vector<double> all = std::exchange(ownSnr_, {});
    if (all.size() < kEnough) {
        return;
    }
    const auto middle = all.begin() + std::ptrdiff_t(all.size() / 2);
    std::nth_element(all.begin(), middle, all.end());
    measuredDb_ = *middle;
    measuredAt_ = QDateTime::currentDateTimeUtc();
    measuredPower_ = ownPower_;
    updateAdvice();
}

HamDrm::Advice HamDrm::adviseFor(double snrDb) {
    // Enough for 95 % of the frames with white noise (measured 23 Dec 2026).
    constexpr double k4 = 5.0 + kReserveDb;
    constexpr double k16 = 11.0 + kReserveDb;
    constexpr double k64 = 16.0 + kReserveDb;
    if (snrDb >= k64) {
        return {64, 1, false, 0, 0.0};
    }
    if (snrDb >= k16) {
        return {16, 1, false, 64, k64 - snrDb};
    }
    const bool weak = snrDb < k4;
    return {4, weak ? 2 : 1, weak, 16, k16 - snrDb};
}

// With another power or band the measured S/N says nothing any more.
void HamDrm::updateAdvice() {
    const Station s = sender_.station ? sender_.station() : Station();
    const bool here = onQo100(s.frequencyHz);
    if (measuredAt_.isValid() && (!here || s.power != measuredPower_)) {
        measuredAt_ = {};
    }
    QVariantMap now{{QStringLiteral("state"), here ? QStringLiteral("unknown") : QString()}};
    if (measuredAt_.isValid()) {
        const Advice a = adviseFor(measuredDb_);
        now = {
            {QStringLiteral("state"), QStringLiteral("known")},
            {QStringLiteral("snrDb"), measuredDb_},
            {QStringLiteral("utc"), measuredAt_},
            {QStringLiteral("mode"), QStringLiteral("A")},
            {QStringLiteral("qam"), a.qam},
            {QStringLiteral("rs"), a.rs},
            {QStringLiteral("fits"), format_.mode == QLatin1String("A") && format_.qam == a.qam && format_.rs == a.rs},
            {QStringLiteral("weak"), a.weak},
            {QStringLiteral("nextQam"), a.nextQam},
            {QStringLiteral("missingDb"), a.missingDb}};
    }
    if (now != advice_) {
        advice_ = now;
        Q_EMIT adviceChanged();
    }
}

void HamDrm::applyAdvice() {
    const QVariantMap wanted = advice_; // changes with every value set
    if (wanted.value(QStringLiteral("state")) == QLatin1String("known")) {
        for (const char* key : {"mode", "qam", "rs"}) {
            setTxFormat(QLatin1String(key), wanted.value(QLatin1String(key)));
        }
    }
}

void HamDrm::takeOwnFile(const sstvimage::Picture& picture) {
    if (showsOwn_ && pictureInfo_.value(QStringLiteral("own")).toBool()) {
        setPicture(picture.image, ownInfo(false));
    }
}

// `extension`: what it is stored as, empty for what is not kept.
void HamDrm::takeFile(const dsp::hamdrm::File& file, const sstvimage::Picture& picture, const QString& extension) {
    const QDateTime utc = QDateTime::currentDateTimeUtc();
    const QString callsign = QString::fromLatin1(file.callsign.data(), qsizetype(file.callsign.size()));
    if (extension.isEmpty()) {
        log::info(kLog, "Weder Bild noch erlaubte Datei, verworfen: " + file.name);
        state_[QStringLiteral("rejected")] = QString::fromStdString(file.name);
        Q_EMIT stateChanged();
        return;
    }
    const QString name = fileName(utc, frequency_ ? frequency_() : 0.0, callsign, extension);
    const bool isFile = datafile::extensions().contains(extension);
    const QString folder = isFile ? fileFolder() : pictureFolder();
    QString error = folder.isEmpty() || !QDir().mkpath(folder) ? folder : QString();
    QString path;
    if (error.isEmpty() && !folder.isEmpty()) {
        const QFileInfo wanted(QDir(folder).filePath(name));
        // Never over an existing file: a number between name and extension.
        for (int n = 1; n < 100 && path.isEmpty(); ++n) {
            QFile out(n == 1
                          ? wanted.filePath()
                          : QDir(folder).filePath(
                                QStringLiteral("%1.%2.%3").arg(wanted.completeBaseName()).arg(n).arg(wanted.suffix())));
            if (!out.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
                if (out.exists()) {
                    continue;
                }
                error = out.errorString();
                break;
            }
            const auto size = qint64(file.data.size());
            if (out.write(reinterpret_cast<const char*>(file.data.data()), size) != size || !out.flush()) {
                error = out.errorString();
                out.remove();
                break;
            }
            path = out.fileName();
        }
    }
    if (extension == QLatin1String("txt") && file.data.size() <= kMaxMessageBytes) {
        addMessage(utc, callsign, datafile::decodeText(file.data, qsizetype(kMaxMessageBytes)), false);
    }
    if (path.isEmpty()) {
        log::warning(kLog, "Nicht gespeichert: " + error.toStdString());
    }
    state_[QStringLiteral("error")] = path.isEmpty() ? (error.isEmpty() ? name : error) : QString();
    state_[QStringLiteral("path")] = path; // the file the segments belong to
    ++showing_;
    setPicture(picture.image, infoOf(path, false, isFile ? sstvimage::Error::None : picture.error));
    Q_EMIT stateChanged();
    refresh();
}

// Another station asks for segments. If they are of a picture from here, the panel
// offers to send them; only with "autoResend" they go out by themselves.
void HamDrm::takeRequest(const dsp::hamdrm::File& file) {
    const std::optional<dsp::hamdrm::Request> request = dsp::hamdrm::readRequest(file.data);
    if (!request) {
        log::info(kLog, "Unlesbare Anforderung von " + file.callsign);
        return;
    }
    const auto found = std::find_if(sent_.begin(), sent_.end(), [&](const Sent& s) {
        return s.transportId == request->transportId && s.segmentBytes == request->segmentBytes &&
               request->missing.back() < s.segments;
    });
    if (found == sent_.end()) {
        log::info(kLog, "Anforderung von " + file.callsign + " fuer eine Datei, die nicht von hier ist");
        return;
    }
    Sent sent = std::move(*found);
    sent_.erase(found);
    std::vector<int> all;
    std::set_union(sent.missing.begin(), sent.missing.end(), request->missing.begin(), request->missing.end(),
                   std::back_inserter(all));
    sent.missing = std::move(all);
    const QString callsign = QString::fromLatin1(file.callsign.data(), qsizetype(file.callsign.size()));
    if (!callsign.isEmpty() && !sent.callsigns.contains(callsign)) {
        sent.callsigns << callsign;
    }
    sent_.push_front(std::move(sent));
    showRequests();
}

void HamDrm::showRequests() {
    requests_.clear();
    for (const Sent& s : sent_) {
        if (!s.missing.empty()) {
            requests_ << QVariantMap{{QStringLiteral("name"), s.name},
                                     {QStringLiteral("callsigns"), s.callsigns.join(QStringLiteral(", "))},
                                     {QStringLiteral("missing"), int(s.missing.size())},
                                     {QStringLiteral("total"), s.segments},
                                     {QStringLiteral("seconds"),
                                      dsp::hamdrm::txSeconds(s.modem, s.file.name, s.file.data.size(), s.missing)}};
        }
    }
    Q_EMIT requestsChanged();
}

void HamDrm::setPicture(const QImage& image, const QVariantMap& info) {
    if (info.value(QStringLiteral("partial")).toBool()) {
        ++showing_; // a picture still loading from the list comes too late
    }
    picture_ = image;
    pictureInfo_ = info;
    pictureInfo_[QStringLiteral("empty")] = image.isNull();
    Q_EMIT pictureChanged();
}

void HamDrm::refresh() {
    received_.clear();
    const QString folder = pictureFolder();
    if (!folder.isEmpty()) {
        constexpr QDir::Filters kReadable = QDir::Files | QDir::Readable;
        QStringList patterns;
        for (const QString& extension : datafile::extensions()) {
            patterns << QStringLiteral("*.") + extension;
        }
        QFileInfoList files = QDir(folder).entryInfoList(pictureFilters(), kReadable, QDir::NoSort);
        files << QDir(fileFolder()).entryInfoList(patterns, kReadable, QDir::NoSort);
        // The names begin with the time, so the newest is the last by name.
        std::sort(files.begin(), files.end(),
                  [](const QFileInfo& a, const QFileInfo& b) { return a.fileName() > b.fileName(); });
        for (const QFileInfo& file : files) {
            if (received_.size() >= kMaxListed) {
                break;
            }
            received_ << entryOf(file);
        }
    }
    Q_EMIT receivedChanged();
}

void HamDrm::show(const QString& path) {
    const int request = ++showing_;
    if (!datafile::extensionOf(path).isEmpty()) {
        setPicture({}, infoOf(path, false, sstvimage::Error::None)); // stored, never opened
        return;
    }
    setPicture(picture_, infoOf(path, false, sstvimage::Error::None, true));
    pool_.start([this, path, request] {
        sstvimage::Picture picture;
        QFile file(path);
        if (file.size() > kMaxFileBytes) {
            picture.error = sstvimage::Error::TooLarge;
        } else if (!file.open(QIODevice::ReadOnly)) {
            picture.error = sstvimage::Error::Damaged;
        } else {
            const QByteArray bytes = file.readAll();
            picture = sstvimage::decode({bytes.begin(), bytes.end()});
        }
        QMetaObject::invokeMethod(
            this,
            [this, path, request, picture] {
                if (request == showing_) {
                    setPicture(picture.image, infoOf(path, false, picture.error));
                }
            },
            Qt::QueuedConnection);
    });
}

QImage HamDrm::thumbnail(const QString& path) {
    if (path.isEmpty() || !datafile::extensionOf(path).isEmpty()) {
        return {}; // stored, never opened
    }
    const QFileInfo info(path);
    const QString key =
        QStringLiteral("%1|%2|%3").arg(path).arg(info.lastModified().toMSecsSinceEpoch()).arg(info.size());
    if (const QImage* known = thumbnails_.object(key)) {
        return *known;
    }
    if (thumbnailsInWork_.contains(key)) {
        return {};
    }
    thumbnailsInWork_ << key;
    // What the program stored itself came from the air, wherever it is listed.
    const bool own = info.absolutePath() != QFileInfo(pictureFolder()).absoluteFilePath();
    thumbnailPool_.start([this, path, key, own] {
        QImage image;
        QFile file(path);
        if (file.size() <= (own ? kMaxOwnBytes : kMaxFileBytes) && file.open(QIODevice::ReadOnly)) {
            const QByteArray bytes = file.readAll();
            image = sstvimage::thumbnail({bytes.begin(), bytes.end()}, kThumbnailBox, own);
        }
        QMetaObject::invokeMethod(
            this,
            [this, path, key, image] {
                thumbnailsInWork_.removeAll(key);
                thumbnails_.insert(key, new QImage(image)); // also a null one: not tried again
                Q_EMIT thumbnailReady(path);
            },
            Qt::QueuedConnection);
    });
    return {};
}

void HamDrm::openFolder() const {
    const QString folder = pictureInfo_.value(QStringLiteral("file")).toBool() ? fileFolder() : pictureFolder();
    if (!folder.isEmpty() && QDir().mkpath(folder) && !qEnvironmentVariableIsSet("STYXMTR_NO_OPEN")) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    }
}

void HamDrm::setRepeat(bool on) {
    if (on == repeat_) {
        return;
    }
    repeat_ = on;
    QSettings().setValue(QStringLiteral("hamdrm/repeat"), on);
    if (!on) {
        untickSent(); // switched off while it goes on: what is out is out
    }
    Q_EMIT repeatChanged();
}

void HamDrm::setRepeatMinutes(int minutes) {
    const int wanted = std::clamp(minutes, 1, 60);
    if (wanted != repeatMinutes_) {
        repeatMinutes_ = wanted;
        QSettings().setValue(QStringLiteral("hamdrm/repeatMinutes"), wanted);
        Q_EMIT repeatChanged();
    }
}

// So that the next send() does not send them once more.
void HamDrm::untickSent() {
    for (int i = 0; i < sendFiles_.size(); ++i) {
        const QVariantMap entry = sendFiles_[i].toMap();
        if (entry.value(QStringLiteral("checked")).toBool() &&
            gone_.contains(entry.value(QStringLiteral("path")).toString())) {
            setSendChecked(i, false);
        }
    }
    gone_.clear();
}

void HamDrm::setMonitor(bool on) {
    if (on != monitor_) {
        monitor_ = on;
        QSettings().setValue(QStringLiteral("hamdrm/monitor"), on);
        Q_EMIT monitorChanged();
    }
}

void HamDrm::addSendFiles(const QList<QUrl>& files) {
    for (const QUrl& url : files) {
        const QString path = url.toLocalFile();
        const bool known = std::any_of(sendFiles_.cbegin(), sendFiles_.cend(), [&](const QVariant& entry) {
            return entry.toMap().value(QStringLiteral("path")).toString() == path;
        });
        if (path.isEmpty() || known || sendFiles_.size() >= kMaxSendFiles) {
            continue;
        }
        sendFiles_ << QVariantMap{{QStringLiteral("path"), path},
                                  {QStringLiteral("name"), QFileInfo(path).fileName()},
                                  {QStringLiteral("checked"), true}};
    }
    saveSendList();
    Q_EMIT sendFilesChanged();
}

void HamDrm::setSendChecked(int index, bool on) {
    if (index < 0 || index >= sendFiles_.size()) {
        return;
    }
    QVariantMap entry = sendFiles_[index].toMap();
    entry[QStringLiteral("checked")] = on;
    sendFiles_[index] = entry;
    saveSendList();
    Q_EMIT sendFilesChanged();
}

void HamDrm::removeSendFile(int index) {
    if (index < 0 || index >= sendFiles_.size()) {
        return;
    }
    sendFiles_.removeAt(index);
    saveSendList();
    Q_EMIT sendFilesChanged();
}

void HamDrm::saveSendList() const {
    QStringList paths;
    QStringList checked;
    for (const QVariant& entry : sendFiles_) {
        const QVariantMap file = entry.toMap();
        const QString path = file.value(QStringLiteral("path")).toString();
        paths << path;
        if (file.value(QStringLiteral("checked")).toBool()) {
            checked << path;
        }
    }
    QSettings settings;
    settings.setValue(QStringLiteral("hamdrm/sendFiles"), paths);
    settings.setValue(QStringLiteral("hamdrm/sendChecked"), checked);
}

// -- Sending ---------------------------------------------------------------------

void HamDrm::setSender(Sender sender) {
    sender_ = std::move(sender);
    updateSendInfo();
    updateAdvice();
}

QVariantMap HamDrm::txFormat() const {
    const Format& f = format_;
    return {{QStringLiteral("mode"), f.mode}, {QStringLiteral("qam"), f.qam},   {QStringLiteral("khz"), f.khz},
            {QStringLiteral("rs"), f.rs},     {QStringLiteral("size"), f.size}, {QStringLiteral("quality"), f.quality}};
}

void HamDrm::setTxFormat(const QString& key, const QVariant& value) {
    if (!allowed(key, value) || txFormat().value(key) == value) {
        return;
    }
    Format& f = format_;
    if (key == QLatin1String("mode")) {
        f.mode = value.toString();
    } else if (key == QLatin1String("qam")) {
        f.qam = value.toInt();
    } else if (key == QLatin1String("khz")) {
        f.khz = value.toDouble();
    } else if (key == QLatin1String("rs")) {
        f.rs = value.toInt();
    } else if (key == QLatin1String("size")) {
        f.size = value.toInt();
    } else {
        f.quality = value.toString();
    }
    QSettings().setValue(settingKey(key), value);
    Q_EMIT sendSettingsChanged();
}

// For a picture of that size.
dsp::hamdrm::TxFormat HamDrm::modemFormat(std::size_t bytes) const {
    const Format& f = format_;
    dsp::hamdrm::TxFormat modem{f.mode.at(0).toLatin1(), f.khz, f.qam, false, f.rs};
    if (dsp::hamdrm::txSegments(modem, bytes) < kRsFromSegments) {
        modem.reedSolomon = 0;
    }
    return modem;
}

QStringList HamDrm::ticked() const {
    QStringList paths;
    for (const QVariant& entry : sendFiles_) {
        const QVariantMap file = entry.toMap();
        if (file.value(QStringLiteral("checked")).toBool()) {
            paths << file.value(QStringLiteral("path")).toString();
        }
    }
    return paths;
}

// A changed file or another size is another picture.
QString HamDrm::readyKey(const QString& path) const {
    const QFileInfo file(path);
    return QStringLiteral("%1|%2|%3|%4|%5")
        .arg(path)
        .arg(file.lastModified().toMSecsSinceEpoch())
        .arg(file.size())
        .arg(format_.size)
        .arg(format_.quality);
}

// Why nothing can be sent now; "" if it can.
QString HamDrm::problem() const {
    const Station s = sender_.station ? sender_.station() : Station();
    if (!s.connected) {
        return QStringLiteral("disconnected");
    }
    if (!s.txAllowed) {
        return QStringLiteral("locked");
    }
    if (s.callsign.isEmpty()) {
        return QStringLiteral("callsign");
    }
    if (s.mode != QLatin1String("USB-D") && s.mode != QLatin1String("LSB-D")) {
        return QStringLiteral("mode");
    }
    return s.onAir && !playing_ ? QStringLiteral("busy") : QString();
}

void HamDrm::updateSendInfo() {
    const QStringList paths = ticked();
    QStringList keys;
    double seconds = 0.0;
    double longest = 0.0;
    int count = 0;
    bool preparing = false;
    QString failed;
    for (const QString& path : paths) {
        const QString key = readyKey(path);
        keys << key;
        const auto found = ready_.constFind(key);
        if (found == ready_.constEnd()) {
            preparing = true;
            if (!inWork_.contains(key)) {
                inWork_ << key;
                pool_.start([this, path, key, size = format_.size, bits = bitsPerPixel(format_.quality)] {
                    Ready ready;
                    ready.path = path;
                    QFile file(path);
                    if (file.size() > kMaxOwnBytes) {
                        ready.picture.error = sstvimage::Error::TooLarge;
                    } else if (!file.open(QIODevice::ReadOnly)) {
                        ready.picture.error = sstvimage::Error::Damaged;
                    } else {
                        const QByteArray bytes = file.readAll();
                        const QString extension = datafile::extensionOf(path);
                        ready.picture = extension.isEmpty()
                                            ? sstvimage::prepare({bytes.begin(), bytes.end()}, size, bits)
                                            : prepareFile(extension, bytes);
                    }
                    QMetaObject::invokeMethod(
                        this,
                        [this, key, ready] {
                            inWork_.removeAll(key);
                            ready_.insert(key, ready);
                            updateSendInfo();
                        },
                        Qt::QueuedConnection);
                });
            }
        } else if (found->picture.error != sstvimage::Error::None) {
            failed = failed.isEmpty() ? QFileInfo(path).fileName() : failed;
        } else {
            const std::size_t bytes = found->picture.data.size();
            const dsp::hamdrm::TxFormat modem = modemFormat(bytes);
            const double length = dsp::hamdrm::txSeconds(modem, airName(path, found->picture, modem), bytes);
            seconds += length;
            longest = std::max(longest, length);
            ++count;
        }
    }
    ready_.removeIf([&](const auto& entry) { return !keys.contains(entry.key()); });

    const Station s = sender_.station ? sender_.station() : Station();
    const QString station = problem();
    QString why = station;
    if (why.isEmpty() && s.pttLimitS > 0 && longest > s.pttLimitS) {
        why = QStringLiteral("tooLong");
    }
    if (why.isEmpty() && count == 0) {
        why = QStringLiteral("none");
    }
    const bool lower = s.mode == QLatin1String("LSB") || s.mode == QLatin1String("LSB-D");
    const QVariantMap info{{QStringLiteral("count"), count},
                           {QStringLiteral("seconds"), seconds},
                           {QStringLiteral("longestS"), longest},
                           {QStringLiteral("preparing"), preparing},
                           {QStringLiteral("failed"), failed},
                           {QStringLiteral("problem"), why},
                           {QStringLiteral("station"), station},
                           {QStringLiteral("dataMode"), lower ? QStringLiteral("LSB-D") : QStringLiteral("USB-D")}};
    if (info != sendInfo_) {
        sendInfo_ = info;
        Q_EMIT sendInfoChanged();
    }
}

void HamDrm::stationChanged() {
    const QString why = problem();
    if (playing_ && !why.isEmpty()) {
        stopSending(); // the mode was changed or the rig is gone
        sending_[QStringLiteral("error")] = why;
        Q_EMIT sendingChanged();
    }
    updateAdvice();
    // Every step of the dial comes here; look at the files only if it matters.
    const Station s = sender_.station ? sender_.station() : Station();
    const QString summary = why + s.mode + QString::number(s.pttLimitS);
    if (summary != stationShown_) {
        stationShown_ = summary;
        updateSendInfo();
    }
}

void HamDrm::switchMode() {
    if (sender_.setMode) {
        sender_.setMode(sendInfo_.value(QStringLiteral("dataMode")).toString());
    }
}

void HamDrm::send() {
    updateSendInfo();
    const QString why = sendInfo_.value(QStringLiteral("problem")).toString();
    if (!sending_.value(QStringLiteral("phase")).toString().isEmpty() || !why.isEmpty() ||
        sendInfo_.value(QStringLiteral("preparing")).toBool()) {
        return;
    }
    finishSending({});
    nextRound();
}

// The ticked pictures from the first one on.
void HamDrm::nextRound() {
    round_ = ticked();
    sending_ = {{QStringLiteral("phase"), QStringLiteral("preparing")},
                {QStringLiteral("count"), round_.size()},
                {QStringLiteral("index"), 0},
                {QStringLiteral("error"), QString()}};
    nextPicture();
}

// Something between two pictures or rounds, or on its own. False: not now.
bool HamDrm::beginExtra() {
    const QString phase = sending_.value(QStringLiteral("phase")).toString();
    if (!problem().isEmpty() || (!phase.isEmpty() && phase != QLatin1String("waiting"))) {
        return false;
    }
    if (phase.isEmpty()) {
        finishSending({}); // an old error goes
    } else {
        progress_.stop();
        resume_ = true;
    }
    return true;
}

void HamDrm::requestMissing() {
    const dsp::hamdrm::Gap gap = gap_;
    if (gap.missing.empty() || !beginExtra()) {
        return;
    }
    autoAtMs_ = 0; // asked by hand: no second one right behind it
    autoMissing_ = gap.missing.size();
    autoNotBeforeMs_ = nowMs() + std::int64_t(autoTiming_.answerS * 1'000.0);
    // In the format of the picture: the sender was heard with it, so it hears it too.
    const dsp::hamdrm::TxFormat modem{gap.mode, gap.bandwidthKhz, gap.qam, gap.highProtection, 0};
    dsp::hamdrm::TxFile file;
    file.name = dsp::hamdrm::kRequestName;
    file.callsign = sender_.station().callsign.toStdString();
    file.data = dsp::hamdrm::writeRequest({gap.transportId, gap.segmentBytes, gap.missing, gap.name}, modem);
    file.transportId = requestNumber_;
    requestNumber_ = (requestNumber_ + 1) % 3;
    transmit(Job::Request, modem, file, QString::fromStdString(gap.name));
}

void HamDrm::resend() {
    const auto wanted = std::find_if(sent_.begin(), sent_.end(), [](const Sent& s) { return !s.missing.empty(); });
    if (wanted != sent_.end()) {
        resend(*wanted);
    }
}

bool HamDrm::resend(const Sent& wanted) {
    if (!beginExtra()) {
        return false;
    }
    autoResendAtMs_ = 0;
    resendId_ = wanted.transportId;
    transmit(Job::Resend, wanted.modem, wanted.file, wanted.name, wanted.missing);
    return true;
}

void HamDrm::addMessage(const QDateTime& utc, const QString& callsign, const QString& text, bool own) {
    messages_.prepend(QVariantMap{{QStringLiteral("utc"), utc},
                                  {QStringLiteral("callsign"), callsign},
                                  {QStringLiteral("text"), text},
                                  {QStringLiteral("own"), own}});
    messages_.resize(std::min(messages_.size(), qsizetype(kMaxMessages)));
    Q_EMIT messagesChanged();
}

double HamDrm::messageSeconds(const QString& text) const {
    const std::size_t bytes = datafile::encodeText(text.simplified().left(kMaxMessage)).size();
    return bytes == 0 ? 0.0 : dsp::hamdrm::txSeconds(modemFormat(bytes), messageName(), bytes);
}

void HamDrm::sendMessage(const QString& text) {
    const QString line = text.simplified().left(kMaxMessage);
    if (line.isEmpty() || !beginExtra()) {
        return;
    }
    dsp::hamdrm::TxFile file;
    file.name = messageName();
    file.callsign = sender_.station().callsign.toStdString();
    file.data = datafile::encodeText(line);
    messageText_ = line;
    transmit(Job::Message, modemFormat(file.data.size()), file, QString::fromStdString(file.name));
}

void HamDrm::stopSending() {
    if (job_ == Job::Request && !sending_.value(QStringLiteral("phase")).toString().isEmpty()) {
        cancelAutoRequest(); // stopped by hand, so not once more
    }
    if (job_ == Job::Resend && !sending_.value(QStringLiteral("phase")).toString().isEmpty()) {
        cancelAutoResend();
    }
    finishSending({});
    if (playing_ && sender_.stop) {
        sender_.stop();
    }
}

void HamDrm::finishSending(const QString& error) {
    ++sendRun_;
    round_.clear();
    path_.clear();
    gone_.clear();
    resume_ = false;
    progress_.stop();
    sending_ = {{QStringLiteral("phase"), QString()}, {QStringLiteral("error"), error}};
    Q_EMIT sendingChanged();
}

void HamDrm::nextPicture() {
    const auto ready = round_.isEmpty() ? ready_.constEnd() : ready_.constFind(readyKey(round_.first()));
    if (ready == ready_.constEnd()) {
        finishSending(QStringLiteral("aborted")); // unticked or changed meanwhile
        return;
    }
    const QString path = round_.takeFirst();
    path_.clear();
    sending_[QStringLiteral("index")] = sending_.value(QStringLiteral("index")).toInt() + 1;
    if (ready->picture.error != sstvimage::Error::None) {
        job_ = Job::Picture;
        played(true); // the panel names it, the others go out
        return;
    }
    path_ = path;
    const dsp::hamdrm::TxFormat modem = modemFormat(ready->picture.data.size());
    dsp::hamdrm::TxFile file;
    file.name = airName(path, ready->picture, modem);
    file.callsign = sender_.station().callsign.toStdString();
    file.data = ready->picture.data;
    transmit(Job::Picture, modem, file, QFileInfo(path).fileName());
}

// One transmission: made in pool_, then handed to the transmitter.
void HamDrm::transmit(Job job, const dsp::hamdrm::TxFormat& modem, const dsp::hamdrm::TxFile& file, const QString& name,
                      const std::vector<int>& only) {
    job_ = job;
    sending_[QStringLiteral("phase")] = QStringLiteral("preparing");
    sending_[QStringLiteral("kind")] = job == Job::Request   ? QStringLiteral("request")
                                       : job == Job::Resend  ? QStringLiteral("resend")
                                       : job == Job::Message ? QStringLiteral("message")
                                                             : QStringLiteral("picture");
    sending_[QStringLiteral("name")] = name;
    sending_[QStringLiteral("limited")] = false;
    Q_EMIT sendingChanged();
    pool_.start([this, modem, file, only, name, run = sendRun_] {
        std::vector<std::int16_t> pcm;
        Sent sent;
        double seconds = 0.0;
        QString error;
        try {
            const dsp::hamdrm::Transmission t = dsp::hamdrm::transmission(modem, file, only);
            seconds = t.seconds;
            sent = {t.transportId, t.segments, t.segmentBytes, modem, file, name, {}, {}, 0.0, 0};
            pcm.reserve(t.audio.size());
            for (const float v : t.audio) {
                pcm.push_back(std::int16_t(std::lround(double(v) * 32'767.0)));
            }
        } catch (const std::exception& failure) {
            error = QString::fromUtf8(failure.what());
        }
        QMetaObject::invokeMethod(
            this,
            [this, run, seconds, error, sent, pcm = std::move(pcm)]() mutable {
                if (run != sendRun_) {
                    return;
                }
                const int limit = sender_.station().pttLimitS;
                const QString why = !error.isEmpty()               ? error
                                    : limit > 0 && seconds > limit ? QStringLiteral("tooLong")
                                                                   : problem();
                if (!why.isEmpty()) {
                    finishSending(why);
                    return;
                }
                playing_ = true;
                if (!sender_.play(std::move(pcm))) {
                    playing_ = false;
                    finishSending(QStringLiteral("refused"));
                    return;
                }
                if (job_ == Job::Picture || job_ == Job::Message) {
                    // The same picture again: who asked for what stays.
                    auto known = std::find_if(sent_.begin(), sent_.end(),
                                              [&](const Sent& s) { return s.transportId == sent.transportId; });
                    if (known == sent_.end()) {
                        sent_.push_front(sent);
                        sent_.resize(std::min(sent_.size(), kMaxSent));
                        known = sent_.begin();
                    }
                    known->frequencyHz = sender_.station().frequencyHz;
                    known->autoResends = 0;
                }
                sending_[QStringLiteral("phase")] = QStringLiteral("sending");
                sending_[QStringLiteral("lengthS")] = seconds;
                sending_[QStringLiteral("positionS")] = 0.0;
                progress_.start();
                Q_EMIT sendingChanged();
            },
            Qt::QueuedConnection);
    });
}

void HamDrm::played(bool complete) {
    playing_ = false;
    if (job_ == Job::Request) { // the time for an answer counts from its end
        autoNotBeforeMs_ = nowMs() + std::int64_t(autoTiming_.answerS * 1'000.0);
    }
    if (sending_.value(QStringLiteral("phase")).toString().isEmpty()) {
        return; // stopped by the operator
    }
    if (!complete) {
        if (job_ == Job::Resend) {
            cancelAutoResend(); // broken off: the operator decides
        }
        finishSending(QStringLiteral("aborted"));
        return;
    }
    progress_.stop();
    if (job_ == Job::Resend) {
        const auto done = std::find_if(sent_.begin(), sent_.end(),
                                       [this](const Sent& s) { return s.transportId == resendId_; });
        if (done != sent_.end()) {
            done->missing.clear();
            done->callsigns.clear();
        }
        showRequests();
    }
    if (job_ == Job::Message) {
        addMessage(QDateTime::currentDateTimeUtc(), sender_.station().callsign, messageText_, true);
        Q_EMIT messageSent();
    }
    if (job_ == Job::Picture && !path_.isEmpty()) {
        gone_ << path_;
        if (!repeat_) {
            untickSent();
        }
    }
    if (job_ != Job::Picture && !resume_) {
        finishSending({});
        return;
    }
    if (round_.isEmpty() && !repeat_) {
        finishSending({});
        return;
    }
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QDateTime soon = now.addMSecs(qint64(kBetweenS * 1000.0));
    if (std::exchange(resume_, false)) {
        nextAt_ = std::max(nextAt_, soon); // the wait it came into goes on
    } else {
        nextAt_ = round_.isEmpty() ? now.addMSecs(qint64(repeatMinutes_ * autoTiming_.minuteS * 1000.0)) : soon;
    }
    sending_[QStringLiteral("phase")] = QStringLiteral("waiting");
    progress_.start();
    showProgress();
}

void HamDrm::showProgress() {
    if (sending_.value(QStringLiteral("phase")).toString() == QLatin1String("sending")) {
        sending_[QStringLiteral("positionS")] = sender_.seconds();
        Q_EMIT sendingChanged();
        return;
    }
    const bool newRound = round_.isEmpty();
    if (newRound && !repeat_) { // switched off meanwhile
        finishSending({});
        return;
    }
    const double left = double(QDateTime::currentDateTimeUtc().msecsTo(nextAt_)) / 1000.0;
    sending_[QStringLiteral("nextS")] = std::max(0.0, left);
    if (left > 0.0) {
        Q_EMIT sendingChanged();
        return;
    }
    // Not into the own voice and not into a picture that is arriving.
    const QString why = problem();
    const bool arriving = running_ && !state_.value(QStringLiteral("own")).toBool() &&
                          state_.value(QStringLiteral("signal")).toString() == QLatin1String("receiving");
    if (why == QLatin1String("busy") || (newRound && arriving)) {
        Q_EMIT sendingChanged();
        return;
    }
    if (!why.isEmpty()) {
        finishSending(why);
        return;
    }
    progress_.stop();
    if (newRound) {
        nextRound();
    } else {
        nextPicture();
    }
}

void HamDrm::reduced(double db) {
    constexpr double kNoticeableDb = 0.5;
    if (playing_ && db > kNoticeableDb && !sending_.value(QStringLiteral("limited")).toBool()) {
        sending_[QStringLiteral("limited")] = true;
        Q_EMIT sendingChanged();
    }
}

} // namespace styxmtr::app
