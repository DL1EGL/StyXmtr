// Recording, row I/Q: record the spectrum around the receive center and play it
// back, like Data (IQ) Recording in SDR Console.
//
// * IQ Record creates <date>_<time>UTC_<center>kHz_IQ.wav in the recordings folder,
//   two channels I and Q, 16-bit integer or 32-bit float, above 4 GB as RF64.
//   Optionally split into parts of 1 or 2 GB (_001, _002 ...).
// * IQ Play plays the last recording or the one chosen with IQ File. The file
//   then replaces the Pluto's stream: waterfall, demodulation and tuning within
//   the recording work as live. Nothing is transmitted meanwhile.
//
// Writing and reading happen in the rig (rig/pluto_rig.cpp, iq/wav_iq.*); this
// is only the operation. Only with the Pluto on this computer, not over the network.
#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <string>
#include <vector>

#include "wire/value.h"

namespace styxmtr::app {

class IqRecorder : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("IqRecorder kommt aus Radio")

    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    // 16 or 32
    Q_PROPERTY(int bits READ bits WRITE setBits NOTIFY settingsChanged)
    // Split after this many MB; 0 = one file
    Q_PROPERTY(int splitMb READ splitMb WRITE setSplitMb NOTIFY settingsChanged)

public:
    // Calls the rig; throws on rejection (rig::RigException or similar).
    using Call = std::function<wire::Value(const std::string&, std::vector<wire::Value>)>;
    using Folder = std::function<QString()>;

    explicit IqRecorder(QObject* parent = nullptr);

    void setCall(Call call) { call_ = std::move(call); }
    void setFolderSource(Folder folder) { folder_ = std::move(folder); }
    // Empty = available; otherwise the reason why not (no rig, over the network).
    void setUnavailable(const QString& reason);

    QVariantMap state() const { return state_; }
    int bits() const;
    void setBits(int bits);
    int splitMb() const;
    void setSplitMb(int mb);

public Q_SLOTS:
    void toggleRecord();
    void play();
    void choose(const QUrl& file);
    void poll();

Q_SIGNALS:
    void stateChanged();
    void settingsChanged();

private:
    void setNote(const QString& text);
    void publish(const wire::Value& status);

    Call call_;
    Folder folder_;
    QString unavailable_ = QStringLiteral("Ohne Rig");
    QString selected_;
    QString note_;
    QString rigNote_; // the last seen message from the rig
    QVariantMap state_;
    QTimer timer_;
};

} // namespace styxmtr::app
