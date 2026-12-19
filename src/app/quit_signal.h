// SIGTERM and SIGINT end StyXmtr in order, like Ctrl+Q after the question.
//
// Found on 19 Dec 2026 on the Pi 5: kill -TERM ended the user interface while
// it was connected to the Pluto, and the log had neither "TX stumm" nor "Rig
// geschlossen". On Linux that hits every shutdown and every logout. The
// service (service_main.cpp) already had such a handler, the interface did not.
//
// The signal handler itself only writes one byte into a socket pair (nothing
// else is allowed there, Qt least of all). A QSocketNotifier reads it in the
// event loop and emits requested(); main.cpp then drops the PTT and closes the
// window as quitNow in Main.qml does, and after exec() radio.close() closes the
// rig.
//
// On Windows nothing changes: installed() stays false.
#pragma once

#include <QObject>

class QSocketNotifier;

namespace styxmtr::app {

class QuitSignal : public QObject {
    Q_OBJECT

public:
    explicit QuitSignal(QObject* parent = nullptr);
    // Restores the previous handlers before the socket pair closes.
    ~QuitSignal() override;

    // Are SIGTERM and SIGINT caught? Always false on Windows.
    bool installed() const { return notifier_ != nullptr; }

Q_SIGNALS:
    // In the event loop, once per signal: SIGTERM or SIGINT.
    void requested(int signalNumber);

private:
    void readPending();

    QSocketNotifier* notifier_ = nullptr;
};

} // namespace styxmtr::app
