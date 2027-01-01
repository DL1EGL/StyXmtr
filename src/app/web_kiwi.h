// KiwiSDR: two WebSockets, one for the audio (SND) and one for the waterfall (W/F).
#pragma once

#include <QTimer>
#include <QWebSocket>

#include "app/web_receiver.h"

namespace styxmtr::app::web {

class KiwiReceiver : public Receiver {
public:
    KiwiReceiver(const QUrl& base, const QString& password, Events events);
    ~KiwiReceiver() override;

    void start() override;
    void tune(const Tuning& tuning) override;
    void setView(const Range& view) override;
    bool hasWfm() const override { return false; }
    bool calibrated() const override { return true; }
    double referenceDb() const override { return -65.0; }

private:
    void connectAudio();
    void onAudioGone();
    void onAudioMessage(const QByteArray& message);
    void onAudioInfo(const QString& text);
    void onSound(const QByteArray& body);
    void openWaterfall();
    void onWaterfallMessage(const QByteArray& message);
    void setUpWaterfall();
    void reportNoWaterfall();
    void sendZoom();
    void reportRange();
    QUrl urlOf(const QString& channel) const;
    QString authLine() const;
    void fail(const QString& why);

    const QUrl base_;
    const QString password_;
    const Events events_;
    QWebSocket audio_;
    QWebSocket waterfall_;
    QTimer keepAlive_;
    QTimer limit_;    // for connecting
    QTimer silence_;  // for the running connection
    qint64 stamp_ = 0;
    bool oldPaths_ = false;
    bool open_ = false; // the WebSocket was up once
    bool authorized_ = false;
    bool ready_ = false;
    bool failed_ = false;
    double rateHz_ = 0.0;
    Tuning tuning_{7'074'000.0, "usb", 300, 2700};
    ImaAdpcm codec_;

    bool waterfallReady_ = false;
    int place_ = -1; // the number of the place, from 0
    double bandwidthHz_ = 30e6;
    int zoomMax_ = 14;
    Range view_{7'000'000.0, 7'200'000.0};
    QString zoomSent_;
};

} // namespace styxmtr::app::web
