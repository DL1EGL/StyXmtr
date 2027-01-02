# StyXmtr: Control Matrix

As of 4 December 2026, code of StyXmtr 0.7.1b16 (commit `f786fe9`). The diagrams belong to [Signal-Flow-Plan.md](Signal-Flow-Plan.md). German original: [Bedienelement-Matrix.md](Bedienelement-Matrix.md). Transcription added on 13 December 2026 (0.8.0b51, commit `901d589`), HamDRM on 23 December 2026, ALT-Modem on 27 December 2026, CW Decoder on 30 December 2026; the other line numbers are from 4 December.

The table follows the signal path, not the alphabet. First comes receive from the antenna to the speaker, then the display branch, then transmit from the microphone to the antenna, and at the end the external control paths. Labels are given as the English user interface shows them (`src/app/i18n/styxmtr_en.ts`).

## Abbreviations

**Files** (relative to `src/`): M = `app/qml/Main.qml`, RC = `app/qml/RigControls.qml`, VB = `app/qml/VfoBlock.qml`, SD = `app/qml/SettingsDialog.qml`, AP = `app/qml/AudioPanel.qml`, R = `app/radio.cpp`, RS = `app/radio_station.cpp`, T = `app/transmit.cpp`, P = `rig/pluto_rig.cpp`, PB = `rig/pluto_rig_band.cpp`, PT = `rig/pluto_rig_tx.cpp`.

**Where in the UI:**
- *Sidebar* is the same in Layout 1 and Layout 2.
- *Panel X* is its own area in Layout 1, opened with the sidebar buttons (M:1735-1786). In Layout 2 it sits in area 1, one at a time (Detail, Beacon sync, MM beacon, S-Plot; M:429-434), or in area 2, scrolling (Audio, Receive, FreeDV, Memory, Transmit, Tune, Voice-Keyer, Recording, Transcription, CW Decoder, Waterfall; M:445-456).
- *Waterfall row* is the row right below the spectrum, in both layouts.
- *Settings* means a tab in the settings dialog.
- If the radio in use is a *receiver* (`radio.receiveOnly`), every control that only serves transmitting is hidden; the external control paths refuse it (`rigctld::transmitControl`, `transmitAction`).

There is no separate touch interface (see [Signal-Flow-Plan.md](Signal-Flow-Plan.md), section 0).

**Effect:**
- *immediate* = from the next block or callback on, without a stream restart.
- *reconnect* = `reconnectForSettings` → 400 ms timer → `close(); open();` (R:1376-1396). During PTT it is postponed.
- Radio remembers most `setRx` values under `rx_settings/<key>` and plays them back after every open (`restoreRig`, R:1976-2019).

---

## A. Receive: antenna → speaker

| Control (widget/name, where) | Label in the UI | Signal/slot or setter | Parameter | Acts in stage | Path | File:line | Effect |
|---|---|---|---|---|---|---|---|
| ConnectionPanel, Settings "Radio" | choose the radio, "New", "Copy", "Delete", the fields of the radio, "Connect" / "Disconnect"; status bar: name of the radio (M `statusRadio`, opens the page), "Connect" / "Disconnect" (M `connectToggle`) | `selectRadio`, `addRadio`, `copyRadio`, `removeRadio`, `updateRadio`; `open` / `close` | name, model, kind, range, connection, address (`radios/*`; values of the radio in use still under `local/uri`, `remote/*`, `station/*` etc.) | device or backend (Iio, Synth, Remote) | RX/TX | ConnectionPanel.qml; radio_selector.cpp | a change disconnects |
| ComboBoxes `radioDuplex`, `radioPttOutput`, button `radioPttCheck`, Settings "Radio" (transmitters only) | "Mode", "PTT output", "Check PTT" | `updateRadio` → on opening `applyTransmitter`; `checkPttOutput` | `simplex`, `ptt_output` (`power`, `mio`, with USB relays `mio+usbrelay`), `radios/<id>/simplex`, `/ptt_output` | `PlutoRig::deafWhileTransmitting`; PTT switch (`mio.cpp`, `joint_ptt.cpp`) | RX/TX | ConnectionPanel.qml; radio_selector.cpp | only while disconnected |
| ComboBox `sampleRateChoice`, Settings | "Sample rate" | `Radio::setSampleRateHz` → `applySampleRate` | `rx_/tx_sample_rate_hz` (0.768/1.344/2.304/3.072 MS/s; RTL-SDR up to 2.304, Airspy 0.768 only), INI `rig/sample_rate_hz` | AD9361 rate and FIR (`fir.cpp:162-176`), decimator, TX interpolator, QO-100 LO position | RX/TX/QO-100 | SD:578-596; R:1172-1178, 1232-1245 | reconnect |
| TextField `txConverterField`, Settings | "QO-100 TX converter" (up-converter, MHz) | `setTxConverterMhz` → `applyStation` | `tx_converter_lo_hz` (2 m: 2254.49-2256.005, 70 cm: 1960.49-1970.005 MHz), `station/tx_converter_mhz` | TX LO at the Pluto (uplink minus converter) | TX/QO-100 | SD, RS, PT:`txLoCheck` | reconnect |
| TextField `lnbField`, Settings | "QO-100 RX converter" (LNB, MHz) | `setLnbMhz` → `applyStation` | `lnb_lo_hz` (9000-11000 MHz), `station/lnb_mhz` | RX LO plan and IF calculation | QO-100 RX | SD:438-452; RS:118-138, 191-193; PB:252-258 | reconnect |
| CheckBox + TextField, Settings | "RX offset" | `setRxOffsetOn` / `setOffset` → `applyStation` | `rx_offset_hz` (±100 000) | acts like a higher LNB oscillator → RX LO plan | QO-100 RX | SD:478-500; RS:169-188, 194; PB:253, 257 | reconnect, only when the effective value changes |
| CheckBox `beaconCorrection`, Settings | "Beacon correction" | `setBeaconCorrection` → `set_beacon_correction` (not connected: `applyStation`) | `beacon_correction` (on by default) | off: no beacon offset in chain, waterfall and fine tracking (PLL, in USB-D/LSB-D and RADE with 0.15 s hold-back); measuring, S9 reference and MM beacon keep running | QO-100 RX | SettingsDialog.qml; RS: `setBeaconCorrection`; `pluto_rig_beacon.cpp` | immediate (since 05.12.2026) |
| CheckBox `mode2r2t`, Settings | "2R2T mode" | `setMode2r2t` → `reconnectForSettings` → `applyStation` | `mode_2r2t` (off by default) | off: no `antenna` in rx/tx_settings, RX1 and TX1 regardless of `rx_antenna`/`tx_antenna`; on: ANT RX/TX in the side bar | RX, TX | SettingsDialog.qml; RS: `setMode2r2t`; `PlutoRig::open` | reconnect (since 07.12.2026) |
| Button, Settings | "Calibrate reception" | `startCalibration` (disconnects; with a network service the computer at the Pluto measures) | measures gain/noise floor | – (measurement) | RX | SD:654-658; RS:240-262 | immediate (measurement run) |
| Button, Settings | "Apply measurement" | `applyCalibration` → `applyStation` | `rx_gain_db`, `rx_gain_mode=manual`, `noise_floor_*` (also `noise_floor_profile`) | AD9361 `hardwaregain`/`gain_control_mode`, noise reference | RX | SD:660-666; RS:197-209, 329-347 | reconnects at once |
| ComboBox `bandChoice`, sidebar | "Band …" | `setFrequency(found.start_hz)` | start frequency of the band | `followBand` → AD9361 RX LO (`setLoHz`), band change QO-100/direct | RX/TX | M:1394-1412; P:950; PB:320-366, 402 | immediate, LO in the running stream |
| MouseArea `pointer`, left click, waterfall row | – (crosshair) | `setFrequency(waterfall.hzAt(x))` | VFO frequency | RX NCO (`rx_chain.cpp:225`), RX LO on band change, TX follows | RX/TX | M:796-805; `waterfall_item.cpp:219`; P:950 | immediate |
| StepWheel (mouse wheel), waterfall row | – | `radio.tuneSteps(count)`, snaps to the step grid | frequency ± n·step | RX NCO | RX/TX | M:807-809; R:1896-1905 | immediate |
| FrequencyDisplay, click a digit (TapHandler) | digits | `digitStep` → `radio.stepHz`; `digitTuned` → `setFrequency` | ±10ⁿ Hz, step | RX NCO | RX/TX | FrequencyDisplay.qml:61-74; M:1068-1072 | immediate |
| FrequencyDisplay, mouse wheel on a digit | – | `digitStep`, `digitTuned` (no snapping) | ±10ⁿ Hz | RX NCO | RX/TX | FrequencyDisplay.qml:75-82 | immediate |
| Shortcut Up/Down (keyboard) | – | `window.tuneSteps(±1)` → `setFrequency(f ± step)`, **no snapping** | frequency ± step | RX NCO | RX/TX | M:1089-1098, 390-393 | immediate, only with `arrowsTune` (M:374-380) |
| Shortcut Left/Right (keyboard) | – | `moveStep(10 / 0.1)` → `radio.stepHz` | step 1 Hz … 1 GHz | step size only (UI) | – | M:1079-1088, 383-389 | immediate |
| TextField `frequencyEntry`, VFO panel | placeholder | Enter → `setFrequency(entryHz)`, Esc clears | frequency | RX NCO/LO | RX/TX | VB:92-115 | immediate |
| ComboBox `frequencyUnit`, VFO panel | "Hz / kHz / MHz" | only `entryStore.unit` | unit of the entry | none | – | VB:116-123 | – |
| SpotStrip label (spot or M mark) | DX call / "M1…" | `tune(hz)` → `setFrequency` | frequency | RX NCO/LO | RX/TX | SpotStrip.qml:105-113; M:762 | immediate |
| Memory key "M n", Memory panel | "M n" | `recall`: `setFrequency`, `setMode`, `setRx(filter, filter_width, nr_mode, nr_level, squelch, squelch_mode, squelch_on)`; long press = store | frequency, mode, filter, NR, SQL | NCO, demod, channel filter, NR | RX/TX | MemoryKeys.qml:71-81, 152-187 | immediate |
| Buttons "Clr", "+", "−", Memory panel | same | UI/memory list only | – | none | – | MemoryKeys.qml:91-146 | – |
| Click into the IF half, Detail panel | – | `setFrequency` (rounded to 10 Hz) | frequency | RX NCO | RX/TX | DetailView.qml:129-139 | immediate |
| Mouse wheel in the IF half, Detail panel | – | `setFrequency(± 10 Hz)` | frequency | RX NCO | RX/TX | DetailView.qml:141-144 | immediate |
| Buttons "VFO A" / "VFO B", VFO panel | "VFO A", "VFO B" | `setVfo("vfo_a"/"vfo_b")` → `vfoSelect` | active VFO | NCO, LO if needed; TX follows | RX/TX | VB:131-156; R:2087; PB:85-87, 187-210 | immediate |
| Buttons "A = B", "B = A", "A ⇄ B", VFO panel | same | `setVfo("vfo_equalize"/"vfo_b_to_a"/"vfo_swap")` | VFO contents | NCO/LO | RX/TX | VB:141-179; PB:127-183 | immediate |
| Button `ritBox` (click / long press), VFO panel | "RIT" | `setVfo("rit", on)` or `("rit_offset", 0)` → `ritApply` | RIT on/off, offset 0 | RX NCO offset | RX | VB:197-212; PB:100-101, 115-116, 214 | immediate |
| Slider `ritSlider` + StepWheel (Shift = 10 steps), VFO panel | tooltip "Offset" | `setVfo("rit_offset")` | RIT offset (±`kRitMaxHz`) | RX NCO | RX | VB:213-246; PB:109-116 | immediate |
| Button `autoRitBox`, VFO panel | "Auto-RIT" | `setAutoRit` | automatic RIT | RX NCO offset (thread `autorit`, USB/LSB on QO-100 only) | RX/QO-100 | VB:282-295; R:2187; `pluto_rig_autotune.cpp:286, 497-502` | immediate |
| Button `autoVfoButton`, VFO panel | "Auto-VFO" | `autoVfoStart` / `autoVfoCancel` | move the VFO once | `setFrequency(f + shift)`, TX follows | RX/TX/QO-100 | VB:270-281; R:2099-2109; `pluto_rig_autotune.cpp:61, 252-282` | immediate |
| Click into the beacon view, Beacon sync panel | – | `pinBeacon` | pinned beacon | beacon tracker → `beaconOffset` in the RX NCO and the waterfall | QO-100 RX | RC:684-691; R:2173; `pluto_rig_beacon.cpp:465` | immediate |
| Button, Beacon sync panel | "Auto" | `unpinBeacon` | automatic beacon | same | QO-100 RX | RC:734-738; R:2180 | immediate |
| ComboBox `agcChoice`, sidebar | "HW AGC Off/Slow/Fast" | `setRx("agc")` → `applyGain` | `gain_control_mode` manual / slow_attack / fast_attack | **AD9361 hardware AGC** (not the DSP AGC) | RX | M:1472-1485; P:69-70, 1144-1152, 1244-1265 | immediate |
| CtlChoice `rxAgcChoice`, Receive panel | "HW AGC" | same | same | same | RX | RC:234-314; P:1144 | immediate |
| CtlSlider, Receive panel | "RF gain" (0-70 dB) | `setRx("rf_gain")` → `setRxHardwaregainDb` | RX `hardwaregain` | AD9361 RX gain, **only with HW AGC Off** | RX | RC:234-314; P:1139-1143, 1259-1261 | immediate |
| CtlChoice `dspAgcChoice`, Receive panel below "RF gain" | "DSP AGC Auto/Off" | `setRx("dsp_agc")` → `applyDspGain` → `RxChain::setManualGain` | `dsp_agc` auto / off; with off `dsp_gain` takes over the last gain | **DSP AGC** behind the channel filter; always auto in FM, WFM and RADE, auto when switching to data modes | RX | RigControls.qml; `channel.cpp` (`follow`) | immediate |
| CtlSlider `dspGain`, Receive panel below `dspAgcChoice` | "DSP gain" (-20 to 60 dB) | `setRx("dsp_gain")` | `dsp_gain` | fixed gain of the DSP AGC, **only with DSP AGC Off** | RX | RigControls.qml | immediate |
| ComboBox `modeChoice`, sidebar | "Mode LSB…" | `setMode` → `set_rig_mode`; with RADE on QO-100 also split off, VFO A, 10 489.640 MHz | mode | demodulator, filter set, AGC type, notch, NR (off in data modes), TX modulator | RX/TX | M:1413-1428; R:1907-1927; P:1000-1059 | immediate |
| CheckBox `followBandplan`, settings page Darstellung | "Mode Follow Bandplan" | `followBandplan` → `Radio::applyBandplan` → `set_rig_mode` | mode by the band plan (`core/bandplan.cpp`), once per segment, when the VFO has rested for 0.3 s; not while transmitting; off by default, remembered | like `modeChoice` | RX/TX | SettingsDialog.qml; `radio.cpp` | immediate |
| Buttons "RADE" / "RADE V2", FreeDV panel | same | `setMode` | mode RADE/RADE2 | RADE decoder and encoder | RX/TX | RC:502 | immediate |
| Button `radeCatch`, FreeDV panel | "AFC" | `setRadeCatch` → `set_rade_catch` (without a connection `applyStation`) | `rade_catch` (on as delivered) | RADE V2 decoder: one jump of 60 Hz when the signal is 32 to 90 Hz off, back if nothing locks; VFO and transmitter unchanged | RX | RigControls.qml; `CatchAid` in `dsp/rade.cpp` | immediate |
| SpotStrip flags, the frequency labels, as delivered "WSJT-X", "FreeDV", "HamDRM", "BC", "EM" | text of the flag | `recallMark`: `setMode`, `setFrequency`, `setRx(filter)`, `setRx(nr_mode)`, depending on the row | frequency, plus mode, filter and NR of the row (as delivered WSJT-X and HamDRM USB-D, FreeDV RADE2, BC and EM USB with FIL 1 and OM-LSA) | demod, NCO | RX/TX | SpotStrip.qml; Main.qml `onMarkChosen` | immediate |
| `specialShown_n`, `specialKhz_n`, `specialMode_n`, `specialFilter_n`, `specialNr_n`, `specialFlag_n`, `specialDescription_n`, Settings > Frequency labels | "Display", "Frequency (kHz)", "Mode", "Filter", "NR", "Flag", "Description" | `Theme.setSpecialFrequency` | `specialFrequencies` (JSON, for all layouts; empty = as delivered) | the flags in the spot strip; mode, filter and NR take effect on a click on the flag, "–" leaves them alone, in the data modes filter and NR are grey | – | SettingsDialog.qml, page 13; Theme.qml | tick and lists immediate, fields with Enter or on leaving |
| `specialAdd`, `specialRemove_n`, `specialReset`, Settings > Frequency labels | "Add", "Delete", "Defaults" | `Theme.addSpecialFrequency`, `removeSpecialFrequency`, `resetSpecialFrequencies` | as above; a new row with the VFO frequency, Defaults keeps own rows | display only | – | SettingsDialog.qml, page 13; Theme.qml | immediate |
| CheckBox `reporterEnabled`, Settings > StyXmtr-Reporter | "Report receive frequency" | `Reporter::setEnabled`; the first time the popup `reporterNote` ("Switch on", "Cancel") comes before it | `reporter/enabled` (off by default), `reporter/noticed` | callsign, receive frequency and mode of the main receiver go to logrunner.dl1egl.de, only on QO-100; reception and transmission unchanged | – | SettingsDialog.qml, page 14; `app/reporter.cpp` | first report after 5 s of rest, then every 5 min and after a change, 60 s after the previous one at the earliest; signing off at once |
| Button `reporterShowList`, window StyXmtr-Reporter (`reporterMinutes`, rows `reporterRow_…`) | "Show the list", "Reports of the last" | `Reporter::setWatching`, `setMinutes`; double-click on a row: `recallMark` | `reporter/minutes` (default 15), `ui/reporterWindow` | the double-click takes frequency and mode of the station, locked while transmitting and without a radio; the list is only fetched while the window is open | RX/TX | ReporterWindow.qml; `app/reporter.cpp` | immediate, the list about once a minute |
| CheckBox `reporterLabels`, ComboBox `reporterSpan`, Settings > StyXmtr-Reporter; tags `stationLabel` in the spot strip | "Show StyXmtr-Reporter labels", "Reports of the last", callsign | `Reporter::setLabels`, `setMinutes`; click on the tag: `tuneToStation` → `recallMark` | `reporter/labels` (off by default), `reporter/minutes` | the click takes frequency and mode of the station, locked while transmitting; the tags only fill gaps between the others | RX/TX | SpotStrip.qml `stationEntries`; Main.qml | immediate, the list about once a minute while a radio is connected |
| ComboBox `filterChoice`, sidebar | "Filter FIL 0-3" | `setRx("filter")` → `applyFilter` → `RxChain::setFilterPreset` | filter set fil0…fil3, width back to 0 | `ChannelFilter`, then AGC bandwidth and notch band | RX | M:1431-1442; P:1124-1129, 1219; `rx_chain.cpp:160-174` | immediate, with crossfade (`channel.cpp:179-183`) |
| CtlChoice `rxFilterChoice`, Receive panel | "Filter" | same | same | same | RX | RC:269 | immediate |
| CtlSlider, Receive panel | "Filter width" | `setRx("filter_width")` | filter bandwidth | `ChannelFilter::setBandwidth` | RX | RC:234-314; P:1130-1138 | immediate |
| Button `autoNotchButton`, sidebar | "Auto notch" | `setRx("auto_notch", !on)` → `applyNotch` | notch on/off | `AutoNotch`, **USB/LSB only** | RX | M:1457-1471; P:1163-1166, 1274; `rx_chain.cpp:176-192` | immediate |
| ComboBox `nrChoice`, sidebar | "NR Off / NR OM-LSA" | `setRx("nr_mode")` → `applyNr` | NR type | `OmlsaNr` (not in data modes) | RX | M:1443-1454; P:1153-1157, 1267 | immediate |
| CtlChoice `rxNrChoice`, Receive panel | "NR" | same | same | same | RX | RC:234-314 | immediate |
| CtlSlider, Receive panel | "NR level" | `setRx("nr_level")` | NR strength | `OmlsaNr::setLevel` | RX | RC:234-314; P:1158-1162 | immediate |
| ComboBox `rxAntennaChoice`, side bar above Band (only with 2R2T mode and RX2, firmware 2r2t) | "ANT RX1 / ANT RX2" | `setRx("antenna")` → `applyRxAntenna` → `IioBackend::switchRxPort` | Receive input per band (`rx_antenna`, kept in `station/rx_antenna`) | I/Q `voltage0/1` or `voltage2/3`, gain/AGC on phy `voltage0` or `voltage1` | RX | M:1465-1482; P:1233-1251; PB:378-416 | immediate, about 20 ms gap; follows band changes by itself |
| ComboBox `txAntennaChoice`, side bar above Mode (only with 2R2T mode and TX2, firmware 2r2t, transmitting enabled) | "ANT TX1 / ANT TX2" | `setTx("antenna")` → `applyTxAntenna` → `TxGuard::switchPort` → `IioBackend::switchTxPort` | Transmitter per band (`tx_antenna`, kept in `station/tx_antenna`) | DDS channels `voltage0/1` or `voltage2/3`; power, mute and PTT on the active phy channel, the other held at −89.75 dB | TX | M:1483-1502; PT:1085-1112; PB:407-439 | only without PTT; after a band change just before the next key-down |
| ComboBox, Settings "Radio" | "FM deviation" | `setRx("fm_deviation")` → `applyFmDeviation` | 2500 / 5000 Hz | FM demodulator **and** FM modulator | RX/TX | SD:605-612; P:1189-1196, 1234 | immediate, only while connected |
| ComboBox `squelchChoice`, sidebar | "SQL-Off / SQL-Level / SQL-Level&Voice" | `setRx("squelch_mode")` + `setRx("squelch_on")` → `applyOutput` | squelch on/off, level/voice | `Output` (squelch, 10 ms ramp, 0.35 s hang) | RX | M:1499-1535; P:1176-1184, 1281-1302 | immediate |
| CtlSlider `squelchThreshold`, sidebar | (no label) | `setRx("squelch")` | threshold 0-100 % → 0-30 dB SNR | `Output::setSquelchDb` | RX | M:1536-1548; P:55, 95-101, 1167-1175 | immediate |
| Button, Audio panel | "RX Mute" | `setTx("tx_rx_mute")` → `applyOutput` | lower RX while transmitting | `Output::setVolume` during TX | RX/TX | AP:195-203; PT:824; P:1297-1300 | immediate |
| CtlSlider, Audio panel | "Mute depth" | `tx.setTx("tx_rx_mute_depth")` | reduction in %, double tap = 100 | same | RX/TX | AP:375-382 | immediate |
| TextField, Settings "Radio" | "Level without beacon" (dB) | `setRx("level_offset_db")` | level correction ±30 dB | S meter reference on direct bands | RX | SD:626-640; P:1197-1200 | immediate, only while connected |
| ComboBox (per set), Settings "Audio" | "Speaker" | `outputDevice1/2` → `setSetDevice` → `applyAudioRoute` | playback device (`audio/output`, `audio/output2`) | `AudioOut` | RX | SD:242-247; R:1454-1464, 1613-1632 | immediate if the set is active |
| ComboBox, Settings "Audio" | "Output to the data program" / "Output to the CW program" | `setDataOutputDevice` / `setCwDataOutputDevice` | playback device in USB-D/LSB-D or CW-D | `AudioOut` | RX | SD:265-270, 286-291; R:1554-1559, 1575-1587 | immediate |
| Buttons `afSet1Button` / `afSet2Button`, sidebar | "AF-Set 1/2" | `radio.afSet` → `switchAudioSet`, `applyAudioRoute` | active set: devices, AF gain, mic EQ, VOX, gain | sound cards reopen; RX mute/roger to the rig | RX/TX | M:1569-1583; R:1472-1517; T:589, 650-664 | immediate, sound cards anew |
| Button "● Record", Recording panel | "● Record" | `recorder.toggleRecord` | recording on/off | tap after the chain, before AF gain; while transmitting plus the microphone (`Recorder::feedMic`, after the mic chain) | RX/TX | RecordingPanel.qml:36; R:1650 | immediate |
| TextField, ComboBox, Settings "Audio" | "Folder", "Format" | `recorder.folder` / `format` | target folder, WAV/MP3 | Recorder | RX | SD:309-329; `recorder.cpp:69-93` | from the next recording |
| Button `transcriptionButton`, Transcription panel | "Transcription" | `switchOn` → question or `TranscriptionWindow.open` → `transcriber.start`; off: `shut` or closing the window → `stop` | recognition on/off; hidden on the Raspberry Pi, only a note there (`transcriber.supported`) | own tap next to Recording (`Transcriber::feed`, 48 kHz, at most 10 s backlog), whisper.cpp in its own thread; rests during PTT (`setTransmitting`) unless Own TX | RX | TranscriptionPanel.qml:24-28, 94-101; TranscriptionWindow.qml:24-35; R:188-191, 1014-1018; `transcriber.cpp`:247-309 | immediate; if the model is missing, the question first |
| CtlChoice `transcriptionModel`, Transcription panel | "Model": Small, Turbo | `transcriber.model` | speech model (`ui/transcription`) | loading of the whisper.cpp model | RX | TranscriptionPanel.qml:104-110; `transcriber.cpp`:123-134 | restarts a running recognition |
| CtlChoice `transcriptionLanguage`, Transcription panel | "Language": Auto, German … | `transcriber.language` | Auto or a fixed language | language per section | RX | TranscriptionPanel.qml:113-119; `transcriber.cpp`:136-147 | restarts a running recognition |
| CtlChoice `transcriptionTranslate`, Transcription panel | "Translate": Off, German, English | `transcriber.translate`; if the model is missing, the question | target language | Opus-MT via ONNX Runtime in the recognition thread | RX | TranscriptionPanel.qml:122-136; `transcriber.cpp`:206-220 | from the next section |
| Button `saveTextButton`, Transcription panel | "Save text" | `transcriber.saveText` | text file on/off | `TranscriptFile` in the recordings folder | RX | TranscriptionPanel.qml:143-147; `transcriber.cpp`:235-245 | from the next line |
| CheckBox `ownTxBox`, Transcription panel | "Own TX" | `transcriber.ownTx` | write down the own transmission on/off, lines with "TX" | the tap drops PTT + 1 s only while off | RX/TX | TranscriptionPanel.qml:149-159; `transcriber.cpp`:235-241, 522-541 | from the next block |
| Buttons `modelDownloadButton`, `modelQuestionCancel`, `modelDownloadCancel`, Transcription panel | "Download", "Cancel" | `transcriber.download(what)` / `cancelDownload` | models into `~/StyXmtr/Modelle` | `ModelDownload` (catalog `:/models/catalog.json`, SHA-256) | – | TranscriptionPanel.qml:160-212; `transcriber.cpp`:170-204; `model_download.cpp` | once, goes onto the internet |
| Buttons `transcriptionCopy` / `transcriptionClear`, Transcription window | "Copy", "Clear" | `transcriber.copyToClipboard` / `clear` | all lines | clipboard, list | – | TranscriptionWindow.qml:213-230; `transcriber.cpp`:326-347 | immediate |
| Button `cwButton`, CW Decoder panel | "CW Decoder" | `cwReader.start` / `stop` | reading CW on/off, off after every start; keeps running while the panel is closed | own tap beside Recording and Transcription (`CwReader::feed`, 48 kHz, at most 10 s of backlog), always the main receiver; tone search and DeepCW via ONNX Runtime in its own thread (`dsp/cw_decoder.cpp`); reads only in CW, CW-R, CW-D and CW-R-D, rests during PTT and 1 s afterwards | RX | CwPanel.qml:47-54; `cw_reader.cpp`:161-224, 325-410; R:235-237, 1631-1639 | immediate |
| Buttons `cwCopy` / `cwClear`, CW Decoder panel | "Copy" ("Copied" for 2 s), "Clear" | `cwReader.copyToClipboard` / `clear` | all lines, at most 500; disabled without text | clipboard, list | – | CwPanel.qml:65-86; `cw_reader.cpp`:226-238 | immediate |
| Button `hamdrmReceive`, HamDRM panel | "Receive" | `hamdrm.start` / `stop` | search for digital SSTV pictures on/off, on after installation, remembered | own tap beside Recording and Transcription (`FileModem::feed`, 48 kHz, at most 10 s of backlog), demodulator in its own thread; rests during PTT and 1 s afterwards | RX | FileModemPanel.qml; `radio.cpp`:1282; `file_modem.cpp` | immediate |
| Buttons `hamdrmLarge` / `hamdrmFolder`, list `hamdrmReceivedList`, HamDRM panel | "Large", "Folder", tap an entry, double-click on the picture | `FileModemWindow.open` / list instead of picture / `hamdrm.show` / `hamdrm.openFolder` | large picture, list of received pictures, picture shown, folder `HamDRM` next to the recordings (files in `HamDRM/Files`); StyXmtr never opens files | display only | – | FileModemPanel.qml; `file_modem.cpp` | immediate |
| CtlSlider `afGain`, sidebar | "AF" | `setRx("af_gain")`; locally `Radio::applyAfMute` → `AudioOut::setVolume` | AF gain 0-200 % | `VolumeStage` in the `audio-feed` thread | RX | M:1588-1602; R:1409-1416, 2309; P:1167-1175, 1288 | immediate, glides over one block |
| Button `afMuteButton`, sidebar | "AF Mute" | `setRx("af_mute")`; takes effect via `audio_->setAfMuted` | output muted | `AudioOut::render`, after Recording and VU | RX | M:1623-1641; R:1411; `audio_out.cpp:268`; P:1185-1188 | immediate; locked in data modes |

## B. Display branch: spectrum, waterfall, detail

| Control (widget/name, where) | Label in the UI | Signal/slot or setter | Parameter | Acts in stage | Path | File:line | Effect |
|---|---|---|---|---|---|---|---|
| CtlChoice, waterfall row | "Mode" CENT / FIX | `setScope("scope_mode")` → `applyScopeView` | window follows the VFO or stays fixed | `Spectrum` (window) | RX display | M:1009-1017; R:2035; P:1359-1361, 1459 | immediate |
| CtlChoice `spanBox`, waterfall row | "Span" ±5 kHz … ±1 MHz | `setScope("scope_span")` | span | `Spectrum` | RX display | M:1018-1038; P:1362-1364 | immediate |
| CtlChoice `edgeBox`, waterfall row | "Edges" Edge 1-7 | `setScope("scope_edge")` | fixed edge | `Spectrum` | RX display | M:1039-1049; P:1365-1371 | immediate |
| CtlSlider, waterfall row | "Ref. level" | `setScope("scope_ref")` → `spectrum_->setRef` | reference level | `Spectrum` (byte scale) | RX display | M:1111-1121; P:1392-1396 | immediate |
| CtlSlider, waterfall row | "Range" | `setScope("scope_range")` | dynamic range | `Spectrum` | RX display | M:1122-1131; P:1397-1401 | immediate |
| Resolution, Waterfall panel | "Resolution" | `setScope` → `applyClock` | FFT size 8192-65 536 | `Spectrum` (also frame rate) | RX display | RC:545-628; P:77-78, 1375-1386, 1422-1432 | immediate |
| Window, Waterfall panel | "Window" | `setScope` → `setWindow` | window function | `Spectrum` and Detail | RX display | RC:545-628; P:1375-1386 | immediate |
| Peak, Waterfall panel | "Peak" | `setScope("scope_peaks")` | peak marks | `Spectrum` | RX display | RC:545-628; P:1387 | immediate |
| Speed, Waterfall panel | "Speed" | `setScope("scope_speed")` is caught in Radio | row rate | **UI only** (`rowsPerSweep`), the rig stays on "mid" | display | RC:545-628; R:2036-2049, 2070; M:777 | immediate |
| Unit, Peak label, Max hold, Waterfall panel | same | only `uiState`, Max hold also `waterfall.clearHold` | display | WaterfallItem/TraceItem | display | M:1280-1285 | immediate |
| SplitHandle `scopeSplit` (drag, double click, Up/Down) | tooltip "Spectrum | waterfall" | `uiState.split` | share curve/waterfall | UI only | – | M:812-819; SplitHandle.qml:25-47 | immediate |
| ComboBox, Settings "Appearance" | "Spectrum smoothing" | `Theme.store.smoothing` | factor 1/0.5/0.3/0.15 | smoothing of the curve (not the waterfall) | display | SD:162-169; M:775; RC:676; DetailView.qml:95 | immediate |
| ComboBox, Slider, Settings "Appearance" | "Rows for DX spots", "Height of the band scope" | `Theme.store.spotRows` / `scopeHeight` | rows, 200-900 px | UI only | – | SD:124-140; M:751, 778 | immediate |
| Panel buttons Detail / Beacon sync | "Detail", "Beacon sync" | `uiState` → `setViewsWanted` | polling on/off | starts/stops polling `read_detail_view` / `read_beacon_view` | display | M:633-634; R:2115, 2136-2164 | immediate |
| Level/view choice, Span/Range/Ref. controls, Detail panel | same | display only | – | DetailView | display | DetailView.qml:219-293 | immediate |
| Choice "Time", Detail panel | "Time" | `setWaveDivMs` | polling parameter | detail polling | display | DetailView.qml:38; R:2166 | immediate |
| Button, Beacon sync panel | "Decode" | opens a popup, reads `beaconText` | – | PSK beacon text (display) | QO-100 | RC:739-744 | – |
| Windows "DX spots", "History", "Show", MM beacon panel | same | `mmOpen`, file access | – | MM beacon display | QO-100 | MmBeaconPanel.qml:184-241; R:2664 | – |

## C. Transmit: microphone → antenna

In USB-D, LSB-D, CW-D and CW-R-D everything without effect there is locked and dimmed: the Audio area except the level meter, the Transmit area except CW WPM, the voice keyer, in the sidebar MIC, Mic Mute, VOX and Roger beep/CW ID (and AF Mute, section A), and their tiles in the status area. `radio.dataAudio` decides. PWR, ALC and the PTT timer keep working.

| Control (widget/name, where) | Label in the UI | Signal/slot or setter | Parameter | Acts in stage | Path | File:line | Effect |
|---|---|---|---|---|---|---|---|
| ComboBox (per set), Settings "Audio" | "Microphone" | `inputDevice1/2` → `transmit_->setMicDeviceName` | capture device | `AudioIn` | TX | SD:250-255; R:1454-1464, 1628-1631 | immediate if the set is active |
| ComboBox, Settings "Audio" | "Input from the data program" / "Input from the CW program" | `setDataInputDevice` / `setCwDataInputDevice` | capture device in data modes | `AudioIn` → `onDataChunk` (no EQ, gain, VOX) | TX | SD:273-278, 294-299; R:1561-1587; T:745-776 | immediate |
| Slot key, Voice-Keyer panel | slot number | `keyerPlay` | playback + PTT | `VoiceKeyer::step` replaces the microphone | TX | VoiceKeyer.qml:48-53; T:719, 784 | immediate |
| Button "●", Voice-Keyer panel | "●" | `keyerRecord` | record a slot | voice keyer | TX | VoiceKeyer.qml:55-61; T:713 | immediate |
| Checkbox/field, Voice-Keyer panel | "Repeat", "Pause" | `keyerOptions` | repeat, pause | voice keyer | TX | VoiceKeyer.qml:79-107 | immediate |
| Button "▶ Play", Recording panel | "▶ Play" | `recorder.play` | send a file with PTT | `Recorder::step` (only when the keyer delivers nothing) | TX | RecordingPanel.qml:46; `recorder.cpp:275`; T:789-791 | immediate |
| CtlChoice `hamdrmMode`, `hamdrmQam`, `hamdrmKhz`, `hamdrmRs`, HamDRM panel | "Mode", "QAM", "Width", "RS" | `hamdrm.setTxFormat` | A/B/E, 4/16/64, 2.3/2.5 kHz, off/RS1–RS4 | `dsp::hamdrm::transmission` | TX | FileModemPanel.qml; `file_modem.cpp` | from the next picture |
| CtlChoice `hamdrmSize`, `hamdrmQuality`, HamDRM panel | "Size", "Quality" | `hamdrm.setTxFormat` | 320–1280 px, Low/Normal/High | scaling and compression (`sstvimage::prepare`) | TX | FileModemPanel.qml; `file_modem.cpp` | immediate, pictures are prepared again |
| Button `hamdrmApply`, HamDRM panel, only visible on QO-100 after a monitored own transmission | "Apply" | `hamdrm.applyAdvice` → `setTxFormat` | sets Mode, QAM and RS as recommended; the measurement is void after a change of power or band | S/N of the own transmission (`FileModem::finishMeasuring`, `adviseFor`) | TX | FileModemPanel.qml; `file_modem.cpp` | from the next picture |
| Buttons `hamdrmAdd` / `hamdrmRemove`, tick `hamdrmSendCheck`, HamDRM panel | "Add …", "Remove" | `addSendFiles` / `removeSendFile` / `setSendChecked` | list of pictures and files (txt, adi, csv, gpx, pdf) with a preview picture, at most 100 | – | – | FileModemPanel.qml; `file_modem.cpp` | immediate |
| Button `hamdrmSend`, HamDRM panel | "Send · 0:46 min" / "Stop" | `hamdrm.send` / `stopSending` → `Transmit::playTone` / `stopTone` | send the ticked entries with PTT, one PTT per entry | finished audio (16 kHz) replaces the data input; USB-D/LSB-D only, no roger beep | TX | FileModemPanel.qml; `file_modem.cpp`; `transmit.cpp`:999-1039 | immediate |
| Button `hamdrmRequest`, HamDRM panel | "REQ Missing" | `hamdrm.requestMissing` | request for the missing segments, transmits briefly; then the other pictures with gaps one after the other, each once; "Stop" → `cancelAutoRequest` | like "Send", in the format of the picture | TX | FileModemPanel.qml; `file_modem.cpp` | immediate |
| CtlCheck `hamdrmMonitor`, HamDRM panel | "Monitor own transmission" | `hamdrm.monitor` | on/off, off as delivered | second receiver for the own signal, QO-100 only, only with Receive, not for requests; stores nothing | RX | FileModemPanel.qml; `file_modem.cpp` | from the next transmission |
| CtlCheck `hamdrmAutoRequest`, HamDRM panel | "REQ Auto" | `hamdrm.autoRequest` (not remembered) | on/off, off after every start | like "REQ Missing" after 5–8 s, one picture after the other, twice per picture at most, only on the frequency of the picture; "Stop" → `cancelAutoRequest` | TX | FileModemPanel.qml; `file_modem.cpp` updateAutoRequest | immediate |
| CtlCheck `hamdrmAutoResend`, HamDRM panel | "REQ Ack Auto" | `hamdrm.autoResend` (not remembered) | on/off, off after every start and when the panel closes | like "Resend" after 10 s of silence, three times per picture at most, only on the frequency of the picture and with Receive; "Stop" → `cancelAutoResend` | TX | FileModemPanel.qml; `file_modem.cpp` updateAutoResend | immediate |
| CtlChoice `hamdrmRepeat`, HamDRM panel | "Repeat": Off, 1–60 min, Off as delivered | `hamdrm.repeat` / `repeatMinutes` | repeat the round, pause in between; Off: entries lose their tick once sent | `FileModem::played`, waits for a picture being received | TX | FileModemPanel.qml; `file_modem.cpp` nextRound, untickSent | from the next round |
| Button `hamdrmResend`, HamDRM panel, only visible after a request | "Resend" | `hamdrm.resend` | only the requested segments, last 8 pictures | like "Send" | TX | FileModemPanel.qml; `file_modem.cpp` | immediate |
| Field `hamdrmMessageText`, button `hamdrmMessageSend`, HamDRM panel | "Send" | `hamdrm.sendMessage` | short message, at most 200 characters, goes out as `.txt` in Windows-1252 or UTF-8 | like "Send", once; Enter only on a free frequency (`sendMessageIfFree`) | TX | FileModemMessages.qml; `file_modem.cpp` | immediate |
| CtlChoice `altStage`, ALT-Modem panel | "Mode" | `altModem.setTxFormat` | BPSK 1/2, QPSK 1/2, QPSK 3/4, 8PSK 2/3, 16APSK 2/3, 16APSK 3/4 | `dsp::datalink::transmission`; missing parts go out one stage sturdier | TX | AltModemPanel.qml; `alt_modem.cpp` | from the next picture |
| CtlChoice `altReserve`, ALT-Modem panel | "Reserve" | `altModem.setTxFormat` | off, 10 %, 20 %, 10 % from the factory | spare blocks at the end, `dsp::datalink::transmission`; not with messages, requests and parts sent again | TX | AltModemPanel.qml; `alt_modem.cpp` | from the next picture |
| All other elements `alt…`, ALT-Modem panel | like HamDRM | `altModem.…` instead of `hamdrm.…` | like the rows `hamdrm…`, without "QAM", "Width" and "RS" | `dsp::datalink` instead of `dsp::hamdrm` | RX/TX | FileModemPanel.qml; `file_modem.cpp`, `alt_modem.cpp` | like HamDRM |
| Button, Audio panel | "+20 dB" | `micBoost` | boost ×10 (not for files) | microphone path before the EQ | TX | AP:128-134; T:266, 800 | immediate |
| Button, Audio panel | "EQ" | EQ on/off | equalizer | `MicEqualizer` | TX | AP:144-150; T:272-420 | immediate |
| ComboBox + Save/Delete, Audio panel | preset | `eq_preset` | EQ set | `MicEqualizer` | TX | AP:157-170, 415-434 | immediate |
| Button, Audio panel, right of preset | "Monitor" | `micMonitor` (not remembered) | microphone after Mic NR, EQ, gain to the speaker | `Interpolator` 16→48 kHz → `AudioOut::pushMicMonitor`, mixed after the anti-VOX tap | local | AP:175-184; `audio_out.cpp` mixMicMonitor | immediate, 40 ms buffer |
| "Low" control and 11 bands, Audio panel | "Low", band frequencies | `setEqLowCut` / `setEqGain` → `rebuildEq` | low cut, band gain | `MicEqualizer` (11 biquads) | TX | AP:283-320; T:405 | immediate, new chain under `eqMutex_` |
| CtlSlider `micGain`, sidebar | "MIC" | `transmit.micGainDb` | −20 … +30 dB | mic gain before VOX | TX | M:1606-1615; T:422, 801, 816 | immediate |
| CtlSlider, Audio panel | "Gain" | same | same | same | TX | AP:279 | immediate |
| Button `micMuteButton`, sidebar | "Mic Mute" | `tx.micMuted` | silence before VOX and level | microphone path | TX | M:1643-1657; T:261, 813-816 | immediate |
| Button `voxButton`, sidebar | "VOX" | `tx.vox` | VOX on/off | `dsp::Vox` → `applyPtt` | TX | M:1660-1675; T:428-449, 838-847 | immediate |
| Button, Audio panel | "VOX" | same | same | same | TX | AP:177-185 | immediate |
| Controls "Threshold", "Delay", "Anti-VOX", Audio panel | same | `setVoxThresholdDbfs` / `setVoxDelayS` / `setAntiVoxLevel` | VOX parameters | `Vox`, anti-VOX against the speaker tap | TX | AP:275-396; T:207-229, 434 | immediate |
| Buttons Sine, Two-tone, Pulsed tone, Noise, Speech noise (three columns), Tune panel | same | `tx.toggleTuneSignal` → `tx_tune` | tune signal, transmits | replaces the audio in the TX thread (at most 90 s) | TX | TunePanel.qml:44-66; T:551; PT:21, 894-911, 1032 | immediate, chain is flushed |
| Button `txCalibrateButton`, Tune panel, fourth column | "QTOC" | `radio.startTxCalibration` / `abortTxCalibration` → `tx_calibrate_start` / `tx_calibrate_abort` | start or abort the TX calibration, transmits a little over 4 s | PSK measuring frame through the tune path, echo search in the capture (`dsp/pskcal`, `txcal/session`) | TX | TunePanel.qml; RS:TX offset calibration; PR:pluto_rig_txcal.cpp | immediate; PTT, tune and frequency locked while it runs |
| Button `txCalibrateApplyButton`, Tune panel, fourth column | "Apply offset" | `radio.applyTxCalibration` → `set_tx_offset`, then `tx_calibrate_start` (check) | apply the suggested TX offset, check run | TX NCO | TX | TunePanel.qml; RS:TX offset calibration | immediate, check run right after |
| CtlCheck, Transmit panel | "Compressor" | `setTx` → `txAudioApply` | compressor on/off | `TxAudioChain` (USB/LSB only) | TX | RC:320-421; PT:749-750, 830-836 | immediate |
| CtlSlider, Transmit panel | "Compression" | same | compression | `TxAudioChain` | TX | RC:320-421; PT:869 | immediate |
| CtlSlider, Transmit panel | "Clipping" | same | clipper | `TxAudioChain` | TX | RC:320-421; PT:860 | immediate |
| CtlSlider, Transmit panel | "Presence" | same | presence boost | `TxAudioChain` | TX | RC:320-421; PT:838 | immediate |
| CtlChoice `highpassChoice`, Transmit panel | "High-pass" | same | high-pass | `TxAudioChain` | TX | RC:320-421; PT:847 | immediate |
| CtlChoice `tbwChoice`, Transmit panel | "TBW" | same | TX bandwidth | band-pass in `TxAudioChain` / sideband filter | TX | RC:320-421; PT:878; `txchain.cpp:146-154` | immediate; sideband filter rebuilt only when the lower edge drops |
| CtlCheck, Transmit panel | "Envelope clipping" | `setTx` | `EnvelopeClipper` | modulator | TX | RC:320-421; PT:830 | immediate |
| `modeChoice` / FreeDV keys (see A) | – | `set_rig_mode` → `txAudioApply`, `txFollow` | modulator per mode | `SsbModulator`, AM/FM, `CwKeyer`, RADE | TX | P:1055-1057 | immediate |
| Button `splitButton`, VFO panel | "Split" | `setVfo("split")` → `txFollow` | TX frequency from VFO B | TX NCO, TX LO if needed | TX/QO-100 | VB:164-173; PB:102-104; PT:123 | immediate; an LO side change restarts the TX stream, only while not keyed (PT:198-224) |
| Button `xitBox`, slider `xitSlider` + StepWheel, VFO panel | "XIT", tooltip "XIT offset" | `setVfo("xit"/"xit_offset")` → `txFollow` | XIT offset | TX NCO | TX | VB:197-264; PB:106-107, 118-119 | immediate |
| CheckBox + TextField, Settings | "TX offset" | `setTxOffsetOn` / `setOffset` → `set_tx_offset` (not connected: `applyStation`) | `tx_offset_hz` | transmit frequency | TX/QO-100 | SD:478-500; RS:169-194, 201; PT:133-143, 161-163 | immediate on the transmit NCO (since 05.12.2026), otherwise on the next open |
| CtlSlider `rfPowerSlider`, Transmit panel | "Power" | `setTx("rf_power")` → `guard_->refreshPower` | power in % → dBm | AD9361 TX attenuation (`hardwaregain`) | TX | RC:320-421; PT:809-822, 960-974; `safety.cpp:332-337` | immediate, also while transmitting |
| CtlSlider, Tune panel | "TX tune power" | `setTx("tx_tune_power")` | tune power | same | TX | TunePanel.qml:28-43; PT:809 | immediate |
| TextField, Settings "Radio" | "Maximum power" (dBm) | `setPowerMaxDbm` → `applyPowerMax` | `tx_power_dbm(_limit)` −35 … 0, empty = 0 | upper limit of the TX power | TX | SD:519-533; R:1150-1155, 1362-1374 | reconnect (display SD:539) |
| SpinBox, Settings "Radio" | "Maximum transmit time" (min) | `setPttMaxMinutes` → `applyPttMax` | StyXmtr.ini `ptt/max_minutes` 0 … 15, factory 5 | foot switch, MIDI, console: held or latched at most this long; 0 = watchdog only | TX | SD:1022-1027; `app/radio_station.cpp` (maximum transmit time) | immediate |
| TextField, Settings "Radio" | "TX buffer" (ms) | `setTxBufferMs` → `applyTxBuffer` | `tx_buffer_ms` 60-500 | TX kernel buffers, feed lead | TX | SD:555-568; R:1161-1165, 1209-1223; PT:110-117 | reconnect |
| Button `rxTxButton`, sidebar | "PTT" | `tx.setPtt(!ptt)` → `applyPtt` → `set_ptt` | PTT; red and "On Air" follow `tx.onAir`: also while QTOC, a test signal or another session keys. | `pttLoop` → `TxGuard::keyOn/keyOff` | TX | M:1703-1730; T:494-530; PT:389-415, 419 | immediate, lead `ptt_lead_s` 0.05 s |
| ^ key (left of the 1), keyboard | – | `PttKeyFilter` → `tx->setPtt(!ptt)` | toggle PTT | same | TX | `main.cpp:262-271`; `ptt_key.cpp:155-205` | immediate |
| CheckBox, ComboBox, "Search", Settings "IO control" | "PTT via foot switch", "Port" | `footSwitch.port` | port | `FootSwitch` → `RigPort::setPtt` | TX | SD:843-870; `app/foot_switch.cpp:61-79` | immediate |
| ComboBox, Settings "IO control" | "Line", "Behaviour" | `setLine` / `setMode` | CTS/DSR/DCD, hold/toggle | same (at most the maximum transmit time) | TX | SD:873-892; `app/foot_switch.cpp:81-105, 228` | immediate (line after release) |
| CheckBox, Settings "IO control" | "Invert (normally closed switch)" | `setInverted` | logic | same | TX | SD:896-901; `app/foot_switch.cpp:107-115` | immediate |
| CheckBox, ComboBox, SpinBox, table in Settings "IO control" | per module (CH340, TINY45) "Active" and "Count" (1, 2, 4, 8), per relay "Event" (PTT, CONNECT, GPO 1 to GPO 8) and "Delay (ms)"; "Search", "Add" | `setPttRelayEnabled` / `setPttRelayCount` / `setPttRelayEvent` / `setPttRelayDelay` / `refreshPttRelays` / `addPttRelay` → `applyPttRelay` | `ptt_output=usbrelay`, `ptt_relays` | PTT: `RelaySwitch::key` in `TxGuard::keyOn`, all modules together; CONNECT: `RelaySwitch::setConnected` in `PlutoRig::open`/`close`; GPO: `RelayHub::setGpo` | PTT: TX local; CONNECT: local | `RelayTable.qml`; `relay_switch.cpp` | NV, local only |
| Button per module, Settings "IO control" | "Test" | `pttRelayCheck(key)` | switch the module's relays for 500 ms, also without "Active"; only relays not in use | `RelaySwitch::test`, while connected via the rig (`ptt_switch_test`) | – | `relay_switch.cpp` | immediate |
| Buttons of the group "GPO" (left, right column, User-Btn) | "GPO 1" to "GPO 8" or an own name | `setGpo(number, on)` | all relays on this GPO, on after the delay, off at once | `RelayHub` → `RelaySwitch::setGpo` | local, also without a Pluto | `GpoButtons.qml`; `relay_hub.cpp` | immediate, off at the start |
| TextField, Settings "User-Btn" | "Buttons of the group GPO" 1 to 8 | `setGpoName(number, name)` | name of the button, empty = GPO n | `gpo/name1` to `gpo/name8` | – | `SettingsDialog.qml` | NV |
| Button `rogerButton`, sidebar | "Roger beep" | `tx.setTx("roger_peep")` | kind of beep | tone after PTT release (`rogerBegin`, USB/LSB only) | TX | M:1676-1699; T:566; PT:399, 647-695, 919-923 | from the next PTT release |
| Button, "Beep level" control, Audio panel | "Roger beep", "Beep level" | same, `setTx("roger_level")` | kind, level in dB | same | TX | AP:208-218, 388-390; PT:919-930 | from the next PTT release |

## D. I/Q recording and playback

| Control (widget/name, where) | Label in the UI | Signal/slot or setter | Parameter | Acts in stage | Path | File:line | Effect |
|---|---|---|---|---|---|---|---|
| Button, Recording panel | "● IQ Record" | `iq_record_start` | I/Q recording | tap in `process` before the chain, device rate | RX | RecordingPanel.qml:81; P:515-564, 732 | immediate |
| ComboBox, Settings "Audio" | "I/Q (IQ Record)" bits, split | `iqRecorder.bits` / `splitMb` | 16/32 bit, 0/1024/2048 MB | I/Q recording | RX | SD:337-356; `iq_recorder.cpp:62-75`; P:1702-1706 | from the next recording |
| Button, Recording panel | "▶ IQ Play" | `iq_play_start` / `iqPlayStop` | source is a file instead of the Pluto | replaces `readRx` in `process` | RX | RecordingPanel.qml:91; P:786, 855-887 | immediate |

## E. External control paths

Every path except the network service runs through the adapter `RigctldPort` (R:172ff., created at R:856-863) and lands in the same setters as the main window.

| Control (widget/name, where) | Label / command | Signal/slot or setter | Parameter | Acts in stage | Path | File:line | Effect |
|---|---|---|---|---|---|---|---|
| CheckBox, Settings "Interfaces" | "rigctld output on port %1" | `setRigctld` → `rigctld::Server::start/stop` | TCP 4532 | – | external | SD:944-948; R:871-875, 1040-1050 | immediate |
| rigctld `F` / `f` | – | `RigctldPort::setFrequency` → `Radio::setFrequency` | frequency | RX NCO/LO, TX follows | external | `rigctld.cpp:568-581` | immediate |
| rigctld `M` / `m` | – | `rigModeFor` → `Radio::setMode` | mode (PKTUSB → USB-D) | demod/modulator | external | `rigctld.cpp:311-325, 345, 582-598` | immediate |
| rigctld `T` / `t`, `\set_ptt_lease`, `\ptt_alive` | – | `setPtt` → `Transmit::setPtt` | PTT with lease 200-10 000 ms | PTT | external | `rigctld.cpp:599-637, 902-908`; R:225-231 | immediate |
| rigctld `S`, `V` | – | `setControl vfo/split`, `act vfo_a/vfo_b` | split, VFO | TX NCO, VFO | external | `rigctld.cpp:639-678` | immediate |
| rigctld `J`, `Z` | – | `vfo/rit_offset`, `vfo/xit_offset` (±2500) | RIT/XIT | RX/TX NCO | external | `rigctld.cpp:686-699` | immediate |
| rigctld `N` | – | `radio/step` | step size | UI | external | `rigctld.cpp:701-715` | immediate |
| rigctld `L`/`U` (table) | AF, RF, SQL, NR, AGC, FILTER, FILTER_WIDTH, NR_MODE, SQUELCH_MODE, FM_DEVIATION, RX_MUTE_DEPTH; switches NR, ANF, SQL, MUTE, RIT, XIT, AUTO_RIT, AUTO_VFO | `setControl("rx"/…)` → `setRx` | as in section A | receive chain | external | `rigctld.cpp:358-495`; R:324-456 | immediate |
| rigctld `L`/`U` (table) | RFPOWER, COMP, CLIP, TBW, PRESENCE, HIGHPASS, ROGER_PEEP, ROGER_LEVEL, CW_ID_LEVEL, TUNE_SIGNAL, TUNE_POWER; switches COMP, CLIP_ENV, RX_MUTE, TX_TUNE, ROGER, CW_ID | `setControl("tx")` → `Transmit::setTx` → `PlutoRig::setTx` | as in section C | transmit chain | external | `rigctld.cpp:403-490`; PT:808-930 | immediate |
| rigctld `L`/`U` (table) | MICGAIN, VOXDELAY, ANTIVOX, VOX_THRESHOLD, EQ_LOWCUT, EQ_1…11, KEYER_PAUSE; switches VOX, MIC_BOOST, MIC_MUTE, EQ, KEYER_REPEAT | `setControl("mic"/"vox"/"eq")` → `Transmit` | as in section C | microphone path | external | `rigctld.cpp:403-490` | immediate |
| rigctld `L` (table) | SCOPE_MODE, SPAN, EDGE, REF, RANGE, RESOLUTION, SPEED, WINDOW, PEAKS | `setControl("scope")` → `setScope` | as in section B | spectrum (Speed UI only) | external | `rigctld.cpp:403-490` | immediate |
| rigctld `L` | POWER_MAX | `radio/power_max_dbm` → `setPowerMaxDbm` | maximum power | TX limit | external | `rigctld.cpp:403-490`; R:385-388 | **reconnect** |
| rigctld `E`, `G`, `\send_voice_mem`, `\rec_voice_mem`, `\load_eq_preset` … | – | `act(...)` | memory, band, tune, voice keyer, EQ preset, AF set | depends on the action | external | `rigctld.cpp:252-304, 717-760`; R:458-642 | immediate |
| MIDI input/output, Settings "MIDI" | "Input", "Output" | `Midi::setInput/setOutput` | device | – | external | SD:1010-1039; `midi.cpp:320-350` | immediate |
| MIDI mapping (template, learn), Settings "MIDI" | "Template", "Apply", "Learn" | `applyTemplate`, `Engine.learn` | `midi/bindings` | – | external | SD:1071-1190 | immediate |
| MIDI functions | `vfo_dyn`, `vfo`, `stepsize`, `step:*`, `mode:*`, `vfo:A/B`, `switch:SPLIT`, `op:*`, `level:*`, `switch:*`, `voice:*`, `memory:n`, `mr:n`, `mr_audio:n`, `mr_recall:n` | `Engine::fire` / `button` → `RigctldPort` | as in the rigctld table | as in A-C | external | `midi_map.cpp:117-167, 766-957` | immediate; `level:POWER_MAX` → reconnect |
| MIDI `ptt_hold` / `ptt_toggle` | – | `Engine::setPtt` → `RigPort::setPtt` | PTT (at most the maximum transmit time) | PTT | external | `midi_map.cpp:550, 677-690, 794-810` | immediate |
| CheckBox, Settings "Console" | "Use the MX Creative Console directly …" | `Console::setEnabled` | HID++ on/off | – | external | SD:1263-1267; `console.cpp:386-400` | immediate |
| MX Console: keys and dial | assigned function | the same `midi::Engine` (`console.cpp:342`), page keys `console.cpp:420-425` | as MIDI | as MIDI | external | `console.cpp:650-672`; `console_protocol.cpp:157-266` | immediate |
| CheckBox, Settings "Interfaces" | "Share rig with LogRunner" | `setShare` → `startShare` (`service::Server` on the RigHub) | port 52100, token | network service | external | SD:954-958; R:923-1000 | immediate; without a hub one close/open |
| Network service: `call` | `set_frequency`, `set_rig_mode`, `set_rx`, `set_tx`, `set_vfo`, `set_scope`, `set_ptt`, `iq_*`, `auto_*`, `pin_beacon` … | `Session` → `Rig::call` unchanged | as in A-D | as in A-D | external | `service/session.cpp:213-280`; P:1606-1851 | immediate |
| TCI `VFO`, `RX_CHANNEL_ENABLE`, `SPLIT_ENABLE`, `MODULATION`, `DRIVE`, `TUNE`, `TUNE_DRIVE`, `RIT_*`, `XIT_*`, `TRX`, `RX_FILTER_BAND`, `VOLUME`, `MUTE`, `RX_VOLUME`, `RX_MUTE`, `RX_NR_ENABLE`, `RX_ANF_ENABLE`, `SQL_*`, `AGC_MODE`, `AGC_GAIN`, `RX_SENSORS*`, `TX_SENSORS*`, `AUDIO_*`, `IQ_*` | "TCI server", "Port", "RX level", "TX level" | `setTci` → `tci::Server`, levels through `setLevelsDb`; commands through `RigctldPort`, audio through `Transmit::streamAudio`, I/Q through `iq_stream_*` | WebSocket 50001 | frequency, mode, power, PTT, Tune, receive chain, meters, audio, I/Q | external | `tci_server.cpp` | immediate |
| TCI per memory receiver: `VFO`, `MODULATION`, `RX_FILTER_BAND`, `RX_NR_ENABLE`, `SQL_*`, `RX_SENSORS*`, `AUDIO_*` | Appearance > Memory receivers: "TCI server", "MR1" …, "Port" | `setMemoryRxTci` → `tci::Server` without a transmitter; commands through `MemoryRxPort` into the list of `MemoryRxColumn.qml`, audio through `AuxCables` | WebSocket 50011 to 50018 | frequency, mode, filter, NR, squelch, S meter and audio of this receiver, no transmitting | external | `memory_rx_port.cpp` | immediate |

---

## Gaps and anomalies

### Controls without effect or not connected

1. **Eight converter fields** on the Radio tab (2 m to 13 cm) are `enabled: false` and have no handler (SD:419-437, tooltip SD:426 "coming later").
2. **"Speed" in the Waterfall panel** only changes the row rate of the UI. The rig stays on "mid" (R:2036-2049, 2070). So rigctld `L SPEED` and MIDI `level:SPEED` only affect the display as well.
3. Since 23 Dec 2026 the marker "FreeDV" is a row of the table of frequency labels and can be hidden there (before, it was always shown while the FreeDV area existed). Without RADE it only tunes. Since 3 December `setMode` always jumps to the calling frequency (R:1908-1913).
4. **The Band, Mode and Audio tabs in RigControls** (RC:190-227, 457-482, 631-654) can no longer be reached, because `showTabs: false` (M:470, 1277) and no button opens them (comment M:348-349). Their elements (for example volume RC:197, squelch RC:205, `rigAfMute`) are dead code in the main window.
5. **The section header button** (`Section.qml:64-72`) is hidden everywhere with `showHeader: false`.
6. **"RF gain"** only works with HW AGC Off. With Slow/Fast the value is stored but not sent to the hardware (P:1259-1261). The UI does not show this.
7. **Auto notch** outside USB/LSB: the value is set, the notch stays off (`rx_chain.cpp:191`).
8. **USB relay** has no effect in network mode (R:1719 local only, R:1268).
9. **In data modes** filter, NR, squelch, notch, AGC and AF gain are set but not remembered (R:1963-1969).
10. **Transcription** can only be reached through the panel. rigctld, MIDI and the MX Console have no function for it (no `SHOW_TRANSCRIPTION`).
11. **CW Decoder** has no function of its own for rigctld, MIDI and the MX Console (no `SHOW_CW`). "Cycle sections" (`NEXT_SECTION`) reaches the panel, but not the button in it.

### DSP parameters without a matching control

| Parameter | Where | Remark |
|---|---|---|
| DSP AGC mode `agc_mode` | `rx_chain.cpp:117-129`, `config_defaults.json:17` | Times and type only from the configuration and the mode. "DSP AGC" switches it on and off, the **hardware** AGC of the AD9361 is called "HW AGC". |
| RF bandwidth of the AD9361 | `pluto_rig.cpp:265` (rate·0.9, at most 20 MHz) | fixed from the rate, only at stream start |
| TX drive `tx_drive_dbfs`, ALC on/off, limiter | `txchain.cpp:84-99` | configuration only, when the chain is built |
| Beacon on/off | `pluto_rig.cpp:283, 345` | tracker and beacon thread run on every open; they rest only on direct bands |
| `ptt_lead_s`, `ptt_tail_s`, `watchdog_s`, `heartbeat_timeout_s` | `safety.cpp:340, 383ff.`; `config_defaults.json:72-73` | configuration only |
| FFT size/frame rate of the detail view | `detail.cpp:14-16` | fixed |
| `cw_pitch_hz` | `rx_chain.cpp:211-215` | (unsure) no element found in the QML; only checked against the configuration |
| Low cut on receive | – | There is no RX stage of its own. On receive only the lower edge of the channel filter acts (`channel.cpp:21, 52-55`). The "Low" control belongs to the TX EQ (AP:283-295). |

### Several controls for the same parameter (risk of conflict)

| Parameter | Sources | What applies |
|---|---|---|
| **VFO frequency** | spectrum click (M:801), waterfall mouse wheel (M:808), digit click/wheel, arrow keys (M:1092), frequency field (VB:103), band combo, spot/memory labels, FreeDV mark, Memory, detail click/wheel, Auto-VFO, mode change to RADE (R:1924), rigctld `F`, MIDI `vfo`/`vfo_dyn`, MX Console, network service `set_frequency` | The last call wins. There is no lock between the sources. The VFO lock only blocks `setFrequency`, not the VFO keys (P:956-958, PB:185-186). **Notable:** the mouse wheel snaps to the step grid (R:1896-1905), the arrow keys do not (M:390-393). |
| **PTT** | PTT button, ^ key, VOX, voice keyer, Recording play, HamDRM, foot switch, rigctld `T`, MIDI/MX, network service | No OR and no counter: the last command applies (T:516-519). When the foot switch releases, a MIDI PTT drops too. Keying yourself aborts the keyer and the recording (T:495-501). In the hub there is one owner (`rig/hub.cpp:18-25, 53-75`). Tune signals run separately via `tx_tune`. |
| **Maximum power** | Settings (SD:528), rigctld `L POWER_MAX`, MIDI `level:POWER_MAX` | All of them write `tx/power_max_dbm`, and every change triggers a reconnect. A MIDI control mapped to it reconnects after every pause longer than 400 ms (R:851-853, 1376-1380). |
| **FM deviation** | Settings (SD:612), rigctld/MIDI `FM_DEVIATION` | both via `setRx`, the last value applies, acts on RX and TX at once |
| **RX gain** | "Apply measurement" (sets `rx_gain_db` + manual), "RF gain" and "HW AGC" (main window), rigctld `L RF`/`AGC` | After opening, `restoreRig` plays back `rx_settings/rf_gain` and `agc` (R:2008-2019). The manual setting wins over the calibration value, but `noise_floor_gain_db` stays calibrated. The noise reference for S/N follows the gain (`RxChain::applyNoiseFloor`) and the transponder's noise profile at the tuned frequency (`noise_floor_profile`). |
| **Filter, NR, AGC** | sidebar and Receive panel, memory recall, rigctld/MIDI | same setter, the last one applies; the displays follow via `rx_settings` |
| **Mic gain, VOX, roger** | sidebar and Audio panel, rigctld/MIDI | same property in `Transmit` |
| **AF gain** | AF slider, AF set change (R:1502), rigctld `L AF`, MIDI | the last one applies; a set change loads the value stored for that set |
| **Mode** | mode combo, FreeDV keys, FreeDV mark, Memory, rigctld `M`, MIDI `mode:*` | the last one applies. Hiding modes in the dialog (SD:203-208) only affects the menu; rigctld and MIDI still reach hidden modes (note SD:194) |
| **Transmit power** | "Power" and "TX tune power" | two separate values, both end in the TX attenuation; the tune state decides which one applies (PT:960-974) |

### Unsure or still to check

- **(unsure) LO planning at 768 kS/s:** With "inside", `planRxLo` picks the gap with the largest sum s+t, so the highest one, not necessarily the widest (`qo100.cpp:213-220`). The comment refers to Python's `max()`. We did not find the Python original.
- **(unsure) MM beacon at 768 kS/s:** We did not work out whether it lies inside the "inside" window. The code pauses it outside rate/2 − 10 kHz (`mmbeacon.cpp:485-489`).
- **(unsure) TX LO plan against the stream rate:** `txLoCheck` plans with `tx_sample_rate_hz` (PT:181, 187), while the stream runs at the negotiated RX rate `rateHz_` (PT:94, 113). Today `applySampleRate` sets both to the same value (R:1174-1178). If the negotiated and the requested rate differ, LO plan and NCO limit no longer match.
- **(unsure, only calculated) End of speech cut off:** With a 120 ms buffer and block size 16 384, about 85 ms sit in the Pluto at 1.344 MS/s (`kernelBuffersFor`). `ptt_tail_s` is 50 ms before the power drops. RADE waits for the buffers (`pluto_rig_rade.cpp:171-174`), the normal path does not. Not checked on the device.
- **(unsure) Sharing with a hub:** When a client attaches to a service with a hub, `Session::create` ignores the configuration it sends (`session.cpp:302-314`). LNB, offsets, power, buffer and rate of the client then have no effect.
- **(unsure) Touch:** Whether `MouseArea` clicks arrive on a touchscreen is standard Qt behaviour and not checked in the code. Mouse wheel tuning (`StepWheel`) explicitly refuses touchscreens (`StepWheel.qml:13`).
- **(unsure) Decimation stages:** The split per rate (768 k: 4·4; 1.344 M: 7·4; 2.304 M: 4·4·3; 3.072 M: 4·4·4) is derived from `resample.cpp:75-102`, not measured.
- **Not read in detail:** the internals of `OmlsaNr`, `AutoNotch`, `Agc`, `radeApply`, `pinBeacon`, `isolationFor` (anti-VOX) and the network path through `RemoteRig` (sweeps and audio, `remote_rig.cpp:135, 341`). Only the call sites are documented here.
