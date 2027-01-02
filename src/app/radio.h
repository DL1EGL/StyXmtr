// The rig as the user interface sees it: properties and commands for QML.
//
// Radio holds the RigClient and the audio output. It queries the rig only from the
// GUI thread - except when opening, which runs in its own thread because it can
// take seconds on the device. Waterfall lines come in from the rig's processing
// thread through a small queue; nobody polls for them.
#pragma once

#include <QHash>
#include <QList>
#include <QPair>
#include <QObject>
#include <QStringList>
#include <QThread>
#include <QTimer>

#include <array>
#include <limits>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "app/radio_profiles.h"
#include "app/audio_out.h"
#include "app/audio_watch.h"
#include "app/hsmodem_feed.h"
#include "app/rig_client.h"
#include "app/console.h"
#include "app/cw_keyer_input.h"
#include "app/cw_paddle_input.h"
#include "app/foot_switch.h"
#include "app/midi.h"
#include "app/rigctld.h"
#include "app/tci_server.h"
#include "app/reporter.h"
#include "app/rig_mirror.h"
#include "app/share_host.h"
#include "rig/hub.h"

namespace styxmtr::service {
class Server;
}
#include "app/transmit.h"
#include "core/relay_channels.h"
#include "device/relay_hub.h"
#include "device/safety.h"
#include "app/iq_recorder.h"
#include "app/alt_modem.h"
#include "app/aux_cables.h"
#include "app/hamdrm.h"
#include "app/transcriber.h"
#include "app/cw_reader.h"
#include "app/update_check.h"
#include "app/link_check.h"
#include <QElapsedTimer>

class TstApp; // the tests

namespace styxmtr::app {

class Radio : public QObject {
    Q_OBJECT
    friend class ::TstApp; // breaks a query off in the middle, which cannot be timed from outside
    QML_ELEMENT
    QML_UNCREATABLE("Radio kommt aus main.cpp")

    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorTextChanged)
    Q_PROPERTY(QString describe READ describe NOTIFY connectedChanged)
    Q_PROPERTY(QString uri READ uri NOTIFY targetChanged)
    // Empty: the core computes here. Otherwise "host[:port]" of a PlutoTRX service.
    Q_PROPERTY(QString remoteAddress READ remoteAddress NOTIFY targetChanged)
    Q_PROPERTY(QString savedAddress READ savedAddress NOTIFY targetChanged)
    // Pluto at this PC: the remembered address (e.g. ip:192.168.2.1), and whether it currently applies.
    Q_PROPERTY(QString savedLocalUri READ savedLocalUri NOTIFY targetChanged)
    Q_PROPERTY(bool localDevice READ localDevice NOTIFY targetChanged)
    Q_PROPERTY(QString savedToken READ savedToken NOTIFY targetChanged)
    Q_PROPERTY(QString serviceVersion READ serviceVersion NOTIFY connectedChanged)
    // The radios defined in Settings > Radio: [{ id, name }], and the one in use
    // with everything the page shows (radio_selector.cpp).
    Q_PROPERTY(QVariantList radios READ radios NOTIFY radiosChanged)
    Q_PROPERTY(QVariantMap activeRadio READ activeRadio NOTIFY radiosChanged)
    // The radio in use is a receiver: the user interface shows nothing for transmitting.
    // Not with --no-tx, there it stays visible and locked.
    Q_PROPERTY(bool receiveOnly READ receiveOnly NOTIFY radiosChanged)
    Q_PROPERTY(bool hearsNoOwnSignal READ hearsNoOwnSignal NOTIFY radiosChanged)
    // The check of the PTT pin (Pluto Plus): possible as the radio is set, running, and
    // how the last one ended (neither good nor a text: none yet).
    Q_PROPERTY(bool pttCheckPossible READ pttCheckPossible NOTIFY radiosChanged)
    Q_PROPERTY(bool pttChecking READ pttChecking NOTIFY pttCheckChanged)
    Q_PROPERTY(bool pttCheckGood READ pttCheckGood NOTIFY pttCheckChanged)
    Q_PROPERTY(QString pttCheckText READ pttCheckText NOTIFY pttCheckChanged)
    Q_PROPERTY(QStringList radioModels READ radioModels CONSTANT)

    Q_PROPERTY(double frequencyHz READ frequencyHz NOTIFY stateChanged)
    Q_PROPERTY(double txFrequencyHz READ txFrequencyHz NOTIFY stateChanged)
    Q_PROPERTY(QString mode READ mode NOTIFY stateChanged)
    Q_PROPERTY(QStringList modes READ modes NOTIFY targetChanged)
    Q_PROPERTY(double tuningLowHz READ tuningLowHz NOTIFY stateChanged)
    Q_PROPERTY(double tuningHighHz READ tuningHighHz NOTIFY stateChanged)
    Q_PROPERTY(int stepHz READ stepHz WRITE setStepHz NOTIFY stepHzChanged)
    // Maximum power (dBm) as in PlutoTRX: the limit and 100 % of power and
    // Tune PWR. Empty (invalid) = as in the configuration. Applies when opening.
    Q_PROPERTY(QVariant powerMaxDbm READ powerMaxDbm WRITE setPowerMaxDbm NOTIFY powerMaxDbmChanged)
    // TX buffer (ms, tx_buffer_ms): reserve in the TX stream to the Pluto. More helps
    // against gaps over WLAN. Empty (invalid) = as in the configuration
    // (configTxBufferMs). Applies on the next open.
    Q_PROPERTY(QVariant txBufferMs READ txBufferMs WRITE setTxBufferMs NOTIFY txBufferMsChanged)
    Q_PROPERTY(double configTxBufferMs READ configTxBufferMs CONSTANT)
    // Sample rate (Hz, rx_ and tx_sample_rate_hz), one of the steps from
    // sampleRateChoices. Empty (invalid) = as in the configuration. Applies on
    // the next open.
    Q_PROPERTY(QVariant sampleRateHz READ sampleRateHz WRITE setSampleRateHz NOTIFY sampleRateHzChanged)
    Q_PROPERTY(double configSampleRateHz READ configSampleRateHz CONSTANT)
    Q_PROPERTY(QVariantList sampleRateChoices READ sampleRateChoices NOTIFY radiosChanged)
    // IO control (settings): the USB relay modules with a CH340 or an ATtiny45, those
    // plugged in and those in use. Per module {key ("ch340:COM7"), kind ("CH340",
    // "TINY45"), id (port or serial, empty = unreadable), found, enabled, fixedCount,
    // channels: per relay {event ("ptt", "connect", "gpo1" to "gpo8"), delayMs, minMs,
    // maxMs}}. Any number of them at once. PTT and CONNECT apply on the next open and only
    // when computing here (on the network the service does the keying), the GPOs always.
    Q_PROPERTY(QVariantList pttRelays READ pttRelays NOTIFY pttRelayChanged)
    // The buttons GPO 1 to GPO 8: {number, name (the operator's own, empty = "GPO 1"),
    // on, assigned (a relay follows it)}. All off at the start; independent of the Pluto.
    Q_PROPERTY(QVariantList gpos READ gpos NOTIFY gpoChanged)
    // Bands and converters as in PlutoTRX (settings, Radio): the RX
    // converter of QO-100, i.e. the LNB oscillator in MHz. Empty (invalid) =
    // as in the configuration (configLnbMhz). Applies on the next open.
    Q_PROPERTY(QVariant lnbMhz READ lnbMhz WRITE setLnbMhz NOTIFY stationChanged)
    Q_PROPERTY(double configLnbMhz READ configLnbMhz CONSTANT)
    // The TX converter of QO-100: oscillator of an external up-converter in MHz.
    // Empty (invalid) = none, the Pluto transmits on 2400 MHz itself.
    Q_PROPERTY(QVariant txConverterMhz READ txConverterMhz WRITE setTxConverterMhz NOTIFY stationChanged)
    // Offset compensation (as in SDR Console): a fixed correction for receive
    // and transmit in Hz, each with a checkbox. Applies on the next open; a
    // standing connection is rebuilt for it.
    Q_PROPERTY(bool rxOffsetOn READ rxOffsetOn WRITE setRxOffsetOn NOTIFY stationChanged)
    Q_PROPERTY(int rxOffsetHz READ rxOffsetHz WRITE setRxOffsetHz NOTIFY stationChanged)
    Q_PROPERTY(bool txOffsetOn READ txOffsetOn WRITE setTxOffsetOn NOTIFY stationChanged)
    Q_PROPERTY(int txOffsetHz READ txOffsetHz WRITE setTxOffsetHz NOTIFY stationChanged)
    // Beacon correction: on by default; off for GPS-locked stations.
    Q_PROPERTY(bool beaconCorrection READ beaconCorrection WRITE setBeaconCorrection NOTIFY stationChanged)
    // Clock correction in ppm (xo_correction): while connected and nothing is
    // waiting to be written, the value in the Pluto, else the remembered one.
    // Setting it writes it on the next open (a standing connection is rebuilt).
    // xoApply writes the remembered value on every open. xoState: {known,
    // plutoHz, plutoPpm, nominalMhz, external, pending}.
    Q_PROPERTY(QVariant xoPpm READ xoPpm WRITE setXoPpm NOTIFY xoChanged)
    Q_PROPERTY(bool xoApply READ xoApply WRITE setXoApply NOTIFY xoChanged)
    Q_PROPERTY(QVariantMap xoState READ xoState NOTIFY xoChanged)
    // Maximum transmit time in minutes (0 to 10) for foot switch, MIDI and
    // console, holding and latching; 0 = none of their own, only the TX guard.
    Q_PROPERTY(int pttMaxMinutes READ pttMaxMinutes WRITE setPttMaxMinutes NOTIFY stationChanged)
    // 2R2T mode: off by default, then RX1 and TX1 without antenna selection.
    Q_PROPERTY(bool mode2r2t READ mode2r2t WRITE setMode2r2t NOTIFY stationChanged)
    // Receive calibration as in PlutoTRX: running, progress (last line), report
    // {gain_db, noise_dbfs_per_hz, scatter_db, notes, usable}, error, applied
    // (true after applying), saved {gain_db, noise_dbfs_per_hz, rate_hz, when}.
    Q_PROPERTY(QVariantMap calibration READ calibration NOTIFY calibrationChanged)
    // TX offset calibration: the job's state in the rig (tx_calibrate_status),
    // plus applied (the suggested offset was taken over).
    Q_PROPERTY(QVariantMap txCalibration READ txCalibration NOTIFY txCalibrationChanged)
    // QTOC-Decode: reads other stations' QTOC frames on the receive frequency
    // (remembered, tune/qtoc_decode). qtocHeard: what was read in the last
    // 5 s, [{callsign, hz (signal centre), dial_hz (the station's dial
    // frequency), cn0_db_hz}], for the marks above the band scope.
    Q_PROPERTY(bool qtocDecode READ qtocDecode NOTIFY qtocChanged)
    Q_PROPERTY(QVariantList qtocHeard READ qtocHeard NOTIFY qtocChanged)
    // The callsign typed in the settings (station/callsign), and the one the
    // measuring frame carries: typed, else configuration, else registration.
    Q_PROPERTY(QString stationCallsign READ stationCallsign NOTIFY callsignChanged)
    Q_PROPERTY(QString txCallsign READ txCallsign NOTIFY callsignChanged)

    Q_PROPERTY(QVariantMap rx READ rx NOTIFY rxChanged)
    Q_PROPERTY(QVariantMap scope READ scope NOTIFY scopeChanged)

    Q_PROPERTY(double levelDbfs READ levelDbfs NOTIFY meterChanged)
    // VU AF: receive audio at the sound card in dBFS (-120 = silent or no audio).
    Q_PROPERTY(double afLevelDbfs READ afLevelDbfs NOTIFY meterChanged)
    Q_PROPERTY(double snrDb READ snrDb NOTIFY meterChanged)
    Q_PROPERTY(QVariantMap status READ status NOTIFY statusChanged)
    // Does the full sample rate arrive? {slow, measured_hz, wanted_hz}
    Q_PROPERTY(QVariantMap link READ link NOTIFY linkChanged)
    // Beacon: beacon_status and s_meter of the rig; empty as long as
    // nothing is there or the remote end does not know the beacon.
    Q_PROPERTY(QVariantMap beacon READ beacon NOTIFY beaconChanged)
    // VFO A/B, split, RIT, XIT and the band, auto VFO and auto RIT.
    Q_PROPERTY(QVariantMap vfo READ vfo NOTIFY vfoChanged)
    Q_PROPERTY(QVariantMap band READ band NOTIFY vfoChanged)
    Q_PROPERTY(QVariantMap autoVfo READ autoVfo NOTIFY vfoChanged)
    Q_PROPERTY(QVariantMap autoRit READ autoRit NOTIFY vfoChanged)
    // The rigctld output for WSJT-X and FreeDV: running, port, clients, error.
    Q_PROPERTY(QVariantMap rigctld READ rigctld NOTIFY rigctldChanged)
    // The TCI server for WSJT-X and others, control and audio: running, port, clients, error.
    Q_PROPERTY(QVariantMap tci READ tci NOTIFY tciChanged)
    // Sharing the rig: LogRunner connects to it with process = "net".
    // enabled, running, host, port, token, sessions, ptt_owner, error.
    Q_PROPERTY(QVariantMap share READ share NOTIFY shareChanged)
    // Registration: mode, usable, expires, days_left, callsign,
    // holder, problem, remind - plus register_url, download_url, version.
    Q_PROPERTY(QVariantMap registration READ registration NOTIFY registrationChanged)
    Q_PROPERTY(QVariantMap sMeter READ sMeter NOTIFY meterChanged)
    // The text of the middle beacon: beacon_text of the rig.
    Q_PROPERTY(QVariantMap beaconText READ beaconText NOTIFY beaconChanged)
    // The multimedia beacon: multimedia_beacon of the rig.
    Q_PROPERTY(QVariantMap multimedia READ multimedia NOTIFY beaconChanged)
    // RADE: rade_status of the rig - active, sync, snr_db, freq_offset_hz.
    Q_PROPERTY(QVariantMap rade READ rade NOTIFY meterChanged)
    // RADE V2: the callsigns received, oldest first, [{utc, frequencyHz (the
    // station's dial frequency), callsign}]; a new line for another callsign
    // or a new over. rade.recent holds those of the last 30 s for the marks.
    Q_PROPERTY(QVariantList radeHeard READ radeHeard NOTIFY radeHeardChanged)
    // The calling frequency itself, for the FreeDV marker above the waterfall.
    Q_PROPERTY(double radeCallingHz READ radeCallingHz CONSTANT)
    // RADE V2: one jump of the reception by 60 Hz towards a signal that is too far off.
    Q_PROPERTY(bool radeCatch READ radeCatch WRITE setRadeCatch NOTIFY radeCatchChanged)
    // Where the signals of the digital modes have to lie to be decoded, for the guide
    // lines of the fine tuning view: [{key, lowHz, highHz, reachHz}] in audio
    // frequency (dsp/catch_range.h). RADE V2 reaches further with the catching aid.
    Q_PROPERTY(QVariantList digitalGuides READ digitalGuides NOTIFY radeCatchChanged)
    // RADE and RADE V2 on the whole NB transponder instead of only in the DIGI
    // segment, off by default.
    Q_PROPERTY(bool radeWholeNb READ radeWholeNb WRITE setRadeWholeNb NOTIFY radeWholeNbChanged)
    // The mode follows the band plan (core/bandplan.h), off by default.
    Q_PROPERTY(bool followBandplan READ followBandplan WRITE setFollowBandplan NOTIFY followBandplanChanged)
    // Detail view (IF around the VFO, AF) and beacon view, only while wanted.
    Q_PROPERTY(QVariantMap detailView READ detailView NOTIFY viewsChanged)
    Q_PROPERTY(QVariantMap beaconView READ beaconView NOTIFY viewsChanged)
    // The memory receive windows: one entry per auxiliary receiver of the rig
    // (aux_status), an open one with "view", the IF half of its detail view.
    // auxAvailable: the rig offers them (not LogRunner's Python service).
    Q_PROPERTY(QVariantList auxSlots READ auxSlots NOTIFY auxChanged)
    Q_PROPERTY(bool auxAvailable READ auxAvailable NOTIFY connectedChanged)
    // Which auxiliary receiver the speaker plays instead of the main receiver,
    // -1 = the main receiver. Never in the data modes (the sound card goes to
    // the data program there).
    Q_PROPERTY(int auxListening READ auxListening NOTIFY auxListeningChanged)

    // The transmit section: PTT, positions, microphone, VOX, voice keyer.
    Q_PROPERTY(styxmtr::app::Transmit* transmit READ transmit CONSTANT)
    // Recording: record receive audio, transmit recordings.
    Q_PROPERTY(styxmtr::app::Recorder* recorder READ recorder CONSTANT)
    Q_PROPERTY(styxmtr::app::IqRecorder* iqRecorder READ iqRecorder CONSTANT)
    Q_PROPERTY(styxmtr::app::Transcriber* transcriber READ transcriber CONSTANT)
    Q_PROPERTY(styxmtr::app::CwReader* cwReader READ cwReader CONSTANT)
    Q_PROPERTY(styxmtr::app::HamDrm* hamdrm READ hamdrm CONSTANT)
    Q_PROPERTY(styxmtr::app::AltModem* altModem READ altModem CONSTANT)
    // New version on GitHub: check, notice, download.
    Q_PROPERTY(styxmtr::app::UpdateCheck* updates READ updates CONSTANT)
    // MIDI controller: input, learning, assignments.
    Q_PROPERTY(styxmtr::app::Midi* midi READ midi CONSTANT)
    // MX Creative Console without the Logitech software.
    Q_PROPERTY(styxmtr::app::Console* console READ console CONSTANT)
    // Foot switch as PTT on CTS/DSR/DCD of an FTDI adapter.
    Q_PROPERTY(styxmtr::app::FootSwitch* footSwitch READ footSwitch CONSTANT)
    // The state of the rig on rigmirror.de: pairing, switch, what is released.
    Q_PROPERTY(styxmtr::app::RigMirror* rigMirror READ rigMirror CONSTANT)
    // The StyXmtr-Reporter: who listens where on QO-100.
    Q_PROPERTY(styxmtr::app::Reporter* reporter READ reporter CONSTANT)
    Q_PROPERTY(styxmtr::app::CwKeyerInput* cwKeyer READ cwKeyer CONSTANT)
    Q_PROPERTY(styxmtr::app::CwPaddleInput* cwPaddle READ cwPaddle CONSTANT)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(QString audioDevice READ audioDevice NOTIFY statusChanged)
    // The sound cards to choose from; empty choice = system default.
    Q_PROPERTY(QStringList outputDevices READ outputDevices NOTIFY devicesChanged)
    Q_PROPERTY(QStringList inputDevices READ inputDevices NOTIFY devicesChanged)
    // A sound card was plugged in or out (AudioWatch): {gone: [...], back: [...]},
    // for 8 s, then empty. The status bar words it (Main.qml, deviceNoticeText).
    Q_PROPERTY(QVariantMap deviceNotice READ deviceNotice NOTIFY deviceNoticeChanged)
    Q_PROPERTY(QVariantList memoryRxTci READ memoryRxTci NOTIFY memoryRxTciChanged)
    Q_PROPERTY(QStringList memoryRxOutputs READ memoryRxOutputs NOTIFY devicesChanged)
    Q_PROPERTY(QString outputDevice READ outputDevice WRITE setOutputDevice NOTIFY devicesChanged)
    Q_PROPERTY(QString inputDevice READ inputDevice WRITE setInputDevice NOTIFY devicesChanged)
    // Two speaker/microphone sets (AF set 1 and 2).
    // outputDevice/inputDevice are the devices of the active set.
    Q_PROPERTY(int afSet READ afSet WRITE setAfSet NOTIFY devicesChanged)
    Q_PROPERTY(QString outputDevice1 READ outputDevice1 WRITE setOutputDevice1 NOTIFY devicesChanged)
    Q_PROPERTY(QString inputDevice1 READ inputDevice1 WRITE setInputDevice1 NOTIFY devicesChanged)
    Q_PROPERTY(QString outputDevice2 READ outputDevice2 WRITE setOutputDevice2 NOTIFY devicesChanged)
    Q_PROPERTY(QString inputDevice2 READ inputDevice2 WRITE setInputDevice2 NOTIFY devicesChanged)
    // Separate input and output for USB-D/LSB-D (empty = same as microphone/speaker).
    Q_PROPERTY(QString noDevice READ noDevice CONSTANT) // stored for "no cable"
    Q_PROPERTY(QString dataOutputDevice READ dataOutputDevice WRITE setDataOutputDevice NOTIFY devicesChanged)
    Q_PROPERTY(QString dataInputDevice READ dataInputDevice WRITE setDataInputDevice NOTIFY devicesChanged)
    // Separate input and output for CW-D/CW-R-D (empty = same as microphone/speaker).
    Q_PROPERTY(QString cwDataOutputDevice READ cwDataOutputDevice WRITE setCwDataOutputDevice NOTIFY devicesChanged)
    Q_PROPERTY(QString cwDataInputDevice READ cwDataInputDevice WRITE setCwDataInputDevice NOTIFY devicesChanged)
    // Fixed level of the data path in dB, one each for output (receive) and input
    // (transmit), 0 dB by default. The AF set sliders have no effect in USB-D,
    // LSB-D, CW-D and CW-R-D.
    Q_PROPERTY(double dataOutputDb READ dataOutputDb WRITE setDataOutputDb NOTIFY dataLevelsChanged)
    Q_PROPERTY(double dataInputDb READ dataInputDb WRITE setDataInputDb NOTIFY dataLevelsChanged)
    Q_PROPERTY(double cwDataOutputDb READ cwDataOutputDb WRITE setCwDataOutputDb NOTIFY dataLevelsChanged)
    Q_PROPERTY(double cwDataInputDb READ cwDataInputDb WRITE setCwDataInputDb NOTIFY dataLevelsChanged)
    // The same for the audio over TCI, in every mode: to the program and from it.
    Q_PROPERTY(double tciRxDb READ tciRxDb WRITE setTciRxDb NOTIFY dataLevelsChanged)
    Q_PROPERTY(double tciTxDb READ tciTxDb WRITE setTciTxDb NOTIFY dataLevelsChanged)
    // Currently active: the data path (USB-D/LSB-D) instead of microphone and speaker.
    Q_PROPERTY(bool dataAudio READ dataAudio NOTIFY devicesChanged)

public:
    struct Options {
        bool nullAudio = false; // null device instead of a sound card
        bool noAudio = false;   // no audio at all
        bool allowTx = false;   // enable transmitting (main: on by default, --no-tx disables)
        // rigctld output: 0 = per the setting, otherwise start on this port.
        int rigctldPort = 0;
        // TCI server: likewise.
        int tciPort = 0;
        // Sharing: 0 = per the setting, otherwise on this port (--share).
        int sharePort = 0;
        bool shareLan = false; // also on the network instead of only on 127.0.0.1 (--share-lan)
    };

    Radio(wire::Value config, Options options, QObject* parent = nullptr);
    ~Radio() override;

    bool connected() const { return connected_; }
    bool busy() const { return busy_; }
    QString errorText() const { return errorText_; }
    QVariantMap deviceNotice() const { return deviceNotice_; }
    QString describe() const { return describe_; }
    QString uri() const;
    QString remoteAddress() const { return remoteAddress_; }
    QString savedAddress() const;
    QString savedLocalUri() const;
    bool localDevice() const;
    QString savedToken() const;
    QString serviceVersion() const { return serviceVersion_; }
    // Before open(): a service on the network instead of the own core. Empty
    // address = compute here again.
    void setRemote(const QString& address, const QString& token);
    QVariantList radios() const;
    QVariantMap activeRadio() const;
    bool receiveOnly() const { return profiles_.active().receiver; }
    static QStringList radioModels() { return RadioProfiles::models(); }
    // Changing the radio closes the connection; the next one waits for Connect.
    // Refused while transmitting, opening or measuring.
    Q_INVOKABLE bool selectRadio(const QString& id);
    Q_INVOKABLE bool addRadio();
    Q_INVOKABLE bool copyRadio();
    Q_INVOKABLE bool removeRadio();
    // Changes the radio in use: name, model, receiver, link, address, token, device,
    // low_mhz, high_mhz; what is missing stays. Everything but the name and the model
    // only without a connection.
    Q_INVOKABLE bool updateRadio(const QVariantMap& change);
    // What keys the amplifier, see RadioProfile::pttOutput; here also "gpo" from the
    // configuration file.
    QString pttOutput() const;
    // A radio set to simplex hears nothing of its own transmission, also on QO-100.
    bool hearsNoOwnSignal() const { return targetFromRadio_ && profiles_.active().simplex && !receiveOnly(); }
    Q_INVOKABLE void checkPttOutput();
    bool pttChecking() const { return pttChecking_; }
    bool pttCheckGood() const { return pttCheckGood_; }
    QString pttCheckText() const { return pttCheckText_; } // the error
    bool pttCheckPossible() const;
    using PttPinFor = std::function<std::unique_ptr<device::PttSwitch>(const core::Config&)>;
    void setPttPinFor(PttPinFor pinFor) { pttPinFor_ = std::move(pinFor); } // for the tests
    void applyTransmitter(wire::Value& config) const;
    double frequencyHz() const { return frequencyHz_; }
    double txFrequencyHz() const { return txFrequencyHz_; }
    QString mode() const { return mode_; }
    QStringList modes() const;
    bool webRadio() const; // a receiver on the Internet is in use
    double tuningLowHz() const { return tuningLowHz_; }
    double tuningHighHz() const { return tuningHighHz_; }
    int stepHz() const { return stepHz_; }
    void setStepHz(int hz);
    QVariant powerMaxDbm() const;
    void setPowerMaxDbm(const QVariant& dbm);
    static constexpr double kPowerMaxLowDbm = -35.0;
    static constexpr double kPowerMaxHighDbm = 0.0;
    // An empty field: 0 dBm, whatever the configuration says (requested by the
    // author, 22 Dec 2026; before, the configuration's -20 dBm).
    static constexpr double kDefaultPowerMaxDbm = 0.0;
    // Defaults for the first setup.
    static constexpr double kFirstRunPowerMaxDbm = kDefaultPowerMaxDbm; // previously -12
    static constexpr double kFirstRunTxBufferMs = 300.0;
    // FreeDV on QO-100: calling frequency and DIGI segment of the band plan
    // (downlink, as displayed).
    static constexpr double kRadeCallingHz = 10'489'640'000.0;
    static constexpr double kDigiLowHz = 10'489'580'000.0;
    static constexpr double kDigiHighHz = 10'489'650'000.0;
    // The whole NB transponder, beacon to beacon.
    static constexpr double kNbLowHz = 10'489'500'000.0;
    static constexpr double kNbHighHz = 10'490'000'000.0;
    bool radeCatch() const;
    void setRadeCatch(bool on);
    QVariantList digitalGuides() const;
    bool radeWholeNb() const;
    bool followBandplan() const { return followBandplan_; }
    void setFollowBandplan(bool on);
    // The plan for a band (key from band.band), each [lowHz, highHz, kind, name].
    Q_INVOKABLE QVariantList bandPlan(const QString& band) const;
    // Mode and frequency were chosen together (memory, frequency label, data program): the
    // band plan leaves the mode alone until the VFO reaches another piece of it.
    Q_INVOKABLE void keepMode();
    void setRadeWholeNb(bool on);
    double radeCallingHz() const { return kRadeCallingHz; }
    static constexpr double kFirstRunSampleRateHz = 768'000.0;
    QVariant txBufferMs() const;
    void setTxBufferMs(const QVariant& ms);
    double configTxBufferMs() const;
    static constexpr double kTxBufferLowMs = 60.0;   // same as kTxBufferMsMin in config.cpp
    static constexpr double kTxBufferHighMs = 500.0; // same as kTxBufferMsMax
    QVariant sampleRateHz() const;
    void setSampleRateHz(const QVariant& hz);
    double configSampleRateHz() const;
    QVariantList sampleRateChoices() const;
    QVariantList pttRelays() const;
    QVariantList gpos() const;
    Q_INVOKABLE void setGpo(int number, bool on);
    Q_INVOKABLE void setGpoName(int number, const QString& name);
    // Look for the modules. The list only changes its rows here, not while it is edited.
    Q_INVOKABLE void refreshPttRelays();
    struct PttRelayFound {
        core::RelayKind kind;
        std::string id;
        int relays; // 0: the module does not say
    };
    void setPttRelaysFound(std::vector<PttRelayFound> found); // refreshPttRelays, and the tests
    Q_INVOKABLE void setPttRelayEnabled(const QString& key, bool enabled);
    Q_INVOKABLE void setPttRelayCount(const QString& key, int count);
    // index from 0. Out of range: the nearest allowed delay.
    Q_INVOKABLE void setPttRelayEvent(const QString& key, int index, const QString& event);
    Q_INVOKABLE void setPttRelayDelay(const QString& key, int index, int ms);
    // A serial port that is not in the list, switched on at once. False: not a port name.
    Q_INVOKABLE bool addPttRelay(const QString& port);
    // Pull in the relays of a module for half a second (without RF), also of one not in
    // use; while connected only those on PTT. Empty = fine, otherwise the error.
    Q_INVOKABLE QString pttRelayCheck(const QString& key);
    QVariant lnbMhz() const;
    void setLnbMhz(const QVariant& mhz);
    double configLnbMhz() const;
    QVariant txConverterMhz() const;
    // A change leaves the maximum power as it is (requested by the author, 22 Dec 2026;
    // for a few hours it was lowered to -20 dBm).
    void setTxConverterMhz(const QVariant& mhz);
    bool rxOffsetOn() const;
    int rxOffsetHz() const;
    bool txOffsetOn() const;
    int txOffsetHz() const;
    QString stationCallsign() const;
    QString txCallsign() const;
    void setRxOffsetOn(bool on) { setOffset(true, on, rxOffsetHz()); }
    void setRxOffsetHz(int hz) { setOffset(true, rxOffsetOn(), hz); }
    void setTxOffsetOn(bool on) { setOffset(false, on, txOffsetHz()); }
    void setTxOffsetHz(int hz) { setOffset(false, txOffsetOn(), hz); }
    static constexpr int kOffsetLimitHz = 100'000;
    bool beaconCorrection() const;
    void setBeaconCorrection(bool on);
    QVariant xoPpm() const;
    void setXoPpm(const QVariant& ppm);
    bool xoApply() const;
    void setXoApply(bool on);
    QVariantMap xoState() const;
    bool mode2r2t() const;
    void setMode2r2t(bool on);
    int pttMaxMinutes() const;
    // The longest the current transmission may last, in s: the TX guard
    // (watchdog_s), or the maximum transmit time if foot switch, MIDI or
    // console keyed the PTT and that is shorter. For the count on the PTT button.
    Q_INVOKABLE int pttLimitS() const;
    void setPttMaxMinutes(int minutes);
    static constexpr int kPttMaxMinutesLimit = 15;
    static constexpr int kPttMaxMinutesDefault = 5;
    QVariantMap calibration() const;
    QVariantMap txCalibration() const { return txCalibration_; }
    bool qtocDecode() const;
    QVariantList qtocHeard() const { return qtocHeard_; }
    // For the "About" page, like LogRunner's getAbout(): version, platform, qt,
    // config_path, data_dir, mmbeacon_dir, voicekeyer_dir, settings, uri,
    // describe, service_version, rade. Only what the program really knows.
    Q_INVOKABLE QVariantMap aboutFacts() const;
    // Diagnostic report (app/diagnostics.h): collects in its own thread
    // (the libiio search and the probe take time) and emits diagnosticsReady.
    Q_INVOKABLE void collectDiagnostics();
    // Saves the text to diagnosticsPath(); empty return = success.
    Q_INVOKABLE QString saveDiagnostics(const QString& text) const;
    Q_INVOKABLE QString diagnosticsPath() const;
    // The memory buttons as stored in ui/memories/slots (JSON list).
    Q_INVOKABLE QString memorySlotsJson() const;
    // For tests: shorter measurement (seconds per measurement, runs, steps).
    void setCalibrationTiming(double seconds, int runs, const std::vector<double>& gainsDb);
    // On start without --uri and --remote: the radio in use becomes the target.
    // Does not open by itself.
    void useActiveRadio();
    QVariantMap rx() const { return rx_; }
    QVariantMap scope() const { return scope_; }
    double levelDbfs() const { return levelDbfs_; }
    double afLevelDbfs() const { return afLevelDbfs_; }
    double snrDb() const { return snrDb_; } // NaN as long as the chain has no value
    QVariantMap status() const { return status_; }
    QVariantMap link() const;
    QVariantMap beacon() const { return beacon_; }
    QVariantMap vfo() const { return vfo_; }
    QVariantMap band() const { return band_; }
    QVariantMap autoVfo() const { return autoVfo_; }
    QVariantMap autoRit() const { return autoRit_; }
    QVariantMap rigctld() const;
    QVariantMap tci() const;
    QVariantMap share() const;
    QVariantMap registration() const { return registration_; }
    QVariantMap sMeter() const { return sMeter_; }
    QVariantMap panelsShown() const { return panelsShown_; }
    // The memory receivers the window shows, MR1 first: {hz, mode, on, held},
    // an empty map for an empty one. The window keeps them and reports here, so
    // that MIDI and the console can show them.
    QVariantList memoryReceivers() const { return memoryReceivers_; }
    Q_INVOKABLE void setMemoryReceivers(const QVariantList& receivers);
    QVariantMap beaconText() const { return beaconText_; }
    QVariantMap multimedia() const { return multimedia_; }
    // Stored files of the multimedia beacon, newest first (at most 200):
    // {name, size, modified (s since 1970), kind: image|html|bulletin|text}. On the
    // network from the service, otherwise from the own mmbeacon folder.
    Q_INVOKABLE QVariantList mmHistory();
    // A stored file for display: {name, kind, url (image), text (text
    // or sanitized HTML), error}. On the network it is fetched for this.
    Q_INVOKABLE QVariantMap mmOpen(const QString& name);
    QVariantMap rade() const { return rade_; }
    QVariantList radeHeard() const { return radeHeard_; }
    Q_INVOKABLE void clearRadeHeard();
    QVariantMap detailView() const { return detailView_; }
    QVariantList auxSlots() const { return auxSlots_; }
    bool auxAvailable() const;
    // memory: a memory key as MemoryKeys stores it ({hz, mode, filter,
    // filter_width, nr_mode, nr_level, squelch, squelch_mode, squelch_on}). An open
    // slot takes the new values.
    Q_INVOKABLE void auxOpen(int slot, const QVariantMap& memory);
    Q_INVOKABLE void auxClose(int slot);
    // Half width of the IF the windows show, in Hz.
    Q_INVOKABLE void setAuxIfView(double hz);
    // false while the column of the windows is folded in: only aux_status is polled.
    Q_INVOKABLE void setAuxViewsWanted(bool wanted) { auxViewsWanted_ = wanted; }
    // The memory receive window the user listens to (pointer over it or held by
    // a click), -1 = none.
    Q_INVOKABLE void setAuxListen(int slot);
    int auxListening() const { return auxListen_; }
    // For the most recently delivered sweep: columns of the peaks, how many dB
    // S9 lies below the top edge (NaN without a locked beacon), range in dB.
    QList<int> sweepPeaks() const { return sweepPeaks_; }
    double sweepS9BelowDb() const { return sweepS9BelowDb_; }
    double sweepRangeDb() const { return sweepRangeDb_; }
    // Duration of the last pass in seconds (frame_s), 0 if unknown.
    double sweepFrameSeconds() const { return sweepFrameSeconds_; }
    QVariantMap beaconView() const { return beaconView_; }
    bool muted() const;
    void setMuted(bool muted);
    QString audioDevice() const;
    QStringList outputDevices() const { return outputDevices_; }
    QStringList inputDevices() const { return inputDevices_; }
    QString outputDevice() const;
    QString inputDevice() const;
    void setOutputDevice(const QString& name);
    void setInputDevice(const QString& name);
    int afSet() const;
    void setAfSet(int set);
    QString outputDevice1() const { return setDevice(1, false); }
    QString inputDevice1() const { return setDevice(1, true); }
    QString outputDevice2() const { return setDevice(2, false); }
    QString inputDevice2() const { return setDevice(2, true); }
    void setOutputDevice1(const QString& name) { setSetDevice(1, false, name); }
    void setInputDevice1(const QString& name) { setSetDevice(1, true, name); }
    void setOutputDevice2(const QString& name) { setSetDevice(2, false, name); }
    void setInputDevice2(const QString& name) { setSetDevice(2, true, name); }
    QString noDevice() const { return QLatin1String(kNoAudioDevice); }
    QString dataOutputDevice() const;
    QString dataInputDevice() const;
    void setDataOutputDevice(const QString& name);
    void setDataInputDevice(const QString& name);
    QString cwDataOutputDevice() const;
    QString cwDataInputDevice() const;
    void setCwDataOutputDevice(const QString& name);
    void setCwDataInputDevice(const QString& name);
    bool dataAudio() const { return dataAudio_; }
    static constexpr double kDataLevelMinDb = -30.0;
    static constexpr double kDataLevelMaxDb = 12.0;
    double dataOutputDb() const { return dataLevelDb("audio/data_output_db"); }
    double dataInputDb() const { return dataLevelDb("audio/data_input_db"); }
    double cwDataOutputDb() const { return dataLevelDb("audio/cw_data_output_db"); }
    double cwDataInputDb() const { return dataLevelDb("audio/cw_data_input_db"); }
    double tciRxDb() const { return dataLevelDb("tci/rx_db"); }
    double tciTxDb() const { return dataLevelDb("tci/tx_db"); }
    void setDataOutputDb(double db) { setDataLevelDb("audio/data_output_db", db); }
    void setDataInputDb(double db) { setDataLevelDb("audio/data_input_db", db); }
    void setCwDataOutputDb(double db) { setDataLevelDb("audio/cw_data_output_db", db); }
    void setCwDataInputDb(double db) { setDataLevelDb("audio/cw_data_input_db", db); }
    void setTciRxDb(double db) { setDataLevelDb("tci/rx_db", db); }
    void setTciTxDb(double db) { setDataLevelDb("tci/tx_db", db); }
    static bool isDataAudioMode(const QString& mode);
    static bool isCwDataMode(const QString& mode);
    static bool isDataMode(const QString& mode);

    // Sound card of each memory receiver MR1 … MR8 (a virtual audio cable), "" = none.
    QStringList memoryRxOutputs() const;
    Q_INVOKABLE void setMemoryRxOutput(int slot, const QString& name);
    // The TCI port of each memory receiver MR1 … MR8, receive only: enabled, running,
    // port, clients, error.
    QVariantList memoryRxTci() const;
    Q_INVOKABLE void setMemoryRxTci(int slot, bool on, int port);
    // For tests: whether the audio of a memory receiver is fetched for a cable or TCI.
    bool memoryRxRead(int slot) const { return auxCables_.reading(std::size_t(slot)); }
    // For tests: the output of a memory receiver, null while it has none.
    const AudioOut* memoryRxAudio(int slot) const { return auxCables_.output(std::size_t(slot)); }

    // For tests: the audio output, while connected.
    AudioOut* audio() const { return audio_.get(); }
    Transmit* transmit() const { return transmit_.get(); }
    Recorder* recorder() const { return recorder_.get(); }
    IqRecorder* iqRecorder() const { return iqRecorder_.get(); }
    Transcriber* transcriber() const { return transcriber_.get(); }
    CwReader* cwReader() const { return cwReader_.get(); }
    HamDrm* hamdrm() const { return hamdrm_.get(); }
    AltModem* altModem() const { return altModem_.get(); }
    UpdateCheck* updates() const { return updates_.get(); }
    Midi* midi() const { return midi_.get(); }
    Console* console() const { return console_.get(); }
    FootSwitch* footSwitch() const { return footSwitch_.get(); }
    RigMirror* rigMirror() const { return rigMirror_.get(); }
    Reporter* reporter() const { return reporter_.get(); }
    CwKeyerInput* cwKeyer() const { return cwKeyer_.get(); }
    CwPaddleInput* cwPaddle() const { return cwPaddle_.get(); }

public Q_SLOTS:
    void open();
    void close();
    // jump: a memory recall; a zoomed bandscope then follows the VFO like after
    // a VFO button. Tuning (wheel, arrows, click) leaves the section where it is.
    void setFrequency(double hz, bool jump = false);
    // The same by turning (wheel, digits, arrow keys, encoder): passes over a gap in what
    // the device receives. A frequency typed or set from outside is refused there instead.
    // Returns where it tuned to.
    double turnTo(double hz);
    // Tune by whole steps, rounded to the grid of the step.
    void tuneSteps(int steps);
    // The operator tuned by this step (wheel, arrow keys, frequency display,
    // MIDI, console). At 100 Hz and below fineTuning() asks for the fine view.
    Q_INVOKABLE void noteTuningStep(double stepHz);
    void setMode(const QString& mode);
    void setRx(const QString& key, const QVariant& value);
    void setScope(const QString& key, const QVariant& value);
    void setVfo(const QString& key, const QVariant& value = QVariant());
    // The VFO that is not heard, for programs that work in split (TCI). Only with a rig
    // that knows the call; a service on the network may be older.
    bool canSetOtherVfo() const;
    QString otherVfo() const; // "freq_a" or "freq_b"
    void setOtherVfoHz(double hz);
    void autoVfoStart();
    void autoVfoCancel();
    void setAutoRit(bool on);
    // Which views the user interface currently shows; only those are polled.
    void setViewsWanted(bool detail, bool beacon);
    // The fine tuning view in the band scope: IF half width around the VFO it
    // shows, 0 = closed. While it is open the detail data is polled as well;
    // an open detail view keeps its own span.
    Q_INVOKABLE void setFineView(double ifViewHz);
    // Which displays are open (beacon, detail, mmbeacon, sMeter), so that
    // MIDI and the console can light their buttons.
    void setPanelsShown(const QVariantMap& shown);
    // Time per division of the AF waveform: 1, 3, 10, 30, 100 or 300 ms.
    void setWaveDivMs(int ms);
    // What the detail view shows (span slider), so that the service samples more
    // finely at a small span. IF: half width around the VFO, AF: from 0 upwards.
    Q_INVOKABLE void setDetailViews(double ifViewHz, double audioViewHz);
    // The beacon is where the operator clicked in the beacon view.
    void pinBeacon(double downlinkHz, double frameOffsetHz);
    void unpinBeacon();
    // Switch the rigctld output on or off; remembered in the settings.
    void setRigctld(bool on, int port = 4532);
    // The same for the TCI server; the port is remembered even while it is off.
    void setTci(bool on, int port = tci::kDefaultPort);
    // Share the rig; if it is already open, it is reopened for this.
    void setShare(bool on);
    // Check and store a registration key; empty = it worked,
    // otherwise the reason.
    QString installKey(const QString& key);
    // Receive calibration: disconnects a standing connection for the measurement
    // (about half a minute) and rebuilds it afterwards. With a service on the
    // network the computer at the Pluto measures and the values are kept here.
    // Never transmits.
    void startCalibration();
    // Apply the measurement: gain and noise floor apply from then on at every
    // open (QSettings calibration/); a standing connection is reopened.
    // The configuration file stays untouched.
    void applyCalibration();
    // TX offset calibration (KONZEPT_StyXmtr_TX_Abgleich_PSK.md): the Pluto
    // sends a spread PSK frame with the callsign over QO-100 and finds its own
    // echo. Only on an explicit press; the suggested TX offset applies only
    // with applyTxCalibration, which then starts the control run by itself.
    void startTxCalibration();
    // Stores the station's callsign (empty clears it); returns the reason if
    // it cannot be used, else an empty text.
    QString setStationCallsign(const QString& text);
    void abortTxCalibration();
    void applyTxCalibration();
    void setQtocDecode(bool on);
    // Settings > Radio > Preset: the least load on a weak computer.
    // Lowest sample rate, largest TX buffer, scope resolution coarse, QTOC decode,
    // transcription, CW decoder, HamDRM, ALT-Modem and Mic NR off; the main window
    // switches the memory receivers off on lowLoadPresetApplied. Rate and buffer
    // reconnect, so they come last.
    void applyLowLoadPreset();
    void refreshRegistration();
    void refresh();
    // After a tuning step: only frequency, TX frequency, range, VFO and
    // band. If mode or band has changed, everything as in refresh().
    void refreshTuning();
    // Remember frequency and mode for the next start.
    void rememberTuning();
    bool radeLeftDigi();
    void saveTuning(); // write right away what rememberTuning has queued
    void refreshDevices();
    // The list of sound cards as AudioWatch read it (event loop; tests call it
    // directly): updates the lists, reports the change and reopens the audio paths.
    void onAudioDevices(const AudioDevices& devices);

Q_SIGNALS:
    void connectedChanged();
    void auxChanged();
    void auxListeningChanged();
    void targetChanged();
    void radiosChanged();
    void pttCheckChanged();
    void busyChanged();
    void errorTextChanged();
    void stateChanged();
    void stepHzChanged();
    void powerMaxDbmChanged();
    void txBufferMsChanged();
    void sampleRateHzChanged();
    void pttRelayChanged();
    void gpoChanged();
    void stationChanged();
    void xoChanged();
    void radeCatchChanged();
    void radeWholeNbChanged();
    void followBandplanChanged();
    void calibrationChanged();
    void txCalibrationChanged();
    void qtocChanged();
    void lowLoadPresetApplied();
    void callsignChanged();
    void radeHeardChanged();
    void rxChanged();
    void scopeChanged();
    void meterChanged();
    void statusChanged();
    void linkChanged();
    void beaconChanged();
    void viewsChanged();
    void fineTuning();
    void vfoChanged();
    void rigctldChanged();
    void tciChanged();
    void shareChanged();
    void registrationChanged();
    void diagnosticsReady(const QString& report);
    // A memory button was assigned via rigctld (or MIDI); the window's
    // memory store fetches the list again with memorySlotsJson().
    void memoriesStored();
    // A button on MIDI or the console wants to expand or collapse a display.
    void panelToggleRequested(const QString& key);
    // A button on MIDI or the console for memory receiver index (0 = MR1):
    // "toggle", "audio" (hold it or let go), "store" (the VFO, long press) or "recall" (MR > VFO).
    void memoryReceiverRequested(int index, const QString& action);
    // From the TCI port of a memory receiver: new values, an invalid one removes the entry.
    void memoryReceiverChange(int index, const QVariantMap& values);
    void memoryRxTciChanged();
    void mutedChanged();
    void devicesChanged();
    void deviceNoticeChanged();
    void dataLevelsChanged();
    // One waterfall line: level 0..160 per column, lower and upper edge.
    void sweep(const QByteArray& points, double lowHz, double highHz);

private:
    void onSweep(wire::Value sweep);
    void deliverSweeps();
    void opened(const QString& error);
    void poll();
    void reportLosses(const QVariantMap& now);
    void pollBeacon(bool withStatus);
    void pollViews();
    void restoreScope();
    void restoreRig(); // mode, frequency, receive, VFO, auto RIT, beacon
    void refreshVfo();
    void setError(const QString& text);
    // A call from the user interface: errors become errorText instead of
    // exceptions. Returns false if it went wrong.
    bool attempt(const std::function<void()>& action);

    wire::Value config_;
    Options options_;
    QString remoteAddress_;
    QString token_;
    QString serviceVersion_;
    std::unique_ptr<RigClient> client_;
    // Before audio_ and transmit_: both pass audio to it, it lives longer than they do.
    std::unique_ptr<Recorder> recorder_;
    QVariantMap panelsShown_;
    QVariantList memoryReceivers_;
    std::unique_ptr<IqRecorder> iqRecorder_;
    std::unique_ptr<Transcriber> transcriber_;
    std::unique_ptr<CwReader> cwReader_;
    std::unique_ptr<HamDrm> hamdrm_;
    std::unique_ptr<AltModem> altModem_;
    std::unique_ptr<UpdateCheck> updates_ = std::make_unique<UpdateCheck>();
    bool iqPlaying_ = false;
    // The TCI ports of the memory receivers; before auxCables_, which feeds them.
    struct MemoryTci {
        std::unique_ptr<rigctld::RigPort> rig;
        std::unique_ptr<tci::Server> server;
        std::optional<int> port; // as last asked for, nothing = off
    };
    std::array<MemoryTci, AuxCables::kSlots> memoryTci_;
    AuxCables auxCables_; // before audio_, whose feed reads its taps
    std::unique_ptr<AudioOut> audio_;
    std::unique_ptr<Transmit> transmit_;
    // The rigctld output and its access to the rig (rigctld_port.cpp).
    std::unique_ptr<rigctld::RigPort> rigctldPort_;
    std::unique_ptr<rigctld::Server> rigctld_;
    std::unique_ptr<tci::Server> tci_;
    // Reads the values below, never asks the rig.
    std::unique_ptr<RigMirror> rigMirror_;
    std::unique_ptr<Reporter> reporter_;
    mirror::Inputs mirrorInputs() const;
    report::Inputs reportInputs() const;
    // MIDI goes through the same access as rigctld (created after it, destroyed before it).
    std::unique_ptr<Midi> midi_;
    // The console likewise.
    std::unique_ptr<Console> console_;
    // The foot switch on the FTDI adapter likewise.
    std::unique_ptr<FootSwitch> footSwitch_;
    void applyPttMax(); // pttMaxMinutes() to foot switch, MIDI and console
    std::unique_ptr<CwKeyerInput> cwKeyer_;
    std::unique_ptr<CwPaddleInput> cwPaddle_; // after cwKeyer_: reads its setting
    // Sharing: the rig via the hub, the service on it (radio.cpp).
    bool shareWanted_ = false;
    std::shared_ptr<rig::RigHub> hub_;
    ShareHost share_;
    QVariantMap registration_;
    void startShare();
    void stopShare();
    // The HSModem counterpart for qo100info.html, started on the first open.
    HsModemFeed* hsmodemFeed();
    std::vector<HsModemFeed::Bulletin> mmBulletins();
    std::unique_ptr<HsModemFeed> feed_;
    QHash<QString, HsModemFeed::Bulletin> bulletinCache_;
    // LNB and applied calibration into the configuration for open().
    void applyStation(wire::Value& config) const;
    // Calibrated at another sample rate? Then the noise floor no longer fits: says so in the log.
    void warnCalibrationRate(const wire::Value& config) const;
    void calibrationDone(const QVariantMap& report, const QString& error, bool reopen);
    RadioProfiles profiles_;
    // Whether the target comes from the radio in use, not from --uri or --remote.
    bool targetFromRadio_ = false;
    bool mayTransmit() const { return options_.allowTx && !receiveOnly(); }
    bool radioMayChange();
    void beforeRadioChange();
    void forgetPttCheck();
    void radioWasChanged();
    std::thread pttChecker_;
    bool pttChecking_ = false;
    bool pttCheckGood_ = false;
    QString pttCheckText_;
    PttPinFor pttPinFor_ = device::mioSwitchFor;
    std::thread calibrator_;
    bool calibrating_ = false;
    QString calibrationProgress_;
    QVariantMap calibrationReport_;
    QString calibrationError_;
    bool calibrationApplied_ = false;
    double calibrationSeconds_ = 2.0;
    int calibrationRuns_ = 4;
    std::vector<double> calibrationGains_;
    std::thread opener_;
    std::thread diagnoser_;
    bool diagnosing_ = false;
    QList<QPair<QString, QString>> diagnosticsState() const; // connection, registration, audio, MIDI, ports
    void pollWithSweep(bool& due, void (Radio::*poll)());
    QTimer meterTimer_;
    bool meterDue_ = false; // waits for the next sweep, see pollWithSweep()
    bool viewsDue_ = false;
    QElapsedTimer sinceSweep_;
    QTimer viewTimer_; // detail view and beacon view, faster than the meters
    // Remember frequency and mode one second after the last step:
    // every save writes the whole StyXmtr.ini, on the Pi to the SD card
    // 20 to 160 ms - per tuning step.
    QTimer tuneSaveTimer_;
    // Values that only reach the rig when opening (maximum power, TX buffer,
    // sample rate, LNB): reconnect after a change.
    // Slightly delayed so that several changes result in one reconnect; with
    // PTT pressed it waits until the transmission is over.
    QTimer reconnectTimer_;
    QTimer txCalibrationTimer_; // polls the TX calibration while it runs
    QVariantMap txCalibration_;
    // What a run switched (mode, NR, Auto-RIT, RIT, XIT), set back when it ends.
    QVariantMap txCalibrationRestore_;
    void startTxCalibrationRun(bool control);
    void pollTxCalibration();
    void restoreAfterTxCalibration();
    QTimer qtocTimer_; // polls QTOC-Decode once a second while it is on
    QVariantList qtocHeard_;
    void applyQtocDecode();
    void pollQtoc();
    void reconnectForSettings();
    std::shared_ptr<device::RelayHub> relayHub_; // holds the relays, the rig borrows them
    std::vector<PttRelayFound> relaysFound_;
    std::vector<std::pair<core::RelayKind, std::string>> relaysShown_; // the rows of pttRelays
    core::RelayModule relayModule(core::RelayKind kind, const std::string& id) const;
    std::optional<core::RelayModule> shownRelayModule(const QString& key) const;
    void configureLocalRelays();
    void storeRelayModule(const core::RelayModule& module);
    // On the network the service keys the relays at its own computer: the IO settings
    // then show and keep a set of their own (ptt/relays_net).
    bool relaysOnService() const { return !remoteAddress_.isEmpty(); }
    std::vector<PttRelayFound> serviceRelays(const std::vector<std::string>& ports);
    // On the network the GPO buttons switch the modules at the service's computer only;
    // the service drops them when the connection ends.
    std::array<bool, core::kGpoCount> serviceGpo_{};
    bool serviceGpoAssigned(int number) const;
    void switchServiceGpo(int number, bool on);
    bool askServiceGpo(int number, bool on);
    void resetServiceGpo();
    // What a relay was set to in this session: its event and the delay per event. Back
    // to the old event or number of relays ("Verwerfen" in the settings does that), the
    // old delay applies again instead of the shortest one.
    struct RelayMemory {
        core::RelayEvent event = core::RelayEvent::Ptt;
        std::map<core::RelayEvent, int> delayMs;
        core::RelayChannel channel(core::RelayEvent wanted) const {
            const auto known = delayMs.find(wanted);
            return {wanted, known != delayMs.end() ? known->second : core::relayDelayMinMs(wanted)};
        }
    };
    std::map<std::string, std::array<RelayMemory, core::kRelayChannelMax>> relayMemory_; // per module key
    void rememberRelayChannels(const core::RelayModule& module);
    void applyFirstRunDefaults();
    void reconnectNow();
    bool detailWanted_ = false;
    int viewCount_ = 0;
    int waveDivMs_ = 10;
    double detailIfViewHz_ = 0.0;
    double fineIfViewHz_ = 0.0;
    bool detailPolled() const { return detailWanted_ || fineIfViewHz_ > 0.0; }
    void updateViewTimer();
    double detailAudioViewHz_ = 0.0;
    bool beaconViewWanted_ = false;
    // Which auxiliary receivers this window has opened; polled only while one is.
    std::array<bool, 8> auxOpen_{};
    bool auxWanted() const;
    void pollAux();
    QVariantList auxSlots_;
    double auxIfViewHz_ = 3000.0;
    bool auxViewsWanted_ = true;
    int auxListenWanted_ = -1;
    // What the feed thread of the speaker plays: -1 = the main receiver.
    std::atomic<int> auxListen_{-1};
    void applyAuxListen();
    // The receivers that are on play on the sound cards chosen for them.
    void syncAuxCables();
    // A server for every receiver that is shown and has its port switched on.
    void syncMemoryTci();
    int auxTick_ = 0;
    QVariantMap detailView_;
    QList<int> sweepPeaks_;
    double sweepS9BelowDb_ = std::numeric_limits<double>::quiet_NaN();
    double sweepRangeDb_ = 60.0;
    double sweepFrameSeconds_ = 0.0;
    QVariantMap beaconView_;
    int pollCount_ = 0;
    bool healthDue_ = false; // ask device_health on the next status poll, not only every ten seconds
    bool xoWritePending_ = false; // an entered clock correction waits for the next open
    double storedXoPpm() const;

    bool connected_ = false;
    bool busy_ = false;
    QString errorText_;
    QString describe_;
    double frequencyHz_ = 0.0;
    bool inDigi_ = false; // last in the DIGI segment (radeLeftDigi)
    // Mode Follow Bandplan. The mode changes once per piece of the plan, when the VFO has
    // come to rest there; until the next piece the operator's own choice stands.
    bool followBandplan_ = false;
    double planHz_ = 0.0;    // the frequency last looked at
    double planPiece_ = 0.0; // lower edge of the piece dealt with, 0 = outside, -1 = none yet
    QTimer planTimer_;
    QElapsedTimer modeChosen_;
    void watchBandplan();
    void applyBandplan();
    void changeMode(const QString& mode);
    double txFrequencyHz_ = 0.0;
    QString mode_;
    double tuningLowHz_ = 0.0;
    double tuningHighHz_ = 0.0;
    int stepHz_ = 10;
    double savedFrequencyHz_ = 0.0; // last remembered, so that not every poll writes
    QString savedMode_;
    QVariantMap rx_;
    QVariantMap scope_;
    double levelDbfs_ = -300.0;
    double afLevelDbfs_ = -120.0;
    double snrDb_;
    QVariantMap status_;
    LinkCheck linkCheck_;
    // The same for the TX stream: tx_samples against the rate. It only warns
    // after 20 s below: single stalls of iiod (about 220 ms) pull a window
    // below 97 % for up to 12 s, and the transmit buffer bridges them.
    LinkCheck txLinkCheck_{20.0};
    QElapsedTimer linkClock_;
    void checkLink(const QVariantMap& status);

public:
    // True for the smallest selectable sample rate (0.768 MS/s).
    static bool smallestRate(double hz);

private:
    QVariantMap health_; // temperatures of AD9361 and Zynq, for the instruments
    QVariantMap beacon_;
    QVariantMap vfo_;
    QVariantMap band_;
    QVariantMap autoVfo_;
    QVariantMap autoRit_;
    QVariantMap sMeter_;
    bool beaconAsked_ = true; // off if the remote end does not know the beacon
    QVariantMap beaconText_;
    bool textAsked_ = true; // off if the remote end does not know the beacon text
    QVariantMap multimedia_;
    bool multimediaAsked_ = true; // off if the remote end does not know the MM beacon
    QVariantMap rade_;
    void noteRadeCallsign();
    QVariantList radeHeard_;
    int radeCallsignCount_ = 0;
    bool radeSyncLost_ = true; // since the last line: a new over
    bool mutedWanted_ = false;
    bool dataAudio_ = false;     // USB-D/LSB-D: data devices and no processing
    QString openOutput_;         // audio_ is currently running with this output
    QString openInput_;          // the microphone currently has this input
    QString wantedOutput() const;
    QString wantedInput() const;
    void applyAudioRoute();      // after a mode change or a new device selection
    void restartAudio();
    // Read and set the device of an AF set (input: microphone, otherwise speaker).
    QString setDevice(int set, bool input) const;
    // Set the offset compensation (rx: receive, otherwise transmit).
    void setOffset(bool rx, bool on, int hz);
    void setSetDevice(int set, bool input, const QString& name);
    QStringList outputDevices_;
    QStringList inputDevices_;
    void setDeviceLists(const AudioDevices& devices);
    // Reopen speaker and microphone as checkAudioRoute says; while on the air
    // only after the transmission, except when the microphone is lost.
    void applyAudioDevices();
    void announceAudioDevices(const AudioDevices& before, const AudioDevices& now);
    std::unique_ptr<AudioWatch> audioWatch_;
    AudioDevices lastDevices_;
    bool haveDevices_ = false;
    bool audioCheckPending_ = false;
    QVariantMap deviceNotice_;
    QTimer deviceNoticeTimer_;
    void connectModem(FileModem& modem);
    void startAudio();
    void applyAfMute();
    double dataLevelDb(const char* key) const;
    void setDataLevelDb(const char* key, double db);
    // The fixed TX level of the data path for the mode (USB-D/LSB-D or CW-D/CW-R-D).
    void applyDataInputLevel();
    void applyTciLevels();

    // From the processing thread to the user interface - at most kMaxQueued lines.
    std::mutex sweepMutex_;
    std::deque<wire::Value> sweeps_;
    std::atomic<bool> deliveryPending_{false};
    std::atomic<std::int64_t> sweepsLost_{0};
};

// A wire protocol value into a QVariant (map, list, number, text).
QVariant toVariant(const wire::Value& value);
// A QVariant from QML into a wire protocol value.
wire::Value fromVariant(const QVariant& value);
// A remembered value from StyXmtr.ini into a wire protocol value. The INI file
// knows no types: false comes back as the text "false", and the rig took
// any non-empty text as "on" - split and RIT were on again after a restart.
// "true"/"false" become booleans again.
wire::Value fromStored(const QVariant& value);

} // namespace styxmtr::app
