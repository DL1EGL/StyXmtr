// RemoteRig: a PlutoTRX service on the network, spoken to via pluto_wire
// (contract/WIRE_PROTOCOL.md). Timeouts and sequence like LogRunner's RemoteTrx.
#include <algorithm>
#include <chrono>

#include "app/rig_client.h"
#include "app/tcp_link.h"
#include "device/backend.h"
#include "base/log.h"
#include "base/threads.h"
#include "wire/codec.h"

namespace styxmtr::app {

using wire::Value;

namespace {

const std::string kLog = "plutotrx.remote";

// The types that come over the wire protocol as themselves (PASSED_EXCEPTIONS).
const char* const kPassedTypes[] = {"RigError",     "RigRefused",  "ValueError",     "TypeError",
                                    "KeyError",     "IndexError",  "AttributeError", "NotImplementedError",
                                    "RuntimeError", "TimeoutError"};

std::string textOf(const Value& value) {
    return value.kind() == Value::Kind::String ? value.asString() : std::string();
}

rig::RigException exceptionOf(const Value& err) {
    const std::string type = textOf(err.get("type"));
    const std::string message = textOf(err.get("message"));
    for (const char* passed : kPassedTypes) {
        if (type == passed) {
            return {type, message};
        }
    }
    const std::string original = textOf(err.get("original"));
    return rig::rigError((original.empty() ? type : original) + ": " + message);
}

Value request(const char* op) {
    Value header = Value::map();
    header.set("op", Value::string(op));
    return header;
}

} // namespace

RemoteRig::RemoteRig(std::string address, std::string token, Value config, SweepCallback onSweep, bool allowTx)
    : address_(std::move(address)), token_(std::move(token)), config_(std::move(config)), onSweep_(std::move(onSweep)),
      allowTx_(allowTx) {}

RemoteRig::~RemoteRig() {
    close();
}

std::string RemoteRig::serviceVersion() const {
    std::lock_guard lock(mutex_);
    return version_;
}

std::int64_t RemoteRig::servicePid() const {
    std::lock_guard lock(mutex_);
    return pid_;
}

std::string RemoteRig::gone() const {
    std::lock_guard lock(mutex_);
    return gone_;
}

void RemoteRig::open() {
    connectAnd([this](const std::string& where) {
        hello(where);
        openRig(where);
    });
}

Value RemoteRig::calibrate(const Value& options, std::function<void(const std::string&)> progress) {
    onProgress_ = std::move(progress);
    Value report;
    connectAnd([&](const std::string& where) {
        hello(where);
        try {
            report = ask(request("calibrate"), {{"config", config_}, {"options", options}}, kCalibrateTimeoutS);
        } catch (const rig::RigException& error) {
            if (std::string(error.what()).find("unbekannter Auftrag") != std::string::npos) {
                const std::string version = serviceVersion();
                throw rig::rigError("Der Dienst am Pluto kann noch nicht kalibrieren" +
                                    (version.empty() ? std::string() : " (Version " + version + ")") +
                                    ". Bitte StyXmtr dort aktualisieren.");
            }
            throw;
        }
    });
    return report;
}

void RemoteRig::connectAnd(const std::function<void(const std::string& where)>& session) {
    if (link_) {
        throw rig::rigError("RemoteRig ist schon verbunden");
    }
    std::string host;
    std::uint16_t port = kDefaultPort;
    try {
        splitHostPort(address_, kDefaultPort, host, port);
    } catch (const std::exception&) {
        throw rig::valueError("Die Adresse '" + address_ + "' verstehe ich nicht");
    }
    const std::string where = "PlutoTRX-Dienst " + host + ":" + std::to_string(port);
    auto link = std::make_unique<TcpLink>();
    try {
        link->connect(host, port, kConnectTimeoutS);
    } catch (const LinkError& error) {
        throw rig::rigError(where + ": " + error.what());
    }
    // If nothing arrives for this long (the service answers every heartbeat), the
    // connection is dead - instead of waiting forever for a WLAN.
    link->setReceiveTimeout(kLinkTimeoutS);
    link_ = std::move(link);
    reader_ = std::thread([this] { readLoop(); });
    try {
        session(where);
    } catch (const std::exception& error) {
        // Without a rig the session has no purpose - close the connection, end the threads.
        lost(error.what());
        link_->shutdown();
        if (reader_.joinable()) {
            reader_.join();
        }
        if (pinger_.joinable()) {
            pinger_.join();
        }
        throw;
    }
}

void RemoteRig::hello(const std::string& where) {
    Value header = request("hello");
    header.set("token", Value::string(token_));
    Value answer;
    try {
        answer = ask(header, {}, kConnectTimeoutS);
    } catch (const rig::RigException& error) {
        throw rig::rigError(where + ": " + error.what());
    }
    {
        std::lock_guard lock(mutex_);
        version_ = textOf(answer.get("version"));
        pid_ = answer.get("pid").isNumber() ? answer.get("pid").asInt() : 0;
    }
    pinger_ = std::thread([this] { pingLoop(); });
}

void RemoteRig::openRig(const std::string& where) {
    Value create = request("create");
    create.set("allow_tx", Value::boolean(allowTx_)); // not with --no-tx
    create.set("sweeps", Value::boolean(static_cast<bool>(onSweep_)));
    learn(ask(create, {{"config", config_}}, kOpenTimeoutS));

    call("open");
    // What `open` has created should be queryable afterwards.
    learn(ask(request("names"), {}, kCallTimeoutS));

    Value audio = request("audio_open");
    audio.set("rate", Value::integer(48'000)); // the rate of the chain - nothing is converted on the other side
    audio.set("without_volume", Value::boolean(true)); // AF gain is set by the audio output here
    const Value opened = ask(audio, {}, kCallTimeoutS);
    std::lock_guard lock(mutex_);
    audioHandle_ = opened.get("handle").isNumber() ? opened.get("handle").asInt() : -1;
    log::info(kLog, "Verbunden mit " + where + (version_.empty() ? std::string() : ", Version " + version_));
}

Value RemoteRig::call(const std::string& name, std::vector<Value> args) {
    Value header = request("call");
    header.set("name", Value::string(name));
    const double timeout = name == "open" ? kOpenTimeoutS : name == "close" ? kCloseTimeoutS : kCallTimeoutS;
    return ask(header, {{"args", Value::list(std::move(args))}, {"kw", Value::map()}}, timeout);
}

// Like writeTx without acknowledgement (`nr`): the service keys in the order of the wire protocol.
void RemoteRig::post(const std::string& name, std::vector<Value> args, const Value& kw) {
    {
        std::lock_guard lock(mutex_);
        if (!gone_.empty()) {
            throw rig::rigError(gone_);
        }
    }
    Value header = request("call");
    header.set("name", Value::string(name));
    header.set("nr", Value::boolean(true));
    wire::Blobs blobs;
    header.set("args", wire::encode(Value::list(std::move(args)), blobs));
    header.set("kw", wire::encode(kw, blobs));
    send(wire::pack(header, blobs));
}

Value RemoteRig::listFiles() {
    return ask(request("files"), {}, kCallTimeoutS);
}

std::string RemoteRig::readFile(const std::string& name, std::int64_t offset, std::int64_t size) {
    Value header = request("file");
    header.set("name", Value::string(name));
    header.set("offset", Value::integer(offset));
    header.set("size", Value::integer(size));
    const Value data = ask(header, {}, kCallTimeoutS);
    return data.kind() == Value::Kind::Bytes || data.kind() == Value::Kind::String ? data.asString() : std::string();
}

Value RemoteRig::get(const std::string& name) {
    Value header = request("get");
    header.set("name", Value::string(name));
    return ask(header, {}, kCallTimeoutS);
}

bool RemoteRig::has(const std::string& name) const {
    std::lock_guard lock(mutex_);
    return std::find(methods_.begin(), methods_.end(), name) != methods_.end() ||
           std::find(attrs_.begin(), attrs_.end(), name) != attrs_.end();
}

std::string RemoteRig::readAudio(double timeoutS) {
    std::int64_t handle = -1;
    {
        std::lock_guard lock(mutex_);
        handle = audioHandle_;
    }
    if (handle < 0) {
        return {};
    }
    Value header = request("audio");
    header.set("h", Value::integer(handle));
    header.set("name", Value::string("read_rx"));
    const Value pcm = ask(header, {{"args", Value::list({Value::number(timeoutS)})}}, timeoutS + kAudioSlackS);
    return pcm.kind() == Value::Kind::Bytes ? pcm.asString() : std::string();
}

// Like RemoteTrx.write_tx on the network: without waiting for the acknowledgement (`nr`).
// Over WLAN the acknowledgement took up to 369 ms, and the audio clock fell behind.
void RemoteRig::writeTx(const std::string& pcm, int rateHz) {
    std::int64_t handle = -1;
    {
        std::lock_guard lock(mutex_);
        if (!gone_.empty()) {
            return;
        }
        handle = audioHandle_;
    }
    if (handle < 0) {
        return;
    }
    Value header = request("audio");
    header.set("h", Value::integer(handle));
    header.set("name", Value::string("write_tx"));
    header.set("nr", Value::boolean(true));
    wire::Blobs blobs;
    header.set("args", wire::encode(Value::list({Value::bytes(pcm), Value::integer(rateHz)}), blobs));
    try {
        send(wire::pack(header, blobs));
    } catch (const std::exception&) {
        // The connection is gone; the reader thread reports that.
    }
}

void RemoteRig::close() {
    if (closing_.exchange(true) || !link_) {
        return;
    }
    if (gone().empty()) {
        // Like RemoteTrx.close: first the rig, then the session. The service on
        // the network keeps running and waits for the next client.
        try {
            call("close");
        } catch (const std::exception& error) {
            log::info(kLog, std::string("PlutoTRX-Dienst beim Schliessen: ") + error.what());
        }
        try {
            ask(request("shutdown"), {}, kCloseTimeoutS);
        } catch (const std::exception&) {
            // The session ends either way.
        }
    }
    lost("geschlossen");
    link_->shutdown();
    if (reader_.joinable()) {
        reader_.join();
    }
    if (pinger_.joinable()) {
        pinger_.join();
    }
    std::lock_guard lock(sendMutex_);
    link_->close();
}

// -- internals -----------------------------------------------------------------

Value RemoteRig::ask(Value header, const std::vector<std::pair<std::string, Value>>& values, double timeoutS) {
    const std::string op = textOf(header.get("op"));
    const std::string name = textOf(header.get("name"));
    auto pending = std::make_shared<Pending>();
    std::int64_t id = 0;
    {
        std::lock_guard lock(mutex_);
        if (!gone_.empty()) {
            throw rig::rigError(gone_);
        }
        // hello carries id 0 as with LogRunner; everything else counts up.
        id = op == "hello" ? 0 : nextId_++;
        pending_[id] = pending;
    }
    header.set("id", Value::integer(id));
    wire::Blobs blobs;
    for (const auto& [key, value] : values) {
        header.set(key, wire::encode(value, blobs));
    }
    try {
        send(wire::pack(header, blobs));
    } catch (const rig::RigException&) {
        std::lock_guard lock(mutex_);
        pending_.erase(id);
        throw;
    }
    std::unique_lock lock(mutex_);
    const bool done = answered_.wait_for(lock, std::chrono::duration<double>(timeoutS), [&] { return pending->done; });
    pending_.erase(id);
    if (!done) {
        throw rig::rigError("PlutoTRX-Dienst hat auf " + op + (name.empty() ? "" : " " + name) + " nicht in " +
                            device::fixed(timeoutS, 0) + " s geantwortet");
    }
    if (pending->header.isNull()) {
        throw rig::rigError(gone_.empty() ? std::string("PlutoTRX-Dienst beendet") : gone_);
    }
    lock.unlock();
    if (const Value* err = pending->header.find("err")) {
        throw exceptionOf(*err);
    }
    try {
        return wire::decode(pending->header.get("ok"), pending->blobs);
    } catch (const wire::WireError& error) {
        throw rig::rigError(std::string("Antwort des PlutoTRX-Dienstes kaputt: ") + error.what());
    }
}

void RemoteRig::send(const std::string& message) {
    std::string why;
    {
        std::lock_guard lock(sendMutex_);
        try {
            if (!link_ || !link_->isOpen()) {
                throw LinkError("keine Leitung");
            }
            link_->sendAll(message);
            return;
        } catch (const LinkError& error) {
            why = std::string("Leitung zum PlutoTRX-Dienst: ") + error.what();
        }
    }
    lost(why);
    throw rig::rigError(why);
}

void RemoteRig::readLoop() {
    threads::nameCurrentThread("plutotrx-remote-read");
    threads::setPriority(threads::Priority::Processing);
    wire::FrameReader reader;
    std::string buffer(64 * 1024, '\0');
    const std::string ack = wire::pack(request("ack"), {});
    while (true) {
        std::size_t got = 0;
        try {
            got = link_->recv(buffer.data(), buffer.size());
        } catch (const LinkError& error) {
            lost(std::string("Leitung zum PlutoTRX-Dienst: ") + error.what());
            return;
        }
        if (got == 0) {
            lost("PlutoTRX-Dienst hat die Leitung beendet");
            return;
        }
        try {
            reader.feed(buffer.data(), got);
            while (std::optional<wire::Message> message = reader.next()) {
                const Value& header = message->header;
                if (const Value* event = header.find("ev")) {
                    const std::string kind = textOf(*event);
                    if (kind == "sweep") {
                        if (onSweep_) {
                            try {
                                onSweep_(wire::decode(header.get("data"), message->blobs));
                            } catch (const std::exception& error) {
                                log::warning(kLog, std::string("Sweep: ") + error.what());
                            }
                        }
                        // Acknowledge only after processing: whoever cannot
                        // keep up thus slows down the waterfall, not the PTT.
                        try {
                            send(ack);
                        } catch (const rig::RigException&) {
                            return;
                        }
                    } else if (kind == "calibration") {
                        if (onProgress_) {
                            onProgress_(textOf(header.get("text")));
                        }
                    } else if (kind == "log") {
                        const Value& level = header.get("level");
                        const std::string name = textOf(header.get("name"));
                        log::writeRelayed(level.isNumber() ? int(level.asInt()) : log::Info,
                                          name.empty() ? std::string("plutotrx") : name, textOf(header.get("msg")));
                    }
                    continue;
                }
                const Value& idValue = header.get("id");
                const std::int64_t id = idValue.isNumber() ? idValue.asInt() : 0;
                std::lock_guard lock(mutex_);
                const auto found = pending_.find(id);
                if (found != pending_.end()) {
                    found->second->header = header;
                    found->second->blobs = std::move(message->blobs);
                    found->second->done = true;
                    answered_.notify_all();
                }
            }
        } catch (const std::exception& error) {
            // Not only WireError: an exception that leaves this thread
            // ends the whole application via std::terminate.
            lost(std::string("PlutoTRX-Dienst: kaputte Nachricht (") + error.what() + ")");
            link_->shutdown();
            return;
        }
    }
}

void RemoteRig::pingLoop() {
    threads::nameCurrentThread("plutotrx-remote-ping");
    Value header = request("ping");
    header.set("id", Value::integer(0));
    const std::string ping = wire::pack(header, {});
    // A thread of its own, without waiting for the answer - a slow request
    // (open) must not hold up the heartbeat.
    while (true) {
        try {
            send(ping);
        } catch (const rig::RigException&) {
            return;
        }
        std::unique_lock lock(mutex_);
        if (answered_.wait_for(lock, std::chrono::duration<double>(kPingEveryS), [this] { return !gone_.empty(); })) {
            return;
        }
    }
}

void RemoteRig::lost(const std::string& why) {
    std::lock_guard lock(mutex_);
    if (gone_.empty()) {
        gone_ = why;
        if (!closing_) {
            log::warning(kLog, why);
        }
    }
    for (auto& entry : pending_) {
        entry.second->done = true; // without a header: the connection is gone
    }
    answered_.notify_all();
}

void RemoteRig::learn(const Value& names) {
    std::lock_guard lock(mutex_);
    methods_.clear();
    attrs_.clear();
    for (const Value& item : names.get("methods").items()) {
        if (item.kind() == Value::Kind::String) {
            methods_.push_back(item.asString());
        }
    }
    for (const Value& item : names.get("attrs").items()) {
        if (item.kind() == Value::Kind::String) {
            attrs_.push_back(item.asString());
        }
    }
}

} // namespace styxmtr::app
