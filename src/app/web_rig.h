// A Web-SDR as a radio: the interface of the rig in front of a receiver on the Internet
// (web_receiver.h). Receive only.
//
// The distant receiver does tuning, filter and demodulation. Here are the VFOs, noise
// reduction and squelch on its audio, and the waterfall cut out of its spectrum. What
// needs I/Q does not exist: memory receivers, IF view, beacon, calibration, RADE.
//
// The network has a thread of its own with an event loop. mutex_ guards what both sides
// use; no call into the receiver and no callback is made under it.
#pragma once

#include <QObject>
#include <QThread>
#include <QTimer>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "app/web_receiver.h"
#include "dsp/channel.h"
#include "dsp/detail.h"
#include "dsp/limiter.h"
#include "dsp/omlsa.h"
#include "dsp/resample.h"
#include "rig/rig.h"

namespace styxmtr::app {

class WebAudio;

class WebRig : public rig::Rig {
public:
    // address: as typed in the settings, without the prefix. moved is called from the
    // network thread when the receiver was tuned by somebody else, notice when something is
    // missing that the operator should know of.
    WebRig(QString address, QString password, rig::SweepSink onSweep, std::function<void()> moved = {},
           std::function<void(const QString&)> notice = {});
    ~WebRig() override;

    rig::Names names() const override;
    wire::Value call(const std::string& name, const rig::Args& args) override;
    wire::Value get(const std::string& name) override;
    std::shared_ptr<rig::Audio> openAudio(int rateHz, bool withoutVolume = false) override;
    bool transmitting() override { return false; }
    void releasePtt() override {}
    void close() override;
    std::string gone() override;

private:
    using Clock = std::chrono::steady_clock;

    struct Rx {
        std::string filter = "fil2";
        double filterWidth = 0.0; // 0: that of the filter
        std::string nrMode = "off";
        double nrLevel = 50.0;
        double afGain = 100.0;
        bool afMute = false;
        double squelch = 0.0;
        bool squelchOn = false;
        std::string squelchMode = "level";
        double levelOffsetDb = 0.0;
    };
    struct Vfo {
        std::string active = "a";
        bool split = false;
        bool xit = false;
        double xitOffset = 0.0;
        bool lock = false;
        bool rit = false;
        double ritOffset = 0.0;
        std::int64_t a = 0;
        std::int64_t b = 0;
    };
    struct Scope {
        std::string mode = "fixed";
        std::string span = "s100";
        std::string zoom = "1x";
        double zoomPos = 0.5;
        double ref = 0.0;
        double range = 60.0;
        bool hold = false;
    };

    void open();
    void run(); // in the network thread: find out what it is and connect

    // In the network thread.
    void onReady();
    void onFailed(const QString& why);
    void onAudio(const dsp::FVec& audio, double rateHz);
    void onSpectrum(const web::Frame& frame);
    void onMoved(double hz);
    void applyNow();

    // Hands tuning and view to the receiver, at most every 50 ms.
    void apply();

    // Under mutex_.
    web::Tuning tuningLocked() const;
    std::pair<double, double> passbandLocked() const; // around the VFO
    web::Range viewLocked() const;
    web::Range fixedRangeLocked() const;
    web::Range reachLocked() const;
    std::vector<std::string> spansLocked() const;
    std::vector<std::string> zoomsLocked() const;
    void checkReachableLocked(double hz) const;
    void checkOpenLocked() const;
    void setHzLocked(std::int64_t hz);
    void aimZoomLocked();
    std::int64_t& slotLocked(const std::string& name) { return name == "a" ? vfo_.a : vfo_.b; }
    std::int64_t txHzLocked() const;
    wire::Value bandInfoLocked() const;
    wire::Value rxSettingsLocked() const;
    wire::Value scopeSettingsLocked() const;
    wire::Value vfoSettingsLocked() const;
    wire::Value sMeterLocked() const;
    void measureLocked(const web::Frame& frame);

    void setFrequency(double hz);
    void setMode(const std::string& mode);
    void setRx(const std::string& key, const wire::Value& value);
    void setScope(const std::string& key, const wire::Value& value);
    void setVfo(const std::string& key, const wire::Value& value);

    const QString address_;
    const QString password_;
    const rig::SweepSink onSweep_;
    const std::function<void()> moved_;
    const std::function<void(const QString&)> notice_;

    mutable std::mutex mutex_;
    std::condition_variable opened_;
    enum class State { Closed, Opening, Open, Failed } state_ = State::Closed;
    std::string why_;  // why it failed
    std::string name_; // "KiwiSDR v1.902"
    bool wfm_ = false;
    bool calibrated_ = false;
    std::int64_t hz_ = 0;
    std::string mode_ = "USB";
    Rx rx_;
    std::optional<Rx> dataMemo_;
    Vfo vfo_;
    Scope scope_;
    std::vector<web::Range> ranges_;
    web::Range window_;
    std::optional<double> levelDbm_;
    Clock::time_point levelAt_{};
    // S/N from the spectrum: the power in the passband against the floor beside it.
    dsp::DVec floor_;
    web::Range floorOf_;
    std::optional<double> snrDb_;
    std::optional<double> snrShown_; // as a ratio, smoothed for the display
    std::int64_t audioLost_ = 0;
    std::vector<std::weak_ptr<WebAudio>> readers_;
    std::unique_ptr<dsp::DetailView> detail_;

    // Only in the network thread.
    std::unique_ptr<web::Receiver> receiver_;
    std::unique_ptr<dsp::FractionalResampler> resampler_;
    double audioRateHz_ = 0.0;
    dsp::OmlsaNr nr_;
    dsp::Limiter limiter_;
    dsp::Output output_;
    std::optional<web::Tuning> sentTuning_;
    std::optional<web::Range> sentView_;
    Clock::time_point frameAt_{};
    double frameSeconds_ = 0.1;
    std::unique_ptr<QTimer> pace_;
    bool applyAgain_ = false;

    std::atomic<bool> stopping_{false};
    std::unique_ptr<QThread> thread_;
    std::unique_ptr<QObject> inThread_; // what is posted to it runs in thread_
    std::mutex openClose_;
};

} // namespace styxmtr::app
