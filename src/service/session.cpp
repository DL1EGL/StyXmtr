#include "core/numtext.h"
#include "service/session.h"

#include <QDir>
#include <QFileInfo>
#include <QThread>

#include <algorithm>
#include <chrono>

#include "base/log.h"
#include "base/threads.h"
#include "core/config.h"
#include "device/calibrate.h"
#include "wire/json.h"

namespace styxmtr::service {

using wire::Value;

namespace {

Value errorValue(const std::string& type, const std::string& message) {
    Value err = Value::map();
    err.set("type", Value::string(type));
    err.set("original", Value::string(type));
    err.set("message", Value::string(message));
    return err;
}

Value replyHeader(const Value& id) {
    Value header = Value::map();
    header.set("id", id);
    return header;
}

const Value& orEmpty(const Value& value, const Value& fallback) {
    return value.isNull() ? fallback : value;
}

std::string text(const Value& value) {
    return value.kind() == Value::Kind::String ? value.asString() : std::string();
}

// Releases the PTT if a rig is there; reported only if it was transmitting
// (like release_ptt in pluto_service.py, the Python service in the AdalmPluto
// project).
void releaseOn(const std::shared_ptr<rig::Rig>& rig, const std::string& why) {
    if (!rig) {
        return;
    }
    const bool wasSending = rig->transmitting();
    try {
        rig->releasePtt();
    } catch (const std::exception& error) {
        log::error(log::kService, "PlutoTRX-Dienst: PTT liess sich nicht loslassen (" + why + "): " + error.what());
        return;
    }
    if (wasSending) {
        log::warning(log::kService, "PlutoTRX-Dienst: PTT losgelassen - " + why);
    } else {
        log::info(log::kService, "PlutoTRX-Dienst: " + why + " (es wurde nicht gesendet)");
    }
}

} // namespace

Session::Session(QTcpSocket* socket, std::string pending, SessionOptions options, std::string peer)
    : socket_(socket), pending_(std::move(pending)), options_(std::move(options)), peer_(std::move(peer)) {
    socket_->setParent(nullptr);
}

Session::~Session() {
    delete socket_;
    if (thread_ != nullptr) {
        thread_->quit();
    }
}

void Session::start() {
    thread_ = new QThread();
    thread_->setObjectName(QStringLiteral("pluto-session"));
    moveToThread(thread_);
    socket_->moveToThread(thread_);
    connect(thread_, &QThread::started, this, &Session::begin);
    connect(thread_, &QThread::finished, thread_, &QObject::deleteLater);
    thread_->start();
}

void Session::begin() {
    threads::nameCurrentThread("pluto-session");
    pool_.setMaxThreadCount(kWorkers);
    socket_->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    if (options_.net) {
        socket_->setSocketOption(QAbstractSocket::KeepAliveOption, 1);
    }
    connect(socket_, &QTcpSocket::readyRead, this, &Session::onReadyRead);
    connect(socket_, &QTcpSocket::disconnected, this, &Session::finish);
    connect(socket_, &QTcpSocket::errorOccurred, this, [this] {
        if (socket_->state() != QAbstractSocket::ConnectedState) {
            finish();
        }
    });
    connect(socket_, &QTcpSocket::bytesWritten, this, &Session::flush);
    logSink_ = log::addSink([this](int level, const std::string& name, const std::string& line) {
        Value header = Value::map();
        header.set("ev", Value::string("log"));
        header.set("name", Value::string(name));
        header.set("level", Value::integer(level));
        header.set("msg", Value::string(line));
        post(std::move(header), {}, false);
    });
    lastHeard_.start();
    watchTimer_ = new QTimer(this);
    connect(watchTimer_, &QTimer::timeout, this, &Session::watch);
    watchTimer_->start(100);
    if (!pending_.empty()) {
        reader_.feed(pending_.data(), pending_.size());
        pending_.clear();
    }
    onReadyRead();
    if (socket_->state() != QAbstractSocket::ConnectedState) {
        finish();
    }
}

void Session::drop() {
    QMetaObject::invokeMethod(
        this,
        [this] {
            if (socket_ != nullptr) {
                socket_->abort();
            }
            finish();
        },
        Qt::QueuedConnection);
}

// -- incoming ---------------------------------------------------------------

void Session::onReadyRead() {
    if (finished_ || closing_) {
        return;
    }
    const QByteArray data = socket_->readAll();
    reader_.feed(data.constData(), static_cast<std::size_t>(data.size()));
    try {
        while (!closing_) {
            std::optional<wire::Message> message = reader_.next();
            if (!message) {
                break;
            }
            handle(std::move(*message));
        }
    } catch (const std::exception& error) {
        // Not only WireError: a field of the wrong type (such as "nr":"x") also
        // throws, and from this slot that would terminate the whole process
        // without releasing the PTT. This way only this session ends, and
        // finish() closes the rig.
        log::warning(log::kService, std::string("PlutoTRX-Dienst: Leitung kaputt: ") + error.what());
        socket_->abort();
        finish();
    }
}

void Session::handle(wire::Message message) {
    lastHeard_.restart();
    releasedInSilence_ = false;
    const std::string op = text(message.header.get("op"));
    if (op == "ack") {
        acknowledged(); // no reply, no pool: immediately
        return;
    }
    if (message.header.get("nr").asBool()) {
        // TX audio without acknowledgement: here, in the order of the wire
        // protocol; the pool could reorder.
        writeQuietly(message);
        return;
    }
    if (op == "shutdown") {
        closeRig();
        Value header = replyHeader(message.header.get("id"));
        header.set("ok", Value::boolean(true));
        post(std::move(header), Value::boolean(true), true);
        closing_ = true;
        flush();
        return;
    }
    pool_.start([this, message = std::move(message)]() mutable { serve(std::move(message)); });
}

void Session::serve(wire::Message message) {
    const Value id = message.header.get("id");
    try {
        Value result = dispatch(message);
        Value header = replyHeader(id);
        header.set("ok", Value::boolean(true));
        post(std::move(header), std::move(result), true);
    } catch (const rig::RigException& error) {
        Value header = replyHeader(id);
        header.set("err", errorValue(error.type(), error.what()));
        post(std::move(header), {}, false);
    } catch (const std::exception& error) {
        Value header = replyHeader(id);
        header.set("err", errorValue("RuntimeError", error.what()));
        post(std::move(header), {}, false);
    }
}

std::shared_ptr<rig::Rig> Session::currentRig() {
    std::lock_guard lock(mutex_);
    return rig_;
}

std::shared_ptr<rig::Rig> Session::needRig() {
    std::shared_ptr<rig::Rig> rig = currentRig();
    if (!rig) {
        throw rig::RigException("RuntimeError", "noch kein Rig - zuerst 'create'");
    }
    return rig;
}

Value Session::dispatch(const wire::Message& message) {
    const Value& header = message.header;
    const std::string op = text(header.get("op"));
    if (op == "create") {
        return create(header);
    }
    if (op == "calibrate") {
        return calibrate(header);
    }
    if (op == "names") {
        return names();
    }
    if (op == "call") {
        const std::string name = text(header.get("name"));
        member(header, true);
        static const Value emptyList = Value::list();
        static const Value emptyMap = Value::map();
        const Value args = wire::decode(orEmpty(header.get("args"), emptyList), message.blobs);
        const Value kw = wire::decode(orEmpty(header.get("kw"), emptyMap), message.blobs);
        return needRig()->call(name, rig::Args(args, kw));
    }
    if (op == "get") {
        member(header, false);
        return needRig()->get(text(header.get("name")));
    }
    if (op == "audio_open") {
        return audioOpen(header);
    }
    if (op == "audio") {
        return audio(message);
    }
    if (op == "threads") {
        return threads::cpuSeconds();
    }
    if (op == "ping") {
        return Value::boolean(true);
    }
    if (op == "files") {
        return listFiles();
    }
    if (op == "file") {
        return readFile(header);
    }
    throw rig::valueError("unbekannter Auftrag '" + op + "'");
}

Value Session::member(const Value& header, bool wantMethod) {
    const std::string name = text(header.get("name"));
    if (name.empty() || name.front() == '_') {
        throw rig::attributeError("'" + name + "' ist nicht freigegeben");
    }
    const std::shared_ptr<rig::Rig> rig = currentRig();
    if (!rig) {
        throw rig::RigException("RuntimeError", "noch kein Rig - zuerst 'create'");
    }
    const rig::Names known = rig->names();
    const bool isMethod = std::find(known.methods.begin(), known.methods.end(), name) != known.methods.end();
    const bool isAttr = std::find(known.attrs.begin(), known.attrs.end(), name) != known.attrs.end();
    if (wantMethod && !isMethod) {
        if (isAttr) {
            throw rig::typeError("'" + name + "' ist keine Methode");
        }
        throw rig::attributeError("'PlutoRig' object has no attribute '" + name + "'");
    }
    if (!wantMethod && isMethod) {
        throw rig::typeError("'" + name + "' ist eine Methode");
    }
    return {};
}

namespace {

Value namesOf(const rig::Rig& rig) {
    const rig::Names known = rig.names();
    Value out = Value::map();
    Value methods = Value::list();
    for (const std::string& name : known.methods) {
        methods.append(Value::string(name));
    }
    Value attrs = Value::list();
    for (const std::string& name : known.attrs) {
        attrs.append(Value::string(name));
    }
    out.set("methods", std::move(methods));
    out.set("attrs", std::move(attrs));
    return out;
}

} // namespace

Value Session::create(const Value& header) {
    if (options_.hub) {
        // Outside the lock: the hub logs when attaching, and this session passes
        // log lines on to its client, under the same lock (under MSVC:
        // "resource deadlock would occur").
        if (currentRig()) {
            throw rig::RigException("RuntimeError", "dieser Dienst haelt schon ein Rig");
        }
        rig::SweepSink sink;
        if (header.get("sweeps").asBool()) {
            sink = [this](Value sweep) { onSweep(std::move(sweep)); };
        }
        std::shared_ptr<rig::Rig> view = options_.hub->attach(std::move(sink), peer_, header.get("allow_tx").asBool());
        std::lock_guard lock(mutex_);
        rig_ = std::move(view);
        return namesOf(*rig_);
    }
    std::lock_guard lock(mutex_);
    if (rig_) {
        throw rig::RigException("RuntimeError", "dieser Dienst haelt schon ein Rig");
    }
    if (calibrating_) {
        throw rig::RigException("RuntimeError", "dieser Dienst kalibriert gerade");
    }
    static const Value emptyMap = Value::map();
    const Value config = wire::decode(orEmpty(header.get("config"), emptyMap), {});
    rig::SweepSink sink;
    if (header.get("sweeps").asBool()) {
        sink = [this](Value sweep) { onSweep(std::move(sweep)); };
    }
    rig_ = rig::makeRig(config, header.get("allow_tx").asBool(), std::move(sink), options_.forceFake);
    const rig::Names known = rig_->names();
    Value out = Value::map();
    Value methods = Value::list();
    for (const std::string& name : known.methods) {
        methods.append(Value::string(name));
    }
    Value attrs = Value::list();
    for (const std::string& name : known.attrs) {
        attrs.append(Value::string(name));
    }
    out.set("methods", std::move(methods));
    out.set("attrs", std::move(attrs));
    return out;
}

// Receive calibration at the computer the Pluto hangs on, instead of `create`: the
// measurement sets sample rate and gain itself and needs the device to itself. Nothing
// is stored here, the client keeps the values and sends them along with its next `create`.
Value Session::calibrate(const Value& header) {
    if (options_.hub) {
        throw rig::RigException("RuntimeError", "Ein freigegebenes Rig lässt sich nicht von hier aus kalibrieren. Das "
                                                "geht nur in dem StyXmtr, das es freigibt.");
    }
    static const Value emptyMap = Value::map();
    const core::Config config = core::Config::fromDict(wire::decode(orEmpty(header.get("config"), emptyMap), {}));
    const Value wanted = wire::decode(orEmpty(header.get("options"), emptyMap), {});
    device::CalibrationOptions options;
    if (const Value& seconds = wanted.get("seconds"); seconds.isNumber()) {
        options.seconds = std::clamp(seconds.asDouble(), 0.1, 10.0);
    }
    if (const Value& runs = wanted.get("runs"); runs.isNumber()) {
        options.runs = int(std::clamp<std::int64_t>(runs.asInt(), 1, 10));
    }
    if (const Value& gains = wanted.get("gains_db"); gains.kind() == Value::Kind::List && !gains.items().empty()) {
        options.gainsDb.clear();
        for (const Value& gain : gains.items()) {
            if (gain.isNumber() && options.gainsDb.size() < 12) {
                options.gainsDb.push_back(std::clamp(gain.asDouble(), 0.0, 73.0));
            }
        }
    }
    options.progress = [this](const std::string& line) {
        if (finished_) {
            // The client is gone: give the device back after the current step.
            throw device::CalibrationFailed("Kalibrierung abgebrochen: Verbindung beendet");
        }
        Value event = Value::map();
        event.set("ev", Value::string("calibration"));
        event.set("text", Value::string(line));
        post(std::move(event), {}, false);
    };
    {
        std::lock_guard lock(mutex_);
        if (rig_ || calibrating_) {
            throw rig::RigException("RuntimeError", "dieser Dienst haelt schon ein Rig");
        }
        calibrating_ = true;
    }
    const auto done = [this] {
        std::lock_guard lock(mutex_);
        calibrating_ = false;
    };
    log::info(log::kService, "PlutoTRX-Dienst: Kalibrierung für " + peer_);
    try {
        Value report = device::calibrateDevice(config, options, options_.forceFake).asValue();
        done();
        return report;
    } catch (...) {
        done();
        throw;
    }
}

Value Session::names() {
    const std::shared_ptr<rig::Rig> rig = currentRig();
    if (!rig) {
        throw rig::RigException("RuntimeError", "noch kein Rig - zuerst 'create'");
    }
    const rig::Names known = rig->names();
    Value out = Value::map();
    Value methods = Value::list();
    for (const std::string& name : known.methods) {
        methods.append(Value::string(name));
    }
    Value attrs = Value::list();
    for (const std::string& name : known.attrs) {
        attrs.append(Value::string(name));
    }
    out.set("methods", std::move(methods));
    out.set("attrs", std::move(attrs));
    return out;
}

Value Session::audioOpen(const Value& header) {
    const std::shared_ptr<rig::Rig> rig = currentRig();
    if (!rig) {
        throw rig::RigException("RuntimeError", "noch kein Rig - zuerst 'create'");
    }
    const Value& rateValue = header.get("rate");
    const int rate = rateValue.isNumber() && rateValue.asInt() > 0 ? static_cast<int>(rateValue.asInt()) : 16000;
    // without_volume: StyXmtr as the remote peer sets AF gain itself.
    const bool withoutVolume = header.get("without_volume").kind() == wire::Value::Kind::Bool &&
                               header.get("without_volume").asBool();
    std::shared_ptr<rig::Audio> audio = rig->openAudio(rate, withoutVolume);
    std::int64_t handle = 0;
    {
        std::lock_guard lock(mutex_);
        handle = nextAudio_++;
        audios_[handle] = audio;
    }
    Value out = Value::map();
    out.set("handle", Value::integer(handle));
    out.set("tx_rate", Value::integer(audio->txRate()));
    return out;
}

Value Session::audio(const wire::Message& message) {
    const Value& header = message.header;
    const std::string name = text(header.get("name"));
    if (name != "read_rx" && name != "write_tx" && name != "close") {
        throw rig::attributeError("'" + name + "' ist keine Methode des Tons");
    }
    const std::int64_t handle = header.get("h").isNumber() ? header.get("h").asInt() : 0;
    std::shared_ptr<rig::Audio> audio;
    {
        std::lock_guard lock(mutex_);
        const auto found = audios_.find(handle);
        if (found != audios_.end()) {
            audio = found->second;
            if (name == "close") {
                audios_.erase(found);
            }
        }
    }
    if (!audio) {
        return name == "close" ? Value::null() : Value::bytes({});
    }
    static const Value emptyList = Value::list();
    const Value args = wire::decode(orEmpty(header.get("args"), emptyList), message.blobs);
    if (name == "read_rx") {
        const double timeout = !args.items().empty() ? args.items()[0].asDouble() : 0.1;
        return Value::bytes(audio->readRx(timeout));
    }
    if (name == "write_tx") {
        const std::string& pcm = args.items().at(0).asString();
        const int rate = args.items().size() > 1 ? static_cast<int>(args.items()[1].asInt()) : 16000;
        return Value::integer(audio->writeTx(pcm, rate));
    }
    audio->close();
    return {};
}

Value Session::listFiles() {
    Value out = Value::list();
    const QDir dir(QString::fromStdString(options_.filesDir));
    if (options_.filesDir.empty() || !dir.exists()) {
        return out;
    }
    for (const QFileInfo& info : dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot)) {
        if (info.fileName().startsWith('.') || info.size() > kMaxFileBytes) {
            continue;
        }
        Value entry = Value::map();
        entry.set("name", Value::string(info.fileName().toStdString()));
        entry.set("size", Value::integer(info.size()));
        entry.set("mtime", Value::number(static_cast<double>(info.lastModified().toMSecsSinceEpoch()) / 1000.0));
        out.append(std::move(entry));
    }
    return out;
}

Value Session::readFile(const Value& header) {
    const std::string name = text(header.get("name"));
    if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos ||
        name.front() == '.' || name.find('\0') != std::string::npos) {
        throw rig::valueError("'" + name + "' ist kein Dateiname der Multimedia-Bake");
    }
    QFile file(QDir(QString::fromStdString(options_.filesDir)).filePath(QString::fromStdString(name)));
    if (options_.filesDir.empty() || !QFileInfo(file).isFile()) {
        throw rig::RigException("KeyError", name);
    }
    if (file.size() > kMaxFileBytes) {
        throw rig::valueError(name + " ist zu gross");
    }
    const std::int64_t start = std::max<std::int64_t>(0, header.get("offset").isNumber() ? header.get("offset").asInt()
                                                                                         : 0);
    const Value& sizeValue = header.get("size");
    const std::int64_t wanted = sizeValue.isNumber() ? sizeValue.asInt() : kFileChunkBytes;
    const std::int64_t length = std::min(kFileChunkBytes, std::max<std::int64_t>(0, wanted));
    if (!file.open(QIODevice::ReadOnly)) {
        throw rig::RigException("RuntimeError", "nicht lesbar: " + name);
    }
    file.seek(start);
    return Value::bytes(file.read(length).toStdString());
}

void Session::writeQuietly(const wire::Message& message) {
    const Value& header = message.header;
    if (text(header.get("op")) == "call" && text(header.get("name")) == "cw_key") {
        keyQuietly(message);
        return;
    }
    if (text(header.get("op")) != "audio" || text(header.get("name")) != "write_tx") {
        quietFailure("Auftrag", text(header.get("op")) + "/" + text(header.get("name")) + " braucht eine Antwort");
        return;
    }
    try {
        audio(message);
    } catch (const rig::RigException& error) {
        quietFailure(error.type(), error.what());
    } catch (const std::exception& error) {
        quietFailure("RuntimeError", error.what());
    }
}

// CW key over the network: the edges come without acknowledgement, so that
// none waits for the reply to the previous one, and are keyed here in the order
// of the wire protocol (the pool could reorder). `sent_us` is the send time on
// the peer's clock: however much longer an edge was in transit than the fastest
// one is added to its age (core::SendClock).
void Session::keyQuietly(const wire::Message& message) {
    try {
        member(message.header, true);
        static const Value emptyList = Value::list();
        static const Value emptyMap = Value::map();
        const Value args = wire::decode(orEmpty(message.header.get("args"), emptyList), message.blobs);
        const Value kw = wire::decode(orEmpty(message.header.get("kw"), emptyMap), message.blobs);
        const auto& items = args.items();
        if (items.empty()) {
            throw rig::valueError("cw_key ohne down");
        }
        double age = items.size() > 1 && items[1].isNumber() ? items[1].asDouble() : 0.0;
        if (const Value* sent = kw.find("sent_us"); sent != nullptr && sent->isNumber()) {
            const std::int64_t here = std::chrono::duration_cast<std::chrono::microseconds>(
                                          std::chrono::steady_clock::now().time_since_epoch())
                                          .count();
            age += double(cwClock_.lateness(here, sent->asInt()));
        }
        Value forward = Value::map();
        if (const Value* buffer = kw.find("buffer_us")) {
            forward.set("buffer_us", *buffer);
        }
        needRig()->call("cw_key", rig::Args(Value::list({items[0], Value::number(age)}), forward));
    } catch (const rig::RigException& error) {
        quietFailure(error.type(), error.what());
    } catch (const std::exception& error) {
        quietFailure("RuntimeError", error.what());
    }
}

void Session::quietFailure(const std::string& kind, const std::string& line) {
    {
        std::lock_guard lock(mutex_);
        if (quietErrors_.count(kind)) {
            return;
        }
        quietErrors_[kind] = true;
    }
    log::warning(log::kService, "PlutoTRX-Dienst: Sendeton ohne Quittung abgelehnt: " + line);
}

// -- outgoing ---------------------------------------------------------------

void Session::post(Value header, Value value, bool withValue) {
    std::lock_guard lock(mutex_);
    if (finished_) {
        return;
    }
    out_.emplace_back(std::move(header), std::move(value));
    outHasValue_.push_back(withValue);
    wakeWriter();
}

void Session::onSweep(Value sweep) {
    std::lock_guard lock(mutex_);
    if (finished_) {
        return;
    }
    sweeps_.push_back(std::move(sweep));
    while (sweeps_.size() > kSweepBacklog) {
        sweeps_.pop_front();
    }
    wakeWriter();
}

// Called under mutex_.
void Session::wakeWriter() {
    if (writerWoken_) {
        return;
    }
    writerWoken_ = true;
    QMetaObject::invokeMethod(this, [this] { flush(); }, Qt::QueuedConnection);
}

void Session::acknowledged() {
    {
        std::lock_guard lock(mutex_);
        sweepsInFlight_ = std::max(0, sweepsInFlight_ - 1);
    }
    flush();
}

void Session::flush() {
    if (socket_ == nullptr || socket_->state() != QAbstractSocket::ConnectedState) {
        std::lock_guard lock(mutex_);
        writerWoken_ = false;
        return;
    }
    std::deque<std::pair<Value, Value>> items;
    std::deque<bool> hasValue;
    std::optional<Value> sweep;
    {
        std::lock_guard lock(mutex_);
        writerWoken_ = false;
        items.swap(out_);
        hasValue.swap(outHasValue_);
        const bool lineBusy = options_.sweepCredits >= 0 && sweepsInFlight_ >= options_.sweepCredits;
        // Replies and events first; a sweep only if there is room.
        if (!sweeps_.empty() && !lineBusy && !closing_ && socket_->bytesToWrite() < kSweepWriteLimit) {
            sweep = std::move(sweeps_.back()); // the most recent counts
            sweeps_.clear();
            if (options_.sweepCredits >= 0) {
                ++sweepsInFlight_;
            }
        }
    }
    for (std::size_t i = 0; i < items.size(); ++i) {
        Value header = std::move(items[i].first);
        wire::Blobs blobs;
        try {
            if (hasValue[i]) {
                header.set("ok", wire::encode(items[i].second, blobs));
            }
            socket_->write(QByteArray::fromStdString(wire::pack(header, blobs)));
        } catch (const std::exception& error) {
            if (header.find("id") == nullptr) {
                continue; // an event that does not fit is dropped
            }
            Value err = replyHeader(header.get("id"));
            err.set("err", errorValue("TypeError", error.what()));
            socket_->write(QByteArray::fromStdString(wire::pack(err, {})));
        }
    }
    if (sweep) {
        Value header = Value::map();
        header.set("ev", Value::string("sweep"));
        wire::Blobs blobs;
        try {
            header.set("data", wire::encode(*sweep, blobs));
            socket_->write(QByteArray::fromStdString(wire::pack(header, blobs)));
        } catch (const std::exception&) {
            acknowledged(); // never sent, so never acknowledged
        }
    }
    if (closing_) {
        // The reply to shutdown may still go out, then it is over.
        socket_->disconnectFromHost();
        QTimer::singleShot(2000, this, [this] {
            if (socket_ != nullptr) {
                socket_->abort();
            }
            finish();
        });
    }
}

// -- watchdog ---------------------------------------------------------------

void Session::watch() {
    if (finished_) {
        return;
    }
    const double silence = static_cast<double>(lastHeard_.elapsed()) / 1000.0;
    if (options_.watchdogS > 0.0 && silence >= options_.watchdogS && !releasedInSilence_) {
        // Once per silence; only the operator can switch it back on.
        releasedInSilence_ = true;
        const std::string why = "seit " + numtext::fixed(silence, 1) + " s nichts von LogRunner gehoert";
        // In a separate thread: a hanging rig must not stall the watchdog,
        // and our own pool may be full.
        QThreadPool::globalInstance()->start([rig = currentRig(), reason = why] { releaseOn(rig, reason); });
    }
    if (options_.linkTimeoutS > 0.0) {
        if (silence >= options_.linkTimeoutS) {
            socket_->abort();
            finish();
            return;
        }
        // If the other side no longer reads (Wi-Fi gone), the session ends too.
        if (socket_->bytesToWrite() > 0) {
            if (!stalledSince_.isValid()) {
                stalledSince_.start();
            } else if (static_cast<double>(stalledSince_.elapsed()) / 1000.0 >= options_.linkTimeoutS) {
                socket_->abort();
                finish();
                return;
            }
        } else {
            stalledSince_.invalidate();
        }
    }
}

// -- end --------------------------------------------------------------------

void Session::closeRig() {
    std::shared_ptr<rig::Rig> rig;
    std::map<std::int64_t, std::shared_ptr<rig::Audio>> audios;
    {
        std::lock_guard lock(mutex_);
        rig.swap(rig_);
        audios.swap(audios_);
    }
    for (auto& [handle, audio] : audios) {
        audio->close();
    }
    if (!rig) {
        return;
    }
    // Release first, then close: a rig that hangs while closing should at least
    // no longer transmit.
    try {
        rig->releasePtt();
    } catch (const std::exception& error) {
        log::warning(log::kService, std::string("PlutoTRX-Dienst: PTT beim Schliessen: ") + error.what());
    }
    try {
        rig->close();
    } catch (const std::exception& error) {
        log::warning(log::kService, std::string("PlutoTRX-Dienst: Schliessen: ") + error.what());
    }
}

void Session::finish() {
    if (finished_.exchange(true)) {
        return;
    }
    if (watchTimer_ != nullptr) {
        watchTimer_->stop();
    }
    log::removeSink(logSink_);
    closeRig();
    pool_.clear();
    pool_.waitForDone();
    if (socket_ != nullptr && socket_->state() != QAbstractSocket::UnconnectedState) {
        socket_->abort();
    }
    Q_EMIT finished();
}

} // namespace styxmtr::service
