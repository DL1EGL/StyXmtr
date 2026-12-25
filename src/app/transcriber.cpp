#include "app/transcriber.h"

#include <QDateTime>
#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QMetaObject>
#include <QStringList>

#include <cstring>
#include <exception>
#include <memory>

#include "app/recorder.h"
#include "base/log.h"
#include "base/threads.h"
#include "dsp/resample.h"
#include "dsp/transcription.h"
#include "dsp/translation.h"
#include "dsp/whisper_runtime.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "styxmtr.transcription";

std::int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

} // namespace

QString TranscriptFile::write(const QString& folder, const QDateTime& utc, double frequencyHz, const QString& language,
                              const QString& text, const QString& translationLanguage, const QString& translation) {
    if (!file_) {
        if (folder.isEmpty() || !QDir().mkpath(folder)) {
            return QStringLiteral("Ordner für die Textdatei nicht anzulegen: %1").arg(folder);
        }
        auto file = std::make_unique<QFile>(
            QDir(folder).filePath(Recorder::baseName(utc, frequencyHz) + QStringLiteral(".txt")));
        if (!file->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            return QStringLiteral("Textdatei nicht zu schreiben: %1").arg(file->fileName());
        }
        file_ = std::move(file);
        log::info(kLog, "Text in " + file_->fileName().toStdString());
    }
    const QString head = QStringLiteral("%1  %2 kHz  %3  ")
                             .arg(utc.toUTC().toString(QStringLiteral("HH:mm:ss")))
                             .arg(frequencyHz / 1000.0, 0, 'f', 2)
                             .arg(language.toUpper());
    QString row = head + text + QLatin1Char('\n');
    if (!translation.isEmpty()) {
        // Under the text, with the language where the language of the text stands.
        const QString lead = head.left(head.size() - language.size() - 2);
        row += QString(lead.size(), QLatin1Char(' ')) + translationLanguage.toUpper() + QStringLiteral("  ") +
               translation + QLatin1Char('\n');
    }
    file_->write(row.toUtf8());
    file_->flush(); // a crash must not cost what was written
    return {};
}

void TranscriptFile::close() {
    if (file_) {
        file_->close();
        file_.reset();
    }
}

Transcriber::Transcriber(QObject* parent) : QObject(parent) {
    connect(&download_, &ModelDownload::progress, this, &Transcriber::modelsChanged);
    connect(&download_, &ModelDownload::finished, this, [this](bool ok) {
        Q_EMIT modelsChanged();
        Q_EMIT downloadFinished(ok, downloadWhat_);
    });
    connect(this, &Transcriber::settingsChanged, this, &Transcriber::modelsChanged);
    timer_.setInterval(250);
    connect(&timer_, &QTimer::timeout, this, &Transcriber::poll);
    timer_.start();
}

Transcriber::~Transcriber() {
    stop();
}

QString Transcriber::modelFile(const QString& model) {
    return model == QLatin1String("small") ? QStringLiteral("ggml-small-q5_1.bin")
                                           : QStringLiteral("ggml-large-v3-turbo-q5_0.bin");
}

QString Transcriber::detectorFile() {
    return QStringLiteral("ggml-silero-v6.2.0.bin");
}

QString Transcriber::defaultModel() {
    return QStringLiteral("turbo");
}

bool Transcriber::supportedHere() {
#if defined(__linux__) && defined(__aarch64__)
    return false;
#else
    return true;
#endif
}

QString Transcriber::findModel(const QString& fileName) const {
    QStringList folders = modelFolders_;
    if (withDevelopment_) {
        for (const std::string& dir : dsp::whisper::developmentModelDirs()) {
            folders << QString::fromStdString(dir);
        }
    }
    for (const QString& folder : folders) {
        const QFileInfo file(QDir(folder).filePath(fileName));
        if (file.isFile()) {
            return file.absoluteFilePath();
        }
    }
    return {};
}

void Transcriber::setModel(const QString& model) {
    const QString wanted = model == QLatin1String("small") ? QStringLiteral("small") : QStringLiteral("turbo");
    if (wanted == model_) {
        return;
    }
    model_ = wanted;
    Q_EMIT settingsChanged();
    if (running_) { // a different model needs a new start
        stop();
        start();
    }
}

void Transcriber::setLanguage(const QString& language) {
    const QString wanted = language.isEmpty() ? QStringLiteral("auto") : language;
    if (wanted == language_) {
        return;
    }
    language_ = wanted;
    Q_EMIT settingsChanged();
    if (running_) {
        stop();
        start();
    }
}

QStringList Transcriber::modelBases() const {
    QStringList bases = modelFolders_;
    if (withDevelopment_) {
        for (const std::string& dir : dsp::whisper::developmentModelDirs()) {
            bases << QString::fromStdString(dir);
        }
        for (const std::string& dir : dsp::translation::developmentModelDirs()) {
            bases << QFileInfo(QString::fromStdString(dir)).absolutePath(); // the catalog says opus-mt/<pair>
        }
    }
    return bases;
}

ModelDownload::Pack Transcriber::packFor(const QString& what) const {
    if (what == QLatin1String("translate")) {
        return translate_ == QLatin1String("off") ? ModelDownload::Pack{}
                                                  : ModelDownload::pack(QStringLiteral("translate-") + translate_);
    }
    return ModelDownload::pack(model_);
}

QVariantMap Transcriber::models() const {
    QVariantMap out;
    out[QStringLiteral("folder")] = modelFolders_.isEmpty() ? QString()
                                                            : QDir::toNativeSeparators(modelFolders_.first());
    const QStringList bases = modelBases();
    for (const QString& what : {QStringLiteral("model"), QStringLiteral("translate")}) {
        const QList<ModelDownload::File> missing = ModelDownload::missing(packFor(what), bases);
        out[what] = QVariantMap{{QStringLiteral("bytes"), double(ModelDownload::bytes(missing))},
                                {QStringLiteral("hosts"), ModelDownload::hosts(missing)}};
    }
    out[QStringLiteral("running")] = download_.running();
    out[QStringLiteral("doneBytes")] = double(download_.doneBytes());
    out[QStringLiteral("totalBytes")] = double(download_.totalBytes());
    out[QStringLiteral("file")] = QFileInfo(download_.currentFile()).fileName();
    out[QStringLiteral("error")] = download_.error();
    out[QStringLiteral("what")] = downloadWhat_;
    return out;
}

void Transcriber::download(const QString& what) {
    if (download_.running() || modelFolders_.isEmpty()) {
        return;
    }
    const QList<ModelDownload::File> missing = ModelDownload::missing(packFor(what), modelBases());
    if (missing.isEmpty()) {
        Q_EMIT downloadFinished(true, what);
        return;
    }
    downloadWhat_ = what;
    download_.start(modelFolders_.first(), missing);
}

void Transcriber::cancelDownload() {
    download_.cancel();
}

void Transcriber::setTranslate(const QString& target) {
    const QString wanted = target == QLatin1String("de") || target == QLatin1String("en") ? target
                                                                                          : QStringLiteral("off");
    if (wanted == translate_) {
        return;
    }
    translate_ = wanted;
    {
        std::lock_guard lock(mutex_); // the worker takes it from the next section on
        target_ = wanted == QLatin1String("off") ? std::string() : wanted.toStdString();
        translationNote_.clear();
    }
    Q_EMIT settingsChanged();
    Q_EMIT stateChanged();
}

QStringList Transcriber::translationFolders() const {
    QStringList folders;
    for (const QString& folder : modelFolders_) {
        folders << QDir(folder).filePath(QStringLiteral("opus-mt"));
    }
    if (withDevelopment_) {
        for (const std::string& dir : dsp::translation::developmentModelDirs()) {
            folders << QString::fromStdString(dir);
        }
    }
    return folders;
}

void Transcriber::setOwnTx(bool on) {
    if (on == ownTx_) {
        return;
    }
    ownTx_ = on; // the worker takes it with the next block
    Q_EMIT settingsChanged();
}

QString Transcriber::languageLabel(const QVariantMap& line) {
    const QString code = line.value(QStringLiteral("language")).toString().toUpper();
    return line.value(QStringLiteral("own")).toBool() ? QStringLiteral("TX ") + code : code;
}

void Transcriber::setSaveText(bool on) {
    if (on == saveText_) {
        return;
    }
    saveText_ = on;
    if (!on) {
        text_.close();
    }
    Q_EMIT settingsChanged();
    Q_EMIT stateChanged();
}

void Transcriber::feed(const std::string& pcm) {
    if (!running_ || pcm.empty()) {
        return;
    }
    {
        std::lock_guard lock(mutex_);
        // Tagged on arrival, not when the worker gets to it: it may lag behind.
        const bool own = transmitting_ || nowMs() - txEndMs_ < std::int64_t(kAfterTxS * 1000);
        queue_.push_back({pcm, own});
        queuedBytes_ += pcm.size();
        const auto limit = std::size_t(kMaxBacklogS * kFeedRateHz * 2);
        while (queuedBytes_ > limit && queue_.size() > 1) {
            queuedBytes_ -= queue_.front().pcm.size();
            droppedS_ = droppedS_ + double(queue_.front().pcm.size()) / 2.0 / kFeedRateHz;
            queue_.pop_front();
        }
    }
    wake_.notify_one();
}

void Transcriber::setTransmitting(bool on) {
    if (!on && transmitting_) {
        txEndMs_ = nowMs();
    }
    transmitting_ = on;
}

void Transcriber::start() {
    if (running_) {
        return;
    }
    error_.clear();
    if (!supported_) {
        return; // the panel offers nothing to start it with
    }
    if (!dsp::whisper::available()) {
        setFailed(QString::fromStdString(dsp::whisper::unavailableReason()));
        return;
    }
    const QString modelPath = findModel(modelFile(model_));
    const QString detectorPath = findModel(detectorFile());
    if (modelPath.isEmpty() || detectorPath.isEmpty()) {
        setFailed(
            QStringLiteral("Modell nicht gefunden: %1").arg(modelPath.isEmpty() ? modelFile(model_) : detectorFile()));
        return;
    }
    {
        std::lock_guard lock(mutex_);
        queue_.clear();
        queuedBytes_ = 0;
        stopWanted_ = false;
        detected_.clear();
        translationNote_.clear();
    }
    computeS_ = 0.0;
    audioS_ = 0.0;
    droppedS_ = 0.0;
    if (frequency_) {
        frequencyHz_ = frequency_();
    }
    running_ = true;
    loading_ = true;
    worker_ = std::thread(&Transcriber::work, this, modelPath, detectorPath, language_.toStdString(),
                          translationFolders());
    Q_EMIT stateChanged();
}

void Transcriber::stop() {
    {
        std::lock_guard lock(mutex_);
        stopWanted_ = true;
    }
    wake_.notify_one();
    if (worker_.joinable()) {
        worker_.join();
    }
    const bool was = running_.exchange(false);
    loading_ = false;
    text_.close();
    if (was) {
        Q_EMIT stateChanged();
    }
}

void Transcriber::clear() {
    lines_.clear();
    Q_EMIT linesChanged();
}

void Transcriber::copyToClipboard() const {
    QString all;
    for (const QVariant& v : lines_) {
        const QVariantMap line = v.toMap();
        all += QStringLiteral("%1  %2 kHz  %3  %4\n")
                   .arg(line.value(QStringLiteral("utc")).toString(),
                        QLocale().toString(line.value(QStringLiteral("frequencyHz")).toDouble() / 1000.0, 'f', 1),
                        languageLabel(line), line.value(QStringLiteral("text")).toString());
        const QString translation = line.value(QStringLiteral("translation")).toString();
        if (!translation.isEmpty()) {
            all += QStringLiteral("    %1  %2\n")
                       .arg(line.value(QStringLiteral("translationLanguage")).toString().toUpper(), translation);
        }
    }
    QGuiApplication::clipboard()->setText(all);
}

void Transcriber::setFailed(const QString& reason) {
    error_ = reason;
    log::warning(kLog, reason.toStdString());
    Q_EMIT stateChanged();
}

void Transcriber::poll() {
    if (frequency_) {
        frequencyHz_ = frequency_();
    }
    if (running_) {
        Q_EMIT stateChanged(); // speed and dropped audio move along
    }
}

QVariantMap Transcriber::state() const {
    QVariantMap out;
    out[QStringLiteral("running")] = bool(running_);
    out[QStringLiteral("loading")] = bool(loading_);
    out[QStringLiteral("error")] = error_;
    out[QStringLiteral("model")] = model_;
    {
        std::lock_guard lock(mutex_);
        out[QStringLiteral("language")] = language_ == QLatin1String("auto") ? QString::fromStdString(detected_)
                                                                             : language_;
        out[QStringLiteral("translationNote")] = QString::fromStdString(translationNote_);
    }
    const double audio = audioS_;
    out[QStringLiteral("rtf")] = audio > 0.0 ? double(computeS_) / audio : 0.0;
    out[QStringLiteral("droppedS")] = double(droppedS_);
    out[QStringLiteral("available")] = dsp::whisper::available();
    out[QStringLiteral("reason")] = QString::fromStdString(dsp::whisper::unavailableReason());
    out[QStringLiteral("textFile")] = QFileInfo(text_.path()).fileName();
    return out;
}

void Transcriber::addLine(const QVariantMap& line) {
    lines_.append(line);
    while (lines_.size() > kMaxLines) {
        lines_.removeFirst();
    }
    if (saveText_) {
        const QString why = text_.write(folder_ ? folder_() : QString(), QDateTime::currentDateTimeUtc(),
                                        line.value(QStringLiteral("frequencyHz")).toDouble(), languageLabel(line),
                                        line.value(QStringLiteral("text")).toString(),
                                        line.value(QStringLiteral("translationLanguage")).toString(),
                                        line.value(QStringLiteral("translation")).toString());
        if (!why.isEmpty()) {
            setSaveText(false);
            setFailed(why);
        }
    }
    Q_EMIT linesChanged();
    Q_EMIT stateChanged();
}

void Transcriber::work(QString modelPath, QString detectorPath, std::string language, QStringList translationFolders) {
    threads::nameCurrentThread("plutotrx-transcribe");
    std::unique_ptr<dsp::whisper::WhisperEngine> engine;
    std::unique_ptr<dsp::whisper::SileroDetector> detector;
    try {
        dsp::whisper::EngineOptions options;
        options.modelPath = modelPath.toStdString();
        engine = std::make_unique<dsp::whisper::WhisperEngine>(options);
        detector = std::make_unique<dsp::whisper::SileroDetector>(detectorPath.toStdString());
    } catch (const std::exception& failure) {
        const QString reason = QString::fromStdString(failure.what());
        QMetaObject::invokeMethod(
            this,
            [this, reason] {
                stop();
                setFailed(reason);
            },
            Qt::QueuedConnection);
        return;
    }
    loading_ = false;
    log::info(kLog, "Transkription läuft mit " + modelPath.toStdString());

    // The translation models load when a pair is first needed and stay.
    std::vector<std::string> folders;
    for (const QString& folder : translationFolders) {
        folders.push_back(folder.toStdString());
    }
    const int translationThreads = dsp::whisper::defaultThreads();
    dsp::translation::Translator translator(folders, translationThreads);

    bool ownSection = false; // the section being collected is the own transmission
    auto sink = [this, &translator, translationThreads, &ownSection](const dsp::transcription::Section& section) {
        std::string target;
        {
            std::lock_guard lock(mutex_);
            detected_ = section.language;
            target = target_;
        }
        QString translation;
        double translateS = 0.0;
        if (!target.empty() && !section.language.empty() && section.language != target) {
            const auto t0 = std::chrono::steady_clock::now();
            std::string why;
            // NFKC as the tokenizer of the models expects it ("½", full-width letters).
            const std::string source =
                QString::fromStdString(section.text).normalized(QString::NormalizationForm_KC).toStdString();
            {
                // Only when computing alone, as in WhisperEngine::transcribe.
                const threads::BackgroundScope background(translationThreads == 1);
                translation = QString::fromStdString(translator.translate(source, section.language, target, &why));
            }
            translateS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::lock_guard lock(mutex_);
            translationNote_ = why;
        }
        // The speed counts the translation in: it runs in the same thread.
        computeS_ = computeS_ + section.computeS + translateS;
        audioS_ = audioS_ + section.lengthS;
        QVariantMap line;
        line[QStringLiteral("utc")] = QDateTime::currentDateTimeUtc().toString(QStringLiteral("HH:mm"));
        line[QStringLiteral("frequencyHz")] = section.frequencyHz;
        line[QStringLiteral("language")] = QString::fromStdString(section.language);
        line[QStringLiteral("text")] = QString::fromStdString(section.text);
        line[QStringLiteral("cut")] = section.repeatsCut;
        line[QStringLiteral("own")] = ownSection;
        QStringList calls;
        for (const std::string& call : section.callsigns) {
            calls << QString::fromStdString(call);
        }
        line[QStringLiteral("callsigns")] = calls;
        QStringList locators;
        for (const std::string& locator : section.locators) {
            locators << QString::fromStdString(locator);
        }
        line[QStringLiteral("locators")] = locators;
        line[QStringLiteral("translation")] = translation;
        line[QStringLiteral("translationLanguage")] = translation.isEmpty() ? QString()
                                                                            : QString::fromStdString(target);
        QMetaObject::invokeMethod(
            this,
            [this, line] {
                if (running_) { // not what arrives after the stop
                    addLine(line);
                }
            },
            Qt::QueuedConnection);
    };
    dsp::transcription::Pipeline pipeline(*detector, *engine, sink);
    pipeline.setLanguage(language);
    pipeline.setFrequency(frequencyHz_);
    dsp::Decimator down(double(kFeedRateHz), double(dsp::transcription::kRateHz), 7'000.0);
    bool blocked = false;

    for (;;) {
        std::string pcm;
        bool own = false;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, [this] { return stopWanted_ || !queue_.empty(); });
            if (stopWanted_) {
                break;
            }
            pcm = std::move(queue_.front().pcm);
            own = queue_.front().own;
            queue_.pop_front();
            queuedBytes_ -= pcm.size();
        }
        // The own transmission and its echo from the satellite stay out, unless
        // ownTx is on. Where it starts or ends, the running section ends, so own
        // and foreign speech never share a line.
        if (own && !ownTx_) {
            if (!blocked) {
                pipeline.interrupt();
                down.reset();
                blocked = true;
            }
            continue;
        }
        if (blocked || own != ownSection) {
            pipeline.interrupt(); // the section so far still counts as the old kind
            down.reset();
            ownSection = own;
        }
        blocked = false;
        pipeline.setFrequency(frequencyHz_);
        const std::size_t n = pcm.size() / 2;
        dsp::CVec in(n);
        for (std::size_t i = 0; i < n; ++i) {
            std::int16_t v = 0;
            std::memcpy(&v, pcm.data() + 2 * i, 2);
            in[i] = dsp::cf(float(v) / 32768.0f, 0.0f);
        }
        const dsp::CVec out = down(in);
        dsp::FVec audio(out.size());
        for (std::size_t i = 0; i < out.size(); ++i) {
            audio[i] = out[i].real();
        }
        pipeline.push(audio.data(), audio.size());
    }
}

} // namespace styxmtr::app
