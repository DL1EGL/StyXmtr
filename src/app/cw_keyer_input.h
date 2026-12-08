// The ESP32 CW keyer as a source for the CW key.
//
// A separate thread reads the keyer over USB (device/serial_stream), assembles
// the frames and puts every edge on this computer's clock (device/cwkeyer).
// The edge goes immediately, together with its age, to the rig's CW key
// (RigPort::cwKey). This also applies over the network (RemoteRig): the keyer
// is connected to the computer running the UI.
//
// The sidetone comes from the ESP32. Without a sign of life for 0.5 s the
// thread releases the key.
//
// Setting in the INI: cw/keyer_port ("" off, "auto", "COM7").
//
// The keyer settings (mode, WPM, weight, reverse, sidetone, pitch, volume) are
// stored in the INI under cw/keyer_* and in the ESP32. The INI wins: if the
// keyer reports something else after connecting, it gets the INI. If the INI
// holds nothing yet, StyXmtr takes over what the keyer reports.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "app/rigctld.h"
#include "device/cwkeyer.h"
#include "device/serial_stream.h"

namespace styxmtr::app {

class CwKeyerInput : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("CwKeyerInput kommt aus Radio")

    // Empty = off, "auto" = the one keyer found, otherwise the port.
    Q_PROPERTY(QString port READ port WRITE setPort NOTIFY settingsChanged)
    Q_PROPERTY(QStringList ports READ ports NOTIFY portsChanged)
    // The keyer settings. mode: "straight", "iambic_a", "iambic_b", "bug".
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY settingsChanged)
    Q_PROPERTY(int wpm READ wpm WRITE setWpm NOTIFY settingsChanged)
    Q_PROPERTY(int weight READ weight WRITE setWeight NOTIFY settingsChanged)
    Q_PROPERTY(bool reverse READ reverse WRITE setReverse NOTIFY settingsChanged)
    Q_PROPERTY(bool sidetone READ sidetone WRITE setSidetone NOTIFY settingsChanged)
    Q_PROPERTY(int toneHz READ toneHz WRITE setToneHz NOTIFY settingsChanged)
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY settingsChanged)
    // Network buffer: the service keys this much later over the network, ms. For all sources.
    Q_PROPERTY(int netBufferMs READ netBufferMs WRITE setNetBufferMs NOTIFY settingsChanged)
    // Live: opened port, sign of life, firmware, key, problem, and whether the
    // keyer has reported StyXmtr's settings.
    Q_PROPERTY(QString openedPort READ openedPort NOTIFY stateChanged)
    Q_PROPERTY(bool alive READ alive NOTIFY stateChanged)
    Q_PROPERTY(QString firmware READ firmware NOTIFY stateChanged)
    Q_PROPERTY(bool down READ down NOTIFY stateChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY stateChanged)
    Q_PROPERTY(bool configApplied READ configApplied NOTIFY stateChanged)

public:
    using StreamFactory = std::function<std::unique_ptr<device::ByteStream>(const std::string& port)>;

    explicit CwKeyerInput(rigctld::RigPort& rig, QObject* parent = nullptr);
    ~CwKeyerInput() override;

    QString port() const { return port_; }
    void setPort(const QString& port);
    QStringList ports() const { return ports_; }
    Q_INVOKABLE void refreshPorts();

    QString mode() const;
    void setMode(const QString& mode);
    int wpm() const { return settings_.wpm; }
    void setWpm(int wpm);
    int weight() const { return settings_.weight; }
    void setWeight(int weight);
    bool reverse() const { return settings_.reverse; }
    void setReverse(bool on);
    bool sidetone() const { return settings_.sidetone; }
    void setSidetone(bool on);
    int toneHz() const { return settings_.toneHz; }
    void setToneHz(int hz);
    int volume() const { return settings_.volume; }
    void setVolume(int volume);
    static constexpr int kNetBufferDefaultMs = 150;
    static constexpr int kNetBufferMinMs = 0;
    static constexpr int kNetBufferMaxMs = 500;
    int netBufferMs() const { return netBufferMs_; }
    void setNetBufferMs(int ms);

    QString openedPort() const { return shown_.port; }
    bool alive() const { return shown_.alive; }
    QString firmware() const { return shown_.firmware; }
    bool down() const { return shown_.down; }
    QString problem() const { return shown_.problem; }
    bool configApplied() const { return shown_.config && *shown_.config == settings_; }

    // For tests: this stream instead of the serial port. Before setPort.
    void setStreamFactory(StreamFactory factory);

Q_SIGNALS:
    void settingsChanged();
    void portsChanged();
    void stateChanged();

private:
    struct Snapshot {
        QString port;
        bool alive = false;
        QString firmware;
        bool down = false;
        QString problem;
        std::optional<device::cwkeyer::KeyerConfig> config; // as the keyer reports it
        bool operator==(const Snapshot&) const = default;
    };

    void start();
    void stop();
    void readLoop(std::string wanted);
    void deliver(bool down, device::cwkeyer::Clock::time_point t);
    void publish();
    void applySettings(const device::cwkeyer::KeyerConfig& wanted);
    void saveSettings();

    rigctld::RigPort& rig_;
    QString port_;
    QStringList ports_;
    QTimer timer_; // the display, 200 ms
    StreamFactory factory_;

    device::cwkeyer::KeyerConfig settings_; // the settings from the INI
    bool hasSettings_ = false;              // is there anything in the INI yet?
    int netBufferMs_ = kNetBufferDefaultMs; // cw/net_buffer_ms

    std::thread reader_;
    std::atomic<bool> running_{false};
    std::mutex mutex_;
    Snapshot reader_state_;                              // under mutex_
    std::optional<device::cwkeyer::KeyerConfig> wanted_; // under mutex_: what the keyer should have
    std::string lastRefusal_;                            // reader thread only
    Snapshot shown_;
};

} // namespace styxmtr::app
