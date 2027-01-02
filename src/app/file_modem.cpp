#include "app/file_modem.h"

#include <QBuffer>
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

namespace styxmtr::app {

namespace {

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
    case sstvimage::Format::Strips: // stored as something else, see forTheDisk()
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

// A receiver that keeps to the last picture or file: a request for missing parts, the own
// one in the self test or that of another station, neither replaces it on the display nor
// lets its gaps be forgotten.
class FileEar {
public:
    using Ear = FileModem::Ear;
    using Heard = FileModem::Heard;
    using IsRequest = std::function<bool(const std::string&)>;
    FileEar(std::unique_ptr<Ear> ear, IsRequest isRequest) : ear_(std::move(ear)), isRequest_(std::move(isRequest)) {}
    void feed(const float* samples, std::size_t count) { ear_->feed(samples, count); }
    void reset() { ear_->reset(); }
    // To be called more often than a request takes.
    Heard heard() {
        Heard now = ear_->heard();
        if (!isRequest_(now.name)) {
            last_ = now;
            last_.start.clear();
            last_.holes.clear();
            return now;
        }
        now.id = last_.id;
        now.name = last_.name;
        now.callsign = last_.callsign;
        now.received = last_.received;
        now.total = last_.total;
        now.done = last_.done;
        now.segments = last_.segments;
        now.start.clear();
        now.holes.clear();
        if (now.gap.missing.empty()) {
            now.gap = last_.gap;
            std::erase_if(now.older, [&](const FileModem::Gap& g) { return g.id == now.gap.id; });
        }
        now.request = true;
        return now;
    }

private:
    std::unique_ptr<Ear> ear_;
    IsRequest isRequest_;
    Heard last_;
};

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

// Whether a size or quality is one of those the panel offers.
bool allowedSize(const QVariant& value) {
    return QList<int>{320, 480, 640, 800, 854, 960, 1'024, 1'280}.contains(value.toInt());
}

bool allowedQuality(const QVariant& value) {
    return QStringList{QStringLiteral("low"), QStringLiteral("normal"), QStringLiteral("high")}.contains(
        value.toString());
}

strippicture::Quality qualityOf(const QString& name) {
    using strippicture::Quality;
    return name == QLatin1String("low")    ? Quality::Low
           : name == QLatin1String("high") ? Quality::High
                                           : Quality::Normal;
}

// The picture so far. Only strips can use what lies behind a hole.
QImage pictureSoFar(const FileModem::Heard& heard) {
    if (heard.holes.empty()) {
        return sstvimage::decodeStart(heard.start).image;
    }
    if (strippicture::isStripPicture(heard.start.data(), heard.start.size())) {
        std::vector<strippicture::Gap> gaps;
        for (const FileModem::Part& p : heard.holes) {
            gaps.push_back({std::size_t(p.from), std::size_t(p.count)});
        }
        return strippicture::decode(heard.start, gaps).image;
    }
    return sstvimage::decodeStart({heard.start.begin(), heard.start.begin() + heard.holes.front().from}).image;
}

// Strips are only for the air, no other program reads them: PNG keeps every pixel, and
// JPEG takes over where that gets too large to be read again.
std::vector<std::uint8_t> forTheDisk(const QImage& picture, QString& extension) {
    QByteArray bytes;
    for (const char* format : {"png", "jpg"}) {
        bytes.clear();
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        constexpr int kJpegQuality = 95;
        extension = QString::fromLatin1(format);
        if (picture.save(&buffer, format, extension == QLatin1String("jpg") ? kJpegQuality : -1) &&
            bytes.size() <= FileModem::kMaxFileBytes) {
            break;
        }
    }
    return {bytes.begin(), bytes.end()};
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

int FileModem::countOf(const Parts& parts) {
    int all = 0;
    for (const Part& p : parts) {
        all += p.count;
    }
    return all;
}

FileModem::Parts FileModem::united(const Parts& a, const Parts& b) {
    Parts all = a;
    all.insert(all.end(), b.begin(), b.end());
    std::sort(all.begin(), all.end(), [](const Part& x, const Part& y) { return x.from < y.from; });
    Parts out;
    for (const Part& p : all) {
        if (!out.empty() && p.from <= out.back().from + out.back().count) {
            out.back().count = std::max(out.back().count, p.from + p.count - out.back().from);
        } else {
            out.push_back(p);
        }
    }
    return out;
}

FileModem::FileModem(Traits traits, QObject* parent) : QObject(parent), traits_(std::move(traits)) {
    pool_.setMaxThreadCount(1);
    thumbnailPool_.setMaxThreadCount(1);
    thumbnailPool_.setThreadPriority(QThread::LowPriority);
    // Not every station from 0 on: two that ask with the same number are taken for one.
    requestNumber_ = QRandomGenerator::global()->bounded(3);
}

QString FileModem::setting(const char* key) const {
    return traits_.key + QLatin1Char('/') + QLatin1String(key);
}

bool FileModem::offered(const QString& key, const QVariant& value) const {
    return key == QLatin1String("size")      ? allowedSize(value)
           : key == QLatin1String("quality") ? allowedQuality(value)
                                             : allowed(key, value);
}

void FileModem::begin(const QVariantMap& defaults) {
    const QSettings settings;
    format_ = defaults;
    for (auto it = format_.begin(); it != format_.end(); ++it) {
        QVariant stored = settings.value(setting("tx/") + it.key());
        if (stored.isValid() && offered(it.key(), stored) && stored.convert(it->metaType())) {
            *it = stored;
        }
    }
    repeat_ = settings.value(setting("repeat"), false).toBool();
    repeatMinutes_ = std::clamp(settings.value(setting("repeatMinutes"), repeatMinutes_).toInt(), 1, 60);
    monitor_ = settings.value(setting("monitor"), false).toBool();
    const QStringList paths = settings.value(setting("sendFiles")).toStringList();
    const QStringList checked = settings.value(setting("sendChecked")).toStringList();
    for (const QString& path : paths) {
        if (sendFiles_.size() < kMaxSendFiles) {
            sendFiles_ << QVariantMap{{QStringLiteral("path"), path},
                                      {QStringLiteral("name"), QFileInfo(path).fileName()},
                                      {QStringLiteral("checked"), checked.contains(path)}};
        }
    }
    progress_.setInterval(250);
    connect(&progress_, &QTimer::timeout, this, &FileModem::showProgress);
    connect(this, &FileModem::sendFilesChanged, this, &FileModem::updateSendInfo);
    connect(this, &FileModem::sendSettingsChanged, this, &FileModem::updateSendInfo);
    connect(this, &FileModem::sendSettingsChanged, this, &FileModem::updateAdvice);
    setPicture({}, {});
    take({});
    finishSending({});
    updateAdvice();
}

FileModem::~FileModem() {
    shutDown();
}

void FileModem::shutDown() {
    ++sendRun_;
    stop();
    thumbnailPool_.clear();
    thumbnailPool_.waitForDone();
    pool_.waitForDone();
}

void FileModem::setFolderSource(std::function<QString()> source) {
    folder_ = std::move(source);
    refresh();
}

QString FileModem::pictureFolder() const {
    const QString base = folder_ ? folder_() : QString();
    return base.isEmpty() ? QString() : QDir(base).filePath(traits_.folder);
}

QString FileModem::fileFolder() const {
    const QString pictures = pictureFolder();
    return pictures.isEmpty() ? QString() : QDir(pictures).filePath(QStringLiteral("Files"));
}

QString FileModem::fileName(const QDateTime& utc, double frequencyHz, const QString& callsign,
                            const QString& extension) {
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

void FileModem::feed(const std::string& pcm) {
    if (!running_ || pcm.empty()) {
        return;
    }
    {
        const std::lock_guard lock(mutex_);
        const bool own = transmitting_ || nowMs() - txEndMs_ < std::int64_t(kAfterTxS * 1000);
        const bool test = own && testing_;
        queue_.push_back({pcm, own, own && watched_, test, test ? std::exchange(testBegin_, Begin::No) : Begin::No});
        if (test) {
            if (txHeardS_ >= holeFromS_ && txHeardS_ < holeToS_) {
                std::fill(queue_.back().pcm.begin(), queue_.back().pcm.end(), '\0');
            }
            txHeardS_ += double(pcm.size()) / 2.0 / kFeedRateHz;
        }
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

void FileModem::setTransmitting(bool on) {
    if (!on && transmitting_) {
        txEndMs_ = nowMs();
    }
    if (on) {
        // Only this modem, only through the satellite. A request goes out because a picture
        // of another station is on the display with gaps: it stays there.
        const Station s = sender_.station ? sender_.station() : Station();
        const bool here = playing_ && onQo100(s.frequencyHz);
        watched_ = monitor_ && here && job_ != Job::Request;
        if (!transmitting_) {
            const std::lock_guard lock(mutex_);
            testing_ = selfTest_ && here;
            const bool picture = testing_ && job_ == Job::Picture;
            // The pictures of one series belong together, like those of another station.
            const bool anew = picture && sending_.value(QStringLiteral("index")).toInt() <= 1;
            testBegin_ = anew                                            ? Begin::Anew
                         : picture || (testing_ && job_ == Job::Message) ? Begin::IfNone
                                                                         : Begin::No;
            txHeardS_ = 0.0;
            // More than Reed-Solomon makes up for, and behind the header at the beginning.
            const double hole = picture ? std::max(kTestHoleS, (spare_ + 0.08) * lengthS_) : 0.0;
            holeFromS_ = 0.6 * lengthS_ - hole / 2.0;
            holeToS_ = holeFromS_ + hole;
            if (anew) {
                open_.clear(); // the same picture once more counts anew
            }
        }
    }
    transmitting_ = on;
    autoAtMs_ = 0; // counted anew afterwards
    autoResendAtMs_ = 0;
}

void FileModem::start() {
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
    worker_ = std::thread(&FileModem::work, this);
    state_[QStringLiteral("rejected")] = QString();
    state_[QStringLiteral("error")] = QString();
    take({});
}

void FileModem::setReceive(bool on) {
    QSettings().setValue(setting("receive"), on);
    on ? start() : stop();
}

bool FileModem::receivesFromStart() const {
    return QSettings().value(setting("receive"), true).toBool();
}

void FileModem::stop() {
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
    for (Open& open : open_) {
        open.due = false;
    }
    state_[QStringLiteral("autoS")] = 0;
    state_[QStringLiteral("autoResendS")] = 0;
    if (running_.exchange(false)) {
        state_[QStringLiteral("running")] = false;
        state_[QStringLiteral("own")] = false;
        state_[QStringLiteral("signal")] = QStringLiteral("searching");
        Q_EMIT stateChanged();
    }
}

void FileModem::work() {
    threads::nameCurrentThread(traits_.thread.c_str());
    using Clock = std::chrono::steady_clock;
    // Counted in audio, so that a receiver catching up reports as often as one in time.
    constexpr std::size_t kReportEvery = kFeedRateHz / 4;
    // The picture so far at most once a second, and never more than a tenth of the time.
    constexpr Clock::duration kPictureEvery = std::chrono::seconds(1);
    const auto listener = [this](std::function<void(const AirFile&)> onFile) {
        return std::make_unique<FileEar>(makeEar(std::move(onFile)),
                                         [this](const std::string& name) { return isRequest(name); });
    };
    try {
        const std::unique_ptr<FileEar> receiver = listener([this](const AirFile& file) {
            if (isRequest(file.name)) {
                QMetaObject::invokeMethod(this, [this, file] { takeRequest(file); }, Qt::QueuedConnection);
                return;
            }
            const sstvimage::Picture picture = sstvimage::decode(file.data);
            QString extension = extensionOf(picture.format); // from the content
            if (picture.format == sstvimage::Format::Strips) {
                if (!picture.image.isNull()) {
                    AirFile stored = file;
                    stored.data = forTheDisk(picture.image, extension);
                    QMetaObject::invokeMethod(
                        this, [this, stored, picture, extension] { takeFile(stored, picture, extension); },
                        Qt::QueuedConnection);
                    return;
                }
            } else if (extension.isEmpty()) {
                const QString named = datafile::extensionOf(QString::fromStdString(file.name));
                extension = datafile::fits(named, file.data) ? named : QString();
            }
            QMetaObject::invokeMethod(
                this, [this, file, picture, extension] { takeFile(file, picture, extension); }, Qt::QueuedConnection);
        });
        // For the own transmission a new one each time, so that every one starts empty.
        std::unique_ptr<FileEar> monitor;
        // From the first picture of the self test on, for all that belongs to it.
        std::unique_ptr<FileEar> tester;
        struct Shown {
            std::int64_t file = -1;
            std::size_t bytes = 0;
        };
        Shown shownOther;
        Shown shownOwn;
        Shown shownTest;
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
            if (!selfTest_) {
                tester.reset();
            }
            if (chunk.own) {
                if (!wasOwn) {
                    receiver->reset(); // the signal is cut here; segments stay
                    monitor.reset();
                }
                wasOwn = true;
                if (selfTest_ && (chunk.begin == Begin::Anew || (chunk.begin == Begin::IfNone && !tester))) {
                    tester = listener([this](const AirFile& file) {
                        if (isRequest(file.name)) {
                            QMetaObject::invokeMethod(this, [this, file] { takeRequest(file); }, Qt::QueuedConnection);
                            return;
                        }
                        const sstvimage::Picture picture = sstvimage::decode(file.data);
                        QMetaObject::invokeMethod(
                            this, [this, file, picture] { takeTestFile(file, picture); }, Qt::QueuedConnection);
                    });
                    shownTest = {};
                }
                if (!chunk.watched && !(chunk.test && tester)) {
                    continue;
                }
                if (chunk.watched && !monitor) {
                    monitor = listener([this](const AirFile& file) {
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
            const bool toTester = chunk.test && tester;
            FileEar& ear = toTester ? *tester : chunk.own ? *monitor : *receiver;
            samples.resize(chunk.pcm.size() / 2);
            for (std::size_t i = 0; i < samples.size(); ++i) {
                std::int16_t value = 0;
                std::memcpy(&value, chunk.pcm.data() + 2 * i, 2);
                samples[i] = float(value) / 32'768.0F;
            }
            ear.feed(samples.data(), samples.size());
            if (tester && !chunk.own) {
                tester->feed(samples.data(), samples.size()); // so that it notices the end
            }

            unreported += samples.size();
            if (unreported < kReportEvery) {
                continue;
            }
            unreported = 0;
            Report report;
            report.heard = ear.heard();
            if (tester && !chunk.own && report.heard.signal == Heard::Signal::Receiving) {
                tester.reset(); // another station: the test is over
            }
            report.test = tester && (toTester || !chunk.own);
            report.own = chunk.own && !report.test;
            if (report.test && !toTester) {
                report.heard = tester->heard();
            }
            Heard others = !report.own ? report.heard : tester ? tester->heard() : receiver->heard();
            report.gap = std::move(others.gap);
            report.older = std::move(others.older);
            Shown& shown = report.test ? shownTest : report.own ? shownOwn : shownOther;
            Heard sofar; // stays here, the picture made from it goes on
            sofar.start = std::exchange(report.heard.start, {});
            sofar.holes = std::exchange(report.heard.holes, {});
            const std::size_t known = sofar.start.size() - std::size_t(countOf(sofar.holes));
            if (!report.heard.request && report.heard.id != shown.file && report.heard.id >= 0) {
                shown.file = report.heard.id;
                report.newFile = !report.heard.done;
                shown.bytes = 0;
            }
            if (known > shown.bytes && Clock::now() >= nextPicture) {
                const Clock::time_point begun = Clock::now();
                report.start = pictureSoFar(sofar);
                shown.bytes = known;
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

void FileModem::take(const Report& report) {
    const Heard& s = report.heard;
    const bool receiving = s.signal == Heard::Signal::Receiving;
    if (receiving && !report.own && !transmitting_) {
        busyMs_ = nowMs(); // also far below the noise
    }
    if (!running_) {
        showsOwn_ = false;
    } else if (report.own && !showsOwn_) {
        showsOwn_ = true;
        before_ = {picture_, pictureInfo_};
        setPicture({}, ownInfo(true));
    } else if (!report.own && showsOwn_) {
        leaveOwn(receiving);
    }
    if (report.own && running_ && receiving && s.measured) {
        if (ownSnr_.empty()) {
            ownPower_ = sender_.station ? sender_.station().power : QString();
        }
        ownSnr_.push_back(s.snrDb);
    } else if (!report.own) {
        finishMeasuring();
    }
    state_[QStringLiteral("own")] = report.own;
    state_[QStringLiteral("test")] = report.test;
    gap_ = report.gap;
    state_[QStringLiteral("missing")] = countOf(gap_.missing);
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
    segments.reserve(qsizetype(s.segments.size()));
    for (const std::uint8_t there : s.segments) {
        segments += QLatin1Char(there != 0 ? '1' : '0');
    }
    state_[QStringLiteral("running")] = running_.load();
    state_[QStringLiteral("signal")] = !running_ || s.signal == Heard::Signal::Searching ? QStringLiteral("searching")
                                       : receiving                                       ? QStringLiteral("receiving")
                                                                                         : QStringLiteral("ended");
    for (const QString& key : std::as_const(detailKeys_)) {
        state_.remove(key); // of the last signal
    }
    detailKeys_ = s.details.keys();
    state_.insert(s.details);
    state_[QStringLiteral("snrDb")] = s.snrDb;
    state_[QStringLiteral("offsetHz")] = s.offsetHz;
    state_[QStringLiteral("name")] = QString::fromStdString(s.name);
    state_[QStringLiteral("file")] = !datafile::extensionOf(QString::fromStdString(s.name)).isEmpty();
    state_[QStringLiteral("callsign")] = QString::fromLatin1(s.callsign.data(), qsizetype(s.callsign.size()));
    state_[QStringLiteral("received")] = s.received;
    state_[QStringLiteral("total")] = s.total;
    state_[QStringLiteral("done")] = s.done;
    state_[QStringLiteral("segments")] = segments;
    state_[QStringLiteral("droppedS")] = droppedS_.load();
    const bool own = report.own || report.test;
    // The own request is no picture: the one it is about stays.
    const bool newFile = report.newFile && !(report.test && job_ == Job::Request);
    if (own || newFile) {
        state_[QStringLiteral("path")] = QString();
    }
    const QVariantMap arriving = own ? ownInfo(true) : infoOf({}, true, sstvimage::Error::None);
    if (newFile) {
        state_[QStringLiteral("rejected")] = QString();
        setPicture({}, arriving);
    }
    // Whoever looks at an older picture keeps it until the next file begins.
    if (!report.start.isNull() && pictureInfo_.value(QStringLiteral("partial")).toBool()) {
        setPicture(report.start, arriving);
    }
    Q_EMIT stateChanged();
}

// What is known about asking goes over to the gaps of this report.
void FileModem::updateOpen(const Report& report) {
    std::vector<Gap> gaps = report.older;
    if (!report.gap.missing.empty()) {
        gaps.insert(gaps.begin(), report.gap);
    }
    std::vector<Open> before = std::exchange(open_, {});
    const double here = sender_.station ? sender_.station().frequencyHz : 0.0;
    for (Gap& gap : gaps) {
        const auto known = std::find_if(before.begin(), before.end(), [&](const Open& o) {
            return o.gap.id == gap.id && o.gap.unitBytes == gap.unitBytes && o.gap.units == gap.units;
        });
        Open open;
        if (known != before.end()) {
            open = std::move(*known);
        } else {
            autoNotBeforeMs_ = 0; // somebody sends something else, so no answer comes any more
        }
        if (countOf(open.gap.missing) != countOf(gap.missing)) {
            open.frequencyHz = here;
            open.heardMs = nowMs();
        }
        open.gap = std::move(gap);
        open_.push_back(std::move(open));
    }
    const Station s = sender_.station ? sender_.station() : Station();
    state_[QStringLiteral("open")] = int(std::count_if(open_.begin(), open_.end(), [&](const Open& o) {
        return canAsk(o, s) || (!gap_.missing.empty() && o.gap.id == gap_.id);
    }));
}

// Still on the frequency of the file, and its sender probably still there.
bool FileModem::canAsk(const Open& open, const Station& station) const {
    return std::abs(station.frequencyHz - open.frequencyHz) <= kAutoToleranceHz &&
           nowMs() - open.heardMs <= std::int64_t(kAskWithinS * 1'000.0);
}

// In turn: first what was never asked for, then what was asked for longest ago. Only what
// goes out without another click, or everything.
FileModem::Open* FileModem::nextToAsk(bool onlyPending) {
    const Station s = sender_.station ? sender_.station() : Station();
    Open* next = nullptr;
    for (Open& open : open_) {
        const bool pending = open.due || (autoRequest_ && open.autoCount < kMaxAutoRequests);
        if (canAsk(open, s) && (pending || !onlyPending) && (!next || open.askedMs < next->askedMs)) {
            next = &open;
        }
    }
    return next;
}

// Called with every report, four times a second. Asks for missing segments once the
// transmission is over, the frequency still the same and the station free: of every file
// with "autoRequest", after requestMissing() of those it left for later.
void FileModem::updateAutoRequest(const Report& report) {
    const auto pending = [this](std::int64_t at) {
        autoAtMs_ = at;
        state_[QStringLiteral("autoS")] = at == 0 ? 0 : int(std::max<std::int64_t>(1, (at - nowMs() + 999) / 1'000));
    };
    updateOpen(report);
    const Station s = sender_.station ? sender_.station() : Station();
    const bool receiving = report.heard.signal == Heard::Signal::Receiving;
    if (receiving && !report.own && autoNotBeforeMs_ > nowMs()) {
        // Others ask as well: the answer comes after them.
        autoNotBeforeMs_ = nowMs() + std::int64_t(autoTiming_.answerS * 1'000.0);
    }
    const QString why = problem();
    for (Open& open : open_) {
        // Not at some later time, when nobody expects it any more.
        open.due = open.due && running_ && canAsk(open, s) && (why.isEmpty() || why == QLatin1String("busy"));
    }
    const QString phase = sending_.value(QStringLiteral("phase")).toString();
    if (!running_ || report.own || receiving || transmitting_ || !why.isEmpty() ||
        (!phase.isEmpty() && phase != QLatin1String("waiting")) || nextToAsk(true) == nullptr) {
        pending(0);
        return;
    }
    const std::int64_t now = nowMs();
    const bool unanswered = std::any_of(open_.begin(), open_.end(), [this](const Open& o) {
        return o.gap.id == askedId_ && countOf(o.gap.missing) == askedMissing_;
    });
    if (unanswered && now < autoNotBeforeMs_) {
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
        Open& open = *nextToAsk(true);
        open.autoCount += open.due ? 0 : 1;
        log::info(traits_.log, "Fehlende Segmente ohne Klick angefordert: " + open.gap.name);
        request(open);
    }
}

void FileModem::setSelfTest(bool on) {
    if (on != selfTest_) {
        selfTest_ = on;
        Q_EMIT selfTestChanged();
    }
}

void FileModem::setAutoRequest(bool on) {
    if (on == autoRequest_) {
        return;
    }
    autoRequest_ = on;
    autoAtMs_ = 0;
    for (Open& open : open_) {
        open.autoCount = 0;
        open.due = false;
    }
    state_[QStringLiteral("autoS")] = 0;
    Q_EMIT autoRequestChanged();
    Q_EMIT stateChanged();
}

void FileModem::cancelAutoRequest() {
    autoAtMs_ = 0;
    for (Open& open : open_) {
        open.autoCount = kMaxAutoRequests;
        open.due = false;
    }
    state_[QStringLiteral("autoS")] = 0;
    Q_EMIT stateChanged();
}

// Called with every report, too. Sends requested segments again once nobody is heard any
// more, the frequency still the one of the picture and the station free.
void FileModem::updateAutoResend(const Report& report) {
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
    if (!autoResend_ || !running_ || report.own || report.heard.signal == Heard::Signal::Receiving || transmitting_ ||
        wanted == sent_.end() || !problem().isEmpty() || (!phase.isEmpty() && phase != QLatin1String("waiting"))) {
        pending(0);
        return;
    }
    const std::int64_t now = nowMs();
    pending(autoResendAtMs_ == 0 ? now + std::int64_t(autoTiming_.resendS * 1'000.0) : autoResendAtMs_);
    if (now >= autoResendAtMs_) {
        pending(0);
        ++wanted->autoResends;
        log::info(traits_.log, "Segmente automatisch nachgesendet, " + std::to_string(wanted->autoResends) + ". Mal");
        resend(*wanted);
    }
}

void FileModem::setAutoResend(bool on) {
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

void FileModem::cancelAutoResend() {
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
void FileModem::leaveOwn(bool receiving) {
    if (!receiving && gap_.missing.empty()) {
        return;
    }
    showsOwn_ = false;
    if (pictureInfo_.value(QStringLiteral("own")).toBool()) { // otherwise one from the list was chosen
        setPicture(before_.picture, before_.info);
    }
    before_ = {};
}

// The own transmission is over: its median S/N counts from now on.
void FileModem::finishMeasuring() {
    std::vector<double> all = std::exchange(ownSnr_, {});
    if (all.size() < traits_.enough) {
        return;
    }
    const auto middle = all.begin() + std::ptrdiff_t(all.size() / 2);
    std::nth_element(all.begin(), middle, all.end());
    measuredDb_ = *middle;
    measuredAt_ = QDateTime::currentDateTimeUtc();
    measuredPower_ = ownPower_;
    updateAdvice();
}

// With another power or band the measured S/N says nothing any more.
void FileModem::updateAdvice() {
    const Station s = sender_.station ? sender_.station() : Station();
    const bool here = onQo100(s.frequencyHz);
    if (measuredAt_.isValid() && (!here || s.power != measuredPower_)) {
        measuredAt_ = {};
    }
    QVariantMap now{{QStringLiteral("state"), here ? QStringLiteral("unknown") : QString()}};
    if (measuredAt_.isValid()) {
        now = adviceFor(measuredDb_);
        bool fits = true;
        for (const QString& key : adviceKeys()) {
            fits = fits && now.value(key) == format_.value(key);
        }
        now.insert({{QStringLiteral("state"), QStringLiteral("known")},
                    {QStringLiteral("snrDb"), measuredDb_},
                    {QStringLiteral("utc"), measuredAt_},
                    {QStringLiteral("fits"), fits}});
    }
    if (now != advice_) {
        advice_ = now;
        Q_EMIT adviceChanged();
    }
}

void FileModem::applyAdvice() {
    const QVariantMap wanted = advice_; // changes with every value set
    if (wanted.value(QStringLiteral("state")) == QLatin1String("known")) {
        for (const QString& key : adviceKeys()) {
            setTxFormat(key, wanted.value(key));
        }
    }
}

// Complete, only to look at. A file or a message has no picture.
void FileModem::takeOwnFile(const sstvimage::Picture& picture) {
    if (showsOwn_ && pictureInfo_.value(QStringLiteral("own")).toBool()) {
        setPicture(picture.image, ownInfo(false));
    }
}

// Likewise, unless one from the list was chosen meanwhile. A message is listed as the other
// station would see it.
void FileModem::takeTestFile(const AirFile& file, const sstvimage::Picture& picture) {
    if (datafile::extensionOf(QString::fromStdString(file.name)) == QLatin1String("txt") &&
        datafile::fits(QStringLiteral("txt"), file.data) && file.data.size() <= kMaxMessageBytes) {
        addMessage(QDateTime::currentDateTimeUtc(),
                   QString::fromLatin1(file.callsign.data(), qsizetype(file.callsign.size())),
                   datafile::decodeText(file.data, qsizetype(kMaxMessageBytes)), false);
    }
    if (pictureInfo_.value(QStringLiteral("own")).toBool()) {
        setPicture(picture.image, ownInfo(false));
    }
}

// `extension`: what it is stored as, empty for what is not kept.
void FileModem::takeFile(const AirFile& file, const sstvimage::Picture& picture, const QString& extension) {
    const QDateTime utc = QDateTime::currentDateTimeUtc();
    const QString callsign = QString::fromLatin1(file.callsign.data(), qsizetype(file.callsign.size()));
    if (extension.isEmpty()) {
        log::info(traits_.log, "Weder Bild noch erlaubte Datei, verworfen: " + file.name);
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
        log::warning(traits_.log, "Nicht gespeichert: " + error.toStdString());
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
void FileModem::takeRequest(const AirFile& file) {
    const std::optional<Request> request = readRequest(file);
    if (!request) {
        log::info(traits_.log, "Unlesbare Anforderung von " + file.callsign);
        return;
    }
    const auto found = std::find_if(sent_.begin(), sent_.end(), [&](const Sent& s) {
        return s.id == request->id && s.unitBytes == request->unitBytes &&
               request->missing.back().from + request->missing.back().count <= s.units;
    });
    if (found == sent_.end()) {
        log::info(traits_.log, "Anforderung von " + file.callsign + " fuer eine Datei, die nicht von hier ist");
        return;
    }
    Sent sent = std::move(*found);
    sent_.erase(found);
    sent.missing = united(sent.missing, request->missing);
    const QString callsign = QString::fromLatin1(file.callsign.data(), qsizetype(file.callsign.size()));
    if (!callsign.isEmpty() && !sent.callsigns.contains(callsign)) {
        sent.callsigns << callsign;
    }
    sent_.push_front(std::move(sent));
    showRequests();
}

void FileModem::showRequests() {
    requests_.clear();
    for (const Sent& s : sent_) {
        if (!s.missing.empty()) {
            requests_ << QVariantMap{
                {QStringLiteral("name"), s.name},
                {QStringLiteral("callsigns"), s.callsigns.join(QStringLiteral(", "))},
                {QStringLiteral("missing"), countOf(s.missing)},
                {QStringLiteral("total"), s.units},
                {QStringLiteral("seconds"), wayToRepeat(s.way).seconds(s.file.name, s.file.data.size(), s.missing)}};
        }
    }
    Q_EMIT requestsChanged();
}

void FileModem::setPicture(const QImage& image, const QVariantMap& info) {
    if (info.value(QStringLiteral("partial")).toBool()) {
        ++showing_; // a picture still loading from the list comes too late
    }
    picture_ = image;
    pictureInfo_ = info;
    pictureInfo_[QStringLiteral("empty")] = image.isNull();
    Q_EMIT pictureChanged();
}

void FileModem::refresh() {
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

void FileModem::show(const QString& path) {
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

QImage FileModem::thumbnail(const QString& path) {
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

void FileModem::openFolder() const {
    const QString folder = pictureInfo_.value(QStringLiteral("file")).toBool() ? fileFolder() : pictureFolder();
    if (!folder.isEmpty() && QDir().mkpath(folder) && !qEnvironmentVariableIsSet("STYXMTR_NO_OPEN")) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    }
}

void FileModem::setRepeat(bool on) {
    if (on == repeat_) {
        return;
    }
    repeat_ = on;
    QSettings().setValue(setting("repeat"), on);
    if (!on) {
        untickSent(); // switched off while it goes on: what is out is out
    }
    Q_EMIT repeatChanged();
}

void FileModem::setRepeatMinutes(int minutes) {
    const int wanted = std::clamp(minutes, 1, 60);
    if (wanted != repeatMinutes_) {
        repeatMinutes_ = wanted;
        QSettings().setValue(setting("repeatMinutes"), wanted);
        Q_EMIT repeatChanged();
    }
}

// So that the next send() does not send them once more.
void FileModem::untickSent() {
    for (int i = 0; i < sendFiles_.size(); ++i) {
        const QVariantMap entry = sendFiles_[i].toMap();
        if (entry.value(QStringLiteral("checked")).toBool() &&
            gone_.contains(entry.value(QStringLiteral("path")).toString())) {
            setSendChecked(i, false);
        }
    }
    gone_.clear();
}

void FileModem::setMonitor(bool on) {
    if (on != monitor_) {
        monitor_ = on;
        QSettings().setValue(setting("monitor"), on);
        Q_EMIT monitorChanged();
    }
}

void FileModem::addSendFiles(const QList<QUrl>& files) {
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

void FileModem::setSendChecked(int index, bool on) {
    if (index < 0 || index >= sendFiles_.size()) {
        return;
    }
    QVariantMap entry = sendFiles_[index].toMap();
    entry[QStringLiteral("checked")] = on;
    sendFiles_[index] = entry;
    saveSendList();
    Q_EMIT sendFilesChanged();
}

void FileModem::removeSendFile(int index) {
    if (index < 0 || index >= sendFiles_.size()) {
        return;
    }
    sendFiles_.removeAt(index);
    saveSendList();
    Q_EMIT sendFilesChanged();
}

void FileModem::saveSendList() const {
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
    settings.setValue(setting("sendFiles"), paths);
    settings.setValue(setting("sendChecked"), checked);
}

// -- Sending ---------------------------------------------------------------------

void FileModem::setSender(Sender sender) {
    sender_ = std::move(sender);
    updateSendInfo();
    updateAdvice();
}

QVariantMap FileModem::txFormat() const {
    return format_;
}

void FileModem::setTxFormat(const QString& key, const QVariant& value) {
    QVariant wanted = value;
    if (!format_.contains(key) || !offered(key, value) || format_.value(key) == value ||
        !wanted.convert(format_.value(key).metaType())) {
        return;
    }
    format_[key] = wanted;
    QSettings().setValue(setting("tx/") + key, wanted);
    Q_EMIT sendSettingsChanged();
}

QStringList FileModem::ticked() const {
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
QString FileModem::readyKey(const QString& path) const {
    const QFileInfo file(path);
    return QStringLiteral("%1|%2|%3|%4|%5")
        .arg(path)
        .arg(file.lastModified().toMSecsSinceEpoch())
        .arg(file.size())
        .arg(format_.value(QStringLiteral("size")).toInt())
        .arg(format_.value(QStringLiteral("quality")).toString());
}

bool FileModem::isDataMode(const QString& mode) {
    return mode == QLatin1String("USB-D") || mode == QLatin1String("LSB-D");
}

bool FileModem::inUse() const {
    return (running_ && panels_ > 0) || !sending_.value(QStringLiteral("phase")).toString().isEmpty();
}

void FileModem::panelShown(bool on) {
    panels_ = std::max(0, panels_ + (on ? 1 : -1));
    Q_EMIT panelsChanged();
}

// Why nothing can be sent now; "" if it can. What goes out without a click needs the data
// mode to be there already.
QString FileModem::problem() const {
    const QString why = problemBesidesMode();
    const bool fits = !sender_.station || isDataMode(sender_.station().mode);
    return why.isEmpty() && !fits ? QStringLiteral("mode") : why;
}

QString FileModem::problemBesidesMode() const {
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
    return s.onAir && !playing_ ? QStringLiteral("busy") : QString();
}

// For what the operator sends with a click. False: it cannot go out.
bool FileModem::enterDataMode() {
    if (problem() == QLatin1String("mode") && sender_.setMode) {
        sender_.setMode(QStringLiteral("USB-D"));
    }
    return problem().isEmpty();
}

sstvimage::Prepared FileModem::prepare(const std::vector<std::uint8_t>& file, int size,
                                       strippicture::Quality quality) const {
    return sstvimage::prepare(file, size, sstvimage::bitsFor(quality));
}

void FileModem::updateSendInfo() {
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
                pool_.start([this, path, key, size = format_.value(QStringLiteral("size")).toInt(),
                             quality = qualityOf(format_.value(QStringLiteral("quality")).toString())] {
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
                        ready.picture = extension.isEmpty() ? prepare({bytes.begin(), bytes.end()}, size, quality)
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
            const double length = wayFor(bytes).seconds(airName(path, found->picture), bytes, {});
            seconds += length;
            longest = std::max(longest, length);
            ++count;
        }
    }
    ready_.removeIf([&](const auto& entry) { return !keys.contains(entry.key()); });

    const Station s = sender_.station ? sender_.station() : Station();
    const QString station = problemBesidesMode();
    QString why = station;
    if (why.isEmpty() && s.pttLimitS > 0 && longest > s.pttLimitS) {
        why = QStringLiteral("tooLong");
    }
    if (why.isEmpty() && count == 0) {
        why = QStringLiteral("none");
    }
    const QVariantMap info{{QStringLiteral("count"), count},
                           {QStringLiteral("seconds"), seconds},
                           {QStringLiteral("longestS"), longest},
                           {QStringLiteral("preparing"), preparing},
                           {QStringLiteral("failed"), failed},
                           {QStringLiteral("problem"), why},
                           {QStringLiteral("station"), station}};
    if (info != sendInfo_) {
        sendInfo_ = info;
        Q_EMIT sendInfoChanged();
    }
}

void FileModem::stationChanged() {
    const QString why = problem();
    if (playing_ && !why.isEmpty()) {
        stopSending(); // the mode was changed or the rig is gone
        sending_[QStringLiteral("error")] = why;
        Q_EMIT sendingChanged();
    }
    updateAdvice();
    // Every step of the dial comes here; look at the files only if it matters.
    const Station s = sender_.station ? sender_.station() : Station();
    const QString summary = QString::number(s.pttLimitS);
    // Against what is shown: updateSendInfo() also runs without coming through here.
    if (summary != stationShown_ || problemBesidesMode() != sendInfo_.value(QStringLiteral("station")).toString()) {
        stationShown_ = summary;
        updateSendInfo();
    }
}

void FileModem::send() {
    updateSendInfo();
    const QString why = sendInfo_.value(QStringLiteral("problem")).toString();
    if (!sending_.value(QStringLiteral("phase")).toString().isEmpty() || !why.isEmpty() ||
        sendInfo_.value(QStringLiteral("preparing")).toBool() || !enterDataMode()) {
        return;
    }
    finishSending({});
    nextRound();
}

// The ticked pictures from the first one on.
void FileModem::nextRound() {
    round_ = ticked();
    sending_ = {{QStringLiteral("phase"), QStringLiteral("preparing")},
                {QStringLiteral("count"), round_.size()},
                {QStringLiteral("index"), 0},
                {QStringLiteral("error"), QString()}};
    nextPicture();
}

// Something between two pictures or rounds, or on its own. False: not now.
bool FileModem::beginExtra() {
    const QString phase = sending_.value(QStringLiteral("phase")).toString();
    if ((!phase.isEmpty() && phase != QLatin1String("waiting")) || !enterDataMode()) {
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

void FileModem::requestMissing() {
    Open* first = nextToAsk(false);
    if (first == nullptr && !gap_.missing.empty() && !open_.empty()) {
        first = &open_.front(); // on another frequency by now: the operator decides
    }
    if (first == nullptr || !request(*first)) {
        return;
    }
    const Station s = sender_.station ? sender_.station() : Station();
    for (Open& open : open_) {
        open.due = &open != first && canAsk(open, s);
    }
}

bool FileModem::request(Open& open) {
    const Gap gap = open.gap;
    if (!beginExtra()) {
        return false;
    }
    open.due = false;
    open.askedMs = nowMs();
    autoAtMs_ = 0; // asked by hand: no second one right behind it
    askedId_ = gap.id;
    askedMissing_ = countOf(gap.missing);
    autoNotBeforeMs_ = nowMs() + std::int64_t(autoTiming_.answerS * 1'000.0);
    AirFile file = gap.request();
    file.callsign = sender_.station().callsign.toStdString();
    file.number = requestNumber_;
    requestNumber_ = (requestNumber_ + 1) % 3;
    transmit(Job::Request, gap.way, file, QString::fromStdString(gap.name));
    return true;
}

void FileModem::resend() {
    const auto wanted = std::find_if(sent_.begin(), sent_.end(), [](const Sent& s) { return !s.missing.empty(); });
    if (wanted != sent_.end()) {
        resend(*wanted);
    }
}

bool FileModem::resend(const Sent& wanted) {
    if (!beginExtra()) {
        return false;
    }
    autoResendAtMs_ = 0;
    resendId_ = wanted.id;
    transmit(Job::Resend, wayToRepeat(wanted.way), wanted.file, wanted.name, wanted.missing);
    return true;
}

void FileModem::addMessage(const QDateTime& utc, const QString& callsign, const QString& text, bool own) {
    messages_.prepend(QVariantMap{{QStringLiteral("utc"), utc},
                                  {QStringLiteral("callsign"), callsign},
                                  {QStringLiteral("text"), text},
                                  {QStringLiteral("own"), own}});
    messages_.resize(std::min(messages_.size(), qsizetype(kMaxMessages)));
    Q_EMIT messagesChanged();
}

double FileModem::messageSeconds(const QString& text) const {
    const std::size_t bytes = datafile::encodeText(text.simplified().left(kMaxMessage)).size();
    return bytes == 0 ? 0.0 : wayFor(bytes).seconds(messageName(), bytes, {});
}

void FileModem::listened(double snrDb) {
    if (transmitting_ || nowMs() - txEndMs_ < std::int64_t(kAfterTxS * 1000)) {
        return; // the own signal
    }
    const double hz = sender_.station ? sender_.station().frequencyHz : 0.0;
    const bool here = std::abs(hz - listenedHz_) <= kAutoToleranceHz;
    listenedHz_ = hz;
    if (busyMs_ == 0 || !here || !(snrDb < kFreeSnrDb)) {
        busyMs_ = nowMs();
    }
}

bool FileModem::frequencyFree() const {
    const bool here = sender_.station && std::abs(sender_.station().frequencyHz - listenedHz_) <= kAutoToleranceHz;
    return here && busyMs_ != 0 && nowMs() - busyMs_ >= std::int64_t(autoTiming_.freeS * 1'000.0);
}

bool FileModem::sendMessageIfFree(const QString& text) {
    if (!frequencyFree()) {
        return false;
    }
    sendMessage(text);
    return true;
}

void FileModem::sendMessage(const QString& text) {
    const QString line = text.simplified().left(kMaxMessage);
    if (line.isEmpty() || !beginExtra()) {
        return;
    }
    AirFile file;
    file.name = messageName();
    file.callsign = sender_.station().callsign.toStdString();
    file.data = datafile::encodeText(line);
    messageText_ = line;
    transmit(Job::Message, wayFor(file.data.size()), file, QString::fromStdString(file.name));
}

void FileModem::stopSending() {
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

void FileModem::finishSending(const QString& error) {
    ++sendRun_;
    round_.clear();
    path_.clear();
    gone_.clear();
    resume_ = false;
    progress_.stop();
    sending_ = {{QStringLiteral("phase"), QString()}, {QStringLiteral("error"), error}};
    Q_EMIT sendingChanged();
}

void FileModem::nextPicture() {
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
        next(true); // the panel names it, the others go out
        return;
    }
    path_ = path;
    AirFile file;
    file.name = airName(path, ready->picture);
    file.callsign = sender_.station().callsign.toStdString();
    file.data = ready->picture.data;
    transmit(Job::Picture, wayFor(file.data.size()), file, QFileInfo(path).fileName());
}

// One transmission: made in pool_, then handed to the transmitter.
void FileModem::transmit(Job job, const Way& way, const AirFile& file, const QString& name, const Parts& only) {
    job_ = job;
    sending_[QStringLiteral("phase")] = QStringLiteral("preparing");
    sending_[QStringLiteral("kind")] = job == Job::Request   ? QStringLiteral("request")
                                       : job == Job::Resend  ? QStringLiteral("resend")
                                       : job == Job::Message ? QStringLiteral("message")
                                                             : QStringLiteral("picture");
    sending_[QStringLiteral("name")] = name;
    sending_[QStringLiteral("limited")] = false;
    Q_EMIT sendingChanged();
    pool_.start([this, way, file, only, name, run = sendRun_] {
        std::vector<std::int16_t> pcm;
        Sent sent;
        double seconds = 0.0;
        qint64 bytes = 0;
        QString error;
        try {
            const Made t = way.make(file, only);
            seconds = t.seconds;
            bytes = qint64(file.data.size());
            if (!only.empty()) { // the last part may reach beyond the end
                bytes = std::min(bytes, qint64(countOf(only)) * t.unitBytes);
            }
            sent = {t.id, t.units, t.unitBytes, way, file, name, {}, {}, 0.0, 0};
            pcm.reserve(t.audio.size());
            for (const float v : t.audio) {
                pcm.push_back(std::int16_t(std::lround(double(v) * 32'767.0)));
            }
        } catch (const std::exception& failure) {
            error = QString::fromUtf8(failure.what());
        }
        QMetaObject::invokeMethod(
            this,
            [this, run, seconds, bytes, error, sent, pcm = std::move(pcm)]() mutable {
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
                lengthS_ = seconds;
                spare_ = sent.way.spare;
                if (!sender_.play(std::move(pcm))) {
                    playing_ = false;
                    finishSending(QStringLiteral("refused"));
                    return;
                }
                if (job_ == Job::Picture || job_ == Job::Message) {
                    // The same picture again: who asked for what stays.
                    auto known = std::find_if(sent_.begin(), sent_.end(),
                                              [&](const Sent& s) { return s.id == sent.id; });
                    if (known == sent_.end()) {
                        sent_.push_front(sent);
                        sent_.resize(std::min(sent_.size(), kMaxSent));
                        known = sent_.begin();
                    }
                    known->way = sent.way;
                    known->frequencyHz = sender_.station().frequencyHz;
                    known->autoResends = 0;
                }
                sending_[QStringLiteral("phase")] = QStringLiteral("sending");
                sending_[QStringLiteral("lengthS")] = seconds;
                sending_[QStringLiteral("bytes")] = bytes;
                sending_[QStringLiteral("positionS")] = 0.0;
                progress_.start();
                Q_EMIT sendingChanged();
            },
            Qt::QueuedConnection);
    });
}

void FileModem::played(bool complete) {
    // The transmitter tells everybody; it may have been the signal of another modem.
    if (std::exchange(playing_, false)) {
        next(complete);
    }
}

void FileModem::next(bool complete) {
    if (job_ == Job::Request) { // the time for an answer counts from its end
        autoNotBeforeMs_ = nowMs() + std::int64_t(autoTiming_.answerS * 1'000.0);
    }
    if (sending_.value(QStringLiteral("phase")).toString().isEmpty()) {
        return; // stopped by the operator
    }
    if (!complete) {
        if (job_ == Job::Resend) {
            cancelAutoResend(); // broken off: the operator decides
        } else if (job_ == Job::Request) {
            cancelAutoRequest();
        }
        finishSending(QStringLiteral("aborted"));
        return;
    }
    progress_.stop();
    if (job_ == Job::Resend) {
        const auto done = std::find_if(sent_.begin(), sent_.end(), [this](const Sent& s) { return s.id == resendId_; });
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

void FileModem::showProgress() {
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

void FileModem::reduced(double db) {
    constexpr double kNoticeableDb = 0.5;
    if (playing_ && db > kNoticeableDb && !sending_.value(QStringLiteral("limited")).toBool()) {
        sending_[QStringLiteral("limited")] = true;
        Q_EMIT sendingChanged();
    }
}

} // namespace styxmtr::app
