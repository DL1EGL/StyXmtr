// UberSDR: a request that asks for a place, then two WebSockets, one for the audio (/ws)
// and one for the spectrum (/ws/user-spectrum). The format is described in the source of
// the server: https://github.com/madpsy/ka9q_ubersdr (pcm_binary.go,
// user_spectrum_websocket.go).
#pragma once

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QTimer>
#include <QWebSocket>

#include "app/web_receiver.h"

namespace styxmtr::app::web {

// The lines of the spectrum: whole ones, and between them only what has changed.
class UberSpectrum {
public:
    void configure(const QJsonObject& config);
    std::optional<Frame> decode(const QByteArray& message);
    int count() const { return count_; }
    double widthHz() const { return count_ * binHz_; }

private:
    int count_ = 1024;
    double binHz_ = 0.0;
    dsp::DVec bins_; // as they come: from the centre upwards, then the lower half
};

class UberSdrReceiver : public Receiver {
public:
    UberSdrReceiver(const QUrl& base, const QByteArray& description, const QString& password, Events events);
    ~UberSdrReceiver() override;

    void start() override;
    void tune(const Tuning& tuning) override;
    void setView(const Range& view) override;
    bool hasWfm() const override { return false; }
    bool calibrated() const override { return true; } // S9 = -73, as its own S-meter reads it
    double referenceDb() const override { return -65.0; }

private:
    void openAudio();
    void onAudioMessage(const QByteArray& message);
    void onSound(const QByteArray& packed);
    void onControl(const QJsonObject& message);
    void openSpectrum();
    void onSpectrumMessage(const QByteArray& message);
    void sendTuning();
    void sendZoom();
    void sendPending();
    QJsonObject demodulator() const;
    QUrl urlOf(const QString& path, const std::vector<std::pair<QString, QString>>& query) const;
    void fail(const QString& why);

    const QUrl base_;
    const QString password_;
    const QString session_;
    const Events events_;
    Range range_{10'000.0, 30'000'000.0};
    QNetworkAccessManager net_;
    QWebSocket audio_;
    QWebSocket spectrum_;
    QTimer limit_;     // for connecting
    QTimer silence_;   // for the running connection
    QTimer keepAlive_;
    QTimer pace_; // the server drops commands that come too fast
    bool ready_ = false;
    bool failed_ = false;
    QString refusal_; // what the server said last
    double rateHz_ = 12'000.0;
    int channels_ = 1;
    Tuning tuning_{7'074'000.0, "usb", 300, 2700};
    std::optional<Tuning> tuningSent_;
    Range view_{7'000'000.0, 7'200'000.0};
    QJsonObject zoomSent_;
    UberSpectrum lines_;
};

} // namespace styxmtr::app::web
