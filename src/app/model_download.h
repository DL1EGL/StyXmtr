// The models of the transcription, downloaded on request.
//
// The models do not come with the installer (KONZEPT_StyXmtr_Transkription.md,
// decision 7): the panel asks once, names size, source and folder, and only then
// StyXmtr fetches them. This is the only moment the transcription goes onto the
// internet. The catalog (:/models/catalog.json, tools/make_model_catalog.py)
// lists every file with address, size and SHA-256: Whisper and Silero from the
// Hugging Face repositories of whisper.cpp, pinned to a revision, the Opus-MT
// models from the release models-1 of StyXmtr on GitHub.
//
// A file goes into <name>.part and becomes <name> only when size and checksum
// are right; an aborted or broken download leaves nothing that looks complete.
#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QFile>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <memory>

class QNetworkAccessManager;
class QNetworkReply;

namespace styxmtr::app {

class ModelDownload : public QObject {
    Q_OBJECT

public:
    struct File {
        QString path; // relative to the model folder, "/" separated
        QUrl url;
        qint64 size = 0;
        QByteArray sha256; // hex
    };
    struct Pack {
        QString id; // "turbo", "small", "translate-de", "translate-en"
        QList<File> files;
    };

    explicit ModelDownload(QObject* parent = nullptr);
    ~ModelDownload() override;

    // The catalog built into the program; a pack that is not there is empty.
    static QList<Pack> catalog();
    static Pack pack(const QString& id);
    // The files of the pack that are in none of the folders (with their size).
    static QList<File> missing(const Pack& pack, const QStringList& folders);
    static qint64 bytes(const QList<File>& files);
    // "huggingface.co, github.com"
    static QString hosts(const QList<File>& files);

    // One after the other into folder. Only one download at a time.
    void start(const QString& folder, const QList<File>& files);
    void cancel();

    bool running() const { return reply_ != nullptr; }
    qint64 doneBytes() const { return done_ + currentBytes_; }
    qint64 totalBytes() const { return total_; }
    QString error() const { return error_; }
    QString currentFile() const { return queue_.isEmpty() ? QString() : queue_.first().path; }

Q_SIGNALS:
    void progress();
    // ok: every file is there; otherwise error() says why (empty after cancel).
    void finished(bool ok);

private:
    void next();
    void onData();
    void onDone();
    void fail(const QString& why);

    QNetworkAccessManager* net_ = nullptr;
    QString folder_;
    QList<File> queue_;
    QNetworkReply* reply_ = nullptr;
    std::unique_ptr<QFile> part_;
    std::unique_ptr<QCryptographicHash> hash_;
    qint64 done_ = 0;
    qint64 currentBytes_ = 0;
    qint64 total_ = 0;
    QString error_;
};

} // namespace styxmtr::app
