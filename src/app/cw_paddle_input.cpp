#include "app/cw_paddle_input.h"

#include <QSettings>

#include <chrono>
#include <exception>

#include "app/cw_keyer_input.h"
#include "device/cwkeyer.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::app {

namespace {

const QString kPortKey = QStringLiteral("cw/paddle_port");
constexpr int kIdleWaitMs = 50; // idle: just wait for a change
constexpr int kBusyWaitMs = 1;  // an element is running: compute again soon
constexpr auto kRetry = std::chrono::milliseconds(1000);

std::int64_t nowMicros() {
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// The real adapter.
class SerialLines : public CwPaddleInput::Lines {
public:
    explicit SerialLines(const std::string& port) : lines_(port, true) {}
    device::ModemLineState readAll() override { return lines_.readAll(); }
    bool waitChange(int timeoutMs) override { return lines_.waitChange(timeoutMs); }
    std::string port() const override { return lines_.port(); }

private:
    device::ModemLines lines_;
};

} // namespace

CwPaddleInput::CwPaddleInput(rigctld::RigPort& rig, CwKeyerInput& settings, QObject* parent)
    : QObject(parent), rig_(rig), settingsSource_(settings) {
    timer_.setInterval(200);
    connect(&timer_, &QTimer::timeout, this, &CwPaddleInput::publish);
    connect(&settingsSource_, &CwKeyerInput::settingsChanged, this, &CwPaddleInput::takeSettings);
    takeSettings();
    port_ = QSettings().value(kPortKey).toString().trimmed();
    if (!port_.isEmpty()) {
        start();
    }
}

CwPaddleInput::~CwPaddleInput() {
    stop();
}

void CwPaddleInput::takeSettings() {
    core::PaddleKeyer::Settings s;
    s.mode = device::cwkeyer::modeFromName(settingsSource_.mode().toStdString()).value_or(s.mode);
    s.wpm = settingsSource_.wpm();
    s.weight = settingsSource_.weight();
    s.reverse = settingsSource_.reverse();
    std::lock_guard lock(mutex_);
    settings_ = s;
}

void CwPaddleInput::setLinesFactory(LinesFactory factory) {
    stop();
    factory_ = std::move(factory);
    if (!port_.isEmpty()) {
        start();
    }
}

void CwPaddleInput::setPort(const QString& port) {
    const QString wanted = port.trimmed();
    if (wanted == port_) {
        return;
    }
    stop();
    port_ = wanted;
    QSettings settings;
    if (port_.isEmpty()) {
        settings.remove(kPortKey);
    } else {
        settings.setValue(kPortKey, port_);
    }
    Q_EMIT settingsChanged();
    if (!port_.isEmpty()) {
        start();
    }
    publish();
}

void CwPaddleInput::refreshPorts() {
    QStringList all;
    for (const std::string& port : device::findFootSwitchPorts()) {
        all << QString::fromStdString(port);
    }
    if (all != ports_) {
        ports_ = all;
        Q_EMIT portsChanged();
    }
}

void CwPaddleInput::start() {
    stop();
    running_ = true;
    reader_ = std::thread(&CwPaddleInput::readLoop, this, port_.toStdString());
    timer_.start();
}

void CwPaddleInput::stop() {
    timer_.stop();
    running_ = false;
    if (reader_.joinable()) {
        reader_.join();
    }
    std::lock_guard lock(mutex_);
    reader_state_ = {};
}

// In the reader thread: the edge with its age to the CW key. A refusal (not CW,
// QO-100, PTT on) is logged once and shown as a problem in the display.
void CwPaddleInput::deliver(const core::PaddleKeyer::Edge& edge, std::int64_t nowUs) {
    const std::string refusal = rig_.cwKey(edge.down, std::max<std::int64_t>(0, nowUs - edge.atUs));
    if (refusal != lastRefusal_ && edge.down) {
        lastRefusal_ = refusal;
        if (!refusal.empty()) {
            log::warning(log::kRig, "CW-Taste am FTDI: " + refusal);
        }
        std::lock_guard lock(mutex_);
        reader_state_.problem = QString::fromStdString(refusal);
    }
}

void CwPaddleInput::readLoop(std::string wanted) {
    threads::nameCurrentThread("styxmtr-cw-paddle");
    threads::setPriority(threads::Priority::Stream);
    threads::fineTimer(); // the keyer waits 1 ms between elements
    core::PaddleKeyer keyer;
    std::unique_ptr<Lines> lines;
    std::string lastProblem;
    auto nextTry = std::chrono::steady_clock::now();
    while (running_) {
        if (!lines) {
            if (std::chrono::steady_clock::now() < nextTry) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            try {
                lines = factory_ ? factory_(wanted)
                                 : std::make_unique<SerialLines>(device::resolveFootSwitchPort(wanted));
                log::info(log::kRig, "CW-Taste am FTDI an " + lines->port());
                lastProblem.clear();
                std::lock_guard lock(mutex_);
                reader_state_.port = QString::fromStdString(lines->port());
                reader_state_.problem.clear();
            } catch (const std::exception& error) {
                lines.reset();
                nextTry = std::chrono::steady_clock::now() + kRetry;
                if (error.what() != lastProblem) {
                    lastProblem = error.what();
                    log::warning(log::kRig, "CW-Taste am FTDI: " + lastProblem);
                }
                std::lock_guard lock(mutex_);
                reader_state_ = {};
                reader_state_.problem = QString::fromStdString(lastProblem);
                continue;
            }
        }
        core::PaddleKeyer::Settings settings;
        {
            std::lock_guard lock(mutex_);
            settings = settings_;
        }
        try {
            lines->waitChange(keyer.busy(nowMicros(), settings) ? kBusyWaitMs : kIdleWaitMs);
            // Take the time right after waking up: it applies to a new press.
            const std::int64_t now = nowMicros();
            const device::ModemLineState state = lines->readAll();
            for (const auto& edge : keyer.advance(now, state.cts, state.dsr, settings)) {
                deliver(edge, nowMicros());
            }
            std::lock_guard lock(mutex_);
            reader_state_.dit = state.cts;
            reader_state_.dah = state.dsr;
            reader_state_.down = keyer.key();
        } catch (const std::exception& error) {
            lines.reset();
            const std::int64_t now = nowMicros();
            for (const auto& edge : keyer.release(now)) { // a held key is released
                deliver(edge, now);
            }
            nextTry = std::chrono::steady_clock::now() + kRetry;
            lastProblem = error.what();
            log::warning(log::kRig, "CW-Taste am FTDI: " + lastProblem);
            std::lock_guard lock(mutex_);
            reader_state_ = {};
            reader_state_.problem = QString::fromStdString(lastProblem);
        }
    }
    const std::int64_t now = nowMicros();
    for (const auto& edge : keyer.release(now)) {
        deliver(edge, now);
    }
}

void CwPaddleInput::publish() {
    Snapshot now;
    {
        std::lock_guard lock(mutex_);
        now = reader_state_;
    }
    if (!(now == shown_)) {
        shown_ = now;
        Q_EMIT stateChanged();
    }
}

} // namespace styxmtr::app
