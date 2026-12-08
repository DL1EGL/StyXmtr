#include "app/iq_recorder.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QSettings>

#include <cmath>
#include <exception>

#include "app/recorder.h"

namespace styxmtr::app {

using wire::Value;

namespace {

const QString kBitsKey = QStringLiteral("recording/iq_bits");
const QString kSplitKey = QStringLiteral("recording/iq_split_mb");
const QString kLastKey = QStringLiteral("recording/iq_last");

QString clock(double seconds) {
    const auto s = static_cast<qint64>(std::max(0.0, std::floor(seconds)));
    if (s >= 3600) {
        return QStringLiteral("%1:%2:%3")
            .arg(s / 3600)
            .arg((s / 60) % 60, 2, 10, QLatin1Char('0'))
            .arg(s % 60, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

QString size(double bytes) {
    if (bytes >= 1024.0 * 1024.0 * 1024.0) {
        return QStringLiteral("%1 GB").arg(QLocale().toString(bytes / (1024.0 * 1024.0 * 1024.0), 'f', 2));
    }
    return QStringLiteral("%1 MB").arg(QLocale().toString(bytes / (1024.0 * 1024.0), 'f', 0));
}

QString text(const Value& v) {
    return v.kind() == Value::Kind::String ? QString::fromStdString(v.asString()) : QString();
}

double number(const Value& v) {
    return v.isNumber() ? v.asDouble() : 0.0;
}

} // namespace

IqRecorder::IqRecorder(QObject* parent) : QObject(parent) {
    timer_.setInterval(250);
    connect(&timer_, &QTimer::timeout, this, &IqRecorder::poll);
    publish(Value::null());
}

int IqRecorder::bits() const {
    return QSettings().value(kBitsKey, 16).toInt() == 32 ? 32 : 16;
}

void IqRecorder::setBits(int bits) {
    QSettings().setValue(kBitsKey, bits == 32 ? 32 : 16);
    Q_EMIT settingsChanged();
}

int IqRecorder::splitMb() const {
    const int mb = QSettings().value(kSplitKey, 0).toInt();
    return mb == 1024 || mb == 2048 ? mb : 0;
}

void IqRecorder::setSplitMb(int mb) {
    QSettings().setValue(kSplitKey, mb == 1024 || mb == 2048 ? mb : 0);
    Q_EMIT settingsChanged();
}

void IqRecorder::setUnavailable(const QString& reason) {
    unavailable_ = reason;
    if (reason.isEmpty()) {
        timer_.start();
        poll();
    } else {
        timer_.stop();
        publish(Value::null());
    }
}

void IqRecorder::setNote(const QString& note) {
    note_ = note;
    state_.insert(QStringLiteral("note"), note_);
    Q_EMIT stateChanged();
}

void IqRecorder::choose(const QUrl& file) {
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    if (path.isEmpty()) {
        return;
    }
    selected_ = path;
    setNote(QStringLiteral("Gewählt: %1").arg(QFileInfo(path).fileName()));
}

void IqRecorder::toggleRecord() {
    if (!unavailable_.isEmpty() || !call_) {
        setNote(unavailable_);
        return;
    }
    try {
        const Value status = call_("iq_status", {});
        if (!status.get("recording").isNull()) {
            const QString path = text(status.get("recording").get("path"));
            call_("iq_record_stop", {});
            if (!path.isEmpty()) {
                QSettings().setValue(kLastKey, path);
                selected_.clear();
            }
            poll();
            return;
        }
        const QString folder = folder_ ? folder_() : QString();
        if (!QDir().mkpath(folder)) {
            setNote(QStringLiteral("Ordner lässt sich nicht anlegen: %1").arg(folder));
            return;
        }
        const double center = number(status.get("center_hz"));
        const QString base = QDir(folder).filePath(Recorder::baseName(QDateTime::currentDateTimeUtc(), center) +
                                                   QStringLiteral("_IQ"));
        const auto split = static_cast<std::int64_t>(splitMb()) * 1024 * 1024;
        call_("iq_record_start", {Value::string(QDir::toNativeSeparators(base).toStdString()), Value::integer(bits()),
                                  Value::integer(split)});
        note_.clear();
    } catch (const std::exception& error) {
        setNote(QString::fromUtf8(error.what()));
        return;
    }
    poll();
}

void IqRecorder::play() {
    if (!unavailable_.isEmpty() || !call_) {
        setNote(unavailable_);
        return;
    }
    try {
        if (state_.value(QStringLiteral("playing")).toBool()) {
            call_("iq_play_stop", {});
            poll();
            return;
        }
        const QString path = !selected_.isEmpty() ? selected_ : QSettings().value(kLastKey).toString();
        if (path.isEmpty()) {
            setNote(QStringLiteral("Noch keine I/Q-Aufnahme. IQ Record nimmt auf, IQ File wählt eine."));
            return;
        }
        if (!QFileInfo::exists(path)) {
            setNote(QStringLiteral("Nicht mehr da: %1").arg(path));
            return;
        }
        call_("iq_play_start", {Value::string(QDir::toNativeSeparators(path).toStdString())});
        note_.clear();
    } catch (const std::exception& error) {
        setNote(QString::fromUtf8(error.what()));
        return;
    }
    poll();
}

void IqRecorder::poll() {
    if (!unavailable_.isEmpty() || !call_) {
        return;
    }
    try {
        publish(call_("iq_status", {}));
    } catch (const std::exception&) {
        publish(Value::null()); // the rig is closing; the next tick will see it
    }
}

void IqRecorder::publish(const Value& status) {
    QVariantMap s;
    s.insert(QStringLiteral("available"), unavailable_.isEmpty() && !status.isNull());
    s.insert(QStringLiteral("reason"), unavailable_);
    const Value& rec = status.isNull() ? status : status.get("recording");
    const Value& play = status.isNull() ? status : status.get("playing");
    const bool recording = rec.kind() == Value::Kind::Map;
    const bool playing = play.kind() == Value::Kind::Map;
    s.insert(QStringLiteral("recording"), recording);
    s.insert(QStringLiteral("playing"), playing);
    if (recording) {
        s.insert(QStringLiteral("elapsed"), clock(number(rec.get("seconds"))));
        s.insert(QStringLiteral("size"), size(number(rec.get("bytes"))));
        s.insert(QStringLiteral("parts"), int(number(rec.get("files"))));
        s.insert(QStringLiteral("dropped"), int(number(rec.get("dropped"))));
        s.insert(QStringLiteral("file"), QFileInfo(text(rec.get("current"))).fileName());
        const QString error = text(rec.get("error"));
        if (!error.isEmpty()) {
            note_ = QStringLiteral("Abgebrochen: %1").arg(error);
        }
    }
    if (playing) {
        const double length = number(play.get("length_s"));
        const double position = number(play.get("position_s"));
        s.insert(QStringLiteral("left"), clock(length - position));
        s.insert(QStringLiteral("left_s"), length - position);
        s.insert(QStringLiteral("length_s"), length);
        s.insert(QStringLiteral("file"), QFileInfo(text(play.get("path"))).fileName());
    }
    if (!status.isNull()) {
        QString rigNote = text(status.get("note"));
        // Only a new message from the rig replaces our own (e.g. "Gewählt: ...").
        if (rigNote != rigNote_) {
            rigNote_ = rigNote;
        } else {
            rigNote.clear();
        }
        if (!rigNote.isEmpty() && !recording && !playing) {
            // "Gespeichert: <path>" shortened, "Wiedergabe zu Ende" as reported.
            note_ = rigNote.startsWith(QStringLiteral("Gespeichert: "))
                        ? QStringLiteral("Gespeichert: %1").arg(QFileInfo(rigNote.mid(13)).fileName())
                        : rigNote;
        }
    }
    s.insert(QStringLiteral("note"), unavailable_.isEmpty() ? note_ : unavailable_);
    s.insert(QStringLiteral("target"), !selected_.isEmpty()
                                           ? QFileInfo(selected_).fileName()
                                           : QFileInfo(QSettings().value(kLastKey).toString()).fileName());
    if (s != state_) {
        state_ = s;
        Q_EMIT stateChanged();
    }
}

} // namespace styxmtr::app
