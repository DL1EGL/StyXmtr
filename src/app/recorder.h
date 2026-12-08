// Recording: record the received audio and transmit a recording.
//
// * Record captures the receive audio as it goes to the speaker (48 kHz,
//   mono, before AF Mute). The file name is date and time in UTC and the
//   frequency in kHz. It is stored as it arrived, as WAV or MP3: without boost,
//   the signal as it is received.
// * While transmitting, the own microphone is added, as it goes out: after
//   Mic NR, equalizer, gain and Mic Mute, likewise voice keyer and Play. It is
//   brought from 16 to 48 kHz and added 1:1 to the receive audio. The two audio
//   streams have their own clocks: the microphone runs through a small reserve
//   and is picked up in step with receive. Data modes (USB-D/LSB-D) stay out.
// * Play transmits the last recording or the file chosen with File (WAV, MP3)
//   the same way as the voice keyer: in step with the microphone in its place,
//   with PTT. A second click, PTT or VOX abort.
//
// Threads: feed() from the audio thread (plutotrx-audio-feed), step() from the
// microphone thread, everything else from the event loop. Writing happens in a
// thread of its own, so that receive never waits for the disk.
#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "app/audio_file.h"
#include "app/voice_keyer.h"
#include "dsp/resample.h"

namespace styxmtr::app {

class Recorder : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Recorder kommt aus Radio")

    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY settingsChanged)
    // "wav" or "mp3"
    Q_PROPERTY(QString format READ format WRITE setFormat NOTIFY settingsChanged)
    Q_PROPERTY(bool mp3Available READ mp3Available CONSTANT)
    Q_PROPERTY(QUrl folderUrl READ folderUrl NOTIFY settingsChanged)

public:
    static constexpr int kRecordRateHz = 48'000; // like the receive audio
    static constexpr int kPlayRateHz = 16'000;   // like the microphone (AudioIn)
    static constexpr double kTailS = VoiceKeyer::kTailS;

    using FrequencyHz = std::function<double()>;
    // Empty = may transmit, otherwise the reason.
    using PlayCheck = std::function<std::string()>;

    explicit Recorder(QObject* parent = nullptr);
    ~Recorder() override;

    void setFrequencySource(FrequencyHz source) { frequency_ = std::move(source); }
    void setPlayCheck(PlayCheck check) { playCheck_ = std::move(check); }

    // Receive audio (16 bit little endian, 48 kHz) - from the audio thread.
    void feed(const std::string& pcm);
    // Transmitted microphone audio (16 kHz, -1..1) - from the microphone thread,
    // only while transmitting. Without a running recording it has no effect.
    void feedMic(const std::vector<float>& audio);
    // Reserve of the microphone before it joins receive, and the limit above which
    // too much reserve (receive stalled) is discarded - in samples at 48 kHz.
    static constexpr std::size_t kMicPrefill = kRecordRateHz / 1000 * 80;  // 80 ms
    static constexpr std::size_t kMicMaxBacklog = kRecordRateHz / 2;       // 0.5 s
    // In step with the microphone: `count` samples of the file instead of the
    // microphone, or nothing if not transmitting. `ptt` as with the voice keyer.
    std::optional<std::vector<std::int16_t>> step(std::size_t count, VoiceKeyer::Ptt& ptt);
    bool playing() const;
    bool recordingNow() const { return recording_; }
    // Own keying aborts without touching the PTT.
    void cancelPlayback();
    // On its own clock (250 ms), also without a device: times and finished recordings.
    void poll();

    QVariantMap state() const;
    QString folder() const;
    void setFolder(const QString& path);
    QUrl folderUrl() const;
    QString format() const;
    void setFormat(const QString& format);
    bool mp3Available() const { return mp3Available_; }

    // The file name without extension: date and time in UTC, frequency in kHz.
    static QString baseName(const QDateTime& utc, double frequencyHz);

public Q_SLOTS:
    void toggleRecord();
    void play();
    void choose(const QUrl& file);
    void setFolderUrl(const QUrl& folder);

Q_SIGNALS:
    void stateChanged();
    void settingsChanged();

private:
    void writerLoop(std::filesystem::path raw, std::filesystem::path target, bool mp3);
    void setNote(const QString& text);

    FrequencyHz frequency_;
    PlayCheck playCheck_;
    const bool mp3Available_;

    // Recording
    mutable std::mutex recMutex_;
    std::condition_variable recWake_;
    std::deque<std::string> queue_; // under recMutex_
    std::vector<float> micQueue_;   // under recMutex_: microphone at 48 kHz
    std::mutex micMutex_;           // microphone thread: the resampler
    dsp::FractionalResampler micUp_{double(kPlayRateHz), double(kRecordRateHz)};
    std::atomic<bool> recording_{false};
    bool saving_ = false;           // under recMutex_
    std::thread writer_;
    std::chrono::steady_clock::time_point recStart_;
    QString recTarget_;             // event loop
    QString finished_;              // under recMutex_: stored completely, not yet reported
    QString failed_;                // under recMutex_
    std::atomic<std::int64_t> recValues_{0};

    // Playback (under playMutex_)
    mutable std::mutex playMutex_;
    std::unique_ptr<audiofile::Reader> reader_;
    bool playingNow_ = false;
    bool startPending_ = false;
    bool stopPending_ = false;
    bool ended_ = false; // played to the end, poll reports it
    std::uint64_t played_ = 0;
    std::uint64_t length_ = 0;
    std::size_t tailLeft_ = 0;

    QString selected_; // the file for Play
    QTimer timer_;
    QString note_;
};

} // namespace styxmtr::app
