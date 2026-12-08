// Only one StyXmtr per settings folder. After a double click two StyXmtr were
// once running: both opened the Pluto, both played audio, both wrote into the
// same StyXmtr.ini and the same log, and the second did not get the ports.
//
// The lock is a lock file in the settings folder (StyXmtr.lock, with the
// process ID: after a crash it no longer applies). Whoever does not get it
// wakes the first one over a local channel and exits. The first one brings its
// window to the front.
//
// Per settings folder, not per computer: test runs with their own
// STYXMTR_HOME do not disturb a running StyXmtr.
#pragma once

#include <QLocalServer>
#include <QLockFile>
#include <QObject>
#include <QString>

#include <memory>

namespace styxmtr::app {

class SingleInstance : public QObject {
    Q_OBJECT
public:
    explicit SingleInstance(const QString& folder, QObject* parent = nullptr);
    ~SingleInstance() override;

    // Take the lock and listen for wake-up calls. false: one is already running.
    bool claim();

    // Wake the running one. Waits up to timeoutMs for it to listen (it may
    // have only just started). true if the wake-up call has arrived.
    bool wakeOther(int timeoutMs = 3000) const;

    // The name of the local channel, derived from the folder.
    QString channelName() const { return channel_; }

Q_SIGNALS:
    // A second start has knocked: bring the window to the front.
    void activated();

private:
    QString channel_;
    std::unique_ptr<QLockFile> lock_;
    QLocalServer server_;
};

} // namespace styxmtr::app
