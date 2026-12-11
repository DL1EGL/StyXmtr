// Foot switch as PTT via a USB-serial adapter (FTDI).
//
// A dedicated thread reads the selected status line (CTS, DSR or DCD,
// device/serial_lines) every 10 ms. What follows from that for the PTT is
// computed by device::FootSwitchLogic in the UI thread, where MIDI and the
// console also key via the rigctld port. This way the foot switch also works
// over the network (RemoteRig): it is attached to the computer running the UI.
//
// Settings in the INI, group ptt/: foot_port ("" off, "auto", "COM5"),
// foot_line (cts, dsr, dcd), foot_mode (hold, toggle), foot_invert.
#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "app/rigctld.h"
#include "device/foot_switch.h"

namespace styxmtr::app {

class FootSwitch : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("FootSwitch kommt aus Radio")

    // Empty = off, "auto" = the single FTDI adapter, otherwise the port name.
    Q_PROPERTY(QString port READ port WRITE setPort NOTIFY settingsChanged)
    Q_PROPERTY(QString line READ line WRITE setLine NOTIFY settingsChanged)
    // "hold" (momentary) or "toggle" (latching).
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY settingsChanged)
    Q_PROPERTY(bool inverted READ inverted WRITE setInverted NOTIFY settingsChanged)
    // All serial ports and those with an FTDI chip (refreshPorts).
    Q_PROPERTY(QStringList ports READ ports NOTIFY portsChanged)
    Q_PROPERTY(QStringList ftdiPorts READ ftdiPorts NOTIFY portsChanged)
    // Live: the opened port, whether the line is present, whether the foot is
    // on the switch, whether it must be released first, and what is not working.
    Q_PROPERTY(QString openedPort READ openedPort NOTIFY stateChanged)
    Q_PROPERTY(bool present READ present NOTIFY stateChanged)
    Q_PROPERTY(bool pressed READ pressed NOTIFY stateChanged)
    Q_PROPERTY(bool waitingForRelease READ waitingForRelease NOTIFY stateChanged)
    Q_PROPERTY(bool timedOut READ timedOut NOTIFY stateChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY stateChanged)

public:
    explicit FootSwitch(rigctld::RigPort& rig, QObject* parent = nullptr);
    ~FootSwitch() override;

    QString port() const { return port_; }
    void setPort(const QString& port);
    QString line() const { return line_; }
    void setLine(const QString& line);
    QString mode() const { return mode_; }
    void setMode(const QString& mode);
    bool inverted() const { return logic_.inverted(); }
    void setInverted(bool inverted);

    QStringList ports() const { return ports_; }
    QStringList ftdiPorts() const { return ftdiPorts_; }
    Q_INVOKABLE void refreshPorts();

    QString openedPort() const { return openedPort_; }
    bool present() const { return logic_.present(); }
    bool pressed() const { return logic_.pressed(); }
    bool waitingForRelease() const { return logic_.waitingForRelease(); }
    bool timedOut() const { return logic_.timedOut(); }
    // Maximum transmit time, set by Radio for foot switch, MIDI and console together.
    void setMaxKeyed(std::chrono::seconds max) { logic_.setMaxKeyed(max); }
    // The foot switch keyed the PTT (the maximum transmit time applies).
    bool keyed() const { return logic_.keyed(); }
    std::chrono::seconds maxKeyed() const { return logic_.maxKeyed(); }
    QString problem() const { return problem_; }

    // For tests: set the line state instead of reading it (-1 absent, 0 off, 1 on).
    // While set, no reader thread runs.
    Q_INVOKABLE void injectLine(int state);

Q_SIGNALS:
    void settingsChanged();
    void portsChanged();
    void stateChanged();

private:
    void start();
    void stop();
    void readLoop(std::string wanted);
    void tick();
    void load();

    device::FootSwitchLogic logic_;
    QString port_;
    QString line_ = QStringLiteral("cts");
    QString mode_ = QStringLiteral("hold");
    QStringList ports_;
    QStringList ftdiPorts_;
    QTimer timer_; // 10 ms, only while switched on

    // Shared between reader thread and UI.
    std::thread reader_;
    std::atomic<bool> running_{false};
    std::atomic<int> lineIndex_{0};   // device::ModemLine
    std::atomic<int> lineState_{-1};  // -1 absent, 0 off, 1 on
    std::atomic<bool> injected_{false};
    std::mutex mutex_;
    std::string readerPort_;    // guarded by mutex_
    std::string readerProblem_; // guarded by mutex_

    // Last reported values, so that stateChanged is only emitted on change.
    QString openedPort_;
    QString problem_;
    int shown_ = -1;
};

} // namespace styxmtr::app
