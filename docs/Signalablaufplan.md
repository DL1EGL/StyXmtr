# StyXmtr: Signalablaufplan

Stand: 04.12.2026, Code von StyXmtr 0.7.1b16 (Commit `f786fe9`). Alle Pfade sind relativ zu `src/`.
Jede Angabe hat einen Beleg im Code. Was wir nur hergeleitet oder nicht bis zum Ende verfolgt haben,
steht als „(unsicher)“ oder „(abgeleitet)“ da. Die Zuordnung aller Bedienelemente steht in
[Bedienelement-Matrix.md](Bedienelement-Matrix.md). Englische Fassung: [Signal-Flow-Plan.md](Signal-Flow-Plan.md).

## 0. So ist der Code aufgebaut

1. `app/main.cpp:117-306` startet Qt, liest die INI (`app::useSettingsFile`, `settings_file.cpp`), baut ein `app::Radio` und lädt `qml/Main.qml`.
2. `app::Radio` (`app/radio.h`, `radio.cpp`) ist die einzige Brücke zwischen QML und Gerät. QML ruft Properties und `Q_INVOKABLE`s, Radio ruft das Rig **beim Namen**: `client_->call("set_rx", …)`.
3. Das Rig ist eine Schnittstelle mit `call(name, args)` (`rig/rig.h`). Der Vertrag kommt aus LogRunner/plutotrx (`contract/`). Dahinter steht entweder `PlutoRig` (lokal), `RemoteRig` (Dienst im Netz, `app/remote_rig.cpp`) oder `FakeRig` (nachgebauter Transponder).
4. `PlutoRig::call` verteilt die Namen auf die Setter (`rig/pluto_rig.cpp:1605-1851`): `set_frequency`, `set_rig_mode`, `set_rx`, `set_tx`, `set_vfo`, `set_scope`, `set_ptt` und weitere.
5. Die Hardware liegt hinter `device::Backend`. `IioBackend` (`device/iio_backend.cpp`) spricht libiio, `SynthBackend` liefert den Nachbau.
6. Die Rechenstufen stehen in `dsp/`: `RxChain` (Empfang), `TxChain` und `TxAudioChain` (Senden), `Spectrum`, `Detail`, Baken- und Multimedia-Dekoder.
7. `PlutoRig` startet beim Öffnen eigene Threads: `rx`, `dsp`, `bake`, `tx` und `ptt` (`pluto_rig.cpp:343-352`), dazu bei Bedarf Threads für Auto-VFO, Auto-RIT, Roger, CW-Haltezeit und RADE-Ende.
8. Der Ton läuft über miniaudio: `AudioOut` (Thread `audio-feed` und Callback) und `AudioIn` (Callback und Thread `plutotrx-mic`). Beides steuert `Transmit` und `Radio` (`app/audio_out.cpp`, `audio_in.cpp`, `transmit.cpp`).
9. Externe Steuerung (rigctld, MIDI, MX-Konsole, Fußschalter) geht über einen gemeinsamen Adapter `RigctldPort` (`radio.cpp:172ff.`) in dieselben Radio-Methoden. Der Netzdienst (`service/session.cpp`) reicht `call`s direkt an `Rig::call` weiter.
10. Der TCI-Server (`app/tci_server.cpp`) überträgt Steuerung, Messwerte, Empfangs- und Sendeton und I/Q, aber keine Spots und kein CW (Abschnitt 5).

**Zwei Oberflächen?** Eine eigene Touch-Oberfläche gibt es nicht. Es gibt zwei Layouts mit denselben Komponenten in anderer Anordnung: `Theme.store.layout`, ausgewertet in `qml/Main.qml:370`. Touch-Gesten fehlen bis auf zwei `TapHandler` (`FrequencyDisplay.qml:61`, `AudioPanel.qml:81`). `StepWheel` nimmt nur Maus und TouchPad an, keinen Touchscreen (`StepWheel.qml:13`). Die Unterschiede zwischen den Layouts stehen in der Matrix.

### Legende der Diagramme

- Rechteck: Verarbeitungsstufe mit Klasse/Funktion, Rate und Format.
- Abgerundet und gelb: Bedienelement. Der beschriftete Pfeil zeigt auf die Stufe, in die es eingreift.
- Grauer Rahmen (Subgraph): ein Thread. Ein Pfeil aus einem Rahmen hinaus kreuzt eine Thread-Grenze, die Queue steht am Pfeil.
- `cf32` = `std::complex<float>`, `s16` = 16-Bit-Ganzzahl.

### Zur Abtastrate

Es gibt **eine** IQ-Rate für alle Bänder, für RX und TX zugleich (`radio.cpp:1174-1178`). Erlaubt sind 768 000, 1 344 000, 2 304 000 und 3 072 000 Hz (`radio.cpp:1172`). Die Konfiguration nennt 1 344 000 (`core/config_defaults.json:9, 45`). Bei einer Neuinstallation setzt `settings_file.cpp:46-52` aber 768 000 in die INI, und diese überschreibt beim Öffnen die Konfiguration (`radio.cpp:1717`). Die Rate wird mit dem Gerät ausgehandelt (`pluto_rig.cpp:242-248`). Ein Wechsel geht nur über „Neu verbinden“. QO-100 hat also keine eigene Rate. Die Rate entscheidet aber, wo der Empfangs-LO auf QO-100 liegt (Abschnitt 4).

---

## 1. Gesamtübersicht

```mermaid
flowchart LR
    classDef ctl fill:#fff3b0,stroke:#b08900,color:#000
    classDef ext fill:#e0e0ff,stroke:#5050a0,color:#000
    classDef missing fill:#ffffff,stroke:#c00000,stroke-dasharray: 5 5,color:#c00000

    subgraph HW["ADALM-Pluto / AD9361"]
        RXHW["RX-LO + ADC + FIR<br/>IioBackend::readRx<br/>s16 I/Q → cf32"]
        TXHW["TX-LO + DAC + FIR<br/>IioBackend::writeTx<br/>cf32 → s16 I/Q"]
    end

    subgraph RXT["Thread plutotrx-rx / -dsp"]
        CHAIN["RxChain<br/>NCO → Dezimierer → 48 kHz<br/>Filter · Notch · AGC · Demod · NR · Squelch"]
        SPEC["Spectrum::feedAll<br/>volle Rate, vor dem NCO"]
    end
    subgraph BT["Thread plutotrx-bake"]
        BEACON["Baken-Tracker / PLL / MM-Bake"]
    end
    subgraph AO["audio-feed + miniaudio"]
        AOUT["AudioOut<br/>AF-Gain · AF Mute<br/>48 kHz s16 mono"]
    end
    subgraph GUI["GUI-Thread (Qt)"]
        WF["WaterfallItem / TraceItem"]
        RADIO["app::Radio"]
    end
    subgraph MIC["miniaudio + plutotrx-mic"]
        AIN["AudioIn → Transmit::onChunk<br/>Boost · EQ · Mic-Gain · VOX<br/>16 kHz s16 mono"]
    end
    subgraph TXT["Thread plutotrx-tx"]
        TXC["TxAudioChain → Modulator → ALC<br/>→ Interpolator + NCO<br/>48 kHz → Gerätrate"]
    end
    subgraph PT["Thread plutotrx-ptt"]
        PTT["pttLoop · TxGuard::keyOn/keyOff"]
    end

    ANT((Antenne / LNB)) --> RXHW -->|"Deque raw_ (8 Blöcke)"| CHAIN
    RXHW --> SPEC
    CHAIN -->|"audioQueues_ (2 s)"| AOUT --> SPK((Lautsprecher))
    SPEC -->|"onSweep → Queue 16 → QueuedConnection"| WF
    CHAIN -. "tracker_ collect" .-> BEACON
    BEACON -. "pending Offset" .-> CHAIN
    MICIN((Mikrofon)) --> AIN -->|"writeTx s16 16 kHz → TxAudioFeed (×3, 1 s)"| TXC -->|"Block 16384"| TXHW --> ANT2((Antenne 2,4 GHz))
    PTT --> TXHW
    RADIO -->|"client_ call(...)"| CHAIN
    RADIO -->|"set_tx / set_ptt"| PTT

    UI["Hauptfenster<br/>Main.qml · VfoBlock · RigControls"]:::ctl --> RADIO
    SET["Einstellungen<br/>SettingsDialog.qml"]:::ctl -->|"Neu verbinden"| RADIO
    EXT["rigctld · MIDI · MX-Konsole<br/>Fußschalter"]:::ext -->|"RigctldPort"| RADIO
    NET["Netzdienst / RemoteRig"]:::ext -->|"Rig::call"| CHAIN
    TCI["TCI-Server<br/>Steuerung, Ton und I/Q"]:::ext
```

---

## 2. Empfang (RX), Detail

### 2.1 Threads und Queues im Empfang

| Grenze | Wo | Größe |
|---|---|---|
| `rx` → `dsp` | Deque `raw_`, Mutex `rawMutex_`, `rawReady_` (`rig/pluto_rig.cpp:473-481`) | höchstens 8 Blöcke (`kRawBlocks`, `:49`). Ist sie voll, fällt der älteste (`:475-478`) |
| `dsp` → `audio-feed` | `audioQueues_` je Leser, `readAudio` (`pluto_rig.cpp:638-670`) | 2 s (`kAudioSeconds`, `:52`) |
| `audio-feed` → miniaudio | `SpscRing<int16_t>` (`app/audio_out.cpp:46-50`) | lokal 500 ms, Vorlauf 120 ms; im Netz 1500/300 ms (`radio.cpp:1654`) |
| `dsp` → GUI | Callback `onSweep_` → Deque `sweeps_` → `deliverSweeps` (`radio.cpp:2525-2536`) | 16 Sweeps (`kMaxQueued`, `radio.cpp:42`) |
| `dsp` → `bake` | `tracker_->collect(block, index)` (`pluto_rig.cpp:597-601`) | Rückweg über `pending*`-Offsets (`pluto_rig_beacon.cpp:233-251`) |
| GUI → `dsp` | Setter nehmen `chainMutex_` (`pluto_rig.cpp:538-575`) oder legen `pending*` ab (`:1486-1510`) | wirkt ab dem nächsten Block |

### 2.2 Diagramm

```mermaid
flowchart LR
    classDef ctl fill:#fff3b0,stroke:#b08900,color:#000

    subgraph T_RX["Thread plutotrx-rx"]
        A1["IioBackend::readRx<br/>iio_backend.cpp:541-583<br/>s16 I/Q → cf32 (÷2048)<br/>Block 65 536 · Gerätrate"]
    end
    subgraph T_DSP["Thread plutotrx-dsp (PlutoRig::process, pluto_rig.cpp:509)"]
        A2["I/Q-Aufnahme/Wiedergabe<br/>pluto_rig.cpp:515-564<br/>cf32 · Gerätrate"]
        A3["NCO grob<br/>rx_chain.cpp:262<br/>cf32 · Gerätrate"]
        A4["Decimator (Polyphase-FIR)<br/>rx_chain.cpp:262 · resample.cpp:75-140<br/>Gerätrate → 48 kHz cf32"]
        A5["FractionalResampler + fineNco_<br/>rx_chain.cpp:263-268<br/>48 kHz cf32"]
        A6["ChannelFilter (Kaiser-Bandpass, FFT-FIR)<br/>rx_chain.cpp:358 · channel.cpp:150-238<br/>48 kHz analytisch"]
        A7["Pegel · fineApply · AutoNotch · Agc<br/>rx_chain.cpp:359-371<br/>48 kHz cf32"]
        A8["Demodulator je Mode<br/>rx_chain.cpp:376-385<br/>cf32 → float mono 48 kHz"]
        A9["OmlsaNr (nicht in Datenarten)<br/>rx_chain.cpp:391-393"]
        A10["RADE-Decoder voiceDecoder_<br/>rx_chain.cpp:395-397"]
        A11["Limiter → Output (Squelch, RX-Mute)<br/>rx_chain.cpp:408-412 · channel.cpp:619-644<br/>float 48 kHz"]
        A12["queueAudio float → s16 LE<br/>pluto_rig.cpp:627-652"]
        W1["WfmReceiver (nur WFM)<br/>rx_chain.cpp:313-344 · wfm.cpp:64-108"]
        S1["Spectrum::feedAll<br/>pluto_rig.cpp:573 · spectrum.cpp<br/>roher Block, vor NCO, FFT 8k-64k"]
        D1["Detail feedIf / feedAudio<br/>rx_chain.cpp:354-357, 398-407"]
    end
    subgraph T_AF["Thread audio-feed (audio_out.cpp:178)"]
        B1["Recorder::feed<br/>radio.cpp:1650 · s16 48 kHz"]
        B2["VolumeStage AF-Gain<br/>audio_out.cpp:208 · volume.h:33-53"]
    end
    subgraph T_MA["miniaudio-Callback (audio_out.cpp:217)"]
        B3["render: VU · AF Mute · Anti-VOX-Abgriff<br/>audio_out.cpp:217-282<br/>s16 mono 48 kHz, Periode 10 ms"]
    end
    subgraph T_GUI["GUI-Thread"]
        G1["WaterfallItem::addSweep<br/>waterfall_item.cpp:140"]
        G2["Detail-/S-Meter-Abfrage<br/>radio.cpp:846, 854 (200/100 ms)"]
    end

    A1 -->|"raw_ (8 Blöcke)"| A2 --> A3 --> A4 --> A5 --> A6 --> A7 --> A8 --> A9 --> A10 --> A11 --> A12
    A2 -->|"WFM"| W1 --> A9
    A2 --> S1
    A5 --> D1
    A10 --> D1
    A12 -->|"audioQueues_ (2 s)"| B1 --> B2 -->|"SpscRing 500 ms"| B3 --> LS((Lautsprecher))
    S1 -->|"Queue 16, QueuedConnection"| G1
    D1 -.->|"Pull read_detail_view"| G2

    C1(["Band-Auswahl · Spektrumklick · VFO-Eingabe<br/>Mausrad · Pfeiltasten · Speicher"]):::ctl -->|"LO-Frequenz (bei Bandwechsel)<br/>followBand pluto_rig_band.cpp:320"| A1
    C1 -->|"NCO-Frequenz<br/>setFrequency pluto_rig.cpp:950"| A3
    C2(["HW AGC Off/Slow/Fast<br/>HF-Verstärkung"]):::ctl -->|"gain_control_mode, hardwaregain<br/>applyGain pluto_rig.cpp:1244"| A1
    C3(["Abtastrate (Einstellungen)"]):::ctl -->|"Samplerate, FIR, Dezimation<br/>nur Neu verbinden"| A1
    C4(["RIT · Auto-RIT · Bake festlegen"]):::ctl -->|"RX-Ablage / Bakenoffset"| A3
    C5(["Filter FIL 0-3 · Filterbreite"]):::ctl -->|"Filterbandbreite<br/>applyFilter pluto_rig.cpp:1219"| A6
    C6(["Auto notch"]):::ctl -->|"Notch an/aus (nur USB/LSB)"| A7
    C7(["Mode"]):::ctl -->|"Demodulator, Filtersatz<br/>setRigMode pluto_rig.cpp:1000"| A8
    C8(["FM-Hub (Einstellungen)"]):::ctl -->|"fm_deviation"| A8
    C9(["NR Off/OM-LSA · NR-Level"]):::ctl -->|"nr_mode, nr_level"| A9
    C10(["SQL-Modus · SQL-Schwelle"]):::ctl -->|"squelch, squelch_on, squelch_mode<br/>applyOutput pluto_rig.cpp:1281"| A11
    C11(["RX Mute beim Senden · Mute-Tiefe"]):::ctl -->|"tx_rx_mute, tx_rx_mute_depth"| A11
    C12(["AF-Regler · AF-Set 1/2"]):::ctl -->|"AF-Gain 0-200 %"| B2
    C13(["AF Mute"]):::ctl -->|"afMuted_"| B3
    C14(["Lautsprecher-Gerät je AF-Set"]):::ctl -->|"Wiedergabegerät"| B3
    C15(["Span · Edge · Ref · Range<br/>Resolution · Window · Peaks"]):::ctl -->|"set_scope"| S1
    C16(["Speed · Unit · Max hold · Peak label<br/>Glättung · Aufteilung"]):::ctl -->|"nur Anzeige"| G1
```

### 2.3 Reihenfolge der Bearbeitung im schmalen Zweig

Belegt in `dsp/rx_chain.cpp:351-412`:
Abgriff Autotune (`:351-353`) → Abgriff Detail-ZF (`:354-357`) → Kanalfilter (`:358`) → Pegelmessung (`:359-367`) → Bakenfeinkorrektur `fineApply` (`:369`) → Auto-Notch (`:370`) → DSP-AGC (`:371`, bei „DSP AGC Off“ feste Verstärkung) → Demodulator (`:376-385`) → NR, nicht in Datenarten (`:391-393`) → RADE-Decoder (`:395-397`) → Abgriff Detail-NF (`:398-407`) → Limiter → Output mit Squelch und Lautstärkefaktor (`:408`) → `volumeLimiter_`, wenn der Faktor über 1 liegt (`:409-411`).
Danach außerhalb der Kette: Recording-Abgriff (`radio.cpp:1650`) → AF-Gain (`audio_out.cpp:208`) → AF Mute (`audio_out.cpp:268`). Beim Senden mischt der Recorder dort das gesendete Mikrofon dazu (`Recorder::feedMic` aus `Transmit::onChunk`, nach Mic Mute und VOX, 16 auf 48 kHz).

### 2.4 Demodulation je Betriebsart

| Mode | Verfahren | Beleg |
|---|---|---|
| USB, LSB, USB-D, LSB-D | Realteil des analytischen Signals nach dem Seitenbandfilter, LSB mit gespiegeltem Kernel | `rx_chain.cpp:380-384`, `channel.cpp:141-148` |
| CW, CW-R, CW-D, CW-R-D | wie SSB, NCO um `cw_pitch_hz` verschoben | `rx_chain.cpp:211-215` |
| AM | `AmDemodulator` (Hüllkurve) | `rx_chain.cpp:377-378`, `channel.cpp:456ff.` |
| FM (NFM wird zu FM) | `FmDemodulator`, Phasendifferenz, Hub 2,5 oder 5 kHz | `channel.cpp:536-555`, `pluto_rig.cpp:1003` |
| WFM | eigener Zweig `WfmReceiver`: ZF k·48 kHz, 75 kHz Hub, Deemphasis 50 µs. Kanalfilter, AGC und Notch fallen weg | `rx_chain.cpp:310-344`, `wfm.cpp:9-30, 78-107` |
| RADE, RADE2 | SSB-Pfad als Datenart (ohne NR), dann `RadeReceiver`, intern 8 kHz | `pluto_rig_rade.cpp:68-77`, `rx_chain.cpp:395`, `rade.h:31` |

### 2.5 Abzweige zur Anzeige

- **Wasserfall/Spektrum:** roher Geräteblock vor dem NCO bei voller Rate (`pluto_rig.cpp:573`), mit DC-Block (`spectrum.cpp:290-305`). FFT 8192 bis 65 536 (`pluto_rig.cpp:77-78`), Hop höchstens 8192, Mittelung über Speed (`applyClock`, `:1422-1432`). Ausgabe 2000 Punkte als Bytes 0..160 (`spectrum.h:18`, `spectrum.cpp:414-438`).
- **Detailansicht:** ZF-Abgriff nach Resampler und Fein-NCO, vor dem Kanalfilter. NF-Abgriff nach NR/RADE, vor Limiter und Lautstärke (`rx_chain.cpp:354-357, 398-407`). FFT 4096, Hop 2048 (`detail.cpp:14-15`). Die GUI holt sie alle 100 ms (`radio.cpp:854`).
- **S-Meter:** Spitze im Durchlass aus dem Wasserfall-Spektrum gegen die Kanalleistung der Bake je Bin als S9, auf direkten Bändern gegen einen festen Bezug (`pluto_rig_beacon.cpp:599-670`). Abfrage alle 200 ms (`radio.cpp:846`).

---

## 3. Senden (TX), Detail

### 3.1 Threads und Queues im Senden

| Grenze | Wo | Größe |
|---|---|---|
| miniaudio → `plutotrx-mic` | SPSC-Ring, Stücke zu 320 Werten = 20 ms (`app/audio_in.cpp:65, 137, 223-241`) | 1 s |
| `plutotrx-mic` → `plutotrx-tx` | `TxAudioFeed` mit Mutex (`rig/tx_feed.cpp:13-68`) | höchstens 1 s. Beim Überlauf fällt das Älteste (`:62-67`) |
| `plutotrx-tx` → Pluto | Kernelpuffer `kernelBuffersFor(tx_buffer_ms)` (`pluto_rig_util.h:112-118`, `pluto_rig_tx.cpp:117`) | Vorgabe 120 ms (`config_defaults.json:55`) |
| GUI/extern → `plutotrx-ptt` | `pttWanted_` (`pluto_rig_tx.cpp:405-415`), Thread `pttLoop` (`:419`) | – |

### 3.2 Diagramm

```mermaid
flowchart LR
    classDef ctl fill:#fff3b0,stroke:#b08900,color:#000

    subgraph T_CB["miniaudio-Callback"]
        M0["AudioIn<br/>audio_in.cpp:217-241<br/>16 kHz s16 mono (Stereo → Mitte)"]
    end
    subgraph T_MIC["Thread plutotrx-mic"]
        M1["Transmit::onChunk<br/>transmit.cpp:779<br/>20-ms-Stücke"]
        M2["VoiceKeyer::step / Recorder::step<br/>transmit.cpp:784-791<br/>ersetzen das Mikrofon"]
        M3["Boost ×10 → MicEqualizer::process<br/>(Low Cut + 11 Biquads) → Mic-Gain × Mute<br/>transmit.cpp:799-819 · float 16 kHz"]
        M4["Vox::process + Anti-VOX<br/>transmit.cpp:838-849"]
        M5["onDataChunk (USB-D/LSB-D)<br/>transmit.cpp:745-776<br/>roh, ohne EQ/Gain/VOX"]
        M6["RadeTx::speech (nur RADE)<br/>pluto_rig_rade.cpp:97-128<br/>16 kHz → 8 kHz Modem"]
    end
    subgraph T_TX["Thread plutotrx-tx (txLoop, pluto_rig_tx.cpp:245)"]
        X1["TxAudioFeed::pull<br/>tx_feed.cpp · Interpolator ×3 / ×6<br/>→ 48 kHz float"]
        X2["Tune-Ton / Roger-Peep ersetzen Audio<br/>pluto_rig_tx.cpp:347-361"]
        X3["TxAudioChain: Hochpass → Präsenz →<br/>Kompressor → Clipper → Bandpass → Limiter<br/>txaudio.h:1-9 · 48 kHz float"]
        X4["Modulator SSB/AM/FM, CwKeyer<br/>× drive, EnvelopeClipper<br/>txchain.cpp:218-275 · 48 kHz cf32"]
        X5["ALC (nur USB/LSB)<br/>txchain.cpp:276-281"]
        X6["Interpolator::shifted + NCO → Limiter<br/>txchain.cpp:282 · upconv.cpp:17-80<br/>48 kHz → Gerätrate cf32"]
        X7["IioBackend::writeTx<br/>iio_backend.cpp:636-671<br/>cf32 → s16 I/Q, Block 16 384"]
    end
    subgraph T_PTT["Thread plutotrx-ptt (pttLoop, pluto_rig_tx.cpp:419)"]
        P1["txLoCheck (TX-LO, ggf. Stream neu)<br/>pluto_rig_tx.cpp:178-226"]
        P2["TxGuard::allowTransmit → keyOn<br/>safety.cpp:298-381<br/>PTT-Ausgang · LO an · hardwaregain"]
        P3["TxGuard::keyOff<br/>safety.cpp:383-407"]
    end

    MIC((Mikrofon)) --> M0 -->|"SPSC 1 s"| M1 --> M2 --> M3 --> M4
    M1 -->|"Datenart"| M5
    M4 -->|"writeTx s16 16 kHz"| X1
    M5 --> X1
    M4 -->|"RADE"| M6 -->|"8 kHz"| X1
    X1 --> X2 --> X3 --> X4 --> X5 --> X6 --> X7 --> PLUTO((Pluto TX))
    P1 --> P2 --> X7
    P3 --> X7

    K1(["Mikrofon-Gerät je AF-Set<br/>Eingang vom Datenprogramm"]):::ctl -->|"Aufnahmegerät"| M0
    K2(["Voice-Keyer-Slots · Recording Play"]):::ctl -->|"Quelle + PTT"| M2
    K3(["+20 dB · EQ an · Presets · Low · Bänder"]):::ctl -->|"Boost, EQ-Gain, Low Cut"| M3
    K4(["MIC-Regler · Mic Mute"]):::ctl -->|"Mic-Gain dB, Stumm"| M3
    K5(["VOX · Schwelle · Delay · Anti-VOX"]):::ctl -->|"VOX-Parameter"| M4
    K6(["Tune: Sine · Two-tone · Pulsed · Noise · Speech noise"]):::ctl -->|"tx_tune_signal, sendet"| X2
    K7(["Roger beep · Peep-Pegel"]):::ctl -->|"roger_peep, roger_level"| X2
    K8(["Kompressor · Kompression · Clipping<br/>Präsenz · Hochpass · TBW"]):::ctl -->|"Audio-Parameter<br/>txAudioApply pluto_rig_tx.cpp:732"| X3
    K9(["Mode · FM-Hub · Clip auf Hüllkurve"]):::ctl -->|"Modulator"| X4
    K10(["Split · XIT · VFO A/B · Frequenz"]):::ctl -->|"TX-NCO / TX-LO<br/>txFollow pluto_rig_tx.cpp:123"| X6
    K10 --> P1
    K11(["Leistung · Tune-PWR"]):::ctl -->|"hardwaregain (TX-Dämpfung)<br/>refreshPower safety.cpp:332"| P2
    K12(["Höchstleistung · Sendepuffer<br/>(Einstellungen)"]):::ctl -->|"nur Neu verbinden"| P2
    K13(["PTT-Knopf · ^-Taste · Fußschalter<br/>rigctld T · MIDI/MX ptt"]):::ctl -->|"Transmit::setPtt → applyPtt<br/>transmit.cpp:494"| P1
    K14(["USB-Relais (Einstellungen)"]):::ctl -->|"PTT-Ausgang"| P2
```

### 3.3 PTT-Ablauf

Alle Quellen enden in `Transmit::setPtt` bzw. `Transmit::applyPtt` (`transmit.cpp:494, 530`): PTT-Knopf, ^-Taste (`main.cpp:262-267`), VOX, Voice-Keyer und Recording (queued, `transmit.cpp:822-824, 846`), Fußschalter (`app/foot_switch.cpp:20-35`), MIDI/MX `ptt_hold`/`ptt_toggle` (`midi_map.cpp:677-690, 794-808`) und rigctld `T` (`rigctld.cpp:606-618`, Weg über `radio.cpp:225-231`). Von dort geht `set_ptt` an `PlutoRig::setPtt` (`pluto_rig.cpp:1617`, `pluto_rig_tx.cpp:389`). Die Tune-Signale gehen nicht über `set_ptt`, sondern über `tx_tune` (`pluto_rig_tx.cpp:894-909, 1032`).

**Einschalten** im Thread `plutotrx-ptt`:
1. `txFollow` → `txLoCheck`. Muss der TX-LO auf die andere Seite, startet der Sendestrom neu, aber nur ungetastet (`pluto_rig_tx.cpp:198-224`).
2. `txAudioApply`, dann `TxGuard::allowTransmit` mit Bandveto und Taktprüfung (`safety.cpp:298-325`).
3. `keyOn` (`safety.cpp:339-381`): PTT-Ausgang (GPO, MIO oder USB-Relais auf PTT, jedes mit seiner Verzögerung, mindestens 30 ms), TX-LO `powerdown=0` und 20 ms warten, `hardwaregain` auf Sollleistung, Wächter starten, `ptt_lead_s` (0,05 s) warten.
4. `flushTxChain(true)`, `txchain_->key(true)`, `txOn_=true`, RX-Mute über `applyOutput` (`pluto_rig.cpp:1281-1300`, nicht in Datenarten).

**Ausschalten:** Erst die Nachläufe (RADE-Ende, CW-Haltezeit 0,8 s, Roger-Peep; `pluto_rig_rade.cpp:142-195`, `pluto_rig_tx.cpp:572-695`), dann `pttOff` (`pluto_rig_tx.cpp:483-524`) und `keyOff`: `ptt_tail_s` (0,05 s) warten, `hardwaregain` auf Ruhe (−40 dB), PTT-Ausgang lösen, Wächter stoppen, TX-LO nach 250 ms aus (`safety.cpp:53, 228-257, 383-407`).

**Sicherheit:** Wächter mit 900 s Sendedauer und 2 s Herzschlag (`safety.cpp:437-466`, `config_defaults.json:72-73`), Lease für rigctld (`rigctld.cpp:620-639, 905-910`), maximale Sendezeit für Fußschalter, MIDI und Konsole, gehalten wie rastend (0 bis 15 min, ab Werk 5, `Radio::pttMaxMinutes`). Die Leistung steigt nur über `setTxHardwaregainDb` (`safety.h:4-7`).

---

## 4. QO-100 als Variante des Signalwegs

QO-100 ist kein eigener Stream. Es ist eine andere Rechnung im selben Weg. Das Band gilt als QO-100, wenn die Frequenz zwischen 10,0 und 10,5 GHz liegt (`core/bands.h:22-23`, `bands.cpp:28-36`). Sonst gilt ein direktes Band von 70 MHz bis 6 GHz.

```mermaid
flowchart LR
    classDef ctl fill:#fff3b0,stroke:#b08900,color:#000

    subgraph RXQ["Empfang 10 489,5-10 490 MHz"]
        Q1["LNB (extern)<br/>lnb_lo_hz 9750 MHz + rx_offset_hz<br/>pluto_rig_band.cpp:252-258"]
        Q2["RX-LO fest: planRxLo<br/>qo100.cpp:178-225 · config.cpp:165<br/>below (≥1,344 MS/s) oder inside (768 kS/s)"]
        Q3["IioBackend::readRx<br/>ZF um 739 MHz · cf32 · Gerätrate"]
        Q4["RxChain::tune<br/>ZF = Downlink − LNB − beaconOffset<br/>qo100.cpp:154-156 · rx_chain.cpp:203-224<br/>NCO grob + fein"]
        Q5["RxChain (wie Abschnitt 2)<br/>48 kHz"]
        Q6["fineApply (PLL-Spur)<br/>rx_chain.cpp:281-304, 369"]
    end
    subgraph BQ["Thread plutotrx-bake (20 ms)"]
        B1["Grobsuche Bakenmuster ±600 kHz<br/>beacon_search.cpp:49-79"]
        B2["Feinmessung: NCO → 4 kHz, PLL 50 Hz<br/>beacon.cpp:85-177"]
        B3["BeaconGlide (4 s, 0,05 Hz)<br/>beaconglide.cpp:21-42"]
        B4["PSK-Bakentext 400 bit/s<br/>beacon.cpp:182-197"]
        B5["MM-Bake: NCO → 19,2 kHz<br/>eigener Worker, 6-s-Blöcke<br/>mmbeacon.cpp:475-558"]
    end
    subgraph TXQ["Senden 2400,005-2400,490 MHz"]
        U1["Uplink = Downlink − 8089,5 MHz<br/>qo100.h:17 · qo100.cpp:158"]
        U2["TX-LO: planTxLo, 25 kHz Abstand<br/>keepTxLo mit 5 kHz Hysterese<br/>qo100.cpp:227-291"]
        U3["TxChain NCO ±0,8·Rate/2<br/>txchain.cpp:156-187"]
        U4["uplinkVeto: außerhalb NB / auf Bake<br/>qo100.cpp:164-176"]
    end

    SAT((QO-100)) --> Q1 --> Q2 --> Q3 --> Q4 --> Q5 --> Q6
    Q3 -. "tracker_ collect, pluto_rig.cpp:597" .-> B1 --> B2 --> B3
    B3 -. "pendingChainBeaconOffset_<br/>pluto_rig_beacon.cpp:233-251" .-> Q4
    B2 -. "setPllSource" .-> Q6
    B2 --> B4
    B2 -->|"nur eingerastet"| B5
    U1 --> U2 --> U3 --> U4 --> SAT2((QO-100 Uplink))
    NOTX["Bakenkorrektur wirkt nie auf den Uplink<br/>pluto_rig_beacon.cpp:201-202"]
    B3 -.- NOTX

    L1(["QO-100 RX-Konverter (LNB)<br/>Einstellungen"]):::ctl -->|"lnb_lo_hz, Neu verbinden"| Q1
    L2(["RX-Offset"]):::ctl -->|"rx_offset_hz, Neu verbinden"| Q1
    L3(["Abtastrate"]):::ctl -->|"LO-Lage below/inside"| Q2
    L4(["Klick ins Bakenbild · Auto"]):::ctl -->|"pinBeacon / unpinBeacon"| B1
    L5(["Decode"]):::ctl -->|"Popup Bakentext"| B4
    L6(["TX-Offset"]):::ctl -->|"tx_offset_hz, sofort"| U3
    L7(["Split · XIT · Frequenz"]):::ctl -->|"Uplink-Frequenz"| U1
    L8(["Auto-VFO · Auto-RIT"]):::ctl -->|"VFO bzw. RIT-Ablage<br/>nur USB/LSB auf QO-100"| Q4
    L9(["Empfang kalibrieren · Messung übernehmen"]):::ctl -->|"rx_gain_db, manual, Rauschboden"| Q3
```

Was nur auf QO-100 gilt:
- **Bake wirkt nur auf den Empfang.** Der Pluto-LO wird nicht verstellt. Die Korrektur geht als `beaconOffset` in die ZF-Rechnung des Software-NCO und in den Wasserfall (`pluto_rig.cpp:1486-1498`, `spectrum.cpp:190-193`). Auf den Uplink wirkt sie nie (`pluto_rig_beacon.cpp:201-202`). Die XO-Korrektur wird nur gelesen (`safety.cpp:70-91`).
- **Auf direkten Bändern ruhen** Bake, PLL und Bakenbild (`pluto_rig.cpp:594-600`). Der RX-LO liegt dort ein Fünftel der Rate unter der Frequenz und läuft nach (`bands.cpp:96-108`, `pluto_rig_band.cpp:305-316`).
- **Gesperrt** sind auf QO-100 AM, FM und CW beim Senden (`pluto_rig_tx.cpp:550-561`).
- **Auto-VFO/Auto-RIT** zapfen das 48-kHz-Basisband ab (`rx_chain.cpp:351-353`), rechnen auf 8 kHz in eigenen Threads und laufen nur in USB/LSB auf QO-100 (`pluto_rig_autotune.cpp:1-14, 514-521`).
- **HSModem-Gegenstelle:** `QWebSocketServer` auf 127.0.0.1:40134 im GUI-Thread, sendet nur (`hsmodem_feed.cpp:83, 92-93`).

---

## 5. TCI und die tatsächlichen externen Steuerwege

Der **TCI-Server** (`app/tci_server.cpp`, Protokoll 2.1 in `app/tci_protocol.cpp`) läuft in einem eigenen Thread, damit der Ton weiterläuft, wenn die Oberfläche stockt. Befehle gehen über denselben Adapter `RigctldPort` wie rigctld. Der Empfangston kommt aus dem Zulauf der Soundkarte (vor AF), der Sendeton geht über `Transmit::streamAudio` am Mikrofonweg vorbei. Je ein fester Pegel (`tciRxDb`, `tciTxDb`, −30 bis +12 dB) wirkt im Server, danach wird auf Vollausschlag begrenzt. Die Anforderungen (TX_CHRONO) folgen dem Füllstand des Sendepuffers. Die PTT fällt, wenn die Verbindung endet, 3 s lang kein Ton kommt oder der Bediener die PTT drückt. Das I/Q zweigt im Rig direkt nach dem Empfang ab, vor der Empfangskette: `IqStreams` (`rig/iq_stream.cpp`, Thread `styxmtr-iq`) mischt den Ausschnitt samt Bakenkorrektur auf seine Mitte und bringt ihn auf 48 bis 384 kHz. Der Thread `styxmtr-tci-iq` holt ihn mit `iq_stream_read` ab, auch über das Netz, und der Server teilt ihn auf die Rate jedes Programms herunter. S-Meter (`RX_SENSORS`, S9 = −93 dBm) und Sendewerte (`TX_SENSORS`, Spitze am Ausgang des Pluto, SWR nicht gemessen) bekommt nur, wer sie anfordert. Ein über `TUNE` eingeschaltetes Tune gehört wie die PTT dem Programm und geht mit dessen Verbindung aus. Der Server ist ab Werk aus und lauscht nur auf 127.0.0.1.

Das Diagramm zeigt, was von außen eingreift.

```mermaid
flowchart LR
    classDef ext fill:#e0e0ff,stroke:#5050a0,color:#000
    classDef missing fill:#ffffff,stroke:#c00000,stroke-dasharray: 5 5,color:#c00000

    R1["rigctld-Server TCP 4532<br/>rigctld.cpp"]:::ext
    R2["MIDI Engine<br/>midi.cpp · midi_map.cpp:117-167"]:::ext
    R3["MX Creative Console (HID++)<br/>console.cpp · console_protocol.cpp"]:::ext
    R4["Fußschalter CTS/DSR/DCD<br/>app/foot_switch.cpp"]:::ext
    R5["Netzdienst Session<br/>service/session.cpp:213-253"]:::ext
    R6["TCI-Server WebSocket 50001<br/>tci_server.cpp"]:::ext

    PORT["RigctldPort (Adapter)<br/>radio.cpp:172ff."]
    RADIO["app::Radio<br/>setFrequency · setMode · setRx · setScope · setVfo"]
    TX["app::Transmit<br/>setPtt · setTx · Mic/VOX/EQ"]
    RIG["PlutoRig::call<br/>pluto_rig.cpp:1605-1851"]
    NV["Neu verbinden<br/>reconnectForSettings radio.cpp:1376"]

    R1 -->|"f/F · m/M · t/T · L/U · j/J · z/Z · n/N · E/G"| PORT
    R2 -->|"vfo_dyn · mode:* · level:* · switch:* · ptt_*"| PORT
    R3 -->|"dieselbe midi::Engine, console.cpp:342"| PORT
    R4 -->|"setPtt"| PORT
    PORT -->|"setFrequency/setMode"| RADIO
    PORT -->|"setPtt"| TX
    PORT -->|"setControl area/key, radio.cpp:324-456"| RADIO
    PORT -->|"radio/power_max_dbm"| NV
    RADIO -->|"client_ call"| RIG
    TX -->|"set_ptt · set_tx"| RIG
    R5 -->|"call(name) unverändert<br/>nur Namen aus rig names()"| RIG
    R6 -->|"VFO · MODULATION · DRIVE"| PORT
    R6 -->|"TRX · Audio"| TX
```

Welche Stufen die Kommandos treffen, steht in der Matrix im Block „Externe Steuerwege“. Zusammengefasst:

| Kommando | Stufe |
|---|---|
| rigctld `F`, TCI `VFO`/`DDS`/`IF`, MIDI `vfo`/`vfo_dyn` | RX-NCO, bei Bandwechsel RX-LO; TX-NCO folgt |
| TCI `VFO:0,1`/`IF:0,1`, `SPLIT_ENABLE` | der nicht gehörte VFO über `set_vfo_frequency`; bei Split folgt der TX-NCO, der Empfang bleibt |
| rigctld `M`, TCI `MODULATION`, MIDI `mode:*` | Demodulator, Modulator, Filtersatz |
| rigctld `T`, MIDI `ptt_hold`/`ptt_toggle` | PTT (`Transmit::setPtt`) |
| TCI `TRX` | PTT mit eigenem Ton (`Transmit::startStream`), ohne laufenden Ton `Transmit::setPtt` |
| TCI `TUNE`, `TUNE_DRIVE` | Sendekette über `set_tx` (`tx_tune`, `tx_tune_power`) |
| TCI `RX_FILTER_BAND`, `VOLUME`/`RX_VOLUME`, `MUTE`/`RX_MUTE`, `RX_NR_ENABLE`, `RX_ANF_ENABLE`, `SQL_*`, `AGC_MODE`, `AGC_GAIN` | Empfangskette über `set_rx` |
| `L AF/RF/SQL/NR/AGC`, `FILTER`, `FILTER_WIDTH`, `NR_MODE`, `SQUELCH_MODE`, `FM_DEVIATION` | Empfangskette über `set_rx` |
| `L RFPOWER/COMP/CLIP/TBW/PRESENCE/HIGHPASS/ROGER_*/TUNE_*` | Sendekette über `set_tx` |
| `L MICGAIN`, `VOX*`, `EQ_*` | Mikrofonweg in `Transmit` |
| `L SPAN/EDGE/REF/RANGE/RESOLUTION/WINDOW/PEAKS/SPEED` | Spektrum über `set_scope` (Speed nur UI) |
| `J/Z` | RIT/XIT-Ablage |
| `L POWER_MAX` | Höchstleistung, löst Neu verbinden aus |
