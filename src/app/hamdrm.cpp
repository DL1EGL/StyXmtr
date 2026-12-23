#include "app/hamdrm.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QRegularExpression>
#include <QSettings>
#include <QTimeZone>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <exception>
#include <utility>

#include "app/recorder.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "styxmtr.hamdrm";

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
            {QStringLiteral("loading"), loading}};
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
            {QStringLiteral("callsign"), match.captured(2)}};
}

} // namespace

HamDrm::HamDrm(QObject* parent) : QObject(parent) {
    pool_.setMaxThreadCount(1);
    const QSettings settings;
    setTxMode(settings.value(QStringLiteral("hamdrm/txMode"), txMode_).toString());
    setRepeat(settings.value(QStringLiteral("hamdrm/repeat"), false).toBool());
    setRepeatMinutes(settings.value(QStringLiteral("hamdrm/repeatMinutes"), repeatMinutes_).toInt());
    const QStringList paths = settings.value(QStringLiteral("hamdrm/sendFiles")).toStringList();
    const QStringList checked = settings.value(QStringLiteral("hamdrm/sendChecked")).toStringList();
    for (const QString& path : paths) {
        if (sendFiles_.size() < kMaxSendFiles) {
            sendFiles_ << QVariantMap{{QStringLiteral("path"), path},
                                      {QStringLiteral("name"), QFileInfo(path).fileName()},
                                      {QStringLiteral("checked"), checked.contains(path)}};
        }
    }
    setPicture({}, {});
    take({});
}

HamDrm::~HamDrm() {
    stop();
    pool_.waitForDone();
}

void HamDrm::setFolderSource(std::function<QString()> source) {
    folder_ = std::move(source);
    refresh();
}

QString HamDrm::pictureFolder() const {
    const QString base = folder_ ? folder_() : QString();
    return base.isEmpty() ? QString() : QDir(base).filePath(QStringLiteral("HAMDRM"));
}

QString HamDrm::fileName(const QDateTime& utc, double frequencyHz, const QString& callsign, sstvimage::Format format) {
    const QString extension = extensionOf(format);
    if (extension.isEmpty()) {
        return {};
    }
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
        queue_.push_back({pcm, own});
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
    transmitting_ = on;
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
    if (running_.exchange(false)) {
        state_[QStringLiteral("running")] = false;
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
            const sstvimage::Picture picture = sstvimage::decode(file.data);
            QMetaObject::invokeMethod(this, [this, file, picture] { takeFile(file, picture); }, Qt::QueuedConnection);
        });
        std::vector<float> samples;
        bool wasOwn = false;
        int file = -1;
        std::size_t shownBytes = 0;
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
                }
                wasOwn = true;
                continue;
            }
            wasOwn = false;
            samples.resize(chunk.pcm.size() / 2);
            for (std::size_t i = 0; i < samples.size(); ++i) {
                std::int16_t value = 0;
                std::memcpy(&value, chunk.pcm.data() + 2 * i, 2);
                samples[i] = float(value) / 32'768.0F;
            }
            receiver.feed(samples.data(), samples.size());

            unreported += samples.size();
            if (unreported < kReportEvery) {
                continue;
            }
            unreported = 0;
            Report report;
            report.status = receiver.status();
            dsp::hamdrm::Progress progress = receiver.progress();
            report.segments = std::move(progress.segments);
            if (report.status.transportId != file && report.status.transportId >= 0) {
                file = report.status.transportId;
                report.newFile = !report.status.fileDone;
                shownBytes = 0;
            }
            if (progress.start.size() > shownBytes && Clock::now() >= nextPicture) {
                const Clock::time_point begun = Clock::now();
                report.start = sstvimage::decodeStart(progress.start).image;
                shownBytes = progress.start.size();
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
    state_[QStringLiteral("callsign")] = QString::fromLatin1(s.callsign.data(), qsizetype(s.callsign.size()));
    state_[QStringLiteral("received")] = s.segmentsReceived;
    state_[QStringLiteral("total")] = s.segmentsTotal;
    state_[QStringLiteral("done")] = s.fileDone;
    state_[QStringLiteral("segments")] = segments;
    state_[QStringLiteral("droppedS")] = droppedS_.load();
    if (report.newFile) {
        state_[QStringLiteral("rejected")] = QString();
        setPicture({}, infoOf({}, true, sstvimage::Error::None));
    }
    // Whoever looks at an older picture keeps it until the next file begins.
    if (!report.start.isNull() && pictureInfo_.value(QStringLiteral("partial")).toBool()) {
        setPicture(report.start, infoOf({}, true, sstvimage::Error::None));
    }
    Q_EMIT stateChanged();
}

void HamDrm::takeFile(const dsp::hamdrm::File& file, const sstvimage::Picture& picture) {
    const QDateTime utc = QDateTime::currentDateTimeUtc();
    const QString callsign = QString::fromLatin1(file.callsign.data(), qsizetype(file.callsign.size()));
    const QString name = fileName(utc, frequency_ ? frequency_() : 0.0, callsign, picture.format);
    if (name.isEmpty()) {
        log::info(kLog, "Keine Bilddatei, verworfen: " + file.name);
        state_[QStringLiteral("rejected")] = QString::fromStdString(file.name);
        Q_EMIT stateChanged();
        return;
    }
    const QString folder = pictureFolder();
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
    if (path.isEmpty()) {
        log::warning(kLog, "Bild nicht gespeichert: " + error.toStdString());
    }
    state_[QStringLiteral("error")] = path.isEmpty() ? (error.isEmpty() ? name : error) : QString();
    ++showing_;
    setPicture(picture.image, infoOf(path, false, picture.error));
    Q_EMIT stateChanged();
    refresh();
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
        // The names begin with the time, so the newest is the last by name.
        const QFileInfoList files = QDir(folder).entryInfoList(pictureFilters(), QDir::Files | QDir::Readable,
                                                               QDir::Name | QDir::Reversed);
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

void HamDrm::openFolder() const {
    const QString folder = pictureFolder();
    if (!folder.isEmpty() && QDir().mkpath(folder) && !qEnvironmentVariableIsSet("STYXMTR_NO_OPEN")) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    }
}

void HamDrm::setTxMode(const QString& mode) {
    const QString wanted = mode == QLatin1String("B") || mode == QLatin1String("E") ? mode : QStringLiteral("A");
    if (wanted != txMode_) {
        txMode_ = wanted;
        QSettings().setValue(QStringLiteral("hamdrm/txMode"), txMode_);
        Q_EMIT sendSettingsChanged();
    }
}

void HamDrm::setRepeat(bool on) {
    if (on != repeat_) {
        repeat_ = on;
        QSettings().setValue(QStringLiteral("hamdrm/repeat"), on);
        Q_EMIT sendSettingsChanged();
    }
}

void HamDrm::setRepeatMinutes(int minutes) {
    const int wanted = std::clamp(minutes, 1, 60);
    if (wanted != repeatMinutes_) {
        repeatMinutes_ = wanted;
        QSettings().setValue(QStringLiteral("hamdrm/repeatMinutes"), wanted);
        Q_EMIT sendSettingsChanged();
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

} // namespace styxmtr::app
