#include "device/mio.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <chrono>

#include "core/config.h"
#include "device/backend.h"
#include "base/log.h"
#include "base/threads.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace styxmtr::device {

namespace {

constexpr int kConnectTimeoutMs = 10'000;
constexpr int kReplyTimeoutMs = 2'000;

std::string expandHome(const std::string& path) {
    QString text = QString::fromStdString(path);
    if (text.startsWith(QLatin1Char('~'))) {
        text = QDir::homePath() + text.mid(1);
    }
    return QDir::toNativeSeparators(QDir::cleanPath(text)).toStdString();
}

std::string replace(std::string text, const std::string& what, const std::string& with) {
    for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + with.size())) {
        text.replace(at, what.size(), with);
    }
    return text;
}

// One connection with its process; lives only in the MioPtt thread.
class Link {
public:
    explicit Link(const MioOptions& options, std::string script) : options_(options), script_(std::move(script)) {}
    ~Link() { disconnect(); }

    // Checked fresh, like Python's poll(): without an event loop, QProcess only
    // notices the end of the child when asked.
    bool alive() {
        if (!process_) {
            return false;
        }
        if (process_->state() == QProcess::Running) {
            process_->waitForFinished(0);
        }
        return process_->state() == QProcess::Running;
    }

    void connect() {
        disconnect();
        const std::string knownHosts = options_.knownHosts.empty() ? core::configDir() + "/known_hosts"
                                                                   : options_.knownHosts;
        QDir().mkpath(QFileInfo(QString::fromStdString(expandHome(knownHosts))).absolutePath());
        QString program;
        QStringList arguments;
        if (!options_.command.empty()) {
            program = QString::fromStdString(options_.command.front());
            for (std::size_t i = 1; i < options_.command.size(); ++i) {
                arguments << QString::fromStdString(options_.command[i]);
            }
            arguments << QString::fromStdString(script_);
        } else {
            program = QStandardPaths::findExecutable(QStringLiteral("ssh"));
            if (program.isEmpty()) {
                program = QStringLiteral("ssh");
            }
            for (const std::string& argument :
                 mioSshArguments(options_.host, options_.user, options_.key, knownHosts, script_)) {
                arguments << QString::fromStdString(argument);
            }
        }
        process_ = std::make_unique<QProcess>();
#ifdef _WIN32
        process_->setCreateProcessArgumentsModifier(
            [](QProcess::CreateProcessArguments* args) { args->flags |= CREATE_NO_WINDOW; });
#endif
        process_->start(program, arguments);
        if (!process_->waitForStarted(5'000)) {
            const std::string why = process_->errorString().toStdString();
            process_.reset();
            throw DeviceError("ssh liess sich nicht starten: " + why);
        }
        const std::optional<std::string> line = nextLine(kConnectTimeoutMs);
        if (!line || line->rfind("ready ", 0) != 0) {
            std::string reason = line.value_or("");
            if (reason.empty()) {
                reason = errors_.empty() ? "keine Antwort" : errors_.back();
            }
            disconnect();
            throw DeviceError("PTT über MIO" + std::to_string(options_.pin) + ": Anmeldung am Pluto gescheitert (" +
                              reason + ")");
        }
        const QStringList parts = QString::fromStdString(*line).split(QLatin1Char(' '));
        level = parts.size() > 2 && parts[2].size() == 1 && parts[2][0].isDigit() ? std::optional<int>(parts[2].toInt())
                                                                                  : std::nullopt;
        log::info(log::kRig, "PTT über MIO" + std::to_string(options_.pin) + " verbunden (gpio" +
                                 (parts.size() > 1 ? parts[1].toStdString() : std::string("?")) + ", Pegel " +
                                 (parts.size() > 2 ? parts[2].toStdString() : std::string("?")) + ")");
    }

    void disconnect() {
        if (!process_) {
            return;
        }
        process_->closeWriteChannel();
        if (!process_->waitForFinished(2'000)) {
            process_->kill();
            process_->waitForFinished(1'000);
        }
        process_.reset();
        lines_.clear();
        partial_.clear();
    }

    void send(const std::string& text) {
        if (!alive()) {
            throw std::runtime_error("keine Verbindung");
        }
        // With a bare \n; otherwise the shell on the Pluto read "0\r".
        const std::string raw = text + "\n";
        process_->write(raw.data(), static_cast<qint64>(raw.size()));
        process_->waitForBytesWritten(1'000);
    }

    int switchTo(int wanted) {
        drain();
        lines_.clear();
        send(std::to_string(wanted));
        const std::optional<std::string> line = nextLine(kReplyTimeoutMs);
        if (!line || line->rfind("v ", 0) != 0) {
            throw std::runtime_error(line.value_or("keine Antwort"));
        }
        level = std::stoi(line->substr(2));
        return *level;
    }

    std::optional<int> level;

private:
    void drain() {
        if (!process_) {
            return;
        }
        partial_ += process_->readAllStandardOutput().toStdString();
        for (std::size_t at = partial_.find('\n'); at != std::string::npos; at = partial_.find('\n')) {
            std::string line = partial_.substr(0, at);
            partial_.erase(0, at + 1);
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
                line.pop_back();
            }
            lines_.push_back(line);
        }
        for (const QByteArray& raw : process_->readAllStandardError().split('\n')) {
            const std::string text = raw.trimmed().toStdString();
            // OpenSSH warns about old dropbear ("** ..."); no reason for doubt.
            if (!text.empty() && text.rfind("**", 0) != 0) {
                errors_.push_back(text);
            }
        }
    }

    std::optional<std::string> nextLine(int timeoutMs) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
        while (true) {
            drain();
            if (!lines_.empty()) {
                std::string line = lines_.front();
                lines_.pop_front();
                return line;
            }
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline -
                                                                                    std::chrono::steady_clock::now())
                                  .count();
            if (left <= 0 || !process_ || process_->state() != QProcess::Running) {
                drain();
                if (!lines_.empty()) {
                    continue;
                }
                return std::nullopt;
            }
            process_->waitForReadyRead(static_cast<int>(std::min<long long>(left, 100)));
        }
    }

    const MioOptions& options_;
    const std::string script_;
    std::unique_ptr<QProcess> process_;
    std::deque<std::string> lines_;
    std::vector<std::string> errors_;
    std::string partial_;
};

} // namespace

std::string mioRemoteScript(int pin, int idleLevel, int timeoutS) {
    if (pin < 0 || pin > 53) {
        throw std::invalid_argument("MIO" + std::to_string(pin) + " gibt es nicht, der Zynq-7010 hat MIO0 bis MIO53");
    }
    static const std::string kTemplate =
        "B=; for c in /sys/class/gpio/gpiochip*; do\n"
        "  [ \"$(cat $c/label)\" = zynq_gpio ] && B=$(cat $c/base); done\n"
        "[ -n \"$B\" ] || { echo \"error zynq_gpio fehlt\"; exit 1; }\n"
        "N=$((B+@PIN@)); G=/sys/class/gpio/gpio$N\n"
        "[ -d $G ] || echo $N > /sys/class/gpio/export || { echo \"error export $N\"; exit 1; }\n"
        "if [ @IDLE@ = 1 ]; then echo high > $G/direction; else echo low > $G/direction; fi\n"
        "echo \"ready $N $(cat $G/value)\"\n"
        "CR=$(printf '\\r')\n"
        "while read -t @TIMEOUT@ c; do\n"
        "  c=${c%$CR}\n"
        "  case \"$c\" in\n"
        "    0|1) echo $c > $G/value; echo \"v $(cat $G/value)\" ;;\n"
        "    q) break ;;\n"
        "  esac\n"
        "done\n"
        "echo @IDLE@ > $G/value\n"
        "echo \"bye $(cat $G/value)\"\n";
    std::string script = replace(kTemplate, "@PIN@", std::to_string(pin));
    script = replace(script, "@IDLE@", idleLevel ? "1" : "0");
    return replace(script, "@TIMEOUT@", std::to_string(timeoutS));
}

std::vector<std::string> mioSshArguments(const std::string& host, const std::string& user, const std::string& key,
                                         const std::string& knownHosts, const std::string& script) {
    return {"-T",
            "-i",
            expandHome(key),
            "-o",
            "BatchMode=yes",
            "-o",
            "StrictHostKeyChecking=accept-new",
            "-o",
            "UserKnownHostsFile=" + expandHome(knownHosts),
            "-o",
            "ConnectTimeout=5",
            "-o",
            "ServerAliveInterval=1",
            "-o",
            "ServerAliveCountMax=3",
            "-o",
            "LogLevel=ERROR",
            user + "@" + host,
            script};
}

MioPtt::MioPtt(MioOptions options) : options_(std::move(options)) {
    if (options_.host.empty() && options_.command.empty()) {
        throw DeviceError("PTT über MIO braucht eine Netzadresse (uri = ip:...)");
    }
    mioRemoteScript(options_.pin, 0); // checks the pin
    worker_ = std::thread([this] { run(); });
}

MioPtt::~MioPtt() {
    close();
}

void MioPtt::run() {
    threads::nameCurrentThread("plutotrx-mio");
    Link link(options_, mioRemoteScript(options_.pin, options_.activeHigh ? 0 : 1, options_.remoteTimeoutS));
    const auto heartbeat = std::chrono::duration<double>(options_.heartbeatS);
    // Check every 100 ms whether the connection is still up (keyedAtDevice
    // should not be stale); the heartbeat only at its own interval.
    const auto look = std::min<std::chrono::duration<double>>(heartbeat, std::chrono::milliseconds(100));
    auto lastBeat = std::chrono::steady_clock::now();
    while (true) {
        std::shared_ptr<Request> request;
        {
            std::unique_lock lock(mutex_);
            wake_.wait_for(lock, look, [this] { return !requests_.empty(); });
            if (!requests_.empty()) {
                request = requests_.front();
                requests_.pop_front();
            }
        }
        if (!request) {
            if (link.alive() && std::chrono::steady_clock::now() - lastBeat >= heartbeat) {
                lastBeat = std::chrono::steady_clock::now();
                try {
                    link.send("p");
                } catch (const std::exception&) {
                    link.disconnect();
                }
            }
            std::lock_guard lock(mutex_);
            connected_ = link.alive();
            continue;
        }
        if (request->closing) {
            if (link.alive()) {
                try {
                    link.switchTo(options_.activeHigh ? 0 : 1);
                    link.send("q");
                } catch (const std::exception&) {
                }
            }
            link.disconnect();
            {
                std::lock_guard lock(mutex_);
                connected_ = false;
            }
            request->done.set_value({});
            return;
        }
        std::string error;
        std::optional<int> got;
        for (int attempt = 1; attempt <= 2; ++attempt) {
            try {
                if (!link.alive()) {
                    link.connect();
                }
                got = link.switchTo(request->level);
                break;
            } catch (const std::exception& failure) {
                link.disconnect();
                if (attempt == 2) {
                    const std::string text = failure.what();
                    error = text.rfind("PTT über MIO", 0) == 0
                                ? text
                                : "PTT über MIO" + std::to_string(options_.pin) + ": " + text;
                }
            }
        }
        if (got && *got != request->level) {
            error = "MIO" + std::to_string(options_.pin) + " steht nach dem Schalten auf " + std::to_string(*got) +
                    ", gewollt war " + std::to_string(request->level);
        }
        {
            std::lock_guard lock(mutex_);
            level_ = got;
            connected_ = link.alive();
        }
        request->done.set_value(error);
    }
}

void MioPtt::set(bool keyed) {
    auto request = std::make_shared<Request>();
    request->level = keyed == options_.activeHigh ? 1 : 0;
    std::future<std::string> result = request->done.get_future();
    {
        std::lock_guard lock(mutex_);
        if (finished_) {
            throw DeviceError("PTT über MIO" + std::to_string(options_.pin) + ": schon geschlossen");
        }
        requests_.push_back(request);
    }
    wake_.notify_all();
    if (result.wait_for(std::chrono::seconds(30)) != std::future_status::ready) {
        throw DeviceError("PTT über MIO" + std::to_string(options_.pin) + ": keine Antwort");
    }
    const std::string error = result.get();
    if (!error.empty()) {
        throw DeviceError(error);
    }
}

std::optional<bool> MioPtt::keyedAtDevice() {
    std::lock_guard lock(mutex_);
    if (!connected_ || !level_) {
        return std::nullopt;
    }
    return (*level_ == 1) == options_.activeHigh;
}

std::string MioPtt::describe() const {
    return "MIO" + std::to_string(options_.pin) + ", getastet " + (options_.activeHigh ? "hoch" : "tief");
}

void MioPtt::close() {
    std::future<std::string> result;
    {
        std::lock_guard lock(mutex_);
        if (finished_) {
            return;
        }
        finished_ = true;
        auto request = std::make_shared<Request>();
        request->closing = true;
        result = request->done.get_future();
        requests_.push_back(request);
    }
    wake_.notify_all();
    result.wait_for(std::chrono::seconds(10));
    if (worker_.joinable()) {
        worker_.join();
    }
}

} // namespace styxmtr::device
