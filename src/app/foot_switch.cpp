#include "app/foot_switch.h"

#include <QSettings>

#include <chrono>
#include <exception>

#include "app/rigctld.h"
#include "device/serial_lines.h"
#include "base/log.h"

namespace styxmtr::app {

namespace {

const QString kPortKey = QStringLiteral("ptt/foot_port");
const QString kLineKey = QStringLiteral("ptt/foot_line");
const QString kModeKey = QStringLiteral("ptt/foot_mode");
const QString kInvertKey = QStringLiteral("ptt/foot_invert");

constexpr auto kPoll = std::chrono::milliseconds(10);
constexpr auto kRetry = std::chrono::milliseconds(1000);

int lineIndexOf(const QString& name) {
    const auto line = device::modemLineFromName(name.toStdString());
    return static_cast<int>(line.value_or(device::ModemLine::Cts));
}

} // namespace

FootSwitch::FootSwitch(rigctld::RigPort& rig, QObject* parent)
    : QObject(parent),
      logic_([&rig](bool on) { return rig.setPtt(on).empty(); }, [&rig] { return rig.reading().tx.value_or(false); }) {
    timer_.setInterval(int(kPoll.count()));
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &FootSwitch::tick);
    load();
    if (!port_.isEmpty()) {
        start();
    }
}

FootSwitch::~FootSwitch() {
    stop();
}

void FootSwitch::load() {
    const QSettings settings;
    port_ = settings.value(kPortKey).toString().trimmed();
    const QString line = settings.value(kLineKey, QStringLiteral("cts")).toString().toLower();
    line_ = device::modemLineFromName(line.toStdString()) ? line : QStringLiteral("cts");
    lineIndex_ = lineIndexOf(line_);
    mode_ = settings.value(kModeKey).toString() == QLatin1String("toggle") ? QStringLiteral("toggle")
                                                                           : QStringLiteral("hold");
    logic_.setMode(mode_ == QLatin1String("toggle") ? device::FootSwitchLogic::Mode::Toggle
                                                    : device::FootSwitchLogic::Mode::Hold);
    logic_.setInverted(settings.value(kInvertKey, false).toBool());
}

void FootSwitch::setPort(const QString& port) {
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
    tick();
}

void FootSwitch::setLine(const QString& line) {
    const QString wanted = line.toLower();
    if (wanted == line_ || !device::modemLineFromName(wanted.toStdString())) {
        return;
    }
    line_ = wanted;
    lineIndex_ = lineIndexOf(line_);
    logic_.release(); // a different line: only active again after release
    QSettings().setValue(kLineKey, line_);
    Q_EMIT settingsChanged();
    tick();
}

void FootSwitch::setMode(const QString& mode) {
    const QString wanted = mode == QLatin1String("toggle") ? QStringLiteral("toggle") : QStringLiteral("hold");
    if (wanted == mode_) {
        return;
    }
    mode_ = wanted;
    logic_.setMode(mode_ == QLatin1String("toggle") ? device::FootSwitchLogic::Mode::Toggle
                                                    : device::FootSwitchLogic::Mode::Hold);
    QSettings().setValue(kModeKey, mode_);
    Q_EMIT settingsChanged();
    tick();
}

void FootSwitch::setInverted(bool inverted) {
    if (inverted == logic_.inverted()) {
        return;
    }
    logic_.setInverted(inverted);
    QSettings().setValue(kInvertKey, inverted);
    Q_EMIT settingsChanged();
    tick();
}

void FootSwitch::refreshPorts() {
    QStringList all;
    for (const device::SerialPortEntry& entry : device::listSerialPorts()) {
        all << QString::fromStdString(entry.port);
    }
    QStringList ftdi;
    for (const std::string& port : device::findFootSwitchPorts()) {
        ftdi << QString::fromStdString(port);
    }
    if (all != ports_ || ftdi != ftdiPorts_) {
        ports_ = all;
        ftdiPorts_ = ftdi;
        Q_EMIT portsChanged();
    }
}

void FootSwitch::injectLine(int state) {
    if (!injected_) {
        stop();
        injected_ = true;
        if (!port_.isEmpty()) {
            timer_.start();
        }
    }
    lineState_ = state < 0 ? -1 : state > 0 ? 1 : 0;
    tick();
}

void FootSwitch::start() {
    if (injected_) {
        timer_.start();
        return;
    }
    stop();
    lineState_ = -1;
    running_ = true;
    reader_ = std::thread(&FootSwitch::readLoop, this, port_.toStdString());
    timer_.start();
}

void FootSwitch::stop() {
    timer_.stop();
    running_ = false;
    if (reader_.joinable()) {
        reader_.join();
    }
    if (!injected_) {
        lineState_ = -1;
    }
    {
        const std::lock_guard lock(mutex_);
        readerPort_.clear();
        readerProblem_.clear();
    }
    logic_.update(std::nullopt); // release a PTT we have keyed
}

void FootSwitch::readLoop(std::string wanted) {
    std::unique_ptr<device::ModemLines> lines;
    std::string lastProblem;
    auto nextTry = std::chrono::steady_clock::now();
    while (running_) {
        const auto now = std::chrono::steady_clock::now();
        if (!lines && now >= nextTry) {
            try {
                lines = std::make_unique<device::ModemLines>(device::resolveFootSwitchPort(wanted));
                log::info(log::kRig, "Fußschalter an " + lines->port());
                const std::lock_guard lock(mutex_);
                readerPort_ = lines->port();
                readerProblem_.clear();
                lastProblem.clear();
            } catch (const std::exception& error) {
                nextTry = now + kRetry;
                if (error.what() != lastProblem) {
                    lastProblem = error.what();
                    log::warning(log::kRig, "Fußschalter: " + lastProblem);
                }
                const std::lock_guard lock(mutex_);
                readerPort_.clear();
                readerProblem_ = lastProblem;
            }
        }
        if (lines) {
            try {
                const auto line = static_cast<device::ModemLine>(lineIndex_.load());
                lineState_ = lines->read(line) ? 1 : 0;
            } catch (const std::exception& error) {
                lines.reset();
                lineState_ = -1;
                nextTry = now + kRetry;
                lastProblem = error.what();
                log::warning(log::kRig, "Fußschalter: " + lastProblem);
                const std::lock_guard lock(mutex_);
                readerPort_.clear();
                readerProblem_ = lastProblem;
            }
        } else {
            lineState_ = -1;
        }
        std::this_thread::sleep_for(kPoll);
    }
}

void FootSwitch::tick() {
    const int state = lineState_.load();
    const bool wasKeyed = logic_.keyed();
    const bool wasTimedOut = logic_.timedOut();
    if (!port_.isEmpty()) {
        logic_.update(state < 0 ? std::nullopt : std::optional<bool>(state > 0));
    }
    if (logic_.timedOut() && !wasTimedOut) {
        log::warning(log::kRig, "Fußschalter: PTT nach " + std::to_string(logic_.maxKeyed().count()) +
                                    " s am Stück zurückgenommen (maximale Sendezeit)");
    }
    if (logic_.keyed() != wasKeyed) {
        log::info(log::kRig, logic_.keyed() ? "Fußschalter: Senden" : "Fußschalter: Empfang");
    }
    QString opened;
    QString problem;
    {
        const std::lock_guard lock(mutex_);
        opened = QString::fromStdString(readerPort_);
        problem = QString::fromStdString(readerProblem_);
    }
    if (injected_ && !port_.isEmpty()) {
        opened = port_ == QLatin1String("auto") ? QStringLiteral("Test") : port_;
    }
    const int shown = (logic_.present() ? 1 : 0) | (logic_.pressed() ? 2 : 0) | (logic_.waitingForRelease() ? 4 : 0) |
                      (logic_.timedOut() ? 8 : 0);
    if (shown != shown_ || opened != openedPort_ || problem != problem_) {
        shown_ = shown;
        openedPort_ = opened;
        problem_ = problem;
        Q_EMIT stateChanged();
    }
}

} // namespace styxmtr::app
