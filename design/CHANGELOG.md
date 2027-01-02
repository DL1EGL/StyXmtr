# Änderungsprotokoll des Designs

Neueste Einträge oben. Je Eintrag: Datum, was, warum, Commit (wenn bekannt).

## 02.01.2027: Mode Follow Bandplan nach Darstellung verlegt

- **Was**: Der Haken „Mode Follow Bandplan“ steht jetzt in den Einstellungen auf der Seite Darstellung direkt unter „Betriebsarten im Menü Mode“ (HintRow mit CheckBox, DESIGN.md K16), nicht mehr unter Band und Mode in der Seitenleiste. Er gehört zu keinem Layout und ist nie gesperrt. Keine neuen Tokens oder Komponenten.
- **Warum**: Wunsch des Nutzers.

## 02.01.2027: Nachrichten mit eigenem Rufzeichen, Texte untereinander

- **Was**: In der Nachrichtenliste von ALT-Modem und HamDRM steht bei eigenen Nachrichten das eigene Rufzeichen statt `TX`. Zeit und Rufzeichen sind in allen Zeilen so breit wie im längsten Eintrag (DESIGN.md, Messages). Eigene Nachrichten bleiben ganz in `dim`. Keine neuen Tokens oder Komponenten.
- **Warum**: Wunsch des Nutzers, die Texte standen nicht untereinander.

## 02.01.2027: Mode Follow Bandplan, Modems schalten nicht mehr selbst um

- **Was**: Neuer Haken „Mode Follow Bandplan“ (CtlCheck) unter Band und Mode, ab Werk aus. Er stellt die Betriebsart passend zum Abschnitt des Bandplans ein (DESIGN.md K16). HamDRM und ALT-Modem ändern die Betriebsart nicht mehr, `Send` ist außerhalb von USB-D und LSB-D gesperrt und nennt den Grund. Der frühere Umschaltknopf neben `Send` kommt nicht zurück. Der Bandplan-Streifen liest dieselbe Tabelle (`core/bandplan.cpp` statt Choices.qml). Keine neuen Tokens oder Komponenten.
- **Warum**: Vorgabe des Nutzers: eine Regel für die Betriebsart statt einer Sonderlösung je Modem.

## 02.01.2027: HamDRM und ALT-Modem schalten selbst auf USB-D

- **Was**: Ist der Bereich offen und `Receive` an oder läuft eine Sendung, steht die Betriebsart auf USB-D, danach kommt die vorige zurück (DESIGN.md 4.8). Der Button `USB-D`/`LSB-D` neben `Send` entfällt, `Send` ist immer so breit wie die Liste. Drei Tooltips angepasst. Keine neuen Tokens oder Komponenten.
- **Warum**: Vorgabe des Nutzers. Dass `Receive` nur bei offenem Bereich zählt, ist ebenfalls seine Entscheidung, denn `Receive` ist ab Programmstart an.

## 02.01.2027: DSP AGC als Auswahl

- **Was**: Im Bereich Receive ist „DSP AGC“ jetzt ein CtlChoice mit „DSP AGC Auto“ und „DSP AGC Off“ wie „HW AGC“ darüber, statt eines Buttons, der umschaltet. Platz, Breite und Regler darunter bleiben. Keine neuen Tokens oder Komponenten.
- **Warum**: Vorgabe des Nutzers. Beide Regelungen werden so gleich bedient.

## 01.01.2027: REQ Missing und REQ Auto für ganze Serien

- **Was**: In ALT-Modem und HamDRM fragt `REQ Missing` mit einem Klick alle Bilder mit Lücken nacheinander ab, `REQ Auto` ebenso ohne Klick (DESIGN.md 4.8). Die Taste ist auch frei, wenn das angezeigte Bild vollständig ist. Rechts daneben steht „2 mit Lücken“, sobald es um mehr als das angezeigte Bild geht. Zwei Tooltips ergänzt. Keine neuen Tokens oder Komponenten.
- **Warum**: Vorgabe des Nutzers. Bisher ließ sich nur das zuletzt empfangene Bild anfordern, Lücken in früheren Bildern einer Serie blieben.

## 01.01.2027: DSP AGC abschaltbar, AGC heißt HW AGC

- **Was**: Im Bereich Receive stehen unter „HF-Verstärkung“ der Button „DSP AGC Auto/Off“ (DESIGN.md K3) und darunter der CtlSlider „DSP-Verstärkung“, -20 bis 60 dB. Bei Auto folgt der Regler der Regelung und ist gesperrt. Ein erster Entwurf in der Seitenleiste über der Rauschsperre wurde nach der Hörprobe dorthin verschoben. Die bisherige AGC heißt in Seitenleiste, Bereich Receive, Statusbereich, MIDI und Konsole „HW AGC“. Beim Web-SDR sind Button und Regler ausgeblendet. Keine neuen Tokens oder Komponenten.
- **Warum**: Vorgabe des Nutzers. Anwender wollen die Regelung hinter dem Filter selbst beeinflussen, und zwei Regelungen brauchen zwei Namen.

## 01.01.2027: Web-SDR nur in Bauten mit STYXMTR_WEBSDR

- **Was**: Das Modell „Web-SDR“ steht nur noch in Bauten mit der CMake-Option `STYXMTR_WEBSDR` in der Liste. Ein schon gespeichertes Web-SDR-Radio bleibt ohne die Option erhalten und zeigt sein Modell weiter an, verbindet aber nicht. Aus den Handbüchern ist der Abschnitt gestrichen. Kein neues Token.
- **Warum**: Vorgabe des Nutzers vom 01.01.2027: Der Web-SDR bleibt bis auf Weiteres auf den eigenen Rechnern, veröffentlichte Betas enthalten ihn nicht.

## 01.01.2027: Web-SDR als Radio

- **Was**: Neues Modell „Web-SDR“ in der Radio-Auswahl (DESIGN.md 4.11): Art fest „Empfänger“, Anschlussart fest „Internet“, unter der Adresse ein Feld „Kennwort“, kein Frequenzbereich. Auf der Seite Radio verschwindet alles, was nur am eigenen Gerät einzustellen ist. Neue Statuszeile im StyXmtr-Reporter für diesen Fall. Alles, was I/Q braucht (Memory-Receiver, IQ Record, Tune, QTOC, FreeDV, Bake), dazu Auto-VFO, Auto-RIT, AGC, Auto notch und die Temperaturen, ist am Web-SDR ausgeblendet statt grau, Belegungen und Werte bleiben gespeichert. Keine neuen Tokens oder Komponenten.
- **Warum**: Vorgabe des Nutzers (Stufe 5 des Konzepts Radio Selector, Ausblenden am 01.01.2027). Takt, Abtastrate und Konverter gehören dem Betreiber des Web-SDR, ein Feld dafür hätte keine Wirkung.

## 01.01.2027: StyXmtr-Reporter-Label über dem Wasserfall

- **Was**: Rufzeichen aus dem StyXmtr-Reporter im Spot-Streifen, aussehend wie Frequenzlabels (DESIGN.md K15, 5.6). Ab Werk aus. Stationen auf einer Frequenz teilen sich ein Label („DL1EGL +3“). Neu ist die Rangfolge: Die Reporter-Label füllen nur Lücken, alle anderen Marken bleiben stehen. Keine neuen Tokens.
- **Warum**: Vorgabe des Nutzers (Stufe R4 des Konzepts). In einer Runde hören viele dieselbe Frequenz, ohne Zusammenfassen wären die zwei Zeilen sofort voll.

## 01.01.2027: Fenster StyXmtr-Reporter

- **Was**: Neues Fenster mit der Liste, wer auf QO-100 wo hört (DESIGN.md 4.6), gebaut wie DX-Spots und Transkription. Neu daran sind Spaltenköpfe, die beim Klick sortieren, mit „▴“ oder „▾“ dahinter. Die eigene Station steht in `accent`. Geöffnet wird es mit „Liste anzeigen“ auf der Seite StyXmtr-Reporter. Keine neuen Tokens.
- **Warum**: Vorgabe des Nutzers (Stufe R3 des Konzepts). Die Liste läuft neben dem Hauptfenster mit, dafür sind eigene Fenster vorgesehen (DESIGN.md 4.3).

## 01.01.2027: Einstellungsseite StyXmtr-Reporter

- **Was**: Neue Seite 14 „StyXmtr-Reporter“ mit dem Haken „Empfangsfrequenz melden“ (ab Werk aus), einer Statuszeile und der Erklärung rechts. Beim ersten Einschalten fragt ein Popup wie K21 nach und nennt, was öffentlich wird. Keine neuen Tokens oder Komponenten.
- **Warum**: Vorgabe des Nutzers (Stufe R2 des Konzepts). Wer meldet, soll vorher wissen, dass Rufzeichen und Frequenz im Internet stehen.

## 01.01.2027: ALT-Modem mit Auswahl Reserve, breiterer Fangbereich

- **Was**: Vierte Auswahl `Reserve` unter „Senden mit“ (`off`, `10 %`, `20 %`, ab Werk 10 %), zwischen `Mode` und `Size`, gleiche Maße wie die anderen. Die Streifen der Hilfslinien in der Feinansicht sind beim ALT-Modem ±320 Hz breit statt ±70 Hz. Keine neuen Tokens oder Komponenten.
- **Warum**: Freigabe des Nutzers. Reserveblöcke ersetzen verlorene Blöcke ohne Nachfordern, und der Empfänger fängt jetzt so weit neben der Frequenz.

## 31.12.2026: REQ Auto fragt früher zum zweiten Mal

- **Was**: Bleibt eine Anforderung ohne Antwort, wartet StyXmtr nur noch 15 s statt 60 s, dazu die übliche Wartezeit. Die 15 s zählen nach jedem Signal einer anderen Station neu. ALT-Modem und HamDRM, Aussehen unverändert.
- **Warum**: Vorgabe des Nutzers. Eine Antwort von selbst ist nach rund 13 s zu hören, deshalb nicht kürzer.

## 31.12.2026: Auch HamDRM empfängt ab Programmstart

- **Was**: `Receive` im Bereich HamDRM ist ab Werk an und merkt sich die Wahl über den Neustart, wie im ALT-Modem. Der Preset für leistungsschwache Rechner schaltet beide dauerhaft aus. Aussehen unverändert, kein neues Token.
- **Warum**: Vorgabe des Nutzers. Das Warten kostet am PC gemessen höchstens 0,2 % eines Kerns.

## 31.12.2026: Kürzere Pausen bei REQ Auto und REQ Ack Auto

- **Was**: ALT-Modem fordert nach 4 bis 7 s an und sendet nach 9 s Ruhe nach, HamDRM nach 5 bis 8 s und 10 s (vorher beide 5 bis 10 s und 12 s). Der Tooltip von `REQ Ack Auto` nennt keine Sekunden mehr, der Countdown zeigt sie.
- **Warum**: Vorgabe des Nutzers. Kürzer geht es nicht: Das nächste Bild einer Runde ist erst nach gut 3 s zu hören, und eine Anforderung wird erst nach rund 2 s bemerkt.

## 31.12.2026: Sendebalken auch in HamDRM

- **Was**: Der rote Balken und die Zahlen beim Senden stehen jetzt auch im Bereich HamDRM. Unter 1000 Byte, also bei Nachrichten, stehen die Mengen in Byte statt „0,0 kB“ (DESIGN.md 4.8). Die Zeile „Sendung 1 von 2, noch 0:32 min“ entfällt in beiden Bereichen, die Restzeit steht neben dem Balken.
- **Warum**: Vorgabe des Nutzers.

## 31.12.2026: ALT-Modem zeigt den Fortschritt der Sendung

- **Was**: Beim Senden steht rechts im Rahmen „Zum Senden“ der senkrechte Balken aus K27. Er ist rot (`tx`), am Anfang voll und leert sich mit der Sendung. Links daneben Datenmenge, schon gesendet, Dauer und Restzeit (DESIGN.md 4.9). Nur vorhandene Tokens und Komponenten, HamDRM unverändert.
- **Warum**: Vorgabe des Nutzers.

## 31.12.2026: ALT-Modem empfängt ab Programmstart

- **Was**: `Receive` im Bereich ALT-Modem ist ab Werk an und merkt sich die Wahl über den Neustart. Der Preset für leistungsschwache Rechner schaltet es dauerhaft aus. HamDRM bleibt wie bisher. Aussehen unverändert, kein neues Token.
- **Warum**: Vorgabe des Nutzers. Das Warten kostet am PC gemessen 0,4 % eines Kerns.

## 31.12.2026: Seite „Radio“, Gruppe „Radio-Übergreifend“

- **Was**: Am Ende von Einstellungen > Radio steht die neue Gruppenüberschrift „Radio-Übergreifend“ (13 px fett, wie „Pluto“ und „StyXmtr“). Darunter liegen jetzt Leistungsschwache Rechner, Rufzeichen, PTT-Timer, FM-Hub und FreeDV. „Leistungsschwache Rechner“ ist damit eine Unterüberschrift (12 px) statt einer eigenen Gruppe. In „StyXmtr“ bleiben Bänder und Konverter, Offset-Kompensation, Bakenkorrektur und Pegel ohne Bake. Kein neues Token.
- **Warum**: Vorgabe des Nutzers: Diese Werte gelten für alle Radios, alles darüber merkt sich StyXmtr je Radio.

## 31.12.2026: RigMirror in öffentlichen Bauten ausgeblendet

- **Was**: Die beiden Zeilen „RigMirror“ auf der Seite „Schnittstellen“ erscheinen nur noch in Bauten mit der CMake-Option `STYXMTR_RIGMIRROR`. Ohne sie bleibt kein Leerraum. Kein neues Token.
- **Warum**: Vorgabe des Nutzers: RigMirror gehört noch nicht in das öffentliche Release.

## 31.12.2026: RTL-SDR an der StyXmtr-Bridge

- **Was**: Einstellungen > Radio: Beim Modell RTL-SDR ist die **Anschlussart** wählbar, „USB“ oder „StyXmtr-Bridge“. Mit der Bridge erscheinen Schlüssel und Gerät wie beim Pluto, daneben ein eigener Hinweis. Beim Airspy bleibt sie gesperrt. Vorhandene Komponenten, kein neues Token.
- **Warum**: Wunsch des Nutzers: Der Stick soll auch am Raspberry Pi der Bridge stecken können.

## 31.12.2026: „kein Kabel“ für die Datenbetriebsarten

- **Was**: Einstellungen > Audio: Die vier Listen für Daten (USB-D, LSB-D) und CW-Daten (CW-D, CW-R-D) haben an zweiter Stelle „kein Kabel“, wie die Memory-Receiver. Das Feld **Pegel** darunter ist dann gesperrt und blass (0,55), wie andere Regler ohne Wirkung. Ein gewähltes Kabel, das gerade fehlt, bleibt in der Liste stehen. Vorhandene Komponenten, kein neues Token.
- **Warum**: Wunsch des Nutzers: Wer den Ton über TCI führt oder HamDRM benutzt, braucht kein Kabel.

## 31.12.2026: Radio merkt sich die Bakenkorrektur

- **Was**: Der Hinweis neben der Radio-Auswahl nennt die Bakenkorrektur bei den Werten, die StyXmtr je Radio merkt. Aussehen unverändert, kein neues Token.
- **Warum**: Am RTL-SDR ausgeschaltet, fehlte sie auch an der Bridge, der Empfang lag dort 26 kHz daneben. Wunsch des Nutzers.

## 31.12.2026: Memory-Receiver meldet „VFO-Offset zu groß“

- **Was**: Liegt die Frequenz eines Memory-Receivers außerhalb des abgetasteten Fensters, steht in seinem Bandscope „VFO-Offset zu groß“ statt „Außerhalb des Empfangsbereichs“. Aussehen unverändert.
- **Warum**: Wunsch des Nutzers: Die alte Meldung klang nach einer Grenze des Radios. Der VFO ist nur zu weit weg.

## 31.12.2026: Radio merkt sich seine Frequenz und Betriebsart

- **Was**: Der Hinweis neben der Radio-Auswahl nennt Frequenz und Betriebsart bei den Werten, die StyXmtr je Radio merkt. Aussehen unverändert, kein neues Token.
- **Warum**: Wunsch des Nutzers: Nach einem Wechsel soll jedes Radio dort weitermachen, wo es zuletzt stand.

## 31.12.2026: Preset für leistungsschwache Rechner schaltet den CW Decoder aus

- **Was**: Die Taste „Preset“ unter „Leistungsschwache Rechner“ schaltet zusätzlich den CW Decoder aus. Der Hinweis daneben nennt ihn. Aussehen unverändert, kein neues Token.
- **Warum**: Wunsch des Nutzers: Der CW Decoder liest auch bei geschlossenem Bereich weiter, der Preset soll ihn deshalb mit abschalten.

## 31.12.2026: Seite „Radio“, Radio in der Statuszeile, „Band ---“, Airspy HF+ Discovery

- **Was**: Die Seite „TRX-Steuerung“ heißt „Radio“ und steht in der Reihe der Tabs dort, wo das Alphabet sie hinsetzt. Ganz links in der Statuszeile steht als ToolButton der Name des benutzten Radios (höchstens 200 breit, sonst gekürzt mit Tooltip), ein Klick öffnet die Seite. Die Zwischenüberschrift „Radio“ über der Auswahl entfällt, der Seitentitel sagt dasselbe. „Band receive only“ und die Kachel „RX“ heißen „Band ---“ und „---“, dazu kennt die Bandwahl die übrigen Amateurfunkbänder von 2200 m bis 6 cm, nur zum Empfang. „Modell“ kennt neu „Airspy HF+ Discovery“, die Seite verhält sich dann wie beim RTL-SDR-Stick (4.11). Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers.

## 31.12.2026: Hilfslinien nur noch für das, was gerade läuft

- **Was**: Die Feinansicht zeigt in RADE und RADE V2 nur die Hilfslinien des jeweiligen Verfahrens, in USB-D und LSB-D nur die von HamDRM oder ALT-Modem, solange deren Bereich offen ist (K11d). Eine Farbe für alle: `guideLine` ersetzt guideRade1, guideRade2, guideHamdrm und guideAlt. Die vier Haken unter Einstellungen > Darstellung > Feinansicht und die Komponente K29 (GuideBox) entfallen.
- **Warum**: Wunsch des Nutzers: Nur die Linien zeigen, die gerade relevant sind. Dann braucht es weder Auswahl noch mehrere Farben.

## 31.12.2026: Betriebsart und PTT-Ausgang des Radios

- **Was**: In TRX-Steuerung steht unter den Feldern des Radios eine zweite HintRow mit „Betriebsart“ (Duplex, Simplex) und „PTT-Ausgang“ (Firmware, MIO0), dazu der Knopf „PTT prüfen“ mit dem Ergebnis daneben (4.12). Im Simplex ist „Selbsttest“ in HamDRM und ALT-Modem ausgegraut. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: Simplex und Duplex je Radio wählen, und der PTT-Ausgang des Pluto Plus stand bisher nur in der Konfigurationsdatei.

## 30.12.2026: RTL-SDR-Stick als Modell in der Radio-Auswahl

- **Was**: „Modell“ kennt neu „RTL-SDR“. Dann sind „Art“ und „Anschlussart“ ausgegraut (Empfänger, USB), die Gruppe „Pluto“ heißt „RTL-SDR“, „2R2T-Modus“ und „Beim Verbinden anwenden“ fehlen, und Erklärungen und Warnungen sprechen vom Stick (4.11). „Modell“ lässt sich wie die übrigen Felder nur getrennt ändern. Die Statuszeile des RigMirror sagt „kein Radio verbunden“ statt „kein Pluto verbunden“. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: Der Stick soll als Empfänger in der Radio-Auswahl stehen, ohne zweites Fenster.

## 30.12.2026: Oberfläche ohne Sende-Elemente beim Empfänger

- **Was**: Ist das gewählte Radio ein Empfänger, verschwindet alles, was nur zum Senden gehört: Gruppe Senden, TX-Instrumente, Split, XIT, Mikrofon, die Bereiche Audio, Transmit und Voice-Keyer, die Sendespalten in HamDRM und ALT-Modem, die passenden Kacheln der Statuszeile und Einstellungen (neuer Abschnitt 4.11). Belegungen bleiben gespeichert. Die Bandwahl zeigt nur Bänder im Frequenzbereich des Radios. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: Ein Empfänger soll keine Bedienelemente zeigen, die nichts bewirken.

## 30.12.2026: Eigener TCI-Port je Memory-Receiver

- **Was**: Unter „Virtuelles Audiokabel“ steht neu „TCI-Server“ (4.6): je angezeigtem Empfänger eine Zeile mit CheckBox „MR1“ …, „Port“ in `dim` und einem Portfeld wie beim TCI-Server unter Schnittstellen. Die Erklärung wird zur Fehlermeldung in `warn`, wenn ein Port belegt ist. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: ein Programm soll einen Memory-Receiver ohne virtuelles Kabel hören und abstimmen können. Senden ist über diese Ports gesperrt.

## 30.12.2026: Virtuelles Audiokabel je Memory-Receiver

- **Was**: Unter Einstellungen > Darstellung > Memory-Receiver steht unter „Anzahl der Memory-Receiver“ neu „Virtuelles Audiokabel“: je angezeigtem Empfänger eine Zeile „MR1“ … mit einer ComboBox der Soundkarten, vorn „kein Kabel“ (4.6). Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: jeder Memory-Receiver soll sein eigenes Programm versorgen können, auch wenn der Lautsprecher stumm ist.

## 30.12.2026: Radio-Auswahl auf der Seite TRX-Steuerung

- **Was**: Statt der drei RadioButtons für die Verbindung steht oben auf der Seite TRX-Steuerung eine Auswahlliste der Radios mit `Neu`, `Kopie` und `Löschen`, darunter die Felder des gewählten Radios (4.6). Die Feldbreite bleibt 267, die Beschriftung davor ist 108 statt 28 + 80 breit. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: mehrere Geräte mit eigenen Werten anlegen und zwischen ihnen wechseln.

## 30.12.2026: Neues Panel CW Decoder

- **Was**: Panel-Reihe 2 hat einen Knopf `CW Decoder` mit eigenem Bereich (4.10): Ein/Aus, Zustand, `Copy`, `Clear`, darunter der mitgelesene Text im Rahmen mit UTC und kHz, Rufzeichen fett, noch Vorläufiges in `dim`. Neues Section-Icon `cw`, damit 17 Icons. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: empfangenes CW ohne fremdes Programm als Text mitlesen.

## 30.12.2026: Hilfslinien in die Feinansicht verlegt

- **Was**: Die Hilfslinien für RADE V1, RADE V2, HamDRM und ALT-Modem stehen jetzt in der Feinansicht (K11d), nicht mehr in der Detailansicht. Die Legende dort ist weg. Dafür gibt es unter Einstellungen > Darstellung > Feinansicht vier Haken mit der Farbe des Verfahrens (K29, jetzt GuideBox statt GuideKey). Die Deckkraft `guideHidden` entfällt.
- **Warum**: Wunsch des Nutzers: Die Linien braucht man beim Abstimmen, und dann ist die Feinansicht ohnehin da. Detail bleibt aufgeräumt.

## 30.12.2026: Hilfslinien für die digitalen Verfahren in der Detailansicht

- **Was**: In USB-D und LSB-D zeigen beide Hälften der Detailansicht, wo das Signal von RADE V1, RADE V2, HamDRM und ALT-Modem liegen muss (5.7): je Verfahren zwei gestrichelte Linien an den Signalrändern, darum ein Streifen so breit wie der Fangbereich. In der Titelzeile der linken Hälfte steht die Legende, ein Klick blendet ein Verfahren aus (neue Komponente K29, GuideKey). Neue Token `guideRade1`, `guideRade2`, `guideHamdrm`, `guideAlt`, Deckkraft `guideStrip` und `guideHidden`.
- **Warum**: Wunsch des Nutzers: beim Abstimmen sehen, ob der Decoder das Signal fangen kann. Die Fangbereiche sind mit den Decodern gemessen.

## 29.12.2026: Nachrichten mit Enter senden, wenn die Frequenz frei ist

- **Was**: Im Nachrichtenfeld von HamDRM und ALT-Modem sendet jetzt auch die Eingabetaste, aber nur, wenn seit 3 s nichts zu hören war. Sonst bleibt der Text stehen, und darunter steht eine Zeile in `warn` (4.8). `Send` bleibt und sendet sofort. Bisher sendete Enter nie. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: Nachrichten ohne Griff zur Maus absenden.

## 29.12.2026: Selbsttest auch für Nachrichten

- **Was**: Mit „Selbsttest“ steht eine eigene Nachricht zweimal in der Liste, als `TX` und mit dem eigenen Rufzeichen wie eine empfangene (4.8). Der Hinweis unter dem ALT-Modem nennt das Nachfordern jetzt als über QO-100 im Selbsttest geprüft. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: auch den Nachrichtenaustausch allein über QO-100 prüfen.

## 29.12.2026: Haken „Selbsttest“ in HamDRM und ALT-Modem

- **Was**: Rechts neben „Eigene Sendung mitlesen“ steht der Haken „Selbsttest“ (CtlCheck, 12 px Abstand wie bei `Repeat`). Damit zählt die eigene Sendung über QO-100 wie die einer anderen Station, mit einer absichtlichen Lücke. Er ist nach jedem Start aus und geht beim Schließen des Bereichs aus (4.8). Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: `REQ Auto` und `REQ Ack Auto` ohne zweite Station ausprobieren.

## 29.12.2026: RigMirror auf der Seite „Schnittstellen“

- **Was**: Unter der Freigabe für LogRunner stehen zwei weitere `HintRow`. Die erste hat die CheckBox „RigMirror“, darunter den Zustand (12 px, `dim`, bei Fehlern `warn`), die Felder „Name im Konto“ und „Code“ (160 breit) mit dem Knopf „Koppeln“. Nach dem Koppeln stehen dort das Rufzeichen des Kontos und „Trennen“. Rechts steht, was öffentlich wird, darunter in Warnfarbe ein Fehler beim Koppeln. Die zweite hat drei CheckBoxen für Leistung, Temperaturen und zweiten VFO. Die CheckBox „RigMirror“ ist gesperrt, bis gekoppelt ist. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: den Stand von StyXmtr auf rigmirror.de zeigen. Was andere sehen, soll dastehen, bevor man es einschaltet.

## 29.12.2026: Fenstertitel „StyXmtr RTL“ zurückgenommen

- **Was**: Das Hauptfenster heißt wieder immer „StyXmtr“ samt Versionsnummer. Das eigene Fenster für den RTL-SDR-Stick (`--rtl`) gibt es nicht mehr.
- **Warum**: Wunsch des Nutzers: Weitere Empfänger brauchen einen allgemeineren Ansatz ohne zweites Programmfenster. Der ist noch offen.

## 29.12.2026: Bilder im ALT-Modem bauen sich in Streifen auf

- **Was**: Während des Empfangs zeigt der Bereich ALT-Modem zuerst die vergrößerte Vorschau, dann wird das Bild von oben nach unten Streifen für Streifen scharf. Streifen, zu denen noch nichts da ist, sind durchsichtig und zeigen den Grund des Panels. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: Das Bild soll sich während der Übertragung aufbauen und deutlich weniger Daten brauchen.

## 29.12.2026: Fenstertitel „StyXmtr RTL“ für das Fenster des RTL-SDR-Sticks

- **Was**: Mit `--rtl` gestartet, heißt das Hauptfenster „StyXmtr RTL“ samt Versionsnummer statt „StyXmtr“. Sonst sieht es gleich aus; die Sendeteile sind gesperrt wie bei `--no-tx`. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: ein zweites Fenster mit RTL-SDR-Stick neben dem mit dem Pluto. Der Titel unterscheidet die beiden.

## 29.12.2026: „Pluto direkt (USB oder Netzwerk)“ statt „Pluto an diesem PC“

- **Was**: Die zweite Wahl der Verbindung (Seite TRX-Steuerung) heißt „Pluto direkt (USB oder Netzwerk)“, in allen Sprachen entsprechend. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: „an diesem PC“ klang nach USB, ein Pluto+ hängt aber oft am Router. „Direkt“ grenzt die Wahl gegen die StyXmtr-Bridge ab, die auch übers Netzwerk läuft.

## 29.12.2026: „Pluto über StyXmtr-Bridge“ statt „PlutoTRX-Dienst im Netz“

- **Was**: Die dritte Wahl der Verbindung (Seite TRX-Steuerung) heißt „Pluto über StyXmtr-Bridge“, in allen Sprachen mit demselben Eigennamen. Hinweise, Fehlermeldungen, Fehlerbericht, Handbücher und das Installationsskript nennen den Dienst ebenso. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers nach einer leicht verständlichen Bezeichnung. LogRunner nennt denselben Dienst schon StyXmtr-Bridge.

## 29.12.2026: „Empfang kalibrieren“ auch mit Dienst im Netz

- **Was**: Der Knopf „Empfang kalibrieren“ (Seite TRX-Steuerung) ist auch mit einem Dienst im Netz bedienbar. Der Hinweis in Warnfarbe, dass das nur mit dem Pluto an diesem PC geht, entfällt; rechts steht immer dieselbe Erklärung. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: über die Bridge kalibrieren, ohne den Pluto umzustecken. Der Dienst misst, der PC übernimmt die Werte.

## 29.12.2026: Pegel für den Ton über TCI

- **Was**: Unter der Zeile „TCI-Server“ steht auf der Seite „Schnittstellen“ eine weitere `HintRow` mit „RX-Pegel“ und „TX-Pegel“, beide als `DataLevelRow` wie die Pegel der Datenwege auf der Seite „Audio“. Deren Beschriftung ist dafür einstellbar, ohne Angabe bleibt „Pegel“. Steht der TX-Pegel über 0 dB, wechselt der Hinweis rechts in die Warnfarbe. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: eigene Pegel wie bei den Datenbetriebsarten. Über 0 dB kann das Sendesignal begrenzt und damit breit werden, davor warnt der Hinweis.

## 28.12.2026: Schalter und Port für den TCI-Server

- **Was**: Auf der Seite „Schnittstellen“ steht zwischen rigctld und der Freigabe für LogRunner eine dritte `HintRow`: CheckBox „TCI-Server“, darunter „Port“ mit einem Feld, 120 breit und rechtsbündig wie die übrigen Zahlenfelder. Ist der Port belegt, steht die Meldung rechts in Warnfarbe, wie bei rigctld. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: Steuerung und Ton für WSJT-X über TCI, ohne virtuelles Kabel. Der Port ist einstellbar, weil das Protokoll keinen festen vorgibt.

## 28.12.2026: Farbschema WebSDR wird mitgeliefert

- **Was**: Zehnte mitgelieferte Datei „WebSDR“ (src/app/colorschemes/WebSDR.json): Schwarz, Dunkelblau, Violett, Orange, Hellgelb, Weiß in 13 Farben. Mit 13 Farben liegen die Knickpunkte der WebSDR-Formel (Viertel, Hälfte, drei Viertel) genau auf einer Farbe, dazwischen weicht nur der Grünanteil kurz hinter der Mitte sichtbar ab (höchstens 21 von 255). Kurve ohne eigene Angabe, also die Farbe bei 0,75 (`#ffff80`). Eingebaut bleiben Def#1 bis Def#3 und Spectravue, kein neues Token.
- **Warum**: Wunsch des Nutzers.

## 28.12.2026: Taste AFC im Bereich FreeDV

- **Was**: Unter „RADE V2“ steht die Taste „AFC“ (RigControls.qml `radeCatch`), Verhalten und Aussehen K3, 96 breit wie die beiden Tasten darüber, in jeder Sprache gleich, mit Tooltip. Bedienbar nur in RADE V2, ab Werk an. Kein neues Token.
- **Warum**: Wunsch des Nutzers: RADE V2 rastet nur bis etwa 31 Hz Ablage ein. Mit der Fanghilfe springt der Empfang einmal um 60 Hz auf das Signal zu und erreicht so etwa 90 Hz. Der Platz unter der Taste „RADE V2“ ist seine Vorgabe.

## 27.12.2026: VFO-Linie mit der Maus ziehen

- **Was**: Die VFO-Linie lässt sich im großen Bandscope (nur FIX, auch mit Zoom) und in der linken Hälfte der Detailansicht ziehen (VfoDrag.qml, DESIGN.md 6.3 und 6.4). Sie bleibt unter dem Zeiger, die Frequenz rastet auf den Schritt der großen Frequenzanzeige. Zeiger über der Linie: waagerechter Doppelpfeil, Greifzone 4 px je Seite. Nicht in CENT, nicht beim Senden, nicht in RADE und nicht mit VFO-Sperre. In der Detailansicht bleibt das Bild beim Ziehen stehen. Klick und Mausrad unverändert, kein neues Token.
- **Warum**: Vorschlag eines Anwenders, vom Nutzer am Gerät erprobt. Eine Fassung mit dem Drehtempo von VFO-DYN hat er verworfen, weil die Linie dem Zeiger davonlief.

## 27.12.2026: „On Air“ blinkt nicht mehr

- **Was**: „On Air“ in der Statusleiste steht beim Senden ruhig da, Farbe, Schrift und Platz bleiben. Damit gibt es in der Oberfläche keine Animation mehr (R11, 3.11). Die Token `onAirBlink` und `onAirLow` entfallen, `check_tokens.py` meldet jetzt jede Animation.
- **Warum**: Wunsch des Nutzers: Das Blinken ließ das ganze Fenster mit voller Bildrate neu zeichnen und kostete auf schwachen Rechnern Rechenzeit, gerade beim Senden.

## 27.12.2026: Bereich ALT-Modem

- **Was**: Neuer Knopf „ALT-Modem“ in Panel-Reihe 2 mit eigenem Bereich und eigenem Fenster (4.9), Symbol `alt_modem`. Aufbau, Maße und Bedienung wie HamDRM, dafür teilen sich beide jetzt dieselben Bausteine (FileModemPanel, FileModemMessages, FileModemPicture, FileModemWindow, FileModemChoice). Anders sind nur die Auswahl „Senden mit“ (Mode, Size, Quality), die Empfehlung und die Zählung in kB. Das Preset für leistungsschwache Rechner schaltet auch das ALT-Modem aus. HamDRM sieht aus wie vorher, kein neues Token.
- **Warum**: Wunsch des Nutzers: Das eigene Datenverfahren (Adaptive LDPC Transfer) soll einen eigenen Knopf und Bereich bekommen, mit dem Aufbau von HamDRM, soweit er passt.

## 27.12.2026: Preset für leistungsschwache Rechner schaltet Mic NR aus

- **Was**: Die Taste „Preset“ unter „Leistungsschwache Rechner“ schaltet zusätzlich Mic NR aus, im gewählten AF-Set. Der Hinweis daneben nennt es. Aussehen unverändert, kein neues Token.
- **Warum**: Wunsch des Nutzers: Mic NR ist ein neuronales Netz und kostet auf schwachen Rechnern spürbar Rechenzeit.

## 26.12.2026: Tastengruppe GPO, Seite IO-Steuerung

- **Was**: Neue Gruppe „GPO“ (K28, GpoButtons.qml) mit acht Tasten, wählbar für die linke und rechte Spalte und für User-Btn. In der Tabelle der USB-Relais kommen beim Ereignis GPO 1 bis GPO 8 dazu. Unter Einstellungen > User-Btn acht Felder für eigene Namen. Die Seite „PTT-Steuerung“ heißt jetzt „IO-Steuerung“ und steht damit weiter vorn in der alphabetischen Leiste.
- **Warum**: Wunsch des Nutzers: Relais nicht nur mit PTT und CONNECT, sondern auch von Hand schalten, die Tasten frei anordnen und benennen. Vorhandene Bausteine, kein neues Token.

## 26.12.2026: USB-Relais, eine Tabelle für mehrere Module

- **Was**: In Einstellungen > PTT-Steuerung steht statt der zwei Abschnitte für CH340 und TINY45 eine Tabelle (RelayTable.qml, ersetzt RelayChannels.qml), aufgebaut wie die der Frequenzlabels: Spalten „Aktiv“, „Typ“, „Anschluss“, „Anzahl“, „Relais“, „Ereignis“, „Verzögerung (ms)“ und je Modul ein Knopf „Prüfen“, eine Zeile je Relais. Sie wächst mit den gefundenen Modulen, mehrere lassen sich zugleich einschalten. Ein eingeschaltetes Modul, das nicht steckt, bleibt mit „fehlt“ in `warn` stehen. Darunter „Suchen“ und ein Feld für eine andere Schnittstelle mit „Hinzufügen“. „Automatisch“ entfällt. Die Erklärung steht über der Tabelle statt rechts daneben. Die Rückfrage beim Schließen kennt jetzt auch Zeilen, die erst bei offenem Fenster entstehen.
- **Warum**: Wunsch des Nutzers: mehrere USB-Relais an verschiedenen Schnittstellen, beide Sorten in derselben Tabelle, übersichtlicher. Vorhandene Bausteine, kein neues Token.

## 26.12.2026: USB-Relais, Ereignis und Verzögerung je Relais

- **Was**: In Einstellungen > PTT-Steuerung steht unter „Anzahl Relais“ je Relais eine Zeile: Nummer (90 breit), „Ereignis“ (ComboBox, 120 breit, `PTT` oder `CONNECT`, in jeder Sprache gleich) und „Verzögerung“ (SpinBox mit „ms“ in `dim`), Abstand 10 waagerecht und 6 senkrecht, darüber eine Kopfzeile in `dim` (RelayChannels.qml). Die Zeilen erscheinen nur beim eingeschalteten Relais. Beim TINY45 steht statt „Kanal“ ebenfalls „Anzahl Relais“ mit denselben Zeilen.
- **Warum**: Wunsch des Nutzers: Jedes Relais eines Moduls soll entweder der PTT oder der Verbindung zum Pluto folgen, mit eigener Verzögerung. Vorhandene Bausteine, kein neues Token.

## 24.12.2026: HamDRM, gleicher Abstand zwischen allen drei Rahmen

- **Was**: Zwischen „Aktuelles Bild“ und „Nachrichten“ sind es jetzt 12 px wie zwischen „Zum Senden“ und „Aktuelles Bild“, bisher 30. Dafür steht der Segmentbalken im Rahmen an dessen rechter Kante statt daneben. Die frei gewordenen 18 px teilen sich die beiden Spalten (327 statt 318 breit), die Nachrichten sind höchstens 666 statt 648 breit. Zeigt `Folder` die Liste, ist auch der Balken ausgeblendet.
- **Warum**: Wunsch des Nutzers.

## 24.12.2026: HamDRM, Angaben zum Empfang im Rahmen „Aktuelles Bild“

- **Was**: Status, Rufzeichen, Dateiname, Segmente und Signaldaten stehen im Rahmen rechts neben dem Bild (120 breit, 6 Abstand) statt rechts vom Segmentbalken. Das Bild rückt dafür nach links. Die 170 px zwischen Balken und Nachrichten entfallen, die Nachrichten rücken heran und stehen schon ab etwa 1110 statt 1280 Breite daneben. Zeigt `Folder` die Liste, sind die Angaben mit dem Bild ausgeblendet.
- **Warum**: Wunsch des Nutzers.

## 24.12.2026: HamDRM, Nachrichtenliste so hoch wie die Rahmen daneben

- **Was**: Die Liste der Nachrichten rechts neben dem Bild ist 148 hoch und beginnt und endet auf einer Linie mit „Zum Senden“ und „Aktuelles Bild“. Bisher begann sie schon auf Höhe der Tasten.
- **Warum**: Wunsch des Nutzers.

## 24.12.2026: HamDRM, Nachrichten rechts neben dem aktuellen Bild

- **Was**: Liste, Textfeld und `Send` der Nachrichten stehen rechts neben „Aktuelles Bild“ statt unter den Spalten. Dazwischen bleiben 170 px für die Angaben zum laufenden Empfang frei. Die Liste reicht von den Tasten bis zur Unterkante des Bildes, der Block ist 270 bis 648 breit. Unter 420 Breite steht der Text unter Zeit und Rufzeichen und `Send` unter dem Feld. Ist der Bereich schmaler als etwa 1280, stehen die Nachrichten wie bisher unter den Spalten.
- **Warum**: Wunsch des Nutzers.

## 24.12.2026: HamDRM, `Repeat` rechts neben `REQ Ack Auto`

- **Was**: `Repeat` steht in derselben Zeile rechts neben `REQ Ack Auto`, 12 px Abstand. „Eigene Sendung mitlesen“ rückt eine Zeile nach oben.
- **Warum**: Wunsch des Nutzers.

## 24.12.2026: HamDRM in drei Spalten, `Folder` wechselt zur Liste

- **Was**: Die Spalte „Empfangen“ entfällt, „Zum Senden“ und „Aktuelles Bild“ teilen sich ihren Platz (318 statt 208 breit). `Folder` steht links neben `Large` und wechselt im Rahmen zwischen dem Bild und der Liste der empfangenen Bilder. Den Ordner selbst öffnet ein Doppelklick auf das Bild. Unter dem Rahmen stehen `Receive` und `REQ Missing` (bisher `Request missing`), darunter `REQ Auto` (bisher „Automatisch anfordern“). Die Vorschaubilder sind 60 × 40 statt 48 × 32, die Zeilen 46 statt 36, die Rahmen 148 statt 118 hoch, damit weiter drei Einträge hineinpassen.
- **Warum**: Wunsch des Nutzers. Den Doppelklick gibt es, damit empfangene Dateien erreichbar bleiben.

## 24.12.2026: HamDRM, `REQ Ack Auto` und `Repeat` unter Send

- **Was**: Unter `Send` stehen jetzt der Reihe nach `REQ Ack Auto` (bisher „Automatisch nachsenden“), `Repeat` (bisher „Wiederholen“) und „Eigene Sendung mitlesen“. Der Haken vor `Repeat` entfällt, die Auswahl beginnt mit „Aus“ (ab Werk), danach 1 bis 60 min. `REQ Ack Auto` und `Repeat` heißen in jeder Sprache gleich.
- **Warum**: Wunsch des Nutzers.

## 23.12.2026: HamDRM, Empfehlung für das Sendeverfahren

- **Was**: Unter „Senden mit“ steht auf QO-100 eine Empfehlung aus dem S/N der zuletzt mitgelesenen eigenen Sendung: Messwert mit Uhrzeit, „Empfohlen: A, 4-QAM, RS1“, was zum nächstschnelleren Verfahren fehlt, darunter `Apply` (90 breit). Alles in 12 px, innerhalb der 150 Breite umbrechend. Passt die Einstellung, steht dort nur „Einstellung passt.“ in `good`. Nach einer Änderung von Sendeleistung oder Band verfällt die Messung.
- **Warum**: Wunsch des Nutzers. Wer sendet, soll nicht raten müssen, welches Verfahren sein Signal trägt.

## 23.12.2026: HamDRM, Vorschaubilder in den Listen

- **Was**: „Zum Senden“ und „Empfangen“ zeigen in jeder Zeile links ein Vorschaubild (Rahmen 48 × 32, 1 px `border`, Radius 2), rechts daneben die bisherigen Angaben, jetzt zweizeilig. Dateien zeigen dort ihre Endung in 11 px `dim`. Die Zeilen sind 36 statt `controlRow` hoch, die Listen bleiben 118 hoch und zeigen drei Einträge. Beim Setzen eines Hakens springt die Liste nicht mehr nach oben.
- **Warum**: Wunsch des Nutzers.

## 23.12.2026: HamDRM, „Wiederholen“ ist zurück

- **Was**: Unter „Automatisch nachsenden“ stehen wieder der Haken „Wiederholen“ und die Minutenauswahl (90 breit, 1 bis 60 min), beide gemerkt. Ohne „Wiederholen“ verliert ein Eintrag unter „Zum Senden“ seinen Haken, sobald er vollständig gesendet ist. Der Bildrahmen behält seine Höhe von 118, auch wenn Spalte 2 länger ist.
- **Warum**: Wunsch des Nutzers.

## 23.12.2026: HamDRM, Haken „Automatisch nachsenden“

- **Was**: Unter „Eigene Sendung mitlesen“ steht der Haken „Automatisch nachsenden“ (CtlCheck wie „Automatisch anfordern“). Angeforderte Segmente gehen damit nach 12 s ohne Klick hinaus, höchstens dreimal je Bild. Die Statuszeile zählt „sendet Segmente nach in 7 s“, `Send` heißt so lange `Stop`. Der Haken ist nach jedem Start aus und geht beim Schließen des Bereichs aus.
- **Warum**: Wunsch des Nutzers.

## 23.12.2026: „Sondermarken“ heißen „Frequenzlabels“

- **Was**: Die Einstellungsseite und die grünen Marken über dem Wasserfall heißen jetzt „Frequenzlabels“, englisch „Frequency labels“, in den übrigen Sprachen wegen der 120 px breiten Taste abgekürzt („Etiquetas frec.“, „Repères fréq.“, „Etichette freq.“, „Marcas de freq.“). Farbe, Maße und Verhalten bleiben gleich.
- **Warum**: Wunsch des Nutzers.

## 23.12.2026: HamDRM ohne Bereichswarnung, Hinweis bei ausgeschaltetem Empfang

- **Was**: Die gelbe Zeile „Außerhalb des Digitalbereichs 10489,580 bis 10489,650 MHz.“ unter `Send` entfällt. Ist `Receive` aus und kein Bild da, steht in „Aktuelles Bild“ und im großen Fenster „Empfang nicht eingeschaltet.“ statt „Noch nichts empfangen.“
- **Warum**: Wunsch des Nutzers. Die Frequenz verantwortet der Funker.

## 23.12.2026: Sondermarken mit Mode, Filter und NR

- **Was**: Die Seite „Sonderfrequenzen“ heißt „Sondermarken“. Ihre Tabelle hat rechts neben der Frequenz drei Auswahllisten „Mode“ (80 breit), „Filter“ (66) und „NR“ (84), „–“ lässt die Einstellung stehen. „Marke“ ist 80 statt 90 breit, „Anzeige“ 54 statt 60, „Frequenz“ 96 statt 100, die Tabelle wächst bis 900 statt 700, unter 680 lässt sich die Seite seitlich schieben. Im Datenbetrieb sind Filter und NR grau. Der Klick auf eine Marke stellt die Werte ein, der Hinweis unter der Maus nennt sie. Dass die Marke FreeDV die Betriebsart umschaltet, steht jetzt als Mode in ihrer Zeile. Ab Werk: WSJT-X (10489540) und HamDRM (jetzt 10489630 statt 10489650) mit USB-D, FreeDV mit RADE2, BC und EM mit USB, FIL 1 und OM-LSA.
- **Warum**: Wunsch des Nutzers.

## 23.12.2026: USB-Relais (CH340), „Anzahl Relais“ statt „Kanal“

- **Was**: In Einstellungen > PTT-Steuerung steht beim CH340-Relais statt des Zahlenfelds „Kanal“ die Auswahl „Anzahl Relais“ mit 1, 2, 4 und 8 (ComboBox, 90 breit). Beim Senden schalten alle Relais des Moduls gemeinsam. Beim TINY45 bleibt „Kanal“.
- **Warum**: Wunsch des Nutzers, Module mit 2 und 4 Relais sollen alle zugleich schalten.

## 23.12.2026: Downlink und Uplink mit gruppierten Nachkommastellen

- **Was**: In der Zeile unter dem Bandscope stehen auch die Nachkommastellen in Dreiergruppen mit geschütztem Leerzeichen, „Downlink 10 489,800 000 MHz, Uplink 2 400,300 000 MHz“, ebenso die Pluto-Frequenz bei einem TX-Konverter (`Theme.freq` mit drittem Argument). Die Fußzeile bleibt ohne Gruppen.
- **Warum**: Wunsch des Nutzers, besser ablesbar.

## 23.12.2026: HamDRM, „Eigene Sendung mitlesen“ unter Send

- **Was**: Der Haken „Eigene Sendung mitlesen“ steht in „Zum Senden“ direkt unter `Send` statt unter der Liste „Empfangen“ (4.8).
- **Warum**: Wunsch des Nutzers. Er gehört zur eigenen Sendung.

## 23.12.2026: HamDRM, Segmentbalken senkrecht, Signalangaben daneben

- **Was**: In „Aktuelles Bild“ steht `Request missing` direkt unter dem Bild. Die Segmente stehen als senkrechter Balken rechts neben dem Bild (12 breit, von unten nach oben), rechts davon die Angaben zum Signal, eine je Zeile (4.8, K27). Ist dafür kein Platz, stehen sie unter „Automatisch anfordern“. Die drei Rahmen sind dafür 208 statt 216 breit. Das große Fenster bleibt, wie es ist.
- **Warum**: Wunsch des Nutzers. Mit 216 hätte der Balken im schmalsten Fenster keinen Platz.

## 23.12.2026: HamDRM, Tasten über den Rahmen, Sendedauer in Send, ohne Wiederholen

- **Was**: `Add …` und `Remove` stehen zwischen der Überschrift „Zum Senden“ und der Liste, `Folder` ebenso bei „Empfangen“, `Receive` und `Large` bei „Aktuelles Bild“. `Send` steht direkt unter der Liste, ist so breit wie sie und nennt die Sendedauer („Send · 0:46 min“), die Zeile „Sendedauer“ darunter entfällt. „Wiederholen“ mit der Minutenauswahl ist weg (4.8). Beide Listen und das Bild sind weiter gleich hoch und liegen auf einer Linie.
- **Warum**: Wunsch des Nutzers.

## 23.12.2026: Add und Remove in HamDRM direkt unter der Liste

- **Was**: In „Zum Senden“ stehen `Add …` und `Remove` direkt unter der Liste, „Wiederholen“ folgt darunter vor `Send` (4.8).
- **Warum**: Wunsch des Nutzers. Beide Tasten gehören zur Liste.

## 23.12.2026: Hinweis „Experimentelle Funktion“ in HamDRM

- **Was**: Unter dem Eingabefeld der Nachrichten steht dauerhaft ein Hinweis in `dim` über die ganze Breite, wie in Transcription (4.8).
- **Warum**: Wunsch des Nutzers.

## 23.12.2026: HamDRM fordert fehlende Segmente auf Wunsch selbst an

- **Was**: Haken „Automatisch anfordern“ unter `Request missing` in Spalte 4 (CtlCheck, nach jedem Start aus). Der Countdown steht in der Zustandszeile von Spalte 2, `Send` heißt solange `Stop` (4.8). Spalte 4 wird um eine Zeile höher. Die Regel „nichts ohne Klick“ gilt weiter für `Resend` und ohne den Haken.
- **Warum**: Wunsch des Nutzers.

## 23.12.2026: Spalten im Bereich HamDRM wachsen nicht mehr mit

- **Was**: „Zum Senden“, „Empfangen“ und „Aktuelles Bild“ sind fest 216 breit (4.8). Vorher teilten sie sich die Fensterbreite. 216 passt auch ins schmalste Fenster. Die Nachrichten darunter gehen weiter über die ganze Breite.
- **Warum**: Wunsch des Nutzers. In einem breiten Fenster wurden die Rahmen unnötig lang.

## 23.12.2026: Fertige HamDRM-Datei steht als vollständig da

- **Was**: Ist eine Datei fertig, steht unter dem Segmentstreifen „vollständig“ statt „116 von 131 Segmenten“, und der Streifen ist ganz `good` (K27). Das gilt für mitgelesene und fremde Sendungen. Ältere Bilder aus der Liste zeigen weiter ihren Dateinamen.
- **Warum**: Wunsch des Nutzers. Mit RS ist ein Bild fertig, bevor alle Segmente da sind. Die Zahl sah dann nach einem Bild mit Lücken aus.

## 23.12.2026: Wirkungslose Elemente in den Datenarten ausgegraut

- **Was**: In USB-D, LSB-D, CW-D und CW-R-D sind alle Elemente gesperrt und mit Deckkraft 0,55 gezeichnet, die dort nichts bewirken: Mikrofon, EQ, VOX, RX Mute, Roger beep und CW ID im Bereich Audio, Kompressor bis Hochpass im Bereich Transmit, der Voice-Keyer und die passenden Tasten der Spalten (6.6). Der Wert 0,55 ist der vorhandene der EQ-Regler.
- **Warum**: Wunsch des Nutzers. Der Funker soll sehen, dass eine Einstellung hier keine Wirkung hat. Der geänderte Rahmen allein fällt dafür zu wenig auf.

## 23.12.2026: HamDRM liest die eigene Sendung mit

- **Was**: Haken „Eigene Sendung mitlesen“ unter `Folder` in Spalte 3 (CtlCheck, ab Werk aus). Spalte 4 zeigt dann beim Senden über QO-100 das eigene Signal vom Satelliten, gekennzeichnet mit „Eigene Sendung“ (4.8). Der Haken steht in Spalte 3, weil dort Platz ist und der Bereich so nicht höher wird.
- **Warum**: Wunsch des Nutzers. QO-100 ist Duplex, am eigenen S/N lässt sich die Leistung einstellen.

## 23.12.2026: Rahmen in HamDRM gleich hoch

- **Was**: „Zum Senden“ und „Empfangen“ sind 118 statt 152 hoch, genau wie der Rahmen von „Aktuelles Bild“ (4.8). Segmentstreifen und Textzeile stehen darunter.
- **Warum**: Wunsch des Nutzers, die drei Rahmen sollen auf einer Linie enden.

## 23.12.2026: Nachrichtenliste in HamDRM nur noch drei Zeilen hoch

- **Was**: Die Liste der Nachrichten zeigt drei Zeilen statt der Höhe von vier `controlRow`. Gibt es mehr, steht rechts dauerhaft eine Scrollleiste. Jede neue Nachricht holt die Liste zur neuesten Zeile zurück, die weiter oben steht (4.8).
- **Warum**: Wunsch des Nutzers, der Bereich soll weniger Platz brauchen.

## 23.12.2026: HamDRM mit bis zu 1280 px

- **Was**: Die Auswahl `Size` im Bereich HamDRM bietet zusätzlich 854, 960, 1024 und 1280 px (4.8). Breite und Baustein bleiben gleich.
- **Warum**: Wunsch des Nutzers nach höherer Auflösung. 854 x 480, 960 x 540, 1024 x 576 und 1280 x 720 sind gängige Größen im Format 16:9.

## 23.12.2026: Sonderfrequenzen als eigene Seite

- **Was**: Neue Einstellungsseite „Sonderfrequenzen“ mit der Tabelle der grünen Marken über dem Wasserfall: Haken, Frequenz, Marke, Beschreibung (4.6). Die Werte lassen sich ändern, eigene Zeilen hinzufügen. Ab Werk stehen dort WSJT-X, FreeDV, HamDRM, BC und EM. Die festen Marken FreeDV, BC und EC entfallen. Farben, Größen und Bausteine sind die vorhandenen.
- **Warum**: Wunsch des Nutzers. Jeder Funker soll selbst bestimmen, welche Frequenzen er markiert haben will.

## 23.12.2026: HamDRM mit kurzen Nachrichten

- **Was**: Unter den vier Spalten steht über die ganze Breite eine Liste der Nachrichten, darunter ein Eingabefeld mit Sendedauer und `Send` (4.8, HamDrmMessages.qml). Farben, Größen und Bausteine sind die vorhandenen.
- **Warum**: Kurze Zeilen rund ums Bild gehen so ohne Wechsel der Betriebsart. Die vier Spalten bleiben, wie der Nutzer sie vorgegeben hat.

## 23.12.2026: HamDRM überträgt kleine Dateien

- **Was**: Die Spalten „Bilder zum Senden“ und „Empfangene Bilder“ heißen „Zum Senden“ und „Empfangen“. Dateien stehen mit ihrer Endung in der Liste, statt eines Bildes erscheint ein Satz (4.8). Keine neue Farbe, keine neue Größe, kein neuer Baustein.
- **Warum**: Neben Bildern gehen jetzt auch `txt`, `adi`, `csv`, `gpx` und `pdf`. StyXmtr öffnet empfangene Dateien nie selbst.

## 23.12.2026: Schreibweise HamDRM

- **Was**: Taste, Titel, Fenster und alle Texte heißen jetzt `HamDRM` statt `HAMDRM` (4.8), ebenso der Ordner für die Bilder. Ältere Einträge hier behalten die alte Schreibweise. Kein Token geändert.
- **Warum**: Wunsch des Autors.

## 23.12.2026: HamDRM sendet kleine Bilder ohne RS

- **Was**: Der Hinweis zu `RS` hat einen Satz mehr: Kleine Bilder gehen immer ohne RS hinaus (4.8). Kein Token geändert.
- **Warum**: EasyPal zeigt kurze Sendungen mit RS oft nicht an. Wer RS wählt, soll wissen, warum es bei kleinen Bildern nicht greift.

## 23.12.2026: HAMDRM ohne eigene Werte für Kurzwelle

- **Was**: Die sechs Auswahllisten unter „Senden mit“ gelten für alle Bänder, der Hinweis zu `Mode` erwähnt die Kurzwelle nicht mehr (4.8). Kein Token geändert.
- **Warum**: Der Pluto beginnt bei 70 MHz, die Werte für Kurzwelle waren nie erreichbar.

## 23.12.2026: HAMDRM fordert fehlende Segmente an

- **Was**: Unter dem aktuellen Bild steht `Request missing`, so breit wie die beiden Tasten darüber. Bittet eine andere Station um Segmente, erscheinen in der zweiten Spalte `Resend` und eine Zeile mit Rufzeichen, Anzahl, Bild und Dauer (4.8). Keine neue Farbe, keine neue Größe, kein neuer Baustein.
- **Warum**: Fehlen nur ein paar Segmente, muss nicht das ganze Bild noch einmal gesendet werden. Beides löst immer der Funker aus.

## 23.12.2026: HAMDRM sendet

- **Was**: Die erste Spalte heißt „Senden mit“ und hat sechs Auswahllisten: Mode, QAM, Width, RS, Size, Quality. In der zweiten Spalte kommen `Send` (beim Senden `Stop`), bei Bedarf `USB-D` oder `LSB-D` zum Umschalten sowie je eine Zeile für Dauer und Hinweise dazu. `Receive` und die Messwerte sind aus der ersten Spalte unter das aktuelle Bild gewandert (4.8). Keine neue Farbe, keine neue Größe, kein neuer Baustein.
- **Warum**: StyXmtr sendet jetzt digitale SSTV-Bilder. Links steht nur noch, was fürs Senden gilt, rechts nur noch, was zum Empfang gehört.

## 23.12.2026: Bereich HAMDRM mit eigenem Fenster

- **Was**: Neuer Bereich „HAMDRM“ in Panel-Reihe 2 mit vier Spalten (Mode und Empfang, Bilder zum Senden, empfangene Bilder, aktuelles Bild), neues Fenster für das große Bild (4.3, 4.8). Neuer Baustein K27: Bild mit Segmentstreifen. Neues Symbol `hamdrm`. Der Hinweis zu „Preset“ nennt HAMDRM mit. Keine neue Farbe, keine neue Größe.
- **Warum**: StyXmtr empfängt digitales SSTV. Aufteilung, eigenes Fenster und die Anzeige der Segmente sind Wunsch des Nutzers.

## 23.12.2026: Pflichthinweis von OnAir auf „Über“

- **Was**: Unter „Mitgeliefert“ stehen zwei weitere Zeilen in 12 px `dim`: der Hinweis auf OnAir und auf seine Mitwirkenden, englisch und in allen Sprachen gleich. Kein Token geändert.
- **Warum**: Der HAMDRM-Empfänger stammt aus OnAir SDR. Dessen Lizenzbedingungen verlangen den Hinweis wörtlich an dieser Stelle.

## 22.12.2026: „Speicher ablegen“ entfällt auf MIDI und Konsole

- **Was**: Die Funktionen „Speicher 1 ablegen“ bis „Speicher 10 ablegen“ und ihr Tastenbild „Store M1“ (5.8) entfallen. „Speicher 1“ eine halbe Sekunde halten speichert wie bisher. Kein Token geändert.
- **Warum**: Wunsch des Nutzers, die Funktion war doppelt.

## 22.12.2026: VOX-Taste über ihre drei Regler

- **Was**: Die Taste „VOX“ im Bereich Audio ist so breit wie Schwelle, Delay und Anti-VOX darunter zusammen, vorher 80. DESIGN.md K18. Kein Token geändert.
- **Warum**: Wunsch des Nutzers, damit man sieht, was zusammengehört.

## 22.12.2026: Bereich Audio enger

- **Was**: Die Abstände Mikrofon zu Equalizer, Equalizer zu VOX und VOX zu RX-Mute sind so groß wie zwischen den Gruppen im Bereich Bandscope, 28 statt 40. DESIGN.md K18. Kein Token geändert.
- **Warum**: Wunsch des Nutzers.

## 22.12.2026: Bereich Memory in einer Reihe, ohne „Set“

- **Was**: Die Taste „Set“ entfällt, gespeichert wird mit langem Druck auf M1 … Mn. „Clr“, „+“ und „−“ stehen in derselben Reihe vor den M-Tasten, Abstand 6 (vorher 4, zweizeilig). DESIGN.md K1, K13, 7.2, die sechs Handbücher. Kein Token geändert.
- **Warum**: Wunsch des Nutzers.

## 22.12.2026: „VFO > MR“ entfällt auch auf MIDI und Konsole

- **Was**: Die Funktionen „VFO > MR1“ bis „VFO > MR8“ und ihr Tastenbild (5.8) entfallen. Die Taste „MR1 an/aus“ schaltet jetzt beim Loslassen, eine halbe Sekunde gehalten speichert sie den VFO, wie die Memory-Tasten. Tastenbilder von MR, Ton und „MR1 > VFO“ unverändert. Kein Token geändert.
- **Warum**: Wunsch des Nutzers, im Fenster gibt es „VFO > MR“ seit heute nicht mehr.

## 22.12.2026: Memory-Receiver mit breiter MR-Taste

- **Was**: „VFO > MR“ entfällt im Fenster. Die Taste „MR1“ ist so breit wie bisher „MR1“ und „VFO > MR“ zusammen und zeigt die gespeicherte Frequenz („MR1  10.489,750“). Ein langer Druck speichert den VFO, statt den Empfänger zu leeren. Die Zeile mit Frequenz, Betriebsart, Filter und S-Wert über dem Bandscope entfällt, Betriebsart, Filter, NR und SQL stehen im Hinweis der Taste. Memory-Tasten und Memory-Receiver speichern jetzt auch SQL. Kein Token geändert.
- **Warum**: Wunsch des Nutzers.

## 22.12.2026: Memory-Receiver, Roger-Peep, CW-ID und QTOC auf MIDI und Konsole

- **Was**: Neue Tastenbilder nach 5.8: MR1 bis MR8 mit Titel „Memory RX“ und Frequenz, orange solange an; MR1 bis MR8 mit Titel „Audio“ und ON/OFF, orange solange der Ton gehalten wird; dazu „VFO > MR1“, „MR1 > VFO“, „Roger beep“, „CW ID“, „QTOC decode“. „Apply offset“ heißt auf der Taste jetzt „QTOC apply“, „QTOC“ ist rot, solange es sendet oder misst. In der Funktionsliste heißen „TX-Offset abgleichen/übernehmen“ jetzt „QTOC senden“ und „QTOC Apply“, die Auswahl Roger-Peep heißt „Roger-Peep-Art“. Kein Token geändert.
- **Warum**: Wunsch des Nutzers.

## 22.12.2026: User-Btn-Spalten werden mit dem Fenster auch wieder schmaler

- **Was**: Ohne „Bedienelemente behalten ihre Standardbreite“ haben die Spalten im User-Btn-Bereich dieselbe kleine Vorzugsbreite, keine Mindestbreite und teilen sich die Breite gleichmäßig. Vorher war ihr Anteil zugleich die Mindestbreite und kam aus der aktuellen Breite. Kein Token geändert.
- **Warum**: Fehlerbericht des Nutzers: Die Spalten wuchsen mit einem breiteren Fenster, wurden beim Verkleinern aber nicht wieder schmaler.

## 22.12.2026: Bereich 2 mindestens 140 px, Schieberegler fokussierbar per Klick

- **Was**: Bereich 2 von Layout 2 ist mindestens 140 statt 150 px hoch. Die Schieberegler der Einstellungen (CtlSlider und „Höhe des Bandscope“) nehmen den Fokus auch per Mausklick (`focusPolicy: Qt.StrongFocus`). Kein Token geändert.
- **Warum**: Am Mac ragte Bereich 2 bei 1000 px Fensterhöhe 1 px hinaus (höhere Schrift, Modus/Kanten neben der Frequenz). Unter macOS nehmen Qt-Schieberegler den Fokus sonst nur per Tab, dann wirkten die Pfeiltasten nach einem Klick nicht.

## 22.12.2026: Zehnertastatur ohne Knöpfe Kopieren und Einfügen

- **Was**: Die Reihe mit „Kopieren“ und „Einfügen“ unter den Tasten entfällt. Die Zwischenablage geht über Strg+C, Strg+V und das Menü der rechten Maustaste im Eingabefeld. Kein Token geändert.
- **Warum**: Wunsch des Nutzers: Tastenkürzel und rechte Maustaste reichen.

## 22.12.2026: Höchstleistung leer = 0 dBm, TX-Konverter senkt sie nicht mehr

- **Was**: Hinweistexte unter TRX-Steuerung: Höchstleistung „Leer = 0 dBm“ statt „Leer = Konfigurationswert“; beim TX-Konverter entfällt „Eine Änderung senkt die Höchstleistung auf −20 dBm.“ Kein Element, keine Farbe, kein Token geändert.
- **Warum**: Wunsch des Nutzers: 0 dBm als Grundwert, die Absenkung beim Konverter (vom Vormittag) entfällt.

## 22.12.2026: Zehnertastatur: Menü der rechten Maustaste

- **Was**: Ein Rechtsklick ins Eingabefeld der Zehnertastatur (K12) öffnet ein Menü mit Ausschneiden, Kopieren, Einfügen und Alles auswählen, gebaut wie im Schlüsselfeld; die Auswahl bleibt dabei stehen. Keine neuen Tokens.
- **Warum**: Fehlermeldung des Nutzers: Kopieren und Einfügen ging nur mit der Tastatur, nicht mit der Maus.

## 22.12.2026: Zehnertastatur mit Cursor, Kopieren und Einfügen

- **Was**: Das Eingabefeld der Zehnertastatur (K12) ist ein Textfeld mit Cursor. Klick, Pfeiltasten, Pos1 und Ende setzen ihn, Ziffern gehen an der Cursorstelle hinein, ⌫ und Entf löschen davor und dahinter. Die übernommene VFO-Frequenz ist ausgewählt (Fusion-Auswahl `highlight`/`highlightText`), statt eines eigenen Kastens. Unter den Tasten stehen „Kopieren“ und „Einfügen“ (K1), auch Strg+C und Strg+V; Einfügen versteht Leerzeichen, Punkt oder Komma und eine Einheit am Ende. Keine neuen Tokens.
- **Warum**: Fehlermeldung des Nutzers: Die übernommene Frequenz ließ sich nicht bearbeiten. Kopieren und Einfügen auf seinen Wunsch.

## 22.12.2026: Statusbereich über der Frequenz, Zehnertastatur, User-Btn mittig

- **Was**: Die Statuszeile (K26) heißt jetzt Statusbereich und steht zwischen Bandscope und großer Frequenzanzeige, 16 px Abstand nach oben und unten. Die Auswahl heißt „Aus“, „Status“ (Liste) und „Interaktiv“ (Kacheln). Die Zehnertastatur (K12) öffnet mit der Frequenz des VFO, markiert wie ausgewählter Text in `highlight`/`highlightText`; die erste Ziffer ersetzt sie, ⌫ bearbeitet sie. MHz, kHz und Hz wählen die Einheit, auch vor der ersten Ziffer, und rechnen die Eingabe um; nur Enter übernimmt. Die Titelleiste verschiebt die Tastatur im Fenster. Im Bereich User-Btn (K25) stehen die Spalten mit Standardbreite mittig, links und rechts gleich viel frei. Keine neuen Tokens.
- **Warum**: Wunsch des Nutzers. „Statuszeile“ hieß auch die Leiste ganz unten; die Einheit ließ sich vorher erst nach der Eingabe wählen; die Spalten klebten links.

## 22.12.2026: TX-Konverter für QO-100

- **Was**: Unter *Bänder und Konverter* ist das Feld TX-Konverter in der Zeile QO-100 bedienbar, gleiches Feld wie der LNB daneben. Mit Konverter zeigt die Zeile unter dem Bandscope hinter dem Uplink auch die Frequenz am Pluto („, Pluto 432,200000 MHz“). Ob sie den Uplink zeigt, richtet sich jetzt nach der Sendefrequenz, nicht nach dem Empfangsband (Split über zwei Bänder). Keine neuen Tokens. DESIGN.md, Handbuch in sechs Sprachen, Test.
- **Warum**: Wunsch eines Nutzers; sein Aufwärtsmischer braucht den Pluto auf 432 MHz.

## 22.12.2026: Statuszeile springt nicht mehr

- **Was**: Jedes Element der Statuszeile (K26) ist in Liste und Kacheln so breit wie sein längster möglicher Text (Band, Mode, Filter, AGC, RIT/XIT mit ±2500, Record mit Zeit), der Text steht links. Bei laufender Aufnahme steht „Record 3:12“ ohne Punkt davor, sonst rückte der Name zur Seite. Keine neuen Tokens. DESIGN.md K26, Test.
- **Warum**: Wunsch des Nutzers; bei neuen Werten rückten die Elemente daneben hin und her.

## 22.12.2026: Modus/Kanten und Ref.-Pegel/Umfang untereinander

- **Was**: Links neben der großen Frequenzanzeige stehen Modus und Kanten (bzw. Span) untereinander, linksbündig, beide Listen gleich breit. Rechts stehen Ref.-Pegel und Umfang untereinander, rechtsbündig, Werte rechts ausgerichtet. Abstand 4. Die Frequenz rutscht dadurch erst bei deutlich schmalerem Fenster in eine eigene Zeile. Dabei behoben: Die Liste Modus zeigte nach dem Verbinden „CENT“, obwohl FIX galt (CtlChoice setzt die Auswahl nach einer neuen Liste wieder auf den Wert). Keine neuen Tokens. DESIGN.md 4.4, Test.
- **Warum**: Wunsch des Nutzers.

## 22.12.2026: Statuszeile: Kacheln klickbar, doppelter Abstand

- **Was**: Kacheln der Statuszeile (K26) schalten beim Klick wie die Taste ihrer Funktion und nur, wenn auch die Taste bedienbar ist. Band, Mode, Filter, AGC und SQL klicken sich durch ihre Werte, ein belegter Memory-Receiver durch aus, an, Ton gehalten. PTT schaltet um wie die PTT-Taste. Handzeiger über klickbaren Kacheln, kein Hover-Effekt. Die Liste zeigt weiter nur an. Abstand nach oben 16 statt 8 px, nach unten 24 statt 12 px. Keine neuen Tokens. Handbuch in sechs Sprachen, Test.
- **Warum**: Wunsch des Nutzers.

## 22.12.2026: Statuszeile in zwei Zeilen nach Gruppen

- **Was**: Die Statuszeile (K26) hat zwei feste Zeilen aus ganzen Gruppen, alphabetisch nach Gruppennamen, die Namen selbst stehen nicht da. Zeile 1: Audio, Band/Mode, Empfang, Memory-Receiver. Zeile 2: Recording, Transmit, Tune (QTOC), VFO. Mic Mute, Mic NR, EQ, AF-Set, AF Mute und RX Mute gehören jetzt zu Audio, PTT zu Transmit, wie ihre Tasten. Reihenfolge in allen Sprachen gleich. Keine neuen Tokens. Handbuch in sechs Sprachen, Test.
- **Warum**: Wunsch des Nutzers; die Funktionen sollen logisch verteilt sein.

## 22.12.2026: Statuszeile ohne Speichertasten M1 bis Mx

- **Was**: Die Speicher M1 bis Mx stehen nicht mehr in der Statuszeile (K26), die Memory-Receiver MR1 bis MRn bleiben. Handbuch in sechs Sprachen, Übersetzung, Test.
- **Warum**: Wunsch des Nutzers; die Tasten übergeben ihren Wert nur an den aktiven VFO und haben keinen Zustand.

## 21.12.2026: Statuszeile zeigt nur die eingestellten Memory-Receiver

- **Was**: Die Statuszeile (K26) zeigt nur MR1 bis MRn bis zur unter Darstellung > Memory-Receiver eingestellten Anzahl (`shownCount`), nicht alle acht. Handbuch in sechs Sprachen, Test.
- **Warum**: Wunsch des Nutzers.

## 21.12.2026: Statuszeile mit VFO A/B, Split und PTT

- **Was**: In der Gruppe VFO der Statuszeile (K26) vorn „VFO A“, „VFO B“ (an = aktiv), „Split“ und „PTT“ (beim Senden in `tx`, Kachelrahmen ebenso). Keine neuen Tokens. Handbuch in sechs Sprachen, Test.
- **Warum**: Wunsch des Nutzers.

## 21.12.2026: Statuszeile gehört zum Layout, MR grün beim Halten

- **Was**: `statusLine` ist jetzt eine Layout-Einstellung (`layoutKeysCommon`), in Def#1 bis Def#3 „off“; die Auswahl auf der Seite Darstellung ist in Standard-Layouts gesperrt wie die anderen. MR1 … MRn gelten nur als an, solange eingeschaltet; hält ein Memory-Receiver den Ton, steht er in `good`. Handbuch in sechs Sprachen, Übersetzung.
- **Warum**: Wunsch des Nutzers.

## 21.12.2026: Statuszeile unter der Frequenzanzeige (K26)

- **Was**: Neue Komponente `StatusStrip` unter der großen Frequenzanzeige: Zustand von 26 Funktionen in fünf Gruppen (Empfang, VFO, Senden, Speicher, Aufnahme), nur Anzeige. Unter Settings > Darstellung „Statuszeile“ Aus (Vorgabe, weil die Zeile zweizeilig etwa 40 px braucht und Layout 2 sonst in 1000 px Fensterhöhe nicht mehr passt), Als Liste (aus in `dim`) oder Als Kacheln (Rahmen 1 px, Radius 3, `accent` wenn an). Stumm in `warn`, Aufnahme in `bad`, QTOC in `good`. 11 px, keine neuen Tokens. Nicht Teil eines Layouts. Handbuch in sechs Sprachen, Übersetzungen, Test.
- **Warum**: Wunsch des Nutzers; Varianten B (Liste) und C (Kacheln) aus dem Entwurf, beide wählbar.

## 21.12.2026: Frequenzen mit Leerzeichen, Fußzeile und Downlink in MHz, große Anzeige in kHz

- **Was**: Fußzeile „10 489,800000 MHz  USB“ statt „10.489.800,000 kHz“; unter dem Bandscope „Downlink … MHz, Uplink … MHz“ mit sechs Nachkommastellen statt kHz; die große Frequenzanzeige (K12) in kHz: Dezimalzeichen der Sprache nach der kHz-Stelle, Leerzeichen statt Punkt zwischen den Dreiergruppen davor, dahinter „kHz“ 16 px `dim` 8 px Abstand (`frequencyDisplayUnit`). Neue Funktion `Theme.freq(value, decimals)`: Dreiergruppen mit geschütztem Leerzeichen, Dezimalzeichen aus der Sprache. DESIGN.md K12, Statusleiste und 7.3 angepasst; Handbuch in sechs Sprachen. Keine neuen Tokens.
- **Warum**: Wunsch des Nutzers; Punkte vor dem Komma lasen sich schlecht, die Einheit fehlte an der großen Anzeige.

## 21.12.2026: USB-Relais (TINY45) unter PTT-Steuerung

- **Was**: Auf der Seite PTT-Steuerung zwischen „USB-Relais (CH340)“ und „Fußschalter“ ein Abschnitt „USB-Relais (TINY45)“, aufgebaut wie der CH340-Abschnitt (fette Überschrift mit 8 px oben, HintRow mit Haken, Auswahl „Relais“ 200 px mit „Automatisch“ und den Seriennummern, „Suchen“, „Kanal“, Fundzeile 12 px in `dim` oder `warn`, „Relais prüfen“ mit Ergebniszeile in `text` oder `warn`). Nur ein USB-Relais zugleich: der eine Haken nimmt den anderen weg. Keine neuen Tokens oder Komponenten. Handbuch in sechs Sprachen, Übersetzungen.
- **Warum**: Wunsch des Nutzers; neben den CH340-Relais gibt es Platinen mit ATtiny45 (USB-HID).

## 21.12.2026: User-Btn mit Standardbreite und drei Plätzen je Spalte

- **Was**: Unter Settings > User-Btn ein Haken „Bedienelemente behalten ihre Standardbreite“ (je Layout, ab Werk aus): Die Spalten des Bereichs User-Btn sind dann 250 px breit wie die rechte Spalte, mit einem Memory-Receiver 280 px wie die linke, stehen links bündig, der Rest bleibt frei. Jede Spalte hat drei Plätze untereinander statt einer Gruppe; die Seite zeigt je Spalte drei Auswahlfelder wie „Reihenfolge linke Spalte“. In einer Spalte steht jede Gruppe nur einmal (Doppelwahl tauscht), leere Plätze rücken zusammen, 6 px zwischen den Gruppen wie in den Spalten. Keine neuen Tokens oder Komponenten; 250 und 280 sind die vorhandenen Spaltenbreiten. DESIGN.md K25 und 4.6, Handbuch in sechs Sprachen, Übersetzungen.
- **Warum**: Wunsch des Nutzers.

## 21.12.2026: Preset für leistungsschwache Rechner

- **Was**: Unter TRX-Steuerung steht direkt unter „Verbinden“/„Trennen“ die Überschrift „Leistungsschwache Rechner“ (Stil wie „Pluto“) mit der Taste „Preset“ (K1, in allen Sprachen gleich) und einem Hinweis. Ein Klick stellt Abtastrate 0,768 MS/s, Sendepuffer 500 ms, Resolution coarse, QTOC-Decode aus, Transcription aus und alle Memory-Receiver aus (gespeichert bleiben sie). Keine neuen Tokens oder Komponenten. Handbuch in sechs Sprachen, Übersetzungen.
- **Warum**: Wunsch des Nutzers; Anwender mit schwachen Rechnern sollen mit einem Klick auf die geringste Last kommen.

## 21.12.2026: Enter-Taste in der Zehnertastatur

- **Was**: Unten „Abbrechen“ am linken Rand und am rechten Rand die Taste „Enter (MHz)“, dazwischen frei (K1, `highlighted`, die zuletzt benutzte Einheit in Klammern). Sie übernimmt die Eingabe wie die Eingabetaste der Rechner-Tastatur. Keine neuen Tokens. DESIGN.md K12, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers, für die Eingabe am Touchscreen.

## 21.12.2026: Zehnertastatur an der großen Frequenzanzeige

- **Was**: Ein langer Mausklick auf die große Frequenzanzeige öffnet eine Zehnertastatur (FrequencyKeypad, aufgebaut wie K21): Eingabe in Mono 24 px, Tasten 0–9, Dezimaltrenner, ⌫ (56 × 32), rechts MHz, kHz, Hz und C (72 × 32), „Abbrechen“. Die Einheitentasten übernehmen die Eingabe in dieser Einheit wie die Einheitenwahl am Frequenzfeld der Gruppe VFO (gemeinsame Einstellung), Enter nimmt die zuletzt benutzte. Außerhalb des Empfangsbereichs eine Zeile in `warn`. Keine neuen Tokens; Farben, Rahmen und Titelzeile wie K21, Schriftgröße 24 wie die Uhr. DESIGN.md K12, Handbuch in sechs Sprachen, Übersetzungen.
- **Warum**: Wunsch des Nutzers.

## 21.12.2026: FreeDV-Bereich in drei Spalten

- **Was**: Der Bereich FreeDV ist eine Zeile mit drei Spalten statt eines umbrechenden Flow: Knöpfe RADE/RADE V2, dann Status und Hinweis in einer 220 px breiten Spalte (beide brechen dort um), rechts daneben die Liste der Rufzeichen (240 bis 480 px, füllt den Rest). Bisher rutschte die Liste unter die anderen Spalten, weil der Hinweis bis 420 px breit war. Keine neuen Tokens oder Komponenten.
- **Warum**: Wunsch des Nutzers.

## 21.12.2026: RADE V2 zeigt empfangene Rufzeichen

- **Was**: Der Bereich FreeDV hat rechts eine Liste der mit RADE V2 empfangenen Rufzeichen, aufgebaut wie die Zeilen von Transcription (UTC, kHz in Fonts.mono, Rufzeichen fett), in einem Rahmen mit Theme.border, 340 × 120 px, scrollbar, neueste Zeile unten, Knopf „Clear“. Über dem Spektrum steht ein empfangenes Rufzeichen 30 s lang als Marke auf der Frequenz der Gegenstation, wie die QTOC-Rufzeichen; ein Klick stimmt dorthin ab. Die Statuszeile hängt das Rufzeichen an. Keine neuen Tokens oder Komponenten. Handbuch in sechs Sprachen, Übersetzungen.
- **Warum**: Wunsch des Nutzers; RADE V2 überträgt das Rufzeichen wie FreeDV 3.0.

## 21.12.2026: RADE V2 zeigt die Abstimmrichtung

- **Was**: Im Bereich FreeDV steht ohne Einrasten statt „sucht“ jetzt „verstimmt, VFO höher“ oder „verstimmt, VFO tiefer“, wenn RADE V2 ein Signal 32 bis etwa 90 Hz neben der Sollfrequenz erkennt. Der Hinweis darunter lautet „Beide Seiten brauchen dieselbe Fassung, V1 oder V2.“ statt „V2 ist noch ein Versuch.“ Keine neuen Tokens oder Komponenten. Handbuch in sechs Sprachen, Übersetzungen.
- **Warum**: FreeDV hat RADE V2 freigegeben; rade_c 2.0.0 liefert die Abstimmrichtung (Wunsch des Nutzers).

## 21.12.2026: Hinweise unter „Empfang kalibrieren“ brechen um

- **Was**: Der Hinweis „Kalibriert bei … MS/s, eingestellt sind … MS/s …“ und die übrigen umbrechenden Zeilen unter „Empfang kalibrieren“ (Fehler, Messhinweise, „Zuletzt übernommen“) bleiben in der linken Spalte (380 px) und brechen dort um, wie schon der Zustand der Taktkorrektur. Bisher machte ihr ungebrochener Text die linke Spalte breiter und schob die Erklärung rechts aus der Flucht. Keine neuen Tokens oder Komponenten.
- **Warum**: Meldung des Nutzers.

## 21.12.2026: Def#3 rechte Spalte mit Uhr

- **Was**: Im Standard-Layout „Layout StyXmtr Def#3“ hat die rechte Spalte jetzt die Reihenfolge Clock UTC, Instrument TX, VFO, Audio, Transmit (bisher Instrument TX, VFO, Audio, Transmit ohne Uhr). Keine neuen Tokens oder Komponenten.
- **Warum**: Wunsch des Nutzers.

## 20.12.2026: Hinweis beim Klick auf ein gesperrtes Element im Standard-Layout

- **Was**: Gilt eines der Standard-Layouts Def#1 bis Def#3, öffnet ein Klick auf eine gesperrte Einstellung der Seiten „Darstellung“ und „User-Btn“ einen Hinweis im Stil der Rückfrage beim Schließen (K21): das Layout sei fest, zuerst eine eigene Kopie anlegen, die sich dann frei anpassen lässt. Knöpfe „Kopie anlegen“ (springt zum Namensfeld unter „Layout“) und „Abbrechen“. Keine neuen Tokens; Aufbau und Farben wie K21. DESIGN.md, Handbuch in sechs Sprachen, Übersetzungen.
- **Warum**: Wunsch des Nutzers; die graue Seite und die orange Zeile allein erklärten nicht, wie man trotzdem etwas ändert.

## 20.12.2026: Feinansicht blendet sich beim Einstellen ein

- **Was**: Wer unter Einstellungen > Darstellung > Feinansicht Ref.-Pegel, Umfang oder Aufteilung verschiebt, sieht die Feinansicht im Bandscope wie nach einem Abstimmschritt, auch ohne Haken bei „Beim Abstimmen einblenden“; 10 s nach der letzten Änderung verschwindet sie. Neues Signal `Theme.fineTunePreview`, Eigenschaft `FineTuneView.previewing`. Keine neuen Tokens oder Komponenten. DESIGN.md, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers, um die Einstellungen kontrollieren zu können.

## 20.12.2026: Handbuch nennt Def#1 bis Def#3 statt Layout 1 und 2

- **Was**: Handbuch in sechs Sprachen: Abschnitt 4.5 heißt „Zwei Grundformen“ (Def#1 untereinander, Def#2 und Def#3 geteilt), alle „Layout 1/2“ ersetzt. Werksangaben je Standard-Layout statt der alten Vorgaben (Anzahl der Memory-Receiver, Spaltenbelegung, „Nur ein Panel zugleich“). Berichtigt: Nur die drei Einsteller der Memory-Receiver gelten für alle Layouts, die Anzahl gehört zum Layout (auch in DESIGN.md).
- **Warum**: Die Layouts heißen seit 19.12. Def#1 bis Def#3; das Handbuch beschrieb noch die alten Namen und Vorgaben.

## 20.12.2026: Feinansicht mit Überschrift, Ref.-Pegel, Umfang und Aufteilung

- **Was**: Unter Einstellungen > Darstellung steht über „Hauptfenster“ eine eigene Überschrift „Feinansicht“ (fett wie „Bandscope“), darunter der Haken „Beim Abstimmen einblenden“ und drei Schieber: „Ref.-Pegel“ (−40 … +40 dB), „Umfang“ (20 … 120 dB) und „Aufteilung Spektrum | Wasserfall“ (15 … 85 %), Vorgaben 0 dB, 60 dB, 50 | 50 %. Keinem Layout zugeordnet, nie gesperrt. Keine neuen Tokens; vorhandene Komponente CtlSlider. DESIGN.md, Handbuch in sechs Sprachen (dabei auch den veralteten Satz „fest auf 0 dB und 60 dB“ bei den Memory-Receivern berichtigt).
- **Warum**: Wunsch des Nutzers, wie bei den Memory-Receivern.

## 20.12.2026: Feste Bildrate des großen Bandscope

- **Was**: Das Rig schickt bei jeder Abtastrate gleich viele Durchläufe pro Sekunde (rund 11,7); bei höherer Rate mittelt jeder Durchlauf mehr FFTs. Wasserfall und Farbnachführung laufen damit bei jeder Rate gleich schnell. Keine Änderung an Tokens oder Komponenten. DESIGN.md (Smoothing), Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers („Weg B auch bauen“), nach der Glättung nach Zeit.

## 20.12.2026: Smoothing im großen Bandscope nach Zeit statt pro Bild

- **Was**: Jeder Durchlauf trägt seine Dauer (`frame_s`); die Glättung rechnet ihren Anteil darauf um, Bezug 0,768 MS/s. Bei 1,344 MS/s zählt jedes der häufigeren Bilder weniger. Keine Änderung an Tokens, Farben oder Komponenten. DESIGN.md (Smoothing), Handbuch in sechs Sprachen.
- **Warum**: Meldung des Nutzers: bei 1,344 MS/s war das Spektrum unruhiger als bei 0,768 MS/s.

## 20.12.2026: Ref.-Pegel, Umfang und Aufteilung der Memory-Receiver einstellbar

- **Was**: Unter Einstellungen > Darstellung steht unten eine eigene Überschrift „Memory-Receiver“. Darunter folgen „Anzahl der Memory-Receiver“ und drei Schieber für die kleinen Bandscopes aller Empfänger: „Ref.-Pegel“ (−40 … +40 dB), „Umfang“ (20 … 120 dB) und „Aufteilung Spektrum | Wasserfall“ (15 … 85 %), Bereiche und Vorgaben wie in der Detailansicht. Sie gehören zu keinem Layout und sind nie gesperrt. Der Hinweis neben „Layout“ und die Warnzeile nennen jetzt die Standard-Layouts statt Layout 1/2 und „Grundform“. Keine neuen Tokens; vorhandene Komponenten HintRow und CtlSlider. DESIGN.md (Memory column), Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: bisher waren die Werte fest (0 dB, 60 dB, 38 %).

## 19.12.2026: Drei Standard-Layouts statt Layout 1 und Layout 2

- **Was**: Die Auswahl „Layout“ unter Darstellung > Hauptfenster beginnt mit „Layout StyXmtr Def#1“, „Def#2“ und „Def#3“ statt „Layout 1“ und „Layout 2“. Ihre Werte stehen fest im Programm (`Theme.standardLayouts`), gleich auf jeder Installation, und lassen sich nicht ändern oder löschen; zum Ändern legt man unter neuem Namen eine Kopie an. `ui/layoutBases` entfällt. Keine neuen Tokens oder Komponenten. DESIGN.md (Named layouts), Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: seine drei Layouts dieses Abends werden die neuen Standard-Layouts, Layout 1 und Layout 2 fallen weg.

## 19.12.2026: Einblendung „Memory-Receiver MRn aktiv!“ in doppelter Höhe

- **Was**: Die Einblendung mitten im Spektrum hat 48 statt 24 px. Neuer Schrift-Token `font.heldNotePx` (48) in `styleguide/tools/gen_tokens.py`, daraus tokens.json, tokens.css, tokens.h. Farbe `onScope.text` und Deckkraft 0,25 bleiben. DESIGN.md 3.6.
- **Warum**: Wunsch des Nutzers.

## 19.12.2026: Wasserfall-Mittelung ganz zurückgenommen

- **Was**: Detail, Fine-Tuning und Memory-Receiver zeigen im Wasserfall wieder jedes Bild einzeln, wie vor dem 18.12. `Trace.rowAverages`, `Theme.rowAveragesFor` und die Felder `if_decimation`/`audio_decimation` sind entfernt (Rücknahme von be4a3990 und 67095115). Keine neuen Tokens. DESIGN.md 5.7, Handbuch in sechs Sprachen.
- **Warum**: Entscheidung des Nutzers nach der Kopplung an den Teiler (0.8.1b14): lieber scharfe Zeilen als ruhiges Rauschen.

## 19.12.2026: Wasserfall-Mittelung in Detail und Feinansicht folgt dem Teiler

- **Was**: Detail und Fine-Tuning mitteln die Wasserfallzeilen nicht mehr fest über 4 Bilder, sondern nach dem Teiler der Feinabtastung: 4 Bilder bei Teiler 1, 2 bei Teiler 2, keine bei Teiler 4 (`Theme.rowAveragesFor`). Der Dienst meldet den Teiler je Hälfte als `if_decimation`/`audio_decimation`. Memory-Receiver bleiben bei 4. Keine neuen Tokens. DESIGN.md 5.7, Handbuch in sechs Sprachen.
- **Warum**: Meldung des Nutzers: Der VFO-Wasserfall in Detail wirkte gröber. Ursache war die Mittelung vom 18.12.: Bei kleinem Span dauert ein Bild schon bis 0,34 s, vier davon verschmierten CW und Tastflanken über mehr als eine halbe Sekunde.

## 19.12.2026: Feinansicht abschaltbar

- **Was**: Unter Einstellungen > Darstellung über „Hauptfenster“ die Zeile „Feinansicht“ mit dem Haken „Beim Abstimmen einblenden“, ab Werk gesetzt. Wie Sprache und Farbdesign nicht Teil eines Layouts und immer schaltbar (zuerst als Teil des Layouts gebaut, auf Wunsch des Nutzers gleich geändert). Vorhandene Komponenten (Label `dim`, CheckBox), keine neuen Tokens. DESIGN.md K11d, Handbuch 6.1 in sechs Sprachen.
- **Warum**: Wunsch des Nutzers.

## 19.12.2026: Layout 2 bei einer Neuinstallation

- **Was**: Eine neue Installation startet in Layout 2 (`ui/layout = 2` aus `applyNewInstallDefaults`). Vorhandene Installationen behalten ihr Layout. Keine neuen Tokens. DESIGN.md 4.1 und 4.2, Handbuch 4.5 in sechs Sprachen.
- **Warum**: Wunsch des Nutzers.

## 19.12.2026: User-Btn in Layout 1 wie in Layout 2

- **Was**: Die Grundformen „Layout 1“ und „Layout 2“ gelten beim Start wieder mit ihren festen Werten. Fehlt einer Grundform ein Wert, weil sie vor diesem Wert eingefroren wurde, gilt dessen Vorgabe. Für User-Btn sind das drei Spalten mit Empfang, Transmit und Audio. Keine neuen Tokens. DESIGN.md (Named layouts).
- **Warum**: Meldung des Nutzers: User-Btn sah in Layout 1 anders aus als in Layout 2. Layout 1 hatte noch die alte Vorgabe von vier Spalten und war gesperrt.

## 19.12.2026: Seitenleisten-Taste heißt „Roger beep“ oder „CW ID“

- **Was**: Die Taste neben VOX trägt den Namen der Art, die sie schaltet: „Roger beep“ beim Quindar-Ton, „CW ID“ bei der CW-ID, auch ausgeschaltet (zuletzt gewählte Art). VOX und sie teilen die Zeile in zwei gleich breite Spalten, damit der wechselnde Text nichts verschiebt. Keine neuen Tokens. DESIGN.md (CW ID); Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: die Taste soll wechseln, je nachdem ob Roger-Peep oder CW-ID aktiv ist.

## 19.12.2026: PTT-Taste nennt Roger-Peep und CW-ID

- **Was**: Nach dem Loslassen der PTT steht auf der Taste „PTT Roger-Peep“ oder „PTT CW-ID“, solange das Gerät den Nachlauf noch sendet, danach wieder „PTT“ (`transmit.pttTail`). Keine neuen Tokens. DESIGN.md K4; Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers, damit sich niemand wundert, warum nach dem Loslassen noch gesendet wird. Wortlaut vom Nutzer.

## 18.12.2026: Feinansicht fest 0 dB / 60 dB

- **Was**: Die Feinansicht (Fine-Tuning-Fenster) nimmt nicht mehr Ref.-Pegel und Umfang der Detailansicht (`ui/detail`), sondern fest 0 dB und 60 dB, wie die Memory-Receiver. Keine neuen Tokens. DESIGN.md K11d; Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: für das Fine-Tuning-Fenster fest Ref.-Pegel 0 und Umfang 60 dB.

## 18.12.2026: Ref.-Pegel bis +40 dB

- **Was**: Der Ref.-Pegel des großen Bandscopes reicht jetzt von −20 bis +40 dB (zuvor am selben Tag +30). Regler, Rig, rigctld `SCOPE_REF`, `contract/api.json`, Ziehen der S9-Linie. Keine neuen Tokens. DESIGN.md 6.3; Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: oben dieselbe Grenze wie die Ref.-Pegel in Detail VFO und NF (±40 dB).

## 18.12.2026: Memory-Receiver wieder fest 0 dB / 60 dB

- **Was**: Das kleine Bandscope der Memory-Receiver folgt nicht mehr Ref.-Pegel und Umfang des großen Bandscopes, sondern steht wieder fest auf 0 dB und 60 dB, wie die Grundwerte der Detailansicht. Die Höhe nach dem Fenster bleibt. Keine neuen Tokens. DESIGN.md K24; Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: die Anpassung an das große Bandscope zurücknehmen und hier fest Ref.-Pegel 0 und Umfang 60 dB nehmen.

## 18.12.2026: Ref.-Pegel bis +30 dB

- **Was**: Der Ref.-Pegel des großen Bandscopes reicht von −20 bis +30 dB statt ±20 (Regler, Rig, rigctld `SCOPE_REF`, `contract/api.json`). Keine neuen Tokens, Regler gleich breit. DESIGN.md 6.3; Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: Beim Ziehen der S9-Linie bleibt die Unterkante stehen, und der Platz über S9 soll klein werden dürfen, weil kaum eine Station S9+30 erreicht. Mit +20 dB war aus der Grundeinstellung bei S9+10 Schluss, jetzt reicht es bis an den oberen Rand.

## 18.12.2026: S9-Linie im großen Bandscope ziehen

- **Was**: Die S9-Linie im Spektrum des großen Bandscopes lässt sich greifen (4 px darüber und darunter, wie der Teiler 8 px). Darüber senkrechter Doppelpfeil und ein Hinweis im Zeiger-Tooltip. Ziehen spreizt die Skala: Der untere Rand bleibt, Ref.-Pegel und Umfang folgen so, dass S9 unter dem Zeiger liegt. Mit Umschalt wandert nur der Ref.-Pegel. Doppelklick auf die Linie: 0 dB und 60 dB. Ein Druck auf die Linie stimmt nicht ab. Während des Ziehens zeigt der Tooltip Ref.-Pegel und Umfang, Max Hold beginnt erst nach dem Loslassen neu. Der Regler „Umfang“ geht jetzt in 1-dB-Schritten statt 5. Keine neuen Tokens; vorhandener ToolTip und Cursor. DESIGN.md 6.3 und Pegelskala; Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: die Anzeige über die S9-Linie vertikal spreizen statt nur über die beiden Regler. Rauschboden fest, Umschalt zum Verschieben und Doppelklick zum Zurücksetzen hat er so freigegeben.

## 18.12.2026: Einblendung „Memory-Receiver MRx aktiv!“ auch aus dem Bereich User-Btn

- **Was**: Die Einblendung im Bandscope hing daran, dass die Spalte der Memory-Receiver aufgeklappt ist. War sie zugeklappt und hielt der Lautsprecher eines Empfängers im Bereich User-Btn den Ton, fehlte sie. Sie folgt jetzt `viewsWanted`: Spalte offen oder ein einzelnes Fenster im Bereich User-Btn. DESIGN.md K24.
- **Warum**: Fehlermeldung des Nutzers.

## 19.12.2026: CW-Peep heißt CW-ID

- **Was**: Die Funktion aus dem Eintrag darunter heißt jetzt CW-ID: Überschrift „CW-ID“, Knopf „CW ID“, Regler „ID-Pegel“, Tooltips, Handbuch in sechs Sprachen. Im Rig heißt die Art `cw_id` statt `cw`, die Schlüssel `cw_id_level`, `cw_id_text`, `cw_id_wpm`; rigctld `CW_ID_LEVEL`, MIDI „CW-ID-Pegel“. Keine neuen Tokens.
- **Warum**: Wunsch des Nutzers. Ein gesendetes Rufzeichen ist eine Kennung, kein Peep.

## 19.12.2026: CW-Peep im Bereich Audio

- **Was**: Rechts neben Roger-Peep eine dritte Spalte wie diese: Überschrift „CW-Peep“, Knopf „CW beep“, darunter ein eigener „Peep-Pegel“ (−60 … 0 dB, Vorgabe −10, je AF-Set). Nach dem Loslassen der PTT sendet StyXmtr das eigene Rufzeichen in Morse mit 650 Hz im WPM-Tempo der CW-Taste. Nur eine Art zugleich; der Knopf in der Seitenleiste schaltet die zuletzt gewählte. Ohne Rufzeichen und mit VOX gesperrt. Keine neuen Tokens. DESIGN.md K18, Handbuch in sechs Sprachen, rigctld `ROGER_PEEP` `cw` und `ROGER_CW_LEVEL`, MIDI „CW-Peep-Pegel“.
- **Warum**: Wunsch des Nutzers; Tonhöhe fest 650 Hz und eigener Pegel nach Rückfrage.

## 19.12.2026: S-Plot mit „Glätten“ und der Einheit S/N

- **Was**: Unter der Einheit eine Checkbox „Glätten“ (CtlCheck, `ui/smeter/smooth`, ab Werk aus): Der Plot zeigt einen nachlaufenden gleitenden Durchschnitt über 5, 10, 30 oder 60 s je nach Zeitraum 1, 5, 15 oder 60 min. Die Werte rechts bleiben ungeglättet. Neue Einheit „S/N“ zwischen dBµV und Beacon S/N: das S/N am VFO wie beim S/N-Instrument, Skala wie Beacon S/N. Jede Sekunde werden alle drei Werte aufgezeichnet, ein Wechsel der Einheit behält den Verlauf. Keine neuen Tokens. DESIGN.md 5.5, Handbuch 5.6 in sechs Sprachen, Übersetzungen.
- **Warum**: Wunsch des Nutzers, ein ruhigerer Plot und S/N als Plot; Vorschlag freigegeben.

## 19.12.2026: User-Btn ab Werk drei Spalten

- **Was**: Vorgabe für beide Layouts: drei Spalten, Empfang, Transmit, Audio (vorher fünf: Empfang, leer, Transmit, leer, Audio). Gespeicherte Auswahlen und Spaltenzahlen bleiben. Keine neuen Tokens. DESIGN.md 4.6 und K25, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers, Layout 1 wie Layout 2 mit drei Spalten; ab Werk für beide (nach Rückfrage).

## 19.12.2026: VFO-Beschriftung in fester Schrift

- **Was**: „VFO A“/„VFO B“ und „RX“/„TX“ an der großen Frequenzanzeige stehen jetzt in `Fonts.mono` (16 px, `dim`, wie bisher). In der festen Schrift sind A und B gleich breit, die Beschriftung beginnt immer an derselben Stelle. Keine neuen Tokens, `Fonts.mono` ist nach R10 erlaubt. DESIGN.md 3.6 und K12.
- **Warum**: Fehlermeldung des Nutzers zu 0.8.1b7: Die Ziffern standen fest, aber die Einblendung links davon sprang beim Wechsel zwischen VFO A und VFO B noch.

## 18.12.2026: Frequenzanzeige springt nicht mehr, im Split beim Senden TX

- **Was**: Die Plätze vor und hinter den Ziffern sind gleich breit (so breit wie „VFO A“ oder „VFO B“, je nachdem, was breiter ist, plus 8 px) und bleiben auch ohne Split reserviert. Die Ziffern stehen damit fest, wenn A, B oder Split wechseln. Beim Senden im Split zeigt die Anzeige den sendenden VFO mit seiner Frequenz und „TX“, die Ziffern stimmen dann nicht ab. Keine neuen Tokens. DESIGN.md K12, Handbuch 6.1 in sechs Sprachen.
- **Warum**: Fehlermeldung des Nutzers: Beim Umschalten zwischen VFO A und B sprang die Anzeige nach links und rechts, und beim Senden im Split blieb sie auf der Empfangsfrequenz.

## 18.12.2026: VFO A/B und RX an der großen Frequenzanzeige

- **Was**: Vor den Ziffern steht der aktive VFO („VFO A“ oder „VFO B“), bei Split dahinter „RX“, denn der angezeigte VFO empfängt und der andere sendet. 16 px `dim` auf der Grundlinie der Ziffern, 8 px Abstand, beides aus der vorhandenen Reihe. DESIGN.md K12 und 3.6, Handbuch 6.1 in sechs Sprachen.
- **Warum**: Wunsch des Nutzers, eine Zeile (nach Rückfrage).

## 18.12.2026: Panel-Reihe 1 mit „Nur ein Panel zugleich“

- **Was**: Über der Einstellung für Panel-Reihe 2 steht unter Einstellungen > Darstellung jetzt „Panel-Reihe 1: Nur ein Panel zugleich“. Mit Haken öffnet ein Knopf seine Anzeige und schließt die andere, ohne Haken stehen die Anzeigen untereinander (in Layout 2 jede so hoch wie ihr Inhalt, mit Überschrift). Ab Werk wie bisher: Layout 1 ohne, Layout 2 mit Haken. DESIGN.md 4.2, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers.

## 18.12.2026: „User“ heißt „User-Btn“

- **Was**: Die Überschrift des Bereichs hinter dem Knopf User-Btn (beide Layouts) sowie Knopf und Seitentitel der Einstellungsseite heißen „User-Btn“ statt „User“. DESIGN.md 4.x Seite User-Btn, K25, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers, ein Name für Knopf, Bereich und Einstellungen.

## 18.12.2026: Nur noch Gruppen und eine Tastenreihe

- **Was**: Die Auswahl „Aufteilung“ (Klassisch oder Gruppen) unter Einstellungen > Darstellung > Bedienspalte entfällt, die Spalten stehen immer in Gruppen mit Überschriften zum Zuklappen. Mit „Klassisch“ gehen die schlichte Überschrift „Instrumente“ und die Abstandsregeln der Halblücken. Ebenso entfällt „Aufbau der Memory-Receiver“ (MR oben oder Eine Tastenreihe): Jeder Empfänger hat nur noch die eine Tastenreihe MR1, VFO > MR, Lautsprecher, MR > VFO. `ui/sidebarStyle` und `ui/memoryRxLayout` werden nicht mehr gelesen. DESIGN.md 4.x Seite Darstellung, K11a, K11b, K24, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers.

## 18.12.2026: User-Btn ab Werk fünf Spalten

- **Was**: Vorgabe für beide Layouts: fünf Spalten, Empfang, leer, Transmit, leer, Audio (vorher vier: Instrumente, VFO, Empfang, Transmit). Gespeicherte Auswahlen bleiben. DESIGN.md 4.6, K25, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers.

## 18.12.2026: Fine-Tuning zeigt vom VFO an das Filter

- **Was**: Der Ausschnitt des Fine-Tuning-Fensters reicht vom VFO über das eingestellte Filter (FIL0 bis FIL3) bis zu dessen äußerer Kante: in USB 0 bis obere Kante, in LSB untere Kante bis 0, bei einem Filter auf beiden Seiten von Kante zu Kante. Ohne Filterangabe gelten die Ausschnitte je Betriebsart wie bisher. Die Anzeige oben links schreibt „0 … +2,80 kHz“. DESIGN.md K11d, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers.

## 18.12.2026: Bandscopes der Memory-Receiver wieder fest 85 px hoch

- **Was**: Das kleine Bandscope eines Memory-Receivers ist fest 85 px hoch, in der Spalte und im Bereich User-Btn. Die Aufteilung nach der Fensterhöhe (mindestens 40 px) entfällt; passen die Empfänger nicht, rollt die Spalte mit der Seite. DESIGN.md K24, K25, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers.

## 18.12.2026: User-Btn mit 1 bis 5 Spalten und einzelnen Memory-Receivern

- **Was**: Settings > User hat „Anzahl der Spalten“ (1 bis 5, ab Werk 4, je Layout); Bereich und Auswahlfelder folgen ihr, eine ausgeblendete Spalte behält ihre Wahl. Statt der Gruppe Memory-Receiver stehen die Empfänger einzeln zur Wahl („Memory-Receiver MR1“ …), so viele, wie unter Darstellung gezeigt werden. Dafür ist ein Empfänger ein eigener Baustein (`MemoryRxWindow.qml`). Nebenbei behoben: Nach dem Ändern der Empfängerzahl konnten die Fenster der Memory-Spalte übereinander liegen; die Spalte baut jetzt immer alle acht und blendet die übrigen aus. DESIGN.md 4.6, K24, K25, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: Spaltenzahl frei wählen und einzelne Empfänger in den User-Bereich legen. Den Fehler in der Spalte zeigte der neue Test.

## 18.12.2026: Clock Local und Clock UTC statt Clock

- **Was**: Die Gruppe „Clock“ ist zweigeteilt: „Clock Local“ zeigt immer die Ortszeit, „Clock UTC“ immer UTC. Beide stehen in den Listen „Reihenfolge linke Spalte“ und „Reihenfolge rechte Spalte“ und im User-Btn, auch gleichzeitig. Die Zeile „Datum und Uhrzeit“ unter Darstellung entfällt. Ein gespeichertes „clock“ wird zur Uhr der damals gewählten Zone. DESIGN.md K11b und K11e, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers (#6): beide Zeiten auf einen Blick, ohne Umweg über die Einstellung.

## 18.12.2026: Wasserfall von Detail, Fine-Tuning und Memory-Receivern gemittelt

- **Was**: Die Wasserfälle dieser drei Ansichten mitteln jede Zeile als Leistungsmittel über die letzten 4 Bilder (`Trace.rowAverages`). Die Streuung des Rauschens sinkt von etwa 5 auf gut 2 dB, wie beim großen Bandscope (8 FFTs gemittelt). Kurve, Farben, Levels und Detail-Daten bleiben unverändert, der Baken-Wasserfall auch. DESIGN.md 5.7, Handbuch in sechs Sprachen.
- **Warum**: Meldung des Nutzers: Bei gleichen Einstellungen war der Rauschteppich dieser Wasserfälle gesprenkelt und heller als im großen Bandscope. Ursache: ein einzelnes, ungemitteltes Bild aus der Detail-Rechnung gegen ein über 8 FFTs gemitteltes Spektrum. Gemittelt wird in der Anzeige, weil die Detail-Daten an den Referenzdaten des Vorgängers geprüft werden.

## 18.12.2026: Eigene Layouts unter eigenem Namen

- **Was**: Die Auswahl „Layout“ unter Darstellung > Hauptfenster zeigt die Grundformen „Layout 1“ und „Layout 2“ und danach die eigenen Layouts. Darunter eine Zeile wie bei den Equalizer-Presets: Namensfeld 200 breit, „Speichern“, „Löschen“. Ein Layout umfasst alles auf der Seite Darstellung außer Sprache und Farbdesign, dazu die Spalten von User-Btn. Die Grundformen sind beim ersten Start mit dem bisherigen Stand eingefroren; solange eine davon gilt, sind die Bedienelemente der Seite und der Seite User gesperrt, mit Warnzeile in `warn`. Ein eigenes Layout merkt sich jede Änderung sofort. Beim Start gilt das Layout vom Beenden. Nur vorhandene Bausteine (HintRow, ComboBox, TextField, Button), keine neuen Tokens. DESIGN.md 4.6; Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: Einstellungen der Darstellung unter eigenem Namen speichern und mit dem zuletzt aktiven Layout starten. Grundformen fest und gesperrt, Sprache und Farbdesign global, Kopieren und Speichern wie bei den Presets des Equalizers: so hat er es entschieden.

## 18.12.2026: Taste „User-Btn“ mit vier frei belegbaren Spalten

- **Was**: Panel-Reihe 2 bekommt in beiden Layouts die Taste „User-Btn“ (zwischen Tune und Voice-Keyer, neues Icon `user`: Rechteck mit vier Spalten). Sie klappt den Bereich „User“ auf: vier gleich breite Spalten nebeneinander, Abstand 12, je eine Gruppe der linken und rechten Spalte. Neue Einstellungsseite „User“ (Seite 12) mit „Spalte“ 1 bis 4, je eine ComboBox 200 breit wie die Plätze auf der Seite Darstellung; dieselbe Gruppe in mehreren Spalten erlaubt, die Memory-Receiver nicht. Gespeichert je Layout in `ui/userColumns1/2`, ab Werk Instrumente, VFO, Empfang, Transmit. Neuer Baustein K25, nur vorhandene Tokens. DESIGN.md 3.10, 4.6, K5, K25; Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: ein zusätzlicher Bereich, dessen vier Spalten er selbst aus den Funktionen der linken und rechten Bedienseite belegt, auch doppelt. Die Auswahl unter einer eigenen Seite „User“ hat er so gewählt. Die Memory-Receiver fehlen, weil ihr einziges Objekt nur an einem Platz stehen kann.

## 18.12.2026: Memory-Receiver: Pegel vom großen Bandscope, Höhe nach dem Fenster

- **Was**: Das kleine Bandscope jedes Memory-Receivers nimmt Ref.-Pegel und Umfang vom großen Bandscope (`scope_ref`, `scope_range`) statt fest 0 und 60 dB, abgebildet wie in der Detailansicht. Farben, Glättung und Levels kamen schon von dort. Die Höhe ist nicht mehr fest 90: Jeder angezeigte Receiver bekommt den gleichen Anteil der sichtbaren Höhe der Spalte (ohne die Gruppen darüber und darunter), das Bandscope nimmt, was Tasten, Zeile und Linie übrig lassen, mindestens 40; dann rollt die Spalte mit der Seite. In „Eine Tastenreihe“ gewinnt das Bandscope die eingesparte Tastenzeile. Keine neuen Tokens. DESIGN.md K24, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: Die Memory-Receiver sollen dem großen Bandscope bei Ref.-Pegel, Umfang und den Bandscope-Einstellungen folgen, und ihre Höhe soll sich anteilig an die Fensterhöhe anpassen.

## 18.12.2026: Eingeschaltete Tasten nur noch mit blauem Rahmen

- **Was**: AF Mute, Mic Mute, VOX, Roger beep, Auto notch und die Squelch-Auswahl zeigen „an“ nicht mehr mit gefüllter Fläche `buttonOn` und weißer Schrift, sondern wie VFO A mit dem blauen Rahmen (`checked` + `highlighted`, Fläche `btn_checked_highlighted_fill`, Rahmen `highlightedOutline`). Die Squelch-Auswahl ist eine ComboBox ohne eigenes `highlighted`; ein `Binding` setzt es an ihrem ButtonPanel, sie zeigt dann Verlauf `btn_highlighted_*` mit blauem Rahmen. Einzige Ausnahme bleibt die PTT (K4). `buttonOn` ist damit ungenutzt (Reserve). SgToggleButton und Galerie angepasst; die Galeriebilder sind noch die alten. DESIGN.md 3.1, K3, R4; APPLY.md.
- **Warum**: Wunsch des Nutzers: Alle anderen aktiven Tasten hatten nur einen blauen Rahmen, die sechs fielen aus der Reihe. Die ganze Oberfläche soll einheitlich den Rahmen zeigen, die PTT bleibt wie sie ist.

## 18.12.2026: Detail: Ref.-Pegel vor Umfang

- **Was**: Unter beiden Hälften der Detailansicht (VFO und NF) steht „Ref.-Pegel“ jetzt vor „Umfang“, in derselben Reihenfolge wie über dem großen Bandscope. Breiten und Bereiche der Regler bleiben, keine neuen Tokens. DESIGN.md 5.7, Handbuch in sechs Sprachen.
- **Warum**: Wunsch des Nutzers: Die Regler sollen genauso liegen wie beim großen Bandscope.

## 18.12.2026: Fehlermeldungen zum Schlüssel übersetzt

- **Was**: Die Meldungen bei einem falschen Schlüssel (beschädigt, falsche Unterschrift, unvollständig, LogRunner-Schlüssel, andere Anwendung, anderes Rufzeichen, nicht speicherbar) erscheinen jetzt in der Sprache der Oberfläche. Die kurzen Texte sind ganze Sätze geworden („Der Schlüssel ist beschädigt.“ statt „Schlüssel ist beschädigt“). Nebenbei übersetzt: die beiden Meldungen der USB-Relais-Prüfung, die bisher nie in die Übersetzung kamen. Aussehen unverändert.
- **Warum**: Wunsch des Nutzers: Die Meldungen kamen aus dem C++-Teil und standen auch in der englischen Oberfläche auf Deutsch.

## 18.12.2026: Rückmeldung nach „Übernehmen“ des Schlüssels

- **Was**: Nach „Übernehmen“ steht unter dem Schlüsselfeld immer eine Zeile. Ein falscher Schlüssel bringt wie bisher den Grund in `warn`. Ein angenommener leert das Feld und meldet „Schlüssel angenommen. Registriert für <Rufzeichen> (<Name>).“ in `good`. Im Startfenster ersetzt derselbe Satz die Schlüsselzeile, und das Fenster bleibt offen, bis man „Weiter“ klickt. Neuer Text in fünf Übersetzungen, nur vorhandene Farben. DESIGN.md Seite Registrierung.
- **Warum**: Meldung von Anwendern: Nach „Übernehmen“ sahen sie nicht, ob der Schlüssel angenommen wurde. In den Einstellungen wurde nur das Feld leer, das Startfenster verschwand kommentarlos.

## 17.12.2026: Linke und rechte Spalte mit je sieben frei belegbaren Plätzen

- **Was**: Beide Spalten neben dem Wasserfall haben je sieben Plätze, in beiden Layouts, jedes Layout für sich. Einstellungen > Darstellung > Bedienspalte bekommt „Reihenfolge linke Spalte“ über „Reihenfolge rechte Spalte“; jede Liste bietet „–“ (leer), Instrumente, Instrumente RX, Instrumente TX, Instrumente Status, Band/Mode, Empfang, VFO, Audio, Transmit, Panel-Reihe 1 und 2 (nur Layout 1), Clock, Rufzeichen und Memory-Receiver. In einer Spalte tauscht eine schon vergebene Gruppe den Platz, über beide Spalten darf eine Gruppe doppelt stehen, die Memory-Receiver nur einmal. Neuer Baustein CallsignDisplay (K11f, 24 px wie die Uhrzeit). Instruments bekommt `part`. Der Haken „In der Bedienspalte zeigen“ der Uhr fällt weg, Clock ist eine Auswahl wie die anderen. Die Taste links über dem Bandscope klappt die ganze linke Spalte (Tooltip „Linke Spalte einklappen“). Ab Werk: rechts die ersten sieben Gruppen der alten Reihenfolge, links Memory-Receiver und in Layout 1 Panel-Reihe 2. Nur vorhandene Tokens. DESIGN.md K11e, K11f, K11b, K24, Seite Darstellung.
- **Warum**: Wunsch des Nutzers. Eine Gruppe in beiden Spalten wollte er ausdrücklich; die Memory-Receiver nur einmal, weil zwei Listen sich um die Hilfsempfänger des Geräts streiten würden (vom Nutzer bestätigt). Sieben Plätze je Spalte hat er so gewählt.

## 17.12.2026: Darstellung neu geordnet, Hauptfenster über Bedienspalte

- **Was**: Auf der Seite Darstellung steht die Gruppe „Hauptfenster“ jetzt über „Bedienspalte“ und enthält nur noch „Layout“. „Vollbild“ und „Panel-Reihe 2“ stehen unter „Bedienspalte“, direkt nach „Trägheit der Pegelanzeigen“ und vor „Datum und Uhrzeit“. „Reihenfolge“ heißt „Reihenfolge rechte Spalte“ (fünf Übersetzungen). Keine neuen Bausteine oder Tokens. DESIGN.md (Seite Darstellung, Clock).
- **Warum**: Wunsch des Nutzers: Das Layout betrifft das ganze Hauptfenster, nicht die Bedienspalte. Vollbild und Panel-Reihe 2 gehören zur Bedienspalte. Die neue Bezeichnung bereitet die „Reihenfolge linke Spalte“ vor.

## 17.12.2026: S-Plot und Baken-Sync.-Offset folgen dem Bandscope-Farbschema ganz

- **Was**: Der S-Plot zeichnet die Fläche unter der Kurve jetzt so, wie das gewählte Farbschema unter Bandscope > Colors sie für das Spektrum vorgibt: nur Linie (Def#1), gleichmäßig mit Deckkraft 0,45 (Def#2) oder als Verlauf 0,70 → 0,22 (Def#3, eigene Schemata nach ihrem Feld `fill`). Bisher war es immer der Verlauf. Der Offset-Plot unter Baken-Sync. zeichnet jetzt ebenso im Spektrumstil: Grund `scopeBackground`, Kurve und Füllart des Schemas (bisher `plotScopeArea` und `plotCurve`/`plotArea`). Nur vorhandene Werte, keine neuen Tokens. DESIGN.md 5.5.
- **Warum**: Wunsch des Nutzers: Beide Plots sollen aussehen wie das Bandscope im gewählten Schema, auch bei Linie, gefüllt oder Verlauf.

## 17.12.2026: Mehr Luft über Verbinden/Trennen

- **Was**: Unter Einstellungen > TRX-Steuerung steht die Taste Verbinden/Trennen jetzt 12 px unter dem Feld „Schlüssel“ (bzw. unter dem Hinweis darunter) statt 6 px. Wert aus der Reihe in DESIGN.md 3.7, keine neuen Tokens.
- **Warum**: Wunsch des Nutzers: Die Taste klebte zu dicht an den Eingabefeldern, die Aktion soll sich von ihnen absetzen.

## 17.12.2026: LNB-Feld mit sechs Nachkommastellen

- **Was**: Das Feld für den QO-100-LNB unter TRX-Steuerung > Bänder und Konverter nimmt jetzt bis zu sechs Nachkommastellen (MHz auf 1 Hz) statt drei. Aussehen unverändert.
- **Warum**: Wunsch des Nutzers: Der gemessene LNB-Wert (z. B. 9749,976118 MHz) soll sich genau eintragen lassen.

## 17.12.2026: Hinweis im Spektrum, wenn ein Memory-Receiver den Ton hält

- **Was**: Solange die Lautsprechertaste eines Memory-Receivers dessen Ton hält und er zu hören ist, steht in der Mitte des Spektrums „Memory-Receiver MR1 aktiv!“ mit seinem Namen (englisch „… active!“). 24 px normal in `onScope.text`, Deckkraft 0,25 (neues Token `opacity.scopeHeldNote`, 75 % transparent), über der Kurve. Nur mit dem Zeiger auf einem Empfänger erscheint er nicht. DESIGN.md 3.6, 3.9 und K24 (Audio).
- **Warum**: Wunsch des Nutzers: Man soll sehen, dass der Ton vom Memory-Receiver kommt und nicht von der eingestellten Frequenz auf VFO A oder B.

## 17.12.2026: Feintuning-Fenster in SSB mit 250 Hz Rand

- **Was**: In USB und USB-D reicht das Feintuning-Fenster jetzt von 250 Hz unter dem Träger bis 1750 Hz darüber (vorher 500 bis 1500 Hz), in LSB und LSB-D spiegelbildlich. Oben links steht „−0,25 … +1,75 kHz“. Die Breite bleibt 2 kHz. DESIGN.md K11d, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers: Unter dem Träger reicht ein schmaler Rand, die gewonnenen 250 Hz gehören auf die Seite des Durchlassbereichs.

## 17.12.2026: Erklärungstexte im Einstellungsfenster gekürzt

- **Was**: 74 von 77 Texten des Einstellungsfensters sind neu und kürzer: die Erklärungen rechts neben den Einstellungen, die roten Warnungen, die Seitentexte (Registrierung, Über, Fehlerbericht, Konsole) und die Meldungen der Update-Suche. Der Nutzer hat sie auf Deutsch überarbeitet, die fünf Übersetzungen sind daraus neu entstanden. Platzhalter wie %1 sind erhalten. Aufbau, Farben und Schriftgrößen bleiben, die Handbücher erklären weiter ausführlich.
- **Warum**: Wunsch des Nutzers: Die Erklärungen waren zu lang für einen schnellen Blick.

## 17.12.2026: TRX-Steuerung in zwei Gruppen, linke Spalte bleibt in ihrer Breite

- **Was**: Die Seite TRX-Steuerung hat unter der Verbindung zwei Gruppen mit Überschrift in 13 px fett (wie der Seitentitel, topPadding 16). „Pluto“ fasst zusammen, was StyXmtr im Gerät selbst einstellt: Taktkorrektur, Abtastrate, Höchstleistung, 2R2T-Modus, Empfang kalibrieren, Sendepuffer. „StyXmtr“ enthält den Rest in der bisherigen Reihenfolge. Außerdem bleibt die linke Spalte jeder HintRow in ihren 380 px: Die Zustandszeile der Taktkorrektur bricht um, die Adressfelder der Verbindung sind 267 statt 375 breit, und unter Schnittstellen füllen Adresse und Schlüssel nur den Rest der Spalte. Keine neuen Tokens. DESIGN.md (Schriftgrößen, Einstellungsseiten), die sechs Handbücher.
- **Warum**: Wunsch des Nutzers: Die Zustandszeile und die langen Felder schoben die Erklärung nach rechts aus der Flucht. Und auf einen Blick soll sichtbar sein, welche Einstellungen den Pluto selbst betreffen.

## 17.12.2026: Taktkorrektur unter TRX-Steuerung

- **Was**: Unter der Offset-Kompensation steht der neue Block „Taktkorrektur“: ein Zahlenfeld in ppm (120 breit, rechtsbündig wie die Offsets, −100 bis +100, drei Nachkommastellen), daneben „ppm“ in `dim` und der Haken „Beim Verbinden anwenden“. Darunter eine Zustandszeile in 12 px, `dim`: „im Pluto: … Hz, … ppm gegen … MHz“, mit Zusatz „bleibt, bis der Pluto stromlos ist“. In `warn` steht sie, solange ein Wert auf das Schreiben wartet, der interne Takt mehr als 100 ppm daneben liegt (Senden gesperrt) oder eine externe Referenz korrigiert ist. Nur vorhandene Bausteine (TextField, CheckBox, HintRow, Label), keine neuen Tokens. DESIGN.md (TextField, Lage des 2R2T-Modus bei ComboBox), die sechs Handbücher.
- **Warum**: Wunsch des Nutzers: Der Pluto behält eine Taktkorrektur, die ein anderes Programm geschrieben hat, bis er stromlos ist. StyXmtr soll sie anzeigen, ändern und auf Wunsch bei jedem Verbinden selbst schreiben.

## 17.12.2026: Feintuning-Fenster folgt dem Seitenband

- **Was**: In USB und USB-D zeigt das Feintuning-Fenster 500 Hz unter dem Träger bis 1500 Hz darüber, in LSB und LSB-D das Spiegelbild. Der Träger steht damit nahe am Rand, den Rest füllt der Durchlassbereich. Oben links steht dann „−0,50 … +1,50 kHz“ statt „±1,50 kHz“. Ein Klick stimmt auf die Stelle unter dem Mauszeiger ab. CW (±0,25 kHz), AM und N-FM (±3,25 kHz) und RADE (±1,5 kHz) bleiben, WFM hat weiter kein Feintuning-Fenster. DESIGN.md K11d, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers: Bei SSB lag die Hälfte des Fensters auf der falschen Seite des Trägers, wo es nichts zu hören gibt.

## 17.12.2026: Anzahl und Aufbau der Memory-Receiver einstellbar

- **Was**: Ganz unten auf der Seite Einstellungen > Darstellung stehen zwei neue Auswahlen. „Anzahl der Memory-Receiver“ (1 bis 8, ab Werk 8, 120 breit wie „Zeilen für DX-Spots“) legt fest, wie viele Empfänger die Memory-Spalte zeigt, immer ab MR1. Ausgeblendete Empfänger werden am Gerät geschlossen, behalten aber Frequenz und Einstellungen und öffnen wieder, sobald sie zu sehen sind. „Aufbau der Memory-Receiver“ (200 breit) wählt zwischen „MR oben“ (wie bisher) und „Eine Tastenreihe“: Dort steht MR1 links in der Reihe „MR1 | VFO > MR | Lautsprecher | MR > VFO“, gestreckt 3 : 4 : 2 : 4, darüber Frequenzzeile und Bandscope. Das spart je Empfänger eine Tastenzeile. DESIGN.md 4.6, K24, 6.7, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers: Wer weniger Empfänger braucht, soll die Spalte kürzer halten können. Den Aufbau mit einer Tastenreihe hat er sich als Entwurf angesehen und will zwischen beiden umschalten können.

## 16.12.2026: Memory-Spalte rollt mit dem Hauptfenster

- **Was**: Die Memory-Spalte hat keine eigene Scrollbar mehr. Sie ist jetzt die erste Spalte der Seite und rollt mit der vertikalen Scrollbar des Hauptfensters, wie die Mitte und die rechte Spalte. Sie bleibt 280 breit. Die Frequenzzeile zieht ihren Anteil von ihrem Platz ab und bricht deshalb bei derselben Breite der Mitte um wie bisher; sonst blieb sie einzeilig und schob die rechte Spalte unter die Scrollbar. Die Handbuchfotos des Hauptfensters sind mit 1280 + 297 px Breite neu aufgenommen. DESIGN.md 4.1, K24, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers: Die linke Seite soll sich verhalten wie Mitte und rechte Seite.

## 16.12.2026: MR > VFO gibt den Ton an den Hauptempfang

- **Was**: Ein Klick auf „MR > VFO“ schaltet den Lautsprecher zurück auf den Hauptempfang. Ein festgehaltener Empfänger wird freigegeben, und der Mauszeiger, der noch über dem Empfänger steht, zählt erst wieder, wenn er ihn verlassen hat und zurückkommt. DESIGN.md K24, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers: Nach der Übernahme auf den VFO soll der Ton aus dem Hauptfenster kommen.

## 16.12.2026: Reihenfolge der Tasten unter den Memory-Receivern

- **Was**: Die Reihe unter jedem Memory-Receiver lautet jetzt „VFO > MR | Lautsprecher | MR > VFO“, vorher „MR > VFO | VFO > MR | Lautsprecher“. Breiten und Abstände bleiben. DESIGN.md K24, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers.

## 16.12.2026: Lautsprechertaste statt AF bei den Memory-Receivern

- **Was**: Die dritte Taste unter jedem Memory-Receiver zeigt nur noch das Lautsprechersymbol (16 × 16, `display: IconOnly`), ohne den Text „AF“. Grün, solange der Empfänger zu hören ist, sonst in der Tastentextfarbe; Tooltip und Verhalten bleiben. DESIGN.md 3.10, K24, 6.3, 6.8, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers: Das Symbol allein reicht.

## 16.12.2026: Unterstützung auf der Seite Registrierung

- **Was**: Unter „Registrieren (Website)“ steht der Abschnitt „Unterstützung“: Überschrift fett `text` mit 8 Abstand oben wie die Zwischenüberschriften der Einstellungen, ein Satz in `text`, die Tasten „Kaffee spendieren (Ko-fi)“ und „Über PayPal unterstützen“ (Abstand 6) und darunter beide Adressen im Klartext in `dim`. Die Adressen stehen fest im Dialog (`supportUrls`) und gehen im Browser des Systems auf. DESIGN.md 4.6, die sechs Handbücher (Kapitel 11).
- **Warum**: Wunsch des Nutzers: Im Programm fehlte ein Hinweis, wie man das Projekt finanziell unterstützen kann. Vorbild ist der Abschnitt in LogRunner.

## 16.12.2026: Memory-Receiver MR1 bis MR8, getrennt von den Memory-Tasten

- **Was**: Die linke Spalte zeigt unter „Memory-Receiver“ immer alle acht Empfänger MR1 bis MR8 mit eigenem Speicher. Je Empfänger oben eine Taste „MR1“ über die ganze Breite (Klick schaltet an/aus, lang drücken leert), darunter Frequenz, Betriebsart, Filter und S-Wert, das kleine Bandscope (90 px, nur wenn an) und die Reihe „MR > VFO | VFO > MR | AF“. Auf AF steht der Lautsprecher jetzt immer, grün, solange der Empfänger zu hören ist. Die Liste rollt, wenn sie nicht passt. Der Teil „Memory“ in der linken Spalte ist weg, ebenso der Rechtsklick auf Memory-Tasten und Memory-Marken. Der Bereich Memory rechts bleibt, − geht weiter bis 8. DESIGN.md K24, 3.10, 6.3, 6.7, 6.8, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers: Memory und Memory-Receiver sollen getrennt voneinander arbeiten, die Beschriftung MR statt M.

## 16.12.2026: Lautsprecher auf der Taste AF der Memory-Fenster

- **Was**: Das Lautsprechersymbol in `good` zeigt das gehörte Memory-Fenster jetzt auf seiner Taste AF, vor „AF“. Vorher stand es vorn im Titel vor „M x“, mit freigehaltenem Platz auf den anderen Fenstern. DESIGN.md 3.10, K24, 6.3, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers: Dort passt es besser, AF ist die Taste für den Ton.

## 16.12.2026: Mit − bis auf 8 Memory-Tasten

- **Was**: Die Taste − verringert die Zahl der Memory-Tasten bis auf 8 statt bis auf 10, im Bereich Memory wie in der linken Spalte. Die Obergrenze bleibt 50, ab Werk bleiben es 10. DESIGN.md K24, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers.

## 16.12.2026: Memory-Spalte: Klappschalter wie die Gruppen rechts, Set bis − in einer Reihe

- **Was**: Der Kopf „Memory-Receiver“ steht auf der Höhe des ersten Gruppenkopfs der Bedienspalte (mit Gruppen gleiche Höhe und gleiches y; in „Klassisch“ mittig zur Überschrift „Instrumente“), vorher 8 px unter der Fensterkante. DESIGN.md 4.1.
- **Was**: Set, Clr, + und − stehen in der linken Spalte in einer Reihe, alle vier gleich breit über die Breite der Spalte, Abstand 6 wie die Tasten unter den Fenstern. Vorher standen Set | Clr über + | −. Der Bereich Memory rechts bleibt, wie er ist.
- **Was**: „Memory-Receiver“ und „Memory“ in der linken Spalte nutzen jetzt den Gruppenkopf der Bedienspalte (GroupToggle): 12 px fett in `dim`, so hoch wie eine Taste. Vorher waren es Abschnittsköpfe mit 13 px in der Tastenschriftfarbe. Der Hinweis ohne offenes Fenster steht bündig unter dem Kopf. DESIGN.md K24.
- **Warum**: Wunsch des Nutzers. Die Köpfe sahen außerdem anders und deutlich dunkler aus als rechts.

## 16.12.2026: Linke Memory-Spalte mit Memory-Receiver und Memory-Tasten

- **Was**: Die linke Spalte ist immer da und hat zwei Teile mit eigenem Klappschalter wie bei einem Abschnitt: „Memory-Receiver“ mit den Memory-Fenstern und darunter „Memory“ mit Set | Clr, + | − und den Tasten M1 … Mn untereinander, die bei vielen Tasten scrollen. Die Tasten verhalten sich wie im Bereich Memory und teilen dessen Speicher, der Bereich Memory bleibt. Unter jedem Fenster stehen M > VFO, VFO > M und AF. AF hält den Ton des Fensters, das ersetzt den Klick ins Spektrum; der Titel ist nicht mehr anklickbar. Ohne offenes Fenster steht ein Hinweis unter „Memory-Receiver“. Solange die Spalte ausgeklappt ist, ist das Fenster 297 px breiter (Start 1577, Mindestbreite 1437), damit die Seite ihre Breite behält; der Klappknopf über dem Bandscope ist immer da. DESIGN.md 2, 3.7, 4.1, 4.5, K24, 6.3, 6.7, 11.17, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers. Ohne die Mindestbreite hätte die Spalte bei 1280 px der Seite nur 983 px gelassen: Bedienspalte aus dem Fenster, Detail-Wasserfälle untereinander. Der Nutzer hat sich für das mitwachsende Fenster entschieden.

## 16.12.2026: Bis zu acht Memory-Fenster, je 150 px hoch

- **Was**: Die Spalte nimmt bis zu acht Memory-Fenster auf statt vier, ein neuntes ersetzt das zuerst geöffnete. Jedes Fenster ist 150 px hoch statt ein Viertel der Spalte. Passen die offenen nicht hinein, teilen sie sich die Spalte zu gleichen Teilen. Rig und Attrappe haben dafür acht Nebenempfänger (`aux_open` slot 0 bis 7). DESIGN.md K24, die sechs Handbücher.
- **Warum**: Wunsch des Nutzers.

## 16.12.2026: Kürzere Tooltips

- **Was**: 68 Tooltips im Hauptfenster, in den Bereichen und in den Einstellungen sind kürzer, meist ein Stichwort mit Einzelheiten in Klammern („PTT (^)“, „VOX-Schwelle“, „Update verfügbar (Klick)“). Englisch, Spanisch, Französisch, Italienisch und Portugiesisch folgen den neuen deutschen Texten. Die Auswahl SQL nennt in den Übersetzungen die Einträge so, wie sie im Menü stehen (SQL-Level, SQL-Level&Voice). DESIGN.md 6.5 und die drei Stellen, die Tooltips wörtlich zitieren (Own TX, Titel der Memory-Fenster, PTT); Bedienelement-Matrix und Control-Matrix.
- **Warum**: Wunsch des Nutzers. Er hat alle Tooltips in einer Tabelle durchgesehen und die deutschen Texte selbst gekürzt. Die ausführlichen Erklärungen stehen weiter im Handbuch.

## 16.12.2026: S-Meter statt S/N in den Memory-Fenstern

- **Was**: Im Titel der Memory-Fenster steht das S-Meter des Fensters („S7“, „S9+10“) in `dim` statt „S/N 14 dB“. Es misst wie das S-Meter des Hauptempfangs, nur im Filter des Fensters, und fehlt ohne S9-Bezug. DESIGN.md K24.
- **Warum**: Wunsch des Nutzers. Das S/N fand bei breiten Signalen wie der mittleren Bake keinen Rauschbezug und zeigte dann rund 0 dB.

## 16.12.2026: Lautsprecher vorn im Titel der Memory-Fenster

- **Was**: Das Symbol `audio` steht jetzt ganz links im Titel, vor „M x“, statt zwischen S/N und „×“. Auf den stummen Fenstern bleibt sein Platz frei (Deckkraft 0). DESIGN.md K24.
- **Warum**: Wunsch des Nutzers. Vorn fällt sofort auf, welches Fenster spielt. Der freie Platz sorgt dafür, dass die Titel nicht springen, wenn der Ton zu einem anderen Fenster wechselt.

## 16.12.2026: Soundkarten im laufenden Betrieb

- **Was**: Wird eine Soundkarte an- oder abgesteckt, steht in der Statuszeile 8 s lang „Audiogerät abgezogen: …“ oder „Audiogerät angesteckt: …“, an der Stelle der Fehlermeldung und in deren Farbe `warnStrong`. Gemeldet werden nur die Soundkarten der beiden AF-Sets und die gerade offenen. DESIGN.md K14.
- **Warum**: Wunsch des Nutzers: StyXmtr soll Ab- und Anstecken ohne Neustart mitbekommen. Die Meldung sagt, warum der Ton gerade woanders herkommt oder Senden gesperrt ist.

## 16.12.2026: Lautsprecher statt „♪“ in den Memory-Fenstern

- **Was**: Das gehörte Memory-Fenster zeigt im Titel das vorhandene Symbol `audio` (Lautsprecher mit zwei Schallbögen) in 16 × 16 und `good` statt des Zeichens „♪“. Die stummen Fenster zeigen dort nichts. Erste Verwendung eines Symbols außerhalb einer Taste, darum nicht in `palette.buttonText`, sondern in `good`. Kein neues Symbol. DESIGN.md 3.10, K24, 6.3.
- **Warum**: Wunsch des Nutzers, nach einem Vorbild mit Lautsprecher im Kreis. Den Kreis lassen wir weg, weil der Lautsprecher bei 16 px darin zu klein würde. Ein roter, durchgestrichener Lautsprecher für die stummen Fenster entfällt, denn `bad` steht für Fehler und Senden.

## 16.12.2026: Tonzeichen der Memory-Fenster rechts vom S/N

- **Was**: In der Titelzeile eines Memory-Fensters steht „♪“ jetzt rechts vom S/N, direkt vor „×“. DESIGN.md K24.
- **Warum**: Wunsch des Nutzers: Das Tonzeichen soll nicht seitlich springen, wenn sich der S/N-Wert und damit seine Breite ändert.

## 16.12.2026: Marken BC und EC statt weißer Striche

- **Was**: Broadcast (10489,855 MHz) und Emergency (10489,860 MHz) stehen auf QO-100 als feste Marken „BC“ und „EC“ in `good` über dem Wasserfall, wie „FreeDV“, mit gestrichelter Linie. Der Tooltip zeigt die Frequenz und „Broadcast“ bzw. „Emergency“, ein Klick stimmt dorthin ab. Die beiden weißen Striche (`text`) im Bandplan-Streifen entfallen. DESIGN.md 3.1, 3.4, 3.6, K15, K16, 5.4.
- **Warum**: Wunsch des Nutzers: Marken „wie FreeDV“, „die beiden weißen Striche in der Bandmap können damit entfallen“.

## 16.12.2026: Klapptaste der Memory-Empfangsfenster

- **Was**: Links über dem Bandscope steht eine Klapptaste „<“/„>“, das Spiegelbild der Taste der Bedienspalte (K11c), solange mindestens ein Memory-Fenster offen ist. Eingeklappt verschwinden Spalte und Linie, die Nebenempfänger laufen weiter, ihr Spektrum wird nicht mehr abgefragt, und zu hören ist der Hauptempfang. Ein Rechtsklick, der ein Fenster öffnet, klappt die Spalte wieder aus. Die Spot-Leiste hält links Platz für die Taste frei (`leftReserve`). DESIGN.md K24, `ui/memoryRx/shown`.
- **Warum**: Wunsch des Nutzers: „Auf/Einklappschalter so wie für Instrumente, aber auf der linken Seite.“

## 16.12.2026: Ton der Memory-Empfangsfenster

- **Was**: Steht die Maus über einem Memory-Fenster, spielt der Lautsprecher dessen Ton statt des Hauptempfangs. Im Titel steht dann „♪“ in `good`. Ein Klick auf das Spektrum hält den Ton fest, ein zweiter gibt ihn frei. In den Datenbetriebsarten bleibt es beim Hauptempfang, Recording und Transkription ebenso. DESIGN.md 6.3 (benannte Ausnahme) und K24.
- **Warum**: Wunsch des Nutzers (Konzept KONZEPT_StyXmtr_Memory_RX.md, Stufe M4). 6.3 erlaubt eigentlich keine eigenen Hover-Effekte, der Nutzer hat die Ausnahme am 16.12. freigegeben. Der Klick ersetzt die Touch-Bedienung aus dem Konzept: Er wirkt mit Maus und Finger gleich, also braucht es keine Touch-Variante (6.8).

## 16.12.2026: Memory-Empfangsfenster

- **Was**: Neue Komponente K24. Ein Rechtsklick auf eine belegte Speichertaste oder auf die Marke „M1“ … über dem Wasserfall öffnet links eine Spalte von 280 px mit einem Fenster für diesen Speicher, ein zweiter schließt es. Bis zu vier Fenster, jedes ein Viertel der Spalte hoch. Jedes zeigt die ZF um die Speicherfrequenz wie die linke Hälfte der Detailansicht, dazu S/N und den Zustand. Ein Klick auf den Titel übernimmt den Speicher in den VFO. Die Spalte steht 8 px vom Rand, rechts davon eine Linie 1 px `border` wie links der Bedienspalte. Neues Größen-Token `memoryRxWidth`, Einstellung `ui/memoryRx`. DESIGN.md 3.8, 4.1, K24, 6.7, 11.13, 11.17; APPLY.md 1.2.
- **Warum**: Wunsch des Nutzers (Konzept KONZEPT_StyXmtr_Memory_RX.md, Stufe M3). Mehrere Speicherfrequenzen lassen sich so gleichzeitig beobachten. Der Ton folgt in M4.

## 15.12.2026: Feinansicht mit halber Spanne

- **Was**: Die Feinansicht zeigt nur noch die halbe Breite der Betriebsart: in SSB, Daten und RADE ±1,5 statt ±3 kHz, in CW ±0,25 statt ±0,5 kHz, in AM und FM ±3,25 statt ±6,5 kHz. Handbücher in sechs Sprachen, DESIGN.md K11d.
- **Warum**: Wunsch des Nutzers. Beim Feinabstimmen zählt die Umgebung direkt am VFO, die schmalere Spanne zeigt sie größer.

## 15.12.2026: Feinansicht und Instrumente 240 px breit

- **Was**: Feinansicht und Instrumentenfenster im Bandscope sind jetzt 240 statt 220 px breit. Beide wachsen nach innen: Die Feinansicht bleibt bei x 34, die Instrumente bleiben 8 px vom rechten Rand. DESIGN.md K11c und K11d.
- **Warum**: Wunsch des Nutzers. Mehr Platz in beiden Fenstern, ohne dass sich der Abstand zu den Rändern ändert.

## 15.12.2026: Feinansicht fest halb und halb

- **Was**: In der Feinansicht teilen sich Spektrum und Wasserfall die Höhe jetzt fest zur Hälfte. Bisher folgte die Teilung dem Trenner des Bandscopes. Handbücher in sechs Sprachen, DESIGN.md K11d.
- **Warum**: Wunsch des Nutzers. Die kleine Ansicht soll immer gleich aussehen, egal wie das Bandscope geteilt ist.

## 15.12.2026: Schlüsselfeld mit Bearbeiten-Menü

- **Was**: Das Feld für den Registrierungsschlüssel (Startfenster und Einstellungen > Registrierung) ist jetzt die Komponente `KeyField`. Ein Rechtsklick öffnet ein Menü mit Ausschneiden, Kopieren, Einfügen und Alles auswählen, gestaltet wie jedes Menü. Mit der Maus lässt sich markieren. Leerzeichen und Zeilenumbrüche, die beim Einfügen aus der Mail mitkommen, fallen sofort weg. Handbücher in sechs Sprachen, DESIGN.md TextField.
- **Warum**: Wunsch des Nutzers. Der Schlüssel kommt per Mail und soll sich per Einfügen übernehmen lassen. Qt 6.8 gibt einem TextField kein eigenes Menü.

## 15.12.2026: Feinansicht bei jedem feinen Abstimmen

- **Was**: Die Feinansicht erscheint jetzt bei jedem Abstimmschritt von 100 Hz oder feiner, egal womit abgestimmt wird: Mausrad auf dem Bandscope, große Frequenzanzeige, Pfeiltasten, MIDI-Regler, Logitech-Konsole. Bisher nur beim Mausrad auf dem Bandscope und unter 100 Hz. Handbücher in sechs Sprachen, DESIGN.md K11d.
- **Warum**: Wunsch des Nutzers.

## 15.12.2026: Feinansicht bündig mit den Instrumenten

- **Was**: Die Feinansicht steht oben links bei y 18 und ist so groß wie der Instrumentenkasten rechts, ein Spiegelbild. Innen teilt sie Spektrum und Wasserfall wie das Bandscope. Vorher saß sie auf der Trennlinie, ein Viertel ins Spektrum und ein Viertel in den Wasserfall. Handbücher in sechs Sprachen, DESIGN.md K11d.
- **Warum**: Wunsch des Nutzers, gleiche Höhe wie die Instrumente.

## 15.12.2026: Instrumente rechts im Spektrum, Feinansicht beim Abstimmen

- **Was**: Bei eingeklappter Bedienspalte stehen die Instrumente oben rechts im Spektrum, 8 px vom rechten Rand (bisher oben links, x 34). Neu ist die Feinansicht (`FineTuneView`, DESIGN.md K11d): Wer mit dem Mausrad auf dem Bandscope in Schritten unter 100 Hz abstimmt, sieht links die ZF um den VFO, 220 px breit wie der Instrumentenkasten, von der Trennlinie aus ein Viertel des Spektrums nach oben und ein Viertel des Wasserfalls nach unten. Ausschnitt nach Betriebsart (CW ±0,5 kHz, AM/FM ±6,5 kHz, sonst ±3 kHz). Sie verschwindet 10 s nach dem letzten Abstimmschritt. Handbücher in sechs Sprachen.
- **Warum**: Wunsch des Nutzers. Die Anwender kennen die Instrumente von der rechten Seite. Die Feinansicht erleichtert das Abstimmen auf die genaue Frequenz.

## 14.12.2026: Handbuchfotos mit neuer Statuszeile

- **Was**: Alle Handbuchfotos in sechs Sprachen neu aufgenommen (tst_app manualShots, helles Design): Statuszeile mit Connect/Disconnect und Settings links, Knopf „Trennen“ unter TRX-Steuerung, Haken „StyXmtr startet mit Vollbild“, Klapptaste 8 px über dem Bandscope, FreeDV ohne Haken.
- **Warum**: Wunsch des Nutzers. Die Fotos zeigten noch die alte Statuszeile.

## 14.12.2026: FreeDV-Marker ohne Haken

- **Was**: Der Haken „10489,640 MHz (Calling Frequency)“ unter RADE und RADE V2 im Bereich FreeDV ist entfernt, samt `Radio::radeCalling` und dem Schlüssel `rade/calling`. Der Marker „FreeDV“ im Spot-Streifen steht immer da, solange es den Bereich FreeDV gibt (RADE eingebaut und nicht abgewählt). Handbücher in sechs Sprachen, Bedienelement-Matrix.
- **Warum**: Wunsch des Nutzers. Der Marker zeigt die Anruffrequenz, ein Haken nur zum Ausblenden war überflüssig.

## 14.12.2026: Vollbild-Haken ist ein Start-Schalter

- **Was**: Der Haken unter Darstellung > Hauptfenster > Vollbild heißt „StyXmtr startet mit Vollbild“ und legt nur fest, wie StyXmtr startet (je Layout). F11, Esc und Exit schalten das Vollbild für die laufende Sitzung um, ohne den Haken zu ändern oder etwas zu speichern. Bisher hieß er „F11 zum Umschalten“, folgte dem aktuellen Zustand und schaltete beim Anklicken sofort um. Handbücher in sechs Sprachen. DESIGN.md, Seite Darstellung.
- **Warum**: Wunsch des Nutzers. Gedacht war der Haken als Startverhalten; die alte Beschriftung beschrieb das nicht.

## 14.12.2026: Klapptaste 8 px über dem Bandscope

- **Was**: Die Taste zum Ein- und Ausklappen der Bedienspalte (`sidebarToggle`) hängt jetzt unten im Spot-Streifen, 8 px über der Zeichenfläche des Bandscope, bei jeder Zahl von Spot-Zeilen. Zur Fensterkante bleiben mindestens 8 px; der Streifen ist dafür mindestens 8 + Tastenhöhe + 8 hoch. Die freigehaltene Stelle am rechten Zeilenende zählt von unten. DESIGN.md K11c.
- **Warum**: Wunsch des Nutzers. Oben verankert blieben bei zwei Spot-Zeilen nur 4 px zum Spektrum.

## 14.12.2026: Vollbild endet im normalen Fenster

- **Was**: F11, Esc oder der Haken „Vollbild“ führen aus dem Vollbild immer ins normale Fenster in seiner gemerkten Größe, auch wenn es vorher maximiert war. Bisher ging es zurück ins maximierte Fenster. Handbücher (Vollbild, Statuszeile, Verbinden) in sechs Sprachen nachgezogen, auch für Connect/Disconnect und Settings links. DESIGN.md K14.
- **Warum**: Wunsch des Nutzers. Auf einem breiten Bildschirm sehen maximiert und Vollbild fast gleich aus, F11 schien nichts zu tun, und der Rückweg flackerte kurz über das kleine Fenster.

## 14.12.2026: Abgelehnte PTT in der Statusleiste

- **Was**: Steht kein Verbindungsfehler in der Statusleiste, zeigt das Fehlerfeld (`errorText`, `warnStrong`) jetzt, warum das letzte Senden abgelehnt wurde (`transmit.note`). Bisher stand das nur im Bereich Transmit. Die Meldung verschwindet, sobald wieder gesendet werden kann. DESIGN.md, Abschnitt Fehler.
- **Warum**: Meldung von DK1WP: Die PTT blieb grau, und ohne geöffneten Bereich Transmit war nirgends zu sehen, warum.

## 14.12.2026: Connect/Disconnect und Settings links in der Statusleiste

- **Was**: Ganz links in der Statusleiste steht jetzt die ToolButton „Connect“ (`connectToggle`), verbunden heißt sie „Disconnect“ und trennt die Verbindung zum Pluto; beim Öffnen ist sie gesperrt. Rechts daneben „Settings“, danach die Anzeigen in der bisherigen Reihenfolge; „Neue Version“ und „Exit“ bleiben rechts. Der Knopf „Verbinden“ in Einstellungen > TRX-Steuerung arbeitet genauso: verbunden heißt er „Trennen“ und trennt. Beide Knöpfe sind so breit wie das längere Wort. DESIGN.md K5, K14.
- **Warum**: Wunsch des Nutzers. Verbinden und Trennen ohne Umweg über die Einstellungen.

## 13.12.2026: Kein „Aus“ hinter Own TX

- **Was**: Ist die Transkription aus, bleibt die Statuszeile neben Own TX leer; bisher stand dort „Aus“. DESIGN.md 4.7.
- **Warum**: Wunsch des Nutzers. Dass die Transkription aus ist, zeigt schon die Taste Transcription.

## 13.12.2026: Own TX als Kontrollkästchen

- **Was**: `Own TX` in der Transcription-Zeile ist jetzt eine CheckBox wie QTOC-Decode statt einer Taste, die eingeschaltet hervorgehoben war (`ownTxBox`). DESIGN.md 4.7.
- **Warum**: Wunsch des Nutzers. Ein Ein/Aus-Schalter ist als Haken eindeutiger.

## 13.12.2026: QTOC-Meldung bei wandernder Sendefrequenz

- **Was**: Statt „Die vier Viertel der Präambel liegen … auseinander, erlaubt sind …“ steht neben QTOC „Sendefrequenz wanderte während der Messung (%1 Hz, erlaubt %2 Hz). Messwert verworfen, bitte QTOC wiederholen.“, jetzt übersetzt (Status `drift_limit_hz`).
- **Warum**: Wunsch des Nutzers. Die alte Meldung sagte nicht, was passiert war und was zu tun ist.

## 13.12.2026: Klapptaste ganz zu sehen bei einer Zeile DX-Spots

- **Was**: Der Spot-Streifen ist mindestens so hoch wie Abstand oben (8) plus Höhe der Klapptaste (`SpotStrip.minimumHeight`). Bei einer Zeile DX-Spots wächst er dadurch, die Klapptaste steht ganz da; die Zeile bleibt unten über dem Wasserfall, der zusätzliche Platz liegt darüber. Bei zwei und mehr Zeilen ändert sich nichts. DESIGN.md K11c.
- **Warum**: Meldung des Nutzers. Mit einer Zeile war die Taste auf die Höhe des Streifens gekürzt und zum Teil verdeckt.

## 13.12.2026: Hinweis auf Tune-PWR neben QTOC

- **Was**: Vor einem Lauf steht in der Zeile neben QTOC in `dim` „Vor QTOC die Tune-PWR stark zurücknehmen, sonst verzerrt das Messsignal.“ (`txCalibrationStatus`). Eine zweizeilige Zeile steht jetzt mittig zur Taste: bis 3 px nach oben versetzt (die Hälfte des Abstands zur Überschrift), mehr Zeilen wachsen nach unten.
- **Warum**: Wunsch des Nutzers. Das Messsignal geht mit Tune-PWR hinaus und verzerrt bei zu viel Leistung.

## 13.12.2026: On Air und rote PTT auch bei QTOC

- **Was**: „On Air“ in der Statusleiste, die rote PTT-Taste und der Wechsel der Instrumente auf die TX-Gruppe folgen jetzt `transmit.onAir` statt `transmit.ptt`: an, solange das Gerät sendet, auch wenn nicht die eigene PTT, sondern QTOC oder ein Testsignal von Tune es tastet. Die PTT-Zeit (PTT-Instrument) zählt weiter nur die eigene PTT. DESIGN.md K14.
- **Warum**: Meldung des Nutzers. Bei QTOC wurde nur der Schriftzug der Taste rot; dass gesendet wird, war sonst nirgends zu sehen.

## 13.12.2026: Keine Transkription auf dem Raspberry Pi

- **Was**: Auf dem Raspberry Pi zeigt das Panel Transkription nur noch einen Hinweis in `dim` (`transcriptionUnsupported`): Die Funktion gibt es dort aus Leistungsgründen nicht. Tasten, Auswahlen, Status und Hinweis sind ausgeblendet, `start()` tut nichts. Das Standardmodell ist überall Turbo. DESIGN.md 4.7.
- **Warum**: Entscheidung des Nutzers nach der Messung T7: Small kam am Pi 5 nur auf RTF 0,8 bis 1,2, der Pi drosselte vor Wärme, Turbo brauchte das 4,3-Fache der Echtzeit.

## 13.12.2026: Transkription mit Own TX und QTH-Kennern

- **Was**: Im Panel Transkription neben `Save text` die Taste `Own TX` (120 breit, `highlighted` wenn an, Tooltip nach 600 ms), ab Werk aus. Ist sie an, schreibt die Erkennung auch die eigene Sendung mit, wie sie vom Satelliten zurückkommt; diese Zeilen tragen „TX“ vor dem Sprachcode („TX DE“), im Fenster, in der Textdatei und in der Zwischenablage. Buchstabierte QTH-Kenner werden wie Rufzeichen zusammengesetzt und fett gezeigt. DESIGN.md 4.7 und Einstellungstabelle.
- **Warum**: Wunsch des Nutzers. Auf QO-100 hört man sich selbst vom Satelliten, und mitzulesen zeigt, wie gut man verstanden wird. Der QTH-Kenner gehört wie das Rufzeichen zu dem, was man aus einem QSO mitschreiben will.

## 13.12.2026: Clock mit kleinerem Datum

- **Was**: In der Gruppe Clock steht das Datum jetzt in 12 px, halb so hoch wie die Uhrzeit darunter, die bei 24 px bleibt. Zwei Labels `clockDate` und `clockTime` statt eines Labels mit Zeilenumbruch. DESIGN.md 3.6 und K11b.
- **Warum**: Wunsch des Nutzers. Die Uhrzeit ist das, was man im Betrieb ablesen will, das Datum braucht weniger Platz.

## 13.12.2026: Transkription lädt ihre Modelle nach Rückfrage

- **Was**: Fehlt das Modell, startet `Transcription` nicht, sondern das Panel fragt in einer eigenen Zeile nach: Größe in MB, Quelle, Zielordner und der Satz, dass danach alles ohne Internet läuft. Daneben `Download` (`highlighted`) und `Cancel`, 90 breit. Dasselbe gilt beim Wählen einer Übersetzung. Während des Ladens zeigt die Zeile einen `ProgressBar`, „%1 von %2 MB“ in `dim` und `Cancel`. Ein Fehler steht als „Laden fehlgeschlagen: …“ in `warn` in der Statuszeile. Der Hinweis nennt das einmalige Laden. DESIGN.md 4.7.
- **Warum**: Stufe T5 des Konzepts (Entscheidung 7, offener Punkt 1). Die Modelle sind zu groß für den Installer, und das Programm soll nur mit Zustimmung ins Netz gehen.

## 13.12.2026: Transkription übersetzt ins Deutsche oder Englische

- **Was**: Im Panel Transkription die Auswahl „Übersetzen“ (`Off`, `German`, `English`, 100 breit) nach „Sprache“. Im Fenster steht die Übersetzung unter dem Text in `dim`, ihr Sprachcode in der Spalte „Sprache“, Rufzeichen fett. Scheitert eine Übersetzung, nennt die Statuszeile den Grund. Der Hinweis sagt, dass die Übersetzung maschinell ist. DESIGN.md 4.7.
- **Warum**: Stufe T4 des Konzepts (Entscheidung 2: Deutsch und Englisch). Die Auswahl war in T3 bewusst weggelassen, solange sie nichts bewirkt hätte.

## 13.12.2026: Clock in zwei Zeilen mit 24 px

- **Was**: Datum und Uhrzeit in der Gruppe Clock stehen in doppelter Schrifthöhe, 24 px statt 12 px, in zwei Zeilen: oben das Datum, darunter Uhrzeit und Zone („21:47  UTC“, lokal „22:47  UTC+1“). Neue Schriftgröße 24 px als Token `font.clockPx`.
- **Warum**: Wunsch des Nutzers. In einer Zeile wäre der Text bei 24 px rund 255 px breit gewesen, mit Ortszeit rund 285 px, die Bedienspalte ist 250 px breit. Der Nutzer hat zwei Zeilen gewählt.

## 13.12.2026: Fenster der MM-Bake mit der Palette des Programms

- **Was**: Neue Komponente `SideWindow` (SideWindow.qml), ein `ApplicationWindow` mit der Palette des Programms und dem Grund `window`. Die vier Fenster der MM-Bake (DX-Spots, Historie, Betrachter, QO-100 Info) und das Fenster der Transkription bauen darauf auf. DESIGN.md 4.3 und 11.16 angepasst.
- **Warum**: Wunsch des Nutzers. Die Fenster der MM-Bake waren schlichte `Window`s und zeigten im dunklen Design helle Tasten (DESIGN.md 11.16, beim Bau der Transkription gefunden).

## 13.12.2026: Hauptfenster mindestens 1140 px breit

- **Was**: Das Hauptfenster lässt sich nicht mehr schmaler als 1140 px ziehen, bisher 900 px. Die Mindesthöhe bleibt 560 px. Token `size.windowMinWidth` auf 1140.
- **Warum**: Wunsch des Nutzers. Unter dieser Breite schoben sich die Detail-Wasserfälle unter die Bedienspalte.

## 13.12.2026: Transkription mit Panel und eigenem Fenster

- **Was**: Neues Panel `Transcription` in Panel-Reihe 2 (zwischen Recording und Transmit) und ein eigenes Fenster „Transkription“ für den mitgeschriebenen Text, beschrieben in DESIGN.md 4.7. Neues Section-Icon `transcription` (Schallwelle und drei Textzeilen), damit 14 Icons. DESIGN.md 4.3 neu gefasst: Eigene Fenster gibt es für die Einstellungen und für Listen, die neben dem Hauptfenster mitlaufen (MM-Bake, Transkription), sonst nicht. Eigene Fenster sind `ApplicationWindow` mit der Palette des Programms. Die Fenster der MM-Bake haben die Palette noch nicht und zeigen helle Tasten im dunklen Design, eingetragen als 11.16.
- **Warum**: Wunsch des Nutzers (Konzept Transkription, Entscheidungen 3 bis 5 und 7). Der alte Satz „The only second window is the settings window“ stimmte schon mit den Fenstern der MM-Bake nicht mehr.

## 13.12.2026: Klapptaste rechts bündig mit dem Bandscope

- **Was**: Die Taste „<“ / „>“ steht mit ihrem rechten Rand am rechten Rand des Bandscope, auch bei eingeklappter Bedienspalte. Bisher stand sie eingeklappt 8 px vor dem rechten Fensterrand, über dem Platz für die Bildlaufleiste.
- **Warum**: Wunsch des Nutzers. Taste und Bandscope enden so an derselben Kante.

## 13.12.2026: Instrumente im Spektrum auch im hellen Modus dunkel

- **Was**: Der Instrumentenkasten oben links im Spektrum nimmt in beiden Farbdesigns die dunklen Werte der Farbrollen: Grund `pane` (weiter mit Alpha 0,75), Rahmen `border`, Beschriftung `dim`, Werte `text`, Balken `meter`, `good`, `warn`, `bad`. Die Werte stehen in `Theme.onScope`; `check_tokens.py` vergleicht sie mit `color.theme` in tokens.json. Die Instrumente in der Bedienspalte folgen weiter dem gewählten Design.
- **Warum**: Wunsch des Nutzers. Das Spektrum bleibt immer dunkel, ein heller Kasten darauf störte im hellen Modus.

## 13.12.2026: Klapptaste auch oben 8 px vom Fensterrand

- **Was**: Die Taste „<“ / „>“ steht jetzt auch 8 px unter dem oberen Fensterrand, eingeklappt und ausgeklappt. Bisher lag sie bündig am oberen Rand. Sie bleibt 24 px hoch und damit innerhalb des 36 px hohen Spot-Streifens. Der Streifen hält rechts Platz frei bis zu ihrer Unterkante.
- **Warum**: Wunsch des Nutzers, wie der Abstand zum rechten Rand.

## 13.12.2026: Instrumente im Spektrum mit durchscheinendem Hintergrund

- **Was**: Der Hintergrund des Instrumentenkastens oben links im Spektrum ist zu 25 % durchsichtig (Fläche `pane` mit Alpha 0,75). Balken, Beschriftungen und Rahmen bleiben voll deckend. Dafür gibt es den neuen Token `opacity.scopeInstruments` (0,75).
- **Warum**: Wunsch des Nutzers. Das Spektrum bleibt hinter dem Kasten zu ahnen.

## 13.12.2026: Oberer Rand der Instrumente im Spektrum

- **Was**: Über dem Gruppennamen „RX“ bzw. „TX“ im Kasten oben links im Spektrum entfallen die zusätzlichen 4 px über dem Namen. Der Name steht jetzt 6 px unter dem oberen Rand, so weit wie die Zeilen vom linken, rechten und unteren Rand. In der Bedienspalte bleiben die 4 px.
- **Warum**: Wunsch des Nutzers. Oben waren es 10 px statt 6 px, das wirkte doppelt so groß.

## 13.12.2026: RX- bzw. TX-Instrumente im Spektrum

- **Was**: Bei eingeklappter Bedienspalte steht oben links im Spektrum nicht mehr nur die S-Zeile, sondern die Instrumentengruppe: beim Empfang RX (AF, Pegel, S, S/N), beim Senden TX (ALC, MIC, PO, PTT). Die Statusgruppe bleibt weg. Gleicher Kasten wie bisher, die Höhe richtet sich nach der höheren der beiden Gruppen.
- **Warum**: Wunsch des Nutzers.

## 13.12.2026: Klapptaste 8 px vom Fensterrand

- **Was**: Bei eingeklappter Bedienspalte steht die Taste „>“ 8 px vom rechten Fensterrand, über dem für die Bildlaufleiste freigehaltenen Platz. Bisher endete sie mit dem Spot-Streifen, also 8 px Rand plus Bildlaufleiste weiter innen. Bei offener Spalte bleibt sie am rechten Ende des Spot-Streifens.
- **Warum**: Wunsch des Nutzers; 8 px ist der Abstand der Linien vom Fensterrand.

## 13.12.2026: Klapptaste der Bedienspalte als normaler Button

- **Was**: Die Taste „<“ / „>“ rechts oberhalb des Bandscope ist jetzt ein normaler Button (K1) statt einer flachen ToolButton-Fläche: 31 px breit (1/8 der Bedienspalte), so hoch wie ein Button, höchstens so hoch wie der Spot-Streifen. Der Streifen hält rechts in allen Zeilen Platz frei, die der Button überdeckt.
- **Warum**: Wunsch des Nutzers: gleicher Stil wie die übrigen Buttons. Er hat aus einer Vorschau mit 31, 16, 120 und 60 px die 31 px gewählt.

## 13.12.2026: S-Meter im Spektrum bei eingeklappter Bedienspalte

- **Was**: Ist die Bedienspalte eingeklappt, steht oben links im Spektrum die Zeile S-Meter der Instrumente (Meter, 15 Stufen, ab S9 rot) auf einer Fläche `pane` mit 1 px `border`, Radius 2, Innenabstand 6, 220 px breit; x 34 rechts neben der Pegelskala, y 18 unter den Zahlen der Frequenzskala. Der Balken folgt „Pegelanzeigen“ und der Trägheit wie jede MeterBar.
- **Warum**: Wunsch des Nutzers: Bei eingeklappter Spalte fehlt sonst das S-Meter. Eigene Fläche, weil das Spektrum in beiden Designs dunkel bleibt und die Texte der Instrumente auf der Fläche der Panels lesbar sind. Vorhandene Komponenten und Werte, kein neues Token.

## 13.12.2026: Clock in der Schrift der Buttons, zentriert

- **Was**: Datum und Uhrzeit in der Gruppe „Clock“ stehen jetzt in der Grundschrift wie die Buttonbeschriftung (12 px, Segoe UI unter Windows) statt in `Fonts.mono`, und horizontal zentriert in der Spalte.
- **Warum**: Wunsch des Nutzers: Consolas wirkte bei gleicher Pixelgröße kleiner als die Beschriftung der Buttons.

## 13.12.2026: Taste zum Ein- und Ausklappen der Bedienspalte

- **Was**: Rechts oberhalb des Bandscope, in der obersten Zeile des Spot-Streifens, eine flache Taste (20 × 15, 12 px fett `dim`): „<“ bei offener Bedienspalte, „>“ bei eingeklappter. Eingeklappt verschwinden Spalte und senkrechte Linie, das Bandscope nimmt die Breite. Der Zustand bleibt über Neustarts erhalten. Der Spot-Streifen hält rechts in der obersten Zeile Platz für die Taste frei. Komponente K11c.
- **Warum**: Wunsch des Nutzers, mehr Platz für das Bandscope. Zeichen „<“/„>“ wie vom Nutzer festgelegt. Vorhandene Größen und Farben, kein neues Token.

## 13.12.2026: Pegelanzeigen „Segmente“, „Durchgehend“, „Band“

- **Was**: „Segmente fein“ heißt jetzt „Segmente“ (Wert `fine` unverändert). Neuer dritter Stil „Band“ (`band`): Hintergrund wie „Durchgehend“ (Farbzonen 0,25), darüber jede Zone in voller Deckkraft von ihrem Anfang bis zum Pegel, ohne Lücken; kein 2-px-Strich, Spitzenwert wie bei „Durchgehend“. Gilt für alle Instrumente und das VU-Meter in Audio.
- **Warum**: Wunsch des Nutzers: ein durchgehender Balken, der von 0 bis zum aktuellen Wert gefüllt ist. Vorhandene Farben und Deckkraft, kein neues Token.

## 13.12.2026: Gruppe „Clock“ in der Bedienspalte

- **Was**: Neue Gruppe „Clock“ mit Datum und Uhrzeit auf die Minute, eine Zeile in `text`, 12 px, `Fonts.mono` (Ziffern fester Breite). UTC als ISO-Datum mit „UTC“, lokale Zeit im Datumsformat der Sprache mit dem Abstand zu UTC („UTC+1“). Unter Settings > Darstellung > Hauptfenster neue Zeile „Datum und Uhrzeit“ zwischen „Layout“ und „Reihenfolge“: Haken „In der Bedienspalte zeigen“ (je Layout, ab Werk aus) und Auswahl UTC / Lokale Zeit (200 px, für beide Layouts, nur bei gesetztem Haken wählbar). Eingeschaltet ist Clock ein weiterer Platz der Reihenfolge (Layout 1 neun, Layout 2 sieben), zuerst der letzte; in „Gruppen“ mit GroupToggle, in „Klassisch“ ohne Überschrift, Abstände aus `groupTop` wie bei den anderen Gruppen. Ausgeschaltet behält die gespeicherte Reihenfolge ihren Platz. Neue Komponente K11b ClockDisplay.
- **Warum**: Wunsch des Nutzers: Uhrzeit fürs Logbuch im Blick, frei platzierbar, wahlweise UTC oder lokal. Name „Clock“ englisch wie Band/Mode und Transmit, nur HH:MM, kein Umschalten per Klick (Entscheidung des Nutzers). Vorhandene Größen und Farben, kein neues Token.

## 12.12.2026: Farbschemata StyXmtr Def#1 bis Def#3 statt Default und Heat

- **Was**: Eingebaut sind jetzt „StyXmtr Def#1“, „StyXmtr Def#2“, „StyXmtr Def#3“ und „Spectravue“. Die drei Def#-Schemata haben die Farbkarte von PlutoTRX (wie bisher Default) und die Kurve in deren Gelb bei 0,75 (`#e8c83c`, neue Tokens `scopeCurveDef`, `plotCurveDef`, `plotAreaDef`). Sie unterscheiden sich nur in der Fläche unter dem Spektrum: Def#1 nur Linie, Def#2 gleichmäßig, Def#3 Verlauf. Def#1 gilt ab Werk und für jede unbekannte Wahl. „StyXmtr Default“ und „StyXmtr Heat“ sind entfernt, ebenso die Heat-Tokens (`scopeCurveHeat`, `plotCurveHeat`, `plotAreaHeat`, `waterfallStopsHeat`, `waterfallLutHeat161`) und die mitgelieferten Dateien „StyXmtr #1“ und „StyXmtr #2“, Kopien der beiden. `scopeCurve`, `plotCurve` und `plotArea` bleiben als Tokens: LogRunner zeichnet sein Spektrum in `scopeCurve`.
- **Warum**: Wunsch des Nutzers; er hat die drei Schemata selbst angelegt und will sie als Standard verteilen, Default und Heat nicht mehr.

## 12.12.2026: Reihenfolge mit festen Plätzen, Panel-Reihen klappbar

- **Was**: Unter „Reihenfolge“ stehen links fest die Plätze 1 bis 8 (Layout 2: 1 bis 6) in `text`, daneben je ein Auswahlfeld mit den Gruppen, 200 px breit wie die übrigen Felder der Seite. Wer eine Gruppe wählt, die schon auf einem anderen Platz steht, tauscht die beiden. Vorher stand je Gruppe der Name mit einem 60 px schmalen Zahlenfeld. In „Gruppen“ bekommen Panel-Reihe 1 und Panel-Reihe 2 in Layout 1 eine Kopfzeile zum Zuklappen wie die anderen Gruppen, 6 px Abstand wie zwischen allen Kopfzeilen; in „Klassisch“ bleiben sie ohne Überschrift.
- **Warum**: Wunsch des Nutzers: Die Plätze fest anzuzeigen und die Gruppe zu wählen ist logischer; die Panel-Reihen sollen sich wie die übrigen Gruppen zuklappen lassen. Vorhandene Komponenten (GroupToggle, ComboBox 200), kein neues Token.

## 12.12.2026: Reihenfolge unter Hauptfenster, je Layout, Panel-Reihen als eigene Gruppen

- **Was**: Die Zeile „Reihenfolge“ steht jetzt unter der Überschrift „Hauptfenster“ direkt unter „Layout“, nicht mehr unter „Bedienspalte“. Reihenfolge, Vollbild, Panel-Reihe 2 („Nur ein Panel zugleich“) und die Betriebsarten im Menü Mode gelten je Layout: Layout 1 und Layout 2 merken sich ihre eigenen Werte, die Einstellungsseite zeigt die des gewählten Layouts (Hinweis neben „Vollbild“). In Layout 1 sind Panel-Reihe 1 und Panel-Reihe 2 zwei eigene Gruppen der Reihenfolge, also acht Plätze (Auswahl 1 bis 8); in Layout 2 bleiben es sechs, weil die Panel-Reihen dort über den Bereichen stehen. Abstände: Panel-Reihe 2 direkt unter Panel-Reihe 1 10 px wie bisher, sonst über und unter einer Panel-Reihe halbe Lücke plus 2 × 10 in beiden Aufteilungen, so wie bisher unter Transmit.
- **Warum**: Wunsch des Nutzers, jedes Layout für sich einzurichten und die Panel-Tasten frei in die Spalte zu setzen. Vorhandene Komponenten und Abstände, kein neues Token. Ab Werk sieht die Spalte aus wie vorher.

## 12.12.2026: Instrumente als zwei Haken, Sprache vor Farbdesign

- **Was**: Unter Einstellungen > Darstellung > Instrumente stehen statt der Auswahl „Gruppenname aus/an“, „Gruppenwechsel RX/TX“ zwei CheckBoxes: „Gruppenname“ und „Gruppenwechsel RX/TX“, beide ab Werk aus. Sind beide gesetzt, behält die gerade sichtbare Gruppe (RX oder TX) ihre Überschrift, Status auch; vorher blendete der Gruppenwechsel die Namen aus. Oben auf der Seite steht jetzt „Sprache“ vor „Farbdesign“; der Hinweis zum dunklen Wasserfall bleibt beim Farbdesign.
- **Warum**: Wunsch des Nutzers, Namen und Gruppenwechsel zusammen nutzen zu können und die Sprache zuerst zu sehen. Vorhandene Komponenten (CheckBox wie „Vollbild“), kein neues Token.

## 12.12.2026: Auswahlfelder der Reihenfolge halb so breit

- **Was**: Die sechs Auswahlfelder 1 bis 6 unter „Reihenfolge“ sind 60 px breit statt 120 px. Darin steht nur eine Ziffer und der Pfeil.
- **Warum**: Wunsch des Nutzers, die Felder um 50 % schmaler zu machen. Kein neues Token.

## 12.12.2026: Reihenfolge: erst der Name, dann die Zahl

- **Was**: In der Zeile „Reihenfolge“ steht jetzt links der Name der Gruppe, rechts das Auswahlfeld 1 bis 6. Die Namen sind so breit wie der breiteste, damit die Auswahlfelder untereinander stehen.
- **Warum**: Wunsch des Nutzers, die Spalten zu tauschen. Kein neues Token.

## 12.12.2026: Reihenfolge der Gruppen in der Bedienspalte

- **Was**: Unter Einstellungen > Darstellung steht am Ende des Blocks „Bedienspalte“ die Zeile **Reihenfolge**: sechs Auswahlfelder mit 1 bis 6 (120 px breit wie „Zeilen für DX-Spots“), rechts daneben der Name der Gruppe in `text`, 8 px Abstand, Erklärung im Hinweis rechts. Jede Zahl gibt es einmal; wer eine vergebene wählt, tauscht die beiden Gruppen. Die Bedienspalte stellt Instrumente, Band/Mode, Empfang, VFO, Audio und Transmit (mit PTT) als eigene Blöcke in diese Folge, in „Klassisch“ und „Gruppen“. Abstände wie bisher: mit Gruppen 6 px über jeder Überschrift außer der ersten; in „Klassisch“ halbe Lücke plus 2 × 10, Empfang direkt nach Band/Mode 6 px, Transmit direkt nach Audio 10 px. Steht in „Klassisch“ eine andere Gruppe oben, beginnt sie an der Oberkante des Spektrums; die Überschrift „Instrumente“ wandert mit ihrer Gruppe, 4 px über den Instrumenten. Die Panel-Reihen bleiben unter allen Gruppen.
- **Warum**: Wunsch des Nutzers, die Gruppen selbst anzuordnen. Vorhandene Tokens (`text`, `dim`, Breite 120, Abstände 4/6/8/10), kein neues Token. Ab Werk sieht die Spalte aus wie vorher.

## 12.12.2026: Senkrechte Linie mit 8 px oben und unten

- **Was**: Die senkrechte Linie links der Bedienspalte beginnt 8 px unter dem oberen Fensterrand und endet 8 px über der Statusleiste. Sie liegt fest über dem sichtbaren Bereich und rollt nicht mehr mit der Seite.
- **Warum**: Wunsch des Nutzers, denselben Abstand wie zur Seite auch oben und unten einzuhalten. Kein neues Token.

## 12.12.2026: Panel-Reihen ohne Beschriftung

- **Was**: Die Überschriften „Panel-Reihe 1“ und „Panel-Reihe 2“ in der Bedienspalte (Layout 1) und die Namen vor den Knopfleisten (Layout 2) entfallen. Die beiden Gruppen in der Bedienspalte bleiben getrennt, mit 10 px Abstand dazwischen. Die Begriffe stehen weiter im Handbuch und an der Option „Panel-Reihe 2: Nur ein Panel zugleich“.
- **Warum**: Wunsch des Nutzers, die Beschriftung nicht in der Oberfläche zu zeigen. Kein neues Token.

## 12.12.2026: Senkrechte Linie links der Bedienspalte

- **Was**: Zwischen Hauptspalte und Bedienspalte steht eine senkrechte Linie, 1 px `border` wie die horizontalen Linien, über die ganze Höhe der Seite. Links und rechts davon je 8 px, so weit wie die horizontalen Linien vom linken Fensterrand (vorher 12 px Lücke ohne Linie). Die Bedienspalte bleibt bei x 994, die Hauptspalte wird 5 px schmaler.
- **Warum**: Wunsch des Nutzers, die Bedienspalte klar abzugrenzen. Vorhandene Tokens (`border`, Abstand 8), kein neues Token.

## 12.12.2026: Panel-Reihe 1 und 2, „Nur ein Panel zugleich“

- **Was**: Die Bereichsknöpfe heißen jetzt Panel-Reihe 1 (Anzeigen: Beacon sync, Detail, MM beacon, S-Plot) und Panel-Reihe 2 (Audio bis Voice-Keyer). In Layout 1 stehen sie in der rechten Spalte als zwei Gruppen mit je einer Überschrift (12 px fett `dim`), jede für sich alphabetisch; in Layout 2 beginnt jede Leiste mit dem Namen ihrer Reihe, so hoch wie ein Knopf. Neue Checkbox unter Einstellungen > Darstellung: „Panel-Reihe 2: Nur ein Panel zugleich“ (ab Werk aus). Gesetzt, schließt das Öffnen eines Panels der Reihe 2 das offene, wie bei Optionsknöpfen. In DESIGN.md stand der Zeilenabstand der Bereichsknöpfe noch als 4, er ist seit dem 04.12. 6.
- **Warum**: Wunsch des Nutzers, die beiden Knopfleisten eindeutig benennen zu können und Reihe 2 auf ein Panel zu begrenzen. Vorhandene Tokens (`dim`, 12 px, Abstand 6/4), kein neues Token.

## 12.12.2026: Kein Hinweis zur Höchstleistung unter PWR

- **Was**: Der Hinweis „Höchstleistung: 100 % = … dBm“ unter dem Regler PWR in der rechten Spalte entfällt; VOX folgt 6 px unter PWR. „Neu ab dem nächsten Verbinden“ steht weiter in den Einstellungen am Feld Höchstleistung.
- **Warum**: Wunsch des Nutzers. Ganz nach rechts geschoben zeigt PWR die Höchstleistung schon in dBm, der Hinweis sagte dasselbe noch einmal. Kein neues Token.

## 11.12.2026: Darstellung: Höhe des Bandscope und Vollbild

- **Was**: Der Regler „Höhe des Bandscope“ ist 200 breit wie die Auswahlfelder der Seite (vorher 260), der Wert in px steht rechts daneben. „Vollbild“ steht als Beschriftung darüber, die Checkbox heißt „F11 zum Umschalten“; der Hinweis auf Exit entfällt. Esc verlässt das Vollbild.
- **Warum**: Wunsch des Nutzers. Esc, weil man es aus anderen Programmen kennt. Kein neues Token.

## 11.12.2026: PWR in der rechten Spalte, Instrumente-Kopf, Tune-Restzeit, grüne 1-kHz-Linie

- **Was**: Der Leistungsregler steht jetzt als „PWR“ in der rechten Spalte unter dem Kopf „Transmit“, darunter der Hinweis „Höchstleistung: 100 % = … dBm“. In der ersten Spalte des Bereichs Transmit ist er entfallen. Der Klappschalter „Instrumente“ ist so hoch wie die anderen und wächst dafür nach oben, die Instrumente bleiben an der Oberkante des Spektrums. Die Restzeit eines Testsignals („noch … s“) steht unter den Signal-Spalten auf Höhe von QTOC-Decode statt rechts daneben. Die 1-kHz-Linie im NF-Spektrum ist grün (`good`).
- **Warum**: Wunsch des Nutzers. Die Restzeit schob die TX-Offset-Kalibration nach rechts. Vorhandene Tokens und Komponenten (CtlSlider, GroupToggle, `good`), kein neues Token.

## 11.12.2026: Klappschalter so hoch wie eine Taste

- **Was**: Jeder Klappschalter der rechten Spalte außer „Instrumente“ ist so hoch wie eine Taste und steht 6 px unter dem Bereich davor, so wie eine weitere Tastenzeile. Vorher war er nur so hoch wie seine Schrift, darüber lagen ein halber Abstand plus 10 px. „Instrumente“ bleibt, wo und wie es war.
- **Warum**: Vorschlag des Nutzers, die Gruppen wirkten zu weit auseinander.

## 11.12.2026: Seite Darstellung neu gegliedert

- **Was**: „Farbdesign“ als Auswahlfeld statt drei Optionsknöpfen. „Farbdesign“, „Sprache“ und „Betriebsarten im Menü Mode“ in Textfarbe. Überschriften „Bandscope“, „Bedienspalte“ und „Hauptfenster“ (Textfarbe, fett). Umbenannt: „Zeilen für DX-Spots“ (vorher „… über dem Wasserfall“), „Höhe des Bandscope“ (vorher „Höhe der Wasserfallanzeige“), „Aufteilung“ (vorher „Rechte Spalte“). „Layout“ zeigt nur noch „Layout 1“ und „Layout 2“. Alle Auswahlfelder der Seite 200 breit.
- **Warum**: Wunsch des Nutzers, die Seite übersichtlicher zu gliedern. Vorhandene Tokens (`text`, `dim`), kein neues Token.

## 11.12.2026: Aus-Wert immer zuerst

- **Was**: In Auswahlfeldern steht ein Aus-Wert immer an erster Stelle (K6). Umgestellt war nur „Instrumente“ unter Darstellung: jetzt „Gruppenname aus“, „Gruppenname an“, „Gruppenwechsel RX/TX“.
- **Warum**: Wunsch des Nutzers. Kein neues Token.

## 11.12.2026: 1-kHz-Linie in der Farbe der Skalenlinien

- **Was**: Die gestrichelte 1-kHz-Linie im NF-Spektrum der Detailansicht hat den Farbton der senkrechten Linien im Bandscope (`scaleLine`, `#3c4b64`) statt Rot (`vfoMarker`).
- **Warum**: Wunsch des Nutzers; Rot steht für VFO und Filterkanten. Vorhandenes Token.

## 11.12.2026: Layout 2: Fenster wächst, wenn ein Bereich nicht passt

- **Was**: In Layout 2 wird das Hauptfenster höher, wenn eine geöffnete Anzeige oben samt Knopfleiste Audio bis Voice-Keyer (und 150 px Bedienung) oder ein geöffneter Bereich unten nicht hineinpasst. Höchstens bis zur Bildschirmhöhe, nur als normales Fenster, nie kleiner.
- **Warum**: Wunsch des Nutzers: Bei niedrigem Fenster war der geöffnete Bereich nicht ganz zu sehen. Kein neues Token.

## 11.12.2026: Pegelanzeigen einheitlich, „Durchgehend“ als Strich

- **Was**: „Segmente fein“ teilt jeden Balken gleich: 4 px Kästchen, 1 px Lücke. „Durchgehend“ zeigt die Farbzonen gedimmt als Hintergrund ohne jede Teilung, darauf läuft ein einzelner 2-px-Strich mit dem Pegel; der Spitzenwert ist ein dünnerer, halb heller Strich.
- **Warum**: Rückmeldung des Nutzers: Die Teilung war je Anzeige verschieden (6, 5 und 4 px), und „Durchgehend“ zeigte noch Unterteilungen. Kein neues Token.

## 11.12.2026: Gleiche Abstände zwischen geschlossenen Gruppen

- **Was**: Über jeder Gruppenüberschrift (außer Instrumente) steht derselbe Abstand `groupGap` (halber Abstand + 10). Die Abstandshalter der klassischen Ansicht entfallen bei „Gruppen“.
- **Warum**: Rückmeldung des Nutzers zu b36: Mit allen Gruppen zu standen die Überschriften ungleich weit auseinander (22, 6, 18, 18, 6 px). Kein neues Token.

## 11.12.2026: Rechte Spalte in Gruppen

- **Was**: Neue Auswahl „Rechte Spalte“ unter Darstellung: „Klassisch“ (ab Werk, wie bisher) oder „Gruppen“. Bei Gruppen klappen Überschriften mit ▾/▸ die Teile Instrumente, Band/Mode, Empfang, VFO, Audio und Transmit einzeln auf und zu; der Zustand bleibt gespeichert. Neuer Baustein GroupToggle (K11a).
- **Warum**: Wunsch des Nutzers, damit jeder nur die Gruppen sieht, die er braucht. Vorhandene Tokens (`dim`, 12 px fett, Abstände 6/10), kein neues Token.

## 11.12.2026: Feine Pegelkästchen gleich breit

- **Was**: Bei „Segmente fein“ sind alle Kästchen gleich breit: ein ganzzahliger Abstand nahe einem halben Skalenschritt, 1 px Lücke, keine Rundung. Es passen so viele hinein, wie Platz ist; ein Rest unter einem Abstand bleibt am Ende frei.
- **Warum**: Rückmeldung des Nutzers: In den waagerechten Balken sah die feinere Teilung unruhig aus, weil die Kästchen zwischen zwei Breiten (etwa 5 und 6 px, beim PTT-Timer 2 und 3 px) wechselten. Kein neues Token.

## 11.12.2026: 1-kHz-Linie in der NF-Detailansicht

- **Was**: In der rechten Hälfte von Detail (NF) steht bei der Ansicht „Spectrum“ eine gestrichelte Linie in `vfoMarker` bei 1 kHz, wie die Filterkanten links. In All, Waterfall, Spectrogram und Waveform fehlt sie.
- **Warum**: Wunsch des Nutzers, als Bezug für die Tonhöhe. Vorhandener Marker von TraceItem, kein neues Token.

## 11.12.2026: Statuszeile hält Settings und Exit frei

- **Was**: Die Statuszeile ist zweigeteilt. Links stehen die Anzeigen in einem Bereich, der nur den übrigen Platz bekommt und an seinem Rand abschneidet; die Fehlermeldung kürzt sich dort zuerst mit „…“, der ganze Text steht im Tooltip. Rechts stehen „Neue Version“, „Settings“ und „Exit“ immer sichtbar.
- **Warum**: Wunsch des Nutzers: Lange Fehlermeldungen verdeckten zum Teil die Settings-Taste. Kein neues Token.

## 11.12.2026: Exit im Vollbild, F11 und Strg+Q

- **Was**: Im Vollbild steht unten rechts in der Statuszeile neben „Settings“ der Knopf „Exit“. Er und Strg+Q (Mac Cmd+Q) fragen vor dem Beenden nach, beim Senden mit dem Hinweis, dass die PTT zuerst abfällt. F11 schaltet das Vollbild um; der Haken unter Darstellung nennt beides.
- **Warum**: Wunsch des Nutzers: Im Vollbild fehlte ein Weg, das Programm zu beenden. Vorhandene Bausteine (ToolButton wie Settings, Popup wie die Bakentextanzeige), kein neues Token.

## 11.12.2026: Instrumente in Gruppen, Pegelanzeigen fein oder durchgehend, Trägheit

- **Was**: Die Instrumente stehen in den Gruppen RX (AF, Pegel, S, S/N), TX (ALC, MIC, PO, PTT) und Status (Bake, FPGA, RF). Unter Einstellungen > Darstellung: „Instrumente“ (Gruppenname aus/an, Gruppenwechsel RX/TX), „Pegelanzeigen“ (Segmente fein = doppelt so viele Kästchen, Durchgehend = pixelgenau mit Skalenstrichen) und „Trägheit der Pegelanzeigen“ (Ohne, Mittel, Stark). Beides gilt auch für das VU-Meter im Bereich Audio (MeterBar.qml). Die Überschrift „Instrumente“ steht auf Höhe der untersten Reihe der Speichermarker.
- **Warum**: Wunsch des Nutzers. Pegel kam nach Rückfrage zu RX, weil er den Empfangspegel misst. Vorhandene Rollen (good, warn, bad, meter, window, dim), Abstände 1/2/4 px, kein neues Token.

## 11.12.2026: PTT-Timer mit Balken unter den Instrumenten

- **Was**: „Maximale Sendezeit“ unter Einstellungen > TRX-Steuerung heißt jetzt „PTT-Timer“ (0 bis 15 min, ab Werk 5) und gilt für jede Sendung; 0 schaltet die Überwachung ganz ab. Unter den Instrumenten steht nach ALC der Balken „PTT“ mit der verbleibenden Zeit: 20 Kästchen, grün ab 50 %, gelb darunter, rot die letzten 5 %, ohne Spitzenhalten. Der PTT-Knopf zeigt nur noch „PTT“, die Restzeit ist von dort weg.
- **Warum**: Wunsch des Nutzers. Vorhandene Bausteine (Meter K11, Rollen good/warn/bad), kein neues Token.

## 11.12.2026: Frequenz am Mauszeiger als Auswahl mit Schrittweite

- **Was**: Unter Einstellungen > Darstellung ist „Frequenz am Mauszeiger“ jetzt eine Auswahl statt eines Hakens: Aus, Ein mit 1 Hz, 10 Hz, 100 Hz, 1 kHz, 10 kHz oder 100 kHz. Ein Klick ins große Bandscope rastet auf diesen Schritt ein (auf den näheren Wert gerundet), der ToolTip zeigt denselben Wert. Ab Werk 1 Hz, wie vorher.
- **Warum**: Wunsch des Nutzers. Vorhandene Bausteine (Fusion-ComboBox mit Text/Wert wie „Sprache“), kein neues Token.

## 10.12.2026: Restsendezeit auf dem PTT-Knopf, Frequenz am Mauszeiger

- **Was**: Beim Senden steht auf dem PTT-Knopf die verbleibende Sendezeit, „PTT 4:59“, bis zur ersten Grenze (Wächter 15 min oder maximale Sendezeit bei Fußschalter, MIDI, Konsole). Über dem großen Bandscope zeigt ein ToolTip neben dem Mauszeiger die Frequenz, auf die ein Klick abstimmt; abschaltbar unter Einstellungen > Darstellung („Frequenz am Mauszeiger“, ab Werk an).
- **Warum**: Wunsch des Nutzers. Beides nutzt vorhandene Bausteine (K4-Text, K14-ToolTip, Fusion-CheckBox), kein neues Token.

## 10.12.2026: Maximale Sendezeit unter TRX-Steuerung

- **Was**: Unter Einstellungen > TRX-Steuerung steht nach „Höchstleistung“ der Abschnitt „Maximale Sendezeit“: eine SpinBox von 0 bis 15 (ab Werk 5) mit der Einheit „min“ in `dim`, rechts die Erklärung (HintRow). Auf der PTT-Steuerung heißt die Live-Zeile des Fußschalters jetzt „nach der maximalen Sendezeit zurückgenommen“ statt „nach 120 s zurückgenommen“; die Konsolentaste zeigt nach Ablauf die eingestellte Zeit („5 min“) statt fest „120 s“.
- **Warum**: Wunsch des Nutzers: eine gemeinsame, einstellbare Höchstdauer für Fußschalter, MIDI und Konsole, gehalten wie rastend. Vorhandene Bausteine (SpinBox wie „Kanal“ auf der PTT-Steuerung), kein neues Token.

## 09.12.2026: Hör-Meldung der Testsignale unter den Tasten

- **Was**: „hört, ob die Frequenz frei ist …“ und „Nicht gesendet: …“ stehen jetzt unter den drei Testsignal-Spalten, links bündig mit Sine und höchstens so breit wie die Spalten. Rechts daneben bleibt nur die Restzeit.
- **Warum**: Wunsch des Nutzers: die Meldungen in derselben Spalte wie die Testsignale, nicht rechts daneben. Kein neues Token.

## 09.12.2026: Fläche unter dem Spektrum gehört zum Farbschema

- **Was**: Die Auswahl Verlauf/Gleichmäßig/Nur Linie heißt jetzt „Fläche“ und steht in „Bearbeiten“ unter dem Farbfeld „Spektrum“. Sie wird mit dem Schema gespeichert (`"fill"` in der Datei). Der Abschnitt „Für alle Farbschemata“ und `ui/scope/curve_fill` entfallen.
- **Warum**: Wunsch des Nutzers (Weg A): Ein Farbschema beschreibt vollständig, wie das Spektrum aussieht. Kein neues Token.

## 09.12.2026: Testsignale hören vor dem Senden

- **Was**: Neben den Testsignal-Tasten steht während der 2 s Hören „hört, ob die Frequenz frei ist …“ in `warn`, bei belegtem Kanal „Nicht gesendet: …“ mit dem Grund in `warn`. Die Restzeit bleibt in `bad`.
- **Warum**: Wunsch des Nutzers: Testsignale prüfen wie QTOC, ob die Frequenz frei ist. Kein neues Token.

## 09.12.2026: Farbschemata: „Spektrum“ statt „Kurve“, Flächenwahl ans Ende

- **Was**: Das Farbfeld „Kurve“ heißt jetzt „Spektrum“. Die Auswahl „Fläche unter der Kurve“ steht ganz unten unter der Überschrift „Für alle Farbschemata“.
- **Warum**: Wunsch des Nutzers. Die Flächenwahl wird nicht mit dem Farbschema gespeichert und gehört deshalb nicht zwischen Schemawahl und Bearbeiten.

## 09.12.2026: Filter im Bandscope auch in CENT

- **Was**: Das große Bandscope zeigt den Empfangsfilter (Fläche `passband`, Kanten gestrichelt in `vfoMarker`) jetzt auch in CENT, bei jeder Spanne. Nur bei FIX 1x bleibt es bei der VFO-Linie allein.
- **Warum**: Wunsch des Nutzers. Kein neues Token.

## 09.12.2026: Fläche unter der Spektrumkurve wählbar

- **Was**: Die Seite Farbschemata hat unter „Spektrum“ die Auswahl „Fläche unter der Kurve“: Verlauf (ab Werk, wie bisher `scopeFillTop`/`scopeFillBottom`), Gleichmäßig (Kurvenfarbe mit Alpha 0.45, zwischen den beiden Enden des Verlaufs) und Nur Linie. Gilt für großes Bandscope und Detailansicht.
- **Warum**: Wunsch des Nutzers. Kein neues Token: Gleichmäßig nimmt den Mittelwert der beiden vorhandenen Alpha-Werte.

## 09.12.2026: Trennlinie im Bandscope wie in der Detailansicht

- **Was**: Die Trennlinie zwischen Spektrum und Wasserfall im großen Bandscope reicht von 15 bis 85 % statt 10 bis 70 %, Grundwert 38 % statt 20 %. Beide Ansichten haben damit denselben Bereich und denselben Grundwert.
- **Warum**: Wunsch des Nutzers. Kein neues Token, nur andere Grenzen am vorhandenen Splitter K17.

## 09.12.2026: Filter im Bandscope bei Zoom

- **Was**: Im Zoom (FIX x2 bis x16, nicht WFM) zeigt das große Bandscope den Empfangsfilter wie die Detailansicht: Fläche `passband` über Spektrum und Wasserfall, beide Kanten rot gestrichelt in `vfoMarker`. Bei 1x bleibt es bei der VFO-Linie allein.
- **Warum**: Wunsch des Nutzers: Mit dem Zoom ist der Filter breit genug, um im Bandscope etwas zu zeigen. Die Entscheidung vom 04.12. (nur VFO-Linie) gilt weiter für 1x, wo der Filter wenige Pixel breit wäre. Kein neues Token.

## 09.12.2026: Statuszeile neben QTOC am Knopf ausgerichtet

- **Was**: Die Statuszeile neben QTOC und Apply offset steht mittig auf Höhe des QTOC-Knopfs statt auf der Mitte der ganzen Spalte. Längere Texte brechen ungefähr in der Satzmitte um, bevorzugt nach einem Satzzeichen. Texte unter 50 Zeichen bleiben einzeilig.
- **Warum**: Wunsch des Nutzers: Der Hinweis lief als eine lange Zeile neben drei Bedienelementen und gehörte sichtbar keinem davon. Kein neues Token.

## 09.12.2026: QTOC-Rufzeichen auf der VFO-Frequenz

- **Was**: Die Marke eines gelesenen QTOC-Rufzeichens steht auf der Sendefrequenz (VFO) der Station, 1500 Hz unter der Signalmitte (bei LSB darüber), nicht mehr auf der Mitte.
- **Warum**: Wunsch des Nutzers: Marken stehen wie DX-Spots auf der Frequenz, auf die man abstimmt.

## 09.12.2026: QTOC ohne Bakenkorrektur gesperrt

- **Was**: Ist die Bakenkorrektur aus, nimmt QTOC den Klick nicht an. Die Statuszeile nennt den Grund in `warn`, wie der Hinweis bei nicht eingerasteter Bake.
- **Warum**: Fund des Nutzers: QTOC sendete trotz „Korrektur deaktiviert“. Ohne Korrektur misst der Lauf die LNB-Drift mit. Kein neues Token, gleiche Zeile und Farbe wie der Bakenhinweis.

## 09.12.2026: QTOC-Decode

- **Was**: Unter Apply offset eine Fusion-CheckBox „QTOC-Decode“ (Text englisch wie die Tasten). Gelesene Rufzeichen stehen 5 s lang als Marke in der Spot-Leiste über dem Bandscope, in `good` wie die FreeDV-Marke, mit gestrichelter Linie wie dort. Ein Klick stellt die Sendefrequenz der Station ein.
- **Warum**: Wunsch des Nutzers: QTOC-Signale anderer Stationen sehen wie DX-Spots und M-Marken. Vorhandene Komponenten (SpotStrip-Marken, CheckBox), kein neues Token.

## 09.12.2026: Bake zeigt „Korrektur deaktiviert“

- **Was**: Ist die Bakenkorrektur aus, steht in der Statuszeile, unter Instrumente und unter Baken-Sync. „Korrektur deaktiviert“ statt „eingerastet“, der Punkt ist `dim` statt `good`. Der Zusatz „Korrektur aus“ in der Statuszeile entfällt, beim Versatz unter Baken-Sync. bleibt er.
- **Warum**: Wunsch des Nutzers. Grün und „eingerastet“ sahen aus, als würde korrigiert. Gemessen wird weiter (S9-Bezug, MM-Bake), die Entscheidung vom 05.12. bleibt. Kein neues Token.

## 09.12.2026: QTOC-Gruppe nur auf QO-100, kurzer Tooltip, Hinweis ohne Bake

- **Was**: Die Gruppe „QO-100 TX-Offset-Kalibration“ erscheint nur, wenn das Band 13 cm/3 cm gewählt ist (und solange ein Lauf noch läuft, damit er sich abbrechen lässt). Ist sie verborgen, hält ein leeres Element die freie Breite, die anderen Gruppen bleiben links. Der Tooltip von QTOC ist auf zwei Sätze und „Mehr im Handbuch“ gekürzt. Ohne eingerastete Bake nimmt QTOC den Druck nicht an und schreibt den Hinweis in `warn` in die Statuszeile.
- **Warum**: Wunsch des Nutzers. Außerhalb von QO-100 ist QTOC sinnlos, der lange Tooltip gehört ins Handbuch, und ein Druck ohne Bake soll nicht erst senden wollen. Kein neues Token, keine neue Komponente.

## 09.12.2026: Tune-Gruppen stehen von Anfang an links

- **Was**: Die Statuszeile von QTOC nimmt die freie Breite auch dann ein, wenn sie leer ist. So stehen Tuning-Leistung, Testsignale und QO-100 TX-Offset-Kalibration schon beim ersten Start dicht nebeneinander links und rutschen nicht, sobald eine Meldung erscheint.
- **Warum**: Wunsch des Nutzers. Beim ersten Start verteilte das Layout die drei Gruppen über die ganze Breite, nach dem ersten QTOC sprangen sie nach links. Kein neues Token, keine neue Komponente.

## 09.12.2026: S-Plot in den Farben des Bandscope; Rufzeichen-Feld und Nachfrage bei QTOC

- **Was**: Der S-Plot zeichnet wie das Spektrum des Bandscope im eingestellten Farbschema: Grund `scopeBackground`, Kurve in der Spektrumfarbe des Schemas (`scopeCurve`, `scopeCurveHeat`, `scopeCurveSpectravue` oder die Kurve des eigenen Schemas), darunter der Verlauf von 70 % am Rauschboden zu 22 % am unteren Rand (`scopeFillTop`, `scopeFillBottom`). Bisher nahm er die eigenen Plotfarben `plotCurve` und `plotArea` mit flacher Fläche. Der Versatz-Plot unter Baken-Sync. bleibt so. Neu in LinePlot ist die Eigenschaft `spectrumStyle`. Beschrieben in 5.5.
- **Was**: In den Einstellungen unter TRX-Steuerung steht das Feld „Rufzeichen“ (TextField 150, darüber die fette Unterüberschrift, rechts der Hinweis wie bei den anderen Zeilen, Fehler darunter in `warn`). Fehlt beim Druck auf QTOC das Rufzeichen, steht statt der Statuszeile eine Frage in `warn` mit Feld (150) und den Tasten „Start“ und „Cancel“ im Bereich, wie die Löschfrage bei den Farbschemata.
- **Warum**: Wunsch des Nutzers. Der S-Plot soll zum Bandscope passen, und ohne Registrierung (Beta) gab es keinen Ort für das Rufzeichen, das QTOC im Messsignal mitsendet. Kein neues Token, keine neue Komponente.

## 09.12.2026: Überschriften im Bereich Tune, Taste QTOC

- **Was**: Über den drei Gruppen im Bereich Tune steht je eine Überschrift, fett in `dim` wie im Bereich Audio, 6 über den Tasten: „Tuning-Leistung“ über Tune-PWR, „Testsignale“ über Sine, „QO-100 TX-Offset-Kalibration“ über der Kalibrierungstaste. Die Taste „TX offset cal“ heißt jetzt „QTOC“ (QO-100 TX Offset Calibration), auch in der Konsole; der Tooltip löst die Abkürzung auf. Die Restzeit von Tune steht jetzt rechts neben den Signalspalten. Beschrieben in 3.8. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers, damit der Bereich gegliedert ist wie Audio.

## 09.12.2026: Tune ohne Sine 50 % und 25 %, vierte Spalte für den TX-Abgleich

- **Was**: Im Bereich Tune sind die Tasten „Sine 50%“ und „Sine 25%“ weg, die erste Spalte hält nur noch „Sine“. Neu ist eine vierte Spalte mit „TX offset cal“ (startet den TX-Offset-Abgleich; solange er läuft, ist die Taste hervorgehoben und `bad` beschriftet, ein zweiter Druck bricht ab) und „Apply offset“ (übernimmt den Vorschlag und startet den Kontrolllauf). Daneben steht der Stand in einer Zeile: `dim` während des Laufs, `warn` ohne Ergebnis oder wenn die Kontrolle mehr als 5 Hz Ablage zeigt, `good` nach einer guten Kontrolle, sonst `text`. Es bleiben sieben gleich breite Tasten. Beschrieben in 3.8. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers. Der TX-Abgleich mit gespreiztem PSK gehört zum Tune-Bereich, weil er wie Tune sendet. Die abgeschwächten Sinustöne braucht niemand mehr.
- **Nachtrag**: Die Tooltips von „TX offset cal“ und „Apply offset“ nennen keine Pegelgrenze und keine Pause mehr, weil beides aus dem Abgleich entfernt ist. Die Statuszeile kennt die Phase „Pause“ nicht mehr. Während des Messlaufs leuchtet keine Signaltaste und es läuft kein Countdown, auch wenn zuletzt etwa Two-tone gewählt war. Aussehen unverändert.

## 08.12.2026: Farbschema Spectravue eingebaut, Default und Heat umbenannt

- **Was**: Ein drittes eingebautes Farbschema „Spectravue“ (Schwarz, Blau, Türkis, Grün, Gelb, Orange, Rot, Pink; neun Farben im Abstand 0,125, Kurve `#ff8800`). Neue Tokens `color.waterfallStopsSpectravue`, `color.waterfallLutSpectravue161`, `scopeCurveSpectravue`, `plotCurveSpectravue` und `plotAreaSpectravue` (gen_tokens.py). Die eingebauten Schemata heißen in den Listen jetzt „StyXmtr Default“ und „StyXmtr Heat“. Die gespeicherten Werte `default` und `heat` bleiben, eine vorhandene Wahl gilt also weiter. Eigene Schemata dürfen die drei Namen nicht tragen. Beschrieben in 3.4. Keine neue Komponente.
- **Warum**: Wunsch des Nutzers. Spectravue stammt aus dem SatNOGS-Thread „Waterfall gradients“, wo SatNOGS es für seine Wasserfälle übernommen hat.

## 08.12.2026: Mittlere Bake so hoch wie Versatz, Beschriftung darunter

- **Was**: Im Bereich Baken-Sync. ist der Wasserfall „Mittlere Bake“ jetzt 132 hoch. Darunter, ohne Abstand, steht eine 18 hohe Leiste wie die Zeitachse von „Versatz“: links der untere Rand in kHz, in der Mitte der Hinweis zum Klick auf die Bake, rechts der obere Rand, 11 px `dim` auf `window`. Zusammen sind das 150 wie das Diagramm daneben, beide Anzeigen enden auf derselben Höhe. Die weißen Schildchen im Wasserfall sind weg und mit ihnen die Tokens `edgeTagBg` und `edgeTagText` (gen_tokens.py). Beschrieben in 5.7, Zeile in 3.4 entfernt. Keine neue Komponente.
- **Warum**: Wunsch des Nutzers, die beiden Anzeigen sollen gleich aussehen.

## 08.12.2026: „Levels“ gilt auch für Detail und NF

- **Was**: Die Wasserfälle der Detailansicht (ZF um den VFO, NF samt Spektrogramm) führen ihre Farben wie der große Wasserfall nach: Boden 2 dB unter dem Rauschen, Decke mindestens 25 dB darüber, statt 12 von 160 Stufen. „Levels Ref/Range“ schaltet die Nachführung dort ab, dann gelten Ref.-Pegel und Umfang der Detailansicht. Der Tooltip von „Levels“ sagt das. Beschrieben in 5.3 und 5.7. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers. Detail und NF hatten dieselben groben Sprünge im Rauschen.

## 08.12.2026: Auswahl „Zoom“ im Bereich Bandscope entfernt

- **Was**: Die Auswahl „Zoom“ unter Colors in der Gruppe Bandscope ist weg. Die Zoomstufe wird nur noch in der Liste „Modus“ gewählt (FIX x2 bis FIX x16). Beschrieben in 5.10 und in der Beschreibung der Bandscope-Spalten. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers. Seit die Liste „Modus“ die Zoomstufen anbietet, war die zweite Auswahl doppelt.

## 08.12.2026: Wasserfall mit feineren Abstufungen, Auswahl „Levels“

- **Was**: Die Farbnachführung des großen Wasserfalls legt den Boden 2 dB unter das Rauschen und hält die Decke mindestens 25 dB darüber. Bisher reichten 12 von 160 Stufen, bei 40 dB Umfang also 3 dB: Reines Rauschen lief dann in groben Sprüngen über die ganze Farbskala. Neu ist die Auswahl „Levels“ in der Spalte Wasserfall unter Speed, mit „Auto“ (Nachführung, Vorgabe) und „Ref/Range“ (Farben genau über Ref.-Pegel und Umfang wie im Spektrum, wie bei SDR#). Gespeichert als `ui/waterfallLevels`. Beschrieben in 5.3 und in der Beschreibung der Bandscope-Spalten. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers. Mit einer SDR#-Palette sah das Rauschen wie Salz und Pfeffer aus, Abstufungen fehlten.

## 08.12.2026: Wasserfall leer beim Verschieben im Zoom

- **Was**: Verschiebt der Anwender den Ausschnitt über die Zoom-Leiste (Ziehen, Klick neben den Griff, Mausrad über der Leiste), wird der Wasserfall leer und nimmt keine Zeilen an. 300 ms nach der letzten Bewegung, und erst nach dem Loslassen, schreibt er neu. Das Spektrum läuft weiter. Sprünge des Ausschnitts (VFO-Tasten, Speichertasten, Doppelklick) schieben den Verlauf weiter mit. Beschrieben in 5.10. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers. Der mitgeschobene Verlauf mit den dunklen Streifen am Rand sah unruhig aus.

## 08.12.2026: Seite „Farbschemata“ in den Einstellungen (F3)

- **Was**: Neue Seite 11 „Farbschemata“, alphabetisch in der Tastenleiste. Oben die Auswahl des Schemas mit „Neu“ (Kopie), „Löschen“ (fragt auf der Seite nach), „Importieren…“ und „Exportieren…“. Darunter „Bearbeiten“: Name, Autor, Verlaufsvorschau, Farbfelder mit „Farbe einfügen“ und „Farbe entfernen“ (2 bis 16 Farben), ein Farbfeld für die Kurve, „Speichern“ und „Verwerfen“. Ein Klick auf ein Farbfeld öffnet den Farbdialog des Systems. Default und Heat sind gesperrt. Solange etwas nicht gespeichert ist, zeigen alle Anzeigen den bearbeiteten Stand (Auswahl `preview`, `Theme.scopeColors`), und das Schließen des Fensters fragt nach (K21). Zwei neue Bausteine, nur im Programm: K22 Farbfeld (24 × 24, Radius 2, Rahmen 1 px `border`, gewählt 2 px `highlight`) und K23 Verlaufsvorschau (24 hoch, Radius 2, Rahmen 1 px `border`). Beschrieben in 3.4, 3.9, 4.6, K22, K23 und 11.15. Kein neues Token. Abweichung vom Konzept: Die Schemata stehen in einer Auswahlbox statt in einer Liste links, wie überall in den Einstellungen. „Speichern unter…“ und „Umbenennen“ stecken in „Neu“ und im Namensfeld.
- **Warum**: Wunsch des Nutzers, der Farbeditor kommt als eigene Taste in die Einstellungen (F3 aus KONZEPT_StyXmtr_Farbschemata.md).

## 08.12.2026: Eigene Farbschemata in „Colors“ (F2), Text auf der Seite Registrierung

- **Was**: Die Auswahl „Colors“ im Bereich Bandscope zeigt nach Default und Heat die eigenen Farbschemata, alphabetisch und unter dem Namen, den der Anwender vergeben hat. Fehlt das gewählte Schema, zeigt die Box Default, und Default gilt. Beschrieben in 3.4. Auf der Seite „Registrierung“ der Einstellungen steht oben ein Absatz (Label `text`, umbrechend), warum man sich registriert: kostenlos, unverbindlich, nur um zu erfahren, wer StyXmtr nutzt. In fünf Sprachen übersetzt. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: F2 aus KONZEPT_StyXmtr_Farbschemata.md; den Text zur Registrierung hat er vorgegeben.

## 08.12.2026: Eigene Farbschemata, Stufe F1 (Datenschicht)

- **Was**: Ein Farbschema ist jetzt ein Datensatz statt einer festen Auswahl: Farbliste in gleichem Abstand und Kurvenfarbe (`ScopePalette`, scope_colors.cpp). Default und Heat bleiben eingebaut und mischen genau wie die Tabellen `color.waterfallLut161` und `color.waterfallLutHeat161`. Eigene Schemata liegen als JSON-Dateien im Format der SDR++-Farbkarten in `~/StyXmtr/ColorSchemes/` (`ScopeSchemes`), mit frei wählbarer Kurvenfarbe; Import von SDR++-JSON und WSJT-X/JS8Call-`.pal`, Export als JSON. Die Zeitplots (LinePlot.qml) nehmen Kurve und Füllung aus dem Schema statt fest nach „heat“ zu fragen; ihre Farben stehen jetzt in scope_colors.cpp, die Quellverweise in 3.4 und gen_tokens.py sind nachgezogen. Beschrieben in 3.4 („Own color schemes“). Kein neues Token, keine neue Komponente; die Farben in den Dateien sind Daten des Anwenders.
- **Warum**: Wunsch des Nutzers, beliebig viele eigene Farbschemata unter einem Namen zu speichern. Kurvenfarbe frei wählbar nach seiner Entscheidung. Auswahl in „Colors“ (F2) und Editor als eigene Seite der Einstellungen (F3) folgen.

## 08.12.2026: Zoomstufen in der Liste „Modus“, Speichertasten nehmen den Ausschnitt mit

- **Was**: Die Auswahl „Modus“ im Bereich Bandscope bietet nach „CENT (centre)“ und „FIX (fixed edges)“ auch „FIX x2“ bis „FIX x16“ an, nur die Stufen aus `scope_zooms`. Sie setzt Modus und Zoom; „FIX (fixed edges)“ heißt 1x. Die Zoom-Auswahl bleibt und zeigt dieselbe Stufe. Die Box bleibt 136 breit. Außerdem springen die Speichertasten wie die VFO-Tasten: Liegt die abgerufene Frequenz außerhalb des Ausschnitts, folgt er ihr (`set_frequency` mit `jump`, auch über MIDI und rigctld). Beschrieben in 5.10. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers. Der Zoom soll sich in einem Griff mit dem Modus wählen lassen. Ein Speicherabruf ist ein Sprung wie eine VFO-Taste, und die Frequenz lag sonst unsichtbar neben dem Ausschnitt.

## 08.12.2026: Tune-Tasten mit fester Breite

- **Was**: Die sieben Signaltasten im Bereich Tune sind gleich breit und fest: so breit wie die längste Beschriftung plus 16, mindestens 96. Sie wachsen nicht mehr mit dem Fenster; der Platz rechts bleibt frei wie im Bereich Bandscope. Die Spalten haben `Layout.fillWidth: false`, die Tasten `Layout.preferredWidth`. Beschrieben in 3.8 (Maße). Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers nach der 0.8.0b13. Weil jede Taste `Layout.fillWidth` hatte, füllten die drei Spalten die ganze Breite; bei 2000 px war jede Taste rund 570 px breit.

## 08.12.2026: Rückfrage im Einstellungsfenster wie ein Fenster im Fenster

- **Was**: Die Rückfrage beim Schließen der Einstellungen (K21) hat eine Titelleiste (28 hoch, `shadow`, Titel „Einstellungen schließen?“ fett) und einen 2 px Rahmen in `highlight` statt 1 px `border`; der Inhalt hat 12 Rand. Bleibt ein Popup im Fenster. Beschrieben in K21 und 3.9. Kein neues Token, keine neue Komponente; neu ist nur die Linienbreite 2 px für diesen Rahmen.
- **Warum**: Wunsch des Nutzers, der Dialog war zu unauffällig. Ein eigenes Fenster wurde verworfen (Nutzerentscheidung): Es nähme dem Eingabefeld den Fokus und übernähme damit die Eingabe schon. Eine Abdunklung des Hintergrunds hätte ein neues Token gebraucht.

## 08.12.2026: „CW WPM“ als vierte Spalte im Bereich Senden

- **Was**: Der Schieber für das Tempo der CW-Taste steht nicht mehr unter „Clip auf Hüllkurve“ in Spalte 2, sondern allein in einer vierten Spalte rechts, und heißt „CW WPM“ statt „WPM“. Sichtbar wie bisher nur mit eingerichteter Taste. Fest englisch wie alle Beschriftungen im Hauptfenster (7.2). Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers.

## 08.12.2026: Zoom: grob beim Ziehen, Ausschnitt folgt den VFO-Tasten

- **Was**: Solange der Griff der Zoom-Leiste gezogen wird, rechnet der Dienst mit der Auflösung „coarse“; beim Loslassen gilt wieder die gewählte (`scope_moving`, nicht gemerkt). Nach einer VFO-Taste (VFO A, VFO B, A = B, B = A, A ⇄ B) springt der Ausschnitt zum VFO, wenn dieser außerhalb liegt. Abstimmen mit dem Mausrad bleibt wie am 07.12. entschieden: Der VFO darf aus dem Ausschnitt laufen. Beschrieben in 5.10. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers nach der 0.8.0b12. Beim Schieben mit feiner Auflösung folgte das Bild zu träge; nach dem Umschalten auf einen VFO außerhalb des Ausschnitts war er nicht zu sehen.

## 08.12.2026: Abschnitt „Lizenz“ auf „Über“

- **Was**: Die Seite „Über“ hat über „Mitgeliefert“ einen Abschnitt „Lizenz“: GPL 3 oder später, Copyright, keine Gewährleistung, Quelltext unter github.com/DL1EGL/StyXmtr. Gebaut wie die Nachbarabschnitte (Titel fett in `text`, Satz in `dim`, 12 px). Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers zur Veröffentlichung als Open Source. Die GPL verlangt für Programme mit Bedienoberfläche einen sichtbaren Hinweis auf Lizenz, Gewährleistung und Quelltext (Abschnitt 5 d).

## 07.12.2026: Zoom-Leiste mit eigenem Grund und Rahmen

- **Was**: Die waagerechte Zoom-Leiste im Bandscope hat einen eigenen Grund (`window`) und einen 1 px Rahmen (`border`). Der Griff bleibt der Fusion-Griff wie bei der senkrechten Leiste. Beschrieben in 5.10. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers. Im Dark-Modus war die Leiste vor dem Wasserfall kaum zu sehen, solange der nach einem Wechsel noch schwarz war.

## 07.12.2026: Rückfrage auch bei geänderten Haken und Auswahlen

- **Was**: Die Rückfrage beim Schließen der Einstellungen (K21) kommt jetzt auch, wenn seit dem Öffnen ein Haken oder eine Auswahl geändert wurde. Beide gelten weiter sofort. Die Frage nennt, was geändert ist; „Übernehmen“ behält es, „Verwerfen“ stellt den Stand vom Öffnen wieder her. Beschrieben in 4.6, K21 und 6.1. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers: Geänderte Checkboxen und Auswahlen sollen beim Schließen genauso abgefragt werden wie Eingabefelder.

## 07.12.2026: Einheit „Beacon S/N“ im S-Plot

- **Was**: Die Auswahl Einheit im S-Plot hat einen vierten Wert „Beacon S/N“ (englisch wie alle Auswahlwerte im Hauptfenster). Dann zeigt der Plot das S/N der Bakenerkennung in dB statt des Pegels, die Überschrift heißt „Baken-S/N (Mittlere Bake), letzte 5 min“. Skala alle 5 dB ohne Anker, snapDb 3 und minSpan 12 statt 6 und 24. Beim Wechsel zwischen Pegel und S/N beginnt der Verlauf neu. Beschrieben in 5.5. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers, zum Ausrichten der Schüssel. Auf der Bake zeigt der Pegel immer etwa S9, weil sie der S9-Bezug ist. Das S/N der Bakenerkennung enthält das Rauschen von LNB und Transponder und braucht keine eingerastete Bake.

## 07.12.2026: Haken „2R2T-Modus“ unter TRX-Steuerung

- **Was**: Unter Einstellungen > TRX-Steuerung steht unter der Offset-Kompensation der Abschnitt „2R2T-Modus“ mit Haken und Erklärtext, gebaut wie die Bakenkorrektur (fette Überschrift, HintRow, CheckBox). Nur mit Haken zeigt die Seitenleiste ANT RX1/RX2 und ANT TX1/TX2 über Band und Mode. Ab Werk aus. Beschrieben in der ComboBox-Zeile. Kein neues Token, keine neue Komponente.
- **Warum**: Wunsch des Nutzers. Wer keinen Pluto mit zwei Kanälen nutzt, soll die Antennenwahl nicht sehen. Ohne Haken gelten RX1 und TX1, auch wenn vorher RX2 oder TX2 gewählt war.

## 07.12.2026: Rückfrage beim Schließen der Einstellungen

- **Was**: Hat ein Feld im Einstellungsfenster eine getippte Eingabe, die weder Enter noch ein Fokuswechsel übernommen hat, fragt das Fenster beim Schließen (Fenstertitel oder Esc) nach: „Übernehmen“, „Verwerfen“, „Abbrechen“. Neue Komponente K21 (Rückfrage), gebaut wie das Startfenster aus vorhandenen Tokens: 520 breit, Grund `popup`, Rand `border`, Radius 6, Zeilen 10, Tasten K1 6 auseinander. Beschrieben in 4.6, K21, 6.1, 6.2, 3.8 und 3.9; Lücke im Baukasten als 11.14. Kein neues Token.
- **Warum**: Fehlerbericht des Nutzers: Ein Wert im RX-Offset ging verloren, wenn das Fenster ohne Enter geschlossen wurde. Die Felder übernehmen nur mit Enter oder beim Fokuswechsel, und das Schließen löst beides nicht aus.

## 07.12.2026: Detailansicht tastet bei kleinem Span feiner ab

- **Was**: Detail VFO und Detail NF melden ihren Span an den Dienst. Liegen sonst weniger als 400 Punkte im Bild, teilt der Dienst die Rate vor der FFT durch 2 oder 4 und liefert nur den gezeigten Ausschnitt, bis rund 3 Hz statt 11,7 Hz je Punkt. Aussehen und Bedienung bleiben, kein neues Token.
- **Warum**: Wunsch des Nutzers. Bei kleinem Span wurde die Anzeige grob, weil nur die Oberfläche vergrößerte. Höchstens Teiler 4, sonst reagierte das Bild zu träge.

## 07.12.2026: Zoom-Leiste im Bandscope über dem Bandplan, Doppelklick auf den VFO

- **Was**: Die Zoom-Leiste steht nicht mehr über dem Spot-Streifen, sondern im Bild des Bandscopes unten, direkt über dem Bandplan-Streifen. Sie nimmt keinen Platz mehr, Bandscope und Seitenleiste rücken bei Zoom nicht mehr. Die Linien der Spots enden an ihrer Oberkante. Ein Doppelklick auf die Leiste holt den Ausschnitt zum VFO. Beschrieben in 5.10. Kein neues Token.
- **Warum**: Wunsch des Nutzers. Die Leiste soll im Bandscope liegen, und nach dem Wegdrehen soll der VFO mit einem Griff wieder ins Bild kommen.

## 07.12.2026: Antennenwahl in der Seitenleiste über Band und Mode

- **Was**: „ANT RX1/ANT RX2“ steht jetzt in der Seitenleiste über Band, „ANT TX1/ANT TX2“ über Mode, in einer eigenen Reihe des Rasters aus zwei Spalten (Abstand 6 wie darunter). Die vierten Spalten in den Bereichen Empfang und Senden entfallen. Beide Auswahlen sind ComboBoxen wie Band und Mode, mit dem Namen vor dem Wert; ohne RX2 und TX2 (Firmware 2r2t) fällt die Reihe weg. Beschrieben bei der ComboBox (Komponenten). Kein neues Token.
- **Warum**: Wunsch des Nutzers: Die Antennen sollen neben Band und Mode greifbar sein, ohne erst den Bereich Empfang oder Senden zu öffnen.

## 07.12.2026: Auch die Auswahlen der Seitenleiste geben den Fokus ab

- **Was**: Band, Mode, Filter, NR, AGC und Squelch in der Seitenleiste, das EQ-Preset im Audio-Pult und die Einheit am Frequenzfeld geben den Tastaturfokus ab, sobald sich ihre Liste schließt, wie CtlChoice. Beschrieben in 6.2. Kein neues Token.
- **Warum**: Wunsch des Nutzers nach dem Fehlerbericht zu ANT: Dieselbe Falle hätte nach einer Wahl mit ↓ die Betriebsart, den Filter oder das Band umgestellt, statt abzustimmen.

## 07.12.2026: Auswahlen geben den Fokus nach der Wahl ab

- **Was**: Schließt sich die Liste einer Auswahl (CtlChoice), gibt die Auswahl den Tastaturfokus ab. Die offene Liste lässt sich weiter mit Pfeiltasten, Enter und Esc bedienen. Beschrieben in 6.2. Kein neues Token.
- **Warum**: Fehlerbericht des Nutzers: ANT RX1 sprang auf RX2. Nach einer Wahl mit der Maus behielt die Auswahl den Fokus, und die nächste Pfeiltaste stellte die Antenne um, statt abzustimmen.

## 07.12.2026: Antennenwahl ANT im Bereich Senden

- **Was**: Im Bereich Senden steht rechts neben TBW/Präsenz/High-pass eine vierte Spalte mit der Auswahl „ANT TX1 / ANT TX2“ (CtlChoice wie TBW, Präfix „ANT “). Sie erscheint nur, wenn der Pluto TX2 hat (Firmware 2r2t) und Senden freigegeben ist. Nur vorhandene Bausteine, kein neues Token.
- **Warum**: Wunsch des Nutzers: auch beim Senden zwischen Antenne 1 und 2 umschalten, je Band gemerkt. Umgeschaltet wird nur ohne PTT; der andere Sender bleibt ganz zu.

## 07.12.2026: Zoom gleicht den Rauschboden aus

- **Was**: Mit Zoom ab 2x senkt der Dienst den Bezugspegel des Bandscope-Bildes um 10·log10(Teilung) dB (bei 16x 12 dB). Der Rauschboden bleibt beim Zoomen auf seiner Höhe, die S-Skala rückt mit. Der Schieber Ref.-Pegel zeigt weiter den eingestellten Wert. Beschrieben in 5.10. Kein neues Token.
- **Warum**: Wunsch des Nutzers: Ohne Ausgleich wurde das gezoomte Bild fast schwarz, weil die schmaleren Bins weniger Rauschen fassen, und der Ref.-Pegel musste nach jedem Zoom von Hand nachgestellt werden.

## 07.12.2026: Zoom im großen Bandscope mit Leiste und VFO-Pfeil

- **Was**: Im Bereich Bandscope, Gruppe Bandscope, steht unter Colors die Auswahl „Zoom“ (1x bis 16x, nur in FIX, in CENT gesperrt mit Tooltip). Ab 2x steht ganz oben im Bandscope eine waagerechte ScrollBar, 20 hoch, über die der Ausschnitt durch das Kantenpaar geschoben wird; die Seitenleiste rückt mit. Liegt der VFO außerhalb des Ausschnitts, zeigt am Rand eine Marke mit Dreieck nach außen und VFO-Buchstabe die Seite. Beschrieben in 5.10 und 5.4, K7 ergänzt. Nur vorhandene Bausteine (CtlChoice, ScrollBar, Marke der VFO-Linie), kein neues Token.
- **Warum**: Wunsch des Nutzers nach dem Vorbild SDR Console: Zoom über eine Auswahl, Mausrad bleibt beim VFO, der VFO darf aus dem Ausschnitt laufen, Abstimmen per Klick, Leiste über dem Bandscope, Pfeil am Rand. Anders als der Zoom vom 05.12. hängt dieser nicht am VFO und rechnet mit feinerer Auflösung.

## 07.12.2026: Antennenwahl ANT im Bereich Empfang

- **Was**: Im Bereich Empfang steht rechts neben NR eine vierte Spalte mit der Auswahl „ANT RX1 / ANT RX2“ (CtlChoice wie AGC, Filter und NR, Präfix „ANT “). Sie erscheint nur, wenn der Pluto RX2 hat (Firmware 2r2t). Die Spalte ist so breit wie die anderen. Nur vorhandene Bausteine, kein neues Token.
- **Warum**: Wunsch des Nutzers: zwischen Antenne 1 und 2 umschalten, je Band gemerkt. Am Pluto Plus gemessen: Umschalten im laufenden Empfang kostet im Median 19 ms.

## 06.12.2026: Netzpuffer der CW-Taste

- **Was**: Auf der Seite „CW-Taste“ steht unter „Mithörton“ der Zwischentitel „Im Netz“ mit einem Schieber „Netzpuffer“ (0 bis 500 ms, ab Werk 150 ms) und der Erklärung rechts. Er gilt für ESP32 und FTDI gleichermaßen. Nur vorhandene Bausteine (CtlSlider, HintRow), kein neues Token.
- **Warum**: Stufe K7 des CW-Tasteingangs: Im Netz (RemoteRig) tastet der Dienst die Flanken um den Netzpuffer später, damit das Zittern der Leitung die Zeichen nicht verzerrt.

## 06.12.2026: CW-Taste mit Quellenwahl (ESP32 oder FTDI)

- **Was**: Auf der Seite „CW-Taste“ ersetzt eine Reihe Fusion-RadioButtons („Aus“, „ESP32-Keyer“, „FTDI-Adapter“) unter dem Zwischentitel „Quelle“ den Haken „CW-Taste über ESP32-Keyer“. Je nach Wahl stehen darunter Schnittstelle, Live-Zeile und Fundliste des ESP32 oder des FTDI-Adapters; die Erklärung rechts nennt beim FTDI die Verdrahtung, und der Abschnitt „Mithörton“ fehlt dann, weil es am FTDI keinen gibt. Der WPM-Schieber im Bereich Senden erscheint bei beiden Quellen. Nur vorhandene Bausteine, kein neues Token.
- **Warum**: Stufe K3 des CW-Tasteingangs: Taste oder Paddles am FTDI-Adapter, nur eine Quelle zur Zeit.

## 06.12.2026: Einstellungsseite „CW-Taste“ und WPM im Bereich Senden

- **Was**: Neue Seite „CW-Taste“ in den Einstellungen, gebaut wie PTT-Steuerung: Zwischentitel „ESP32-CW-Keyer“ (Haken, Schnittstelle, Suchen, Live-Zeile), „Geben“ (Betrieb, WPM, Gewicht, Paddles vertauschen) und „Mithörton“ (Haken, Tonhöhe, Lautstärke), rechts je die Erklärung. Im Bereich Senden steht unter „Clip auf Hüllkurve“ ein Schieber „WPM“ in derselben kompakten Form wie die anderen, nur wenn der Keyer eingeschaltet ist. Nur vorhandene Bausteine (CheckBox, ComboBox, CtlSlider, HintRow), kein neues Token.
- **Warum**: Stufe K5 des CW-Tasteingangs: Der ESP32-Keyer aus K4 braucht eine Bedienung, das Tempo soll beim Funken griffbereit sein.

## 05.12.2026: Tune in drei Spalten, Sine 50% und Sine 25%

- **Was**: Im Bereich Tune stehen die Signaltasten jetzt in drei Spalten untereinander statt in einer Reihe: Sine, Sine 50%, Sine 25% | Two-tone, Pulsed tone | Noise, Speech noise. Neu sind Sine 50% und Sine 25% (1000 Hz mit halber und viertel Amplitude). Senkrechter Abstand 4, waagrecht weiter 8, gleiche Tasten wie bisher, kein neues Token.
- **Warum**: Wunsch des Nutzers: leisere Sinus-Töne zum Abstimmen, nach Art geordnet.

## 05.12.2026: Bakenkorrektur abschaltbar

- **Was**: Unter Einstellungen → TRX-Steuerung zwischen Offset-Kompensation und Höchstleistung der Zwischentitel „Bakenkorrektur“ mit einer Fusion-CheckBox „Bakenkorrektur“ und der Erklärung daneben (HintRow), ab Werk an. Ist sie aus, hängt Baken-Sync. an den Versatz und die Bakenzeile der Statusleiste den Zusatz „· Korrektur aus“ an; die Zustandsspalte in Baken-Sync. ist dafür fest breiter bemessen, damit nichts springt. Nur vorhandene Bausteine, kein neues Token.
- **Warum**: Wunsch des Nutzers: Bei Stationen mit GPS-gerastetem Pluto und LNB soll eine Fehlrastung der Bake die Empfangsfrequenz nicht verschieben können.

## 05.12.2026: TX abgleichen wieder entfernt

- **Was**: Der Abschnitt „TX abgleichen“ in Einstellungen → TRX-Steuerung (Knopf, Pegelgrenze, Ergebnis, „Offset übernehmen“) ist wieder heraus, ebenso die rigctld-Befehle TX_CAL, TX_CAL_APPLY und TX_CAL_RUNNING. Die Seite sieht wieder aus wie vor dem 05.12.2026. Kein Token betroffen.
- **Warum**: Wunsch des Nutzers nach mehreren Läufen am Gerät: Bei seiner Station steht das Echo schon bei der kleinsten Leistung etwa auf Bakenhöhe, und die Bake ragt nur rund 15 dB aus dem Rauschen. Damit passt kein Echo zwischen Nachweisgrenze und Pegelgrenze.

## 05.12.2026: Seite „Audio“ und feste Pegel der Datenarten

- **Was**: Die Einstellungsseite „Ton“ heißt jetzt „Audio“ und steht damit vorn in der Leiste. Unter den Auswahlen für USB-D/LSB-D und CW-D/CW-R-D (Ausgang und Eingang) je eine Zeile „Pegel“ mit Eingabefeld in dB (120 breit wie das Pegelfeld des Eingangs), ab Werk 0 dB, −30 bis +12 dB. Nur vorhandene Bausteine, kein neues Token.
- **Warum**: Wunsch des Nutzers: In den Datenarten gelten feste Pegel statt AF und AF-Sets.

## 05.12.2026: FreeDV auf dem ganzen NB-Transponder

- **Was**: Unter Einstellungen → TRX-Steuerung ganz unten der Zwischentitel „FreeDV“ mit einer Fusion-CheckBox „FreeDV auf dem ganzen NB-Transponder“ und der Erklärung rechts daneben (HintRow), ab Werk aus. Nur vorhandene Bausteine, kein neues Token.
- **Warum**: Wunsch des Nutzers: RADE und RADE V2 auf Wunsch auf dem ganzen Schmalbandtransponder statt nur im DIGI-Bereich.
- **Nachtrag**: Der Erklärtext nennt jetzt auch, dass mit Haken der Wechsel auf RADE nicht mehr auf 10489,640 MHz springt. Kein neues Token.

## 05.12.2026: Wellenform von links nach rechts

- **Was**: Die Wellenform (Waveform) in der Detailansicht ist gespiegelt wie das Spektrogramm: das Neueste links, die Zeit läuft nach rechts. Die Achse beginnt links mit „0“ und zählt in Millisekunden zurück („−2 ms“ …). Kein neues Token.
- **Warum**: Wunsch des Nutzers, gleiche Laufrichtung wie das Spektrogramm.

## 05.12.2026: Spektrogramm von links nach rechts

- **Was**: Im Spektrogramm der NF steht die neueste Spalte links, die Zeit läuft nach rechts (vorher rechts nach links). Die Sekundenachse darunter beginnt mit „0“ links. Kein neues Token.
- **Warum**: Wunsch des Nutzers.

## 05.12.2026: Fehlerbericht unten neben Registrierung

- **Was**: Die Taste „Fehlerbericht“ steht in den Einstellungen nicht mehr in der Knopfleiste oben, sondern rechts unten links neben „Registrierung“ (Fehlerbericht, Registrierung, Über; je 120 breit, Abstand 6). Kein neues Token.
- **Warum**: Wunsch des Nutzers; der Fehlerbericht gehört wie Registrierung und Über nicht zu den Einstellungen im engeren Sinn.

## 05.12.2026: Farbschema für alle Bandscope-Anzeigen

- **Was**: Im Bereich Bandscope steht unter Window die Auswahl „Colors“ (CtlChoice mit `prefix`, Default und Heat), gespeichert als `ui/scopeColors`. Default ist die bisherige Palette von PlutoTRX. Heat ist neu: elf Stützstellen von Schwarz über Violett, Magenta, Rot und Orange bis Weiß, gemessen an der Spektrogramm-Vorlage des Nutzers. Das Schema gilt für Bandscope, Detail, NF, Bakenwasserfall, S-Plot und MM-Bake; im Schema Heat sind Spektrumkurve und Verläufe orange. Die Paletten stehen jetzt an einer Stelle (scope_colors.cpp) statt doppelt in waterfall_item.cpp und trace_item.cpp. Neue Tokens: `color.waterfallStopsHeat`, `color.waterfallLutHeat161`, `scopeCurveHeat`, `plotAreaHeat`, `plotCurveHeat`. Fundstellen nachgezogen.
- **Warum**: Wunsch des Nutzers, ein zweites Farbschema nach seiner Vorlage.

## 05.12.2026: Bandscope / Spektrum in drei Spalten

- **Was**: Die Gruppe Spektrum steht in drei Spalten nebeneinander: Resolution und Smoothing; Peak, Peak label und Unit; Max hold mit dem Haken „Max Hold geglättet“. Die Überschrift steht über allen dreien, zwischen den Spalten 28 wie zwischen den Gruppen. Kein neues Token. K7 (CtlChoice) und Fundstellen nachgezogen.
- **Warum**: Wunsch des Nutzers; sieben Zeilen untereinander machten den Bereich hoch.

## 05.12.2026: Glättung von Darstellung nach Bandscope

- **Was**: Die Glättung des Spektrums steht nicht mehr unter Einstellungen > Darstellung, sondern als Auswahl „Smoothing“ (Off, low, medium, high; CtlChoice mit `prefix`, Text fest englisch wie die anderen Auswahlen) im Bereich Bandscope, Spalte Spektrum, unter Resolution. Gespeichert wird weiter `ui/smoothing`. Kein neues Token. Fundstellen in SettingsDialog.qml (−12 Zeilen) und RigControls.qml (+14 Zeilen) in DESIGN.md und `gen_tokens.py` nachgezogen.
- **Warum**: Wunsch des Nutzers. Die Glättung gehört zum Spektrum, und dort stehen jetzt alle Einstellungen der Kurve beisammen.

## 05.12.2026: Haken „Max Hold geglättet“

- **Was**: Im Bereich Wasserfall steht unter der Auswahl „Max hold“ der Haken „Max Hold geglättet“ (CtlCheck, kein neues Token). Mit Haken übernimmt Max Hold die Glättung des Spektrums, ohne Haken (Vorgabe) wie bisher die Rohdaten. Beschrieben in 5.2 bei Max Hold; Fundstellen in Main.qml und RigControls.qml in DESIGN.md und `gen_tokens.py` um die neuen Zeilen nachgezogen.
- **Warum**: Wunsch des Nutzers. Aus den Rohdaten liegt die Linie weit über der geglätteten Kurve; wer sie lieber nah an der Kurve sieht, kann das jetzt wählen.

## 05.12.2026: Bandscope in drei Gruppen mit Überschrift

- **Was**: Die Auswahlen im Bereich Bandscope stehen in drei Spalten mit Überschrift wie „Instrumente“ (fett, `dim`): Bandscope (Window), Wasserfall (Speed), Spektrum (Resolution, Peak, Peak label, Max hold, Max Hold geglättet, Unit). Kein neues Token. Fundstelle RigControls.qml:701 wurde 706 (DESIGN.md, `gen_tokens.py`).
- **Warum**: Wunsch des Nutzers: sichtbar machen, was für Spektrum, Wasserfall oder beide gilt.

## 05.12.2026: Bereich Wasserfall heißt Bandscope

- **Was**: Die Bereichstaste „Waterfall“ heißt in allen Sprachen „Bandscope“, ebenso der Titel des Bereichs, der Name in MIDI und MX-Konsole und der Bereich im Hinweis zum Layout unter Einstellungen > Darstellung. Die Anzeige selbst bleibt Spektrum und Wasserfall. Kein neues Token.
- **Warum**: Wunsch des Nutzers.

## 05.12.2026: Registrierung neben „Über“ rechts unten

- **Was**: Die Taste „Registrierung“ im Einstellungsfenster steht nicht mehr in der Knopfleiste, sondern rechts unten links neben „Über“, Abstand 6 wie in der Leiste (4.6). Kein neues Token.
- **Warum**: Wunsch des Nutzers.

## 05.12.2026: Layout 3 mit Zoom entfernt, Span ±2.5 kHz

- **Was**: Layout 3 und die Auswahl „Zoom“ sind wieder heraus; ein gemerktes Layout 3 gilt als Layout 2, über dem großen Wasserfall steht in allen Layouts wieder Modus (CENT/FIX). Die Auswahl „Span“ beginnt jetzt bei „±2.5 kHz“ (`s2_5`, auch über rigctld). Der Verlauf wandert in CENT weiter mit. Kein neues Token. 4.2 gekürzt; Fundstellen in Main.qml in DESIGN.md und `gen_tokens.py` um die entfallenen Zeilen nachgezogen.
- **Warum**: Wunsch des Nutzers nach dem Vergleich am Gerät: Der Zoom teilte nur die Span und zeigte dasselbe Bild wie CENT mit kleinerer Span. Eine Bedienung statt zwei; die schmale Span bleibt für CW und die Bake.

## 05.12.2026: Zoom 8x in Layout 3

- **Was**: Die Auswahl „Zoom“ über dem großen Wasserfall (Layout 3) bietet zusätzlich „8x“; der Dienst teilt die Span durch 8 (`scope_zoom` = `x8`). Kein neues Token, die Box bleibt 136 breit. Beschrieben in 4.2.
- **Warum**: Wunsch des Nutzers.

## 05.12.2026: Einstellungen sortiert, EQ-Reihen bündig, NF-Spektrogramm

- **Was**: (1) Die Knöpfe im Einstellungsfenster stehen alphabetisch in der eingestellten Sprache; „Über“ steht allein rechts unten im Fenster (4.6). (2) Im Bereich Audio schließen „Monitor“ und „Delete“ rechts mit dem Band 3,15k ab; Preset-Auswahl und Namensfeld werden dafür länger (K18). (3) Die NF der Detailansicht kann ein Spektrogramm zeigen: Frequenz senkrecht, Zeit waagerecht von rechts nach links, Auswahl „Spectrogram“ (5.7). Keine neuen Tokens; die Skala nutzt `plotTickLine` und `plotTickText` wie der Verlauf.
- **Warum**: Wünsche des Nutzers.

## 05.12.2026: Eingabefelder im Dunkelmodus mit eigenem Grund

- **Was**: Die Rolle `field` ist dunkel jetzt `#24242c` (wie `pane`, LogRunner surface-alt) statt `#1a1a20`. Damit heben sich TextField, SpinBox, editierbare ComboBox und der Kasten von CtlCheck vom Fenstergrund ab; der Fusion-Rahmen `outline` (`#131317`) steht jetzt als dunkle Kante zwischen zwei Flächen. Hell bleibt alles, wie es ist. Der Verlauf (LinePlot, SgLinePlot) zeichnet seinen Grund nun mit `window`, damit er unverändert aussieht. Beschrieben in 3.1 und 5.5.
- **Warum**: Meldung des Nutzers; im dunklen Design waren Feld und Fenster gleich (`#1a1a20`), der Rahmen fast schwarz, und man sah nicht, wo man etwas eingeben kann (z. B. TX-Konverter unter TRX-Steuerung).

## 05.12.2026: Taste Monitor im Bereich Audio

- **Was**: Rechts neben der Preset-Auswahl des Equalizers steht die Taste „Monitor“, gebaut wie „EQ“ (checkable, `highlighted`, Abstand 6). Ist sie an, läuft das Mikrofon nach Mic NR, EQ und Verstärkung zum Audioausgang, gemischt hinter dem Abgriff für die Anti-VOX und mit der AF-Lautstärke. Kein neues Token, keine neue Komponente. Beschrieben unter K18; Fundstellen für EQ-Strich und EQ-aus-Deckkraft nachgezogen.
- **Warum**: Wunsch des Nutzers; das Mikrofon mit dem Equalizer abstimmen, ohne auf Sendung zu gehen.

## 05.12.2026: Einstellungen als eigenes Fenster wie ein kleines Hauptfenster

- **Was**: Die Einstellungen sind kein Popup im Hauptfenster mehr, sondern ein eigenes Fenster mit Fenstertitel „StyXmtr · Einstellungen“, Grund `window` und derselben Palette wie das Hauptfenster, ohne Statuszeile. Modal, Esc schließt, Größe und Lage werden gemerkt (Start 760 × 600, mindestens 560 × 400). Statt der Reiterleiste wählt eine Knopfleiste wie die Bereichstasten die Seite (120 breit, Abstand 6, Wahl wie K2), darunter Linie und Seitentitel wie ein Bereich (K13). Die Ränder sind die des Hauptfensters: Knopfleiste und Linie ab 8, Inhalt ab 16, rechts 16 vor der Bildlaufleiste, die am Fensterrand steht und bei Überlauf fest sichtbar ist (11.4 damit behoben). Der Knopf „Schließen“ entfällt. Keine neuen Werte außer den Fenstermaßen `settingsWindow*`; `dialogMaxWidth`, `dialogMaxHeight` und `dialogMargin` bleiben als Popup-Muster für Apps ohne zweites Fenster (LogRunner). Beschrieben in 4.3, 4.6, 3.8 und APPLY.md 2.1; Fundstellen in SettingsDialog.qml nachgezogen, dabei auch die schon vorher verrutschten (Konsolenbild, Logo, Fehlerbericht, Zeitgeber).
- **Warum**: Wunsch des Nutzers; die Einstellungen sollen aussehen wie ein kleines Hauptfenster mit Fenstertitel und denselben Abständen zum Fensterrand, nur ohne Statuszeile. Bisher stand in 4.3 „Zweites Fenster gibt es nicht“; das gilt jetzt nur noch für alles außer den Einstellungen.

## 05.12.2026: Taste Mic NR im Bereich Audio

- **Was**: Unter VU-Meter und Verstärkung steht die Taste „Mic NR“, gebaut wie „+20 dB“ (checkable, `highlighted`), linksbündig darunter in der Spalte Mikrofon. Kein neues Token, keine neue Komponente. Beschrieben unter K18.
- **Warum**: Wunsch des Nutzers; der neue Rauschfilter fürs Mikrofon (GTCRN über ONNX Runtime) soll dort ein- und ausgeschaltet werden, damit Tastaturklappern die VOX nicht mehr auslöst.

## 05.12.2026: Mittenfrequenz im Bakenwasserfall rot

- **Was**: Der Bakenwasserfall (Baken-Sync.) zeigt seine Mittenfrequenz als durchgezogene 1-px-Linie in `vfoMarker`, wie die VFO-Linie im großen Wasserfall, in allen drei Layouts. Die gelbe gestrichelte Marke der Bake bleibt und liegt darüber. Neue Eigenschaft `centerColor` am TraceItem, kein neues Token; das Literal ist wie in der Detailansicht unter 11.13 vermerkt. Beschrieben in 5.7.
- **Warum**: Wunsch des Nutzers; so sieht man, wie weit die Bake von der Mitte liegt.

## 05.12.2026: Layout 3 mit Zoom, Wasserfall wandert beim Abstimmen mit

- **Was**: Neues Layout 3 (Einstellungen > Darstellung): wie Layout 2, im großen Wasserfall steht statt Modus (CENT/FIX) die Auswahl „Zoom“ mit 1x, 2x und 4x (K7, kein neues Token). CENT gilt dort fest; der Zoom teilt die Span und wird im Dienst neu gerechnet (`scope_zoom`). Außerdem wandert der Verlauf in CENT beim Abstimmen in allen Layouts mit, frei werdende Ränder sind dunkel. Beschrieben in 4.2 und 5.3; Fundstellen in `gen_tokens.py` und DESIGN.md nach den neuen Zeilen nachgezogen.
- **Warum**: Wunsch des Nutzers; nach Rückfrage teilt der Zoom die Span (echte Auflösung statt gestreckter Punkte) und der Verlauf wandert mit, damit Spuren unter ihrer Frequenz bleiben.

## 04.12.2026: Überschriften RX-Mute und Roger-Peep brechen um, statt überzulaufen

- **Was**: Die beiden Überschriften über RX-Mute und Roger-Peep im Bereich Audio sind höchstens so breit wie ihr Knopf (80) und brechen bei Bedarf in eine zweite Zeile um (`wrapMode: Text.WordWrap`, AudioPanel.qml). Unter Windows mit Segoe UI bleibt alles einzeilig. tst_app prüft jetzt die gezeichnete Breite (`contentWidth`) in allen sechs Sprachen.
- **Warum**: Am Pi ist die Systemschrift breiter: „RX mute on TX“ brauchte dort 101 px und lief wieder in „Roger beep“ hinein (Testlauf des Pi-Baus 0.7.1b16).

## 04.12.2026: Filter nur noch in der Detailansicht, beide Kanten gestrichelt

- **Was**: Der große Wasserfall zeigt nur noch die rote VFO-Linie (keine Filterfläche, keine Filterkante). In der Detailansicht (ZF-Hälfte) bleibt die rote durchgezogene VFO-Linie; Anfang und Ende des gewählten Filters (FIL 0 bis FIL 3) sind je eine rot gestrichelte Linie in `markerColor`, dazwischen die Fläche `passband` = #1affffff (Weiß, 90 % transparent, vorher deckender). Die Kanten kommen aus den neuen rx_settings-Schlüsseln `filter_low`/`filter_high` (Hz relativ zum VFO, aus dem Kanalfilter; LSB gespiegelt, CW mittig). Beschrieben in 5.3 und 5.7.
- **Warum**: Wunsch des Nutzers; im großen Wasserfall soll nur die VFO-Frequenz stehen, in der Detailansicht der genaue Filterbereich mit Anfangs- und Endfrequenz.

## 04.12.2026: Auswahlen ohne Doppelpunkt nach dem Namen

- **Was**: In den Auswahlen mit vorangestelltem Namen steht kein Doppelpunkt mehr: „Band 13cm/3cm“, „Mode USB“, „Filter FIL 2“, „NR Off“ in der Seitenleiste, ebenso AGC, Filter, NR, TBW, High-pass, Resolution, Speed, Window, Peak, Unit, Peak label und Max hold (`prefix` in CtlChoice). Beschrieben in K6 und K7.
- **Warum**: Wunsch des Nutzers.

## 04.12.2026: Überschrift RX-Mute kürzer

- **Was**: Die Übersetzungen der Überschrift „RX-Mute“ im Bereich Audio heißen jetzt „RX mute on TX“ (vorher „RX mute on transmit“), „Silenciar RX en TX“, „Coupure RX en TX“, „Muto RX in TX“ und „Silenciar RX em TX“. Die Überschrift ist so breit wie ihr Knopf (80); tst_app prüft das jetzt in allen sechs Sprachen.
- **Warum**: Wunsch des Nutzers; die lange Fassung lief in „Roger-Peep“ hinein, in Spanisch, Französisch, Italienisch und Portugiesisch ebenso.

## 04.12.2026: Fußschalter im Reiter PTT-Steuerung

- **Was**: Unter dem USB-Relais ein zweiter Block „Fußschalter (serieller Eingang)“: Zwischentitel wie „USB-Relais (CH340)“, darunter eine HintRow mit CheckBox, GridLayout (Schnittstelle, Leitung, Verhalten als Fusion-ComboBox 200 breit, „Suchen“ als Button), CheckBox „Umkehren“ und zwei Zeilen 12 px. Die Live-Zeile zeigt „COM5: Schalter offen“ in `dim`, „gedrückt“ in `good`, ohne Adapter den Grund in `warn`; Zusätze mit „  ·  “ (7.2). Keine neuen Tokens, keine neue Komponente.
- **Warum**: Wunsch des Nutzers; PTT per Fußschalter an CTS, DSR oder DCD eines FTDI-Adapters.

## 04.12.2026: Filterkante gestrichelt rot

- **Was**: Bei USB/LSB begrenzt eine gestrichelte 1-px-Linie in `vfoMarker` den hellen Durchlass auf der Seite gegenüber der VFO-Linie, im Hauptwasserfall und in der Detailansicht (ZF). Kein neues Token: Farbe und Strichart wie beim Sende-VFO im Split, nur ohne Marke. Beschrieben in 5.4 und 5.7.
- **Warum**: Wunsch des Nutzers; auf schwachem Wasserfall war das Ende des Filters schwer zu sehen.

## 04.12.2026: Knopf- und Auswahlreihen überall 6 px auseinander, Window gekürzt

- **Was**: `controlRow` 24 statt 32, die Reglerzeilen in Empfang, Senden, Wasserfall, Ton, FreeDV und Band stehen 6 auseinander (vorher 32 hoch plus 5, also 13 Luft). Ebenso 6 statt 4 oder 5: VFO-Block, Mute-Tasten, Bereichstasten der Seitenleiste, Speicher, Voice-Keyer, Recording, S-Plot. In der Auswahl Window heißt Blackman-Harris jetzt „Black.-Harris“, damit die Box 150 breit bleibt wie Resolution und Speed.
- **Warum**: Wunsch des Nutzers; nach Rückfrage 6 px überall, rechts wie links.

## 04.12.2026: Gleiche Abstände bei Band, Filter und Auto notch

- **Was**: In der Seitenleiste stehen die Reihen Band/Mode, Filter/NR, Auto notch/AGC und die Squelch-Reihe jetzt alle 6 px auseinander (`rowSpacing` 6 statt 2 plus 4 px Rand über Auto notch; die Squelch-Reihe rückt mit `Layout.topMargin: -4` an, weil die Spalte der Seitenleiste 10 Abstand hat).
- **Warum**: Wunsch des Nutzers; ohne die Überschriften war der Abstand zwischen Band und Filter nur noch 2 px.

## 04.12.2026: Tasten und Auswahlen englisch, Namen in den Werten

- **Was**: Tasten und Auswahlwerte im Hauptfenster sind in allen Sprachen gleich und englisch, ohne `qsTr` (Seitenleiste, Bereichstasten, Reiter, Bereiche, Statuszeile „Settings“); der Einstellungsdialog bleibt übersetzt. In der Seitenleiste entfallen die Überschriften Band, Mode, Filter und NR, der Name steht vor dem Wert („Band: 13cm/3cm“). Ebenso in Empfang (AGC, Filter, NR), Senden (TBW, High-pass) und Wasserfall (Resolution, Speed, Window, Peak, Unit, Peak label, Max hold): neue Eigenschaft `prefix` in CtlChoice statt der Beschriftung links. Squelch heißt jetzt „SQL-Off“, „SQL-Level“, „SQL-Level&Voice“. Die Bereichstasten sortieren nach dem englischen Namen; die Titel der Bereiche bleiben übersetzt. Regel in 7.2, Ausnahme in R13.
- **Warum**: Wunsch des Nutzers; die Bedienung sieht in jeder Sprache gleich aus, die Werte sagen selbst, wozu sie gehören. Bewusst gegen die bisherige Regel R13 (alles übersetzt), nach Rückfrage: englisch, nur Hauptfenster.

## 04.12.2026: Linien auch für FreeDV-Marke und DX-Spots

- **Was**: Die gestrichelte senkrechte Linie, die bisher nur die Speicher hatten, gibt es jetzt für jede Beschriftung im Spot-Streifen: FreeDV-Marke in `good`, DX-Spots in `scaleText`, jeweils mit halbierten RGB-Kanälen. `scaleText` statt `text`, weil `text` im hellen Design fast schwarz ist und auf dem immer dunklen Wasserfall nicht zu sehen wäre.
- **Warum**: Wunsch des Nutzers; die Marken sollen sich gleich verhalten.

## 04.12.2026: Max Hold im Spektrum

- **Was**: Auswahl „Max Hold“ im Bereich Wasserfall (Aus, 3 s, 10 s, 30 s, Dauer). Über der Spektrumkurve liegt eine dünne weiße Linie mit den höchsten Pegeln je Frequenz; neues Token `scopeHold` (`#99ffffff`), Beschreibung in 5.2.
- **Warum**: Wunsch des Nutzers, nach dem Vorbild des IC-7300MKII; schwache, kurze Signale bleiben so sichtbar.

## 04.12.2026: Squelch ohne Beschriftung

- **Was**: Die Zeile „Squelch“ über der Auswahl in der Seitenleiste entfällt. Die Auswahl heißt jetzt „SQL-Aus“, „SQL-Pegel“, „SQL-Pegel&Voice“ (in den Übersetzungen entsprechend, etwa „SQL-Level&Voice“); Tooltip, Handbuch 5.7 und Fotos nachgezogen.
- **Warum**: Wunsch des Nutzers; spart eine Zeile, die Werte sagen selbst, worum es geht.

## 03.12.2026: Zahlen einheitlich nach der gewählten Sprache

- **Was**: Alle angezeigten Zahlen laufen über `Theme.num` (QML) bzw. `QLocale()` (C++). Die Sprache in den Einstellungen bestimmt Dezimal- und Tausendertrenner (deutsch „10.489.800,000 kHz“, englisch „10,489,800.000 kHz“). Vorher galt mal Punkt (`toFixed`), mal fest Deutsch, mal die Systemsprache. Auch Uhrzeit, Sortierung der Bereichstasten, Platzhalter im Frequenzfeld und LNB-Feld folgen der gewählten Sprache. Neue Regel R16, Prüfschritt 6 in `check_tokens.py`, Token `numberFormat`.
- **Warum**: Wunsch des Nutzers nach der Inventur (DESIGN.md 11.3).

## 03.12.2026: Design-Dokumentation in `design/`

- **Was**: `design/` angelegt mit DESIGN.md, tokens.json, APPLY.md, check_tokens.py und frischen Referenzfotos (screenshots/, Stand d39f6fc). Inhalt aus `styleguide/STYLEGUIDE.md` übernommen, auf den heutigen Code abgeglichen (alle Fundstellen umgerechnet) und um Interaktion, Sprache, Konsistenzregeln, Inkonsistenzen und Pflege ergänzt. `tokens.json` ersetzt `styleguide/design-tokens.json`; `gen_tokens.py` schreibt jetzt dorthin. Pflege-Regeln in der CLAUDE.md der Projektwurzel.
- **Warum**: eine verbindliche Quelle für das Design, die auch andere Projekte nutzen können.

## 03.12.2026: Strich zwischen Low Cut und EQ, FreeDV-Marke (0.7.1b6)

- **Was**: senkrechter Strich 1 px `border` zwischen Low Cut und den EQ-Bändern (AudioPanel); feste Marke „FreeDV“ im Spot-Streifen, 11 px fett `good`; Haken für die Marke im Bereich FreeDV.
- **Warum**: Low Cut ist ein Hochpass, kein Band (wie in LogRunner); Anruffrequenz sichtbar. Commits 7dc783a, d717046.

## 02.12.2026: AF-Sets, MIC-Regler, Detailansicht, Rollleisten (0.7.1b2 bis b4)

- **Was**: Reihe „AF-Set 1 | AF-Set 2“ über AF in der Seitenleiste (Auswahltaste K2, nicht abwählbar); MIC-Regler unter AF (kompakt 56/100); Titel „Audio (AF-Set n)“; Detailansicht mit roter 0-Linie (`vfoMarker`) und Filterfläche (`passband`); Rollleiste im Hauptfenster bei Überlauf immer sichtbar; Zwischentitel im Einstellungsdialog 12 px fett.
- **Warum**: Wünsche des Nutzers. Commits d97e40f, fd6cacc, 6a287f0, 646c133, 74c7ced, 9893c82.

## 02.12.2026: Styleguide

- **Was**: `styleguide/` mit STYLEGUIDE.md, Tokens (CSS, C++, QSS, QML), Baukasten `StyleGuide`, StyleGallery, Prüfwerkzeugen.
- **Warum**: StyXmtr-Aussehen auf LogRunner übertragen. Commit 6922143.
