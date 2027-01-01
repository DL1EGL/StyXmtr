// OpenWebRX and OpenWebRX+: one WebSocket for control, spectrum and audio.
//
// The receiver offers profiles, each a part of the spectrum. Choosing another one
// changes it for everybody who listens there, as on its web page, so StyXmtr only does
// it when the frequency lies outside the present one.
#pragma once

#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QTimer>
#include <QWebSocket>

#include "app/web_receiver.h"

namespace styxmtr::app::web {

// The profiles of /status.json under the names the WebSocket uses, "<SDR> <profile>".
QMap<QString, Range> profileRanges(const QByteArray& status);

class OpenWebRxReceiver : public Receiver {
public:
    OpenWebRxReceiver(const QUrl& base, const QByteArray& status, Events events);
    ~OpenWebRxReceiver() override;

    void start() override;
    void tune(const Tuning& tuning) override;
    void setView(const Range&) override {}
    bool hasWfm() const override { return true; }
    bool calibrated() const override { return false; }
    double referenceDb() const override { return referenceDb_; }

private:
    void onText(const QString& text);
    void onBinary(const QByteArray& message);
    void onConfig(const QJsonObject& value);
    void onProfiles(const QJsonArray& list);
    void onSpectrum(const QByteArray& data);
    void send(const QJsonObject& message);
    void startAudio();
    void retune();
    void sendDemodulator();
    void reportRanges();
    QString profileId() const;
    std::optional<Range> window() const;
    std::optional<Range> usable() const; // without the edges, where the filter falls off
    void fail(const QString& why);

    const QUrl base_;
    const QMap<QString, Range> named_;
    const Events events_;
    QWebSocket socket_;
    QTimer limit_;
    QTimer silence_;
    bool open_ = false;
    bool ready_ = false;
    bool failed_ = false;
    QJsonObject config_;
    QMap<QString, QString> names_;  // id of the profile -> name
    QMap<QString, Range> profiles_; // id -> what it covers, as far as known
    QSet<QString> tried_;           // for the present frequency
    QString switchingTo_;
    bool tuned_ = false; // the operator chose a frequency
    Tuning tuning_;
    double referenceDb_ = -28.0;
    int linesSeen_ = 0; // of the present profile
    SyncAdpcm audio_;
    SyncAdpcm wideAudio_;
};

} // namespace styxmtr::app::web
