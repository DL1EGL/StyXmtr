// Transcription of the receive audio, live and on this computer.
//
// The receive audio is tapped where the recorder gets it (as it goes to the
// speaker, after the receive chain with OM-LSA), brought from 48 to 16 kHz and
// cut at speech pauses (dsp/transcription.h). Each section goes through Whisper
// (dsp/whisper_runtime.h) and arrives as a line with time, frequency and language.
// Spelled callsigns are written as such (dsp/spoken_calls.h). With translate each
// section is also translated into German or English (dsp/translation.h), in the
// same thread right after the recognition. With saveText every line also goes
// into a text file in the recording folder, one file per start.
//
// The models are downloaded on request (app/model_download.h): models tells what
// is missing for the chosen model and translation, download() fetches it into
// the first model folder.
//
// The own transmission is not transcribed unless ownTx is on: while PTT is
// pressed and for kAfterTxS afterwards nothing goes in, so that the echo from the
// satellite stays out as well. With ownTx (requested by the author, 13 Dec 2026)
// that audio is transcribed too and its lines carry "own": on QO-100 the receiver
// hears the own signal back from the satellite; on the direct bands the receive
// audio is silent while transmitting, so nothing comes of it. Either way a
// section that was running is ended where the own transmission starts and ends,
// so own and foreign speech never share a line.
//
// Threads: feed() from the audio thread (plutotrx-audio-feed), the model runs in a
// thread of its own (plutotrx-transcribe), everything else from the event loop.
// The audio thread never waits: if the model falls behind, the oldest audio is
// dropped and counted.
#pragma once

#include <QDateTime>
#include <QFile>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "app/model_download.h"

namespace styxmtr::app {

// The text file of Save text: created at the first line, in the given folder,
// named like a recording (yyyyMMdd_HHmmssUTC_<kHz>kHz.txt). One line per section:
// UTC, frequency in kHz, language, text; a translation in the line below, under
// the text, with its language.
class TranscriptFile {
public:
    // Empty on success, else why not.
    QString write(const QString& folder, const QDateTime& utc, double frequencyHz, const QString& language,
                  const QString& text, const QString& translationLanguage = {}, const QString& translation = {});
    void close();
    bool open() const { return file_ != nullptr; }
    QString path() const { return file_ ? file_->fileName() : QString(); }

private:
    std::unique_ptr<QFile> file_;
};

class Transcriber : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Transcriber kommt aus Radio")

    // running, loading, error, model, language (detected or fixed), rtf, droppedS,
    // available, reason, textFile (name of the file being written, or empty)
    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    // Each line: utc ("HH:mm"), frequencyHz, language, text, callsigns, locators, cut (repeats
    // shortened), translation and translationLanguage (empty when not translated)
    Q_PROPERTY(QVariantList lines READ lines NOTIFY linesChanged)
    // "turbo" or "small"
    Q_PROPERTY(QString model READ model WRITE setModel NOTIFY settingsChanged)
    // "auto" or an ISO code ("de", "en", "fr" ...)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY settingsChanged)
    // Every line also into <recording folder>/yyyyMMdd_HHmmssUTC_<kHz>kHz.txt
    Q_PROPERTY(bool saveText READ saveText WRITE setSaveText NOTIFY settingsChanged)
    // "off", "de" or "en": the language the text is translated into
    Q_PROPERTY(QString translate READ translate WRITE setTranslate NOTIFY settingsChanged)
    // Transcribe the own transmission as well (from the downlink on QO-100).
    Q_PROPERTY(bool ownTx READ ownTx WRITE setOwnTx NOTIFY settingsChanged)
    // folder (where downloads go), model and translate (each: bytes missing, hosts),
    // running, doneBytes, totalBytes, file, error, what ("model" or "translate")
    Q_PROPERTY(QVariantMap models READ models NOTIFY modelsChanged)
    // False on the Raspberry Pi: there the panel shows only a note (decided by
    // the author, 13 Dec 2026, after Small reached RTF 0.8 to 1.2 there and the
    // Pi throttled; Turbo 4.3).
    Q_PROPERTY(bool supported READ supported CONSTANT)

public:
    static constexpr int kFeedRateHz = 48'000;
    static constexpr double kAfterTxS = 1.0;
    static constexpr double kMaxBacklogS = 10.0;
    static constexpr int kMaxLines = 500;

    using FrequencyHz = std::function<double()>;
    using Folder = std::function<QString()>;

    explicit Transcriber(QObject* parent = nullptr);
    ~Transcriber() override;

    void setFrequencySource(FrequencyHz source) { frequency_ = std::move(source); }
    void setFolderSource(Folder source) { folder_ = std::move(source); }
    // Folders searched for the model files, in this order; after them the
    // development folders compiled in (dsp/whisper_runtime.h) unless switched off.
    void setModelFolders(QStringList folders, bool withDevelopment = true) {
        modelFolders_ = std::move(folders);
        withDevelopment_ = withDevelopment;
    }

    // Receive audio (16 bit little endian, 48 kHz) - from the audio thread.
    void feed(const std::string& pcm);
    // PTT of the own station - from the event loop.
    void setTransmitting(bool on);

    QVariantMap state() const;
    QVariantList lines() const { return lines_; }
    QString model() const { return model_; }
    void setModel(const QString& model);
    QString language() const { return language_; }
    void setLanguage(const QString& language);
    bool saveText() const { return saveText_; }
    void setSaveText(bool on);
    QString translate() const { return translate_; }
    void setTranslate(const QString& target);
    bool ownTx() const { return ownTx_; }
    void setOwnTx(bool on);
    // The language column of a line: "DE", own transmission "TX DE".
    static QString languageLabel(const QVariantMap& line);
    bool running() const { return running_; }
    // A recognised section into the list (and the text file); the worker thread
    // delivers through this, tests too. Same keys as in lines.
    void addLine(const QVariantMap& line);

    // File names of the models.
    static QString modelFile(const QString& model);
    static QString detectorFile();
    static QString defaultModel();
    // Whether this machine is fast enough: not on Linux ARM64 (Raspberry Pi).
    static bool supportedHere();
    bool supported() const { return supported_; }
    void setSupported(bool on) { supported_ = on; } // for tests
    // Full path of a model file in the folders, empty if not found.
    QString findModel(const QString& fileName) const;
    // Where the translation models are looked for: opus-mt/ in each model folder,
    // then the development folder.
    QStringList translationFolders() const;
    QVariantMap models() const;
    // The catalog pack for "model" (the chosen speech model) or "translate".
    ModelDownload::Pack packFor(const QString& what) const;

public Q_SLOTS:
    void start();
    void stop();
    void clear();
    // All lines as text into the clipboard: "UTC  kHz  LANG  text" per line.
    void copyToClipboard() const;
    // Fetches what is missing for "model" or "translate" into the first model folder.
    void download(const QString& what);
    void cancelDownload();

Q_SIGNALS:
    void stateChanged();
    void linesChanged();
    void settingsChanged();
    void modelsChanged();
    void downloadFinished(bool ok, const QString& what);

private:
    void work(QString modelPath, QString detectorPath, std::string language, QStringList translationFolders);
    void setFailed(const QString& reason);
    void poll();
    // Model folders as bases for the catalog paths, with the development folders.
    QStringList modelBases() const;

    FrequencyHz frequency_;
    Folder folder_;
    QStringList modelFolders_;
    bool withDevelopment_ = true;
    QString model_ = defaultModel();
    QString language_ = QStringLiteral("auto");
    bool saveText_ = false;
    bool supported_ = supportedHere();
    QString translate_ = QStringLiteral("off");

    std::atomic<bool> running_{false};
    std::atomic<bool> loading_{false};
    std::atomic<bool> transmitting_{false};
    std::atomic<bool> ownTx_{false};
    std::atomic<std::int64_t> txEndMs_{0};     // steady clock, end of the last PTT
    std::atomic<double> frequencyHz_{0.0};
    std::atomic<double> computeS_{0.0};        // sums for the speed
    std::atomic<double> audioS_{0.0};
    std::atomic<double> droppedS_{0.0};

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    struct Chunk {
        std::string pcm;
        bool own = false; // arrived during PTT or within kAfterTxS after it
    };
    std::deque<Chunk> queue_;       // under mutex_
    std::size_t queuedBytes_ = 0;   // under mutex_
    bool stopWanted_ = false;       // under mutex_
    std::string detected_;          // under mutex_: language of the last section
    std::string target_;            // under mutex_: translate into, empty = off
    std::string translationNote_;   // under mutex_: why the last translation failed
    QString error_;                 // event loop
    std::thread worker_;

    QVariantList lines_;
    ModelDownload download_;
    QString downloadWhat_;
    TranscriptFile text_; // open while saveText and running
    QTimer timer_;
};

} // namespace styxmtr::app
