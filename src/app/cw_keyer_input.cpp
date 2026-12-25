#include "app/cw_keyer_input.h"

#include <QSettings>

#include <algorithm>
#include <chrono>
#include <exception>
#include <memory>

#include "../../firmware/cwkeyer/src/protocol.h"
#include "device/backend.h"
#include "device/serial_lines.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::app {

namespace {

namespace ck = device::cwkeyer;

const QString kPortKey = QStringLiteral("cw/keyer_port");
const QString kModeKey = QStringLiteral("cw/keyer_mode");
const QString kWpmKey = QStringLiteral("cw/keyer_wpm");
const QString kWeightKey = QStringLiteral("cw/keyer_weight");
const QString kReverseKey = QStringLiteral("cw/keyer_reverse");
const QString kSidetoneKey = QStringLiteral("cw/keyer_sidetone");
const QString kToneKey = QStringLiteral("cw/keyer_tone_hz");
const QString kVolumeKey = QStringLiteral("cw/keyer_volume");
const QString kNetBufferKey = QStringLiteral("cw/net_buffer_ms");
constexpr int kReadTimeoutMs = 20;
constexpr auto kRetry = std::chrono::milliseconds(1000);

} // namespace

CwKeyerInput::CwKeyerInput(rigctld::RigPort& rig, QObject* parent) : QObject(parent), rig_(rig) {
    timer_.setInterval(200);
    connect(&timer_, &QTimer::timeout, this, &CwKeyerInput::publish);
    QSettings settings;
    port_ = settings.value(kPortKey).toString().trimmed();
    netBufferMs_ = std::clamp(settings.value(kNetBufferKey, kNetBufferDefaultMs).toInt(), kNetBufferMinMs,
                              kNetBufferMaxMs);
    if (settings.contains(kWpmKey)) {
        ck::KeyerConfig c;
        c.mode = ck::modeFromName(settings.value(kModeKey).toString().toStdString()).value_or(c.mode);
        c.wpm = settings.value(kWpmKey, c.wpm).toInt();
        c.weight = settings.value(kWeightKey, c.weight).toInt();
        c.reverse = settings.value(kReverseKey, c.reverse).toBool();
        c.sidetone = settings.value(kSidetoneKey, c.sidetone).toBool();
        c.toneHz = settings.value(kToneKey, c.toneHz).toInt();
        c.volume = settings.value(kVolumeKey, c.volume).toInt();
        settings_ = c.clamped();
        hasSettings_ = true;
        wanted_ = settings_;
    }
    if (!port_.isEmpty()) {
        start();
    }
}

CwKeyerInput::~CwKeyerInput() {
    stop();
}

void CwKeyerInput::setStreamFactory(StreamFactory factory) {
    stop();
    factory_ = std::move(factory);
    if (!port_.isEmpty()) {
        start();
    }
}

void CwKeyerInput::setPort(const QString& port) {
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

void CwKeyerInput::refreshPorts() {
    QStringList all;
    for (const std::string& port : ck::findKeyerPorts()) {
        all << QString::fromStdString(port);
    }
    if (all != ports_) {
        ports_ = all;
        Q_EMIT portsChanged();
    }
}

void CwKeyerInput::setNetBufferMs(int ms) {
    const int wanted = std::clamp(ms, kNetBufferMinMs, kNetBufferMaxMs);
    if (wanted == netBufferMs_) {
        return;
    }
    netBufferMs_ = wanted;
    QSettings().setValue(kNetBufferKey, netBufferMs_);
    Q_EMIT settingsChanged();
}

// -- Keyer settings ------------------------------------------------------------------

QString CwKeyerInput::mode() const {
    return QString::fromStdString(ck::modeName(settings_.mode));
}

void CwKeyerInput::setMode(const QString& mode) {
    if (const auto value = ck::modeFromName(mode.toStdString())) {
        ck::KeyerConfig c = settings_;
        c.mode = *value;
        applySettings(c);
    }
}

void CwKeyerInput::setWpm(int wpm) {
    ck::KeyerConfig c = settings_;
    c.wpm = wpm;
    applySettings(c);
}

void CwKeyerInput::setWeight(int weight) {
    ck::KeyerConfig c = settings_;
    c.weight = weight;
    applySettings(c);
}

void CwKeyerInput::setReverse(bool on) {
    ck::KeyerConfig c = settings_;
    c.reverse = on;
    applySettings(c);
}

void CwKeyerInput::setSidetone(bool on) {
    ck::KeyerConfig c = settings_;
    c.sidetone = on;
    applySettings(c);
}

void CwKeyerInput::setToneHz(int hz) {
    ck::KeyerConfig c = settings_;
    c.toneHz = hz;
    applySettings(c);
}

void CwKeyerInput::setVolume(int volume) {
    ck::KeyerConfig c = settings_;
    c.volume = volume;
    applySettings(c);
}

void CwKeyerInput::applySettings(const ck::KeyerConfig& wanted) {
    const ck::KeyerConfig c = wanted.clamped();
    if (hasSettings_ && c == settings_) {
        return;
    }
    settings_ = c;
    hasSettings_ = true;
    saveSettings();
    {
        std::lock_guard lock(mutex_);
        wanted_ = settings_;
    }
    Q_EMIT settingsChanged();
    Q_EMIT stateChanged(); // configApplied depends on it
}

void CwKeyerInput::saveSettings() {
    QSettings settings;
    settings.setValue(kModeKey, mode());
    settings.setValue(kWpmKey, settings_.wpm);
    settings.setValue(kWeightKey, settings_.weight);
    settings.setValue(kReverseKey, settings_.reverse);
    settings.setValue(kSidetoneKey, settings_.sidetone);
    settings.setValue(kToneKey, settings_.toneHz);
    settings.setValue(kVolumeKey, settings_.volume);
}

// -- Thread ---------------------------------------------------------------------------

void CwKeyerInput::start() {
    stop();
    running_ = true;
    reader_ = std::thread(&CwKeyerInput::readLoop, this, port_.toStdString());
    timer_.start();
}

void CwKeyerInput::stop() {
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
void CwKeyerInput::deliver(bool down, ck::Clock::time_point t) {
    const auto age = std::chrono::duration_cast<std::chrono::microseconds>(ck::Clock::now() - t).count();
    const std::string refusal = rig_.cwKey(down, std::max<std::int64_t>(0, age));
    if (refusal != lastRefusal_ && down) {
        lastRefusal_ = refusal;
        if (!refusal.empty()) {
            log::warning(log::kRig, "CW-Keyer: " + refusal);
        }
        std::lock_guard lock(mutex_);
        reader_state_.problem = QString::fromStdString(refusal);
    }
}

void CwKeyerInput::readLoop(std::string wanted) {
    threads::nameCurrentThread("styxmtr-cw-keyer");
    threads::setPriority(threads::Priority::Stream);
    ck::KeyerLink link([this](bool down, ck::Clock::time_point t) { deliver(down, t); });
    ck::FrameDecoder decoder;
    std::unique_ptr<device::ByteStream> stream;
    std::optional<ck::KeyerConfig> sent; // last sent, per connection
    std::string lastProblem;
    auto nextTry = ck::Clock::now();
    std::uint8_t buf[64];
    while (running_) {
        auto now = ck::Clock::now();
        if (!stream && now >= nextTry) {
            try {
                stream = factory_ ? factory_(wanted)
                                  : std::make_unique<device::SerialStream>(ck::resolveKeyerPort(wanted));
                decoder = ck::FrameDecoder();
                link.reset(now);
                sent.reset();
                stream->write(ck::encodeFrame(proto::MSG_QUERY));
                log::info(log::kRig, "CW-Keyer an " + stream->port());
                lastProblem.clear();
                std::lock_guard lock(mutex_);
                reader_state_.port = QString::fromStdString(stream->port());
                reader_state_.problem.clear();
            } catch (const std::exception& error) {
                stream.reset();
                nextTry = now + kRetry;
                if (error.what() != lastProblem) {
                    lastProblem = error.what();
                    log::warning(log::kRig, "CW-Keyer: " + lastProblem);
                }
                std::lock_guard lock(mutex_);
                reader_state_.port.clear();
                reader_state_.problem = QString::fromStdString(lastProblem);
            }
        }
        if (!stream) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            link.tick(ck::Clock::now());
            continue;
        }
        try {
            // Only once the keyer has reported its settings: if they differ from the
            // INI, it gets the INI, once per change.
            std::optional<ck::KeyerConfig> want;
            {
                std::lock_guard lock(mutex_);
                want = wanted_;
            }
            if (want && link.config() && *link.config() != *want && sent != want) {
                stream->write(ck::encodeFrame(proto::MSG_SET_CONFIG, want->toBytes()));
                sent = want;
            }
            const std::size_t got = stream->read(buf, sizeof buf, kReadTimeoutMs);
            const auto arrival = ck::Clock::now();
            for (const auto& [type, payload] : decoder.feed(buf, got)) {
                link.handle(type, payload, arrival);
            }
        } catch (const std::exception& error) {
            stream.reset();
            now = ck::Clock::now();
            link.reset(now); // a held key is released
            nextTry = now + kRetry;
            lastProblem = error.what();
            log::warning(log::kRig, "CW-Keyer: " + lastProblem);
            std::lock_guard lock(mutex_);
            reader_state_.port.clear();
            reader_state_.problem = QString::fromStdString(lastProblem);
        }
        now = ck::Clock::now();
        link.tick(now);
        std::lock_guard lock(mutex_);
        reader_state_.alive = link.alive(now);
        reader_state_.down = link.down();
        reader_state_.firmware = link.hello() ? QString::fromStdString(link.hello()->firmware) : QString();
        reader_state_.config = link.config();
    }
    link.reset(ck::Clock::now());
}

void CwKeyerInput::publish() {
    Snapshot now;
    {
        std::lock_guard lock(mutex_);
        now = reader_state_;
    }
    // If the INI holds nothing yet, what the keyer reports applies.
    if (!hasSettings_ && now.config) {
        settings_ = *now.config;
        hasSettings_ = true;
        saveSettings();
        {
            std::lock_guard lock(mutex_);
            wanted_ = settings_;
        }
        Q_EMIT settingsChanged();
    }
    if (!(now == shown_)) {
        shown_ = now;
        Q_EMIT stateChanged();
    }
}

} // namespace styxmtr::app
