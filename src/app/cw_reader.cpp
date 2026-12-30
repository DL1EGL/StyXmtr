#include "app/cw_reader.h"

#include <QClipboard>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QLocale>
#include <QMetaObject>
#include <QRegularExpression>

#include <chrono>
#include <cmath>
#include <cstring>
#include <exception>
#include <utility>

#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "styxmtr.cw";

// The receiver is silent for this long, for example because the rig was disconnected:
// then nothing more will come for the running line.
constexpr auto kNoAudio = std::chrono::seconds(3);

std::int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

std::vector<char> readModel() {
    QFile file(QStringLiteral(":/models/deepcw_narrow.onnx"));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray bytes = file.readAll();
    return {bytes.begin(), bytes.end()};
}

} // namespace

int CwLines::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : int(lines_.size());
}

QVariant CwLines::data(const QModelIndex& index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Line& line = lines_[std::size_t(index.row())];
    switch (role) {
    case Utc:
        return line.utc;
    case FrequencyHz:
        return line.frequencyHz;
    case Text:
        return line.text;
    case Pending:
        return line.pending;
    case Callsigns:
        return line.callsigns;
    default:
        return {};
    }
}

QHash<int, QByteArray> CwLines::roleNames() const {
    return {{Utc, "utc"},
            {FrequencyHz, "frequencyHz"},
            {Text, "readText"},
            {Pending, "pendingText"},
            {Callsigns, "callsigns"}};
}

void CwLines::add(Line line) {
    if (int(lines_.size()) >= kMaxLines) {
        beginRemoveRows({}, 0, 0);
        lines_.erase(lines_.begin());
        endRemoveRows();
    }
    const int row = int(lines_.size());
    beginInsertRows({}, row, row);
    lines_.push_back(std::move(line));
    endInsertRows();
}

void CwLines::replaceLast(Line line) {
    if (lines_.empty()) {
        return;
    }
    lines_.back() = std::move(line);
    const QModelIndex last = index(int(lines_.size()) - 1);
    Q_EMIT dataChanged(last, last);
}

void CwLines::removeLast() {
    if (lines_.empty()) {
        return;
    }
    const int row = int(lines_.size()) - 1;
    beginRemoveRows({}, row, row);
    lines_.pop_back();
    endRemoveRows();
}

void CwLines::clear() {
    beginResetModel();
    lines_.clear();
    endResetModel();
}

CwReader::CwReader(QObject* parent) : QObject(parent) {
    timer_.setInterval(100);
    connect(&timer_, &QTimer::timeout, this, &CwReader::poll);
    timer_.start();
}

CwReader::~CwReader() {
    stop();
}

bool CwReader::isCwMode(const QString& mode) {
    return mode == QLatin1String("CW") || mode == QLatin1String("CW-R") || mode == QLatin1String("CW-D") ||
           mode == QLatin1String("CW-R-D");
}

QStringList CwReader::callsignsIn(const QString& text) {
    static const QRegularExpression call(
        QStringLiteral("^(?:[A-Z]{1,2}|[A-Z][0-9]|[0-9][A-Z]{1,2})[0-9]{1,4}[A-Z]{1,4}$"));
    static const QRegularExpression locator(QStringLiteral("^[A-R]{2}[0-9]{2}[A-X]{2}$"));
    static const QRegularExpression space(QStringLiteral("[ .,?]+"));
    QStringList out;
    for (const QString& word : text.split(space, Qt::SkipEmptyParts)) {
        // "UR5NN" is a report without its space, not a station.
        if (word.endsWith(QLatin1String("5NN")) || out.contains(word)) {
            continue;
        }
        for (const QString& part : word.split(QLatin1Char('/'))) {
            if (call.match(part).hasMatch() && !locator.match(part).hasMatch()) {
                out << word;
                break;
            }
        }
    }
    return out;
}

void CwReader::setSource(Source source) {
    source_ = std::move(source);
    poll();
}

bool CwReader::ownTransmission() const {
    return transmitting_ || nowMs() - txEndMs_ < std::int64_t(kAfterTxS * 1000);
}

void CwReader::feed(const std::string& pcm) {
    if (!running_ || pcm.empty()) {
        return;
    }
    {
        std::lock_guard lock(mutex_);
        // Tagged on arrival, not when the decoder gets to it: it may lag behind.
        queue_.push_back({pcm, frequencyHz_, pitchHz_, !cwMode_ || ownTransmission()});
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

double CwReader::backlogS() const {
    std::lock_guard lock(mutex_);
    return double(queuedBytes_) / 2.0 / kFeedRateHz;
}

void CwReader::setTransmitting(bool on) {
    if (!on && transmitting_) {
        txEndMs_ = nowMs();
    }
    transmitting_ = on;
}

void CwReader::start() {
    if (running_) {
        return;
    }
    stop(); // a thread that ended with an error is still to be joined
    error_.clear();
    toneHz_ = 0.0;
    {
        std::lock_guard lock(mutex_);
        queue_.clear();
        queuedBytes_ = 0;
        stopWanted_ = false;
    }
    droppedS_ = 0.0;
    poll();
    running_ = true;
    worker_ = std::thread(&CwReader::work, this);
    Q_EMIT stateChanged();
}

void CwReader::stop() {
    {
        std::lock_guard lock(mutex_);
        stopWanted_ = true;
    }
    wake_.notify_one();
    if (worker_.joinable()) {
        worker_.join();
    }
    if (running_.exchange(false)) {
        Q_EMIT stateChanged();
    }
}

void CwReader::clear() {
    lines_.clear();
    open_ = false;
}

void CwReader::copyToClipboard() const {
    QString all;
    for (const CwLines::Line& line : lines_.lines()) {
        all += QStringLiteral("%1  %2 kHz  %3\n")
                   .arg(line.utc, QLocale().toString(line.frequencyHz / 1000.0, 'f', 1), line.text + line.pending);
    }
    QGuiApplication::clipboard()->setText(all);
}

void CwReader::poll() {
    if (source_) {
        const Receiver receiver = source_();
        frequencyHz_ = receiver.frequencyHz;
        pitchHz_ = receiver.pitchHz;
        cwMode_ = isCwMode(receiver.mode);
    }
    if (QVariantMap now = state(); now != shown_) {
        shown_ = std::move(now);
        Q_EMIT stateChanged();
    }
}

QVariantMap CwReader::state() const {
    return {{QStringLiteral("running"), bool(running_)},
            {QStringLiteral("error"), error_},
            {QStringLiteral("cwMode"), bool(cwMode_)},
            {QStringLiteral("transmitting"), ownTransmission()},
            {QStringLiteral("toneHz"), running_ ? toneHz_ : 0.0},
            {QStringLiteral("droppedS"), double(droppedS_)}};
}

// Text for the running line, or for a new one if none is running.
void CwReader::put(const QString& text, const QString& pending, double frequencyHz) {
    CwLines::Line line;
    if (open_) {
        line = lines_.lines().back();
    } else {
        line.utc = QDateTime::currentDateTimeUtc().toString(QStringLiteral("HH:mm"));
        line.frequencyHz = frequencyHz;
    }
    const auto fresh = [&](const QString& more) {
        return line.text.isEmpty() && more.startsWith(QLatin1Char(' ')) ? more.mid(1) : more;
    };
    if (!text.isEmpty()) {
        line.text += fresh(text);
        line.callsigns = callsignsIn(line.text);
    }
    line.pending = fresh(pending);
    if (line.text.isEmpty() && line.pending.isEmpty()) {
        if (open_) { // what was there has turned out to be nothing
            lines_.removeLast();
            open_ = false;
        }
        return;
    }
    if (open_) {
        lines_.replaceLast(std::move(line));
    } else {
        lines_.add(std::move(line));
        open_ = true;
    }
}

void CwReader::apply(const std::vector<dsp::cw::Event>& events, const std::string& pending, double toneHz,
                     double frequencyHz) {
    using Kind = dsp::cw::Event::Kind;
    const auto finish = [&] {
        if (open_) {
            put({}, {}, frequencyHz);
        }
        open_ = false;
    };
    for (const dsp::cw::Event& event : events) {
        if (event.kind != Kind::Text) {
            finish();
            continue;
        }
        QString text = QString::fromStdString(event.text);
        // Something that never pauses, a beacon for example: in pieces.
        if (open_ && lines_.lines().back().text.size() >= kLineChars) {
            if (const qsizetype space = text.indexOf(QLatin1Char(' ')); space >= 0) {
                put(text.left(space), {}, frequencyHz);
                finish();
                text = text.mid(space);
            }
        }
        put(text, {}, frequencyHz);
    }
    if (!pending.empty() || open_) {
        put({}, QString::fromStdString(pending), frequencyHz);
    }
    toneHz_ = toneHz;
}

void CwReader::work() {
    threads::nameCurrentThread("plutotrx-cwread");
    try {
        read();
    } catch (const std::exception& failure) {
        const QString reason = QString::fromStdString(failure.what());
        log::warning(kLog, failure.what());
        QMetaObject::invokeMethod(
            this,
            [this, reason] {
                stop();
                error_ = reason;
                Q_EMIT stateChanged();
            },
            Qt::QueuedConnection);
    }
}

void CwReader::read() {
    dsp::cw::Decoder decoder(readModel(), pitchHz_);
    double frequencyHz = 0.0; // of the audio the decoder has
    std::string shownPending;
    double shownTone = 0.0;
    bool fed = false; // the decoder has audio since the last flush
    const auto deliver = [&](std::vector<dsp::cw::Event> events) {
        std::string pending = decoder.pending();
        const double tone = decoder.toneHz().value_or(0.0);
        if (events.empty() && pending == shownPending && tone == shownTone) {
            return;
        }
        shownPending = pending;
        shownTone = tone;
        QMetaObject::invokeMethod(
            this,
            [this, events = std::move(events), pending = std::move(pending), tone, hz = frequencyHz] {
                apply(events, pending, tone, hz);
            },
            Qt::QueuedConnection);
    };
    const auto flush = [&] {
        if (std::exchange(fed, false)) {
            deliver(decoder.flush());
        }
    };

    for (;;) {
        Chunk chunk;
        bool silent = false;
        {
            std::unique_lock lock(mutex_);
            const auto ready = [this] { return stopWanted_ || !queue_.empty(); };
            if (fed) {
                silent = !wake_.wait_for(lock, kNoAudio, ready);
            } else {
                wake_.wait(lock, ready);
            }
            if (stopWanted_) {
                break;
            }
            if (!silent) {
                chunk = std::move(queue_.front());
                queue_.pop_front();
                queuedBytes_ -= chunk.pcm.size();
            }
        }
        if (silent || chunk.blocked) {
            flush();
            continue;
        }
        if (std::abs(chunk.frequencyHz - frequencyHz) > kNewFrequencyHz) {
            flush();
            frequencyHz = chunk.frequencyHz;
        }
        decoder.setPitch(chunk.pitchHz);
        const std::size_t n = chunk.pcm.size() / 2;
        dsp::FVec audio(n);
        for (std::size_t i = 0; i < n; ++i) {
            std::int16_t v = 0;
            std::memcpy(&v, chunk.pcm.data() + 2 * i, 2);
            audio[i] = float(v) / 32768.0f;
        }
        fed = true;
        deliver(decoder.feed(audio));
    }
    flush(); // the text on its way still arrives after stop()
}

} // namespace styxmtr::app
