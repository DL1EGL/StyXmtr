// The real rig on the Pluto. Port of plutotrx/rig.py (the Python predecessor in the AdalmPluto
// project).
//
// Device: open the device, initial state, read I/Q, silent TX stream,
// PTT via the TxGuard.
// Receive: processing thread with receive chain and waterfall, audio over the
// wire protocol (48 kHz in the chain, 16 kHz in the hand-over), detail view,
// settings for reception and display.
//
// Beacon: tracking in its own thread, correction glides onto the
// reception, fine correction after the loop, beacon view, pinning by click,
// S-meter referenced to the beacon (rig_parts/beacon.py, pluto_rig_beacon.cpp).
//
// VFO A/B, split, RIT, XIT and direct bands (pluto_rig_band.cpp).
//
// The rig only offers the names it really supports: LogRunner asks with
// hasattr and leaves out the rest.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <vector>
#include <deque>
#include <map>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

#include "core/bands.h"
#include "core/config.h"
#include "device/backend.h"
#include "device/safety.h"
#include "dsp/beacon.h"
#include "dsp/beaconglide.h"
#include "dsp/mmbeacon.h"
#include "dsp/volume.h"
#include "dsp/mmcontent.h"
#include "dsp/rx_chain.h"
#include "dsp/spectrum.h"
#include "dsp/rade.h"
#include "dsp/resample.h"
#include "dsp/roger.h"
#include "dsp/txchain.h"
#include "dsp/autotune.h"
#include "iq/recording.h"
#include "iq/wav_iq.h"
#include "rig/autotune_ring.h"
#include "rig/aux_receivers.h"
#include "rig/iq_stream.h"
#include "rig/tx_feed.h"
#include "rig/rig.h"

namespace styxmtr::device {
class RelayHub;
} // namespace styxmtr::device

namespace styxmtr::rig {

// A most recently read value that is only valid as long as nothing it depends
// on (`key`) has changed, and that is at most 300 ms old. Otherwise the
// query waits once for the chain.
struct ReadCache {
    wire::Value value;
    std::string key;
    std::chrono::steady_clock::time_point at{};
    bool usable(const std::string& now) const {
        return !key.empty() && key == now && std::chrono::steady_clock::now() - at < std::chrono::milliseconds(300);
    }
    void store(const wire::Value& v, const std::string& k) {
        value = v;
        key = k;
        at = std::chrono::steady_clock::now();
    }
    void clear() { key.clear(); }
};

// Who provides the device: by default libiio for the uri, in tests and with
// "synth:" the synthetic transponder.
using BackendFactory = std::function<std::unique_ptr<device::Backend>(const core::Config&)>;
using RelayFactory = std::function<std::unique_ptr<device::PttSwitch>(const core::Config&)>;

class PlutoRig : public Rig, public std::enable_shared_from_this<PlutoRig> {
public:
    // `relays`: tests only, instead of the USB relay from the configuration.
    PlutoRig(core::Config config, bool allowTx, SweepSink onSweep, BackendFactory factory = {},
             RelayFactory relays = {});
    ~PlutoRig() override;

    Names names() const override;
    wire::Value call(const std::string& name, const Args& args) override;
    wire::Value get(const std::string& name) override;
    std::shared_ptr<Audio> openAudio(int rateHz, bool withoutVolume = false) override;
    bool transmitting() override;
    void releasePtt() override;
    void close() override;

    // TX audio from outside (submit_tx_audio, PlutoAudio::writeTx).
    std::int64_t submitTxAudio(const std::string& pcm, int rateHz);
    // Audio of the chain at 48 kHz, 16 bit: what accumulated since the last call.
    // Every reader has its own buffer (StyXmtr and
    // LogRunner listen at the same time); 0 is the one of read_audio.
    std::string readAudio(double timeoutS, int queue = 0);
    int openAudioQueue(bool withoutVolume = false);
    void closeAudioQueue(int queue);

    // CW edge with timestamp: key down/up at instant t.
    // It goes out cwDelayS() later, accurate to the sample. Only keys
    // what the PTT has already enabled.
    void cwKeyAt(bool down, std::chrono::steady_clock::time_point t);
    // The CW key: the first edge after a pause keys the PTT,
    // all edges go out cwSessionDelayS() later (the first character
    // waits for the lead time instead of being shortened). After release
    // the PTT drops after the hang time; a key that stays down for kCwKeyMaxDownS
    // releases StyXmtr and only keys again after a release.
    // Only in CW and CW-R on a direct band; throws RigException.
    // `netBufferS`: over the network, the remote side's network buffer is added to the
    // session's delay (applies from the first edge of a session).
    static constexpr double kCwNetBufferMaxS = 0.5;
    void cwKey(bool down, std::chrono::steady_clock::time_point t, double netBufferS = 0.0);
    double cwSessionDelayS() const;
    bool cwKeying();
    // The fixed delay: one TX block plus a reserve for jitter.
    double cwDelayS() const;
    // How long a sample handed to the TX stream still needs until it is on air:
    // the Pluto's kernel buffers, two blocks in progress and kRogerTailS.
    double txInFlightS() const;
    // Edges that arrived too late (since opening).
    std::int64_t cwLateEdges();

private:
    struct RxSettings {
        std::string filter = "fil2";
        double filterWidth = 0.0;
        double afGain = 100.0;
        // Squelch: threshold 0-100 % and on/off kept separately.
        double squelch = 0.0;
        bool squelchOn = false;
        // "level": by distance from the noise; "voice": only on speech.
        std::string squelchMode = "level";
        bool afMute = false;
        std::string nrMode = "off";
        double nrLevel = 50.0;
        bool autoNotch = false;
        double rfGain = 0.0;
        std::string agc = "off"; // of the device
        // The AGC of the receive chain, behind the channel filter: without it the gain
        // set by hand applies.
        bool dspAgc = true;
        double dspGain = 30.0;
        // FM deviation for transmit and receive: +-2.5 kHz per DARC band plan
        // (12.5 kHz raster, 12K F3E), switchable to +-5 kHz (16K0F3E).
        double fmDeviation = 2'500.0;
        // Correction of the level reference without beacon in dB (settings, Radio):
        // how far the nominal value kRxFullScaleDbm is off on one's own Pluto.
        double levelOffsetDb = 0.0;
    };
    // TX settings (_tx_set in rig_parts/core.py)
    struct TxSettings {
        double rfPower = 100.0;
        bool rxMute = false;
        double rxMuteDepth = 100.0;
        bool tune = false;
        double tunePower = 100.0;
        std::string tuneSignal = "sine1000";
        std::string tbw = "mid";
        bool compressor = false;
        double compLevel = 6.0;
        double clip = 3.0;
        bool clipEnvelope = true;
        double presence = 0.0;
        std::string highpass = "200";
        std::string rogerPeep = "off";
        double rogerLevel = -10.0;
        // CW ID: own level; callsign and speed come from the application
        // (station callsign, WPM of the CW key).
        double cwIdLevel = -10.0;
        std::string cwIdText;
        int cwIdWpm = 20;
    };
    // VFO A/B, Split, RIT, XIT (_vfo in rig_parts/core.py)
    struct VfoState {
        std::string vfo = "a";
        bool split = false;
        bool xit = false;
        double xitOffset = 0.0;
        bool lock = false;
        bool rit = false;
        double ritOffset = 0.0;
    };
    // One Auto-VFO listening run, from the button press to the result.
    struct AutoVfoJob {
        std::shared_ptr<dsp::autotune::Estimator> estimator;
        std::int64_t freqHz = 0;
        std::string mode;
        std::chrono::steady_clock::time_point started;
        std::mutex mutex;
        std::condition_variable wake;
        bool cancelled = false; // under mutex
    };
    // One Auto-RIT run, from switching on to switching off.
    struct AutoRitRun {
        std::int64_t freqHz = 0;
        std::shared_ptr<dsp::autotune::Estimator> estimator; // under the rig's mutex_
        std::optional<AutotuneStamp> stamp;                  // under the rig's mutex_
        std::mutex mutex;
        std::condition_variable wake;
        bool stopped = false; // under mutex
    };
    struct ScopeSettings {
        std::string mode = "fixed";
        std::string edge = "edge1";
        std::string span = "s100";
        double ref = 0.0;
        std::string resolution = "coarse";
        std::string window = "hann";
        std::string peaks = "off";
        double range = dsp::kDefaultRangeDb;
        std::string speed = "mid";
        bool hold = false;
        // Zoom in the large band scope, only in FIX:
        // the zoom level and the center of the section as a fraction 0..1 of the FIX width.
        std::string zoom = "1x";
        double zoomPos = 0.5;
        // While the zoom bar is dragged: coarse, so the image follows faster.
        // Not a setting: not reported and not remembered; resolution stays as chosen.
        bool moving = false;
    };

    void open();
    void check();
    void rxLoop();
    void dspLoop();
    void process(const device::Samples& block);
    void queueAudio(const dsp::FVec& audio);
    void txLoop();
    void underflowLoop();
    void setPtt(bool on, bool roger = false);
    // Tests the PTT switch via the guard that holds it. false: no
    // guard open, the switch is free and can be tested from outside.
    bool pttSwitchTest(double seconds, const std::string& module = {}); // module: only that USB relay module

    // Transmit (pluto_rig_tx.cpp, rig_parts/transmit.py)
    void initTxSettings();
    void buildTx(device::StreamPlan& plan);
    void txFollow();
    void txTune(std::optional<double> hz);
    // TX offset without reconnecting: takes effect immediately on the TX NCO.
    void setTxOffset(double hz);
    // Beacon correction on or off (for GPS-locked stations):
    // measurement continues, it is only applied when on.
    void setBeaconCorrection(bool on);
    // PTT timer without reconnecting: the longest transmission in s, 0 = off.
    // Acts on the guard at once and on every guard built later.
    void setPttTimer(double seconds);
    std::string txLoCheck(double hz);
    std::size_t txDemand(std::size_t buffer, std::size_t perBuffer, std::size_t quantum);
    std::optional<dsp::CVec> txBlock(dsp::FVec audio, std::size_t buffer, std::size_t perBuffer, std::size_t quantum);
    void pttLoop();
    void pttOff();
    void cwRampOut();
    void cwEdge(bool down, std::chrono::steady_clock::time_point t);
    void cwEndSession();
    void cwSessionLoop();
    void checkPttAllowed();
    bool rogerBegin();
    void rogerCancel();
    void flushTxChain(bool source);
    void txAudioApply();
    wire::Value txSettings();
    void setTx(const std::string& key, const wire::Value& value);
    std::string txBandwidthNow();
    std::pair<double, double> txPassbandNow();
    std::pair<double, double> tbwEdges(const std::string& tbw) const;
    double txPowerDbmNow();
    double txPowerFloorDbm() const;
    // Simplex: nothing is received while transmitting. Always so on a direct band, on
    // QO-100 as the radio is set (simplex); under mutex_.
    bool deafWhileTransmitting() const { return direct_.has_value() || config_.flag("simplex"); }
    // How long reception stays paused after release; under mutex_.
    double simplexTailS() const;
    bool simplexHolding() const;
    wire::Value txMeter();
    // tone: a ready source (the measuring frame of the TX offset calibration);
    // without it the set tune signal (tx_tune_signal).
    void tuneOn(std::shared_ptr<dsp::TuneTone> tone = nullptr);
    void tuneOff();
    // A PTT from outside (button, foot switch, VOX, MIDI, CW key ...) ends the tune
    // aid first, listening included: tone and speech never go out together.
    void tuneYield();
    double tuneLeftS();
    void tuneCheck();
    // A test signal (tx_tune) first listens on its channel like QTOC and only
    // keys if it is free; the listening runs in its own thread.
    void tuneListenStart();
    void tuneListenRun(double centreHz, double widthHz);
    void tuneListenJoin();

    // RADE (pluto_rig_rade.cpp, rig_parts/rade.py)
    void radeCheck(const std::string& mode);
    void radeApply();
    void radePrefill(bool ending);
    std::optional<std::int64_t> radeSubmit(const std::string& pcm, int rateHz);
    void radeNewOver();
    bool radeEndOver();
    void radeCancelEnd();
    wire::Value radeStatus();
    void setRadeCatch(bool on);
    void radeClose();
    void setFrequency(double hz);

    // VFO and band (pluto_rig_band.cpp, rig_parts/vfo.py and band.py)
    wire::Value vfoSettings();
    std::int64_t txFrequencyHz();
    std::int64_t& vfoSlot(const std::string& name);
    void setVfo(const std::string& key, const wire::Value& value);
    void setVfoFrequency(const std::string& name, double hzIn);
    void vfoEqualize();
    void vfoBToA();
    void vfoSwap();
    void vfoSelect(const std::string& name);
    void ritApply();
    std::string bandKey() const;
    wire::Value bandInfo();
    double rxLnbHz() const;
    double qo100LnbHz() const;
    double rateNow() const;
    double qo100Lo() const;
    std::pair<double, double> qo100OffsetNow();
    std::optional<bands::DirectBand> receiveBandOf(double hz) const;
    // Whether the device receives this frequency (behind a converter) and the radio may.
    bool atDeviceReached(double hz) const;
    void checkReachable(double hz);
    std::pair<std::optional<bands::DirectBand>, std::vector<double>> rxTarget(double hz);
    void followBand(double hz);
    // The LO positions with the one first that also keeps the memory receivers in the window.
    std::vector<double> loForAuxReceivers(double hz, std::vector<double> choices);
    // Follow-up of the QO-100 receive LO when the beacon shows the LNB so far off
    // that the band leaves the sampled window (beacon thread). Returns the new LO
    // for the tracker, which the caller sets outside of mutex_.
    std::optional<double> rxLoFollow(double offsetHz, double now, bool recording);
    void setDirect(std::optional<bands::DirectBand> band);
    // Antenna selection: which receive channel (1 = RX1, 2 = RX2) belongs to
    // a band, RX1 if there is no entry. Stored as "qo100:1,2m:2"
    // (rx_antenna in the configuration, Radio stores it in station/rx_antenna).
    int rxAntennaFor(const std::string& band) const;
    std::string rxAntennaText() const;
    // The same for the transmitter (tx_antenna). Switching does not happen on a
    // band change, but before keying and on request, both outside of
    // mutex_: keyOn holds the guard's lock and then asks the rig.
    int txAntennaFor(const std::string& band) const;
    std::string txAntennaText() const;
    // Without mutex_: switch the transmitter for the current band (TxGuard::switchPort).
    void applyTxAntenna();
    // Under mutex_: switch the channel for the current band. strict throws on
    // an error, otherwise only a log entry (band change).
    void applyRxAntenna(bool strict);
    double setDeviceRxLoFrom(double hz, const std::optional<bands::DirectBand>& band,
                             const std::vector<double>& choices, double previous);
    void setDeviceRxLo(double hz, const std::optional<bands::DirectBand>& band, double lo, double previous);
    void restoreDeviceRxLo(double previous);
    void refuseOnDirectBand(const std::string& what);
    bool txDirect();
    void attachFineSource();
    bool cwHangBegin();
    bool cwHangResume();

    // Auto-VFO and Auto-RIT (pluto_rig_autotune.cpp, rig_parts/autotune.py)
    void autoVfoStart();
    void autoVfoCancel();
    wire::Value autoVfoStatus();
    void autoVfoDetach();
    std::optional<std::string> autoVfoInterrupted(const AutoVfoJob& job);
    void autoVfoFinish(const std::shared_ptr<AutoVfoJob>& job, const std::string& state,
                       std::optional<std::string> reason);
    void autoVfoRun(std::shared_ptr<AutoVfoJob> job);
    void autoVfoApply(const std::shared_ptr<AutoVfoJob>& job, double offsetHz);
    void autoRitSet(bool on);
    wire::Value autoRitStatus();
    void autoRitStop(const std::string& reason);
    std::optional<std::string> autoRitEnded();
    void autoRitLoop(std::shared_ptr<AutoRitRun> run);
    std::optional<dsp::autotune::Result> autoRitStep(const std::shared_ptr<AutoRitRun>& run,
                                                     const std::optional<dsp::autotune::Result>& previous);
    std::shared_ptr<dsp::autotune::Estimator> autoRitTake(AutoRitRun& run);
    double autoRitShift(std::int64_t shift);
    AutotuneStamp autotuneStamp();
    void directBandEntered();
    void buildAutotune();
    void stopAutotune();

    // I/Q recording (start_iq_recording in rig.py): the raw receive stream
    // as .iq and .iq.json, about 5 MB per second at 1.344 MS/s.
    std::string startIqRecording(const std::string& path, const std::string& note);
    void stopIqRecording();
    // I/Q in layout 2 (Recording): record and play back WAV/RF64. During
    // playback the file replaces the Pluto's stream block by block; the
    // Pluto still provides the clock. Transmitting is blocked then.
    std::string iqRecordStart(const std::string& base, int bits, std::int64_t splitBytes);
    void iqRecordStop();
    void iqPlayStart(const std::string& path);
    void iqPlayStop(bool ended = false);
    wire::Value iqStatus();
    void setRigMode(const std::string& mode);
    wire::Value readState();
    wire::Value streamStatus();
    wire::Value deviceHealth();
    std::pair<double, double> tuningRange() const;

    // Receive settings (rig_parts/receive.py)
    wire::Value rxSettings();
    void setRx(const std::string& key, const wire::Value& value);
    std::string family() const;
    double gainNow();
    double manualGainDb();
    void applyFilter();
    void applyFmDeviation();
    void applyGain();
    void applyNr();
    void applyNotch();
    bool dspGainCounts() const;
    double dspGainNow() const;
    void applyDspGain();
    void applyOutput();
    // ifViewHz/audioViewHz: what the UI shows (0 = not specified), for the
    // finer sampling at a small span.
    wire::Value readDetailView(int waveDivMs, double ifViewHz = 0.0, double audioViewHz = 0.0);

    // Display (rig_parts/scope.py)
    wire::Value scopeSettings();
    void setScope(const std::string& key, const wire::Value& value);
    void applyScopeAll();
    void applyClock();
    void applyScopeView();
    std::vector<std::string> fittingSpans() const;
    std::string effectiveSpan() const;
    // What FIX shows without zoom: the edge pair, on a direct band the window.
    std::pair<double, double> fixedRange() const;
    std::vector<std::string> fittingZooms() const;
    std::string effectiveZoom() const;
    // Centers the section on the VFO if it lies within the FIX width, otherwise in the middle.
    void aimZoomAtVfo();
    // After a VFO button (A, B, A=B, B=A, A<->B): in FIX with zoom, the section
    // jumps to the VFO if it lies outside. Under mutex_.
    void followZoomAfterVfoJump();
    // Under mutex_ and chainMutex_: hand the pending values to chain and display.
    void applyPending();
    // Under mutex_: hand the pending values over right away if the chain is free.
    void applyPendingIfFree();
    // Under mutex_ and chainMutex_: the S-meter now.
    wire::Value sMeterNow();
    // Under mutex_ and chainMutex_: the S-meter for a passband from lowHz to highHz
    // (downlink), against the same S9 line as the main receiver; null without one.
    wire::Value sMeterIn(double lowHz, double highHz);

    // Auxiliary receivers (memory receive windows): aux_open, aux_close, aux_status,
    // aux_detail, aux_read_audio.
    wire::Value auxCall(const std::string& name, const Args& args);
    wire::Value auxStatus();
    // I/Q for other programs: iq_stream_open, iq_stream_tune, iq_stream_read, iq_stream_close.
    wire::Value iqStreamCall(const std::string& name, const Args& args);

    // Beacon (pluto_rig_beacon.cpp)
    void buildBeacon();
    void beaconLoop();
    void feedBeaconView(const dsp::CVec& block); // under mutex_
    void beaconViewFollow();
    dsp::Sweep withS9(dsp::Sweep sweep); // under mutex_
    void resetS9();
    wire::Value beaconStatus();
    wire::Value beaconText();
    wire::Value multimediaBeacon();
    void attachMultimedia();
    void detachMultimedia();
    wire::Value readBeaconView();
    double pinBeacon(double downlinkHz, std::optional<double> frameOffsetHz);
    void pinBeaconOffset(double offsetHz);
    void unpinBeacon();
    std::optional<double> beaconPinOffset();
    wire::Value sMeter();
    std::optional<double> levelVsBeaconDb(double downlinkHz, double widthHz);
    wire::Value bandSnapshot(double downlinkHz, double widthHz, double aroundHz);
    // The same raw: bins and median of the surroundings (TX offset calibration).
    std::optional<std::pair<dsp::DVec, double>> bandSnapshotRaw(double downlinkHz, double widthHz, double aroundHz);
    bool beaconLocked();
    // lockedBeaconVeto while the beacon is locked, otherwise empty. Under mutex_.
    std::string beaconRangeVeto(double dialHz) const;

    // TX offset calibration (pluto_rig_txcal.cpp): a job in its own thread,
    // the application starts it and polls its state.
    friend class TxCalPort;
    wire::Value txCalibrateStart(const wire::Value& options);
    wire::Value txCalibrateStatus();
    void txCalibrateAbort();
    void txCalibrateJoin();
    void txCalCapture(const device::Samples& block, double shiftHz);
    void txCalRefuseWhileRunning(const char* what);

    // QTOC-Decode (pluto_rig_qtoc.cpp): reads other stations' measuring frames
    // on the receive frequency in its own thread.
    wire::Value qtocDecodeSet(bool on);
    wire::Value qtocDecodeStatus();
    void qtocDecodeJoin();
    void qtocCapture(const device::Samples& block, double shiftHz);
    void qtocLoop();

    const core::Config config_;
    const bool allowTx_;
    SweepSink onSweep_;
    BackendFactory factory_;
    RelayFactory relayFactory_;

    // Settings, chain and display; like the RLock in Python.
    std::recursive_mutex mutex_;
    // Chain, display, pre-roll and RADE receiver: the objects behind chain_,
    // spectrum_, autotuneRing_ and radeRx_. The processing thread holds only this
    // lock while computing a block. Otherwise queries under mutex_ would wait for
    // the whole block: on the Pi 20 to 45 ms per query, a tuning step 51 ms
    // (measured). Order: mutex_ before chainMutex_. The pointers themselves
    // only change under both locks.
    std::recursive_mutex chainMutex_;
    // What the chain only takes over with the next block, so that nobody under
    // mutex_ waits for the computation: set under mutex_, taken over under
    // both locks (applyPending).
    std::optional<double> pendingTuneHz_;
    std::optional<std::pair<double, double>> pendingEdges_;
    std::optional<int> pendingZoom_;
    std::optional<double> pendingChainBeaconOffset_;
    std::optional<double> pendingViewBeaconOffset_;
    // The last refusal in applyPending, chain and display apart, so that it is
    // logged once, not per block.
    std::string chainRefused_;
    std::string viewRefused_;
    double chainLoHz_ = 0.0; // what chain_->loHz() says, without asking the chain (under mutex_)
    // Last read values, returned while the chain is busy computing (under mutex_).
    double levelCache_ = -300.0;
    std::optional<double> snrCache_;
    ReadCache sMeterCache_;
    ReadCache detailCache_;
    std::string sMeterKey(); // what the S-meter depends on (under mutex_)
    // The block's stamp for the pre-roll (processing thread, under chainMutex_).
    AutotuneStamp blockStamp_;
    std::unique_ptr<device::Backend> backend_;
    // The TX guard. Set and cleared only via replaceGuard() (on
    // open and close, when the rig's own threads are not running). Other
    // threads (sessions, hub) get it via currentGuard(): as a copy under
    // guardMutex_, so that it does not vanish from under their hands during
    // close().
    std::shared_ptr<device::TxGuard> guard_;
    // The USB relay, from open to close: its relays follow the PTT or the connection,
    // the latter also without a transmit branch. nullptr without one. Under guardMutex_.
    std::shared_ptr<device::PttSwitch> relay_;
    std::shared_ptr<device::PttSwitch> currentRelay() const;
    void closeRelay();
    // Without the app around it (the service on the network) the rig holds its modules
    // in a relay hub of its own: the GPO buttons of the app at the other end switch
    // them, with their delays. Only while the rig is open; closing lets go of them all.
    // Under guardMutex_.
    std::shared_ptr<device::RelayHub> gpoHub_;
    const bool ownRelays_; // no relay factory from outside (tests bring their own)
    std::shared_ptr<device::PttSwitch> makeRelay();
    wire::Value relayGpo(int gpo, bool on);
    mutable std::mutex guardMutex_; // only around the pointer, never around a call
    std::shared_ptr<device::TxGuard> currentGuard() const;
    void replaceGuard(std::shared_ptr<device::TxGuard> next);
    std::shared_ptr<device::TxGuard> newGuard(); // with the PTT timer set live
    // Set by set_ptt_timer; negative: the guard takes ptt_timer_s/watchdog_s from config_.
    std::atomic<double> pttTimerS_{-1.0};
    std::unique_ptr<dsp::RxChain> chain_;
    std::unique_ptr<dsp::Spectrum> spectrum_;
    std::optional<dsp::Sweep> sweep_;
    RxSettings rx_;
    std::map<std::string, int> rxAntenna_;
    std::map<std::string, int> txAntenna_;
    bool tx2_ = false;   // the Pluto has TX2 (2r2t) and transmitting is enabled
    std::mutex txAntennaMutex_; // one switchover at a time
    bool rx2_ = false;   // the Pluto has RX2 (2r2t), queried on open
    int rxAntennaNow_ = 1;
    ScopeSettings scope_;
    std::optional<RxSettings> dataMemo_;
    bool open_ = false;
    double rateHz_ = 0.0;
    double rxLoHz_ = 0.0; // the fixed LO position for QO-100; beacon and beacon view always compute with it
    double txLoHz_ = 0.0;
    std::int64_t freqHz_ = 0;
    std::optional<double> txOffsetHz_; // under mutex_; empty = tx_offset_hz from the configuration
    std::string mode_ = "USB";
    VfoState vfo_;
    std::int64_t vfoA_ = 0;
    std::int64_t vfoB_ = 0;
    // The direct band being received, or nothing for QO-100 (under mutex_);
    // directNow_ is the same for the chain's sources that ask without a lock.
    std::optional<bands::DirectBand> direct_;
    std::atomic<bool> directNow_{false};
    // Beacon correction on (beacon_correction): when off, the beacon is still measured (beacon view,
    // S9 reference, MM beacon), but neither reception nor waterfall is shifted.
    std::atomic<bool> beaconCorrection_{true};
    // Auto-VFO and Auto-RIT (under mutex_); the threads start and end under
    // autotuneThreadMutex_, and are joined outside of mutex_.
    std::unique_ptr<AutotuneRing> autotuneRing_;
    std::shared_ptr<AutoVfoJob> autotuneJob_;
    wire::Value autotuneState_ = [] {
        wire::Value v = wire::Value::map();
        v.set("state", wire::Value::string("idle"));
        return v;
    }();
    std::shared_ptr<AutoRitRun> autoRitRun_;
    wire::Value autoRitState_ = [] {
        wire::Value v = wire::Value::map();
        v.set("active", wire::Value::boolean(false));
        return v;
    }();
    std::mutex autotuneThreadMutex_;
    // Almost a leaf: below it only the I/Q recorder's own lock.
    std::mutex iqMutex_;
    std::unique_ptr<iq::IqWriter> iqWriter_;
    std::unique_ptr<iq::WavIqRecorder> wavRecorder_; // under iqMutex_
    std::unique_ptr<iq::WavIqReader> player_;        // under iqMutex_
    std::string iqNote_;                             // under iqMutex_
    // What was in effect before playback (under mutex_); set while playback runs.
    struct Playback {
        std::int64_t freqHz = 0;
        std::optional<bands::DirectBand> direct;
        double chainLoHz = 0.0;
        double rxLoHz = 0.0;
        double centerHz = 0.0; // of the recording
        double reachHz = 0.0;
    };
    std::optional<Playback> playback_;
    std::thread autoVfoThread_;
    std::thread autoRitThread_;
    std::string describe_;
    std::int64_t txBlock_ = 0;

    // Transmit branch. Lock order: mutex_ before txStreamMutex_ before txPushMutex_;
    // toneMutex_ is a leaf (nothing else is taken while holding it).
    TxSettings tx_;
    std::unique_ptr<dsp::TxChain> txchain_;
    std::mutex txStreamMutex_; // computing through the chain (_tx_strom)
    std::mutex txPushMutex_;   // writing into the TX stream (_tx_push_lock)
    // Whoever wants to restart the TX stream registers here: the TX thread
    // then gives way. Otherwise, when not keyed, it takes txPushMutex_ again in the
    // same breath in which it releases it; on Linux the restart starved
    // this way (mutexes are not fair there).
    std::atomic<int> txPushWanted_{0};
    // Silence blocks the TX thread still pushes at once, without pacing, to fill
    // the kernel buffers after the stream opened. Set on every (re)start.
    std::atomic<int> txPrimeLeft_{0};
    std::optional<device::StreamPlan> txPlan_;
    TxAudioFeed txFeed_{48'000};
    std::mutex toneMutex_;
    std::shared_ptr<dsp::TuneTone> tune_;
    std::shared_ptr<dsp::RogerTone> roger_;
    std::atomic<bool> txOn_{false};   // _tx_an: keyed, the chain is being fed
    std::atomic<std::uint64_t> txWrites_{0}; // blocks to the Pluto, counted by the TX thread
    // Level of the keyed blocks of the current over, for the PTT diagnosis
    // (TX silent after a restart, Hans DL2MDQ, December 2026).
    struct TxLevel {
        std::uint64_t blocks = 0;
        std::uint64_t silent = 0;
        std::uint64_t samples = 0;
        double sumSquares = 0.0;
        double peak = 0.0;
    };
    std::mutex txLevelMutex_;
    TxLevel txLevel_;
    void countTxLevel(const dsp::CVec& block);
    std::string txLevelText();
    void pttDiagnose();
    // Simplex tail: until when reception stays paused after release (under mutex_),
    // and the fraction of an audio sample still missing while paused (DSP thread).
    std::chrono::steady_clock::time_point simplexHoldUntil_{};
    double simplexAudioRest_ = 0.0;
    bool txMuted_ = false;            // _tx: RX audio mute is active (under mutex_)
    std::string txReason_;            // _tx_grund (under mutex_)
    double txPrefillBaseS_ = 0.0;
    std::atomic<std::int64_t> txDeviceGaps_{0}; // written by the underflow thread
    // Asks the Pluto once a second for TX underflows. Its own thread: the register
    // access sometimes waits ~220 ms in the Pluto (measured 17.12.2026), and in the
    // TX thread that wait ran the stream empty.
    std::thread underflowThread_;
    std::thread pttThread_;
    std::mutex pttMutex_;
    std::condition_variable pttWake_;
    bool pttWanted_ = false;
    // Counts every pttOff(): a release followed by a new press while the PTT thread
    // is still keying must not count as "still wanted" (pttMutex_).
    std::uint64_t pttGeneration_ = 0;
    std::thread rogerThread_;
    std::mutex rogerMutex_;
    std::condition_variable rogerWake_;
    std::uint64_t rogerGeneration_ = 0; // every cancel increments it
    // CW on a direct band: after release the PTT stays on for CW_HANG_S.
    std::thread cwHangThread_;
    std::mutex cwHangMutex_;
    std::condition_variable cwHangWake_;
    std::uint64_t cwHangGeneration_ = 0; // every cancel increments it
    bool cwHang_ = false;                // hang time running (under mutex_)
    // CW keying session. Lock order: cwMutex_ before txStreamMutex_, never together with mutex_.
    std::thread cwSessionThread_;
    std::mutex cwMutex_;
    std::condition_variable cwSessionWake_;
    bool cwSession_ = false;    // the key has engaged the PTT
    bool cwChainReady_ = false; // chain freshly keyed: edges go straight in (also under txStreamMutex_)
    std::vector<std::pair<bool, std::chrono::steady_clock::time_point>> cwPending_; // during the lead time
    bool cwDown_ = false;       // what the source reported last
    bool cwArmed_ = true;       // after the dead-man timer only again after a release
    double cwDelay_ = 0.0;      // delay of this session
    std::chrono::steady_clock::time_point cwDownSince_{};
    std::chrono::steady_clock::time_point cwUpAt_{};

    // RADE: receiver in the chain, transmitter before the hand-over (under mutex_).
    std::shared_ptr<dsp::rade::RadeReceiver> radeRx_;
    std::shared_ptr<dsp::rade::RadeTx> radeTx_;
    std::thread radeEndThread_;
    std::mutex radeMutex_;
    std::condition_variable radeWake_;
    std::uint64_t radeGeneration_ = 0; // every cancel increments it
    bool radeEnding_ = false;          // under radeMutex_
    // The catching aid of RADE V2 (rade_catch); receive only, the transmitter stays.
    std::atomic<bool> radeCatch_{false};

    std::atomic<bool> stopping_{false};
    std::thread tuneListenThread_;
    std::atomic<bool> tuneListening_{false};
    std::atomic<bool> tuneListenAbort_{false};
    std::string tuneNote_; // under mutex_: why the last test signal was not sent
    // TX offset calibration: thread, state (under txCalMutex_), capture
    std::thread txCalThread_;
    std::mutex txCalMutex_;
    wire::Value txCalStatus_;
    int txCalRun_ = 0; // under txCalMutex_, 4 bits go out in the frame
    std::atomic<bool> txCalRunning_{false};
    std::atomic<bool> txCalAbort_{false};
    std::atomic<bool> txCalCapturing_{false};
    double txCalCentreHz_ = 0.0;               // under txCalMutex_
    std::unique_ptr<dsp::Nco> txCalNco_;       // under txCalMutex_
    std::unique_ptr<dsp::Decimator> txCalDecim_;
    dsp::CVec txCalIq_;
    // QTOC-Decode: thread, ring and what was read (all under qtocMutex_)
    struct QtocHeard {
        std::string callsign;
        double hz = 0.0;
        double cn0DbHz = 0.0;
        int run = 0;
        double atS = 0.0;
    };
    std::thread qtocThread_;
    std::mutex qtocMutex_;
    std::atomic<bool> qtocDecode_{false};
    double qtocCentreHz_ = 0.0;
    double qtocInRateHz_ = 0.0;
    std::unique_ptr<dsp::Nco> qtocNco_;
    std::unique_ptr<dsp::Decimator> qtocDecim_;
    dsp::CVec qtocIq_;
    std::string qtocRefused_; // the last error of qtocCapture, logged once
    std::vector<QtocHeard> qtocHeard_;
    std::thread rxThread_;
    std::thread dspThread_;
    std::thread txThread_;
    std::string failure_; // under mutex_; empty = all good
    bool sweepSinkFailed_ = false;

    // Raw blocks from the reader thread to the processing thread (ROH_BLOECKE = 8)
    std::mutex rawMutex_;
    std::condition_variable rawReady_;
    std::deque<device::Samples> raw_;
    std::int64_t rawLost_ = 0;

    // Audio of the chain, 16 bit at 48 kHz, at most two seconds
    std::mutex audioMutex_;
    std::condition_variable audioReady_;
    struct AudioQueue {
        std::deque<std::string> parts;
        std::size_t bytes = 0;
        bool withoutVolume = false; // StyXmtr itself: the audio output applies AF gain
    };
    std::map<int, AudioQueue> audioQueues_; // per reader; 0 is created on the first read_audio
    dsp::VolumeStage guestVolume_;          // AF gain for the readers with volume (audio thread)
    int nextAudioQueue_ = 1;
    std::int64_t audioLost_ = 0;

    // Beacon. The tracker has its own locks; beacon view, gliding and S9 under mutex_.
    std::shared_ptr<dsp::BeaconTracker> tracker_;
    std::thread beaconThread_;
    std::int64_t iqIndex_ = 0; // position of the next block in the device's stream
    dsp::BeaconGlide glide_;
    std::unique_ptr<dsp::Spectrum> beaconView_;
    std::optional<std::pair<dsp::Sweep, double>> beaconSweep_; // view and its offset
    int beaconViewCount_ = 0;
    std::chrono::steady_clock::time_point beaconViewAsked_{};
    std::optional<std::pair<double, bool>> pin_; // remembered pinning
    // The loop's track as the main chain gets it, handed to the auxiliary chains (under mutex_).
    dsp::RxChain::PllTrackSource pllSource_;
    // Up to four further chains on the same blocks (aux_receivers.h); has its own locks.
    std::unique_ptr<AuxReceivers> aux_;
    // The I/Q stream for other programs (iq_stream.h); has its own locks.
    IqStreams iqStreams_;
    std::optional<double> rxLoFollowSince_; // since when the LO should move (steady seconds)
    // The multimedia beacon: the receiver per opened device, the content
    // across device changes (like _mm_content in Python).
    std::shared_ptr<dsp::mmbeacon::Receiver> mmReceiver_;
    std::shared_ptr<dsp::mmcontent::BeaconContent> mmContent_;
    std::optional<double> s9Smooth_;
    std::optional<double> s9Held_;
    // The gain for the level reference without beacon: tracked by gainNow() and
    // applyGain(), so that withS9 under mutex_ does not query the device.
    std::atomic<double> levelGainDb_{0.0};
    std::optional<double> directS9Dbfs() const; // under mutex_
    std::chrono::steady_clock::time_point s9Time_{};
};

} // namespace styxmtr::rig
