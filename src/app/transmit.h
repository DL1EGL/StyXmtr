// The transmit section of the user interface: PTT, tuning aid, settings, meters,
// microphone, VOX and voice keyer.
//
// Transmitting only works if StyXmtr was started with --allow-tx - otherwise
// the section is visible but locked, and the rig rejects set_ptt.
//
// Threads: the microphone delivers chunks of 20 ms in its own thread
// (AudioIn). Level, voice keyer, VOX and passing on to the rig (write_tx, on
// the network without acknowledgement) run there. PTT requests from this thread
// go through the event loop, so that only one thread keys the rig. The user
// interface reads the settings in step with Radio::poll.
#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "app/audio_in.h"
#include "app/audio_out.h"
#include "dsp/mic_denoiser.h"
#include "dsp/mic_eq.h"
#include "dsp/upconv.h"

#include <optional>
#include "app/recorder.h"
#include "app/rig_client.h"
#include "app/voice_keyer.h"
#include "dsp/vox.h"

namespace styxmtr::app {

class Transmit : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Transmit kommt aus Radio")

    Q_PROPERTY(bool allowed READ allowed NOTIFY allowedChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool ptt READ ptt NOTIFY pttChanged)
    // On the air: the own PTT, or the rig keyed by something else (QTOC, a test
    // signal), as the last poll saw it. On Air and the red PTT button follow this.
    Q_PROPERTY(bool onAir READ onAir NOTIFY onAirChanged)
    // After releasing the PTT the rig stays keyed for the roger peep or the CW-ID:
    // "roger" or "cw_id" until it falls back to receive, otherwise empty. The PTT
    // button names it, so nobody wonders why it still transmits (author, 19 Dec 2026).
    Q_PROPERTY(QString pttTail READ pttTail NOTIFY pttTailChanged)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    Q_PROPERTY(QVariantMap meter READ meter NOTIFY meterChanged)
    Q_PROPERTY(double micLevelDbfs READ micLevelDbfs NOTIFY meterChanged)
    Q_PROPERTY(double micGainDb READ micGainDb WRITE setMicGainDb NOTIFY micChanged)
    Q_PROPERTY(QString micDevice READ micDevice NOTIFY micChanged)
    // The chosen microphone is missing (empty = all good); transmitting is then locked.
    Q_PROPERTY(QString micMissing READ micMissing NOTIFY micChanged)
    // Like LogRunner's audio assignment: +20 dB before the EQ, then the equalizer
    // (low cut and eleven bands), then the gain. Saved in QSettings mic/.
    Q_PROPERTY(bool micBoost READ micBoost WRITE setMicBoost NOTIFY micChanged)
    // Mic Mute: microphone and voice keyer go out as silence, the VOX hears
    // nothing. Deliberately not saved: after startup the microphone is open.
    Q_PROPERTY(bool micMuted READ micMuted WRITE setMicMuted NOTIFY micChanged)
    // Mic NR: remove noise at the microphone (GTCRN, dsp/mic_denoiser), after
    // the +20 dB, before EQ, level and VOX; saved per AF set. It pauses on receive
    // unless Monitor needs it or the microphone reaches the VOX threshold
    // (onChunk). micNrNote says why it does not work (empty = works or never tried).
    Q_PROPERTY(bool micNr READ micNr WRITE setMicNr NOTIFY micChanged)
    Q_PROPERTY(QString micNrNote READ micNrNote NOTIFY micChanged)
    // Monitor: listen to the microphone after Mic NR, EQ and gain on the speaker,
    // without transmitting. Deliberately not saved (feedback through the speaker):
    // after startup the monitor is off.
    Q_PROPERTY(bool micMonitor READ micMonitor WRITE setMicMonitor NOTIFY micChanged)
    Q_PROPERTY(bool eqOn READ eqOn WRITE setEqOn NOTIFY eqChanged)
    Q_PROPERTY(int eqLowCut READ eqLowCut WRITE setEqLowCut NOTIFY eqChanged)
    Q_PROPERTY(QVariantList eqGains READ eqGains NOTIFY eqChanged)
    Q_PROPERTY(QVariantList eqBands READ eqBands CONSTANT)
    // Saved curves (low cut and bands) under a name, like LogRunner's console.
    Q_PROPERTY(QStringList eqPresets READ eqPresets NOTIFY eqPresetsChanged)
    // The preset whose curve currently applies (empty = changed by hand or none);
    // remembered across restarts.
    Q_PROPERTY(QString eqPreset READ eqPreset NOTIFY eqChanged)
    Q_PROPERTY(bool vox READ vox WRITE setVox NOTIFY voxChanged)
    Q_PROPERTY(double voxThresholdDbfs READ voxThresholdDbfs WRITE setVoxThresholdDbfs NOTIFY voxChanged)
    // VOX delay like LogRunner's VOX DELAY: how long the PTT holds after the last sound (0-2 s).
    Q_PROPERTY(double voxDelayS READ voxDelayS WRITE setVoxDelayS NOTIFY voxChanged)
    // Anti-VOX like LogRunner's ANTI VOX (0-100 %, 0 = off): the speaker as the
    // comparison. The microphone must overpower the receive audio, the more so the
    // higher the value (-20 dB at 1 %, +10 dB at 100 %).
    Q_PROPERTY(int antiVoxLevel READ antiVoxLevel WRITE setAntiVoxLevel NOTIFY voxChanged)
    Q_PROPERTY(bool antiVox READ antiVox NOTIFY voxChanged)
    Q_PROPERTY(QVariantMap keyer READ keyer NOTIFY keyerChanged)
    Q_PROPERTY(QString note READ note NOTIFY noteChanged)

public:
    Transmit(bool allowed, bool nullAudio, bool noAudio, QObject* parent = nullptr);
    ~Transmit() override;

    // From Radio: attach after connecting, detach before disconnecting.
    // `speaker`: the speaker for the anti-VOX (may be missing).
    void attach(RigClient* client, AudioOut* speaker = nullptr);
    // Change the microphone (empty = system default) and open it while attached, also
    // when none is open (the previous one was missing).
    void setMicDeviceName(const std::string& name);
    std::string wantedMicName() const { return micWanted_; }
    // The open microphone has vanished (unplugged): release the own PTT at once,
    // otherwise silence would go out (requested by the author, 16 Dec 2026).
    void micLost();
    // Open the microphone again after the list of sound cards changed (only while
    // attached). If the chosen one is still missing, transmitting stays locked.
    void reopenMic();
    // The speaker is being reopened: detach first, then attach the new one.
    void detachSpeaker() { speaker_ = nullptr; }
    void attachSpeaker(AudioOut* speaker) { speaker_ = speaker; }
    void detach();
    // USB-D/LSB-D: the input goes out unchanged - without +20 dB, equalizer,
    // gain, Mic Mute, VOX and voice keyer.
    void setDataMode(bool on);
    // A finished signal instead of the input (digital SSTV), 16 kHz, data modes only.
    // Keys by itself and releases at the end, both without a roger beep. It runs on a
    // clock of its own, so it needs no microphone; until the end the input is shut
    // out. PTT by the operator, leaving the data mode and stopTone() break it off.
    // False if the rig refuses, note() then says why. toneEnded() follows always.
    bool playTone(std::vector<std::int16_t> pcm);
    void stopTone();
    bool toneActive() const { return toneActive_; }
    // Seconds of it that are on the air so far.
    double toneSeconds() const { return toneSeconds_; }
    // Audio from a network client (TCI) instead of the input. Like playTone: keys by
    // itself, needs no microphone, releases without a roger beep. False if somebody
    // is already transmitting or the rig refuses, note() then says why. The PTT of the
    // operator, the PTT timer and stopStream() end it; streamEnded() follows always.
    bool startStream();
    void stopStream();
    bool streamActive() const { return streamActive_; }
    // The next piece of the stream, from any thread; dropped while no stream is active.
    void streamAudio(const std::vector<std::int16_t>& chunk, int rateHz);
    // Whether the rig really transmits the stream by now. Asks the rig until it does,
    // so on the network a call may take a moment. From any thread.
    bool streamOnAir();
    // Seconds of transmit audio waiting in the rig, below 0 if unknown (on the
    // network: the question would hold up the stream). From any thread.
    double streamPendingS();
    // Fixed level of the data path in dB, instead of the controls of the AF set.
    void setDataGainDb(double db) { dataGain_ = std::pow(10.0, db / 20.0); }
    double dataGain() const { return dataGain_; }
    // Recording: Play transmits a file along the voice keyer's path.
    void setRecorder(Recorder* recorder) { recorder_ = recorder; }
    bool keyerActive() const { return keyer_->active(); }
    // For tests: process a microphone chunk as if it came from the microphone.
    void feedMic(const std::vector<std::int16_t>& chunk) { onChunk(chunk); }
    bool dataMode() const { return dataMode_; }
    // In step with Radio::poll (event loop).
    void poll(int count);

    bool allowed() const { return allowed_; }
    // Only without a rig: a radio that is a receiver never transmits, and its
    // microphone stays closed.
    void setAllowed(bool allowed, bool receiver);
    bool available() const { return available_; }
    bool ptt() const { return ptt_; }
    // Whether the rig was transmitting at the last poll - also still during the roger beep.
    bool rigKeyed() const { return rigKeyed_; }
    bool onAir() const { return ptt_ || rigKeyed_; }
    QString pttTail() const { return pttTail_; }
    QVariantMap settings() const { return settings_; }
    QVariantMap meter() const { return meter_; }
    double micLevelDbfs() const { return micLevel_; }
    double micGainDb() const { return micGainDb_; }
    void setMicGainDb(double db);
    QString micDevice() const;
    QString micMissing() const { return micMissing_; }
    bool micBoost() const { return micBoost_; }
    bool micMuted() const { return micMuted_; }
    void setMicMuted(bool on);
    void setMicBoost(bool on);
    bool micNr() const { return micNr_; }
    QString micNrNote() const { return micNrNote_; }
    void setMicNr(bool on);
    bool micMonitor() const { return micMonitor_; }
    void setMicMonitor(bool on);
    bool eqOn() const { return eqOn_; }
    void setEqOn(bool on);
    int eqLowCut() const { return eqCurve_.lowCut; }
    void setEqLowCut(int hz);
    QVariantList eqGains() const;
    QVariantList eqBands() const;
    // Set one band (dB, +-12) and all bands to 0 dB.
    Q_INVOKABLE void setEqGain(int band, double db);
    Q_INVOKABLE void eqFlat();
    QStringList eqPresets() const;
    QString eqPreset() const { return eqPreset_; }
    // Store the current curve under `name` (overwrites), load it again, delete it.
    Q_INVOKABLE bool saveEqPreset(const QString& name);
    Q_INVOKABLE bool loadEqPreset(const QString& name);
    Q_INVOKABLE void deleteEqPreset(const QString& name);
    bool vox() const { return voxOn_; }
    void setVox(bool on);
    double voxThresholdDbfs() const { return voxThreshold_; }
    void setVoxThresholdDbfs(double db);
    double voxDelayS() const { return voxDelay_; }
    void setVoxDelayS(double seconds);
    int antiVoxLevel() const { return antiVoxLevel_; }
    void setAntiVoxLevel(int percent);
    bool antiVox() const { return antiVoxLevel_ > 0; }
    QVariantMap keyer() const;
    QString note() const { return note_; }

public:
    // Re-read after a band change: the antenna selection (antenna) applies per band.
    void refreshAfterBand() { refreshSettings(); }
    // CW key: pass an edge that happened ageUs microseconds ago to the rig.
    // Empty means: it worked, otherwise the reason. From any thread.
    std::string cwKey(bool down, std::int64_t ageUs);
    // Network buffer of the CW key: applies only on the network (RemoteRig).
    void setCwNetBufferMs(int ms) { cwNetBufferMs_ = ms; }
    // CW ID: the callsign and speed it sends (station callsign, WPM of the CW
    // key); to the rig now and on every connection, not stored here.
    void setCwIdSource(const QString& callsign, int wpm);

public Q_SLOTS:
    void setPtt(bool on);
    void toggleTune();
    // One button per signal: off if Tune is already running with this signal;
    // otherwise this signal and Tune on - only one ever transmits.
    void toggleTuneSignal(const QString& signal);
    void setTx(const QString& key, const QVariant& value);
    // AF sets: everything in the Audio section applies per set. On a switch the
    // values are stored with the old set and those of the new one are fetched; a
    // set that has never been used starts with the current values.
    void switchAudioSet(int from, int to);
    void keyerRecord(int slot);
    void keyerPlay(int slot);
    void keyerOptions(bool repeat, double pauseS);

Q_SIGNALS:
    void allowedChanged();
    void availableChanged();
    void pttChanged();
    void onAirChanged();
    void pttTailChanged();
    void settingsChanged();
    void meterChanged();
    void micChanged();
    void voxChanged();
    void keyerChanged();
    void eqChanged();
    void eqPresetsChanged();
    void noteChanged();
    // complete: played to the end; otherwise it was broken off.
    void toneEnded(bool complete);
    void streamEnded();

private:
    void onChunk(const std::vector<std::int16_t>& chunk);
    // Whether the unfiltered microphone is loud enough to key the VOX.
    bool voxMayKey(dsp::FVec audio, double gain);
    void onDataChunk(const std::vector<std::int16_t>& chunk);
    void applyPtt(bool on, bool fromUser, bool withRoger = true);
    bool writePcm(const std::vector<std::int16_t>& chunk, int rateHz = AudioIn::kRateHz);
    void toneLoop(std::uint64_t run);
    void toneFinished(std::uint64_t run, bool complete);
    void setNote(const QString& text);
    void refreshSettings();
    void startMic();
    void rebuildEq(); // after every change: new filter chain, saved
    void applyMicNr(bool on); // Mic NR on (fresh, without history) or off
    void setEqPreset(const QString& name); // applies to the curve as it is now
    // The curve of a saved preset (Flat: flat); nullopt = does not exist.
    std::optional<dsp::MicEqCurve> presetCurve(const QString& name) const;
    void restoreTx(); // saved set_tx values after connecting

    bool allowed_; // read by the audio threads only while a rig is attached
    bool receiver_ = false; // the radio in use is a receiver, likewise
    QString lockedReason() const; // why available_ is false
    const bool nullAudio_;
    const bool noAudio_;
    std::mutex clientMutex_;
    RigClient* client_ = nullptr; // under clientMutex_ for the microphone thread
    std::atomic<int> cwNetBufferMs_{150};
    QString cwIdText_;
    int cwIdWpm_ = 20;
    void sendCwIdSource();
    std::unique_ptr<AudioIn> mic_;
    std::string micWanted_;
    QString micMissing_;
    std::atomic<AudioOut*> speaker_{nullptr}; // for the anti-VOX
    std::atomic<int> antiVoxLevel_{10}; // 10 % corresponds to the former fixed isolation
    std::unique_ptr<VoiceKeyer> keyer_;
    std::atomic<Recorder*> recorder_{nullptr};
    std::mutex voxMutex_;
    std::unique_ptr<dsp::Vox> voxDsp_;
    std::atomic<bool> voxOn_{false};
    std::atomic<bool> voxKeyed_{false};
    double voxThreshold_ = -35.0;
    double voxDelay_ = 0.6;
    std::atomic<bool> pttWanted_{false}; // applies to passing on the audio
    std::atomic<double> micGainDb_{0.0};
    std::atomic<bool> micBoost_{false};
    std::atomic<bool> micMuted_{false};
    std::atomic<bool> dataMode_{false};
    std::atomic<double> dataGain_{1.0};
    bool eqOn_ = false;
    dsp::MicEqCurve eqCurve_;
    QString eqPreset_;          // empty = no preset applies
    dsp::MicEqCurve presetCurve_; // the curve when eqPreset_ was set
    std::mutex eqMutex_;
    std::unique_ptr<dsp::MicEqualizer> eq_; // under eqMutex_, null = off or flat
    // The same curve for the unfiltered microphone, see voxMayKey(); under eqMutex_.
    std::unique_ptr<dsp::MicEqualizer> probeEq_;
    bool micNr_ = false;
    QString micNrNote_;
    std::mutex nrMutex_;
    std::unique_ptr<dsp::mic_nr::MicDenoiser> nr_; // under nrMutex_, null = off
    std::size_t nrHoldLeft_ = 0; // samples, only in the microphone thread
    std::atomic<bool> micMonitor_{false};
    std::unique_ptr<dsp::Interpolator> monitorUp_; // 16 -> 48 kHz, only in the microphone thread
    std::atomic<double> micLevelRaw_{-120.0};
    std::thread toneThread_;
    std::vector<std::int16_t> tone_; // the thread's while it runs
    std::mutex toneMutex_;
    std::condition_variable toneWake_;
    bool toneStop_ = false;       // under toneMutex_
    std::uint64_t toneRun_ = 0;   // event loop: an ending reported late is dropped
    std::atomic<bool> toneActive_{false};
    std::atomic<bool> toneKeyed_{false}; // the rig has been seen transmitting
    std::atomic<double> toneSeconds_{0.0};
    std::atomic<bool> streamActive_{false};
    std::atomic<bool> streamKeyed_{false}; // the rig has been seen transmitting
    bool available_ = false;
    bool ptt_ = false;
    bool rigKeyed_ = false;
    QString pttTail_;
    void setPttTail(const QString& tail);
    QVariantMap settings_;
    QVariantMap meter_;
    double micLevel_ = -120.0;
    QString note_;
};

} // namespace styxmtr::app
