// One connection, one rig. Port of Session in pluto_service.py (the Python
// service in the AdalmPluto project).
//
// Lives in its own QThread. There it reads messages, writes replies and events
// and watches the wire protocol connection. Requests that query the rig run in
// a pool of 8 threads: `read_rx` waits up to 100 ms for audio, and a PTT must
// still get through.
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTcpSocket>
#include <QThreadPool>
#include <QTimer>

#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "core/send_clock.h"
#include "rig/hub.h"
#include "rig/rig.h"
#include "wire/codec.h"

namespace styxmtr::service {

struct SessionOptions {
    bool net = false;
    // Silence until the PTT emergency off; 0 = no watchdog (own process).
    double watchdogS = 0.0;
    // Silence until the connection ends; 0 = never (own process).
    double linkTimeoutS = 0.0;
    // Maximum unacknowledged sweeps; < 0 = without acknowledgement (own process).
    int sweepCredits = -1;
    // Where the MM beacon files are.
    std::string filesDir;
    // Every uri as a fake (--fake).
    bool forceFake = false;
    // The application's rig, shared. Then `create` builds no rig of its own,
    // but attaches a view to it (rig/hub.h).
    std::shared_ptr<rig::RigHub> hub;
};

// Constants as in pluto_service.py.
inline constexpr int kWorkers = 8;
inline constexpr std::size_t kSweepBacklog = 3;
inline constexpr std::int64_t kMaxFileBytes = 8'000'000;
inline constexpr std::int64_t kFileChunkBytes = 32 * 1024;
// This much may be on its way out before a sweep waits; the counterpart of
// Python's blocking sendall.
inline constexpr qint64 kSweepWriteLimit = 256 * 1024;

class Session : public QObject {
    Q_OBJECT

public:
    // `socket` belongs to the session from now on (and is moved to its thread).
    // `pending`: what was already in the buffer after the login.
    Session(QTcpSocket* socket, std::string pending, SessionOptions options, std::string peer);
    ~Session() override;

    // Creates the thread and starts running. `finished` comes when everything is closed.
    void start();
    // From any thread: cut the connection; the session ends and cleans up.
    void drop();
    bool isFinished() const { return finished_.load(); }
    const std::string& peer() const { return peer_; }

Q_SIGNALS:
    void finished();

private:
    void begin();
    void onReadyRead();
    void handle(wire::Message message);
    void serve(wire::Message message);
    wire::Value dispatch(const wire::Message& message);
    wire::Value member(const wire::Value& header, bool wantMethod);
    void writeQuietly(const wire::Message& message);
    void keyQuietly(const wire::Message& message);
    void quietFailure(const std::string& kind, const std::string& text);

    // Outgoing: from any thread, never blocks.
    void post(wire::Value header, wire::Value value, bool withValue);
    void onSweep(wire::Value sweep);
    void wakeWriter();
    void flush();
    void acknowledged();

    void watch();
    void releasePtt(const std::string& why);
    void closeRig();
    void finish();

    wire::Value create(const wire::Value& header);
    wire::Value calibrate(const wire::Value& header);
    wire::Value names();
    wire::Value audioOpen(const wire::Value& header);
    wire::Value audio(const wire::Message& message);
    wire::Value listFiles();
    wire::Value readFile(const wire::Value& header);

    std::shared_ptr<rig::Rig> currentRig();
    std::shared_ptr<rig::Rig> needRig(); // throws RuntimeError without a rig

    QThread* thread_ = nullptr;
    QTcpSocket* socket_ = nullptr;
    QTimer* watchTimer_ = nullptr;
    QThreadPool pool_;
    wire::FrameReader reader_;
    std::string pending_;
    const SessionOptions options_;
    const std::string peer_;
    int logSink_ = 0;

    std::mutex mutex_;
    std::deque<std::pair<wire::Value, wire::Value>> out_; // header, value
    std::deque<bool> outHasValue_;
    std::deque<wire::Value> sweeps_;
    int sweepsInFlight_ = 0;
    bool writerWoken_ = false;
    std::shared_ptr<rig::Rig> rig_;
    bool calibrating_ = false; // the device belongs to the measurement, no rig meanwhile
    std::map<std::int64_t, std::shared_ptr<rig::Audio>> audios_;
    std::int64_t nextAudio_ = 1;
    std::map<std::string, bool> quietErrors_;
    core::SendClock cwClock_; // the peer's clock for cw_key, only in the session thread

    QElapsedTimer lastHeard_;
    bool releasedInSilence_ = false;
    QElapsedTimer stalledSince_;
    bool closing_ = false; // after shutdown: still write out, then close
    std::atomic<bool> finished_{false};
};

} // namespace styxmtr::service
