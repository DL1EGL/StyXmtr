// Writes received CW down as text, live and on this computer (dsp/cw_decoder.h).
//
// The receive audio is tapped where the recorder and the transcription get it: the main
// receiver, after the receive chain, whatever the speaker plays. A line is one
// transmission; a pause, another station, a change of frequency or the own transmission
// ends it. The end of a running line may still change (pending).
//
// The own transmission is not read: while PTT is pressed and for kAfterTxS afterwards
// nothing goes in, so that the echo from the satellite stays out as well. Outside the CW
// modes nothing goes in either.
//
// Threads: feed() from the audio thread, the decoder runs in a thread of its own
// (plutotrx-cwread), everything else from the event loop. The audio thread never waits:
// if the decoder falls behind, the oldest audio is dropped and counted.
#pragma once

#include <QAbstractListModel>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "dsp/cw_decoder.h"

namespace styxmtr::app {

// The lines, newest last. A model instead of a list of values: the running line grows
// every second, and the view must not lose its place each time.
class CwLines : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS

public:
    enum Role { Utc = Qt::UserRole + 1, FrequencyHz, Text, Pending, Callsigns };
    struct Line {
        QString utc; // "HH:mm"
        double frequencyHz = 0.0;
        QString text;
        QString pending; // may still change
        QStringList callsigns;
    };
    static constexpr int kMaxLines = 500;

    using QAbstractListModel::QAbstractListModel;
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    const std::vector<Line>& lines() const { return lines_; }
    void add(Line line);
    void replaceLast(Line line);
    void removeLast();
    void clear();

private:
    std::vector<Line> lines_;
};

class CwReader : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("CwReader kommt aus Radio")

    // running, error, cwMode (the receiver is in a CW mode), transmitting (paused for the
    // own transmission), toneHz (0 = no tone found), droppedS
    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    Q_PROPERTY(styxmtr::app::CwLines* lines READ lines CONSTANT)

public:
    static constexpr int kFeedRateHz = 48'000;
    static constexpr double kAfterTxS = 1.0;
    static constexpr double kMaxBacklogS = 10.0;
    // From here on a running line continues in a new one at the next word.
    static constexpr int kLineChars = 300;
    // The decoder follows smaller steps of the dial by itself.
    static constexpr double kNewFrequencyHz = 50.0;

    struct Receiver {
        double frequencyHz = 0.0;
        QString mode;
        double pitchHz = 600.0;
    };
    using Source = std::function<Receiver()>;

    explicit CwReader(QObject* parent = nullptr);
    ~CwReader() override;

    void setSource(Source source);
    // Receive audio (16 bit little endian, 48 kHz) - from the audio thread.
    void feed(const std::string& pcm);
    // PTT of the own station - from the event loop.
    void setTransmitting(bool on);

    QVariantMap state() const;
    CwLines* lines() { return &lines_; }
    bool running() const { return running_; }
    // Audio waiting for the decoder.
    double backlogS() const;

    // What the decoder reported, in its order, then the text that may still change. From
    // the event loop; the thread delivers through this, tests too.
    void apply(const std::vector<dsp::cw::Event>& events, const std::string& pending, double toneHz,
               double frequencyHz);

    static bool isCwMode(const QString& mode);
    // The words of a text that look like callsigns, with /P and the like.
    static QStringList callsignsIn(const QString& text);

public Q_SLOTS:
    void start();
    void stop();
    void clear();
    // All lines as text into the clipboard: "UTC  kHz  text" per line.
    void copyToClipboard() const;

Q_SIGNALS:
    void stateChanged();

private:
    struct Chunk {
        std::string pcm;
        double frequencyHz = 0.0;
        double pitchHz = 600.0;
        bool blocked = false; // own transmission or no CW mode
    };

    void work();
    void read();
    void poll();
    bool ownTransmission() const;
    void put(const QString& text, const QString& pending, double frequencyHz);

    Source source_;
    CwLines lines_;
    bool open_ = false; // the last line is still running

    std::atomic<bool> running_{false};
    std::atomic<bool> cwMode_{false};
    std::atomic<bool> transmitting_{false};
    std::atomic<std::int64_t> txEndMs_{0}; // steady clock, end of the last PTT
    std::atomic<double> frequencyHz_{0.0};
    std::atomic<double> pitchHz_{600.0};
    std::atomic<double> droppedS_{0.0};

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Chunk> queue_;     // under mutex_
    std::size_t queuedBytes_ = 0; // under mutex_
    bool stopWanted_ = false;     // under mutex_
    QString error_;               // event loop
    double toneHz_ = 0.0;         // event loop
    QVariantMap shown_;           // event loop: the state last announced by poll()
    std::thread worker_;
    QTimer timer_;
};

} // namespace styxmtr::app
