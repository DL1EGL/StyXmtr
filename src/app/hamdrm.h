// Digital SSTV (HAMDRM) in the program: receives pictures from the receive audio
// and keeps the list of pictures to send.
//
// The receive audio is tapped where the recorder and the transcription get it. The
// demodulator (dsp/hamdrm.h) runs in a thread of its own; while a file arrives it
// delivers which segments are there and, where the file allows it, the picture so
// far. A complete picture goes into the folder HAMDRM below the recordings. Its
// name is made here from time, frequency and callsign; the name from the air is
// only shown. What is no picture is not kept.
//
// While PTT is pressed and for kAfterTxS afterwards nothing goes in, so that the own
// picture coming back from the satellite does not end up among the received ones.
//
// Threads: feed() from the audio thread, everything else from the event loop. The
// audio thread never waits: if the receiver falls behind, the oldest audio is
// dropped and counted. Pictures are decoded in the receiver's thread or in pool_,
// never in the event loop: a damaged one can take seconds.
#pragma once

#include <QDateTime>
#include <QImage>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QUrl>
#include <QVariantList>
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

#include "app/sstv_image.h"
#include "dsp/hamdrm.h"

namespace styxmtr::app {

class HamDrm : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("HamDrm kommt aus Radio")

    // running, signal ("searching", "receiving", "ended"), mode, bandwidthKhz, qam,
    // highProtection, snrDb, offsetHz, name, callsign, received, total (0 = not known
    // yet), done, segments (one character per segment, "1" = received), droppedS,
    // rejected (name of the last file that was no picture), error (saving failed)
    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    // Received pictures, newest first: path, name, utc (QDateTime), callsign
    Q_PROPERTY(QVariantList received READ received NOTIFY receivedChanged)
    // The picture shown: the one arriving, the last one or the one chosen in the list
    Q_PROPERTY(QImage picture READ picture NOTIFY pictureChanged)
    // path (empty while it arrives), partial, error ("", "unsupported", "tooLarge",
    // "damaged"), loading, empty (nothing to show)
    Q_PROPERTY(QVariantMap pictureInfo READ pictureInfo NOTIFY pictureChanged)
    // "A", "B" or "E", for transmitting; the receiver recognises the mode itself
    Q_PROPERTY(QString txMode READ txMode WRITE setTxMode NOTIFY sendSettingsChanged)
    // Pictures to send: path, name, checked
    Q_PROPERTY(QVariantList sendFiles READ sendFiles NOTIFY sendFilesChanged)
    Q_PROPERTY(bool repeat READ repeat WRITE setRepeat NOTIFY sendSettingsChanged)
    Q_PROPERTY(int repeatMinutes READ repeatMinutes WRITE setRepeatMinutes NOTIFY sendSettingsChanged)

public:
    static constexpr int kFeedRateHz = 48'000;
    static constexpr double kAfterTxS = 1.0;
    static constexpr double kMaxBacklogS = 10.0;
    static constexpr int kMaxListed = 200;
    static constexpr int kMaxSendFiles = 100;
    static constexpr qint64 kMaxFileBytes = 8'000'000;

    explicit HamDrm(QObject* parent = nullptr);
    ~HamDrm() override;

    void setFrequencySource(std::function<double()> source) { frequency_ = std::move(source); }
    // The folder of the recordings; the pictures go into HAMDRM below it.
    void setFolderSource(std::function<QString()> source);

    // Receive audio (16 bit little endian, 48 kHz) - from the audio thread.
    void feed(const std::string& pcm);
    // PTT of the own station - from the event loop.
    void setTransmitting(bool on);

    QVariantMap state() const { return state_; }
    QVariantList received() const { return received_; }
    QImage picture() const { return picture_; }
    QVariantMap pictureInfo() const { return pictureInfo_; }
    QString txMode() const { return txMode_; }
    void setTxMode(const QString& mode);
    QVariantList sendFiles() const { return sendFiles_; }
    bool repeat() const { return repeat_; }
    void setRepeat(bool on);
    int repeatMinutes() const { return repeatMinutes_; }
    void setRepeatMinutes(int minutes);
    bool running() const { return running_; }
    QString pictureFolder() const;

    // Name of a received file: time in UTC, frequency, callsign; the extension follows
    // the content. Empty if it is no picture.
    static QString fileName(const QDateTime& utc, double frequencyHz, const QString& callsign,
                            sstvimage::Format format);

public Q_SLOTS:
    void start();
    void stop();
    // Reads the folder again.
    void refresh();
    // Shows a picture from the list of received ones.
    void show(const QString& path);
    void openFolder() const;
    void addSendFiles(const QList<QUrl>& files);
    void setSendChecked(int index, bool on);
    void removeSendFile(int index);

Q_SIGNALS:
    void stateChanged();
    void receivedChanged();
    void pictureChanged();
    void sendFilesChanged();
    void sendSettingsChanged();

private:
    // What the receiver's thread hands to the event loop.
    struct Report {
        dsp::hamdrm::Status status;
        std::vector<std::uint8_t> segments;
        QImage start; // the picture so far, null if there is nothing new
        bool newFile = false;
    };

    void work();
    void take(const Report& report);
    void takeFile(const dsp::hamdrm::File& file, const sstvimage::Picture& picture);
    void setPicture(const QImage& image, const QVariantMap& info);
    void saveSendList() const;

    std::function<double()> frequency_;
    std::function<QString()> folder_;

    std::atomic<bool> running_{false};
    std::atomic<bool> transmitting_{false};
    std::atomic<std::int64_t> txEndMs_{0}; // steady clock, end of the last PTT
    std::atomic<double> droppedS_{0.0};

    std::mutex mutex_;
    std::condition_variable wake_;
    struct Chunk {
        std::string pcm;
        bool own = false; // arrived during PTT or within kAfterTxS after it
    };
    std::deque<Chunk> queue_;     // under mutex_
    std::size_t queuedBytes_ = 0; // under mutex_
    bool stopWanted_ = false;     // under mutex_
    std::thread worker_;

    QVariantMap state_;
    QVariantList received_;
    QImage picture_;
    QVariantMap pictureInfo_;
    int showing_ = 0; // counts the requests to show(), so that a late one is dropped
    QString txMode_ = QStringLiteral("A");
    QVariantList sendFiles_;
    bool repeat_ = false;
    int repeatMinutes_ = 5;
    QThreadPool pool_;
};

} // namespace styxmtr::app
