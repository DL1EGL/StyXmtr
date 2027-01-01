# StyXmtr: Signal Flow Plan

As of 4 December 2026, code of StyXmtr 0.7.1b16 (commit `f786fe9`). All paths are relative to `src/`.
Every statement points to the code. Where we only derived something or did not follow it to the end,
it says "(unsure)" or "(derived)". Every control is mapped in [Control-Matrix.md](Control-Matrix.md).
German original: [Signalablaufplan.md](Signalablaufplan.md).

## 0. How the code is built

1. `app/main.cpp:117-306` starts Qt, reads the INI file (`app::useSettingsFile`, `settings_file.cpp`), creates an `app::Radio` and loads `qml/Main.qml`.
2. `app::Radio` (`app/radio.h`, `radio.cpp`) is the only bridge between QML and the device. QML uses its properties and `Q_INVOKABLE`s, and Radio calls the rig **by name**: `client_->call("set_rx", …)`.
3. The rig is an interface with `call(name, args)` (`rig/rig.h`). The contract comes from LogRunner/plutotrx (`contract/`). Behind it sits either `PlutoRig` (local), `RemoteRig` (service on the network, `app/remote_rig.cpp`) or `FakeRig` (simulated transponder).
4. `PlutoRig::call` dispatches the names to the setters (`rig/pluto_rig.cpp:1605-1851`): `set_frequency`, `set_rig_mode`, `set_rx`, `set_tx`, `set_vfo`, `set_scope`, `set_ptt` and more.
5. The hardware sits behind `device::Backend`. `IioBackend` (`device/iio_backend.cpp`) talks to libiio, `SynthBackend` provides the simulation.
6. The processing stages live in `dsp/`: `RxChain` (receive), `TxChain` and `TxAudioChain` (transmit), `Spectrum`, `Detail`, beacon and multimedia decoders.
7. When it opens, `PlutoRig` starts its own threads: `rx`, `dsp`, `bake` (beacon), `tx` and `ptt` (`pluto_rig.cpp:343-352`), plus threads for Auto-VFO, Auto-RIT, roger beep, CW hang time and the end of a RADE over when needed.
8. Audio runs through miniaudio: `AudioOut` (thread `audio-feed` and callback) and `AudioIn` (callback and thread `plutotrx-mic`). `Transmit` and `Radio` control both (`app/audio_out.cpp`, `audio_in.cpp`, `transmit.cpp`).
9. External control (rigctld, MIDI, MX Creative Console, foot switch) goes through one shared adapter, `RigctldPort` (`radio.cpp:172ff.`), into the same Radio methods. The network service (`service/session.cpp`) passes `call`s straight to `Rig::call`.
10. The TCI server (`app/tci_server.cpp`) carries control, meters, receive and transmit audio and I/Q, but no spots and no CW (section 5).

**Two user interfaces?** There is no separate touch interface. There are two layouts that use the same components in a different arrangement: `Theme.store.layout`, evaluated in `qml/Main.qml:370`. Touch gestures are missing except for two `TapHandler`s (`FrequencyDisplay.qml:61`, `AudioPanel.qml:81`). `StepWheel` accepts mouse and touchpad only, no touchscreen (`StepWheel.qml:13`). The control matrix lists where the layouts differ.

### Legend

- Rectangle: a processing stage with class/function, rate and format.
- Rounded and yellow: a control. The labelled arrow points to the stage it acts on.
- Grey frame (subgraph): a thread. An arrow leaving a frame crosses a thread boundary, and the queue is named on the arrow.
- `cf32` = `std::complex<float>`, `s16` = 16-bit integer.

### About the sample rate

There is **one** IQ rate for all bands, for RX and TX alike (`radio.cpp:1174-1178`). Allowed are 768 000, 1 344 000, 2 304 000 and 3 072 000 Hz (`radio.cpp:1172`). The configuration says 1 344 000 (`core/config_defaults.json:9, 45`). A new installation, however, writes 768 000 into the INI file (`settings_file.cpp:46-52`), and that value overrides the configuration when the device opens (`radio.cpp:1717`). The rate is negotiated with the device (`pluto_rig.cpp:242-248`). It only changes through "reconnect". So QO-100 has no rate of its own. The rate does decide where the receive LO sits on QO-100 (section 4).

---

## 1. Overview

```mermaid
flowchart LR
    classDef ctl fill:#fff3b0,stroke:#b08900,color:#000
    classDef ext fill:#e0e0ff,stroke:#5050a0,color:#000
    classDef missing fill:#ffffff,stroke:#c00000,stroke-dasharray: 5 5,color:#c00000

    subgraph HW["ADALM-Pluto / AD9361"]
        RXHW["RX LO + ADC + FIR<br/>IioBackend::readRx<br/>s16 I/Q → cf32"]
        TXHW["TX LO + DAC + FIR<br/>IioBackend::writeTx<br/>cf32 → s16 I/Q"]
    end

    subgraph RXT["Thread plutotrx-rx / -dsp"]
        CHAIN["RxChain<br/>NCO → decimator → 48 kHz<br/>filter · notch · AGC · demod · NR · squelch"]
        SPEC["Spectrum::feedAll<br/>full rate, before the NCO"]
    end
    subgraph BT["Thread plutotrx-bake"]
        BEACON["Beacon tracker / PLL / MM beacon"]
    end
    subgraph AO["audio-feed + miniaudio"]
        AOUT["AudioOut<br/>AF gain · AF mute<br/>48 kHz s16 mono"]
    end
    subgraph GUI["GUI thread (Qt)"]
        WF["WaterfallItem / TraceItem"]
        RADIO["app::Radio"]
    end
    subgraph MIC["miniaudio + plutotrx-mic"]
        AIN["AudioIn → Transmit::onChunk<br/>boost · EQ · mic gain · VOX<br/>16 kHz s16 mono"]
    end
    subgraph TXT["Thread plutotrx-tx"]
        TXC["TxAudioChain → modulator → ALC<br/>→ interpolator + NCO<br/>48 kHz → device rate"]
    end
    subgraph PT["Thread plutotrx-ptt"]
        PTT["pttLoop · TxGuard::keyOn/keyOff"]
    end

    ANT((Antenna / LNB)) --> RXHW -->|"deque raw_ (8 blocks)"| CHAIN
    RXHW --> SPEC
    CHAIN -->|"audioQueues_ (2 s)"| AOUT --> SPK((Speaker))
    SPEC -->|"onSweep → queue 16 → QueuedConnection"| WF
    CHAIN -. "tracker_ collect" .-> BEACON
    BEACON -. "pending offset" .-> CHAIN
    MICIN((Microphone)) --> AIN -->|"writeTx s16 16 kHz → TxAudioFeed (×3, 1 s)"| TXC -->|"block 16384"| TXHW --> ANT2((Antenna 2.4 GHz))
    PTT --> TXHW
    RADIO -->|"client_ call(...)"| CHAIN
    RADIO -->|"set_tx / set_ptt"| PTT

    UI["Main window<br/>Main.qml · VfoBlock · RigControls"]:::ctl --> RADIO
    SET["Settings<br/>SettingsDialog.qml"]:::ctl -->|"reconnect"| RADIO
    EXT["rigctld · MIDI · MX Console<br/>foot switch"]:::ext -->|"RigctldPort"| RADIO
    NET["Network service / RemoteRig"]:::ext -->|"Rig::call"| CHAIN
    TCI["TCI server<br/>control, audio and I/Q"]:::ext
```

---

## 2. Receive (RX) in detail

### 2.1 Threads and queues on receive

| Boundary | Where | Size |
|---|---|---|
| `rx` → `dsp` | deque `raw_`, mutex `rawMutex_`, `rawReady_` (`rig/pluto_rig.cpp:473-481`) | at most 8 blocks (`kRawBlocks`, `:49`). When full, the oldest is dropped (`:475-478`) |
| `dsp` → `audio-feed` | `audioQueues_` per reader, `readAudio` (`pluto_rig.cpp:638-670`) | 2 s (`kAudioSeconds`, `:52`) |
| `audio-feed` → miniaudio | `SpscRing<int16_t>` (`app/audio_out.cpp:46-50`) | local 500 ms with 120 ms lead; over the network 1500/300 ms (`radio.cpp:1654`) |
| `dsp` → GUI | callback `onSweep_` → deque `sweeps_` → `deliverSweeps` (`radio.cpp:2525-2536`) | 16 sweeps (`kMaxQueued`, `radio.cpp:42`) |
| `dsp` → `bake` | `tracker_->collect(block, index)` (`pluto_rig.cpp:597-601`) | the way back is the `pending*` offsets (`pluto_rig_beacon.cpp:233-251`) |
| GUI → `dsp` | setters take `chainMutex_` (`pluto_rig.cpp:538-575`) or leave a `pending*` value (`:1486-1510`) | applies from the next block |

### 2.2 Diagram

```mermaid
flowchart LR
    classDef ctl fill:#fff3b0,stroke:#b08900,color:#000

    subgraph T_RX["Thread plutotrx-rx"]
        A1["IioBackend::readRx<br/>iio_backend.cpp:541-583<br/>s16 I/Q → cf32 (÷2048)<br/>block 65 536 · device rate"]
    end
    subgraph T_DSP["Thread plutotrx-dsp (PlutoRig::process, pluto_rig.cpp:509)"]
        A2["I/Q record/playback<br/>pluto_rig.cpp:515-564<br/>cf32 · device rate"]
        A3["Coarse NCO<br/>rx_chain.cpp:262<br/>cf32 · device rate"]
        A4["Decimator (polyphase FIR)<br/>rx_chain.cpp:262 · resample.cpp:75-140<br/>device rate → 48 kHz cf32"]
        A5["FractionalResampler + fineNco_<br/>rx_chain.cpp:263-268<br/>48 kHz cf32"]
        A6["ChannelFilter (Kaiser band-pass, FFT FIR)<br/>rx_chain.cpp:358 · channel.cpp:150-238<br/>48 kHz analytic"]
        A7["Level · fineApply · AutoNotch · Agc<br/>rx_chain.cpp:359-371<br/>48 kHz cf32"]
        A8["Demodulator per mode<br/>rx_chain.cpp:376-385<br/>cf32 → float mono 48 kHz"]
        A9["OmlsaNr (not in data modes)<br/>rx_chain.cpp:391-393"]
        A10["RADE decoder voiceDecoder_<br/>rx_chain.cpp:395-397"]
        A11["Limiter → Output (squelch, RX mute)<br/>rx_chain.cpp:408-412 · channel.cpp:619-644<br/>float 48 kHz"]
        A12["queueAudio float → s16 LE<br/>pluto_rig.cpp:627-652"]
        W1["WfmReceiver (WFM only)<br/>rx_chain.cpp:313-344 · wfm.cpp:64-108"]
        S1["Spectrum::feedAll<br/>pluto_rig.cpp:573 · spectrum.cpp<br/>raw block, before NCO, FFT 8k-64k"]
        D1["Detail feedIf / feedAudio<br/>rx_chain.cpp:354-357, 398-407"]
    end
    subgraph T_AF["Thread audio-feed (audio_out.cpp:178)"]
        B1["Recorder::feed<br/>radio.cpp:1650 · s16 48 kHz"]
        B2["VolumeStage AF gain<br/>audio_out.cpp:208 · volume.h:33-53"]
    end
    subgraph T_MA["miniaudio callback (audio_out.cpp:217)"]
        B3["render: VU · AF mute · anti-VOX tap<br/>audio_out.cpp:217-282<br/>s16 mono 48 kHz, 10 ms period"]
    end
    subgraph T_GUI["GUI thread"]
        G1["WaterfallItem::addSweep<br/>waterfall_item.cpp:140"]
        G2["Detail / S meter polling<br/>radio.cpp:846, 854 (200/100 ms)"]
    end

    A1 -->|"raw_ (8 blocks)"| A2 --> A3 --> A4 --> A5 --> A6 --> A7 --> A8 --> A9 --> A10 --> A11 --> A12
    A2 -->|"WFM"| W1 --> A9
    A2 --> S1
    A5 --> D1
    A10 --> D1
    A12 -->|"audioQueues_ (2 s)"| B1 --> B2 -->|"SpscRing 500 ms"| B3 --> LS((Speaker))
    S1 -->|"queue 16, QueuedConnection"| G1
    D1 -.->|"pull read_detail_view"| G2

    C1(["Band choice · spectrum click · VFO entry<br/>mouse wheel · arrow keys · memories"]):::ctl -->|"LO frequency (on band change)<br/>followBand pluto_rig_band.cpp:320"| A1
    C1 -->|"NCO frequency<br/>setFrequency pluto_rig.cpp:950"| A3
    C2(["HW AGC Off/Slow/Fast<br/>RF gain"]):::ctl -->|"gain_control_mode, hardwaregain<br/>applyGain pluto_rig.cpp:1244"| A1
    C3(["Sample rate (settings)"]):::ctl -->|"sample rate, FIR, decimation<br/>reconnect only"| A1
    C4(["RIT · Auto-RIT · pin beacon"]):::ctl -->|"RX offset / beacon offset"| A3
    C5(["Filter FIL 0-3 · filter width"]):::ctl -->|"filter bandwidth<br/>applyFilter pluto_rig.cpp:1219"| A6
    C6(["Auto notch"]):::ctl -->|"notch on/off (USB/LSB only)"| A7
    C7(["Mode"]):::ctl -->|"demodulator, filter set<br/>setRigMode pluto_rig.cpp:1000"| A8
    C8(["FM deviation (settings)"]):::ctl -->|"fm_deviation"| A8
    C9(["NR Off/OM-LSA · NR level"]):::ctl -->|"nr_mode, nr_level"| A9
    C10(["SQL mode · SQL threshold"]):::ctl -->|"squelch, squelch_on, squelch_mode<br/>applyOutput pluto_rig.cpp:1281"| A11
    C11(["RX mute on TX · mute depth"]):::ctl -->|"tx_rx_mute, tx_rx_mute_depth"| A11
    C12(["AF slider · AF-Set 1/2"]):::ctl -->|"AF gain 0-200 %"| B2
    C13(["AF Mute"]):::ctl -->|"afMuted_"| B3
    C14(["Speaker device per AF set"]):::ctl -->|"playback device"| B3
    C15(["Span · Edge · Ref · Range<br/>Resolution · Window · Peaks"]):::ctl -->|"set_scope"| S1
    C16(["Speed · Unit · Max hold · Peak label<br/>smoothing · split"]):::ctl -->|"display only"| G1
```

### 2.3 Order of processing in the narrow path

Shown in `dsp/rx_chain.cpp:351-412`:
Autotune tap (`:351-353`) → detail IF tap (`:354-357`) → channel filter (`:358`) → level measurement (`:359-367`) → fine beacon correction `fineApply` (`:369`) → auto notch (`:370`) → DSP AGC (`:371`, a fixed gain with "DSP AGC Off") → demodulator (`:376-385`) → NR, not in data modes (`:391-393`) → RADE decoder (`:395-397`) → detail AF tap (`:398-407`) → limiter → output with squelch and volume factor (`:408`) → `volumeLimiter_` when the factor is above 1 (`:409-411`).
After that, outside the chain: recording tap (`radio.cpp:1650`) → AF gain (`audio_out.cpp:208`) → AF mute (`audio_out.cpp:268`).

### 2.4 Demodulation per mode

| Mode | Method | Code |
|---|---|---|
| USB, LSB, USB-D, LSB-D | real part of the analytic signal after the sideband filter, LSB with a mirrored kernel | `rx_chain.cpp:380-384`, `channel.cpp:141-148` |
| CW, CW-R, CW-D, CW-R-D | like SSB, NCO shifted by `cw_pitch_hz` | `rx_chain.cpp:211-215` |
| AM | `AmDemodulator` (envelope) | `rx_chain.cpp:377-378`, `channel.cpp:456ff.` |
| FM (NFM maps to FM) | `FmDemodulator`, phase difference, deviation 2.5 or 5 kHz | `channel.cpp:536-555`, `pluto_rig.cpp:1003` |
| WFM | own path `WfmReceiver`: IF k·48 kHz, 75 kHz deviation, 50 µs de-emphasis. Channel filter, AGC and notch are skipped | `rx_chain.cpp:310-344`, `wfm.cpp:9-30, 78-107` |
| RADE, RADE2 | SSB path as a data mode (no NR), then `RadeReceiver`, 8 kHz inside | `pluto_rig_rade.cpp:68-77`, `rx_chain.cpp:395`, `rade.h:31` |

### 2.5 Taps for the displays

- **Waterfall/spectrum:** the raw device block before the NCO at full rate (`pluto_rig.cpp:573`), with a DC block (`spectrum.cpp:290-305`). FFT 8192 to 65 536 (`pluto_rig.cpp:77-78`), hop at most 8192, averaging set by Speed (`applyClock`, `:1422-1432`). Output is 2000 points as bytes 0..160 (`spectrum.h:18`, `spectrum.cpp:414-438`).
- **Detail view:** IF tap after the resampler and fine NCO, before the channel filter. AF tap after NR/RADE, before limiter and volume (`rx_chain.cpp:354-357, 398-407`). FFT 4096, hop 2048 (`detail.cpp:14-15`). The GUI polls it every 100 ms (`radio.cpp:854`).
- **S meter:** peak inside the passband taken from the waterfall spectrum, against the beacon's channel power per bin as S9; on direct bands against a fixed reference (`pluto_rig_beacon.cpp:599-670`). Polled every 200 ms (`radio.cpp:846`).

---

## 3. Transmit (TX) in detail

### 3.1 Threads and queues on transmit

| Boundary | Where | Size |
|---|---|---|
| miniaudio → `plutotrx-mic` | SPSC ring, chunks of 320 samples = 20 ms (`app/audio_in.cpp:65, 137, 223-241`) | 1 s |
| `plutotrx-mic` → `plutotrx-tx` | `TxAudioFeed` with a mutex (`rig/tx_feed.cpp:13-68`) | at most 1 s. On overflow the oldest is dropped (`:62-67`) |
| `plutotrx-tx` → Pluto | kernel buffers `kernelBuffersFor(tx_buffer_ms)` (`pluto_rig_util.h:112-118`, `pluto_rig_tx.cpp:117`) | default 120 ms (`config_defaults.json:55`) |
| GUI/external → `plutotrx-ptt` | `pttWanted_` (`pluto_rig_tx.cpp:405-415`), thread `pttLoop` (`:419`) | – |

### 3.2 Diagram

```mermaid
flowchart LR
    classDef ctl fill:#fff3b0,stroke:#b08900,color:#000

    subgraph T_CB["miniaudio callback"]
        M0["AudioIn<br/>audio_in.cpp:217-241<br/>16 kHz s16 mono (stereo → mid)"]
    end
    subgraph T_MIC["Thread plutotrx-mic"]
        M1["Transmit::onChunk<br/>transmit.cpp:779<br/>20 ms chunks"]
        M2["VoiceKeyer::step / Recorder::step<br/>transmit.cpp:784-791<br/>replace the microphone"]
        M3["Boost ×10 → MicEqualizer::process<br/>(low cut + 11 biquads) → mic gain × mute<br/>transmit.cpp:799-819 · float 16 kHz"]
        M4["Vox::process + anti-VOX<br/>transmit.cpp:838-849"]
        M5["onDataChunk (USB-D/LSB-D)<br/>transmit.cpp:745-776<br/>raw, no EQ/gain/VOX"]
        M6["RadeTx::speech (RADE only)<br/>pluto_rig_rade.cpp:97-128<br/>16 kHz → 8 kHz modem"]
    end
    subgraph T_TX["Thread plutotrx-tx (txLoop, pluto_rig_tx.cpp:245)"]
        X1["TxAudioFeed::pull<br/>tx_feed.cpp · interpolator ×3 / ×6<br/>→ 48 kHz float"]
        X2["Tune tone / roger beep replace audio<br/>pluto_rig_tx.cpp:347-361"]
        X3["TxAudioChain: high-pass → presence →<br/>compressor → clipper → band-pass → limiter<br/>txaudio.h:1-9 · 48 kHz float"]
        X4["Modulator SSB/AM/FM, CwKeyer<br/>× drive, EnvelopeClipper<br/>txchain.cpp:218-275 · 48 kHz cf32"]
        X5["ALC (USB/LSB only)<br/>txchain.cpp:276-281"]
        X6["Interpolator::shifted + NCO → limiter<br/>txchain.cpp:282 · upconv.cpp:17-80<br/>48 kHz → device rate cf32"]
        X7["IioBackend::writeTx<br/>iio_backend.cpp:636-671<br/>cf32 → s16 I/Q, block 16 384"]
    end
    subgraph T_PTT["Thread plutotrx-ptt (pttLoop, pluto_rig_tx.cpp:419)"]
        P1["txLoCheck (TX LO, restart stream if needed)<br/>pluto_rig_tx.cpp:178-226"]
        P2["TxGuard::allowTransmit → keyOn<br/>safety.cpp:298-381<br/>PTT output · LO on · hardwaregain"]
        P3["TxGuard::keyOff<br/>safety.cpp:383-407"]
    end

    MIC((Microphone)) --> M0 -->|"SPSC 1 s"| M1 --> M2 --> M3 --> M4
    M1 -->|"data mode"| M5
    M4 -->|"writeTx s16 16 kHz"| X1
    M5 --> X1
    M4 -->|"RADE"| M6 -->|"8 kHz"| X1
    X1 --> X2 --> X3 --> X4 --> X5 --> X6 --> X7 --> PLUTO((Pluto TX))
    P1 --> P2 --> X7
    P3 --> X7

    K1(["Microphone device per AF set<br/>input from the data program"]):::ctl -->|"capture device"| M0
    K2(["Voice keyer slots · recording play"]):::ctl -->|"source + PTT"| M2
    K3(["+20 dB · EQ on · presets · Low · bands"]):::ctl -->|"boost, EQ gain, low cut"| M3
    K4(["MIC slider · Mic Mute"]):::ctl -->|"mic gain dB, mute"| M3
    K5(["VOX · threshold · delay · anti-VOX"]):::ctl -->|"VOX parameters"| M4
    K6(["Tune: Sine · Two-tone · Pulsed · Noise · Speech noise"]):::ctl -->|"tx_tune_signal, transmits"| X2
    K7(["Roger beep · beep level"]):::ctl -->|"roger_peep, roger_level"| X2
    K8(["Compressor · compression · clipping<br/>presence · high-pass · TBW"]):::ctl -->|"audio parameters<br/>txAudioApply pluto_rig_tx.cpp:732"| X3
    K9(["Mode · FM deviation · envelope clipping"]):::ctl -->|"modulator"| X4
    K10(["Split · XIT · VFO A/B · frequency"]):::ctl -->|"TX NCO / TX LO<br/>txFollow pluto_rig_tx.cpp:123"| X6
    K10 --> P1
    K11(["Power · TX tune power"]):::ctl -->|"hardwaregain (TX attenuation)<br/>refreshPower safety.cpp:332"| P2
    K12(["Maximum power · TX buffer<br/>(settings)"]):::ctl -->|"reconnect only"| P2
    K13(["PTT key · ^ key · foot switch<br/>rigctld T · MIDI/MX ptt"]):::ctl -->|"Transmit::setPtt → applyPtt<br/>transmit.cpp:494"| P1
    K14(["USB relay (settings)"]):::ctl -->|"PTT output"| P2
```

### 3.3 PTT sequence

All sources end in `Transmit::setPtt` or `Transmit::applyPtt` (`transmit.cpp:494, 530`): the PTT key, the ^ key (`main.cpp:262-267`), VOX, voice keyer and recording (queued, `transmit.cpp:822-824, 846`), foot switch (`app/foot_switch.cpp:20-35`), MIDI/MX `ptt_hold`/`ptt_toggle` (`midi_map.cpp:677-690, 794-808`) and rigctld `T` (`rigctld.cpp:606-618`, via `radio.cpp:225-231`). From there `set_ptt` goes to `PlutoRig::setPtt` (`pluto_rig.cpp:1617`, `pluto_rig_tx.cpp:389`). The tune signals do not use `set_ptt` but `tx_tune` (`pluto_rig_tx.cpp:894-909, 1032`).

**Keying up**, in thread `plutotrx-ptt`:
1. `txFollow` → `txLoCheck`. If the TX LO has to move to the other side, the transmit stream restarts, but only while not keyed (`pluto_rig_tx.cpp:198-224`).
2. `txAudioApply`, then `TxGuard::allowTransmit` with band veto and clock check (`safety.cpp:298-325`).
3. `keyOn` (`safety.cpp:339-381`): PTT output (GPO, MIO or USB relays on PTT, each with its delay, at least 30 ms), TX LO `powerdown=0` and 20 ms settling, `hardwaregain` to the target power, start the watchdog, wait `ptt_lead_s` (0.05 s).
4. `flushTxChain(true)`, `txchain_->key(true)`, `txOn_=true`, RX mute through `applyOutput` (`pluto_rig.cpp:1281-1300`, not in data modes).

**Releasing:** first the tails (end of a RADE over, CW hang time 0.8 s, roger beep; `pluto_rig_rade.cpp:142-195`, `pluto_rig_tx.cpp:572-695`), then `pttOff` (`pluto_rig_tx.cpp:483-524`) and `keyOff`: wait `ptt_tail_s` (0.05 s), `hardwaregain` to idle (−40 dB), release the PTT output, stop the watchdog, TX LO off after 250 ms (`safety.cpp:53, 228-257, 383-407`).

**Safety:** watchdog with 900 s transmit time and 2 s heartbeat (`safety.cpp:437-466`, `config_defaults.json:72-73`), lease for rigctld (`rigctld.cpp:620-639, 905-910`), maximum transmit time for foot switch, MIDI and console, held or latched (0 to 15 min, factory 5, `Radio::pttMaxMinutes`). Power only rises through `setTxHardwaregainDb` (`safety.h:4-7`).

---

## 4. QO-100 as a variant of the signal path

QO-100 is not a separate stream. It is a different calculation in the same path. The band counts as QO-100 when the frequency lies between 10.0 and 10.5 GHz (`core/bands.h:22-23`, `bands.cpp:28-36`). Otherwise a direct band from 70 MHz to 6 GHz applies.

```mermaid
flowchart LR
    classDef ctl fill:#fff3b0,stroke:#b08900,color:#000

    subgraph RXQ["Receive 10 489.5-10 490 MHz"]
        Q1["LNB (external)<br/>lnb_lo_hz 9750 MHz + rx_offset_hz<br/>pluto_rig_band.cpp:252-258"]
        Q2["RX LO fixed: planRxLo<br/>qo100.cpp:178-225 · config.cpp:165<br/>below (≥1.344 MS/s) or inside (768 kS/s)"]
        Q3["IioBackend::readRx<br/>IF around 739 MHz · cf32 · device rate"]
        Q4["RxChain::tune<br/>IF = downlink − LNB − beaconOffset<br/>qo100.cpp:154-156 · rx_chain.cpp:203-224<br/>coarse + fine NCO"]
        Q5["RxChain (as in section 2)<br/>48 kHz"]
        Q6["fineApply (PLL track)<br/>rx_chain.cpp:281-304, 369"]
    end
    subgraph BQ["Thread plutotrx-bake (20 ms)"]
        B1["Coarse search for beacon pattern ±600 kHz<br/>beacon_search.cpp:49-79"]
        B2["Fine measurement: NCO → 4 kHz, PLL 50 Hz<br/>beacon.cpp:85-177"]
        B3["BeaconGlide (4 s, 0.05 Hz)<br/>beaconglide.cpp:21-42"]
        B4["PSK beacon text 400 bit/s<br/>beacon.cpp:182-197"]
        B5["MM beacon: NCO → 19.2 kHz<br/>own worker, 6 s blocks<br/>mmbeacon.cpp:475-558"]
    end
    subgraph TXQ["Transmit 2400.005-2400.490 MHz"]
        U1["Uplink = downlink − 8089.5 MHz<br/>qo100.h:17 · qo100.cpp:158"]
        U2["TX LO: planTxLo, 25 kHz guard<br/>keepTxLo with 5 kHz hysteresis<br/>qo100.cpp:227-291"]
        U3["TxChain NCO ±0.8·rate/2<br/>txchain.cpp:156-187"]
        U4["uplinkVeto: outside NB / on a beacon<br/>qo100.cpp:164-176"]
    end

    SAT((QO-100)) --> Q1 --> Q2 --> Q3 --> Q4 --> Q5 --> Q6
    Q3 -. "tracker_ collect, pluto_rig.cpp:597" .-> B1 --> B2 --> B3
    B3 -. "pendingChainBeaconOffset_<br/>pluto_rig_beacon.cpp:233-251" .-> Q4
    B2 -. "setPllSource" .-> Q6
    B2 --> B4
    B2 -->|"locked only"| B5
    U1 --> U2 --> U3 --> U4 --> SAT2((QO-100 uplink))
    NOTX["Beacon correction never acts on the uplink<br/>pluto_rig_beacon.cpp:201-202"]
    B3 -.- NOTX

    L1(["QO-100 RX converter (LNB)<br/>settings"]):::ctl -->|"lnb_lo_hz, reconnect"| Q1
    L2(["RX offset"]):::ctl -->|"rx_offset_hz, reconnect"| Q1
    L3(["Sample rate"]):::ctl -->|"LO position below/inside"| Q2
    L4(["Click into beacon view · Auto"]):::ctl -->|"pinBeacon / unpinBeacon"| B1
    L5(["Decode"]):::ctl -->|"beacon text popup"| B4
    L6(["TX offset"]):::ctl -->|"tx_offset_hz, immediate"| U3
    L7(["Split · XIT · frequency"]):::ctl -->|"uplink frequency"| U1
    L8(["Auto-VFO · Auto-RIT"]):::ctl -->|"VFO or RIT offset<br/>USB/LSB on QO-100 only"| Q4
    L9(["Calibrate reception · Apply measurement"]):::ctl -->|"rx_gain_db, manual, noise floor"| Q3
```

What applies on QO-100 only:
- **The beacon acts on receive only.** The Pluto LO is not moved. The correction enters the IF calculation of the software NCO as `beaconOffset`, and the waterfall too (`pluto_rig.cpp:1486-1498`, `spectrum.cpp:190-193`). It never acts on the uplink (`pluto_rig_beacon.cpp:201-202`). The XO correction is only read (`safety.cpp:70-91`).
- **On direct bands** beacon, PLL and beacon view rest (`pluto_rig.cpp:594-600`). There the RX LO sits one fifth of the rate below the frequency and follows it (`bands.cpp:96-108`, `pluto_rig_band.cpp:305-316`).
- **Blocked** on QO-100 are AM, FM and CW for transmit (`pluto_rig_tx.cpp:550-561`).
- **Auto-VFO/Auto-RIT** tap the 48 kHz baseband (`rx_chain.cpp:351-353`), compute at 8 kHz in their own threads and run only in USB/LSB on QO-100 (`pluto_rig_autotune.cpp:1-14, 514-521`).
- **HSModem counterpart:** `QWebSocketServer` on 127.0.0.1:40134 in the GUI thread, send only (`hsmodem_feed.cpp:83, 92-93`).

---

## 5. TCI and the external control paths that exist

The **TCI server** (`app/tci_server.cpp`, protocol 2.1 in `app/tci_protocol.cpp`) runs in a thread of its own, so that the audio continues when the user interface stalls. Commands go through the same adapter `RigctldPort` as rigctld. The receive audio comes from the feed of the sound card (before AF), the transmit audio goes through `Transmit::streamAudio`, bypassing the microphone path. One fixed level each (`tciRxDb`, `tciTxDb`, −30 to +12 dB) applies in the server, then the audio is limited to full scale. The requests (TX_CHRONO) follow the fill level of the transmit buffer. The PTT is released when the connection ends, when no audio arrives for 3 s, or when the operator presses the PTT. The I/Q branches off in the rig right after reception, before the receive chain: `IqStreams` (`rig/iq_stream.cpp`, thread `styxmtr-iq`) mixes the section to its center, beacon correction included, and brings it to 48 to 384 kHz. The thread `styxmtr-tci-iq` fetches it with `iq_stream_read`, over the network as well, and the server divides it down to each program's rate. The S-meter (`RX_SENSORS`, S9 = −93 dBm) and the transmit values (`TX_SENSORS`, peak at the output of the Pluto, SWR not measured) go only to a program that asks for them. A Tune switched on through `TUNE` belongs to the program like the PTT and ends with its connection. The server is off by default and listens on 127.0.0.1 only.

The diagram shows what controls StyXmtr from outside.

```mermaid
flowchart LR
    classDef ext fill:#e0e0ff,stroke:#5050a0,color:#000
    classDef missing fill:#ffffff,stroke:#c00000,stroke-dasharray: 5 5,color:#c00000

    R1["rigctld server TCP 4532<br/>rigctld.cpp"]:::ext
    R2["MIDI engine<br/>midi.cpp · midi_map.cpp:117-167"]:::ext
    R3["MX Creative Console (HID++)<br/>console.cpp · console_protocol.cpp"]:::ext
    R4["Foot switch CTS/DSR/DCD<br/>app/foot_switch.cpp"]:::ext
    R5["Network service session<br/>service/session.cpp:213-253"]:::ext
    R6["TCI server WebSocket 50001<br/>tci_server.cpp"]:::ext

    PORT["RigctldPort (adapter)<br/>radio.cpp:172ff."]
    RADIO["app::Radio<br/>setFrequency · setMode · setRx · setScope · setVfo"]
    TX["app::Transmit<br/>setPtt · setTx · mic/VOX/EQ"]
    RIG["PlutoRig::call<br/>pluto_rig.cpp:1605-1851"]
    NV["Reconnect<br/>reconnectForSettings radio.cpp:1376"]

    R1 -->|"f/F · m/M · t/T · L/U · j/J · z/Z · n/N · E/G"| PORT
    R2 -->|"vfo_dyn · mode:* · level:* · switch:* · ptt_*"| PORT
    R3 -->|"same midi::Engine, console.cpp:342"| PORT
    R4 -->|"setPtt"| PORT
    PORT -->|"setFrequency/setMode"| RADIO
    PORT -->|"setPtt"| TX
    PORT -->|"setControl area/key, radio.cpp:324-456"| RADIO
    PORT -->|"radio/power_max_dbm"| NV
    RADIO -->|"client_ call"| RIG
    TX -->|"set_ptt · set_tx"| RIG
    R5 -->|"call(name) unchanged<br/>only names from rig names()"| RIG
    R6 -->|"VFO · MODULATION · DRIVE"| PORT
    R6 -->|"TRX · Audio"| TX
```

The control matrix lists which stage each command reaches, in the block "External control paths". In short:

| Command | Stage |
|---|---|
| rigctld `F`, TCI `VFO`/`DDS`/`IF`, MIDI `vfo`/`vfo_dyn` | RX NCO, RX LO on band change; TX NCO follows |
| TCI `VFO:0,1`/`IF:0,1`, `SPLIT_ENABLE` | the VFO that is not heard through `set_vfo_frequency`; with split the TX NCO follows, reception stays |
| rigctld `M`, TCI `MODULATION`, MIDI `mode:*` | demodulator, modulator, filter set |
| rigctld `T`, MIDI `ptt_hold`/`ptt_toggle` | PTT (`Transmit::setPtt`) |
| TCI `TRX` | PTT with its own audio (`Transmit::startStream`), without running audio `Transmit::setPtt` |
| TCI `TUNE`, `TUNE_DRIVE` | transmit chain through `set_tx` (`tx_tune`, `tx_tune_power`) |
| TCI `RX_FILTER_BAND`, `VOLUME`/`RX_VOLUME`, `MUTE`/`RX_MUTE`, `RX_NR_ENABLE`, `RX_ANF_ENABLE`, `SQL_*`, `AGC_MODE`, `AGC_GAIN` | receive chain through `set_rx` |
| `L AF/RF/SQL/NR/AGC`, `FILTER`, `FILTER_WIDTH`, `NR_MODE`, `SQUELCH_MODE`, `FM_DEVIATION` | receive chain via `set_rx` |
| `L RFPOWER/COMP/CLIP/TBW/PRESENCE/HIGHPASS/ROGER_*/TUNE_*` | transmit chain via `set_tx` |
| `L MICGAIN`, `VOX*`, `EQ_*` | microphone path in `Transmit` |
| `L SPAN/EDGE/REF/RANGE/RESOLUTION/WINDOW/PEAKS/SPEED` | spectrum via `set_scope` (Speed only in the UI) |
| `J/Z` | RIT/XIT offset |
| `L POWER_MAX` | maximum power, triggers a reconnect |
