#include "app/recorder.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

#include <algorithm>
#include <cmath>
#include <system_error>

#include "app/settings_file.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "plutotrx.audio";
const QString kFolderKey = QStringLiteral("recording/folder");
const QString kFormatKey = QStringLiteral("recording/format");
const QString kLastKey = QStringLiteral("recording/last");

std::filesystem::path toPath(const QString& s) {
    return std::filesystem::path(s.toStdU16String());
}

QString defaultFolder() {
    return QDir(settingsFolder()).filePath(QStringLiteral("Aufnahmen")); // ~/StyXmtr/Aufnahmen
}

QString clock(double seconds) {
    const int s = std::max(0, int(std::floor(seconds)));
    return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

} // namespace

Recorder::Recorder(QObject* parent) : QObject(parent), mp3Available_(audiofile::Mp3Encoder::available()) {
    timer_.setInterval(250);
    connect(&timer_, &QTimer::timeout, this, &Recorder::poll);
    timer_.start();
    selected_ = QSettings().value(kLastKey).toString();
    if (!selected_.isEmpty() && !QFileInfo::exists(selected_)) {
        selected_.clear();
    }
}

Recorder::~Recorder() {
    recording_ = false;
    recWake_.notify_all();
    if (writer_.joinable()) {
        writer_.join();
    }
}

QString Recorder::baseName(const QDateTime& utc, double frequencyHz) {
    const double khz = std::round(frequencyHz / 10.0) / 100.0; // to 10 Hz
    QString f = QString::number(khz, 'f', 2);
    while (f.endsWith(QLatin1Char('0'))) {
        f.chop(1);
    }
    if (f.endsWith(QLatin1Char('.'))) {
        f.chop(1);
    }
    return utc.toUTC().toString(QStringLiteral("yyyyMMdd_HHmmss")) + QStringLiteral("UTC_") + f + QStringLiteral("kHz");
}

QString Recorder::folder() const {
    return QSettings().value(kFolderKey, defaultFolder()).toString();
}

void Recorder::setFolder(const QString& path) {
    const QString clean = QDir::cleanPath(path.trimmed());
    QSettings settings;
    if (clean.isEmpty() || clean == defaultFolder()) {
        settings.remove(kFolderKey);
    } else {
        settings.setValue(kFolderKey, clean);
    }
    Q_EMIT settingsChanged();
}

QUrl Recorder::folderUrl() const {
    return QUrl::fromLocalFile(folder());
}

void Recorder::setFolderUrl(const QUrl& url) {
    if (url.isLocalFile()) {
        setFolder(url.toLocalFile());
    }
}

QString Recorder::format() const {
    const QString f = QSettings().value(kFormatKey, QStringLiteral("wav")).toString();
    return f == QLatin1String("mp3") ? f : QStringLiteral("wav");
}

void Recorder::setFormat(const QString& format) {
    QSettings().setValue(kFormatKey, format == QLatin1String("mp3") ? QStringLiteral("mp3") : QStringLiteral("wav"));
    Q_EMIT settingsChanged();
}

void Recorder::setNote(const QString& text) {
    note_ = text;
    Q_EMIT stateChanged();
}

// -- Recording ----------------------------------------------------------------

void Recorder::toggleRecord() {
    if (recording_) {
        recording_ = false;
        recWake_.notify_all();
        setNote(QStringLiteral("Speichert %1 ...").arg(QFileInfo(recTarget_).fileName()));
        return;
    }
    {
        std::lock_guard lock(recMutex_);
        if (saving_) {
            note_ = QStringLiteral("Die letzte Aufnahme wird noch gespeichert");
            Q_EMIT stateChanged();
            return;
        }
    }
    if (writer_.joinable()) {
        writer_.join();
    }
    const QString dir = folder();
    std::error_code error;
    std::filesystem::create_directories(toPath(dir), error);
    if (!QFileInfo(dir).isDir()) {
        setNote(QStringLiteral("Ordner %1 nicht anzulegen").arg(dir));
        return;
    }
    const bool mp3 = format() == QLatin1String("mp3") && mp3Available_;
    const QString base = QDir(dir).filePath(baseName(QDateTime::currentDateTimeUtc(), frequency_ ? frequency_() : 0.0));
    recTarget_ = base + (mp3 ? QStringLiteral(".mp3") : QStringLiteral(".wav"));
    const std::filesystem::path raw = toPath(base + QStringLiteral(".part.wav"));
    {
        std::lock_guard lock(recMutex_);
        queue_.clear();
        micQueue_.clear();
        saving_ = true;
        finished_.clear();
        failed_.clear();
    }
    {
        std::lock_guard lock(micMutex_);
        micUp_.reset();
    }
    recValues_ = 0;
    recStart_ = std::chrono::steady_clock::now();
    recording_ = true;
    writer_ = std::thread([this, raw, target = toPath(recTarget_), mp3] { writerLoop(raw, target, mp3); });
    note_.clear();
    log::info(kLog, "Aufnahme: " + recTarget_.toStdString());
    Q_EMIT stateChanged();
}

void Recorder::feed(const std::string& pcm) {
    if (!recording_ || pcm.empty()) {
        return;
    }
    {
        std::lock_guard lock(recMutex_);
        queue_.push_back(pcm);
    }
    recWake_.notify_one();
}

void Recorder::feedMic(const std::vector<float>& audio) {
    if (!recording_ || audio.empty()) {
        return;
    }
    dsp::CVec up;
    {
        std::lock_guard lock(micMutex_);
        dsp::CVec in(audio.size());
        for (std::size_t i = 0; i < audio.size(); ++i) {
            in[i] = dsp::cf(audio[i], 0.0f);
        }
        up = micUp_(in);
    }
    std::lock_guard lock(recMutex_);
    micQueue_.reserve(micQueue_.size() + up.size());
    for (const dsp::cf& v : up) {
        micQueue_.push_back(v.real());
    }
}

void Recorder::writerLoop(std::filesystem::path raw, std::filesystem::path target, bool mp3) {
    threads::nameCurrentThread("plutotrx-record");
    audiofile::WavWriter writer;
    bool good = writer.open(raw, kRecordRateHz);
    std::vector<std::int16_t> values;
    // The microphone in step with receive: first a reserve, then it runs along
    // until it is empty (transmission over).
    std::deque<float> mic;
    bool micFlowing = false;
    std::size_t rxSinceMic = 0; // receive samples since the last microphone block
    for (;;) {
        std::deque<std::string> taken;
        std::vector<float> newMic;
        {
            std::unique_lock lock(recMutex_);
            recWake_.wait_for(lock, std::chrono::milliseconds(200), [this] { return !queue_.empty() || !recording_; });
            taken.swap(queue_);
            newMic.swap(micQueue_);
            if (taken.empty() && !recording_) {
                break;
            }
        }
        mic.insert(mic.end(), newMic.begin(), newMic.end());
        if (!newMic.empty()) {
            rxSinceMic = 0;
        }
        if (mic.size() > kMicMaxBacklog) {
            // Receive has stalled: do not deliver microphone audio from long ago.
            mic.erase(mic.begin(), mic.begin() + std::ptrdiff_t(mic.size() - kMicPrefill));
        }
        // A remainder without new supply (transmission over) also goes out after the reserve.
        if (!micFlowing && (mic.size() >= kMicPrefill || (!mic.empty() && rxSinceMic >= kMicPrefill))) {
            micFlowing = true;
        }
        for (const std::string& pcm : taken) {
            values.resize(pcm.size() / 2);
            for (std::size_t i = 0; i < values.size(); ++i) {
                values[i] = std::int16_t(std::uint8_t(pcm[2 * i]) | (std::uint8_t(pcm[2 * i + 1]) << 8));
            }
            if (micFlowing) {
                const std::size_t n = std::min(values.size(), mic.size());
                for (std::size_t i = 0; i < n; ++i) {
                    const double sum = double(values[i]) + double(mic[i]) * 32767.0;
                    values[i] = std::int16_t(std::lround(std::clamp(sum, -32768.0, 32767.0)));
                }
                mic.erase(mic.begin(), mic.begin() + std::ptrdiff_t(n));
                micFlowing = !mic.empty();
            }
            rxSinceMic += values.size();
            good = writer.write(values.data(), values.size()) && good;
            recValues_ += std::int64_t(values.size());
        }
    }
    good = writer.close() && good;
    // No boost: the recording keeps the level at which it was received.
    constexpr double gainDb = 0.0;
    std::string why = good ? audiofile::finish(raw, target, mp3, gainDb) : std::string("nicht zu schreiben");
    std::filesystem::path stored = target;
    if (!why.empty() && mp3) {
        // MP3 did not work: then at least as WAV.
        stored = std::filesystem::path(target).replace_extension(".wav");
        if (audiofile::finish(raw, stored, false, gainDb).empty()) {
            why = "MP3 ging nicht (" + why + "), als WAV gespeichert";
        }
    }
    std::error_code ignored;
    std::filesystem::remove(raw, ignored);
    const QString name = QString::fromStdU16String(stored.u16string());
    log::info(kLog, "Aufnahme fertig: " + name.toStdString() + (why.empty() ? "" : " - " + why));
    std::lock_guard lock(recMutex_);
    saving_ = false;
    if (std::filesystem::exists(stored, ignored)) {
        finished_ = name;
        failed_ = QString::fromStdString(why);
    } else {
        failed_ = QStringLiteral("Aufnahme nicht gespeichert: %1").arg(QString::fromStdString(why));
    }
}

// -- Playback -----------------------------------------------------------------

void Recorder::choose(const QUrl& file) {
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    if (path.isEmpty()) {
        return;
    }
    selected_ = path;
    setNote(QStringLiteral("Gewählt: %1").arg(QFileInfo(path).fileName()));
}

void Recorder::play() {
    {
        std::lock_guard lock(playMutex_);
        if (playingNow_) {
            stopPending_ = true; // the PTT drops in the next microphone cycle
            return;
        }
    }
    if (playCheck_) {
        if (const std::string why = playCheck_(); !why.empty()) {
            setNote(QString::fromStdString(why));
            return;
        }
    }
    if (selected_.isEmpty()) {
        setNote(QStringLiteral("Noch keine Aufnahme: erst Record oder File"));
        return;
    }
    auto reader = std::make_unique<audiofile::Reader>();
    if (const std::string why = reader->open(toPath(selected_), kPlayRateHz); !why.empty()) {
        setNote(QStringLiteral("%1: %2").arg(QFileInfo(selected_).fileName(), QString::fromStdString(why)));
        return;
    }
    {
        std::lock_guard lock(playMutex_);
        length_ = reader->length();
        reader_ = std::move(reader);
        played_ = 0;
        tailLeft_ = std::size_t(kTailS * kPlayRateHz);
        playingNow_ = true;
        startPending_ = true;
        stopPending_ = false;
        ended_ = false;
    }
    note_.clear();
    Q_EMIT stateChanged();
}

bool Recorder::playing() const {
    std::lock_guard lock(playMutex_);
    return playingNow_;
}

void Recorder::cancelPlayback() {
    std::lock_guard lock(playMutex_);
    if (playingNow_) {
        playingNow_ = false;
        startPending_ = false;
        stopPending_ = false;
        reader_.reset();
    }
}

std::optional<std::vector<std::int16_t>> Recorder::step(std::size_t count, VoiceKeyer::Ptt& ptt) {
    std::lock_guard lock(playMutex_);
    ptt = VoiceKeyer::Ptt::Keep;
    if (!playingNow_) {
        return std::nullopt;
    }
    if (stopPending_) {
        playingNow_ = false;
        stopPending_ = false;
        startPending_ = false;
        reader_.reset();
        ptt = VoiceKeyer::Ptt::Off;
        return std::nullopt;
    }
    if (startPending_) {
        startPending_ = false;
        ptt = VoiceKeyer::Ptt::On;
    }
    std::vector<std::int16_t> out(count, 0);
    const std::size_t got = reader_ ? reader_->read(out.data(), count) : 0;
    played_ += got;
    if (got < count) {
        const std::size_t silent = count - got;
        tailLeft_ = tailLeft_ > silent ? tailLeft_ - silent : 0;
        if (tailLeft_ == 0) {
            ptt = VoiceKeyer::Ptt::Off;
            playingNow_ = false;
            ended_ = true;
            reader_.reset();
        }
    }
    return out;
}

void Recorder::poll() {
    {
        std::lock_guard lock(recMutex_);
        if (!finished_.isEmpty()) {
            selected_ = finished_;
            QSettings().setValue(kLastKey, finished_);
            note_ = failed_.isEmpty() ? QStringLiteral("Gespeichert: %1").arg(QFileInfo(finished_).fileName())
                                      : failed_;
            finished_.clear();
            failed_.clear();
        } else if (!failed_.isEmpty()) {
            note_ = failed_;
            failed_.clear();
        }
    }
    Q_EMIT stateChanged();
}

QVariantMap Recorder::state() const {
    QVariantMap out;
    const bool rec = recording_;
    out.insert(QStringLiteral("recording"), rec);
    double elapsed = 0.0;
    if (rec) {
        elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - recStart_).count();
    }
    out.insert(QStringLiteral("elapsed_s"), elapsed);
    out.insert(QStringLiteral("elapsed"), clock(elapsed));
    {
        std::lock_guard lock(recMutex_);
        out.insert(QStringLiteral("saving"), saving_ && !rec);
    }
    {
        std::lock_guard lock(playMutex_);
        out.insert(QStringLiteral("playing"), playingNow_);
        const double left = length_ > played_ ? double(length_ - played_) / kPlayRateHz : 0.0;
        out.insert(QStringLiteral("left_s"), playingNow_ ? left : 0.0);
        out.insert(QStringLiteral("left"), clock(std::ceil(left)));
        out.insert(QStringLiteral("length_s"), double(length_) / kPlayRateHz);
    }
    out.insert(QStringLiteral("file"), selected_.isEmpty() ? QString() : QFileInfo(selected_).fileName());
    out.insert(QStringLiteral("file_path"), selected_);
    out.insert(QStringLiteral("target"), rec ? QFileInfo(recTarget_).fileName() : QString());
    out.insert(QStringLiteral("note"), note_);
    return out;
}

} // namespace styxmtr::app
