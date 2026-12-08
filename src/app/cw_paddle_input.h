// Straight key or paddles on the FTDI adapter as a source for the CW key.
//
// For everyone without the ESP32 keyer. A separate thread waits for a change
// of CTS or DSR (Windows: driver event, Linux and macOS: read every 1 ms),
// takes the time immediately, debounces and runs the keyer of the ESP32
// firmware (core::PaddleKeyer). Every edge goes with its age to the rig's CW
// key (RigPort::cwKey), also over the network (RemoteRig).
//
// Wiring: straight key RTS -> CTS (DB9 pin 7 to 8). Paddle: common to RTS
// (pin 7), dit to CTS (pin 8), dah to DSR (pin 6). TTL cable: common to GND,
// dit to CTS#, dah to DSR#.
//
// No sidetone: whoever keys via the FTDI needs an external one. Mode, WPM,
// weight and reverse come from the keyer settings (CwKeyerInput, cw/keyer_*),
// so that there is only one set.
//
// INI: cw/paddle_port ("" off, "auto", "COM6").
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "app/rigctld.h"
#include "core/paddle_keyer.h"
#include "device/serial_lines.h"

namespace styxmtr::app {

class CwKeyerInput;

class CwPaddleInput : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("CwPaddleInput kommt aus Radio")

    // Empty = off, "auto" = the one FTDI adapter, otherwise the port.
    Q_PROPERTY(QString port READ port WRITE setPort NOTIFY settingsChanged)
    Q_PROPERTY(QStringList ports READ ports NOTIFY portsChanged)
    // Live: opened port, dit (CTS), dah (DSR), key, problem.
    Q_PROPERTY(QString openedPort READ openedPort NOTIFY stateChanged)
    Q_PROPERTY(bool dit READ dit NOTIFY stateChanged)
    Q_PROPERTY(bool dah READ dah NOTIFY stateChanged)
    Q_PROPERTY(bool down READ down NOTIFY stateChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY stateChanged)

public:
    // What the thread needs from the port; tests plug in lines without an
    // adapter behind them.
    class Lines {
    public:
        virtual ~Lines() = default;
        virtual device::ModemLineState readAll() = 0;
        virtual bool waitChange(int timeoutMs) = 0;
        virtual std::string port() const = 0;
    };
    using LinesFactory = std::function<std::unique_ptr<Lines>(const std::string& port)>;

    CwPaddleInput(rigctld::RigPort& rig, CwKeyerInput& settings, QObject* parent = nullptr);
    ~CwPaddleInput() override;

    QString port() const { return port_; }
    void setPort(const QString& port);
    QStringList ports() const { return ports_; }
    Q_INVOKABLE void refreshPorts();

    QString openedPort() const { return shown_.port; }
    bool dit() const { return shown_.dit; }
    bool dah() const { return shown_.dah; }
    bool down() const { return shown_.down; }
    QString problem() const { return shown_.problem; }

    // For tests: these lines instead of the adapter. Before setPort.
    void setLinesFactory(LinesFactory factory);

Q_SIGNALS:
    void settingsChanged();
    void portsChanged();
    void stateChanged();

private:
    struct Snapshot {
        QString port;
        bool dit = false;
        bool dah = false;
        bool down = false;
        QString problem;
        bool operator==(const Snapshot&) const = default;
    };

    void start();
    void stop();
    void readLoop(std::string wanted);
    void deliver(const core::PaddleKeyer::Edge& edge, std::int64_t nowUs);
    void takeSettings();
    void publish();

    rigctld::RigPort& rig_;
    CwKeyerInput& settingsSource_;
    QString port_;
    QStringList ports_;
    QTimer timer_; // the display, 200 ms
    LinesFactory factory_;

    std::thread reader_;
    std::atomic<bool> running_{false};
    std::mutex mutex_;
    Snapshot reader_state_;                 // under mutex_
    core::PaddleKeyer::Settings settings_;  // under mutex_
    std::string lastRefusal_;               // reader thread only
    Snapshot shown_;
};

} // namespace styxmtr::app
