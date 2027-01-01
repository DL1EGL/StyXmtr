#include "app/tci_server.h"

#include <QWebSocket>
#include <QWebSocketCorsAuthenticator>
#include <QWebSocketServer>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "app/rig_client.h"
#include "app/transmit.h"
#include "base/log.h"
#include "base/threads.h"
#include "dsp/resample.h"
#include "rig/iq_stream.h"

namespace styxmtr::app::tci {

namespace {

using Clock = std::chrono::steady_clock;
using Seconds = std::chrono::duration<double>;

constexpr const char* kLog = "tci";
constexpr const char* kProgram = "StyXmtr";
constexpr int kRigRateHz = 48'000;

constexpr int kStateTickMs = 30;
constexpr Seconds kHold{0.2}; // a parameter belongs to whoever changed it last

// Transmit audio.
constexpr int kTxTickMs = 10;
constexpr Seconds kAskRigEvery{0.05};
constexpr Seconds kKeyWithin{5.0};
constexpr Seconds kAfterKeying{0.15}; // the rig empties its audio once when it keys
constexpr double kReserveS = 0.15;
constexpr double kReserveNetS = 0.3;
constexpr Seconds kSilentClient{3.0}; // no audio for this long: release
constexpr double kPipelineS = 0.35;   // from the rig's buffer to the antenna
// Programs wait one second for the answer to a release.
constexpr double kDrainMaxS = 0.8;
constexpr double kDrainSilenceS = 0.6;
constexpr int kNetRateHz = 8'000; // silence needs no more
// Following the rig's buffer.
constexpr Seconds kFillEvery{0.1};
constexpr int kFillSettle = 30; // readings until the average counts as the reference
constexpr double kFillFollow = 0.002;

constexpr qint64 kBacklogMax = 1'000'000; // bytes a client may leave unread

// I/Q.
constexpr int kIqRateHz = 48'000;             // until the client asks for another
constexpr std::size_t kIqFrames = 2'048;      // pairs per packet: 16384 bytes, as in the specification
constexpr double kIqReadS = 0.2;
constexpr double kIqFollow = 0.4;             // of the rate: farther out the centre follows
constexpr auto kIqRetry = std::chrono::milliseconds(500);

// Meters.
constexpr int kSensorTickMs = 10;
constexpr int kSensorEveryMs = 200; // unless the client asks for another interval
constexpr double kS9Dbm = -93.0;    // above 30 MHz (IARU); on QO-100 the beacon stands at S9

// How many arguments name the parameter, and how many more set it. `area`: parameters
// that change together share the hold time.
struct Parameter {
    std::size_t names;
    const char* area;
    std::size_t values = 1;
};
const std::map<std::string, Parameter> kParameters = {
    {"dds", {1, "vfo"}},
    {"if", {2, "vfo"}},
    {"vfo", {2, "vfo"}},
    {"modulation", {1, "mode"}},
    {"split_enable", {1, "split"}},
    {"rit_enable", {1, "rit"}},
    {"rit_offset", {1, "rit_offset"}},
    {"xit_enable", {1, "xit"}},
    {"xit_offset", {1, "xit_offset"}},
    {"drive", {1, "drive"}},
    {"trx", {1, "trx"}},
    {"tune", {1, "tune"}},
    {"tune_drive", {1, "tune_drive"}},
    {"rx_filter_band", {1, "filter", 2}},
    {"volume", {0, "volume"}},
    {"rx_volume", {2, "volume"}},
    {"mute", {0, "mute"}},
    {"rx_mute", {1, "mute"}},
    {"rx_nr_enable", {1, "nr"}},
    {"rx_anf_enable", {1, "notch"}},
    {"sql_enable", {1, "squelch"}},
    {"sql_level", {1, "squelch_level"}},
    {"agc_mode", {1, "agc"}},
    {"agc_gain", {1, "agc_gain"}},
    {"rx_enable", {1, nullptr}},
    {"rx_channel_enable", {2, nullptr}},
    {"tx_enable", {1, nullptr}},
};

// What a server without a transmitter lets its clients set.
const std::set<std::string> kReceiveAreas = {"vfo", "mode", "filter", "nr", "squelch", "squelch_level"};

std::string areaOf(const std::string& key) {
    // The two VFOs are set one right after the other: neither may displace the other.
    if (key == "vfo:0,1" || key == "if:0,1") {
        return "vfo_b";
    }
    const auto it = kParameters.find(key.substr(0, key.find(':')));
    return it != kParameters.end() && it->second.area != nullptr ? it->second.area : std::string();
}

Clock::duration ticks(double seconds) {
    return std::chrono::duration_cast<Clock::duration>(Seconds{seconds});
}

} // namespace

// Everything that lives in the TCI thread.
class Worker : public QObject {
public:
    explicit Worker(Server& server) : server_(server) {}

    // Empty: it listens.
    QString listen(std::uint16_t port, std::uint16_t& got) {
        ws_ = std::make_unique<QWebSocketServer>(QString::fromLatin1(kProgram), QWebSocketServer::NonSecureMode);
        if (!ws_->listen(QHostAddress::LocalHost, port)) {
            return ws_->errorString();
        }
        got = ws_->serverPort();
        connect(ws_.get(), &QWebSocketServer::originAuthenticationRequired, this, [](QWebSocketCorsAuthenticator* who) {
            // Only browsers name a page as the origin ("null" for a local file).
            const QString origin = who->origin();
            if (origin == QLatin1String("null") || origin.startsWith(QLatin1String("http"), Qt::CaseInsensitive)) {
                log::warning(kLog, "TCI: Verbindung von einer Webseite abgelehnt (" + origin.toStdString() + ")");
                who->setAllowed(false);
            }
        });
        connect(ws_.get(), &QWebSocketServer::newConnection, this, &Worker::accept);
        txTimer_ = std::make_unique<QTimer>();
        txTimer_->setTimerType(Qt::PreciseTimer);
        txTimer_->setInterval(kTxTickMs);
        connect(txTimer_.get(), &QTimer::timeout, this, &Worker::txTick);
        sensorTimer_ = std::make_unique<QTimer>();
        sensorTimer_->setTimerType(Qt::PreciseTimer);
        sensorTimer_->setInterval(kSensorTickMs);
        connect(sensorTimer_.get(), &QTimer::timeout, this, &Worker::sensorTick);
        return {};
    }

    void shutdown() {
        txTimer_.reset();
        sensorTimer_.reset();
        for (auto& [id, client] : clients_) {
            client.socket->disconnect(this);
            client.socket->close();
            delete client.socket;
        }
        clients_.clear();
        if (ws_) {
            ws_->close();
            ws_.reset();
        }
    }

    // The station changed; `by`: the client that did it, 0 = StyXmtr itself.
    void station(const Station& now, int by) {
        std::map<std::string, std::string> messages = stateMessages(now);
        const bool first = messages_.empty();
        std::vector<std::string> changed;
        for (const auto& [key, message] : messages) {
            const auto before = messages_.find(key);
            if (before == messages_.end() || before->second != message) {
                changed.push_back(message);
                // IF:0,1 also moves when only the VFO that is heard is tuned.
                if (!first && key != "if:0,1") { // the state at the start is nobody's change
                    hold(areaOf(key), by);
                }
            }
        }
        messages_ = std::move(messages);
        if (first) {
            for (auto& [id, client] : clients_) {
                greet(client);
            }
            return;
        }
        for (const std::string& message : changed) {
            for (auto& [id, client] : clients_) {
                send(client, message);
            }
        }
    }

    void meters(const Meters& now) { meters_ = now; }

    // The outcome of a set request: the asker always gets an answer, also when
    // nothing changed or the rig refused.
    void applied(int id, const std::string& key, const Station& now) {
        const std::string before = messages_[key];
        station(now, id);
        const auto it = clients_.find(id);
        if (it != clients_.end() && !before.empty() && messages_[key] == before) {
            send(it->second, before);
        }
        const std::string area = areaOf(key);
        busy_.erase(area);
        if (const auto next = waiting_.find(area); next != waiting_.end()) {
            const Waiting job = next->second;
            waiting_.erase(next);
            request(job.client, job.key, job.command);
        }
    }

    void txBegin(int id) {
        tx_ = Tx{};
        tx_.client = id;
        tx_.asked = Clock::now();
        for (auto& [other, client] : clients_) {
            client.rxCount = 0;
        }
        if (txTimer_) {
            txTimer_->start();
        }
    }

    void txEnd() {
        tx_ = Tx{};
        for (auto& [other, client] : clients_) {
            client.rxCount = 0;
        }
        if (txTimer_) {
            txTimer_->stop();
        }
    }

    void rxAudio(const std::string& pcm) {
        const auto gain = float(server_.rxGain_.load());
        dsp::CVec wide(pcm.size() / 2);
        for (std::size_t i = 0; i < wide.size(); ++i) {
            const auto v = static_cast<std::int16_t>(static_cast<std::uint16_t>(
                static_cast<unsigned char>(pcm[2 * i]) | (static_cast<unsigned char>(pcm[2 * i + 1]) << 8)));
            wide[i] = dsp::cf(gain * float(v) / 32768.0f, 0.0f);
        }
        for (auto& [id, client] : clients_) {
            if (client.audio) {
                rxTo(client, wide);
            }
        }
    }

    // I/Q of the rig: 16 bit, I and Q in turn, at `rateHz`.
    void iqData(const std::string& data, int rateHz) {
        dsp::CVec wide(data.size() / 4);
        const auto value = [&data](std::size_t i) {
            return float(static_cast<std::int16_t>(static_cast<std::uint16_t>(
                       static_cast<unsigned char>(data[2 * i]) | (static_cast<unsigned char>(data[2 * i + 1]) << 8)))) /
                   32768.0f;
        };
        for (std::size_t i = 0; i < wide.size(); ++i) {
            wide[i] = {value(2 * i), value(2 * i + 1)};
        }
        for (auto& [id, client] : clients_) {
            if (client.iq && client.iqRateHz <= rateHz) {
                iqTo(client, wide, rateHz);
            }
        }
    }

private:
    struct Client {
        int id = 0;
        QWebSocket* socket = nullptr;
        bool greeted = false;
        bool audio = false;
        int rateHz = kRigRateHz;
        Format format = Format::Float32;
        int channels = 2;
        int samples = 0; // per packet over all channels, 0 = the default of the rate
        int bufferingMs = 50;
        std::unique_ptr<dsp::Decimator> down; // null at 48 kHz
        std::vector<float> rx;                // not yet a whole packet
        std::uint32_t rxCount = 0;
        bool iq = false;
        int iqRateHz = kIqRateHz;
        int iqFromHz = 0; // the rate iqDown was built for
        std::unique_ptr<rig::RationalDecimator> iqDown; // null at the rig's rate
        dsp::CVec iqRest;                               // not yet a whole packet
        std::uint32_t iqCount = 0;
        int rxSensorsMs = 0; // interval, 0 = not wanted
        int txSensorsMs = 0;
        Clock::time_point rxSensorsAt{};
        Clock::time_point txSensorsAt{};
        std::string rxSensorsSent;

        int packetSamples() const {
            return samples > 0        ? samples
                   : rateHz == 48'000 ? 2048
                   : rateHz == 24'000 ? 1024
                   : rateHz == 12'000 ? 512
                                      : 256;
        }
        std::size_t packetFrames() const { return std::size_t(std::max(1, packetSamples() / channels)); }
    };

    struct Tx {
        int client = 0; // 0 = nobody transmits audio
        bool running = false;
        bool draining = false;
        Clock::time_point asked{};
        Clock::time_point askedRig{};
        std::optional<Clock::time_point> onAir;
        Clock::time_point began{};
        Clock::time_point lastAudio{};
        Clock::time_point releaseAt{};
        double requestedS = 0.0;
        double receivedS = 0.0;
        double shiftS = 0.0; // correction from the rig's fill level
        std::uint32_t count = 0;
        Clock::time_point fillRead{};
        int fillReadings = 0;
        double fill = 0.0;
        double fillReference = 0.0;
    };

    struct Holder {
        int client = 0;
        Clock::time_point at{};
    };
    struct Waiting {
        int client = 0;
        std::string key;
        Command command;
    };

    void toServer(std::function<void()> action) {
        QMetaObject::invokeMethod(&server_, std::move(action), Qt::QueuedConnection);
    }

    void accept() {
        while (QWebSocket* socket = ws_->nextPendingConnection()) {
            const int id = ++lastId_;
            socket->setMaxAllowedIncomingFrameSize(1 << 20);
            socket->setMaxAllowedIncomingMessageSize(1 << 20);
            Client& client = clients_[id];
            client.id = id;
            client.socket = socket;
            connect(socket, &QWebSocket::textMessageReceived, this,
                    [this, id](const QString& text) { onText(id, text.toStdString()); });
            connect(socket, &QWebSocket::binaryMessageReceived, this,
                    [this, id](const QByteArray& data) { onAudio(id, data); });
            connect(socket, &QWebSocket::disconnected, this, [this, id] { gone(id); });
            log::info(kLog, "TCI: Programm verbunden");
            if (!messages_.empty()) {
                greet(client);
            }
            report();
        }
    }

    void gone(int id) {
        const auto it = clients_.find(id);
        if (it == clients_.end()) {
            return;
        }
        it->second.socket->deleteLater();
        clients_.erase(it);
        std::erase_if(waiting_, [id](const auto& entry) { return entry.second.client == id; });
        log::info(kLog, "TCI: Programm getrennt");
        if (tx_.client == id) {
            txEnd();
        }
        toServer([server = &server_, id] { server->left(id); });
        report();
    }

    void report() {
        bool audio = false;
        bool sensors = false;
        int highest = 0;
        int narrowest = 0;
        for (const auto& [id, client] : clients_) {
            audio = audio || client.audio;
            sensors = sensors || client.rxSensorsMs > 0 || client.txSensorsMs > 0;
            if (client.iq) {
                highest = std::max(highest, client.iqRateHz);
                narrowest = narrowest == 0 ? client.iqRateHz : std::min(narrowest, client.iqRateHz);
            }
        }
        server_.listening_ = audio;
        server_.metering_ = sensors;
        if (sensorTimer_ && sensors != sensorTimer_->isActive()) {
            sensors ? sensorTimer_->start() : sensorTimer_->stop();
        }
        toServer([server = &server_, highest, narrowest] { server->wantIq(highest, narrowest); });
        toServer([server = &server_, count = int(clients_.size())] { server->setClients(count); });
    }

    void send(Client& client, const std::string& message) {
        if (client.greeted) {
            client.socket->sendTextMessage(QString::fromStdString(message));
        }
    }

    // The state goes out before READY: programs start working on READY.
    void greet(Client& client) {
        client.greeted = true;
        for (const std::string& message : greeting(kProgram, server_.receiveOnly())) {
            send(client, message);
        }
        for (const auto& [key, message] : messages_) {
            send(client, message);
        }
        send(client, "ready;");
    }

    void hold(const std::string& area, int by) {
        Holder& holder = holders_[area];
        const Clock::time_point now = Clock::now();
        // What the station reports right after a client's request is its echo.
        if (by == 0 && holder.client != 0 && now - holder.at < kHold) {
            return;
        }
        holder = {by, now};
    }

    void onText(int id, const std::string& text) {
        for (const Command& command : parseCommands(text)) {
            const auto it = clients_.find(id);
            if (it == clients_.end() || !it->second.greeted) {
                return;
            }
            if (!onStreamCommand(it->second, command)) {
                onParameter(it->second, command);
            }
        }
    }

    void onParameter(Client& client, const Command& asked) {
        Command command = asked;
        if (command.name == "split_enable" && command.args.size() == 1 &&
            (lower(command.args[0]) == "true" || lower(command.args[0]) == "false")) {
            command.args.insert(command.args.begin(), "0"); // some programs leave the receiver out
        }
        if (command.name == "start" || command.name == "stop") {
            // Opening and closing the Pluto stays with the operator.
            send(client, messages_["start"]);
            return;
        }
        const auto known = kParameters.find(command.name);
        if (known == kParameters.end() || command.args.size() < known->second.names) {
            return;
        }
        std::string key = command.name;
        for (std::size_t i = 0; i < known->second.names; ++i) {
            key += i == 0 ? ':' : ',';
            key += command.args[i];
        }
        const auto current = messages_.find(key);
        // With the AGC on there is no AGC_GAIN to report. A set request still goes on: an
        // AGC_MODE sent just before it may be switching the AGC off.
        const bool pending = key == "agc_gain:0" && command.args.size() > 1 && !messages_.empty();
        if (current == messages_.end() && !pending) {
            return; // another receiver or channel
        }
        const std::string answer = current != messages_.end() ? current->second : std::string();
        if (command.args.size() < known->second.names + known->second.values || known->second.area == nullptr) {
            send(client, answer);
            return;
        }
        const std::string area = areaOf(key);
        const std::string& value = command.args[known->second.names];
        if (server_.receiveOnly() && !kReceiveAreas.contains(area)) {
            if (area == "trx" && parseBool(value)) {
                log::warning(kLog, "TCI: Senden abgelehnt, dieser Port empfängt nur");
            }
            send(client, answer);
            return;
        }
        if (area == "trx") {
            onPtt(client, key, command, parseBool(value));
            return;
        }
        if (area == "tune" && !parseBool(value)) {
            waiting_.erase(area);
            forward(client.id, key, command); // switching off never waits
            return;
        }
        if (const Holder& holder = holders_[area]; holder.client != client.id && Clock::now() - holder.at < kHold) {
            if (!answer.empty()) {
                send(client, answer);
            }
            return;
        }
        request(client.id, key, command);
    }

    // One request per area at a time; while the rig works on it only the latest waits.
    void request(int id, const std::string& key, const Command& command) {
        const std::string area = areaOf(key);
        if (busy_.contains(area)) {
            waiting_[area] = {id, key, command};
            return;
        }
        busy_.insert(area);
        forward(id, key, command);
    }

    void forward(int id, const std::string& key, const Command& command) {
        const auto it = clients_.find(id);
        const bool audio = it != clients_.end() && it->second.audio;
        toServer([server = &server_, id, key, command, audio] { server->apply(id, key, command, audio); });
    }

    // The PTT never waits behind other requests and knows no hold time.
    void onPtt(Client& client, const std::string& key, const Command& command, bool on) {
        // StyXmtr ended the transmission (PTT timer, operator) and its notice is still on
        // the way: keying now is a new transmission, not the old one going on.
        if (on && tx_.client == client.id && !server_.transmit_->streamActive()) {
            txEnd();
        }
        if (tx_.client == client.id) {
            if (!on) {
                drain();
                return;
            }
            if (tx_.draining) { // on again before the release: carry on
                tx_.draining = false;
                tx_.running = false;
            }
            send(client, messages_[key]);
            return;
        }
        forward(client.id, key, command);
    }

    bool onStreamCommand(Client& client, const Command& command) {
        const auto number = [&command]() {
            return command.args.empty() ? std::nullopt : parseInteger(command.args[0]);
        };
        if (command.name == "audio_start" || command.name == "audio_stop") {
            if (command.args.empty() || command.args[0] != "0") {
                return true;
            }
            client.audio = command.name == "audio_start";
            client.rx.clear();
            client.rxCount = 0;
            if (client.down) {
                client.down->reset();
            }
            if (!client.audio && tx_.client == client.id) {
                drain();
            }
            // Not in the specification, but programs wait for it.
            send(client, tci::command(command.name, {"0"}));
            report();
            return true;
        }
        if (command.name == "iq_start" || command.name == "iq_stop") {
            if (command.args.empty() || command.args[0] != "0") {
                return true;
            }
            client.iq = command.name == "iq_start" && server_.iqPossible_ && !server_.receiveOnly();
            if (command.name == "iq_start" && !client.iq && !server_.receiveOnly()) {
                log::warning(kLog, "TCI: Der Dienst im Netz liefert kein I/Q, er ist älter als dieses StyXmtr");
            }
            client.iqRest.clear();
            client.iqCount = 0;
            client.iqDown.reset();
            client.iqFromHz = 0;
            send(client, tci::command(client.iq ? "iq_start" : "iq_stop", {"0"}));
            report();
            return true;
        }
        if (command.name == "rx_sensors_enable" || command.name == "tx_sensors_enable") {
            if (command.args.empty()) {
                return true;
            }
            const auto asked = command.args.size() > 1 ? parseInteger(command.args[1]) : std::nullopt;
            const int every = int(std::clamp<std::int64_t>(asked.value_or(kSensorEveryMs), 30, 1000));
            const int interval = parseBool(command.args[0]) ? every : 0;
            if (command.name == "rx_sensors_enable") {
                client.rxSensorsMs = interval;
                client.rxSensorsSent.clear();
            } else {
                client.txSensorsMs = interval;
            }
            report();
            return true;
        }
        if (command.name == "iq_samplerate") {
            const auto rate = number();
            const auto& rates = rig::IqStreams::kRatesHz;
            const bool known = rate && std::find(rates.begin(), rates.end(), *rate) != rates.end();
            if (known && *rate != client.iqRateHz) {
                client.iqRateHz = int(*rate);
                client.iqRest.clear();
                client.iqDown.reset();
                client.iqFromHz = 0;
                report();
            }
            send(client, tci::command(command.name, {std::to_string(client.iqRateHz)}));
            if (known) {
                send(client, ifLimits(client.iqRateHz));
            }
            return true;
        }
        if (command.name == "audio_samplerate") {
            const auto rate = number();
            if (rate && (*rate == 8000 || *rate == 12000 || *rate == 24000 || *rate == 48000)) {
                client.rateHz = int(*rate);
                client.down = *rate == kRigRateHz ? nullptr
                                                  : std::make_unique<dsp::Decimator>(double(kRigRateHz), double(*rate),
                                                                                     0.4 * double(*rate));
                client.rx.clear();
            }
            send(client, tci::command(command.name, {std::to_string(client.rateHz)}));
            return true;
        }
        if (command.name == "audio_stream_sample_type") {
            if (const auto format = command.args.empty() ? std::nullopt : formatFor(command.args[0])) {
                client.format = *format;
            }
            send(client, tci::command(command.name, {formatName(client.format)}));
            return true;
        }
        if (command.name == "audio_stream_channels") {
            if (const auto count = number()) {
                client.channels = int(std::clamp<std::int64_t>(*count, 1, 2));
            }
            send(client, tci::command(command.name, {std::to_string(client.channels)}));
            return true;
        }
        if (command.name == "audio_stream_samples") {
            if (const auto count = number()) {
                client.samples = int(std::clamp<std::int64_t>(*count, 100, 2048));
            }
            send(client, tci::command(command.name, {std::to_string(client.packetSamples())}));
            return true;
        }
        if (command.name == "tx_stream_audio_buffering") {
            if (const auto ms = number()) {
                client.bufferingMs = int(std::clamp<std::int64_t>(*ms, 50, 500));
            }
            send(client, tci::command(command.name, {std::to_string(client.bufferingMs)}));
            return true;
        }
        return false;
    }

    void rxTo(Client& client, const dsp::CVec& wide) {
        const auto add = [&client](const dsp::CVec& block) {
            for (const dsp::cf& v : block) {
                client.rx.push_back(v.real());
            }
        };
        if (client.down) {
            add((*client.down)(wide));
        } else {
            add(wide);
        }
        const std::size_t frames = client.packetFrames();
        std::size_t at = 0;
        for (; client.rx.size() - at >= frames; at += frames) {
            Header header;
            header.rateHz = std::uint32_t(client.rateHz);
            header.format = client.format;
            header.type = Stream::RxAudio;
            header.channels = std::uint32_t(client.channels);
            header.count = client.rxCount++;
            if (client.socket->bytesToWrite() > kBacklogMax) {
                continue; // it does not read; the counter shows it the gap
            }
            const std::string packet = packAudio(header,
                                                 std::vector<float>(client.rx.begin() + std::ptrdiff_t(at),
                                                                    client.rx.begin() + std::ptrdiff_t(at + frames)));
            client.socket->sendBinaryMessage(QByteArray(packet.data(), qsizetype(packet.size())));
        }
        client.rx.erase(client.rx.begin(), client.rx.begin() + std::ptrdiff_t(at));
    }

    void iqTo(Client& client, const dsp::CVec& wide, int rateHz) {
        if (client.iqFromHz != rateHz) {
            client.iqFromHz = rateHz;
            client.iqDown = client.iqRateHz == rateHz
                                ? nullptr
                                : std::make_unique<rig::RationalDecimator>(rateHz, client.iqRateHz);
        }
        const dsp::CVec part = client.iqDown ? (*client.iqDown)(wide) : wide;
        client.iqRest.insert(client.iqRest.end(), part.begin(), part.end());
        std::size_t at = 0;
        for (; client.iqRest.size() - at >= kIqFrames; at += kIqFrames) {
            Header header;
            header.rateHz = std::uint32_t(client.iqRateHz);
            header.count = client.iqCount++;
            if (client.socket->bytesToWrite() > std::max(kBacklogMax, qint64(client.iqRateHz) * 8)) {
                continue; // a second behind; the counter shows it the gap
            }
            const std::string packet = packIq(header, client.iqRest.data() + at, kIqFrames);
            client.socket->sendBinaryMessage(QByteArray(packet.data(), qsizetype(packet.size())));
        }
        client.iqRest.erase(client.iqRest.begin(), client.iqRest.begin() + std::ptrdiff_t(at));
    }

    void onAudio(int id, const QByteArray& data) {
        if (tx_.client != id || !tx_.running || tx_.draining) {
            return;
        }
        std::optional<Header> header = unpackHeader(data.constData(), std::size_t(data.size()));
        const auto it = clients_.find(id);
        if (!header || header->type != Stream::TxAudio || it == clients_.end()) {
            return;
        }
        // Rates the rig cannot take do not exist in TCI; then the agreed one applies.
        const std::uint32_t told = header->rateHz;
        const int rate = told == 8000 || told == 12000 || told == 24000 || told == 48000 ? int(told)
                                                                                         : it->second.rateHz;
        // Some programs leave the channel field unset: 0 or whatever was in memory. Read
        // as mono, their stereo audio would come out at half the pitch.
        if (header->channels != 1 && header->channels != 2) {
            header->channels = std::uint32_t(it->second.channels);
        }
        const std::vector<std::int16_t> pcm = unpackAudio(*header, data.constData(), std::size_t(data.size()),
                                                          server_.txGain_.load());
        if (pcm.empty()) {
            return;
        }
        tx_.lastAudio = Clock::now();
        tx_.receivedS += double(pcm.size()) / rate;
        server_.transmit_->streamAudio(pcm, rate);
    }

    // The client released: what it already delivered still goes out.
    void drain() {
        if (tx_.draining) {
            return;
        }
        const Clock::time_point now = Clock::now();
        tx_.draining = true;
        tx_.releaseAt = now;
        if (tx_.running && tx_.receivedS > 0.0) {
            tx_.releaseAt = std::clamp(tx_.began + ticks(tx_.receivedS + kPipelineS), now, now + ticks(kDrainMaxS));
            // Silence behind it: an empty buffer would count as a gap in the transmission.
            server_.transmit_->streamAudio(std::vector<std::int16_t>(std::size_t(kDrainSilenceS * kNetRateHz), 0),
                                           kNetRateHz);
        }
    }

    void finish(const char* why) {
        const int id = tx_.client;
        txEnd();
        toServer([server = &server_, id, reason = std::string(why)] { server->release(id, reason); });
    }

    void txTick() {
        const auto it = clients_.find(tx_.client);
        if (it == clients_.end()) {
            return;
        }
        Client& client = it->second;
        const Clock::time_point now = Clock::now();
        if (tx_.draining) {
            if (now >= tx_.releaseAt) {
                finish("");
            }
            return;
        }
        if (!tx_.running) {
            if (!tx_.onAir) {
                if (now - tx_.askedRig < kAskRigEvery) {
                    return;
                }
                tx_.askedRig = now;
                if (server_.transmit_->streamOnAir()) {
                    tx_.onAir = now;
                } else if (now - tx_.asked > kKeyWithin) {
                    finish("das Rig ging nicht auf Sendung");
                }
                return;
            }
            if (now - *tx_.onAir < kAfterKeying) {
                return;
            }
            tx_.running = true;
            tx_.began = now;
            tx_.lastAudio = now;
            tx_.requestedS = 0.0;
            tx_.receivedS = 0.0;
            tx_.shiftS = 0.0;
            tx_.fillReadings = 0;
        }
        if (now - tx_.lastAudio > kSilentClient) {
            finish("das Programm liefert keinen Ton mehr");
            return;
        }
        follow(now);
        const double lead = (server_.network_ ? kReserveNetS : kReserveS) + client.bufferingMs / 1000.0;
        const double wanted = Seconds(now - tx_.began).count() + lead + tx_.shiftS;
        const double packet = double(client.packetFrames()) / client.rateHz;
        if (wanted - tx_.requestedS > 1.0) {
            tx_.requestedS = wanted - lead; // the computer slept: do not catch up
        }
        while (tx_.requestedS < wanted) {
            Header header;
            header.rateHz = std::uint32_t(client.rateHz);
            header.format = client.format;
            header.length = std::uint32_t(client.packetFrames() * std::size_t(client.channels));
            header.type = Stream::TxChrono;
            header.channels = std::uint32_t(client.channels);
            header.count = tx_.count++;
            const std::string request = packHeader(header);
            client.socket->sendBinaryMessage(QByteArray(request.data(), qsizetype(request.size())));
            tx_.requestedS += packet;
        }
    }

    // The Pluto's clock against the computer's: the average fill level a few seconds
    // after the start is the reference, a slow drift away from it moves the requests.
    void follow(Clock::time_point now) {
        if (now - tx_.fillRead < kFillEvery) {
            return;
        }
        tx_.fillRead = now;
        const double fill = server_.transmit_->streamPendingS();
        if (fill < 0.0) {
            return;
        }
        ++tx_.fillReadings;
        tx_.fill += (fill - tx_.fill) * std::max(1.0 / tx_.fillReadings, 0.03);
        if (tx_.fillReadings <= kFillSettle) {
            tx_.fillReference = tx_.fill;
            return;
        }
        tx_.shiftS += std::clamp((tx_.fillReference - tx_.fill) * kFillFollow, -0.0005, 0.0005);
    }

    // Each client in its own interval: the receive level when it changed, the
    // transmit values while the transmitter is on.
    void sensorTick() {
        const Clock::time_point now = Clock::now();
        const auto due = [now](int everyMs, Clock::time_point& at) {
            if (everyMs == 0 || now - at < std::chrono::milliseconds(everyMs)) {
                return false;
            }
            at = now;
            return true;
        };
        for (auto& [id, client] : clients_) {
            if (client.socket->bytesToWrite() > kBacklogMax) {
                continue;
            }
            if (meters_.rxDbm && due(client.rxSensorsMs, client.rxSensorsAt)) {
                if (const std::string message = rxSensors(*meters_.rxDbm); message != client.rxSensorsSent) {
                    client.rxSensorsSent = message;
                    send(client, message);
                }
            }
            if (meters_.tx && due(client.txSensorsMs, client.txSensorsAt)) {
                send(client, txSensors(meters_));
            }
        }
    }

    Server& server_;
    std::unique_ptr<QWebSocketServer> ws_;
    std::unique_ptr<QTimer> txTimer_;
    std::unique_ptr<QTimer> sensorTimer_; // runs while a client wants the meters
    Meters meters_;
    std::map<int, Client> clients_;
    int lastId_ = 0;
    std::map<std::string, std::string> messages_; // the state as last announced
    std::map<std::string, Holder> holders_;
    std::set<std::string> busy_;
    std::map<std::string, Waiting> waiting_;
    Tx tx_;
};

// -- In the thread of the user interface ------------------------------------------

Server::Server(rigctld::RigPort& rig, Transmit& transmit, QObject* parent) : Server(rig, &transmit, parent) {
    // The operator, the PTT timer or a lost connection ended the transmission.
    connect(transmit_, &Transmit::streamEnded, this, [this] {
        if (streaming_) {
            streaming_ = false;
            keyedBy_ = 0;
            post([](Worker& worker) { worker.txEnd(); });
            announce();
        }
    });
}

Server::Server(rigctld::RigPort& rig, QObject* parent) : Server(rig, nullptr, parent) {}

Server::Server(rigctld::RigPort& rig, Transmit* transmit, QObject* parent)
    : QObject(parent), rig_(rig), transmit_(transmit) {
    watch_.setInterval(kStateTickMs);
    connect(&watch_, &QTimer::timeout, this, &Server::announce);
}

Server::~Server() {
    detach();
    stop();
}

template <typename Action>
void Server::post(Action action) {
    if (worker_ != nullptr) {
        QMetaObject::invokeMethod(
            worker_, [worker = worker_, action = std::move(action)] { action(*worker); }, Qt::QueuedConnection);
    }
}

bool Server::start(std::uint16_t port) {
    stop();
    auto thread = std::make_unique<QThread>();
    auto* worker = new Worker(*this);
    worker->moveToThread(thread.get());
    thread->start();
    QString failure;
    std::uint16_t got = 0;
    QMetaObject::invokeMethod(
        worker,
        [&] {
            threads::nameCurrentThread("styxmtr-tci");
            threads::setPriority(threads::Priority::Stream);
            failure = worker->listen(port, got);
        },
        Qt::BlockingQueuedConnection);
    if (!failure.isEmpty()) {
        error_ =
            QStringLiteral("Port %1 ist auf diesem PC belegt. Einen anderen Port wählen. (%2)").arg(port).arg(failure);
        log::warning(kLog, "TCI-Server: " + error_.toStdString());
        connect(thread.get(), &QThread::finished, worker, &QObject::deleteLater);
        thread->quit();
        thread->wait();
        port_ = port;
        Q_EMIT changed();
        return false;
    }
    error_.clear();
    port_ = got;
    {
        const std::lock_guard lock(workerMutex_);
        thread_ = std::move(thread);
        worker_ = worker;
    }
    last_ = station();
    post([now = last_](Worker& w) { w.station(now, 0); });
    watch_.start();
    log::info(kLog, "TCI-Server auf 127.0.0.1:" + std::to_string(port_));
    Q_EMIT changed();
    return true;
}

void Server::stop() {
    if (worker_ == nullptr) {
        return;
    }
    watch_.stop();
    release(keyedBy_, "TCI-Server aus");
    release(tunedBy_, "TCI-Server aus");
    if (splitBy_ != 0) {
        splitOff();
    }
    Worker* worker = worker_;
    {
        const std::lock_guard lock(workerMutex_);
        worker_ = nullptr;
    }
    listening_ = false;
    metering_ = false;
    lastMeters_ = {};
    wantIq(0, 0);
    QMetaObject::invokeMethod(worker, [worker] { worker->shutdown(); }, Qt::BlockingQueuedConnection);
    connect(thread_.get(), &QThread::finished, worker, &QObject::deleteLater);
    thread_->quit();
    thread_->wait();
    thread_.reset();
    clients_ = 0;
    Q_EMIT changed();
}

QVariantMap Server::status() const {
    return {{QStringLiteral("running"), running()},
            {QStringLiteral("host"), QStringLiteral("127.0.0.1")},
            {QStringLiteral("port"), int(port_)},
            {QStringLiteral("clients"), clients_},
            {QStringLiteral("error"), error_}};
}

void Server::setClients(int count) {
    if (clients_ != count) {
        clients_ = count;
        Q_EMIT changed();
    }
}

void Server::setLevelsDb(double rxDb, double txDb) {
    rxGain_ = std::pow(10.0, rxDb / 20.0);
    txGain_ = std::pow(10.0, txDb / 20.0);
}

void Server::feedRx(const std::string& pcm) {
    if (!listening_ || pcm.empty()) {
        return;
    }
    const std::lock_guard lock(workerMutex_);
    post([pcm](Worker& worker) { worker.rxAudio(pcm); });
}

// -- I/Q ---------------------------------------------------------------------------

void Server::attach(RigClient* client) {
    detach();
    iqPossible_ = client->has("iq_stream_open");
    if (!iqPossible_) {
        return;
    }
    {
        const std::lock_guard lock(iqMutex_);
        iqClient_ = client;
    }
    iqThread_ = std::thread([this] { iqLoop(); });
}

void Server::detach() {
    {
        const std::lock_guard lock(iqMutex_);
        iqClient_ = nullptr;
        iqTrueHz_ = 0;
        iqWantedHz_ = 0;
    }
    iqWake_.notify_all();
    if (iqThread_.joinable()) {
        iqThread_.join();
    }
    iqPossible_ = true;
}

void Server::wantIq(int highestHz, int narrowestHz) {
    {
        const std::lock_guard lock(iqMutex_);
        iqRateHz_ = highestHz;
        iqNarrowestHz_ = narrowestHz;
        if (highestHz == 0) {
            iqWantedHz_ = 0;
            iqTrueHz_ = 0;
        }
    }
    iqWake_.notify_all();
}

std::int64_t Server::iqCentre(std::int64_t hz) {
    bool moved = false;
    std::int64_t centre = 0;
    {
        const std::lock_guard lock(iqMutex_);
        if (iqClient_ == nullptr || iqRateHz_ == 0 || hz <= 0) {
            return 0;
        }
        // At the edge of the sampled window the section stands beside the wanted centre.
        const std::int64_t now = iqTrueHz_ > 0 ? iqTrueHz_ : iqWantedHz_;
        if (now == 0 || double(std::abs(hz - now)) > kIqFollow * iqNarrowestHz_) {
            moved = iqWantedHz_ != hz;
            iqWantedHz_ = hz;
            if (moved) {
                iqTrueHz_ = 0;
            }
        }
        centre = iqTrueHz_ > 0 ? iqTrueHz_ : iqWantedHz_;
    }
    if (moved) {
        iqWake_.notify_all();
    }
    return centre;
}

void Server::setIqCentre(std::int64_t centreHz) {
    const std::lock_guard lock(iqMutex_);
    if (iqClient_ != nullptr && iqRateHz_ > 0 && centreHz > 0 && centreHz != iqWantedHz_) {
        iqWantedHz_ = centreHz;
        iqTrueHz_ = 0;
    }
}

// The reader: over the network a fetch takes its time, and neither the audio nor the
// user interface may wait for it.
void Server::iqLoop() {
    threads::nameCurrentThread("styxmtr-tci-iq");
    using wire::Value;
    std::int64_t id = 0;
    int rate = 0;
    std::int64_t centre = 0;
    bool complained = false;
    RigClient* client = nullptr;
    const auto closeStream = [&] {
        if (id != 0) {
            try {
                client->call("iq_stream_close", {Value::integer(id)});
            } catch (const std::exception&) {
                // The connection is gone, and the stream with it.
            }
            id = 0;
        }
    };
    while (true) {
        int wantedRate = 0;
        std::int64_t wantedCentre = 0;
        {
            std::unique_lock lock(iqMutex_);
            if (id == 0) {
                iqWake_.wait(lock, [this] { return iqClient_ == nullptr || (iqRateHz_ > 0 && iqWantedHz_ > 0); });
            }
            if (iqClient_ == nullptr) {
                break;
            }
            client = iqClient_;
            wantedRate = iqRateHz_;
            wantedCentre = iqWantedHz_;
        }
        if (wantedRate != rate || wantedCentre == 0) {
            closeStream();
            rate = wantedRate;
            if (wantedCentre == 0) {
                continue;
            }
        }
        try {
            if (id == 0) {
                id =
                    client->call("iq_stream_open", {Value::integer(rate), Value::number(double(wantedCentre))}).asInt();
                log::info(kLog, "TCI: I/Q mit " + std::to_string(rate / 1000) + " kHz");
            } else if (wantedCentre != centre) {
                client->call("iq_stream_tune", {Value::integer(id), Value::number(double(wantedCentre))});
            }
            centre = wantedCentre;
            const Value got = client->call("iq_stream_read", {Value::integer(id), Value::number(kIqReadS)});
            const std::string& data = got.get("iq").asString();
            if (data.empty()) {
                if (got.get("state").asString() == "unsupported" && !complained) {
                    complained = true;
                    log::warning(kLog, "TCI: " + std::to_string(rate / 1000) +
                                           " kHz I/Q gehen mit der Abtastrate des Pluto nicht");
                }
                continue;
            }
            complained = false;
            {
                const std::lock_guard lock(iqMutex_);
                if (iqWantedHz_ != centre || iqRateHz_ != rate) {
                    continue; // from before the change
                }
                iqTrueHz_ = std::llround(got.get("centre_hz").asDouble());
            }
            const std::lock_guard lock(workerMutex_);
            post([data, rate](Worker& worker) { worker.iqData(data, rate); });
        } catch (const std::exception& error) {
            if (!complained) {
                complained = true;
                log::warning(kLog, std::string("TCI: I/Q gestört: ") + error.what());
            }
            id = 0;
            std::unique_lock lock(iqMutex_);
            iqWake_.wait_for(lock, kIqRetry, [this] { return iqClient_ == nullptr; });
        }
    }
    closeStream();
}

Station Server::station() {
    const rigctld::Reading reading = rig_.reading();
    Station out;
    out.connected = reading.connected;
    out.hz = reading.freqHz.value_or(0);
    out.centreHz = iqCentre(out.hz);
    out.mode = modeName(reading.mode.value_or(std::string()));
    out.tx = reading.tx.value_or(false);
    out.txEnabled = transmit_ != nullptr && transmit_->available();
    if (reading.connected) {
        out.split = rig_.control("vfo/split").toBool();
        out.rit = rig_.control("vfo/rit").toBool();
        out.xit = rig_.control("vfo/xit").toBool();
        out.ritHz = int(std::lround(rig_.control("vfo/rit_offset").toDouble()));
        out.xitHz = int(std::lround(rig_.control("vfo/xit_offset").toDouble()));
        const QVariant drive = rig_.control("tx/rf_power");
        out.drive = drive.isValid() ? int(std::lround(drive.toDouble())) : -1;
        const QVariant tuneDrive = rig_.control("tx/tx_tune_power");
        out.tuneDrive = tuneDrive.isValid() ? int(std::lround(tuneDrive.toDouble())) : -1;
        out.tune = rig_.control("tx/tx_tune").toBool();
        // Split transmits on the other VFO.
        const bool onB = rig_.control("vfo/vfo").toString() == QLatin1String("b");
        const QVariant other = rig_.control(onB ? "vfo/freq_a_hz" : "vfo/freq_b_hz");
        if (const QVariant settable = rig_.control("vfo/other_hz"); transmit_ != nullptr && settable.isValid()) {
            out.otherHz = std::llround(settable.toDouble());
        }
        out.txHz = (out.split && other.isValid() ? std::llround(other.toDouble()) : out.hz) + (out.xit ? out.xitHz : 0);
        const auto flag = [this](const char* key) {
            const QVariant value = rig_.control(key);
            return value.isValid() ? std::optional(value.toBool()) : std::nullopt;
        };
        out.mute = flag("rx/af_mute");
        out.nr = flag("rx/nr_on");
        out.notch = flag("rx/auto_notch");
        out.squelch = flag("rx/squelch_on");
        if (const QVariant gain = rig_.control("rx/af_gain"); gain.isValid()) {
            out.volumeDb = volumeDb(gain.toDouble());
        }
        if (const QVariant level = rig_.control("rx/squelch"); level.isValid()) {
            out.squelchDb = squelchDb(level.toDouble());
        }
        out.agc = agcName(rig_.control("rx/agc").toString().toStdString());
        // While the AGC runs, the gain is the AGC's and never stands still.
        if (const QVariant gain = rig_.control("rx/rf_gain"); out.agc == "off" && gain.isValid()) {
            out.agcGainDb = int(std::lround(gain.toDouble()));
        }
        const QVariant low = rig_.control("rx/filter_low");
        const QVariant high = rig_.control("rx/filter_high");
        if (low.isValid() && high.isValid()) {
            out.filterHz = {int(std::lround(low.toDouble())), int(std::lround(high.toDouble()))};
        }
    }
    if (!out.tune) {
        tunedBy_ = 0; // the operator or the rig's own limit ended it
    }
    if (!out.split) {
        splitBy_ = 0; // likewise
        splitEnds_ = false;
    }
    return out;
}

Meters Server::meters() {
    Meters out;
    if (const QVariant above = rig_.control("meter/db_over_s9"); above.isValid()) {
        out.rxDbm = kS9Dbm + above.toDouble();
    }
    out.tx = transmit_ != nullptr && transmit_->onAir();
    if (out.tx) {
        out.micDb = transmit_->micLevelDbfs();
        const QVariantMap meter = transmit_->meter();
        const double peak = meter.value(QStringLiteral("peak")).toDouble();
        const QVariant dbm = meter.value(QStringLiteral("power_dbm"));
        if (dbm.isValid()) {
            out.txWatts = std::pow(10.0, (dbm.toDouble() - 30.0) / 10.0) * peak * peak;
        }
    }
    return out;
}

void Server::announce() {
    if (splitEnds_ && !onAir()) {
        splitOff();
    }
    const Station now = station();
    if (running() && !(now == last_)) {
        last_ = now;
        post([now](Worker& worker) { worker.station(now, 0); });
    }
    if (running() && metering_) {
        if (const Meters read = meters(); !(read == lastMeters_)) {
            lastMeters_ = read;
            post([read](Worker& worker) { worker.meters(read); });
        }
    }
}

void Server::apply(int client, const std::string& key, const Command& command, bool audio) {
    if (!running()) {
        return;
    }
    const std::string& value = command.args.back();
    const std::optional<std::int64_t> number = parseInteger(value);
    std::string why;
    if (command.name == "trx") {
        applyPtt(client, command, audio);
    } else if (command.name == "modulation") {
        const std::optional<std::string> mode = hamlibMode(value);
        // CW-R, RADE and the like share a name with another mode: leave them alone.
        if (mode && modeName(*mode) != station().mode) {
            why = rig_.setMode(*mode);
        }
    } else if (areaOf(key) == "vfo_b") {
        if (number) {
            why = applyOtherVfo(command.name == "if", *number);
        }
    } else if (command.name == "split_enable") {
        why = applySplit(client, parseBool(value));
    } else if (command.name == "vfo" || command.name == "dds" || command.name == "if") {
        if (number) {
            // VFO = DDS + IF: a new centre takes the frequency along, a new IF moves
            // it within the section.
            const Station now = station();
            const std::int64_t centre = now.centreHz > 0 ? now.centreHz : now.hz;
            const std::int64_t base = command.name == "if" ? centre : command.name == "dds" ? now.hz - centre : 0;
            if (*number > 0 || command.name == "if") {
                why = base + *number > 0 ? rig_.setFrequency(base + *number) : std::string("Frequenz ungültig");
                if (why.empty() && command.name == "dds") {
                    setIqCentre(*number);
                }
            }
        }
    } else if (command.name == "drive") {
        if (number) {
            rig_.setControl("tx/rf_power", int(std::clamp<std::int64_t>(*number, 0, 100)));
        }
    } else if (command.name == "rit_offset" || command.name == "xit_offset") {
        if (number) {
            rig_.setControl("vfo/" + command.name, double(*number));
        }
    } else if (command.name == "tune") {
        why = applyTune(client, parseBool(value));
    } else if (command.name == "tune_drive") {
        if (number) {
            rig_.setControl("tx/tx_tune_power", int(std::clamp<std::int64_t>(*number, 0, 100)));
        }
    } else if (command.name == "rit_enable" || command.name == "xit_enable") {
        rig_.setControl("vfo/" + command.name.substr(0, command.name.find('_')), parseBool(value));
    } else {
        applyReceiver(command);
    }
    if (!why.empty()) {
        log::warning(kLog, "TCI: " + command.name + " " + value + " abgelehnt: " + why);
    }
    last_ = station();
    post([client, key, now = last_](Worker& worker) { worker.applied(client, key, now); });
}

// Filter, volume, NR, notch, squelch and AGC. What the rig refuses in the current mode
// stays as it is; the client gets the state as the answer.
void Server::applyReceiver(const Command& command) {
    const std::string& value = command.args.back();
    const std::optional<std::int64_t> number = parseInteger(value);
    const Station now = station();
    if (command.name == "volume" || command.name == "rx_volume") {
        // More than 100 % reads as 0 dB; sending that back must not turn it down.
        if (number && now.volumeDb != int(std::clamp<std::int64_t>(*number, -60, 0))) {
            rig_.setControl("rx/af_gain", afPercent(*number));
        }
    } else if (command.name == "mute" || command.name == "rx_mute") {
        rig_.setControl("rx/af_mute", parseBool(value));
    } else if (command.name == "rx_nr_enable") {
        if (now.nr != parseBool(value)) {
            rig_.setControl("rx/nr_on", parseBool(value));
        }
    } else if (command.name == "rx_anf_enable") {
        rig_.setControl("rx/auto_notch", parseBool(value));
    } else if (command.name == "sql_enable") {
        rig_.setControl("rx/squelch_on", parseBool(value));
    } else if (command.name == "sql_level") {
        if (number && now.squelchDb != int(std::clamp<std::int64_t>(*number, -140, 0))) {
            rig_.setControl("rx/squelch", squelchPercent(*number));
        }
    } else if (command.name == "agc_mode") {
        if (const auto mode = rigAgc(value)) {
            rig_.setControl("rx/agc", QString::fromStdString(*mode));
        }
    } else if (command.name == "agc_gain") {
        // Ignored while the AGC runs: it would only strike later, when the AGC goes off.
        if (number && now.agcGainDb && *now.agcGainDb != rfGainDb(*number)) {
            rig_.setControl("rx/rf_gain", rfGainDb(*number));
        }
    } else if (command.name == "rx_filter_band") {
        const std::optional<std::int64_t> low = parseInteger(command.args[command.args.size() - 2]);
        if (low && number && now.filterHz && *now.filterHz != std::pair(int(*low), int(*number))) {
            if (const auto width = filterWidth(*now.filterHz, *low, *number)) {
                rig_.setControl("rx/filter_width", *width);
            }
        }
    }
}

bool Server::onAir() const {
    return transmit_ != nullptr && (transmit_->ptt() || transmit_->onAir());
}

std::string Server::applyOtherVfo(bool offset, std::int64_t number) {
    const Station now = station();
    if (!now.otherHz) {
        return "der zweite VFO lässt sich hier nicht setzen";
    }
    const std::int64_t hz = offset ? (now.centreHz > 0 ? now.centreHz : now.hz) + number : number;
    if (hz <= 0) {
        return "Frequenz ungültig";
    }
    if (hz == *now.otherHz) {
        return {};
    }
    if (now.split && onAir()) {
        return "während des Sendens bleibt die Sendefrequenz stehen";
    }
    return rig_.setControl("vfo/other_hz", double(hz)) == rigctld::Outcome::Ok ? std::string() : "abgelehnt";
}

// Split moves the transmission to the other VFO, and StyXmtr remembers it: whoever
// switched it on takes it along when leaving, or the operator would go on transmitting there.
std::string Server::applySplit(int client, bool on) {
    const Station now = station();
    if (now.split == on) {
        if (splitEnds_) { // the one before has just left, a new one carries on
            splitEnds_ = false;
            splitBy_ = client;
        }
        return {};
    }
    if (on && !now.otherHz) {
        return "der zweite VFO lässt sich hier nicht setzen";
    }
    if (onAir()) {
        return "während des Sendens bleibt die Sendefrequenz stehen";
    }
    if (rig_.setControl("vfo/split", on) != rigctld::Outcome::Ok) {
        return "abgelehnt";
    }
    splitBy_ = on ? client : 0;
    splitEnds_ = false;
    return {};
}

void Server::splitOff() {
    if (rig_.control("vfo/split").toBool()) {
        log::info(kLog, "TCI: Programm weg, Split aus");
        rig_.setControl("vfo/split", false);
    }
    splitBy_ = 0;
    splitEnds_ = false;
}

// A client is gone. Its split ends with the next tick in which nothing is on the air.
void Server::left(int client) {
    if (client != 0 && client == splitBy_) {
        splitEnds_ = true;
    }
    release(client, "Verbindung weg");
}

// Tune transmits, so it belongs to whoever switched it on, like the PTT.
std::string Server::applyTune(int client, bool on) {
    if (!on) {
        tuneOff(); // always allowed, whoever switched it on
        return {};
    }
    if (rig_.control("tx/tx_tune").toBool()) {
        return {};
    }
    if (transmit_ == nullptr) {
        return "dieser Port empfängt nur";
    }
    if (transmit_->onAir()) {
        return "es wird schon gesendet";
    }
    if (!transmit_->available()) {
        return "Senden ist gesperrt";
    }
    if (rig_.setControl("tx/tx_tune", true) != rigctld::Outcome::Ok) {
        return transmit_->note().isEmpty() ? std::string("abgelehnt") : transmit_->note().toStdString();
    }
    tunedBy_ = client;
    return {};
}

void Server::tuneOff() {
    if (rig_.control("tx/tx_tune").toBool()) {
        rig_.setControl("tx/tx_tune", false);
    }
    tunedBy_ = 0;
}

void Server::applyPtt(int client, const Command& command, bool audio) {
    if (transmit_ == nullptr) {
        return; // the worker does not even pass it on
    }
    if (!parseBool(command.args[1])) {
        // Releasing is always allowed, whoever keyed.
        if (streaming_) {
            transmit_->stopStream();
        } else {
            rig_.setPtt(false);
        }
        keyedBy_ = 0;
        return;
    }
    if (transmit_->ptt()) {
        return;
    }
    // Without a source named, a program that has its audio running means its own:
    // not all of them add "tci".
    const std::string source = command.args.size() > 2 ? lower(command.args[2]) : "tci";
    std::string why;
    if (audio && source == "tci") {
        if (transmit_->startStream()) {
            keyedBy_ = client;
            streaming_ = true;
            post([client](Worker& worker) { worker.txBegin(client); });
            return;
        }
        why = transmit_->note().toStdString();
    } else {
        why = rig_.setPtt(true);
        if (why.empty()) {
            keyedBy_ = client;
            return;
        }
    }
    log::warning(kLog, "TCI: Senden abgelehnt: " + (why.empty() ? std::string("es wird schon gesendet") : why));
}

void Server::release(int client, const std::string& why) {
    if (client != 0 && client == tunedBy_) {
        log::warning(kLog, "TCI: " + (why.empty() ? std::string("Tune aus") : why + " - Tune aus"));
        tuneOff();
        announce();
    }
    if (client == 0 || client != keyedBy_) {
        return;
    }
    if (!why.empty()) {
        log::warning(kLog, "TCI: " + why + " - Empfangen");
    }
    if (streaming_) {
        transmit_->stopStream(); // streamEnded() does the rest
    } else {
        keyedBy_ = 0;
        rig_.setPtt(false);
    }
    announce();
}

} // namespace styxmtr::app::tci
