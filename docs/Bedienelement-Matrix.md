# StyXmtr: Bedienelement-Matrix

Stand: 04.12.2026, Code von StyXmtr 0.7.1b16 (Commit `f786fe9`). Zugehörige Diagramme: [Signalablaufplan.md](Signalablaufplan.md). Englische Fassung: [Control-Matrix.md](Control-Matrix.md). Transcription nachgetragen am 13.12.2026 (0.8.0b51, Commit `901d589`), HamDRM am 23.12.2026, ALT-Modem am 27.12.2026, CW Decoder am 30.12.2026; die übrigen Zeilennummern sind vom 04.12.

Die Tabelle folgt dem Signalweg, nicht dem Alphabet: zuerst Empfang von der Antenne bis zum Lautsprecher, dann der Anzeige-Zweig, dann Senden vom Mikrofon bis zur Antenne, am Ende die externen Steuerwege.

## Abkürzungen

**Dateien** (relativ zu `src/`): M = `app/qml/Main.qml`, RC = `app/qml/RigControls.qml`, VB = `app/qml/VfoBlock.qml`, SD = `app/qml/SettingsDialog.qml`, AP = `app/qml/AudioPanel.qml`, R = `app/radio.cpp`, RS = `app/radio_station.cpp`, T = `app/transmit.cpp`, P = `rig/pluto_rig.cpp`, PB = `rig/pluto_rig_band.cpp`, PT = `rig/pluto_rig_tx.cpp`.

**UI-Variante:**
- *Seitenleiste* gibt es in Layout 1 und Layout 2 gleich.
- *Bereich X* ist in Layout 1 ein eigener Bereich über die Seitenleisten-Knöpfe (M:1735-1786). In Layout 2 sitzt er in Bereich 1, nur einer zugleich (Detail, Beacon sync, MM beacon, S-Plot; M:429-434), oder in Bereich 2, rollend (Audio, Receive, FreeDV, Memory, Transmit, Tune, Voice-Keyer, Recording, Transcription, CW Decoder, Waterfall; M:445-456).
- *Wasserfall* bezeichnet die Zeile direkt unter dem Spektrum, in beiden Layouts.
- *Einstellungen* bezeichnet einen Reiter im Einstellungsdialog.
- Ist das gewählte Radio ein *Empfänger* (`radio.receiveOnly`), sind alle Bedienelemente unsichtbar, die nur dem Senden dienen; die externen Steuerwege lehnen sie ab (`rigctld::transmitControl`, `transmitAction`).

Eine eigene Touch-Oberfläche gibt es nicht (siehe [Signalablaufplan.md](Signalablaufplan.md), Abschnitt 0).

**Wirkung:**
- *sofort* = ab dem nächsten Block oder Callback, ohne Stream-Neustart.
- *NV* = „Neu verbinden“: `reconnectForSettings` → 400-ms-Timer → `close(); open();` (R:1376-1396). Während der PTT wird das verschoben.
- Die meisten `setRx`-Werte merkt sich Radio unter `rx_settings/<key>` und spielt sie nach jedem Öffnen wieder ein (`restoreRig`, R:1976-2019).

---

## A. Empfang: Antenne → Lautsprecher

| Bedienelement (Widget/Name, UI-Variante) | Beschriftung im UI | Signal/Slot oder Setter | Parameter | Wirkt in Stufe | Pfad | Datei:Zeile | Wirkung |
|---|---|---|---|---|---|---|---|
| ConnectionPanel, Einstellungen „Radio“ | Radio wählen, „Neu“, „Kopie“, „Löschen“, Felder des Radios, „Verbinden“ / „Trennen“; Statuszeile: Name des Radios (M `statusRadio`, öffnet die Seite), „Connect“ / „Disconnect“ (M `connectToggle`) | `selectRadio`, `addRadio`, `copyRadio`, `removeRadio`, `updateRadio`; `open` / `close` | Bezeichnung, Modell, Art, Bereich, Anschluss, Adresse (`radios/*`; Werte des benutzten Radios weiter unter `local/uri`, `remote/*`, `station/*` usw.) | Gerät bzw. Backend (Iio, Synth, Remote) | RX/TX | ConnectionPanel.qml; radio_selector.cpp | Wechsel trennt |
| ComboBoxen `radioDuplex`, `radioPttOutput`, Knopf `radioPttCheck`, Einstellungen „Radio“ (nur Transmitter) | „Betriebsart“, „PTT-Ausgang“, „PTT prüfen“ | `updateRadio` → beim Öffnen `applyTransmitter`; `checkPttOutput` | `simplex`, `ptt_output` (`power`, `mio`, mit USB-Relais `mio+usbrelay`), `radios/<id>/simplex`, `/ptt_output` | `PlutoRig::deafWhileTransmitting`; PTT-Schalter (`mio.cpp`, `joint_ptt.cpp`) | RX/TX | ConnectionPanel.qml; radio_selector.cpp | nur getrennt änderbar |
| ComboBox `sampleRateChoice`, Einstellungen | „Abtastrate“ | `Radio::setSampleRateHz` → `applySampleRate` | `rx_/tx_sample_rate_hz` (0,768/1,344/2,304/3,072 MS/s; RTL-SDR bis 2,304, Airspy nur 0,768), INI `rig/sample_rate_hz` | AD9361-Rate und FIR (`fir.cpp:162-176`), Dezimierer, TX-Interpolator, QO-100-LO-Lage | RX/TX/QO-100 | SD:578-596; R:1172-1178, 1232-1245 | NV |
| TextField `txConverterField`, Einstellungen | „QO-100 TX-Konverter“ (Aufwärtsmischer, MHz) | `setTxConverterMhz` → `applyStation` | `tx_converter_lo_hz` (2 m: 2254,49-2256,005, 70 cm: 1960,49-1970,005 MHz), `station/tx_converter_mhz` | Sende-LO am Pluto (Uplink minus Konverter) | TX/QO-100 | SD, RS, PT:`txLoCheck` | NV |
| TextField `lnbField`, Einstellungen | „QO-100 RX-Konverter“ (LNB, MHz) | `setLnbMhz` → `applyStation` | `lnb_lo_hz` (9000-11000 MHz), `station/lnb_mhz` | RX-LO-Plan und ZF-Rechnung | QO-100 RX | SD:438-452; RS:118-138, 191-193; PB:252-258 | NV |
| CheckBox + TextField, Einstellungen | „RX-Offset“ | `setRxOffsetOn` / `setOffset` → `applyStation` | `rx_offset_hz` (±100 000) | wirkt wie ein höherer LNB-Oszillator → RX-LO-Plan | QO-100 RX | SD:478-500; RS:169-188, 194; PB:253, 257 | NV, nur wenn sich der Wirkwert ändert |
| CheckBox `beaconCorrection`, Einstellungen | „Bakenkorrektur“ | `setBeaconCorrection` → `set_beacon_correction` (ohne Verbindung `applyStation`) | `beacon_correction` (ab Werk an) | aus: keine Bakenablage in Kette, Wasserfall und Feinnachführung (PLL, in USB-D/LSB-D und RADE mit 0,15 s Wartezeit); Messung, S9-Bezug und MM-Bake laufen weiter | QO-100 RX | SettingsDialog.qml; RS: `setBeaconCorrection`; `pluto_rig_beacon.cpp` | sofort (seit 05.12.2026) |
| CheckBox `mode2r2t`, Einstellungen | „2R2T-Modus“ | `setMode2r2t` → `reconnectForSettings` → `applyStation` | `mode_2r2t` (ab Werk aus) | aus: kein `antenna` in rx/tx_settings, RX1 und TX1 ohne Rücksicht auf `rx_antenna`/`tx_antenna`; an: ANT RX/TX in der Seitenleiste | RX, TX | SettingsDialog.qml; RS: `setMode2r2t`; `PlutoRig::open` | Neuverbinden (seit 07.12.2026) |
| Button, Einstellungen | „Empfang kalibrieren“ | `startCalibration` (trennt; über die StyXmtr-Bridge misst der Rechner am Pluto) | Messung Gain/Rauschboden | – (Messung) | RX | SD:654-658; RS:240-262 | sofort (Messlauf) |
| Button, Einstellungen | „Messung übernehmen“ | `applyCalibration` → `applyStation` | `rx_gain_db`, `rx_gain_mode=manual`, `noise_floor_*` (auch `noise_floor_profile`) | AD9361 `hardwaregain`/`gain_control_mode`, Rauschbezug | RX | SD:660-666; RS:197-209, 329-347 | verbindet sofort neu |
| ComboBox `bandChoice`, Seitenleiste | „Band …“ | `setFrequency(found.start_hz)` | Startfrequenz des Bandes | `followBand` → AD9361-RX-LO (`setLoHz`), Bandwechsel QO-100/direkt | RX/TX | M:1394-1412; P:950; PB:320-366, 402 | sofort, LO im laufenden Stream |
| MouseArea `pointer`, Linksklick, Wasserfall | – (Fadenkreuz) | `setFrequency(waterfall.hzAt(x))` | VFO-Frequenz | RX-NCO (`rx_chain.cpp:225`), bei Bandwechsel RX-LO, TX folgt | RX/TX | M:796-805; `waterfall_item.cpp:219`; P:950 | sofort |
| StepWheel (Mausrad), Wasserfall | – | `radio.tuneSteps(count)`, rastet aufs Schrittraster | Frequenz ± n·Schritt | RX-NCO | RX/TX | M:807-809; R:1896-1905 | sofort |
| FrequencyDisplay, Ziffer anklicken (TapHandler) | Ziffern | `digitStep` → `radio.stepHz`; `digitTuned` → `setFrequency` | ±10ⁿ Hz, Schritt | RX-NCO | RX/TX | FrequencyDisplay.qml:61-74; M:1068-1072 | sofort |
| FrequencyDisplay, Mausrad auf Ziffer | – | `digitStep`, `digitTuned` (ohne Rasten) | ±10ⁿ Hz | RX-NCO | RX/TX | FrequencyDisplay.qml:75-82 | sofort |
| Shortcut Up/Down (Tastatur) | – | `window.tuneSteps(±1)` → `setFrequency(f ± step)`, **ohne Rasten** | Frequenz ± Schritt | RX-NCO | RX/TX | M:1089-1098, 390-393 | sofort, nur wenn `arrowsTune` (M:374-380) |
| Shortcut Left/Right (Tastatur) | – | `moveStep(10 / 0.1)` → `radio.stepHz` | Schritt 1 Hz … 1 GHz | nur Schrittweite (UI) | – | M:1079-1088, 383-389 | sofort |
| TextField `frequencyEntry`, Bereich VFO | Platzhalter | Enter → `setFrequency(entryHz)`, Esc leert | Frequenz | RX-NCO/LO | RX/TX | VB:92-115 | sofort |
| ComboBox `frequencyUnit`, Bereich VFO | „Hz / kHz / MHz“ | nur `entryStore.unit` | Einheit der Eingabe | keine | – | VB:116-123 | – |
| SpotStrip-Label (Spot oder M-Marke) | DX-Call / „M1…“ | `tune(hz)` → `setFrequency` | Frequenz | RX-NCO/LO | RX/TX | SpotStrip.qml:105-113; M:762 | sofort |
| Memory-Taste „M n“, Bereich Memory | „M n“ | `recall`: `setFrequency`, `setMode`, `setRx(filter, filter_width, nr_mode, nr_level, squelch, squelch_mode, squelch_on)`; lang = speichern | Frequenz, Mode, Filter, NR, SQL | NCO, Demod, Kanalfilter, NR | RX/TX | MemoryKeys.qml:71-81, 152-187 | sofort |
| Buttons „Clr“, „+“, „−“, Bereich Memory | dto. | nur UI/Speicherliste | – | keine | – | MemoryKeys.qml:91-146 | – |
| Klick in die ZF-Hälfte, Bereich Detail | – | `setFrequency` (auf 10 Hz gerundet) | Frequenz | RX-NCO | RX/TX | DetailView.qml:129-139 | sofort |
| Mausrad in der ZF-Hälfte, Bereich Detail | – | `setFrequency(± 10 Hz)` | Frequenz | RX-NCO | RX/TX | DetailView.qml:141-144 | sofort |
| Buttons „VFO A“ / „VFO B“, Bereich VFO | „VFO A“, „VFO B“ | `setVfo("vfo_a"/"vfo_b")` → `vfoSelect` | aktiver VFO | NCO, ggf. LO; TX folgt | RX/TX | VB:131-156; R:2087; PB:85-87, 187-210 | sofort |
| Buttons „A = B“, „B = A“, „A ⇄ B“, Bereich VFO | dto. | `setVfo("vfo_equalize"/"vfo_b_to_a"/"vfo_swap")` | VFO-Inhalte | NCO/LO | RX/TX | VB:141-179; PB:127-183 | sofort |
| Button `ritBox` (Klick / lang drücken), Bereich VFO | „RIT“ | `setVfo("rit", on)` bzw. `("rit_offset", 0)` → `ritApply` | RIT an/aus, Ablage 0 | RX-NCO-Ablage | RX | VB:197-212; PB:100-101, 115-116, 214 | sofort |
| Slider `ritSlider` + StepWheel (Shift = 10 Schritte), Bereich VFO | Tooltip „Ablage“ | `setVfo("rit_offset")` | RIT-Ablage (±`kRitMaxHz`) | RX-NCO | RX | VB:213-246; PB:109-116 | sofort |
| Button `autoRitBox`, Bereich VFO | „Auto-RIT“ | `setAutoRit` | RIT automatisch | RX-NCO-Ablage (Thread `autorit`, nur USB/LSB auf QO-100) | RX/QO-100 | VB:282-295; R:2187; `pluto_rig_autotune.cpp:286, 497-502` | sofort |
| Button `autoVfoButton`, Bereich VFO | „Auto-VFO“ | `autoVfoStart` / `autoVfoCancel` | VFO einmal verschieben | `setFrequency(f + shift)`, TX folgt | RX/TX/QO-100 | VB:270-281; R:2099-2109; `pluto_rig_autotune.cpp:61, 252-282` | sofort |
| Klick ins Bakenbild, Bereich Beacon sync | – | `pinBeacon` | festgelegte Bake | Baken-Tracker → `beaconOffset` im RX-NCO und Wasserfall | QO-100 RX | RC:684-691; R:2173; `pluto_rig_beacon.cpp:465` | sofort |
| Button, Bereich Beacon sync | „Auto“ | `unpinBeacon` | Bake automatisch | dto. | QO-100 RX | RC:734-738; R:2180 | sofort |
| ComboBox `agcChoice`, Seitenleiste | „HW AGC Off/Slow/Fast“ | `setRx("agc")` → `applyGain` | `gain_control_mode` manual / slow_attack / fast_attack | **AD9361-Hardware-AGC** (nicht die DSP-AGC) | RX | M:1472-1485; P:69-70, 1144-1152, 1244-1265 | sofort |
| CtlChoice `rxAgcChoice`, Bereich Receive | „HW AGC“ | dto. | dto. | dto. | RX | RC:234-314; P:1144 | sofort |
| CtlSlider, Bereich Receive | „HF-Verstärkung“ (0-70 dB) | `setRx("rf_gain")` → `setRxHardwaregainDb` | RX-`hardwaregain` | AD9361-RX-Gain, **nur bei HW AGC Off** | RX | RC:234-314; P:1139-1143, 1259-1261 | sofort |
| CtlChoice `dspAgcChoice`, Bereich Receive unter „HF-Verstärkung“ | „DSP AGC Auto/Off“ | `setRx("dsp_agc")` → `applyDspGain` → `RxChain::setManualGain` | `dsp_agc` auto / off; bei off übernimmt `dsp_gain` die letzte Verstärkung | **DSP-AGC** hinter dem Kanalfilter; in FM, WFM und RADE fest auto, beim Wechsel in Datenarten auto | RX | RigControls.qml; `channel.cpp` (`follow`) | sofort |
| CtlSlider `dspGain`, Bereich Receive unter `dspAgcChoice` | „DSP-Verstärkung“ (-20 bis 60 dB) | `setRx("dsp_gain")` | `dsp_gain` | feste Verstärkung der DSP-AGC, **nur bei DSP AGC Off** | RX | RigControls.qml | sofort |
| ComboBox `modeChoice`, Seitenleiste | „Mode LSB…“ | `setMode` → `set_rig_mode`; bei RADE auf QO-100 zusätzlich Split aus, VFO A, 10 489,640 MHz | Betriebsart | Demodulator, Filtersatz, AGC-Art, Notch, NR (Datenarten aus), TX-Modulator | RX/TX | M:1413-1428; R:1907-1927; P:1000-1059 | sofort |
| CheckBox `followBandplan`, Einstellungen Seite Darstellung | „Mode Follow Bandplan“ | `followBandplan` → `Radio::applyBandplan` → `set_rig_mode` | Betriebsart nach dem Bandplan (`core/bandplan.cpp`), einmal je Abschnitt, wenn der VFO 0,3 s ruht; nicht beim Senden; ab Werk aus, wird gemerkt | wie `modeChoice` | RX/TX | SettingsDialog.qml; `radio.cpp` | sofort |
| Buttons „RADE“ / „RADE V2“, Bereich FreeDV | dto. | `setMode` | Mode RADE/RADE2 | RADE-Decoder und -Encoder | RX/TX | RC:502 | sofort |
| Button `radeCatch`, Bereich FreeDV | „AFC“ | `setRadeCatch` → `set_rade_catch` (ohne Verbindung `applyStation`) | `rade_catch` (ab Werk an) | RADE-V2-Decoder: ein Sprung um 60 Hz, wenn das Signal 32 bis 90 Hz daneben liegt, zurück ohne Einrasten; VFO und Sender unverändert | RX | RigControls.qml; `CatchAid` in `dsp/rade.cpp` | sofort |
| SpotStrip-Marken, die Frequenzlabels, ab Werk „WSJT-X“, „FreeDV“, „HamDRM“, „BC“, „EM“ | Text der Marke | `recallMark`: `setMode`, `setFrequency`, `setRx(filter)`, `setRx(nr_mode)`, je nach Zeile | Frequenz, dazu Mode, Filter und NR der Zeile (ab Werk WSJT-X und HamDRM USB-D, FreeDV RADE2, BC und EM USB mit FIL 1 und OM-LSA) | Demod, NCO | RX/TX | SpotStrip.qml; Main.qml `onMarkChosen` | sofort |
| `specialShown_n`, `specialKhz_n`, `specialMode_n`, `specialFilter_n`, `specialNr_n`, `specialFlag_n`, `specialDescription_n`, Einstellungen > Frequenzlabels | „Anzeige“, „Frequenz (kHz)“, „Mode“, „Filter“, „NR“, „Marke“, „Beschreibung“ | `Theme.setSpecialFrequency` | `specialFrequencies` (JSON, für alle Layouts; leer = ab Werk) | die Marken im Spot-Streifen; Mode, Filter und NR wirken beim Klick auf die Marke, „–“ lässt sie stehen, im Datenbetrieb sind Filter und NR grau | – | SettingsDialog.qml, Seite 13; Theme.qml | Haken und Listen sofort, Felder mit Enter oder beim Verlassen |
| `specialAdd`, `specialRemove_n`, `specialReset`, Einstellungen > Frequenzlabels | „Hinzufügen“, „Löschen“, „Standardwerte“ | `Theme.addSpecialFrequency`, `removeSpecialFrequency`, `resetSpecialFrequencies` | wie oben; neue Zeile mit der Frequenz des VFO, Standardwerte lassen eigene Zeilen stehen | nur Anzeige | – | SettingsDialog.qml, Seite 13; Theme.qml | sofort |
| CheckBox `reporterEnabled`, Einstellungen > StyXmtr-Reporter | „Empfangsfrequenz melden“ | `Reporter::setEnabled`; beim ersten Mal davor das Popup `reporterNote` („Einschalten“, „Abbrechen“) | `reporter/enabled` (ab Werk aus), `reporter/noticed` | Rufzeichen, Empfangsfrequenz und Mode des Hauptempfängers gehen an logrunner.dl1egl.de, nur auf QO-100; Empfang und Senden unverändert | – | SettingsDialog.qml, Seite 14; `app/reporter.cpp` | erste Meldung nach 5 s Ruhe, dann alle 5 min und nach einem Wechsel, frühestens 60 s nach der vorigen; Abmeldung sofort |
| Button `reporterShowList`, Fenster StyXmtr-Reporter (`reporterMinutes`, Zeilen `reporterRow_…`) | „Liste anzeigen“, „Meldungen der letzten“ | `Reporter::setWatching`, `setMinutes`; Doppelklick auf eine Zeile: `recallMark` | `reporter/minutes` (ab Werk 15), `ui/reporterWindow` | der Doppelklick stellt Frequenz und Mode der Station ein, gesperrt beim Senden und ohne Radio; die Liste wird nur bei offenem Fenster geholt | RX/TX | ReporterWindow.qml; `app/reporter.cpp` | sofort, die Liste rund einmal je Minute |
| CheckBox `reporterLabels`, ComboBox `reporterSpan`, Einstellungen > StyXmtr-Reporter; Marken `stationLabel` im Spot-Streifen | „StyXmtr-Reporter-Label anzeigen“, „Meldungen der letzten“, Rufzeichen | `Reporter::setLabels`, `setMinutes`; Klick auf die Marke: `tuneToStation` → `recallMark` | `reporter/labels` (ab Werk aus), `reporter/minutes` | der Klick stellt Frequenz und Mode der Station ein, gesperrt beim Senden; die Marken füllen nur Lücken zwischen den anderen | RX/TX | SpotStrip.qml `stationEntries`; Main.qml | sofort, die Liste rund einmal je Minute, solange ein Radio verbunden ist |
| ComboBox `filterChoice`, Seitenleiste | „Filter FIL 0-3“ | `setRx("filter")` → `applyFilter` → `RxChain::setFilterPreset` | Filtersatz fil0…fil3, Breite zurück auf 0 | `ChannelFilter`, danach AGC-Bandbreite und Notch-Band | RX | M:1431-1442; P:1124-1129, 1219; `rx_chain.cpp:160-174` | sofort, mit Überblendung (`channel.cpp:179-183`) |
| CtlChoice `rxFilterChoice`, Bereich Receive | „Filter“ | dto. | dto. | dto. | RX | RC:269 | sofort |
| CtlSlider, Bereich Receive | „Filterbreite“ | `setRx("filter_width")` | Filterbandbreite | `ChannelFilter::setBandwidth` | RX | RC:234-314; P:1130-1138 | sofort |
| Button `autoNotchButton`, Seitenleiste | „Auto notch“ | `setRx("auto_notch", !on)` → `applyNotch` | Notch an/aus | `AutoNotch`, **nur in USB/LSB** | RX | M:1457-1471; P:1163-1166, 1274; `rx_chain.cpp:176-192` | sofort |
| ComboBox `nrChoice`, Seitenleiste | „NR Off / NR OM-LSA“ | `setRx("nr_mode")` → `applyNr` | NR-Art | `OmlsaNr` (nicht in Datenarten) | RX | M:1443-1454; P:1153-1157, 1267 | sofort |
| CtlChoice `rxNrChoice`, Bereich Receive | „NR“ | dto. | dto. | dto. | RX | RC:234-314 | sofort |
| CtlSlider, Bereich Receive | „NR-Level“ | `setRx("nr_level")` | NR-Stärke | `OmlsaNr::setLevel` | RX | RC:234-314; P:1158-1162 | sofort |
| ComboBox `rxAntennaChoice`, Seitenleiste über Band (nur mit 2R2T-Modus und RX2, Firmware 2r2t) | „ANT RX1 / ANT RX2“ | `setRx("antenna")` → `applyRxAntenna` → `IioBackend::switchRxPort` | Empfangseingang je Band (`rx_antenna`, gemerkt in `station/rx_antenna`) | I/Q `voltage0/1` bzw. `voltage2/3`, Gain/AGC an phy `voltage0` bzw. `voltage1` | RX | M:1465-1482; P:1233-1251; PB:378-416 | sofort, rund 20 ms Lücke; beim Bandwechsel von selbst |
| ComboBox `txAntennaChoice`, Seitenleiste über Mode (nur mit 2R2T-Modus und TX2, Firmware 2r2t, Senden frei) | „ANT TX1 / ANT TX2“ | `setTx("antenna")` → `applyTxAntenna` → `TxGuard::switchPort` → `IioBackend::switchTxPort` | Sender je Band (`tx_antenna`, gemerkt in `station/tx_antenna`) | DDS-Kanäle `voltage0/1` bzw. `voltage2/3`; Leistung, Stumm und PTT am aktiven phy-Kanal, der andere fest −89,75 dB | TX | M:1483-1502; PT:1085-1112; PB:407-439 | nur ohne PTT; nach Bandwechsel vor dem nächsten Tasten |
| ComboBox, Einstellungen „Radio“ | „FM-Hub“ | `setRx("fm_deviation")` → `applyFmDeviation` | 2500 / 5000 Hz | FM-Demodulator **und** FM-Modulator | RX/TX | SD:605-612; P:1189-1196, 1234 | sofort, nur mit Verbindung |
| ComboBox `squelchChoice`, Seitenleiste | „SQL-Off / SQL-Level / SQL-Level&Voice“ | `setRx("squelch_mode")` + `setRx("squelch_on")` → `applyOutput` | Squelch an/aus, Pegel/Sprache | `Output` (Squelch, Rampe 10 ms, Hang 0,35 s) | RX | M:1499-1535; P:1176-1184, 1281-1302 | sofort |
| CtlSlider `squelchThreshold`, Seitenleiste | (ohne Beschriftung) | `setRx("squelch")` | Schwelle 0-100 % → 0-30 dB SNR | `Output::setSquelchDb` | RX | M:1536-1548; P:55, 95-101, 1167-1175 | sofort |
| Button, Bereich Audio | „RX Mute“ | `setTx("tx_rx_mute")` → `applyOutput` | RX beim Senden absenken | `Output::setVolume` während TX | RX/TX | AP:195-203; PT:824; P:1297-1300 | sofort |
| CtlSlider, Bereich Audio | „Mute-Tiefe“ | `tx.setTx("tx_rx_mute_depth")` | Absenkung in %, Doppeltipp = 100 | dto. | RX/TX | AP:375-382 | sofort |
| TextField, Einstellungen „Radio“ | „Pegel ohne Bake“ (dB) | `setRx("level_offset_db")` | Pegelkorrektur ±30 dB | S-Meter-Bezug auf direkten Bändern | RX | SD:626-640; P:1197-1200 | sofort, nur mit Verbindung |
| ComboBox (je Set), Einstellungen „Ton“ | „Lautsprecher“ | `outputDevice1/2` → `setSetDevice` → `applyAudioRoute` | Wiedergabegerät (`audio/output`, `audio/output2`) | `AudioOut` | RX | SD:242-247; R:1454-1464, 1613-1632 | sofort, wenn das Set aktiv ist |
| ComboBox, Einstellungen „Ton“ | „Ausgang zum Datenprogramm“ / „… zum CW-Programm“ | `setDataOutputDevice` / `setCwDataOutputDevice` | Wiedergabegerät in USB-D/LSB-D bzw. CW-D | `AudioOut` | RX | SD:265-270, 286-291; R:1554-1559, 1575-1587 | sofort |
| Buttons `afSet1Button` / `afSet2Button`, Seitenleiste | „AF-Set 1/2“ | `radio.afSet` → `switchAudioSet`, `applyAudioRoute` | aktives Set: Geräte, AF-Gain, Mic-EQ, VOX, Gain | Soundkarten öffnen neu; RX-Mute/Roger ans Rig | RX/TX | M:1569-1583; R:1472-1517; T:589, 650-664 | sofort, Soundkarten neu |
| Button „● Record“, Bereich Recording | „● Record“ | `recorder.toggleRecord` | Aufnahme an/aus | Abgriff hinter der Kette, vor AF-Gain; beim Senden plus Mikrofon (`Recorder::feedMic`, nach der Mikrofonkette) | RX/TX | RecordingPanel.qml:36; R:1650 | sofort |
| TextField, ComboBox, Einstellungen „Ton“ | „Ordner“, „Format“ | `recorder.folder` / `format` | Zielordner, WAV/MP3 | Recorder | RX | SD:309-329; `recorder.cpp:69-93` | ab der nächsten Aufnahme |
| Button `transcriptionButton`, Bereich Transcription | „Transcription“ | `switchOn` → Rückfrage oder `TranscriptionWindow.open` → `transcriber.start`; aus: `shut` oder Fenster schließen → `stop` | Erkennung an/aus; auf dem Raspberry Pi ausgeblendet, dort nur ein Hinweis (`transcriber.supported`) | eigener Abgriff neben Recording (`Transcriber::feed`, 48 kHz, höchstens 10 s Rückstau), whisper.cpp im eigenen Faden; ruht bei PTT (`setTransmitting`), außer mit Own TX | RX | TranscriptionPanel.qml:24-28, 94-101; TranscriptionWindow.qml:24-35; R:188-191, 1014-1018; `transcriber.cpp`:247-309 | sofort; fehlt das Modell, erst die Rückfrage |
| CtlChoice `transcriptionModel`, Bereich Transcription | „Modell“: Small, Turbo | `transcriber.model` | Sprachmodell (`ui/transcription`) | Laden des whisper.cpp-Modells | RX | TranscriptionPanel.qml:104-110; `transcriber.cpp`:123-134 | startet die laufende Erkennung neu |
| CtlChoice `transcriptionLanguage`, Bereich Transcription | „Sprache“: Auto, German … | `transcriber.language` | Auto oder feste Sprache | Sprachfestlegung je Abschnitt | RX | TranscriptionPanel.qml:113-119; `transcriber.cpp`:136-147 | startet die laufende Erkennung neu |
| CtlChoice `transcriptionTranslate`, Bereich Transcription | „Übersetzen“: Off, German, English | `transcriber.translate`; fehlt das Modell, Rückfrage | Zielsprache | Opus-MT über ONNX Runtime im Faden der Erkennung | RX | TranscriptionPanel.qml:122-136; `transcriber.cpp`:206-220 | ab dem nächsten Abschnitt |
| Button `saveTextButton`, Bereich Transcription | „Save text“ | `transcriber.saveText` | Textdatei an/aus | `TranscriptFile` im Ordner der Aufnahmen | RX | TranscriptionPanel.qml:143-147; `transcriber.cpp`:235-245 | ab der nächsten Zeile |
| CheckBox `ownTxBox`, Bereich Transcription | „Own TX“ | `transcriber.ownTx` | eigene Sendung mitschreiben an/aus, Zeilen mit „TX“ | Abgriff verwirft PTT + 1 s nur, wenn aus | RX/TX | TranscriptionPanel.qml:149-159; `transcriber.cpp`:235-241, 522-541 | ab dem nächsten Block |
| Buttons `modelDownloadButton`, `modelQuestionCancel`, `modelDownloadCancel`, Bereich Transcription | „Download“, „Cancel“ | `transcriber.download(what)` / `cancelDownload` | Modelle nach `~/StyXmtr/Modelle` | `ModelDownload` (Katalog `:/models/catalog.json`, SHA-256) | – | TranscriptionPanel.qml:160-212; `transcriber.cpp`:170-204; `model_download.cpp` | einmalig, geht ins Netz |
| Buttons `transcriptionCopy` / `transcriptionClear`, Fenster Transkription | „Copy“, „Clear“ | `transcriber.copyToClipboard` / `clear` | alle Zeilen | Zwischenablage, Liste | – | TranscriptionWindow.qml:213-230; `transcriber.cpp`:326-347 | sofort |
| Button `cwButton`, Bereich CW Decoder | „CW Decoder“ | `cwReader.start` / `stop` | Mitlesen von CW an/aus, nach jedem Start aus; läuft bei geschlossenem Bereich weiter | eigener Abgriff neben Recording und Transcription (`CwReader::feed`, 48 kHz, höchstens 10 s Rückstau), immer der Hauptempfang; Tonsuche und DeepCW über ONNX Runtime im eigenen Faden (`dsp/cw_decoder.cpp`); liest nur in CW, CW-R, CW-D und CW-R-D, ruht bei PTT und 1 s danach | RX | CwPanel.qml:47-54; `cw_reader.cpp`:161-224, 325-410; R:235-237, 1631-1639 | sofort |
| Buttons `cwCopy` / `cwClear`, Bereich CW Decoder | „Copy“ (2 s lang „Copied“), „Clear“ | `cwReader.copyToClipboard` / `clear` | alle Zeilen, höchstens 500; ohne Text gesperrt | Zwischenablage, Liste | – | CwPanel.qml:65-86; `cw_reader.cpp`:226-238 | sofort |
| Button `hamdrmReceive`, Bereich HamDRM | „Receive“ | `hamdrm.start` / `stop` | Suche nach digitalen SSTV-Bildern an/aus, nach der Installation an, wird gemerkt | eigener Abgriff neben Recording und Transcription (`FileModem::feed`, 48 kHz, höchstens 10 s Rückstau), Demodulator im eigenen Faden; ruht bei PTT und 1 s danach | RX | FileModemPanel.qml; `radio.cpp`:1282; `file_modem.cpp` | sofort |
| Buttons `hamdrmLarge` / `hamdrmFolder`, Liste `hamdrmReceivedList`, Bereich HamDRM | „Large“, „Folder“, Eintrag antippen, Doppelklick auf das Bild | `FileModemWindow.open` / Liste statt Bild / `hamdrm.show` / `hamdrm.openFolder` | großes Bild, Liste der empfangenen Bilder, gezeigtes Bild, Ordner `HamDRM` bei den Aufnahmen (Dateien in `HamDRM/Files`); Dateien öffnet StyXmtr nie | nur Anzeige | – | FileModemPanel.qml; `file_modem.cpp` | sofort |
| CtlSlider `afGain`, Seitenleiste | „AF“ | `setRx("af_gain")`; lokal `Radio::applyAfMute` → `AudioOut::setVolume` | AF-Gain 0-200 % | `VolumeStage` im `audio-feed`-Thread | RX | M:1588-1602; R:1409-1416, 2309; P:1167-1175, 1288 | sofort, gleitet über einen Block |
| Button `afMuteButton`, Seitenleiste | „AF Mute“ | `setRx("af_mute")`; wirksam `audio_->setAfMuted` | Ausgang stumm | `AudioOut::render`, hinter Recording und VU | RX | M:1623-1641; R:1411; `audio_out.cpp:268`; P:1185-1188 | sofort; in Datenarten gesperrt |

## B. Anzeige-Zweig: Spektrum, Wasserfall, Detail

| Bedienelement (Widget/Name, UI-Variante) | Beschriftung im UI | Signal/Slot oder Setter | Parameter | Wirkt in Stufe | Pfad | Datei:Zeile | Wirkung |
|---|---|---|---|---|---|---|---|
| CtlChoice, Wasserfall | „Modus“ CENT / FIX | `setScope("scope_mode")` → `applyScopeView` | Ausschnitt folgt VFO oder fest | `Spectrum` (Ausschnitt) | RX-Anzeige | M:1009-1017; R:2035; P:1359-1361, 1459 | sofort |
| CtlChoice `spanBox`, Wasserfall | „Span“ ±5 kHz … ±1 MHz | `setScope("scope_span")` | Spanne | `Spectrum` | RX-Anzeige | M:1018-1038; P:1362-1364 | sofort |
| CtlChoice `edgeBox`, Wasserfall | „Kanten“ Edge 1-7 | `setScope("scope_edge")` | feste Kante | `Spectrum` | RX-Anzeige | M:1039-1049; P:1365-1371 | sofort |
| CtlSlider, Wasserfall | „Ref.-Pegel“ | `setScope("scope_ref")` → `spectrum_->setRef` | Referenzpegel | `Spectrum` (Byteskala) | RX-Anzeige | M:1111-1121; P:1392-1396 | sofort |
| CtlSlider, Wasserfall | „Umfang“ | `setScope("scope_range")` | Dynamikumfang | `Spectrum` | RX-Anzeige | M:1122-1131; P:1397-1401 | sofort |
| Resolution, Bereich Waterfall | „Resolution“ | `setScope` → `applyClock` | FFT-Größe 8192-65 536 | `Spectrum` (auch Bildrate) | RX-Anzeige | RC:545-628; P:77-78, 1375-1386, 1422-1432 | sofort |
| Window, Bereich Waterfall | „Window“ | `setScope` → `setWindow` | Fensterfunktion | `Spectrum` und Detail | RX-Anzeige | RC:545-628; P:1375-1386 | sofort |
| Peak, Bereich Waterfall | „Peak“ | `setScope("scope_peaks")` | Spitzenmarken | `Spectrum` | RX-Anzeige | RC:545-628; P:1387 | sofort |
| Speed, Bereich Waterfall | „Speed“ | `setScope("scope_speed")` wird in Radio abgefangen | Zeilenrate | **nur Oberfläche** (`rowsPerSweep`), das Rig bleibt auf „mid“ | Anzeige | RC:545-628; R:2036-2049, 2070; M:777 | sofort |
| Unit, Peak label, Max hold, Bereich Waterfall | dto. | nur `uiState`, Max hold zusätzlich `waterfall.clearHold` | Anzeige | WaterfallItem/TraceItem | Anzeige | M:1280-1285 | sofort |
| SplitHandle `scopeSplit` (Ziehen, Doppelklick, Hoch/Runter) | Tooltip „Spektrum | Wasserfall“ | `uiState.split` | Anteil Kurve/Wasserfall | nur UI | – | M:812-819; SplitHandle.qml:25-47 | sofort |
| CtlChoice, Bereich Bandscope, Spalte Spektrum | „Smoothing“ | `Theme.store.smoothing` | Faktor 1/0,5/0,3/0,15 | Glättung der Kurve (nicht Wasserfall) | Anzeige | RC:594-607; M:780; RC:712; DetailView.qml:99 | sofort |
| ComboBox, Slider, Einstellungen „Darstellung“ | „Zeilen für DX-Spots“, „Höhe des Bandscope“ | `Theme.store.spotRows` / `scopeHeight` | Zeilen, 200-900 px | nur UI | – | SD:124-140; M:751, 778 | sofort |
| Bereichsknöpfe Detail / Beacon sync | „Detail“, „Beacon sync“ | `uiState` → `setViewsWanted` | Abfrage an/aus | startet/stoppt Polling `read_detail_view` / `read_beacon_view` | Anzeige | M:633-634; R:2115, 2136-2164 | sofort |
| Auswahl Pegel/Ansicht, Regler Span/Umfang/Ref., Bereich Detail | dto. | nur Anzeige | – | DetailView | Anzeige | DetailView.qml:219-293 | sofort |
| Auswahl „Zeit“, Bereich Detail | „Zeit“ | `setWaveDivMs` | Abfrageparameter | Detail-Abfrage | Anzeige | DetailView.qml:38; R:2166 | sofort |
| Button, Bereich Beacon sync | „Decode“ | öffnet Popup, liest `beaconText` | – | PSK-Bakentext (Anzeige) | QO-100 | RC:739-744 | – |
| Fenster „DX spots“, „History“, „Show“, Bereich MM beacon | dto. | `mmOpen`, Dateizugriff | – | Anzeige der MM-Bake | QO-100 | MmBeaconPanel.qml:184-241; R:2664 | – |

## C. Senden: Mikrofon → Antenne

In USB-D, LSB-D, CW-D und CW-R-D sind alle Elemente gesperrt und blass, die dort nichts bewirken: Bereich Audio außer dem Pegelmesser, Bereich Transmit außer CW WPM, der Voice-Keyer, in der Seitenleiste MIC, Mic Mute, VOX und Roger beep/CW ID (dazu AF Mute, Abschnitt A), ebenso ihre Kacheln im Statusbereich. Maßgeblich ist `radio.dataAudio`. PWR, ALC und PTT-Timer wirken weiter.

| Bedienelement (Widget/Name, UI-Variante) | Beschriftung im UI | Signal/Slot oder Setter | Parameter | Wirkt in Stufe | Pfad | Datei:Zeile | Wirkung |
|---|---|---|---|---|---|---|---|
| ComboBox (je Set), Einstellungen „Ton“ | „Mikrofon“ | `inputDevice1/2` → `transmit_->setMicDeviceName` | Aufnahmegerät | `AudioIn` | TX | SD:250-255; R:1454-1464, 1628-1631 | sofort, wenn das Set aktiv ist |
| ComboBox, Einstellungen „Ton“ | „Eingang vom Datenprogramm“ / „… vom CW-Programm“ | `setDataInputDevice` / `setCwDataInputDevice` | Aufnahmegerät in Datenarten | `AudioIn` → `onDataChunk` (ohne EQ, Gain, VOX) | TX | SD:273-278, 294-299; R:1561-1587; T:745-776 | sofort |
| Slot-Taste, Bereich Voice-Keyer | Slot-Nummer | `keyerPlay` | Wiedergabe + PTT | `VoiceKeyer::step` ersetzt das Mikrofon | TX | VoiceKeyer.qml:48-53; T:719, 784 | sofort |
| Button „●“, Bereich Voice-Keyer | „●“ | `keyerRecord` | Aufnahme eines Slots | Voice-Keyer | TX | VoiceKeyer.qml:55-61; T:713 | sofort |
| Checkbox/Feld, Bereich Voice-Keyer | „Wiederholen“, „Pause“ | `keyerOptions` | Wiederholung, Pause | Voice-Keyer | TX | VoiceKeyer.qml:79-107 | sofort |
| Button „▶ Play“, Bereich Recording | „▶ Play“ | `recorder.play` | Datei senden mit PTT | `Recorder::step` (nur wenn der Keyer nichts liefert) | TX | RecordingPanel.qml:46; `recorder.cpp:275`; T:789-791 | sofort |
| CtlChoice `hamdrmMode`, `hamdrmQam`, `hamdrmKhz`, `hamdrmRs`, Bereich HamDRM | „Mode“, „QAM“, „Width“, „RS“ | `hamdrm.setTxFormat` | A/B/E, 4/16/64, 2,3/2,5 kHz, off/RS1–RS4 | `dsp::hamdrm::transmission` | TX | FileModemPanel.qml; `file_modem.cpp` | ab dem nächsten Bild |
| CtlChoice `hamdrmSize`, `hamdrmQuality`, Bereich HamDRM | „Size“, „Quality“ | `hamdrm.setTxFormat` | 320–1280 px, Low/Normal/High | Verkleinern und Komprimieren (`sstvimage::prepare`) | TX | FileModemPanel.qml; `file_modem.cpp` | sofort, Bilder werden neu vorbereitet |
| Button `hamdrmApply`, Bereich HamDRM, nur auf QO-100 nach einer mitgelesenen eigenen Sendung sichtbar | „Apply“ | `hamdrm.applyAdvice` → `setTxFormat` | stellt Mode, QAM und RS wie empfohlen ein; Messwert verfällt mit Sendeleistung oder Band | S/N der eigenen Sendung (`FileModem::finishMeasuring`, `adviseFor`) | TX | FileModemPanel.qml; `file_modem.cpp` | ab dem nächsten Bild |
| Buttons `hamdrmAdd` / `hamdrmRemove`, Haken `hamdrmSendCheck`, Bereich HamDRM | „Add …“, „Remove“ | `addSendFiles` / `removeSendFile` / `setSendChecked` | Liste der Bilder und Dateien (txt, adi, csv, gpx, pdf) mit Vorschaubild, höchstens 100 | – | – | FileModemPanel.qml; `file_modem.cpp` | sofort |
| Button `hamdrmSend`, Bereich HamDRM | „Send · 0:46 min“ / „Stop“ | `hamdrm.send` / `stopSending` → `Transmit::playTone` / `stopTone` | angehakte Einträge senden mit PTT, eine PTT je Eintrag | fertiger Ton (16 kHz) ersetzt den Dateneingang; nur USB-D/LSB-D, ohne Roger-Peep | TX | FileModemPanel.qml; `file_modem.cpp`; `transmit.cpp`:999-1039 | sofort |
| Button `hamdrmRequest`, Bereich HamDRM | „REQ Missing“ | `hamdrm.requestMissing` | Anforderung der fehlenden Segmente, sendet kurz; danach die anderen Bilder mit Lücken nacheinander, jedes einmal; „Stop“ → `cancelAutoRequest` | wie „Send“, im Format des Bildes | TX | FileModemPanel.qml; `file_modem.cpp` | sofort |
| CtlCheck `hamdrmMonitor`, Bereich HamDRM | „Eigene Sendung mitlesen“ | `hamdrm.monitor` | an/aus, ab Werk aus | zweiter Empfänger für das eigene Signal, nur QO-100, nur mit Receive, nicht bei Anforderungen; speichert nichts | RX | FileModemPanel.qml; `file_modem.cpp` | ab der nächsten Sendung |
| CtlCheck `hamdrmAutoRequest`, Bereich HamDRM | „REQ Auto“ | `hamdrm.autoRequest` (nicht gemerkt) | an/aus, nach jedem Start aus | wie „REQ Missing“ nach 5–8 s, ein Bild nach dem anderen, höchstens zweimal je Bild, nur auf der Frequenz des Bildes; „Stop“ → `cancelAutoRequest` | TX | FileModemPanel.qml; `file_modem.cpp` updateAutoRequest | sofort |
| CtlCheck `hamdrmAutoResend`, Bereich HamDRM | „REQ Ack Auto“ | `hamdrm.autoResend` (nicht gemerkt) | an/aus, nach jedem Start und beim Schließen des Bereichs aus | wie „Resend“ nach 10 s Ruhe, höchstens dreimal je Bild, nur auf der Frequenz des Bildes und mit Receive; „Stop“ → `cancelAutoResend` | TX | FileModemPanel.qml; `file_modem.cpp` updateAutoResend | sofort |
| CtlChoice `hamdrmRepeat`, Bereich HamDRM | „Repeat“: Aus, 1–60 min, ab Werk Aus | `hamdrm.repeat` / `repeatMinutes` | Runde wiederholen, Pause dazwischen; Aus: gesendete Einträge verlieren ihren Haken | `FileModem::played`, wartet auf ein Bild im Empfang | TX | FileModemPanel.qml; `file_modem.cpp` nextRound, untickSent | ab der nächsten Runde |
| Button `hamdrmResend`, Bereich HamDRM, nur bei einer Anforderung sichtbar | „Resend“ | `hamdrm.resend` | nur die angeforderten Segmente, letzte 8 Bilder | wie „Send“ | TX | FileModemPanel.qml; `file_modem.cpp` | sofort |
| Feld `hamdrmMessageText`, Button `hamdrmMessageSend`, Bereich HamDRM | „Send“ | `hamdrm.sendMessage` | kurze Nachricht, höchstens 200 Zeichen, geht als `.txt` in Windows-1252 oder UTF-8 | wie „Send“, einmal; Eingabetaste nur bei freier Frequenz (`sendMessageIfFree`) | TX | FileModemMessages.qml; `file_modem.cpp` | sofort |
| CtlChoice `altStage`, Bereich ALT-Modem | „Mode“ | `altModem.setTxFormat` | BPSK 1/2, QPSK 1/2, QPSK 3/4, 8PSK 2/3, 16APSK 2/3, 16APSK 3/4 | `dsp::datalink::transmission`; Nachsendungen eine Stufe sicherer | TX | AltModemPanel.qml; `alt_modem.cpp` | ab dem nächsten Bild |
| CtlChoice `altReserve`, Bereich ALT-Modem | „Reserve“ | `altModem.setTxFormat` | off, 10 %, 20 %, ab Werk 10 % | Reserveblöcke am Ende, `dsp::datalink::transmission`; nicht bei Nachrichten, Anforderungen und Nachsendungen | TX | AltModemPanel.qml; `alt_modem.cpp` | ab dem nächsten Bild |
| Alle übrigen Elemente `alt…`, Bereich ALT-Modem | wie HamDRM | `altModem.…` statt `hamdrm.…` | wie die Zeilen `hamdrm…`, ohne „QAM“, „Width“ und „RS“ | `dsp::datalink` statt `dsp::hamdrm` | RX/TX | FileModemPanel.qml; `file_modem.cpp`, `alt_modem.cpp` | wie HamDRM |
| Button, Bereich Audio | „+20 dB“ | `micBoost` | Boost ×10 (nicht bei Datei) | Mikrofonweg vor EQ | TX | AP:128-134; T:266, 800 | sofort |
| Button, Bereich Audio | „EQ“ | EQ an/aus | Equalizer | `MicEqualizer` | TX | AP:144-150; T:272-420 | sofort |
| ComboBox + Save/Delete, Bereich Audio | Preset | `eq_preset` | EQ-Satz | `MicEqualizer` | TX | AP:157-170, 415-434 | sofort |
| Button, Bereich Audio, rechts neben Preset | „Monitor“ | `micMonitor` (nicht gemerkt) | Mikrofon nach Mic NR, EQ, Gain zum Lautsprecher | `Interpolator` 16→48 kHz → `AudioOut::pushMicMonitor`, gemischt hinter dem Anti-VOX-Abgriff | lokal | AP:175-184; `audio_out.cpp` mixMicMonitor | sofort, 40 ms Vorrat |
| Regler „Low“ und 11 Bänder, Bereich Audio | „Low“, Bandfrequenzen | `setEqLowCut` / `setEqGain` → `rebuildEq` | Low Cut, Bandverstärkung | `MicEqualizer` (11 Biquads) | TX | AP:283-320; T:405 | sofort, neue Kette unter `eqMutex_` |
| CtlSlider `micGain`, Seitenleiste | „MIC“ | `transmit.micGainDb` | −20 … +30 dB | Mic-Gain vor VOX | TX | M:1606-1615; T:422, 801, 816 | sofort |
| CtlSlider, Bereich Audio | „Verstärkung“ | dto. | dto. | dto. | TX | AP:279 | sofort |
| Button `micMuteButton`, Seitenleiste | „Mic Mute“ | `tx.micMuted` | Stille vor VOX und Pegel | Mikrofonweg | TX | M:1643-1657; T:261, 813-816 | sofort |
| Button `voxButton`, Seitenleiste | „VOX“ | `tx.vox` | VOX an/aus | `dsp::Vox` → `applyPtt` | TX | M:1660-1675; T:428-449, 838-847 | sofort |
| Button, Bereich Audio | „VOX“ | dto. | dto. | dto. | TX | AP:177-185 | sofort |
| Regler „Schwelle“, „Delay“, „Anti-VOX“, Bereich Audio | dto. | `setVoxThresholdDbfs` / `setVoxDelayS` / `setAntiVoxLevel` | VOX-Parameter | `Vox`, Anti-VOX gegen Lautsprecherabgriff | TX | AP:275-396; T:207-229, 434 | sofort |
| Buttons Sine, Two-tone, Pulsed tone, Noise, Speech noise (drei Spalten), Bereich Tune | dto. | `tx.toggleTuneSignal` → `tx_tune` | Tune-Signal, sendet | ersetzt das Audio im TX-Thread (höchstens 90 s) | TX | TunePanel.qml:44-66; T:551; PT:21, 894-911, 1032 | sofort, Kette wird geleert |
| Button `txCalibrateButton`, Bereich Tune, vierte Spalte | „QTOC“ | `radio.startTxCalibration` / `abortTxCalibration` → `tx_calibrate_start` / `tx_calibrate_abort` | TX-Abgleich starten oder abbrechen, sendet gut 4 s | PSK-Messrahmen über den Tune-Weg, Echo-Suche im Mitschnitt (`dsp/pskcal`, `txcal/session`) | TX | TunePanel.qml; RS:TX offset calibration; PR:pluto_rig_txcal.cpp | sofort; PTT, Tune und Frequenz gesperrt, solange er läuft |
| Button `txCalibrateApplyButton`, Bereich Tune, vierte Spalte | „Apply offset“ | `radio.applyTxCalibration` → `set_tx_offset`, dann `tx_calibrate_start` (Kontrolle) | vorgeschlagenen TX-Offset übernehmen, Kontrolllauf | TX-NCO | TX | TunePanel.qml; RS:TX offset calibration | sofort, Kontrolllauf gleich danach |
| CtlCheck, Bereich Transmit | „Kompressor“ | `setTx` → `txAudioApply` | Kompressor an/aus | `TxAudioChain` (nur USB/LSB) | TX | RC:320-421; PT:749-750, 830-836 | sofort |
| CtlSlider, Bereich Transmit | „Kompression“ | dto. | Kompression | `TxAudioChain` | TX | RC:320-421; PT:869 | sofort |
| CtlSlider, Bereich Transmit | „Clipping“ | dto. | Clipper | `TxAudioChain` | TX | RC:320-421; PT:860 | sofort |
| CtlSlider, Bereich Transmit | „Präsenz“ | dto. | Präsenzanhebung | `TxAudioChain` | TX | RC:320-421; PT:838 | sofort |
| CtlChoice `highpassChoice`, Bereich Transmit | „Hochpass“ | dto. | Hochpass | `TxAudioChain` | TX | RC:320-421; PT:847 | sofort |
| CtlChoice `tbwChoice`, Bereich Transmit | „TBW“ | dto. | TX-Bandbreite | Bandpass in `TxAudioChain` / Seitenbandfilter | TX | RC:320-421; PT:878; `txchain.cpp:146-154` | sofort; Seitenbandfilter nur neu, wenn die Unterkante sinkt |
| CtlCheck, Bereich Transmit | „Clip auf Hüllkurve“ | `setTx` | `EnvelopeClipper` | Modulator | TX | RC:320-421; PT:830 | sofort |
| `modeChoice` / FreeDV-Tasten (siehe A) | – | `set_rig_mode` → `txAudioApply`, `txFollow` | Modulator je Mode | `SsbModulator`, AM/FM, `CwKeyer`, RADE | TX | P:1055-1057 | sofort |
| Button `splitButton`, Bereich VFO | „Split“ | `setVfo("split")` → `txFollow` | TX-Frequenz aus VFO B | TX-NCO, ggf. TX-LO | TX/QO-100 | VB:164-173; PB:102-104; PT:123 | sofort; LO-Seitenwechsel startet den TX-Stream neu, nur ungetastet (PT:198-224) |
| Button `xitBox`, Slider `xitSlider` + StepWheel, Bereich VFO | „XIT“, Tooltip „XIT-Ablage“ | `setVfo("xit"/"xit_offset")` → `txFollow` | XIT-Ablage | TX-NCO | TX | VB:197-264; PB:106-107, 118-119 | sofort |
| CheckBox + TextField, Einstellungen | „TX-Offset“ | `setTxOffsetOn` / `setOffset` → `set_tx_offset` (ohne Verbindung `applyStation`) | `tx_offset_hz` | Sendefrequenz | TX/QO-100 | SD:478-500; RS:169-194, 201; PT:133-143, 161-163 | sofort auf dem Sende-NCO (seit 05.12.2026), sonst beim nächsten Öffnen |
| CtlSlider `rfPowerSlider`, Bereich Transmit | „Leistung“ | `setTx("rf_power")` → `guard_->refreshPower` | Leistung in % → dBm | AD9361-TX-Dämpfung (`hardwaregain`) | TX | RC:320-421; PT:809-822, 960-974; `safety.cpp:332-337` | sofort, auch während des Sendens |
| CtlSlider, Bereich Tune | „Tune-PWR“ | `setTx("tx_tune_power")` | Tune-Leistung | dto. | TX | TunePanel.qml:28-43; PT:809 | sofort |
| TextField, Einstellungen „Radio“ | „Höchstleistung“ (dBm) | `setPowerMaxDbm` → `applyPowerMax` | `tx_power_dbm(_limit)` −35 … 0, leer = 0 | obere Grenze der TX-Leistung | TX | SD:519-533; R:1150-1155, 1362-1374 | NV (Anzeige SD:539) |
| SpinBox, Einstellungen „Radio“ | „Maximale Sendezeit“ (min) | `setPttMaxMinutes` → `applyPttMax` | StyXmtr.ini `ptt/max_minutes` 0 … 15, ab Werk 5 | Fußschalter, MIDI, Konsole: gehalten wie rastend höchstens so lange; 0 = nur Sendewächter | TX | SD:1022-1027; `app/radio_station.cpp` (Maximale Sendezeit) | sofort |
| TextField, Einstellungen „Radio“ | „Sendepuffer“ (ms) | `setTxBufferMs` → `applyTxBuffer` | `tx_buffer_ms` 60-500 | Kernelpuffer TX, Feed-Vorlauf | TX | SD:555-568; R:1161-1165, 1209-1223; PT:110-117 | NV |
| Button `rxTxButton`, Seitenleiste | „PTT“ | `tx.setPtt(!ptt)` → `applyPtt` → `set_ptt` | PTT; rot und „On Air“ folgen `tx.onAir`: auch wenn QTOC, ein Testsignal oder eine andere Sitzung tastet. | `pttLoop` → `TxGuard::keyOn/keyOff` | TX | M:1703-1730; T:494-530; PT:389-415, 419 | sofort, Vorlauf `ptt_lead_s` 0,05 s |
| ^-Taste (links neben der 1), Tastatur | – | `PttKeyFilter` → `tx->setPtt(!ptt)` | PTT umschalten | dto. | TX | `main.cpp:262-271`; `ptt_key.cpp:155-205` | sofort |
| CheckBox, ComboBox, „Suchen“, Einstellungen „IO-Steuerung“ | „PTT über Fußschalter“, „Schnittstelle“ | `footSwitch.port` | Port | `FootSwitch` → `RigPort::setPtt` | TX | SD:843-870; `app/foot_switch.cpp:61-79` | sofort |
| ComboBox, Einstellungen „IO-Steuerung“ | „Leitung“, „Verhalten“ | `setLine` / `setMode` | CTS/DSR/DCD, hold/toggle | dto. (höchstens die maximale Sendezeit) | TX | SD:873-892; `app/foot_switch.cpp:81-105, 228` | sofort (Leitung nach dem Loslassen) |
| CheckBox, Einstellungen „IO-Steuerung“ | „Umkehren (Schalter mit Öffner)“ | `setInverted` | Logik | dto. | TX | SD:896-901; `app/foot_switch.cpp:107-115` | sofort |
| CheckBox, ComboBox, SpinBox, Tabelle in den Einstellungen „IO-Steuerung“ | je Modul (CH340, TINY45) „Aktiv“ und „Anzahl“ (1, 2, 4, 8), je Relais „Ereignis“ (PTT, CONNECT, GPO 1 bis GPO 8) und „Verzögerung (ms)“; „Suchen“, „Hinzufügen“ | `setPttRelayEnabled` / `setPttRelayCount` / `setPttRelayEvent` / `setPttRelayDelay` / `refreshPttRelays` / `addPttRelay` → `applyPttRelay` | `ptt_output=usbrelay`, `ptt_relays` | PTT: `RelaySwitch::key` in `TxGuard::keyOn`, alle Module gemeinsam; CONNECT: `RelaySwitch::setConnected` in `PlutoRig::open`/`close`; GPO: `RelayHub::setGpo` | PTT: TX lokal; CONNECT: lokal | `RelayTable.qml`; `relay_switch.cpp` | NV, nur lokal |
| Button je Modul, Einstellungen „IO-Steuerung“ | „Prüfen“ | `pttRelayCheck(key)` | Relais des Moduls 500 ms schalten, auch ohne „Aktiv“; nur Relais, die nicht in Betrieb sind | `RelaySwitch::test`, verbunden über das Rig (`ptt_switch_test`) | – | `relay_switch.cpp` | sofort |
| Buttons der Gruppe „GPO“ (linke, rechte Spalte, User-Btn) | „GPO 1“ bis „GPO 8“ oder eigener Name | `setGpo(number, on)` | alle Relais mit diesem GPO, an nach der Verzögerung, aus sofort | `RelayHub` → `RelaySwitch::setGpo` | lokal, auch ohne Pluto | `GpoButtons.qml`; `relay_hub.cpp` | sofort, beim Start aus |
| TextField, Einstellungen „User-Btn“ | „Tasten der Gruppe GPO“ 1 bis 8 | `setGpoName(number, name)` | Bezeichnung der Taste, leer = GPO n | `gpo/name1` bis `gpo/name8` | – | `SettingsDialog.qml` | NV |
| Button `rogerButton`, Seitenleiste | „Roger beep“ | `tx.setTx("roger_peep")` | Art des Peeps | Ton nach PTT-Ende (`rogerBegin`, nur USB/LSB) | TX | M:1676-1699; T:566; PT:399, 647-695, 919-923 | ab dem nächsten PTT-Ende |
| Button, Regler „Peep-Pegel“, Bereich Audio | „Roger beep“, „Peep-Pegel“ | dto., `setTx("roger_level")` | Art, Pegel in dB | dto. | TX | AP:208-218, 388-390; PT:919-930 | ab dem nächsten PTT-Ende |

## D. I/Q-Aufnahme und -Wiedergabe

| Bedienelement (Widget/Name, UI-Variante) | Beschriftung im UI | Signal/Slot oder Setter | Parameter | Wirkt in Stufe | Pfad | Datei:Zeile | Wirkung |
|---|---|---|---|---|---|---|---|
| Button, Bereich Recording | „● IQ Record“ | `iq_record_start` | I/Q-Aufnahme | Abgriff in `process` vor der Kette, Gerätrate | RX | RecordingPanel.qml:81; P:515-564, 732 | sofort |
| ComboBox, Einstellungen „Ton“ | „I/Q (IQ Record)“ Bit, Teilung | `iqRecorder.bits` / `splitMb` | 16/32 bit, 0/1024/2048 MB | I/Q-Aufnahme | RX | SD:337-356; `iq_recorder.cpp:62-75`; P:1702-1706 | ab der nächsten Aufnahme |
| Button, Bereich Recording | „▶ IQ Play“ | `iq_play_start` / `iqPlayStop` | Quelle Datei statt Pluto | ersetzt `readRx` in `process` | RX | RecordingPanel.qml:91; P:786, 855-887 | sofort |

## E. Externe Steuerwege

Alle Wege außer dem Netzdienst laufen über den Adapter `RigctldPort` (R:172ff., erzeugt R:856-863) und landen in denselben Settern wie das Hauptfenster.

| Bedienelement (Widget/Name, UI-Variante) | Beschriftung / Kommando | Signal/Slot oder Setter | Parameter | Wirkt in Stufe | Pfad | Datei:Zeile | Wirkung |
|---|---|---|---|---|---|---|---|
| CheckBox, Einstellungen „Schnittstellen“ | „rigctld-Ausgang auf Port %1“ | `setRigctld` → `rigctld::Server::start/stop` | TCP 4532 | – | extern | SD:944-948; R:871-875, 1040-1050 | sofort |
| rigctld `F` / `f` | – | `RigctldPort::setFrequency` → `Radio::setFrequency` | Frequenz | RX-NCO/LO, TX folgt | extern | `rigctld.cpp:568-581` | sofort |
| rigctld `M` / `m` | – | `rigModeFor` → `Radio::setMode` | Mode (PKTUSB → USB-D) | Demod/Modulator | extern | `rigctld.cpp:311-325, 345, 582-598` | sofort |
| rigctld `T` / `t`, `\set_ptt_lease`, `\ptt_alive` | – | `setPtt` → `Transmit::setPtt` | PTT mit Lease 200-10 000 ms | PTT | extern | `rigctld.cpp:599-637, 902-908`; R:225-231 | sofort |
| rigctld `S`, `V` | – | `setControl vfo/split`, `act vfo_a/vfo_b` | Split, VFO | TX-NCO, VFO | extern | `rigctld.cpp:639-678` | sofort |
| rigctld `J`, `Z` | – | `vfo/rit_offset`, `vfo/xit_offset` (±2500) | RIT/XIT | RX-/TX-NCO | extern | `rigctld.cpp:686-699` | sofort |
| rigctld `N` | – | `radio/step` | Schrittweite | UI | extern | `rigctld.cpp:701-715` | sofort |
| rigctld `L`/`U` (Tabelle) | AF, RF, SQL, NR, AGC, FILTER, FILTER_WIDTH, NR_MODE, SQUELCH_MODE, FM_DEVIATION, RX_MUTE_DEPTH; Schalter NR, ANF, SQL, MUTE, RIT, XIT, AUTO_RIT, AUTO_VFO | `setControl("rx"/…)` → `setRx` | wie Abschnitt A | Empfangskette | extern | `rigctld.cpp:358-495`; R:324-456 | sofort |
| rigctld `L`/`U` (Tabelle) | RFPOWER, COMP, CLIP, TBW, PRESENCE, HIGHPASS, ROGER_PEEP, ROGER_LEVEL, CW_ID_LEVEL, TUNE_SIGNAL, TUNE_POWER; Schalter COMP, CLIP_ENV, RX_MUTE, TX_TUNE, ROGER, CW_ID | `setControl("tx")` → `Transmit::setTx` → `PlutoRig::setTx` | wie Abschnitt C | Sendekette | extern | `rigctld.cpp:403-490`; PT:808-930 | sofort |
| rigctld `L`/`U` (Tabelle) | MICGAIN, VOXDELAY, ANTIVOX, VOX_THRESHOLD, EQ_LOWCUT, EQ_1…11, KEYER_PAUSE; Schalter VOX, MIC_BOOST, MIC_MUTE, EQ, KEYER_REPEAT | `setControl("mic"/"vox"/"eq")` → `Transmit` | wie Abschnitt C | Mikrofonweg | extern | `rigctld.cpp:403-490` | sofort |
| rigctld `L` (Tabelle) | SCOPE_MODE, SPAN, EDGE, REF, RANGE, RESOLUTION, SPEED, WINDOW, PEAKS | `setControl("scope")` → `setScope` | wie Abschnitt B | Spektrum (Speed nur UI) | extern | `rigctld.cpp:403-490` | sofort |
| rigctld `L` | POWER_MAX | `radio/power_max_dbm` → `setPowerMaxDbm` | Höchstleistung | TX-Grenze | extern | `rigctld.cpp:403-490`; R:385-388 | **NV** |
| rigctld `E`, `G`, `\send_voice_mem`, `\rec_voice_mem`, `\load_eq_preset` … | – | `act(...)` | Speicher, Band, Tune, Voice-Keyer, EQ-Preset, AF-Set | je nach Aktion | extern | `rigctld.cpp:252-304, 717-760`; R:458-642 | sofort |
| MIDI-Eingang/-Ausgang, Einstellungen „MIDI“ | „Eingang“, „Ausgang“ | `Midi::setInput/setOutput` | Gerät | – | extern | SD:1010-1039; `midi.cpp:320-350` | sofort |
| MIDI-Belegung (Vorlage, Lernen), Einstellungen „MIDI“ | „Vorlage“, „Übernehmen“, „Lernen“ | `applyTemplate`, `Engine.learn` | `midi/bindings` | – | extern | SD:1071-1190 | sofort |
| MIDI-Funktionen | `vfo_dyn`, `vfo`, `stepsize`, `step:*`, `mode:*`, `vfo:A/B`, `switch:SPLIT`, `op:*`, `level:*`, `switch:*`, `voice:*`, `memory:n`, `mr:n`, `mr_audio:n`, `mr_recall:n` | `Engine::fire` / `button` → `RigctldPort` | wie rigctld-Tabelle | wie A-C | extern | `midi_map.cpp:117-167, 766-957` | sofort; `level:POWER_MAX` → NV |
| MIDI `ptt_hold` / `ptt_toggle` | – | `Engine::setPtt` → `RigPort::setPtt` | PTT (höchstens die maximale Sendezeit) | PTT | extern | `midi_map.cpp:550, 677-690, 794-810` | sofort |
| CheckBox, Einstellungen „Konsole“ | „MX Creative Console direkt ansprechen …“ | `Console::setEnabled` | HID++ an/aus | – | extern | SD:1263-1267; `console.cpp:386-400` | sofort |
| MX-Konsole: Tasten und Drehrad | belegte Funktion | dieselbe `midi::Engine` (`console.cpp:342`), Blättertasten `console.cpp:420-425` | wie MIDI | wie MIDI | extern | `console.cpp:650-672`; `console_protocol.cpp:157-266` | sofort |
| CheckBox, Einstellungen „Schnittstellen“ | „Rig für LogRunner freigeben“ | `setShare` → `startShare` (`service::Server` am RigHub) | Port 52100, Token | Netzdienst | extern | SD:954-958; R:923-1000 | sofort; ohne Hub einmal close/open |
| Netzdienst: `call` | `set_frequency`, `set_rig_mode`, `set_rx`, `set_tx`, `set_vfo`, `set_scope`, `set_ptt`, `iq_*`, `auto_*`, `pin_beacon` … | `Session` → `Rig::call` unverändert | wie A-D | wie A-D | extern | `service/session.cpp:213-280`; P:1606-1851 | sofort |
| TCI `VFO`, `RX_CHANNEL_ENABLE`, `SPLIT_ENABLE`, `MODULATION`, `DRIVE`, `TUNE`, `TUNE_DRIVE`, `RIT_*`, `XIT_*`, `TRX`, `RX_FILTER_BAND`, `VOLUME`, `MUTE`, `RX_VOLUME`, `RX_MUTE`, `RX_NR_ENABLE`, `RX_ANF_ENABLE`, `SQL_*`, `AGC_MODE`, `AGC_GAIN`, `RX_SENSORS*`, `TX_SENSORS*`, `AUDIO_*`, `IQ_*` | „TCI-Server“, „Port“, „RX-Pegel“, „TX-Pegel“ | `setTci` → `tci::Server`, Pegel über `setLevelsDb`; Befehle über `RigctldPort`, Ton über `Transmit::streamAudio`, I/Q über `iq_stream_*` | WebSocket 50001 | Frequenz, Mode, Leistung, PTT, Tune, Empfangskette, Messwerte, Ton, I/Q | extern | `tci_server.cpp` | sofort |
| TCI je Memory-Receiver: `VFO`, `MODULATION`, `RX_FILTER_BAND`, `RX_NR_ENABLE`, `SQL_*`, `RX_SENSORS*`, `AUDIO_*` | Darstellung > Memory-Receiver: „TCI-Server“, „MR1“ …, „Port“ | `setMemoryRxTci` → `tci::Server` ohne Sender; Befehle über `MemoryRxPort` in die Liste von `MemoryRxColumn.qml`, Ton über `AuxCables` | WebSocket 50011 bis 50018 | Frequenz, Mode, Filter, NR, Squelch, S-Meter und Ton dieses Empfängers, kein Senden | extern | `memory_rx_port.cpp` | sofort |

---

## Lücken und Auffälligkeiten

### Bedienelemente ohne Wirkung oder nicht angebunden

1. **Acht Konverterfelder** im Reiter Radio (2 m bis 13 cm) sind `enabled: false` und haben keinen Handler (SD:419-437, Tooltip SD:426 „kommt später“).
2. **„Speed“ im Bereich Waterfall** ändert nur die Zeilenrate der Oberfläche. Das Rig bleibt auf „mid“ (R:2036-2049, 2070). rigctld `L SPEED` und MIDI `level:SPEED` haben damit ebenfalls nur Anzeigewirkung.
3. Der Marker „FreeDV“ ist seit 23.12.2026 eine Zeile der Tabelle Frequenzlabels und dort abwählbar (vorher stand er immer da, solange es den Bereich FreeDV gab). Ohne RADE stimmt er nur ab. Seit 03.12. springt `setMode` immer auf die Anruffrequenz (R:1908-1913).
4. **Reiter Band, Mode und Ton in RigControls** (RC:190-227, 457-482, 631-654) sind nicht mehr erreichbar, weil `showTabs: false` (M:470, 1277) und kein Knopf sie öffnet (Kommentar M:348-349). Ihre Elemente (z. B. Lautstärke RC:197, Squelch RC:205, `rigAfMute`) sind toter Code im Hauptfenster.
5. **Section-Kopfknopf** (`Section.qml:64-72`) ist überall mit `showHeader: false` versteckt.
6. **„HF-Verstärkung“** wirkt nur bei HW AGC Off. Bei Slow/Fast wird der Wert gemerkt, aber nicht an die Hardware geschickt (P:1259-1261). Die Oberfläche zeigt das nicht an.
7. **Auto notch** außerhalb von USB/LSB: Der Wert wird gesetzt, der Notch bleibt aus (`rx_chain.cpp:191`).
8. **USB-Relais** wirkt im Netzbetrieb nicht (R:1719 nur lokal, R:1268).
9. **In Datenarten** werden Filter, NR, Squelch, Notch, AGC und AF-Gain zwar gesetzt, aber nicht gemerkt (R:1963-1969).
10. **Transcription** ist nur über das Panel erreichbar. rigctld, MIDI und die MX-Konsole kennen keine Funktion dafür (kein `SHOW_TRANSCRIPTION`).
11. **CW Decoder** hat keine eigene Funktion für rigctld, MIDI und die MX-Konsole (kein `SHOW_CW`). „Bereiche durchschalten“ (`NEXT_SECTION`) erreicht das Panel, die Taste darin nicht.

### Parameter im DSP ohne zugehöriges Bedienelement

| Parameter | Wo | Bemerkung |
|---|---|---|
| DSP-AGC-Modus `agc_mode` | `rx_chain.cpp:117-129`, `config_defaults.json:17` | Zeiten und Art nur aus der Konfiguration und der Betriebsart. Ein und aus schaltet „DSP AGC“, die **Hardware**-AGC des AD9361 heißt „HW AGC“. |
| RF-Bandbreite des AD9361 | `pluto_rig.cpp:265` (Rate·0,9, höchstens 20 MHz) | fest aus der Rate, nur beim Stream-Start |
| TX-Drive `tx_drive_dbfs`, ALC an/aus, Limiter | `txchain.cpp:84-99` | nur Konfiguration, beim Bau der Kette |
| Bake an/aus | `pluto_rig.cpp:283, 345` | Tracker und Bakenthread laufen bei jedem Öffnen; nur auf direkten Bändern ruhen sie |
| `ptt_lead_s`, `ptt_tail_s`, `watchdog_s`, `heartbeat_timeout_s` | `safety.cpp:340, 383ff.`; `config_defaults.json:72-73` | nur Konfiguration |
| FFT-Größe/Bildrate der Detailansicht | `detail.cpp:14-16` | fest |
| `cw_pitch_hz` | `rx_chain.cpp:211-215` | (unsicher) im QML kein Element gefunden; nur nach Konfiguration geprüft |
| Low Cut im Empfang | – | Es gibt keine eigene RX-Stufe. Im RX wirkt nur die Unterkante des Kanalfilters (`channel.cpp:21, 52-55`). Der „Low“-Regler gehört zum TX-EQ (AP:283-295). |

### Mehrere Bedienelemente für denselben Parameter (Konfliktgefahr)

| Parameter | Quellen | Was gilt |
|---|---|---|
| **VFO-Frequenz** | Spektrumklick (M:801), Mausrad Wasserfall (M:808), Ziffer-Klick/-Rad, Pfeiltasten (M:1092), Frequenzfeld (VB:103), Band-Combo, Spot-/Speicher-Labels, FreeDV-Marke, Memory, Detail-Klick/-Rad, Auto-VFO, Mode-Wechsel nach RADE (R:1924), rigctld `F`, MIDI `vfo`/`vfo_dyn`, MX-Konsole, Netzdienst `set_frequency` | Der letzte Aufruf gewinnt. Es gibt keine Sperre zwischen den Quellen. Die VFO-Sperre blockiert nur `setFrequency`, nicht die VFO-Tasten (P:956-958, PB:185-186). **Auffällig:** Mausrad rastet aufs Schrittraster (R:1896-1905), Pfeiltasten nicht (M:390-393). |
| **PTT** | PTT-Knopf, ^-Taste, VOX, Voice-Keyer, Recording Play, HamDRM, Fußschalter, rigctld `T`, MIDI/MX, Netzdienst | Kein ODER und kein Zähler: Der letzte Befehl gilt (T:516-519). Lässt der Fußschalter los, fällt auch eine MIDI-PTT. Eigenes Tasten bricht Keyer und Recording ab (T:495-501). Im Hub gilt ein Besitzer (`rig/hub.cpp:18-25, 53-75`). Tune-Signale laufen getrennt über `tx_tune`. |
| **Höchstleistung** | Einstellungen (SD:528), rigctld `L POWER_MAX`, MIDI `level:POWER_MAX` | Alle schreiben `tx/power_max_dbm`, und jede Änderung löst NV aus. Ein MIDI-Regler darauf verbindet nach jeder Pause über 400 ms neu (R:851-853, 1376-1380). |
| **FM-Hub** | Einstellungen (SD:612), rigctld/MIDI `FM_DEVIATION` | beide über `setRx`, letzter Wert gilt, wirkt auf RX und TX zugleich |
| **RX-Verstärkung** | „Messung übernehmen“ (setzt `rx_gain_db` + manual), „HF-Verstärkung“ und „HW AGC“ (Hauptfenster), rigctld `L RF`/`AGC` | `restoreRig` spielt nach dem Öffnen `rx_settings/rf_gain` und `agc` wieder ein (R:2008-2019). Die Handeinstellung gewinnt über den Kalibrierwert, `noise_floor_gain_db` bleibt aber kalibriert. Der Rauschbezug für S/N folgt der Verstärkung (`RxChain::applyNoiseFloor`) und dem Rauschverlauf des Transponders an der eingestellten Frequenz (`noise_floor_profile`). |
| **Filter, NR, AGC** | Seitenleiste und Bereich Receive, Memory-Abruf, rigctld/MIDI | gleicher Setter, letzter gilt; die Anzeigen folgen über `rx_settings` |
| **Mic-Gain, VOX, Roger** | Seitenleiste und Bereich Audio, rigctld/MIDI | gleiche Property in `Transmit` |
| **AF-Gain** | AF-Regler, AF-Set-Wechsel (R:1502), rigctld `L AF`, MIDI | letzter gilt; ein Set-Wechsel lädt den gemerkten Wert des Sets |
| **Mode** | Mode-Combo, FreeDV-Tasten, FreeDV-Marke, Memory, rigctld `M`, MIDI `mode:*` | letzter gilt. Das Ausblenden im Dialog (SD:203-208) betrifft nur das Menü, rigctld und MIDI erreichen ausgeblendete Modi weiter (Hinweis SD:194) |
| **Sendeleistung** | „Leistung“ und „Tune-PWR“ | zwei getrennte Werte, beide enden in der TX-Dämpfung; welcher gilt, entscheidet der Tune-Zustand (PT:960-974) |

### Unsicher oder zu prüfen

- **(unsicher) LO-Planung bei 768 kS/s:** Bei „inside“ wählt `planRxLo` die Lücke mit der größten Summe s+t, also die am höchsten liegende, nicht zwingend die breiteste (`qo100.cpp:213-220`). Der Kommentar verweist auf Pythons `max()`. Das Python-Original haben wir nicht gefunden.
- **(unsicher) MM-Bake bei 768 kS/s:** Ob sie im „inside“-Fenster liegt, haben wir nicht nachgerechnet. Der Code pausiert sie außerhalb von Rate/2 − 10 kHz (`mmbeacon.cpp:485-489`).
- **(unsicher) TX-LO-Plan gegen Stream-Rate:** `txLoCheck` plant mit `tx_sample_rate_hz` (PT:181, 187), der Stream läuft mit der ausgehandelten RX-Rate `rateHz_` (PT:94, 113). Heute setzt `applySampleRate` beide gleich (R:1174-1178). Weichen ausgehandelte und gewünschte Rate ab, passen LO-Plan und NCO-Grenze nicht mehr zusammen.
- **(unsicher, nur gerechnet) Sprachende abgeschnitten:** Mit 120 ms Puffer und Block 16 384 stecken bei 1,344 MS/s etwa 85 ms im Pluto (`kernelBuffersFor`). `ptt_tail_s` ist 50 ms, bevor die Leistung fällt. RADE wartet die Puffer ab (`pluto_rig_rade.cpp:171-174`), der normale Weg nicht. Am Gerät nicht geprüft.
- **(unsicher) Freigabe mit Hub:** Hängt sich ein Client an einen Dienst mit Hub, ignoriert `Session::create` die mitgeschickte Konfiguration (`session.cpp:302-314`). LNB, Offsets, Leistung, Puffer und Rate des Clients wirken dann nicht.
- **(unsicher) Touch:** Ob `MouseArea`-Klicks auf einem Touchscreen ankommen, ist Qt-Standardverhalten und nicht im Code geprüft. Mausrad-Abstimmung (`StepWheel`) nimmt Touchscreens ausdrücklich nicht an (`StepWheel.qml:13`).
- **(unsicher) Dezimierstufen:** Die Zerlegung je Rate (768 k: 4·4; 1,344 M: 7·4; 2,304 M: 4·4·3; 3,072 M: 4·4·4) ist aus `resample.cpp:75-102` abgeleitet, nicht gemessen.
- **Nicht im Detail gelesen:** Interna von `OmlsaNr`, `AutoNotch`, `Agc`, `radeApply`, `pinBeacon`, `isolationFor` (Anti-VOX) und der Netzweg über `RemoteRig` (Sweeps und Audio, `remote_rig.cpp:135, 341`). Hier sind nur die Aufrufstellen belegt.
