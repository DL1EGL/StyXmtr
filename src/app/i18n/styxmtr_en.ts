<?xml version='1.0' encoding='utf-8'?>
<TS version="2.1" language="en" sourcelanguage="de">
<context>
    <name>AltModemPanel</name>
    <message>
        <location filename="../qml/AltModemPanel.qml" line="13" />
        <source>Für %1 fehlen %2 dB.</source>
        <translation>%2 dB short of %1.</translation>
    </message>
    <message>
        <location filename="../qml/AltModemPanel.qml" line="15" />
        <source>Stellt den Mode wie empfohlen ein. Die Empfehlung lässt 2 dB Reserve und gilt für das S/N an Ihrer Station.</source>
        <translation>Sets the mode as recommended. The recommendation leaves 2 dB in reserve and applies to the S/N at your station.</translation>
    </message>
    <message>
        <location filename="../qml/AltModemPanel.qml" line="16" />
        <source>Sucht im Empfangston nach Sendungen des ALT-Modems. USB-D einstellen, oder USB ohne NR und Auto-Notch. Während der eigenen Sendung pausiert der Empfang.</source>
        <translation>Looks for ALT-Modem transmissions in the receive audio. Set USB-D, or USB without NR and auto notch. Reception pauses while you transmit.</translation>
    </message>
    <message>
        <location filename="../qml/AltModemPanel.qml" line="17" />
        <source>Sendet den Text als kleine Textdatei, im Mode aus „Senden mit“. Stop unter „Zum Senden“ bricht ab.</source>
        <translation>Sends the text as a small text file, in the mode from “Send with”. Stop under “To send” breaks off.</translation>
    </message>
    <message>
        <location filename="../qml/AltModemPanel.qml" line="18" />
        <source>Experimentelle Funktion. ALT steht für Adaptive LDPC Transfer, ein eigenes Verfahren von StyXmtr. Die Gegenstation braucht ebenfalls StyXmtr. Signale und Nachfordern fehlender Segmente sind über QO-100 im Selbsttest geprüft, mit einer zweiten Station noch nicht.</source>
        <translation>Experimental function. ALT stands for Adaptive LDPC Transfer, StyXmtr’s own mode. The other station needs StyXmtr too. The signals and requesting missing segments have been tested over QO-100 in the self-test, but not yet with a second station.</translation>
    </message>
    <message>
        <location filename="../qml/AltModemPanel.qml" line="30" />
        <source>Oben am sichersten, unten am schnellsten. Nötiges S/N: BPSK 1/2 −3 dB, QPSK 1/2 0 dB, QPSK 3/4 3 dB, 8PSK 2/3 6 dB, 16APSK 2/3 8 dB, 16APSK 3/4 10 dB. Beim Empfang erkennt StyXmtr den Mode selbst.</source>
        <translation>Safest at the top, fastest at the bottom. S/N needed: BPSK 1/2 −3 dB, QPSK 1/2 0 dB, QPSK 3/4 3 dB, 8PSK 2/3 6 dB, 16APSK 2/3 8 dB, 16APSK 3/4 10 dB. When receiving, StyXmtr recognises the mode by itself.</translation>
    </message>
    <message>
        <location filename="../qml/AltModemPanel.qml" line="40" />
        <source>Hängt zusätzliche Blöcke an. Jeder ersetzt einen beliebigen Block, der unterwegs verloren ging. So kommt ein Bild oft ohne Nachfordern vollständig an. Dafür dauert die Sendung um diesen Anteil länger. Nachrichten und sehr kleine Dateien gehen ohne Reserve hinaus.</source>
        <translation>Appends extra blocks. Each one replaces any block that got lost on the way, so a picture often arrives complete without a request. In return the transmission takes longer by this share. Messages and very small files go out without a reserve.</translation>
    </message>
    <message>
        <location filename="../qml/AltModemPanel.qml" line="50" />
        <source>Längere Seite des gesendeten Bildes. Kleinere Bilder bleiben, wie sie sind.</source>
        <translation>Longer side of the picture sent. Smaller pictures stay as they are.</translation>
    </message>
    <message>
        <location filename="../qml/AltModemPanel.qml" line="60" />
        <source>Wie stark das Bild komprimiert wird. High sieht besser aus und dauert länger.</source>
        <translation>How strongly the picture is compressed. High looks better and takes longer.</translation>
    </message>
</context>
<context>
    <name>AudioPanel</name>
    <message>
        <location filename="../qml/AudioPanel.qml" line="121" />
        <source>RX-Mute</source>
        <translation>RX mute on TX</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="129" />
        <source>Roger-Peep</source>
        <translation>Roger beep</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="137" />
        <source>CW-ID</source>
        <translation>CW ID</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="283" />
        <source>Keine CW-ID mit VOX</source>
        <translation>No CW ID with VOX</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="285" />
        <source>CW-ID an/aus (eigenes Rufzeichen in Morse nach Loslassen der PTT, USB/LSB)</source>
        <translation>CW ID on/off (own callsign in Morse after releasing PTT, USB/LSB)</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="331" />
        <source>Verstärkung</source>
        <translation>Gain</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="436" />
        <source>Mute-Tiefe</source>
        <translation>Mute depth</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="449" />
        <source>Peep-Pegel</source>
        <translation>Beep level</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="349" />
        <location filename="../qml/AudioPanel.qml" line="414" />
        <source>aus</source>
        <translation>off</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="25" />
        <source>Datenmodi: ohne Wirkung, der Ton geht unbearbeitet hinaus</source>
        <translation>Data modes: no effect, the audio goes out unprocessed</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="105" />
        <source>Mikrofon</source>
        <translation>Microphone</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="153" />
        <source>+20 dB Mic-Boost (vor EQ)</source>
        <translation>+20 dB mic boost (before EQ)</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="173" />
        <source>EQ ein/aus, Mikro → Sender</source>
        <translation>EQ on/off, mic → transmitter</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="208" />
        <source>Mikro mithören (nach NR, EQ, Gain), ohne zu senden. Kopfhörer nötig, sonst Rückkopplung</source>
        <translation>Listen to the mic (after NR, EQ, gain) without transmitting. Headphones needed, otherwise feedback</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="227" />
        <source>VOX an/aus (wie Seitenleiste)</source>
        <translation>VOX on/off (same as the sidebar)</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="248" />
        <source>RX beim Senden leiser (Ducking)</source>
        <translation>Lower RX while transmitting (ducking)</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="265" />
        <source>Kein Roger-Peep mit VOX</source>
        <translation>No roger beep with VOX</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="266" />
        <source>Roger-Peep an/aus (Ton nach Loslassen der PTT, USB/LSB)</source>
        <translation>Roger beep on/off (tone after releasing the PTT, USB/LSB)</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="284" />
        <source>Keine CW-ID ohne Rufzeichen (Einstellungen &gt; Radio)</source>
        <translation>No CW ID without a callsign (Settings &gt; Radio)</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="396" />
        <source>VOX-Schwelle</source>
        <translation>VOX threshold</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="407" />
        <source>PTT-Nachlauf nach letztem Laut</source>
        <translation>PTT hang time after the last sound</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="418" />
        <source>Je höher, desto lauter muss das Mikro gegenüber dem Empfang sein (0 = aus)</source>
        <translation>The higher, the louder the mic must be than the reception (0 = off)</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="441" />
        <source>RX-Dämpfung beim Senden: 0 % = keine, 100 % = stumm</source>
        <translation>RX attenuation while transmitting: 0 % = none, 100 % = muted</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="455" />
        <source>Roger-Peep-Lautstärke</source>
        <translation>Roger beep volume</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="495" />
        <source>Mic NR: Störgeräusche entfernen (+32 ms Verzögerung)</source>
        <translation>Mic NR: remove background noise (+32 ms delay)</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="391" />
        <source>Schwelle</source>
        <translation>Threshold</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="402" />
        <source>Delay</source>
        <translation>Delay</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="463" />
        <source>ID-Pegel</source>
        <translation>ID level</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="468" />
        <source>CW-ID-Lautstärke</source>
        <translation>CW ID volume</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="494" />
        <source>Mic NR geht nicht: %1</source>
        <translation>Mic NR not available: %1</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="512" />
        <source>Name des Presets</source>
        <translation>Preset name</translation>
    </message>
    <message>
        <location filename="../qml/AudioPanel.qml" line="106" />
        <source>Equalizer, ±12 dB</source>
        <translation>Equalizer, ±12 dB</translation>
    </message>
</context>
<context>
    <name>Choices</name>
    <message>
        <location filename="../qml/Choices.qml" line="42" />
        <source>gerastet</source>
        <translation>locked</translation>
    </message>
    <message>
        <location filename="../qml/Choices.qml" line="43" />
        <source>verloren, gehalten</source>
        <translation>lost, holding</translation>
    </message>
    <message>
        <location filename="../qml/Choices.qml" line="44" />
        <source>sucht</source>
        <translation>searching</translation>
    </message>
</context>
<context>
    <name>ColorSchemeEditor</name>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="76" />
        <source>%1 Kopie</source>
        <translation>%1 copy</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="138" />
        <source>Gespeichert.</source>
        <translation>Saved.</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="158" />
        <source>„%1“ gelöscht.</source>
        <translation>“%1” deleted.</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="169" />
        <source>„%1“ importiert.</source>
        <translation>“%1” imported.</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="174" />
        <source>„%1“ exportiert.</source>
        <translation>“%1” exported.</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="181" />
        <source>Schema</source>
        <translation>Scheme</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="184" />
        <source>Def#1–3 und Spectravue sind fest. „Neu“ kopiert das aktuelle Schema zum Bearbeiten, eigene liegen als Dateien in %1. Import: SDR++ (JSON), WSJT-X, JS8Call (.pal).</source>
        <translation>Def#1–3 and Spectravue are fixed. “New” copies the current scheme for editing, your own are files in %1. Import: SDR++ (JSON), WSJT-X, JS8Call (.pal).</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="186" />
        <source>Änderungen erst speichern oder verwerfen.</source>
        <translation>Save or discard the changes first.</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="189" />
        <source>Farbschema</source>
        <translation>Colour scheme</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="210" />
        <source>Neu</source>
        <translation>New</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="216" />
        <location filename="../qml/ColorSchemeEditor.qml" line="246" />
        <source>Löschen</source>
        <translation>Delete</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="222" />
        <source>Importieren…</source>
        <translation>Import…</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="228" />
        <source>Exportieren…</source>
        <translation>Export…</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="242" />
        <source>„%1“ löschen?</source>
        <translation>Delete “%1”?</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="251" />
        <source>Abbrechen</source>
        <translation>Cancel</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="265" />
        <source>Farbskala: links schwache, rechts starke Signale (2 bis 16 Farben). Klick wählt ein Feld und öffnet die Farbauswahl, „Farbe einfügen“ fügt dahinter die Mischfarbe zum nächsten Feld ein. „Spektrum“: Linienfarbe (auch Zeitplots). „Fläche“: Verlauf, gleichmäßig oder aus (Bandscope und Detail). Änderungen gelten in allen Anzeigen bis zum Speichern.</source>
        <translation>Colour scale: weak signals on the left, strong on the right (2 to 16 colours). A click selects a field and opens the colour picker, “Insert colour” adds the blend towards the next field behind it. “Spectrum”: line colour (also time plots). “Area”: gradient, even or off (Bandscope and Detail). Until you save, all displays show the edited state.</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="332" />
        <source>Spektrum</source>
        <translation>Spectrum</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="349" />
        <source>Verlauf</source>
        <translation>Gradient</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="350" />
        <source>Gleichmäßig</source>
        <translation>Even</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="351" />
        <source>Nur Linie</source>
        <translation>Line only</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="259" />
        <source>Bearbeiten</source>
        <translation>Edit</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="268" />
        <source>Name</source>
        <translation>Name</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="281" />
        <source>Autor</source>
        <translation>Author</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="319" />
        <source>Farbe einfügen</source>
        <translation>Insert colour</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="325" />
        <source>Farbe entfernen</source>
        <translation>Remove colour</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="342" />
        <source>Fläche</source>
        <translation>Area</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="364" />
        <source>Speichern</source>
        <translation>Save</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="371" />
        <source>Verwerfen</source>
        <translation>Discard</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="390" />
        <source>Farbe %1</source>
        <translation>Colour %1</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="390" />
        <source>Farbe des Spektrums</source>
        <translation>Colour of the spectrum</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="400" />
        <source>Farbschema importieren</source>
        <translation>Import colour scheme</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="401" />
        <source>Farbschemata (*.json *.pal)</source>
        <translation>Colour schemes (*.json *.pal)</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="401" />
        <source>Alle Dateien (*)</source>
        <translation>All files (*)</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="406" />
        <source>Farbschema exportieren</source>
        <translation>Export colour scheme</translation>
    </message>
    <message>
        <location filename="../qml/ColorSchemeEditor.qml" line="409" />
        <source>Farbschemata (*.json)</source>
        <translation>Colour schemes (*.json)</translation>
    </message>
</context>
<context>
    <name>ConnectionPanel</name>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="29" />
        <source>Nachgebauter Transponder</source>
        <translation>Simulated transponder</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="68" />
        <source>Ohne Gerät: Baken und Ton zum Testen.</source>
        <translation>No device: beacons and a tone for testing.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="69" />
        <source>Frequenz, Betriebsart, Kalibrierung, Taktkorrektur, Höchstleistung, Konverter, Offsets, Bakenkorrektur und USB-Relais merkt sich StyXmtr je Radio. Ein Wechsel trennt die Verbindung. Ein neues Radio beginnt mit −20 dBm Höchstleistung, eine Kopie ohne Kalibrierung und Taktkorrektur. Löschen gilt sofort.</source>
        <translation>StyXmtr remembers frequency, mode, calibration, clock correction, maximum power, converters, offsets, beacon correction and USB relays for each radio. Changing the radio closes the connection. A new radio starts with −20 dBm maximum power, a copy without calibration and clock correction. Delete takes effect at once.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="120" />
        <source>Ein Empfänger im Internet. StyXmtr spricht mit KiwiSDR, OpenWebRX und UberSDR und erkennt selbst, welcher es ist. Als Adresse genügt, was im Browser steht, zum Beispiel sdr.example.org:8073. Was er empfängt, sagt er beim Verbinden. Ton und Spektrum kommen fertig aus dem Internet, deshalb fehlen RADE, Memory-Receiver, IQ Record und die Bakenfunktionen. Bei OpenWebRX hören alle denselben Ausschnitt: Liegt Ihre Frequenz außerhalb, schaltet StyXmtr ihn für alle um. Viele Empfänger haben nur wenige Plätze, bitte nach dem Hören trennen.</source>
        <translation>A receiver on the Internet. StyXmtr talks to KiwiSDR, OpenWebRX and UberSDR and finds out by itself which one it is. As the address, what the browser shows is enough, for example sdr.example.org:8073. It says what it receives when you connect. Audio and spectrum arrive ready-made from the Internet, so RADE, memory receivers, IQ Record and the beacon functions are missing. With OpenWebRX everybody hears the same part of the spectrum: if your frequency lies outside, StyXmtr switches it for everybody. Many receivers have only a few places, please disconnect after listening.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="131" />
        <source>Zum Ändern von Modell, Art, Bereich und Anschluss bitte trennen.</source>
        <translation>Disconnect to change model, kind, range and connection.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="207" />
        <source>Adresse</source>
        <translation>Address</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="212" />
        <source>plutopi.local oder 192.168.1.50:52100</source>
        <translation>plutopi.local or 192.168.1.50:52100</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="216" />
        <source>Schlüssel</source>
        <translation>Key</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="223" />
        <source>aus PlutoService/schluessel.txt auf dem Pi</source>
        <translation>from PlutoService/schluessel.txt on the Pi</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="97" />
        <source>Neu</source>
        <translation>New</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="103" />
        <source>Kopie</source>
        <translation>Copy</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="109" />
        <source>Löschen</source>
        <translation>Delete</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="122" />
        <source>Ein Airspy HF+ Discovery empfängt nur. Adresse: airspyhf:0 ist der erste, oder airspyhf: mit der Seriennummer. Er reicht von 0,5 kHz bis 31 MHz und von 60 bis 260 MHz, dazwischen empfängt er nichts. Der Bereich gilt am Gerät, also hinter dem Konverter. StyXmtr braucht libairspyhf. Windows: airspyhf.dll mit den DLLs daneben in den Ordner StyXmtr/AIRSPY im Benutzerordner. Raspberry Pi: Paket libairspyhf1. Mac: brew install airspyhf. Antenne beim Senden mit einem anderen Gerät abziehen, zu viel Leistung zerstört den Eingang.</source>
        <translation>An Airspy HF+ Discovery only receives. Address: airspyhf:0 is the first one, or airspyhf: with the serial number. It covers 0.5 kHz to 31 MHz and 60 to 260 MHz and receives nothing in between. The range holds at the device, that is behind the converter. StyXmtr needs libairspyhf. Windows: put airspyhf.dll and the DLLs next to it into the folder StyXmtr/AIRSPY in your user folder. Raspberry Pi: package libairspyhf1. Mac: brew install airspyhf. Unplug its antenna when transmitting with another device, too much power destroys the input.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="124" />
        <source>Adresse und Schlüssel der StyXmtr-Bridge, an deren Rechner der RTL-SDR-Stick steckt. Unter „Gerät“ steht der Stick: rtl:0 ist der erste, rtl:1 der zweite, oder rtl: mit der Seriennummer. Er empfängt nur. Der Tuner R820T/R828D reicht von 24 bis 1766 MHz, der Bereich gilt am Stick, also hinter dem Konverter. Die Bridge braucht librtlsdr (Raspberry Pi: Paket librtlsdr0, neuer librtlsdr2). Antenne des Sticks beim Senden mit einem anderen Gerät abziehen, zu viel Leistung zerstört den Eingang.</source>
        <translation>Address and key of the StyXmtr-Bridge whose computer holds the RTL-SDR stick. “Device” is the stick: rtl:0 is the first one, rtl:1 the second, or rtl: with the serial number. It only receives. The tuner R820T/R828D covers 24 to 1766 MHz; the range holds at the stick, that is behind the converter. The Bridge needs librtlsdr (Raspberry Pi: package librtlsdr0, newer librtlsdr2). Unplug the antenna of the stick while transmitting with another device, too much power destroys the input.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="126" />
        <source>Ein RTL-SDR-Stick (RTL2832) empfängt nur. Adresse: rtl:0 ist der erste Stick, rtl:1 der zweite, oder rtl: mit der Seriennummer. Der Tuner R820T/R828D reicht von 24 bis 1766 MHz, der Bereich gilt am Stick, also hinter dem Konverter. StyXmtr braucht librtlsdr. Windows: rtlsdr.dll und libusb-1.0.dll in den Ordner StyXmtr/RTL im Benutzerordner, dazu der Treiber WinUSB (Programm Zadig). Raspberry Pi: Paket librtlsdr2. Mac: brew install librtlsdr. Antenne des Sticks beim Senden mit einem anderen Gerät abziehen, zu viel Leistung zerstört den Eingang.</source>
        <translation>An RTL-SDR stick (RTL2832) only receives. Address: rtl:0 is the first stick, rtl:1 the second, or rtl: with the serial number. The tuner R820T/R828D covers 24 to 1766 MHz; the range holds at the stick, that is behind the converter. StyXmtr needs librtlsdr. Windows: rtlsdr.dll and libusb-1.0.dll in the folder StyXmtr/RTL in your user folder, plus the WinUSB driver (program Zadig). Raspberry Pi: package librtlsdr2. Mac: brew install librtlsdr. Unplug the stick's antenna while transmitting with another device, too much power destroys the input.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="128" />
        <source>Adresse und Schlüssel der StyXmtr-Bridge. Unter „Gerät“ steht die Adresse des Pluto, wie die Bridge ihn erreicht.</source>
        <translation>Address and key of the StyXmtr-Bridge. “Device” is the address at which the Bridge reaches the Pluto.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="129" />
        <source>Am USB meldet sich der Pluto meist unter 192.168.2.1. Am Netzkabel vergibt der Router die Adresse.</source>
        <translation>On USB the Pluto usually appears at 192.168.2.1. On a network cable the router assigns the address.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="130" />
        <source>Der Frequenzbereich gilt am Gerät, also hinter dem Konverter, und engt nur ein. Ein AD9363 reicht ab Werk von 325 bis 3800 MHz. Ein Empfänger sendet nie.</source>
        <translation>The range holds at the device, that is behind the converter, and only narrows. As delivered, an AD9363 covers 325 to 3800 MHz. A receiver never transmits.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="136" />
        <source>Bezeichnung</source>
        <translation>Name</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="145" />
        <source>Modell</source>
        <translation>Model</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="156" />
        <source>Art</source>
        <translation>Kind</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="161" />
        <source>Transmitter</source>
        <translation>Transmitter</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="161" />
        <source>Empfänger</source>
        <translation>Receiver</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="165" />
        <source>Frequenzbereich</source>
        <translation>Range</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="180" />
        <source>bis</source>
        <translation>to</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="193" />
        <source>Anschlussart</source>
        <translation>Connection</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="216" />
        <source>Kennwort</source>
        <translation>Password</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="223" />
        <source>meist leer</source>
        <translation>usually empty</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="227" />
        <source>Gerät</source>
        <translation>Device</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="243" />
        <source>Duplex: Sie hören sich beim Senden über den Satelliten selbst. Simplex: Beim Senden schweigt der Empfang, Wasserfall und S-Meter stehen still, auch die Memory-Receiver. Auf den direkten Bändern gilt immer Simplex. Das Gerät selbst läuft weiter in beiden Richtungen, eine Antennenumschaltung ersetzt Simplex also nicht. Selbsttest und TX-Abgleich brauchen Duplex.</source>
        <translation>Duplex: you hear yourself via the satellite while transmitting. Simplex: while you transmit, reception is silent, and the waterfall and S-meter stand still, the memory receivers too. On the direct bands it is always simplex. The device itself keeps running in both directions, so simplex does not replace an antenna changeover. Self-test and TX calibration need duplex.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="244" />
        <source>PTT-Ausgang: Mit „Firmware“ schaltet der Pluto seinen Ausgang selbst. „MIO0“ schaltet den Optokoppler des Pluto Plus über SSH. Dafür braucht der Rechner am Pluto den Schlüssel ~/.ssh/pluto_ecdsa, bei der StyXmtr-Bridge also der Pi. Kommt keine Verbindung zustande, sendet StyXmtr nicht. USB-Relais stehen unter IO-Steuerung und schalten zusätzlich.</source>
        <translation>PTT output: with “Firmware” the Pluto switches its output by itself. “MIO0” switches the optocoupler of the Pluto Plus over SSH. For that the computer at the Pluto needs the key ~/.ssh/pluto_ecdsa, with the StyXmtr-Bridge that is the Pi. If there is no connection, StyXmtr does not transmit. USB relays are under IO control and switch in addition.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="250" />
        <source>Betriebsart</source>
        <translation>Mode</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="259" />
        <source>PTT-Ausgang</source>
        <translation>PTT output</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="267" />
        <source>Firmware</source>
        <translation>Firmware</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="280" />
        <source>PTT prüfen</source>
        <translation>Check PTT</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="289" />
        <source>Zieht den PTT-Ausgang eine halbe Sekunde an, ohne HF. Eine angeschlossene Endstufe schaltet dabei auf Senden. Geht nur ohne Verbindung.</source>
        <translation>Keys the PTT output for half a second, without RF. A connected amplifier switches to transmit meanwhile. Only possible while disconnected.</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="295" />
        <source>prüft</source>
        <translation>checking</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="295" />
        <source>in Ordnung</source>
        <translation>OK</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="312" />
        <location filename="../qml/ConnectionPanel.qml" line="318" />
        <source>Trennen</source>
        <translation>Disconnect</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="333" />
        <source>offen</source>
        <translation>open</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="333" />
        <source>öffnet</source>
        <translation>opening</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="333" />
        <source>zu</source>
        <translation>closed</translation>
    </message>
    <message>
        <location filename="../qml/ConnectionPanel.qml" line="312" />
        <location filename="../qml/ConnectionPanel.qml" line="317" />
        <source>Verbinden</source>
        <translation>Connect</translation>
    </message>
</context>
<context>
    <name>CwPanel</name>
    <message>
        <location filename="../qml/CwPanel.qml" line="21" />
        <source>Liest nur in CW, CW-R, CW-D und CW-R-D mit.</source>
        <translation>Reads only in CW, CW-R, CW-D and CW-R-D.</translation>
    </message>
    <message>
        <location filename="../qml/CwPanel.qml" line="25" />
        <source>Pause, eigene Sendung</source>
        <translation>paused, own transmission</translation>
    </message>
    <message>
        <location filename="../qml/CwPanel.qml" line="26" />
        <source>Ton bei %1 Hz</source>
        <translation>tone at %1 Hz</translation>
    </message>
    <message>
        <location filename="../qml/CwPanel.qml" line="26" />
        <source>sucht einen Ton</source>
        <translation>looking for a tone</translation>
    </message>
    <message>
        <location filename="../qml/CwPanel.qml" line="28" />
        <source>%1 s verloren, der Rechner kommt nicht nach</source>
        <translation>%1 s lost, the computer cannot keep up</translation>
    </message>
    <message>
        <location filename="../qml/CwPanel.qml" line="94" />
        <source>Text</source>
        <translation>Text</translation>
    </message>
    <message>
        <location filename="../qml/CwPanel.qml" line="163" />
        <source>Noch nichts erkannt.</source>
        <translation>Nothing recognised yet.</translation>
    </message>
    <message>
        <location filename="../qml/CwPanel.qml" line="173" />
        <source>Experimentelle Funktion. Der Decoder sucht den stärksten getasteten Ton nahe der CW-Tonhöhe und folgt ihm. Der Text kann falsch sein, besonders bei schwachen Signalen und unruhiger Handtastung. Umlaute und Betriebszeichen wie SK kennt er nicht. Der graue Text am Ende einer Zeile kann sich noch ändern. Gerechnet wird auf diesem Rechner, nichts geht ins Netz. Die eigene Sendung wird nicht mitgeschrieben.</source>
        <translation>Experimental function. The decoder looks for the strongest keyed tone near the CW pitch and follows it. The text can be wrong, especially with weak signals and uneven hand keying. It does not know umlauts or prosigns such as SK. The grey text at the end of a line may still change. Everything is computed on this computer, nothing goes onto the internet. Your own transmission is not written down.</translation>
    </message>
</context>
<context>
    <name>DetailView</name>
    <message>
        <location filename="../qml/DetailView.qml" line="79" />
        <source>±%1 kHz um den VFO</source>
        <translation>±%1 kHz around the VFO</translation>
    </message>
    <message>
        <location filename="../qml/DetailView.qml" line="79" />
        <source>NF (kHz)</source>
        <translation>AF (kHz)</translation>
    </message>
    <message>
        <location filename="../qml/DetailView.qml" line="79" />
        <source>NF (ms)</source>
        <translation>AF (ms)</translation>
    </message>
    <message>
        <location filename="../qml/DetailView.qml" line="199" />
        <source>Klick: VFO hierher</source>
        <translation>Click: VFO here</translation>
    </message>
    <message>
        <location filename="../qml/DetailView.qml" line="295" />
        <source>Pegel</source>
        <translation>Level</translation>
    </message>
    <message>
        <location filename="../qml/DetailView.qml" line="304" />
        <source>Zeit</source>
        <translation>Time</translation>
    </message>
    <message>
        <location filename="../qml/DetailView.qml" line="314" />
        <source>Span</source>
        <translation>Span</translation>
    </message>
    <message>
        <location filename="../qml/DetailView.qml" line="351" />
        <source>Umfang</source>
        <translation>Range</translation>
    </message>
    <message>
        <location filename="../qml/DetailView.qml" line="338" />
        <source>Ref.-Pegel</source>
        <translation>Ref. level</translation>
    </message>
</context>
<context>
    <name>FileModemMessages</name>
    <message>
        <location filename="../qml/FileModemMessages.qml" line="51" />
        <source>Nachrichten</source>
        <translation>Messages</translation>
    </message>
    <message>
        <location filename="../qml/FileModemMessages.qml" line="106" />
        <source>Noch keine Nachrichten.</source>
        <translation>No messages yet.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemMessages.qml" line="120" />
        <source>Nachricht, höchstens %1 Zeichen</source>
        <translation>Message, %1 characters at most</translation>
    </message>
    <message>
        <location filename="../qml/FileModemMessages.qml" line="125" />
        <source>Enter sendet, wenn auf der Frequenz seit 3 s nichts zu hören ist. Send sendet sofort.</source>
        <translation>Enter sends if nothing has been heard on the frequency for 3 s. Send transmits at once.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemMessages.qml" line="133" />
        <source>Sendedauer %1 min</source>
        <translation>Duration %1 min</translation>
    </message>
    <message>
        <location filename="../qml/FileModemMessages.qml" line="158" />
        <source>Nicht gesendet, die Frequenz war belegt. Noch einmal Enter drücken, wenn sie frei ist, oder mit Send sofort senden.</source>
        <translation>Not sent, the frequency was busy. Press Enter again when it is free, or use Send to transmit at once.</translation>
    </message>
</context>
<context>
    <name>FileModemPanel</name>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="92" />
        <source>Ohne Rig kein Senden.</source>
        <translation>No transmitting without a rig.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="93" />
        <source>Senden ist gesperrt.</source>
        <translation>Transmitting is locked.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="94" />
        <source>Das eigene Rufzeichen fehlt in den Einstellungen.</source>
        <translation>The own callsign is missing in the settings.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="96" />
        <source>Es wird schon gesendet.</source>
        <translation>Already transmitting.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="97" />
        <source>Länger als der PTT-Timer erlaubt: %1 min.</source>
        <translation>Longer than the PTT timer allows: %1 min.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="98" />
        <source>Nichts angehakt.</source>
        <translation>Nothing ticked.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="99" />
        <source>Sendung abgebrochen.</source>
        <translation>Transmission broken off.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="100" />
        <source>Das Rig hat nicht auf Sendung geschaltet.</source>
        <translation>The rig did not switch to transmit.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="134" />
        <source>Empfang aus</source>
        <translation>Reception off</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="135" />
        <location filename="../qml/FileModemPanel.qml" line="137" />
        <source>liest die eigene Sendung mit</source>
        <translation>monitoring own transmission</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="136" />
        <source>wartet auf die eigene Sendung</source>
        <translation>waiting for own transmission</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="138" />
        <source>empfängt</source>
        <translation>receiving</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="138" />
        <source>sucht</source>
        <translation>searching</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="87" />
        <source>%1 Byte</source>
        <translation>%1 bytes</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="87" />
        <source>%1 kB</source>
        <translation>%1 kB</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="95" />
        <source>Senden geht nur in USB-D und LSB-D. „Mode Follow Bandplan“ stellt USB-D im Digitalbereich von selbst ein.</source>
        <translation>Sending works only in USB-D and LSB-D. “Mode Follow Bandplan” sets USB-D by itself in the digital segment.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="162" />
        <source>zu senden %1</source>
        <translation>to send %1</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="168" />
        <source>gesendet %1</source>
        <translation>sent %1</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="173" />
        <source>Dauer %1 min</source>
        <translation>duration %1 min</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="178" />
        <source>noch %1 min</source>
        <translation>%1 min left</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="248" />
        <source>Senden mit</source>
        <translation>Send with</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="266" />
        <source>Für eine Empfehlung einmal mit „Eigene Sendung mitlesen“ senden.</source>
        <translation>For a recommendation, send once with “Monitor own transmission” on.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="278" />
        <source>Einstellung passt.</source>
        <translation>The settings fit.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="279" />
        <source>Empfohlen: %1</source>
        <translation>Recommended: %1</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="286" />
        <source>Signal schwach. Mehr Leistung hilft, aber unter der Bake bleiben.</source>
        <translation>Weak signal. More power helps, but stay below the beacon.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="306" />
        <source>Zum Senden</source>
        <translation>To send</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="323" />
        <source>Nimmt den markierten Eintrag aus der Liste. Die Datei selbst bleibt.</source>
        <translation>Takes the marked entry off the list. The file itself stays.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="391" />
        <source>Noch nichts in der Liste. Add nimmt Bilder und Dateien auf.</source>
        <translation>Nothing in the list yet. Add takes pictures and files.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="428" />
        <source>Sendet die angehakten Einträge nacheinander. Stop bricht sofort ab.</source>
        <translation>Sends the ticked entries one after the other. Stop breaks off at once.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="442" />
        <source>Sendet angeforderte Segmente nach einer kurzen Pause ohne Klick nach, höchstens dreimal je Bild. Stop bricht ab. Receive muss an sein. Nur einschalten, solange jemand an der Station ist. Beim Schließen des Bereichs und nach jedem Programmstart aus.</source>
        <translation>Sends requested segments again after a short pause without a click, three times per picture at most. Stop cancels. Receive must be on. Only switch on while somebody is at the station. Off when the section closes and after every program start.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="449" />
        <source>Aus</source>
        <translation>Off</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="459" />
        <source>Sendet die angehakten Einträge nach der eingestellten Zeit erneut, bis Sie Stop drücken. Mit „Aus“ verliert jeder Eintrag seinen Haken, sobald er gesendet ist.</source>
        <translation>Sends the ticked entries again after the time you set, until you press Stop. With “Off” every entry loses its tick as soon as it has been sent.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="466" />
        <source>Eigene Sendung mitlesen</source>
        <translation>Monitor own transmission</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="473" />
        <source>Zeigt beim Senden über QO-100, was vom Satelliten zurückkommt: Bild, Segmente und S/N. Receive muss an sein. Gespeichert wird nichts.</source>
        <translation>Shows what comes back from the satellite while you transmit over QO-100: picture, segments and S/N. Receive must be on. Nothing is stored.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="477" />
        <source>Selbsttest</source>
        <translation>Self-test</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="485" />
        <source>Zum Ausprobieren über QO-100: Ihre eigene Sendung zählt wie die einer anderen Station. Von Bildern und Dateien geht beim Empfang absichtlich ein Stück verloren, damit sich REQ und Resend testen lassen. Nachrichten erscheinen zusätzlich als empfangen. Receive muss an sein. Gespeichert wird nichts. Beim Schließen des Bereichs und nach jedem Programmstart aus.</source>
        <translation>For trying things out over QO-100: your own transmission counts as that of another station. Of pictures and files a piece is lost on purpose while receiving, so that REQ and Resend can be tested. Messages also appear as received. Receive must be on. Nothing is stored. Off when the panel closes and after every program start.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="497" />
        <source>Sendet nur die angeforderten Segmente. Alle, denen welche davon fehlen, vervollständigen damit ihren Empfang.</source>
        <translation>Sends only the requested segments. Everyone who is missing some of them completes their reception with it.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="508" />
        <source>%1 fordert %2 von %3 kB an: %4, %5 min</source>
        <translation>%1 requests %2 of %3 kB: %4, %5 min</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="508" />
        <source>%1 fordert %2 von %3 Segmenten an: %4, %5 min</source>
        <translation>%1 requests %2 of %3 segments: %4, %5 min</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="520" />
        <source>sendet Segmente nach in %1 s</source>
        <translation>resending segments in %1 s</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="521" />
        <source>fordert Segmente an in %1 s</source>
        <translation>requesting segments in %1 s</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="522" />
        <location filename="../qml/FileModemPanel.qml" line="530" />
        <source>wird vorbereitet</source>
        <translation>preparing</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="524" />
        <source>fordert Segmente an, noch %1 min</source>
        <translation>requesting segments, %1 min left</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="526" />
        <source>sendet Segmente nach, noch %1 min</source>
        <translation>sending segments again, %1 min left</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="528" />
        <source>sendet Nachricht, noch %1 min</source>
        <translation>sending message, %1 min left</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="529" />
        <source>nächste Sendung in %1 min</source>
        <translation>next transmission in %1 min</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="546" />
        <source>ALC oder Begrenzer greift ein, das verschlechtert das Signal.</source>
        <translation>ALC or limiter is acting, which degrades the signal.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="549" />
        <source>„%1“ lässt sich nicht senden.</source>
        <translation>“%1” cannot be sent.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="557" />
        <source>Empfangen</source>
        <translation>Received</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="557" />
        <source>Aktuelles Bild</source>
        <translation>Current picture</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="571" />
        <source>Wechselt zwischen dem Bild und der Liste der empfangenen Bilder und Dateien. Ein Doppelklick auf das Bild öffnet den Ordner.</source>
        <translation>Switches between the picture and the list of received pictures and files. A double-click on the picture opens the folder.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="580" />
        <source>Zeigt das Bild groß in einem eigenen Fenster.</source>
        <translation>Shows the picture large in a window of its own.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="672" />
        <source>Noch nichts empfangen.</source>
        <translation>Nothing received yet.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="700" />
        <source>Bittet die sendende Station um die fehlenden Segmente. Geht kurz auf Sendung. Haben mehrere Bilder Lücken, fragt StyXmtr sie nacheinander ab, jedes einmal. Stop bricht ab.</source>
        <translation>Asks the sending station for the missing segments. Transmits briefly. If several pictures have gaps, StyXmtr asks for them one after the other, each once. Stop cancels.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="710" />
        <source>%1 mit Lücken</source>
        <translation>%1 with gaps</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="723" />
        <source>Fordert fehlende Segmente nach dem Ende einer Sendung oder Serie ohne Klick an, ein Bild nach dem anderen, höchstens zweimal je Bild. Stop bricht ab. Nur einschalten, solange jemand an der Station ist. Nach jedem Programmstart aus.</source>
        <translation>Asks for missing segments without a click after a transmission or series has ended, one picture after the other, twice per picture at most. Stop cancels. Only switch on while somebody is at the station. Off after every program start.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="733" />
        <source>Nicht gespeichert: %1</source>
        <translation>Not saved: %1</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="734" />
        <source>„%1“ ist weder Bild noch erlaubte Datei und wurde verworfen.</source>
        <translation>“%1” is neither a picture nor a permitted file and was discarded.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="735" />
        <source>Der Rechner kommt nicht mit: %1 s Ton verloren.</source>
        <translation>The computer cannot keep up: %1 s of audio lost.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="774" />
        <source>Bilder und Dateien zum Senden wählen</source>
        <translation>Choose pictures and files to send</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="776" />
        <source>Bilder und Dateien (%1)</source>
        <translation>Pictures and files (%1)</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="777" />
        <source>Bilder (*.jpg *.jpeg *.png *.gif *.bmp *.jp2)</source>
        <translation>Pictures (*.jpg *.jpeg *.png *.gif *.bmp *.jp2)</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPanel.qml" line="778" />
        <source>Dateien (%1)</source>
        <translation>Files (%1)</translation>
    </message>
</context>
<context>
    <name>FileModemPicture</name>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="25" />
        <source>Eigene Sendung</source>
        <translation>Own transmission</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="28" />
        <source>vollständig</source>
        <translation>complete</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="29" />
        <source>%1 von %2 kB</source>
        <translation>%1 of %2 kB</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="30" />
        <source>%1 von %2 Segmenten</source>
        <translation>%1 of %2 segments</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="31" />
        <source>%1 Segmente</source>
        <translation>%1 segments</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="60" />
        <source>Eigene Datei oder Nachricht, kein Bild.</source>
        <translation>Own file or message, not a picture.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="61" />
        <source>Eine Datei, kein Bild. Ein Doppelklick öffnet ihren Ordner.</source>
        <translation>A file, not a picture. A double-click opens its folder.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="62" />
        <source>Bild wird geöffnet …</source>
        <translation>Opening the picture …</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="63" />
        <source>Dieses Bildformat zeigt StyXmtr nicht an. Die Datei liegt im Ordner.</source>
        <translation>StyXmtr does not show this picture format. The file is in the folder.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="64" />
        <source>Das Bild ist zu groß zum Anzeigen. Die Datei liegt im Ordner.</source>
        <translation>The picture is too large to show. The file is in the folder.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="65" />
        <source>Das Bild ist beschädigt.</source>
        <translation>The picture is damaged.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="66" />
        <source>Eine Datei kommt an.</source>
        <translation>A file is arriving.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="67" />
        <source>Das Bild erscheint, sobald genug Segmente da sind.</source>
        <translation>The picture appears once enough segments are there.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="68" />
        <source>Empfang nicht eingeschaltet.</source>
        <translation>Reception is not switched on.</translation>
    </message>
    <message>
        <location filename="../qml/FileModemPicture.qml" line="69" />
        <source>Noch nichts empfangen.</source>
        <translation>Nothing received yet.</translation>
    </message>
</context>
<context>
    <name>FrequencyKeypad</name>
    <message>
        <location filename="../qml/FrequencyKeypad.qml" line="172" />
        <source>In der Zwischenablage steht keine Frequenz.</source>
        <translation>The clipboard holds no frequency.</translation>
    </message>
    <message>
        <location filename="../qml/FrequencyKeypad.qml" line="188" />
        <source>%1 MHz liegt außerhalb dessen, was StyXmtr empfangen kann.</source>
        <translation>%1 MHz is outside what StyXmtr can receive.</translation>
    </message>
    <message>
        <location filename="../qml/FrequencyKeypad.qml" line="268" />
        <source>Frequenz eingeben</source>
        <translation>Enter frequency</translation>
    </message>
    <message>
        <location filename="../qml/FrequencyKeypad.qml" line="331" />
        <source>Ausschneiden</source>
        <translation>Cut</translation>
    </message>
    <message>
        <location filename="../qml/FrequencyKeypad.qml" line="337" />
        <source>Kopieren</source>
        <translation>Copy</translation>
    </message>
    <message>
        <location filename="../qml/FrequencyKeypad.qml" line="343" />
        <source>Einfügen</source>
        <translation>Paste</translation>
    </message>
    <message>
        <location filename="../qml/FrequencyKeypad.qml" line="348" />
        <source>Alles auswählen</source>
        <translation>Select all</translation>
    </message>
    <message>
        <location filename="../qml/FrequencyKeypad.qml" line="421" />
        <source>Enter (%1)</source>
        <translation>Enter (%1)</translation>
    </message>
    <message>
        <location filename="../qml/FrequencyKeypad.qml" line="412" />
        <source>Abbrechen</source>
        <translation>Cancel</translation>
    </message>
</context>
<context>
    <name>GpoButtons</name>
    <message>
        <location filename="../qml/GpoButtons.qml" line="34" />
        <source>Kein Relais zugeordnet (Einstellungen &gt; IO-Steuerung)</source>
        <translation>No relay assigned (Settings &gt; IO control)</translation>
    </message>
</context>
<context>
    <name>HamDrmPanel</name>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="15" />
        <source>Sucht im Empfangston nach digitalen SSTV-Bildern und Dateien. USB-D einstellen, oder USB ohne NR und Auto-Notch. Während der eigenen Sendung pausiert der Empfang.</source>
        <translation>Looks for digital SSTV pictures and files in the receive audio. Set USB-D, or USB without NR and auto notch. Reception pauses while you transmit.</translation>
    </message>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="16" />
        <source>Sendet den Text als kleine Textdatei, mit Mode, QAM und Width aus „Senden mit“. EasyPal zeigt ihn auch an. Stop unter „Zum Senden“ bricht ab.</source>
        <translation>Sends the text as a small text file, with Mode, QAM and Width from “Send with”. EasyPal shows it too. Stop under “To send” breaks off.</translation>
    </message>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="27" />
        <source>A ist am schnellsten, B hält Mehrwege besser aus, E am besten. Beim Empfang erkennt StyXmtr den Mode selbst.</source>
        <translation>A is the fastest, B copes better with multipath, E best. When receiving, StyXmtr recognises the mode by itself.</translation>
    </message>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="43" />
        <source>Breite des Signals</source>
        <translation>Width of the signal</translation>
    </message>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="59" />
        <source>Längere Seite des gesendeten Bildes. Kleinere Bilder bleiben, wie sie sind.</source>
        <translation>Longer side of the picture sent. Smaller pictures stay as they are.</translation>
    </message>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="67" />
        <source>Wie stark das Bild komprimiert wird. High sieht besser aus und dauert länger.</source>
        <translation>How strongly the picture is compressed. High looks better and takes longer.</translation>
    </message>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="11" />
        <source>Für %1-QAM fehlen %2 dB.</source>
        <translation>%2 dB short of %1-QAM.</translation>
    </message>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="14" />
        <source>Stellt Mode, QAM und RS wie empfohlen ein. Die Empfehlung lässt 3 dB Reserve und gilt für das S/N an Ihrer Station.</source>
        <translation>Sets Mode, QAM and RS as recommended. The recommendation leaves 3 dB in reserve and applies to the S/N at your station.</translation>
    </message>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="17" />
        <source>Experimentelle Funktion. Senden und Mitlesen der eigenen Sendung sind über QO-100 geprüft. Der Empfang fremder Stationen und das Nachfordern fehlender Segmente sind über Funk noch nicht geprüft.</source>
        <translation>Experimental function. Transmitting and monitoring the own transmission have been tested over QO-100. Receiving other stations and requesting missing segments have not yet been tested over the air.</translation>
    </message>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="51" />
        <source>Fehlerschutz über das ganze Bild: RS1 ersetzt bis zu 12 % verlorene Segmente, RS2 25 %, RS3 37 %, RS4 50 %. Dafür dauert die Sendung länger. Ohne RS wächst das Bild beim Empfänger mit. Kleine Bilder gehen immer ohne RS hinaus, EasyPal zeigt sie sonst oft nicht an.</source>
        <translation>Error protection across the whole picture: RS1 makes up for up to 12 % lost segments, RS2 25 %, RS3 37 %, RS4 50 %. The transmission takes longer in return. Without RS the picture grows while it is being received. Small pictures always go out without RS, otherwise EasyPal often does not show them.</translation>
    </message>
    <message>
        <location filename="../qml/HamDrmPanel.qml" line="35" />
        <source>4 kommt am sichersten an und reicht ab knapp 6 dB S/N. 16 und 64 sind schneller, brauchen aber mehr: 16 ab 11 dB, 64 ab 16 dB.</source>
        <translation>4 gets through most reliably and works from just under 6 dB S/N. 16 and 64 are faster but need more: 16 from 11 dB, 64 from 16 dB.</translation>
    </message>
</context>
<context>
    <name>Instruments</name>
    <message>
        <location filename="../qml/Instruments.qml" line="103" />
        <source>Pegel</source>
        <translation>Level</translation>
    </message>
    <message>
        <location filename="../qml/Instruments.qml" line="96" />
        <source>RX-Pegel (0 dB = −18 dBFS)</source>
        <translation>RX level (0 dB = −18 dBFS)</translation>
    </message>
    <message>
        <location filename="../qml/Instruments.qml" line="107" />
        <source>Pegel im Kanalfilter, vor AGC</source>
        <translation>Level in the channel filter, before AGC</translation>
    </message>
    <message>
        <location filename="../qml/Instruments.qml" line="157" />
        <source>TX-Pegel (0 dB = −18 dBFS)</source>
        <translation>TX level (0 dB = −18 dBFS)</translation>
    </message>
    <message>
        <location filename="../qml/Instruments.qml" line="177" />
        <source>PEP am Pluto-Ausgang</source>
        <translation>PEP at the Pluto output</translation>
    </message>
    <message>
        <location filename="../qml/Instruments.qml" line="204" />
        <source>PTT-Restzeit</source>
        <translation>PTT time left</translation>
    </message>
    <message>
        <location filename="../qml/Instruments.qml" line="208" />
        <source>Status</source>
        <translation>Status</translation>
    </message>
    <message>
        <location filename="../qml/Instruments.qml" line="213" />
        <source>Bake</source>
        <translation>Beacon</translation>
    </message>
    <message>
        <location filename="../qml/Instruments.qml" line="222" />
        <source>Korrektur deaktiviert</source>
        <translation>Correction disabled</translation>
    </message>
</context>
<context>
    <name>KeyField</name>
    <message>
        <location filename="../qml/KeyField.qml" line="12" />
        <source>Schlüssel PT1-…</source>
        <translation>Key PT1-…</translation>
    </message>
    <message>
        <location filename="../qml/KeyField.qml" line="39" />
        <source>Ausschneiden</source>
        <translation>Cut</translation>
    </message>
    <message>
        <location filename="../qml/KeyField.qml" line="44" />
        <source>Kopieren</source>
        <translation>Copy</translation>
    </message>
    <message>
        <location filename="../qml/KeyField.qml" line="50" />
        <source>Einfügen</source>
        <translation>Paste</translation>
    </message>
    <message>
        <location filename="../qml/KeyField.qml" line="55" />
        <source>Alles auswählen</source>
        <translation>Select all</translation>
    </message>
</context>
<context>
    <name>Main</name>
    <message>
        <location filename="../qml/Main.qml" line="257" />
        <source>eingerastet</source>
        <translation>locked</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="257" />
        <source>verloren, gehalten</source>
        <translation>lost, holding</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="257" />
        <source>sucht</source>
        <translation>searching</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="258" />
        <source>Bake %1  %2</source>
        <translation>Beacon %1  %2</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="259" />
        <source>festgelegt</source>
        <translation>pinned</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="284" />
        <source>%1 hört auf %2 MHz, %3, gerade gemeldet</source>
        <translation>%1 is listening on %2 MHz, %3, reported just now</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="285" />
        <source>%1 hört auf %2 MHz, %3, vor %4 min</source>
        <translation>%1 is listening on %2 MHz, %3, %4 min ago</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="288" />
        <source>und %1 weitere</source>
        <translation>and %1 more</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="352" />
        <source>Diese Beta läuft am %1 ab, in %2 Tagen. Danach startet sie nicht mehr; die neue Version gibt es auf der Website.</source>
        <translation>This beta expires on %1, in %2 days. After that it will no longer start; the new version is on the website.</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="354" />
        <source>Diese Beta ist am %1 abgelaufen. Bitte die neue Version holen.</source>
        <translation>This beta expired on %1. Please get the new version.</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="355" />
        <source>StyXmtr ist kostenlos. Nach %1 Tagen (am %2) braucht es eine Registrierung mit Rufzeichen und E-Mail-Adresse.</source>
        <translation>StyXmtr is free. After %1 days (on %2) it needs a registration with callsign and e-mail address.</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="358" />
        <source>Der Schlüssel gehört zum Rufzeichen %1, eingestellt ist ein anderes.</source>
        <translation>The key belongs to callsign %1, but a different one is configured.</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="359" />
        <source>Die 30 Tage ohne Registrierung sind vorbei. Die Registrierung ist kostenlos.</source>
        <translation>The 30 days without registration are over. Registration is free.</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="373" />
        <source>Übernehmen</source>
        <translation>Apply</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="399" />
        <source>Schlüssel angenommen. Registriert für %1%2.</source>
        <translation>Key accepted. Registered to %1%2.</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="407" />
        <source>Registrieren</source>
        <translation>Register</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="412" />
        <source>Neue Version holen</source>
        <translation>Get new version</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="417" />
        <location filename="../qml/Main.qml" line="553" />
        <source>Beenden</source>
        <translation>Quit</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="417" />
        <source>Weiter</source>
        <translation>Continue</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="439" />
        <source>Kein Bakentext - die Bake ist nicht eingerastet.</source>
        <translation>No beacon text - the beacon is not locked.</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="440" />
        <source>Gelesen: %1 unkodiert, %2 mit FEC, %3 gefallen</source>
        <translation>Read: %1 uncoded, %2 with FEC, %3 failed</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="441" />
        <source>Takt steht</source>
        <translation>timing locked</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="441" />
        <source>Takt wird gesucht</source>
        <translation>searching timing</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="458" />
        <source>Block %1</source>
        <translation>Block %1</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="458" />
        <source>unkodiert</source>
        <translation>uncoded</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="459" />
        <source>%1 Byte korrigiert</source>
        <translation>%1 bytes corrected</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="474" />
        <source>Schließen</source>
        <translation>Close</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="533" />
        <source>StyXmtr beenden?</source>
        <translation>Quit StyXmtr?</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="540" />
        <source>StyXmtr sendet gerade. Die PTT fällt zuerst ab.</source>
        <translation>StyXmtr is transmitting. The PTT drops first.</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="548" />
        <source>Abbrechen</source>
        <translation>Cancel</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="839" />
        <source>Audiogerät abgezogen: %1</source>
        <translation>Audio device unplugged: %1</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="841" />
        <source>Audiogerät angesteckt: %1</source>
        <translation>Audio device plugged in: %1</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="875" />
        <location filename="../qml/Main.qml" line="883" />
        <source>Baken-Sync.</source>
        <translation>Beacon sync</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="877" />
        <location filename="../qml/Main.qml" line="886" />
        <source>MM-Bake</source>
        <translation>MM beacon</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="878" />
        <location filename="../qml/Main.qml" line="3517" />
        <source>S-Plot</source>
        <translation>S-Plot</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="884" />
        <location filename="../qml/Main.qml" line="892" />
        <location filename="../qml/Main.qml" line="1709" />
        <source>Empfang</source>
        <translation>Receive</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="885" />
        <location filename="../qml/Main.qml" line="893" />
        <source>FreeDV</source>
        <translation>FreeDV</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="887" />
        <location filename="../qml/Main.qml" line="895" />
        <location filename="../qml/Main.qml" line="1436" />
        <source>Senden</source>
        <translation>Transmit</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="888" />
        <location filename="../qml/Main.qml" line="905" />
        <source>Bandscope</source>
        <translation>Bandscope</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="899" />
        <location filename="../qml/Main.qml" line="3427" />
        <source>Recording</source>
        <translation>Recording</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="900" />
        <location filename="../qml/Main.qml" line="3485" />
        <source>Transkription</source>
        <translation>Transcription</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1025" />
        <source>Audio (AF-Set %1)</source>
        <translation>Audio (AF set %1)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1329" />
        <source>Höre zu … %1 s</source>
        <translation>Listening … %1 s</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1330" />
        <source>VFO um %1 Hz geschoben</source>
        <translation>VFO moved by %1 Hz</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1331" />
        <source>nicht eindeutig</source>
        <translation>ambiguous</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1332" />
        <source>keine Sprache</source>
        <translation>no speech</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1333" />
        <location filename="../qml/Main.qml" line="1334" />
        <source>abgebrochen</source>
        <translation>cancelled</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1335" />
        <source>abgelehnt</source>
        <translation>refused</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1379" />
        <source>Memory-Receiver an, Ton gehalten</source>
        <translation>Memory receiver on, audio held</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1380" />
        <source>Memory-Receiver an</source>
        <translation>Memory receiver on</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1380" />
        <source>Memory-Receiver aus</source>
        <translation>Memory receiver off</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1404" />
        <source>Band</source>
        <translation>Band</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1407" />
        <source>Betriebsart</source>
        <translation>Mode</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1412" />
        <source>Filter</source>
        <translation>Filter</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1415" />
        <source>Rauschminderung</source>
        <translation>Noise reduction</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1422" />
        <source>Rauschsperre</source>
        <translation>Squelch</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1392" />
        <source>Empfangston stumm</source>
        <translation>Receive audio muted</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1394" />
        <source>RX beim Senden leiser (Ducking)</source>
        <translation>Lower RX while transmitting (ducking)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1429" />
        <source>Aufnahme</source>
        <translation>Recording</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1432" />
        <source>IQ-Aufnahme</source>
        <translation>IQ recording</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1567" />
        <source>Instrumente RX</source>
        <translation>Meters RX</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1568" />
        <source>Instrumente TX</source>
        <translation>Meters TX</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1568" />
        <source>Instrumente Status</source>
        <translation>Meters status</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1926" />
        <source>Lautsprecher: %1</source>
        <translation>Speaker: %1</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2119" />
        <source>Keine CW-ID mit VOX</source>
        <translation>No CW ID with VOX</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2121" />
        <source>CW-ID an/aus (eigenes Rufzeichen in Morse nach Loslassen der PTT, USB/LSB)</source>
        <translation>CW ID on/off (own callsign in Morse after releasing PTT, USB/LSB)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2159" />
        <source>Senden gesperrt: Das Radio ist ein Empfänger.</source>
        <translation>Transmitting locked: the radio is a receiver.</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2204" />
        <source>Rufzeichen</source>
        <translation>Callsign</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2506" />
        <source>Linke Spalte einklappen</source>
        <translation>Fold in the left column</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2507" />
        <source>Linke Spalte ausklappen</source>
        <translation>Unfold the left column</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2528" />
        <source>Bedienspalte einklappen</source>
        <translation>Fold the control column away</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2529" />
        <source>Bedienspalte ausklappen</source>
        <translation>Show the control column</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2550" />
        <source>%1 · QTOC  %2 MHz, C/N0 %3 dBHz</source>
        <translation>%1 · QTOC  %2 MHz, C/N0 %3 dBHz</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2556" />
        <source>%1 · FreeDV  %2 MHz</source>
        <translation>%1 · FreeDV  %2 MHz</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2811" />
        <source>Ref.-Pegel %1 dB, Umfang %2 dB</source>
        <translation>Ref. level %1 dB, range %2 dB</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2814" />
        <source>S9 ziehen: spreizen, mit Umschalt verschieben, Doppelklick: zurück</source>
        <translation>Drag S9: spread, with Shift move, double-click: reset</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3038" />
        <source>Memory-Receiver %1 aktiv!</source>
        <translation>Memory-Receiver %1 active!</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1566" />
        <location filename="../qml/Main.qml" line="2336" />
        <source>Instrumente</source>
        <translation>Meters</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1925" />
        <location filename="../qml/Main.qml" line="1928" />
        <source>Standard (System)</source>
        <translation>Default (system)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1991" />
        <source>Datenmodi: AF Mute wirkungslos</source>
        <translation>Data modes: AF Mute has no effect</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1396" />
        <location filename="../qml/Main.qml" line="2013" />
        <source>Mikro stumm (VOX tastet nicht)</source>
        <translation>Mic muted (VOX does not key)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2089" />
        <source>VOX an/aus (Einstellungen unter Audio)</source>
        <translation>VOX on/off (settings under Audio)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2122" />
        <source>Kein Roger-Peep bei VOX</source>
        <translation>No roger beep with VOX</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2123" />
        <source>Roger-Peep: kurzer Ton beim PTT-Loslassen (USB/LSB)</source>
        <translation>Roger beep: short tone on releasing the PTT (USB/LSB)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2158" />
        <source>PTT (^)</source>
        <translation>PTT (^)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2160" />
        <source>TX gesperrt (--no-tx)</source>
        <translation>TX disabled (--no-tx)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3889" />
        <source>Update verfügbar (Klick)</source>
        <translation>Update available (click)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2457" />
        <source>Wasserfall</source>
        <translation>Waterfall</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3046" />
        <source>Warte auf das erste Spektrum des Transceivers …</source>
        <translation>Waiting for the transceiver's first sweep …</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3047" />
        <source>Keine Verbindung zum Transceiver.</source>
        <translation>No connection to the transceiver.</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3137" />
        <location filename="../qml/Main.qml" line="3160" />
        <source>Modus</source>
        <translation>Mode</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3138" />
        <location filename="../qml/Main.qml" line="3182" />
        <source>Span</source>
        <translation>Span</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="239" />
        <source>CPU-Last StyXmtr: %1 %</source>
        <translation>CPU load StyXmtr: %1 %</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="240" />
        <source>CPU-Last: StyXmtr %1 %, gesamt %2 %</source>
        <translation>CPU load: StyXmtr %1 %, total %2 %</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="244" />
        <source>Kleinste Abtastrate aktiv. Ursache: Rechner zu langsam oder Pluto-Verbindung stockt</source>
        <translation>Lowest sample rate active. Cause: computer too slow or the Pluto link stalls</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="246" />
        <source>Bei hoher Rechnerlast: andere Programme schließen, Energieplan auf Höchstleistung (Laptop am Netz). Sonst Pluto direkt per USB oder über schnelleres Netz anbinden. Prozessor und Last stehen im Fehlerbericht (Einstellungen &gt; Fehlerbericht)</source>
        <translation>With a high computer load: close other programs, power plan to best performance (laptop on mains power). Otherwise connect the Pluto directly by USB or through a faster network. Processor and load are in the problem report (Settings &gt; Problem report)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3139" />
        <location filename="../qml/Main.qml" line="3203" />
        <source>Kanten</source>
        <translation>Edges</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3140" />
        <location filename="../qml/Main.qml" line="3294" />
        <source>Ref.-Pegel</source>
        <translation>Ref. level</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3141" />
        <location filename="../qml/Main.qml" line="3308" />
        <source>Umfang</source>
        <translation>Range</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="896" />
        <location filename="../qml/Main.qml" line="3342" />
        <source>Tune</source>
        <translation>Tune</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="891" />
        <source>Audio</source>
        <translation>Audio</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="894" />
        <location filename="../qml/Main.qml" line="3375" />
        <source>Memory</source>
        <translation>Memory</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="876" />
        <location filename="../qml/Main.qml" line="3327" />
        <source>Detail</source>
        <translation>Detail</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="897" />
        <location filename="../qml/Main.qml" line="3391" />
        <source>Voice-Keyer</source>
        <translation>Voice-Keyer</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3548" />
        <source>Gerät bedienen</source>
        <translation>Rig controls</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3045" />
        <source>Rig wird geöffnet …</source>
        <translation>Opening rig …</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="223" />
        <source>Senden: Pluto bekommt nur %1 von %2 MS/s</source>
        <translation>Transmit: Pluto gets only %1 of %2 MS/s</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="226" />
        <source>%1: kleinere Abtastrate wählen</source>
        <translation>%1: choose a lower sample rate</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="228" />
        <source>%1: Rechner oder Verbindung kommt nicht nach</source>
        <translation>%1: computer or link cannot keep up</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="229" />
        <source>%1: Rechner oder Verbindung kommt nicht nach (StyXmtr %2 % des Rechners)</source>
        <translation>%1: computer or link cannot keep up (StyXmtr %2 % of the computer)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="256" />
        <source>Korrektur deaktiviert</source>
        <translation>Correction disabled</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3081" />
        <source>Senden gesperrt</source>
        <translation>Transmit disabled</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1848" />
        <source>SQL-Pegel: Signal über Schwelle. SQL-Pegel&amp;Voice: Signal über Schwelle und Sprache erkannt (Träger/Rauschen stumm). 0 % = nur Sprache</source>
        <translation>SQL-Level: signal above the threshold. SQL-Level&amp;Voice: signal above the threshold and speech detected (carrier/noise muted). 0 % = speech only</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="224" />
        <source>%1 liefert nur %2 von %3 MS/s</source>
        <translation>%1 delivers only %2 of %3 MS/s</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="234" />
        <source>Abtastrate zu hoch für den Sendestrom zum Pluto: Signal reißt und wird breit. Unter Einstellungen &gt; Radio senken oder Pluto schneller anbinden</source>
        <translation>Sample rate too high for the transmit stream to the Pluto: the signal breaks up and gets wide. Lower it under Settings &gt; Radio or connect the Pluto faster</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="235" />
        <source>%1 schafft diese Abtastrate nicht: Der Ton setzt aus, die Bake rastet nicht ein. Abtastrate unter Einstellungen &gt; Radio senken oder das Gerät an einen anderen USB-Anschluss stecken</source>
        <translation>%1 cannot keep up with this sample rate: audio drops out, the beacon does not lock. Lower the sample rate under Settings &gt; Radio or plug the device into another USB port</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="236" />
        <source>Pluto-Verbindung schafft diese Abtastrate nicht: Der Ton setzt aus, die Bake rastet nicht ein. Abtastrate unter Einstellungen &gt; Radio senken oder Anbindung beschleunigen</source>
        <translation>The Pluto link cannot keep up with this sample rate: audio drops out, the beacon does not lock. Lower the sample rate under Settings &gt; Radio or speed up the link</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="243" />
        <source>Kleinste Abtastrate aktiv. Ursache: Rechner zu langsam oder USB-Verbindung stockt</source>
        <translation>Lowest sample rate active. Cause: computer too slow or USB connection stalling</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="1927" />
        <source>Lautsprecher: %1
Mikrofon: %2</source>
        <translation>Speaker: %1
Microphone: %2</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2120" />
        <source>Keine CW-ID ohne Rufzeichen (Einstellungen &gt; Radio)</source>
        <translation>No CW ID without a callsign (Settings &gt; Radio)</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2255" />
        <source>Panel-Reihe 1</source>
        <translation>Panel row 1</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="2255" />
        <source>Panel-Reihe 2</source>
        <translation>Panel row 2</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3723" />
        <source>Nachgebauter Transponder</source>
        <translation>Simulated transponder</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3737" />
        <source>Aktives Radio: %1</source>
        <translation>Radio in use: %1</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3778" />
        <source>Netz</source>
        <translation>Network</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3780" />
        <source>offen</source>
        <translation>open</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3780" />
        <source>öffnet</source>
        <translation>opening</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3780" />
        <source>zu</source>
        <translation>closed</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3781" />
        <source>Dienst %1</source>
        <translation>Service %1</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3796" />
        <source>On Air</source>
        <translation>On Air</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3811" />
        <source>verloren: DSP %1, Ton %2</source>
        <translation>lost: DSP %1, audio %2</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3812" />
        <source>Aussetzer %1</source>
        <translation>dropouts %1</translation>
    </message>
    <message>
        <location filename="../qml/Main.qml" line="3885" />
        <source>Neue Version %1</source>
        <translation>New version %1</translation>
    </message>
</context>
<context>
    <name>MemoryKeys</name>
    <message>
        <location filename="../qml/MemoryKeys.qml" line="99" />
        <source>Kurz + Speichertaste: einzeln löschen. Lang: alle löschen</source>
        <translation>Short + memory key: clear one. Hold: clear all</translation>
    </message>
    <message>
        <location filename="../qml/MemoryKeys.qml" line="152" />
        <source>Lang drücken = speichern (Frequenz, Modus, Filter, NR, SQL)</source>
        <translation>Hold = store (frequency, mode, filter, NR, SQL)</translation>
    </message>
</context>
<context>
    <name>MemoryRxColumn</name>
    <message>
        <location filename="../qml/MemoryRxColumn.qml" line="267" />
        <source>Nicht verbunden</source>
        <translation>Not connected</translation>
    </message>
    <message>
        <location filename="../qml/MemoryRxColumn.qml" line="269" />
        <source>Der Dienst kennt keine Memory-Receiver</source>
        <translation>The service has no memory receivers</translation>
    </message>
    <message>
        <location filename="../qml/MemoryRxColumn.qml" line="272" />
        <source>VFO-Offset zu groß</source>
        <translation>VFO offset too large</translation>
    </message>
    <message>
        <location filename="../qml/MemoryRxColumn.qml" line="273" />
        <source>Ruht beim Senden</source>
        <translation>Paused while transmitting</translation>
    </message>
    <message>
        <location filename="../qml/MemoryRxColumn.qml" line="274" />
        <source>WFM gibt es im Memory-Receiver nicht</source>
        <translation>WFM is not available in a memory receiver</translation>
    </message>
    <message>
        <location filename="../qml/MemoryRxColumn.qml" line="275" />
        <source>Wartet auf den Empfang …</source>
        <translation>Waiting for reception …</translation>
    </message>
    <message>
        <location filename="../qml/MemoryRxColumn.qml" line="294" />
        <source>Memory-Receiver</source>
        <translation>Memory receivers</translation>
    </message>
</context>
<context>
    <name>MemoryRxWindow</name>
    <message>
        <location filename="../qml/MemoryRxWindow.qml" line="133" />
        <source>Ton wieder freigeben</source>
        <translation>Release the audio again</translation>
    </message>
    <message>
        <location filename="../qml/MemoryRxWindow.qml" line="133" />
        <source>Ton dieses Empfängers halten</source>
        <translation>Hold the audio of this receiver</translation>
    </message>
    <message>
        <location filename="../qml/MemoryRxWindow.qml" line="149" />
        <source>Empfänger auf den VFO übernehmen</source>
        <translation>Take the receiver into the VFO</translation>
    </message>
    <message>
        <location filename="../qml/MemoryRxWindow.qml" line="198" />
        <source>Klick: Empfänger an/aus. Lang: VFO speichern (Frequenz, Modus, Filter, NR, SQL)</source>
        <translation>Click: receiver on/off. Long: store the VFO (frequency, mode, filter, NR, SQL)</translation>
    </message>
</context>
<context>
    <name>MmBeaconPanel</name>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="61" />
        <source>Das Fenster ließ sich nicht öffnen.</source>
        <translation>The window could not be opened.</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="70" />
        <source>Die HSModem-Gegenstelle läuft nicht (Port 40134 belegt, läuft HSModem?). Die Seite erscheint ohne Live-Daten.</source>
        <translation>The HSModem feed is not running (port 40134 in use, is HSModem running?). The page appears without live data.</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="91" />
        <source>Empfang</source>
        <translation>Receive</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="92" />
        <source>Bake</source>
        <translation>Beacon</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="103" />
        <source>empfängt</source>
        <translation>receiving</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="103" />
        <source>zu schwach</source>
        <translation>too weak</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="103" />
        <source>sucht</source>
        <translation>searching</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="106" />
        <source>Rahmen</source>
        <translation>Frames</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="117" />
        <source>Restablage</source>
        <translation>Residual offset</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="124" />
        <source>Letzter Rahmen vor</source>
        <translation>Last frame</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="163" />
        <source>Noch kein MER gemessen. Der Verlauf beginnt mit dem ersten Block, in dem die Bake gefunden wird.</source>
        <translation>No MER measured yet. The history starts with the first block in which the beacon is found.</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="167" />
        <source>Zeitraum</source>
        <translation>Period</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="204" />
        <source>Dateien im Empfang</source>
        <translation>Files coming in</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="234" />
        <source>%1 von %2</source>
        <translation>%1 of %2</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="114" />
        <source>MER (unter ~11 dB gehen Rahmen verloren)</source>
        <translation>MER (below ~11 dB frames get lost)</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="190" />
        <source>DX-Spots der Multimedia-Bake (eigenes Fenster)</source>
        <translation>DX spots of the multimedia beacon (separate window)</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="201" />
        <source>Bake-Archiv öffnen (auch frühere Sitzungen)</source>
        <translation>Open the beacon archive (earlier sessions too)</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="243" />
        <source>Unvollständig (Rest beim nächsten Bake-Durchlauf)</source>
        <translation>Incomplete (the rest comes with the next beacon cycle)</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="251" />
        <source>Noch keine Datei angefangen.</source>
        <translation>No file started yet.</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="274" />
        <source>DX-Spots aus der Bake</source>
        <translation>DX spots from the beacon</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="283" />
        <source>%1 Spots, der neueste oben</source>
        <translation>%1 spots, newest on top</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="289" />
        <source>Spotter</source>
        <translation>Spotter</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="290" />
        <source>Locator</source>
        <translation>Locator</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="291" />
        <source>Kommentar</source>
        <translation>Comment</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="318" />
        <source>Noch keine Spots empfangen.</source>
        <translation>No spots received yet.</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="328" />
        <source>Historie der Multimedia-Bake</source>
        <translation>Multimedia beacon history</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="342" />
        <source>%1 Dateien, die neueste oben</source>
        <translation>%1 files, newest on top</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="373" />
        <source>Noch nichts abgelegt.</source>
        <translation>Nothing stored yet.</translation>
    </message>
    <message>
        <location filename="../qml/MmBeaconPanel.qml" line="385" />
        <source>Multimedia-Bake</source>
        <translation>Multimedia beacon</translation>
    </message>
</context>
<context>
    <name>RecordingPanel</name>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="68" />
        <source>Nimmt den Empfang auf: %1</source>
        <translation>Recording the receiver: %1</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="69" />
        <source>Record nimmt den Empfang auf, ein zweiter Klick beendet.</source>
        <translation>Record records the receiver, a second click stops.</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="70" />
        <source>Play sendet %1</source>
        <translation>Play transmits %1</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="71" />
        <source>Record nimmt den Empfang auf, ein zweiter Klick beendet. Play sendet die letzte Aufnahme, File wählt eine andere.</source>
        <translation>Record records the receiver, a second click stops. Play transmits the last recording, File picks another one.</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="114" />
        <source>%1, %2 Teil(e), %3 Blöcke verloren (Platte zu langsam)</source>
        <translation>%1, %2 part(s), %3 blocks lost (disk too slow)</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="115" />
        <source>%1, %2 Teil(e): %3</source>
        <translation>%1, %2 part(s): %3</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="116" />
        <source>Spielt %1 statt des Pluto, Senden gesperrt</source>
        <translation>Playing %1 instead of the Pluto, transmit locked</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="116" />
        <source>Spielt %1 statt des Pluto</source>
        <translation>Playing %1 instead of the Pluto</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="116" />
        <source>Spielt %1 statt des Empfängers</source>
        <translation>Playing %1 instead of the receiver</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="119" />
        <source>IQ Record nimmt das Spektrum um die Mitte auf, IQ Play spielt es statt des Empfängers (%1) ab.</source>
        <translation>IQ Record records the spectrum around the centre, IQ Play plays it back instead of the receiver (%1).</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="118" />
        <source>IQ Play spielt %1</source>
        <translation>IQ Play plays %1</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="120" />
        <source>IQ Record nimmt das Spektrum um die Mitte auf, IQ Play spielt es statt des Pluto ab.</source>
        <translation>IQ Record records the spectrum around the centre, IQ Play plays it back instead of the Pluto.</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="126" />
        <source>Aufnahme zum Senden wählen</source>
        <translation>Choose a recording to transmit</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="127" />
        <source>Aufnahmen (*.wav *.mp3)</source>
        <translation>Recordings (*.wav *.mp3)</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="133" />
        <source>I/Q-Aufnahme zum Abspielen wählen</source>
        <translation>Choose an I/Q recording to play</translation>
    </message>
    <message>
        <location filename="../qml/RecordingPanel.qml" line="134" />
        <source>I/Q-Aufnahmen (*.wav)</source>
        <translation>I/Q recordings (*.wav)</translation>
    </message>
</context>
<context>
    <name>RelayTable</name>
    <message>
        <location filename="../qml/RelayTable.qml" line="58" />
        <source>Aktiv</source>
        <translation>Active</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="59" />
        <source>Typ</source>
        <translation>Type</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="60" />
        <source>Anschluss</source>
        <translation>Port</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="61" />
        <source>Anzahl</source>
        <translation>Count</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="62" />
        <source>Relais</source>
        <translation>Relay</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="63" />
        <source>Ereignis</source>
        <translation>Event</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="64" />
        <source>Verzögerung (ms)</source>
        <translation>Delay (ms)</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="107" />
        <source>nicht lesbar</source>
        <translation>unreadable</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="108" />
        <source>%1 fehlt</source>
        <translation>%1 missing</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="168" />
        <source>Prüfen</source>
        <translation>Test</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="180" />
        <source>Kein USB-Relais am Rechner des Dienstes gefunden. Erst verbinden, dann suchen.</source>
        <translation>No USB relay found at the service's computer. Connect first, then search.</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="181" />
        <source>Kein USB-Relais gefunden. Steckt es?</source>
        <translation>No USB relay found. Is it plugged in?</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="189" />
        <source>Klick gehört? Dann schaltet das Relais.</source>
        <translation>Heard a click? Then the relay switches.</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="195" />
        <source>Suchen</source>
        <translation>Search</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="204" />
        <source>Andere Schnittstelle</source>
        <translation>Other port</translation>
    </message>
    <message>
        <location filename="../qml/RelayTable.qml" line="211" />
        <source>Hinzufügen</source>
        <translation>Add</translation>
    </message>
</context>
<context>
    <name>ReporterWindow</name>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="83" />
        <source>Stand %1 UTC, 1 Station</source>
        <translation>As of %1 UTC, 1 station</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="84" />
        <source>Stand %1 UTC, %2 Stationen</source>
        <translation>As of %1 UTC, %2 stations</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="85" />
        <source>Keine Verbindung zum Server</source>
        <translation>No connection to the server</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="86" />
        <source>Keine Verbindung zum Server, Stand %1 UTC</source>
        <translation>No connection to the server, as of %1 UTC</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="87" />
        <source>Der Server antwortet nicht wie erwartet</source>
        <translation>The server does not answer as expected</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="88" />
        <source>Der Server antwortet nicht wie erwartet, Stand %1 UTC</source>
        <translation>The server does not answer as expected, as of %1 UTC</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="89" />
        <source>Liste wird geholt …</source>
        <translation>Fetching the list …</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="112" />
        <source>Meldungen der letzten</source>
        <translation>Reports of the last</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="117" />
        <source>%1 min</source>
        <translation>%1 min</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="125" />
        <source>Datum</source>
        <translation>Date</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="128" />
        <source>Rufzeichen</source>
        <translation>Callsign</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="129" />
        <source>Modus</source>
        <translation>Mode</translation>
    </message>
    <message>
        <location filename="../qml/ReporterWindow.qml" line="195" />
        <source>In dieser Zeit hat niemand gemeldet.</source>
        <translation>Nobody has reported in this time.</translation>
    </message>
</context>
<context>
    <name>RigControls</name>
    <message>
        <location filename="../qml/RigControls.qml" line="80" />
        <location filename="../qml/RigControls.qml" line="990" />
        <source>gerastet</source>
        <translation>locked</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="81" />
        <location filename="../qml/RigControls.qml" line="989" />
        <source>verloren, gehalten</source>
        <translation>lost, holding</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="82" />
        <location filename="../qml/RigControls.qml" line="559" />
        <source>sucht</source>
        <translation>searching</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="116" />
        <source>Baken-Sync.</source>
        <translation>Beacon sync</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="117" />
        <source>Band</source>
        <translation>Band</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="118" />
        <source>Empfang</source>
        <translation>Receive</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="120" />
        <source>FreeDV</source>
        <translation>FreeDV</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="126" />
        <source>MM-Bake</source>
        <translation>MM beacon</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="127" />
        <source>Mode</source>
        <translation>Mode</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="128" />
        <source>Senden</source>
        <translation>Transmit</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="129" />
        <source>Ton</source>
        <translation>Audio</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="184" />
        <source>Lautstärke</source>
        <translation>Volume</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="206" />
        <source>AF Mute</source>
        <translation>AF Mute</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="56" />
        <location filename="../qml/RigControls.qml" line="245" />
        <source>HF-Verstärkung</source>
        <translation>RF gain</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="56" />
        <source>Filter</source>
        <translation>Filter</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="56" />
        <location filename="../qml/RigControls.qml" line="299" />
        <source>Filterbreite</source>
        <translation>Filter width</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="56" />
        <source>NR</source>
        <translation>NR</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="56" />
        <location filename="../qml/RigControls.qml" line="325" />
        <source>NR-Level</source>
        <translation>NR level</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="56" />
        <location filename="../qml/RigControls.qml" line="274" />
        <source>DSP-Verstärkung</source>
        <translation>DSP gain</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="57" />
        <source>Auto-Notch</source>
        <translation>Auto notch</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="57" />
        <location filename="../qml/RigControls.qml" line="356" />
        <source>Kompressor</source>
        <translation>Compressor</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="57" />
        <location filename="../qml/RigControls.qml" line="366" />
        <source>Kompression</source>
        <translation>Compression</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="57" />
        <location filename="../qml/RigControls.qml" line="193" />
        <source>Squelch</source>
        <translation>Squelch</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="58" />
        <location filename="../qml/RigControls.qml" line="382" />
        <source>Clipping</source>
        <translation>Clipping</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="58" />
        <location filename="../qml/RigControls.qml" line="391" />
        <source>Clip auf Hüllkurve</source>
        <translation>Envelope clipping</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="58" />
        <source>TBW</source>
        <translation>TBW</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="58" />
        <location filename="../qml/RigControls.qml" line="414" />
        <source>Präsenz</source>
        <translation>Presence</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="58" />
        <source>Hochpass</source>
        <translation>High-pass</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="130" />
        <location filename="../qml/RigControls.qml" line="649" />
        <source>Bandscope</source>
        <translation>Bandscope</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="268" />
        <source>Auto: StyXmtr hält den Ton gleich laut. Off: Es gilt die feste Verstärkung darunter</source>
        <translation>Auto: StyXmtr keeps the audio equally loud. Off: the fixed gain below applies</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="348" />
        <source>Datenmodi: ohne Wirkung, der Ton geht unbearbeitet hinaus</source>
        <translation>Data modes: no effect, the audio goes out unprocessed</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="461" />
        <source>Mikrofon „%1“ nicht gefunden. Senden ist gesperrt, bis es wieder da ist oder im Bereich Audio ein anderes gewählt ist.</source>
        <translation>Microphone “%1” not found. Transmitting is blocked until it is back or another one is chosen in the Audio section.</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="463" />
        <source>Senden gesperrt - StyXmtr ohne --no-tx starten</source>
        <translation>Transmit disabled - start StyXmtr without --no-tx</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="463" />
        <source>Senden gesperrt: Das Radio ist ein Empfänger.</source>
        <translation>Transmitting locked: the radio is a receiver.</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="529" />
        <source>RADE V2: Liegt das Signal zu weit daneben, springt der Empfang einmal um 60 Hz dorthin. Rastet nichts ein, geht es zurück. VFO und Sender bleiben stehen.</source>
        <translation>RADE V2: If the signal is too far off, the receiver jumps 60 Hz towards it, once. If nothing locks, it goes back. VFO and transmitter stay put.</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="559" />
        <source>zuletzt %1</source>
        <translation>last %1</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="585" />
        <source>Rufzeichen</source>
        <translation>Callsign</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="632" />
        <source>Noch kein Rufzeichen (nur RADE V2)</source>
        <translation>No callsign yet (RADE V2 only)</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="675" />
        <source>Wasserfall</source>
        <translation>Waterfall</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="695" />
        <source>Auto: Skala passt sich an, Rauschen bleibt dunkel, Signale hell. Ref/Range: wie das Spektrum. Auch für Detail und NF</source>
        <translation>Auto: the scale adapts, noise stays dark, signals bright. Ref/Range: like the spectrum. Also for Detail and AF</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="704" />
        <source>Spektrum</source>
        <translation>Spectrum</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="788" />
        <source>Max Hold geglättet</source>
        <translation>Max hold smoothed</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="823" />
        <source>Außerhalb der Bänder: nur Empfang.</source>
        <translation>Outside the bands: receive only.</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="823" />
        <source>Auf diesem Band nur Empfang.</source>
        <translation>Receive only on this band.</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="845" />
        <source>Mittlere Bake</source>
        <translation>Middle beacon</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="900" />
        <source>Ein Klick auf die Bake legt sie fest, wenn die Suche danebenliegt.</source>
        <translation>Clicking the beacon pins it when the search is off.</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="916" />
        <source>Manuell</source>
        <translation>Pinned</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="916" />
        <source>Auto</source>
        <translation>Auto</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="938" />
        <location filename="../qml/RigControls.qml" line="1009" />
        <source>Versatz</source>
        <translation>Offset</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="956" />
        <source>Zeitraum</source>
        <translation>Period</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="976" />
        <source>Zustand</source>
        <translation>State</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="989" />
        <location filename="../qml/RigControls.qml" line="990" />
        <location filename="../qml/RigControls.qml" line="994" />
        <location filename="../qml/RigControls.qml" line="1005" />
        <source>festgelegt</source>
        <translation>pinned</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="992" />
        <location filename="../qml/RigControls.qml" line="1016" />
        <source>Korrektur aus</source>
        <translation>correction off</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="994" />
        <location filename="../qml/RigControls.qml" line="1004" />
        <source>Korrektur deaktiviert</source>
        <translation>Correction disabled</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="1018" />
        <source>Drift</source>
        <translation>Drift</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="981" />
        <location filename="../qml/RigControls.qml" line="1024" />
        <source>Trägerabstand</source>
        <translation>Carrier margin</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="557" />
        <source>verstimmt, VFO höher</source>
        <translation>off tune, VFO up</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="558" />
        <source>verstimmt, VFO tiefer</source>
        <translation>off tune, VFO down</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="568" />
        <source>RADE ist digitale Sprache (FreeDV). Beide Seiten brauchen dieselbe Fassung, V1 oder V2.</source>
        <translation>RADE is digital voice (FreeDV). Both sides need the same version, V1 or V2.</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="730" />
        <source>Gleitende Mittelung der Spektrumkurve: Rauschboden ruhig, Signale sofort sichtbar (nicht im Wasserfall, gilt für alle Spektren)</source>
        <translation>Moving average of the spectrum curve: calm noise floor, signals visible at once (not in the waterfall, applies to all spectra)</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="761" />
        <source>S9 unter 144 MHz undefiniert</source>
        <translation>S9 undefined below 144 MHz</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="762" />
        <source>Nur bei eingerasteter Bake (S9-Referenz)</source>
        <translation>Only with the beacon locked (S9 reference)</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="780" />
        <source>Peak Hold (erneut wählen = löschen)</source>
        <translation>Peak hold (choose again = clear)</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="794" />
        <source>Max Hold folgt der Spektrumglättung, sonst ungeglättet</source>
        <translation>Max hold follows the spectrum smoothing, otherwise unsmoothed</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="1026" />
        <source>Güte</source>
        <translation>Quality</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="980" />
        <location filename="../qml/RigControls.qml" line="1032" />
        <source>Feinnachführung</source>
        <translation>Fine tracking</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="993" />
        <location filename="../qml/RigControls.qml" line="1036" />
        <source>eingerastet</source>
        <translation>locked</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="1036" />
        <source>wartet</source>
        <translation>waiting</translation>
    </message>
    <message>
        <location filename="../qml/RigControls.qml" line="1038" />
        <source>Messungen</source>
        <translation>Measurements</translation>
    </message>
</context>
<context>
    <name>SMeterPlot</name>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="99" />
        <source>Untere Bake</source>
        <translation>Lower beacon</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="101" />
        <source>Obere Bake</source>
        <translation>Upper beacon</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="103" />
        <source>Multimedia-Bake</source>
        <translation>Multimedia beacon</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="105" />
        <source>Mittlere Bake</source>
        <translation>Middle beacon</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="110" />
        <source>S/N, letzte %1 min</source>
        <translation>S/N, last %1 min</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="112" />
        <source>S-Meter, letzte %1 min</source>
        <translation>S-meter, last %1 min</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="114" />
        <source>Baken-S/N (%1), letzte %2 min</source>
        <translation>Beacon S/N (%1), last %2 min</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="115" />
        <source>Baken-S/N, letzte %1 min</source>
        <translation>Beacon S/N, last %1 min</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="194" />
        <source>Zeitraum</source>
        <translation>Period</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="203" />
        <source>Einheit</source>
        <translation>Unit</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="213" />
        <source>Glätten</source>
        <translation>Smooth</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="262" />
        <source>Aktuell</source>
        <translation>Current</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="271" />
        <source>Höchstwert</source>
        <translation>Maximum</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="273" />
        <source>Mittelwert</source>
        <translation>Average</translation>
    </message>
    <message>
        <location filename="../qml/SMeterPlot.qml" line="275" />
        <source>Tiefstwert</source>
        <translation>Minimum</translation>
    </message>
</context>
<context>
    <name>SettingsDialog</name>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="667" />
        <source>Darstellung</source>
        <translation>Appearance</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="671" />
        <source>Schnittstellen</source>
        <translation>Interfaces</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="672" />
        <source>MIDI</source>
        <translation>MIDI</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="673" />
        <source>Konsole</source>
        <translation>Console</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="674" />
        <source>Registrierung</source>
        <translation>Registration</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="675" />
        <source>Über</source>
        <translation>About</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="676" />
        <source>Fehlerbericht</source>
        <translation>Problem report</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="774" />
        <source>Farbdesign</source>
        <translation>Colour theme</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="781" />
        <source>Dunkel</source>
        <translation>Dark</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="782" />
        <source>Hell</source>
        <translation>Light</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="762" />
        <location filename="../qml/SettingsDialog.qml" line="783" />
        <source>Wie das System</source>
        <translation>Like the system</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="755" />
        <source>Sprache</source>
        <translation>Language</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="927" />
        <source>Layout</source>
        <translation>Layout</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1127" />
        <source>Betriebsarten im Menü Mode</source>
        <translation>Modes in the Mode menu</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1329" />
        <source>Lautsprecher</source>
        <translation>Speaker</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1333" />
        <location filename="../qml/SettingsDialog.qml" line="1342" />
        <source>Vorgabe des Systems</source>
        <translation>System default</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1337" />
        <source>Mikrofon</source>
        <translation>Microphone</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1350" />
        <source>Daten (USB-D, LSB-D)</source>
        <translation>Data (USB-D, LSB-D)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1353" />
        <source>Ausgang zum Datenprogramm</source>
        <translation>Output to the data program</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1358" />
        <location filename="../qml/SettingsDialog.qml" line="1382" />
        <source>wie Lautsprecher</source>
        <translation>same as speaker</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1362" />
        <source>Eingang vom Datenprogramm</source>
        <translation>Input from the data program</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1368" />
        <location filename="../qml/SettingsDialog.qml" line="1392" />
        <source>wie Mikrofon</source>
        <translation>same as microphone</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1398" />
        <source>Aufnahmen (Recording)</source>
        <translation>Recordings (Recording)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1401" />
        <source>Ordner</source>
        <translation>Folder</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1411" />
        <source>Wählen …</source>
        <translation>Choose …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1415" />
        <source>Format</source>
        <translation>Format</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1422" />
        <source>MP3 (LAME fehlt)</source>
        <translation>MP3 (LAME missing)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1430" />
        <source>I/Q (IQ Record)</source>
        <translation>I/Q (IQ Record)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1438" />
        <source>16 Bit (empfohlen)</source>
        <translation>16 bit (recommended)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1439" />
        <source>32 Bit Gleitkomma</source>
        <translation>32 bit float</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1448" />
        <source>Eine Datei</source>
        <translation>One file</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1449" />
        <source>Teile zu 1 GB</source>
        <translation>1 GB parts</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1450" />
        <source>Teile zu 2 GB</source>
        <translation>2 GB parts</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="300" />
        <source>Die Eingabe „%1“ ist noch nicht übernommen.</source>
        <translation>The entry “%1” has not been applied yet.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="303" />
        <source>Geändert: %1.</source>
        <translation>Changed: %1.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="305" />
        <source>„%1“ ist noch nicht gespeichert.</source>
        <translation>“%1” is not saved yet.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="306" />
        <source>Übernehmen behält die Änderungen, Verwerfen setzt zurück.</source>
        <translation>Apply keeps the changes, Discard resets them.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="773" />
        <source>Wasserfall bleibt dunkel (auch im hellen Design).</source>
        <translation>The waterfall stays dark (also in the light theme).</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="844" />
        <source>Ein, 1 Hz genau</source>
        <translation>On, 1 Hz steps</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="845" />
        <source>Ein, 10 Hz genau</source>
        <translation>On, 10 Hz steps</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="846" />
        <source>Ein, 100 Hz genau</source>
        <translation>On, 100 Hz steps</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="847" />
        <source>Ein, 1 kHz genau</source>
        <translation>On, 1 kHz steps</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="848" />
        <source>Ein, 10 kHz genau</source>
        <translation>On, 10 kHz steps</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="849" />
        <source>Ein, 100 kHz genau</source>
        <translation>On, 100 kHz steps</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="858" />
        <source>Statusbereich</source>
        <translation>Status area</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="867" />
        <source>Status</source>
        <translation>Status</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="868" />
        <source>Interaktiv</source>
        <translation>Interactive</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="925" />
        <source>Def#1: alles untereinander. Def#2 und Def#3: oben eine Anzeige, darunter die Bereiche mit eigenem Scrollbereich. Die drei Standard-Layouts sind fest. Unter neuem Namen speichern, dann lässt sich alles auf dieser Seite ändern; ein eigenes Layout merkt sich jede Änderung sofort. Beim Start gilt das Layout vom Beenden.</source>
        <translation>Def#1: everything stacked. Def#2 and Def#3: one display on top, the areas below in their own scroll area. The three standard layouts are fixed. Save under a new name, then everything on this page can be changed; an own layout keeps every change at once. At the start the layout in use at exit applies.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="926" />
        <source>Standard-Layout, nicht änderbar. Zum Ändern unter neuem Namen speichern.</source>
        <translation>Standard layout, cannot be changed. To change it, save it under a new name.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1029" />
        <source>Jedes Layout merkt sich Vollbild, Panel-Reihe 2, Reihenfolge, Clock und Mode-Betriebsarten selbst. Hier gilt das gewählte Layout.</source>
        <translation>Each layout keeps its own full screen, panel row 2, order, Clock and modes in the Mode menu. Settings here apply to the selected layout.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1054" />
        <source>Panel-Reihe 2: ein Panel zugleich (Haken) oder beliebig viele (ohne Haken).</source>
        <translation>Panel row 2: one panel at a time (ticked) or any number (unticked).</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1126" />
        <source>Nur im Menü Mode ausgeblendet (sonst weiter erreichbar).</source>
        <translation>Hidden only in the Mode menu (still reachable elsewhere).</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1164" />
        <source>MR1 bis MR(Zahl) sichtbar. Ausgeblendete ruhen mit gespeicherter Frequenz und erscheinen unverändert wieder.</source>
        <translation>MR1 up to MR(number) visible. Hidden ones rest with their frequency kept and come back unchanged.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1165" />
        <source>Anzahl der Memory-Receiver</source>
        <translation>Number of memory receivers</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1325" />
        <source>AF-Set %1 (Lautsprecher/Mikrofon)</source>
        <translation>AF set %1 (speaker/microphone)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1352" />
        <source>In USB-D/LSB-D ersetzt dieser Weg Mikrofon und Lautsprecher. Der Ton bleibt unbearbeitet: keine Mic-/AF-Regler, EQ, VOX, Kompressor oder Hochpass. Nur der feste Ein-/Ausgangspegel gilt (−30 bis +12 dB, Standard 0 dB). Für WSJT-X, FreeDV, fldigi: virtuelles Kabel (z. B. VB-Cable) wählen und dort dasselbe einstellen.</source>
        <translation>In USB-D/LSB-D this path replaces microphone and speaker. The audio stays unprocessed: no mic/AF controls, EQ, VOX, compressor or high-pass. Only the fixed input/output level applies (−30 to +12 dB, default 0 dB). For WSJT-X, FreeDV, fldigi: choose a virtual cable (e.g. VB-Cable) and set the same one there.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1376" />
        <source>In CW-D/CW-R-D ersetzt dieser Weg Mikrofon und Lautsprecher (MorseKeyer, CW-Dekoder). Ton unverändert wie in USB-D, eigener fester Pegel (Standard 0 dB). Empfang wie CW/CW-R. Gesendet wird der Programmton, um die CW-Tonhöhe versetzt (gleiche Tonhöhe: Träger auf angezeigter Frequenz). PTT wie USB-D.</source>
        <translation>In CW-D/CW-R-D this path replaces microphone and speaker (MorseKeyer, CW decoder). Audio unprocessed as in USB-D, with its own fixed level (default 0 dB). Reception as in CW/CW-R. The program's tone is transmitted, offset by the CW pitch (same pitch: carrier on the displayed frequency). PTT as in USB-D.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1400" />
        <source>Aufnahme wie empfangen, ohne Pegelanhebung. Dateiname mit UTC-Zeit und Frequenz (kHz). MP3 64 kbit/s mono. Play: sendet WAV/MP3 über den Voice-Keyer.</source>
        <translation>Records reception as received, without raising the level. File name with UTC time and frequency (kHz). MP3 64 kbit/s mono. Play: transmits WAV/MP3 via the Voice-Keyer.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1429" />
        <source>IQ Record: ganzes Spektrum als I/Q-WAV im selben Ordner (ab 4 GB RF64, Teile _001, _002 …). Bei 1,344 MS/s ca. 19 GB/h mit 16 Bit (32 Bit: doppelt). 16 Bit verliert nichts (Pluto: 12 Bit). IQ Play spielt Teile automatisch nacheinander ab, braucht Pluto und gleiche Abtastrate, sendet nicht.</source>
        <translation>IQ Record: whole spectrum as I/Q WAV in the same folder (RF64 above 4 GB, parts _001, _002 …). At 1.344 MS/s about 19 GB/h with 16 bit (32 bit: double). 16 bit loses nothing (Pluto: 12 bit). IQ Play plays the parts one after another by itself, needs the Pluto and the same sample rate, does not transmit.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1458" />
        <source>Ordner für Aufnahmen</source>
        <translation>Folder for recordings</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1535" />
        <source>Takt-Korrektur des Pluto (−100 bis +100 ppm), wirkt auf Empfang, Senden und Abtastrate. QO-100: 1 ppm ≈ 0,74 kHz (RX) bzw. 2,4 kHz (TX). Das Feld zeigt den Wert im Pluto. Der Pluto behält ihn bis zum Abschalten. Änderungen schreibt StyXmtr beim Verbinden (nie während einer Sendung). Mit Haken bei jedem Verbinden (auch 0). Anzeige auf ca. 0,025 ppm gerundet. Über 100 ppm neben 40 MHz: kein Senden. Mit GPS: 0. Anders als der RX-Offset (LNB-Ablage) verschiebt der Takt Empfang und Senden gemeinsam.</source>
        <translation>Clock correction of the Pluto (−100 to +100 ppm), acts on receive, transmit and sample rate. QO-100: 1 ppm ≈ 0.74 kHz (RX) or 2.4 kHz (TX). The field shows the value in the Pluto. The Pluto keeps it until powered off. StyXmtr writes changes when connecting (never during a transmission). Ticked: on every connect (also 0). Display rounded to about 0.025 ppm. More than 100 ppm off 40 MHz: no transmitting. With GPS: 0. Unlike the RX offset (LNB offset), the clock shifts receive and transmit together.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1610" />
        <source>Abtastrate des Pluto. Wasserfall: ca. 80 %. Sparsam: weniger Last, auf QO-100 nicht der ganze Transponder. Breit/Sehr breit: mehr von 2 m, 70 cm und höheren Bändern, aber viel Rechenleistung (Raspberry Pi: oft zu viel). Ändern verbindet kurz neu.</source>
        <translation>Sample rate of the Pluto. Waterfall: about 80 %. Economical: less load, on QO-100 not the whole transponder. Wide/very wide: more of 2 m, 70 cm and higher bands, but a lot of computing power (Raspberry Pi: often too much). Changing it reconnects briefly.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1679" />
        <source>Nur für Pluto mit 2r2t-Firmware (fw_setenv mode 2r2t, Neustart). Haken: Antennenwahl RX1/RX2, TX1/TX2 je Band in der Seitenleiste. Ohne: RX1/TX1. Verbindet kurz neu.</source>
        <translation>Only for a Pluto with 2r2t firmware (fw_setenv mode 2r2t, restart). Ticked: antenna choice RX1/RX2, TX1/TX2 per band in the side bar. Unticked: RX1/TX1. Reconnects briefly.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1801" />
        <source>Sendepuffer zum Pluto, 60–500 ms. Bei verzerrtem oder abgehacktem Signal (z. B. WLAN) erhöhen, z. B. 300 ms. Mehr Puffer = mehr Latenz. Leer = %1 ms (Konfiguration). Verbindet kurz neu.</source>
        <translation>Transmit buffer to the Pluto, 60–500 ms. If the signal is distorted or choppy (e.g. Wi-Fi), raise it, e.g. to 300 ms. More buffer = more latency. Empty = %1 ms (configuration). Reconnects briefly.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1835" />
        <source>Bänder und Konverter</source>
        <translation>Bands and converters</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1846" />
        <source>Band</source>
        <translation>Band</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1847" />
        <source>TX-Konverter (MHz)</source>
        <translation>TX converter (MHz)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1848" />
        <source>RX-Konverter (MHz)</source>
        <translation>RX converter (MHz)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1873" />
        <source>13cm/3cm (QO-100)</source>
        <translation>13cm/3cm (QO-100)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1634" />
        <source>Höchstleistung</source>
        <translation>Maximum power</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1667" />
        <source>neu ab dem nächsten Verbinden</source>
        <translation>new from the next connection</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1668" />
        <source>gilt jetzt: %1 dBm</source>
        <translation>now in effect: %1 dBm</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1798" />
        <source>Sendepuffer</source>
        <translation>TX buffer</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1603" />
        <source>Abtastrate</source>
        <translation>Sample rate</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1592" />
        <source>Mit externer Referenz verstimmt die Korrektur den Takt</source>
        <translation>With an external reference the correction detunes the clock</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1618" />
        <source>sparsam</source>
        <translation>economical</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1618" />
        <source>Standard</source>
        <translation>standard</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1619" />
        <source>breit</source>
        <translation>wide</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1619" />
        <source>sehr breit</source>
        <translation>very wide</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1620" />
        <source>%1 MS/s, %2</source>
        <translation>%1 MS/s, %2</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1622" />
        <source>Wie in der Konfiguration (%1 MS/s)</source>
        <translation>As in the configuration (%1 MS/s)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2081" />
        <source>FM-Hub</source>
        <translation>FM deviation</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1976" />
        <source>Pegel ohne Bake</source>
        <translation>Level without beacon</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1688" />
        <location filename="../qml/SettingsDialog.qml" line="1698" />
        <source>Empfang kalibrieren</source>
        <translation>Calibrate reception</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1707" />
        <source>Messung übernehmen</source>
        <translation>Apply measurement</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1714" />
        <source>läuft, etwa eine halbe Minute</source>
        <translation>running, about half a minute</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2060" />
        <source>PTT-Timer</source>
        <translation>PTT timer</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1740" />
        <source>Verstärkung</source>
        <translation>Gain</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1742" />
        <source>Rauschboden</source>
        <translation>Noise floor</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1744" />
        <source>Streuung</source>
        <translation>Scatter</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1764" />
        <source>Übernommen. Gilt ab jetzt bei jedem Verbinden.</source>
        <translation>Applied. From now on it is used on every connect.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1776" />
        <source>Zuletzt übernommen: %1 dB, %2 dBFS/Hz (%3)</source>
        <translation>Last applied: %1 dB, %2 dBFS/Hz (%3)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2180" />
        <location filename="../qml/SettingsDialog.qml" line="3818" />
        <location filename="../qml/SettingsDialog.qml" line="3869" />
        <source>Schnittstelle</source>
        <translation>Port</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2185" />
        <location filename="../qml/SettingsDialog.qml" line="2192" />
        <location filename="../qml/SettingsDialog.qml" line="3823" />
        <location filename="../qml/SettingsDialog.qml" line="3830" />
        <location filename="../qml/SettingsDialog.qml" line="3874" />
        <location filename="../qml/SettingsDialog.qml" line="3881" />
        <source>Automatisch</source>
        <translation>Automatic</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2196" />
        <location filename="../qml/SettingsDialog.qml" line="3834" />
        <location filename="../qml/SettingsDialog.qml" line="3885" />
        <source>Suchen</source>
        <translation>Search</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3862" />
        <source>Gefunden: %1</source>
        <translation>Found: %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2272" />
        <source>rigctld-Ausgang auf Port %1</source>
        <translation>rigctld output on port %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2326" />
        <source>Rig für LogRunner freigeben</source>
        <translation>Share rig with LogRunner</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2337" />
        <source>Adresse</source>
        <translation>Address</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2344" />
        <source>Schlüssel</source>
        <translation>Key</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2243" />
        <source>erst loslassen</source>
        <translation>release first</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2512" />
        <source>Taste</source>
        <translation>Button</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2513" />
        <source>Regler (absolut)</source>
        <translation>Fader/knob (absolute)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2514" />
        <source>Drehgeber 1/127</source>
        <translation>Encoder 1/127</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2515" />
        <source>Drehgeber 65/63</source>
        <translation>Encoder 65/63</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2516" />
        <source>Drehgeber 1/65</source>
        <translation>Encoder 1/65</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2527" />
        <source>Eingang</source>
        <translation>Input</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="843" />
        <location filename="../qml/SettingsDialog.qml" line="866" />
        <location filename="../qml/SettingsDialog.qml" line="2534" />
        <location filename="../qml/SettingsDialog.qml" line="2550" />
        <location filename="../qml/SettingsDialog.qml" line="3803" />
        <source>Aus</source>
        <translation>Off</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2543" />
        <source>Ausgang</source>
        <translation>Output</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2559" />
        <location filename="../qml/SettingsDialog.qml" line="2807" />
        <source>Zuletzt</source>
        <translation>Last</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2585" />
        <location filename="../qml/SettingsDialog.qml" line="2843" />
        <source>Vorlage</source>
        <translation>Template</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2594" />
        <source>Keine</source>
        <translation>None</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2615" />
        <location filename="../qml/SettingsDialog.qml" line="2872" />
        <source>Name der eigenen Vorlage</source>
        <translation>Name of your own template</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="958" />
        <location filename="../qml/SettingsDialog.qml" line="2620" />
        <location filename="../qml/SettingsDialog.qml" line="2889" />
        <source>Speichern</source>
        <translation>Save</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2644" />
        <source>Am Controller: Taste drücken oder Regler nach rechts drehen …</source>
        <translation>On the controller: press a key or turn a knob to the right …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2647" />
        <source>Neue Belegung</source>
        <translation>New assignment</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="398" />
        <location filename="../qml/SettingsDialog.qml" line="502" />
        <location filename="../qml/SettingsDialog.qml" line="568" />
        <location filename="../qml/SettingsDialog.qml" line="2663" />
        <location filename="../qml/SettingsDialog.qml" line="3231" />
        <location filename="../qml/SettingsDialog.qml" line="3528" />
        <source>Abbrechen</source>
        <translation>Cancel</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2663" />
        <location filename="../qml/SettingsDialog.qml" line="3231" />
        <source>Lernen</source>
        <translation>Learn</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2244" />
        <source>vom PTT-Timer zurückgenommen</source>
        <translation>released by the PTT timer</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2146" />
        <source>Nach einem Absturz bleiben angezogene Relais bis zum USB-Trennen angezogen, Pluto stumm.</source>
        <translation>After a crash, closed relays stay closed until USB is unplugged, Pluto silent.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2675" />
        <source>Belegungen</source>
        <translation>Assignments</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2678" />
        <source>Noch nichts belegt.</source>
        <translation>Nothing assigned yet.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2710" />
        <source>Entfernen</source>
        <translation>Remove</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2735" />
        <source>Bildtaste %1, Seite %2</source>
        <translation>Display key %1, page %2</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2742" />
        <source>Dialpad: %1</source>
        <translation>Dialpad: %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2793" />
        <source>Keypad</source>
        <translation>Keypad</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2797" />
        <location filename="../qml/SettingsDialog.qml" line="2804" />
        <source>● verbunden</source>
        <translation>● connected</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2797" />
        <source>○ nicht gefunden</source>
        <translation>○ not found</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2799" />
        <source>Dialpad</source>
        <translation>Dialpad</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2910" />
        <source>Seite</source>
        <translation>Page</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3055" />
        <location filename="../qml/SettingsDialog.qml" line="3099" />
        <location filename="../qml/SettingsDialog.qml" line="3116" />
        <source>frei</source>
        <translation>free</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2778" />
        <location filename="../qml/SettingsDialog.qml" line="3197" />
        <source>– frei –</source>
        <translation>– free –</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="27" />
        <source>Einstellungen</source>
        <translation>Settings</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="358" />
        <source>Einstellungen schließen?</source>
        <translation>Close settings?</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="392" />
        <source>Verwerfen</source>
        <translation>Discard</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="602" />
        <source>Pegel</source>
        <translation>Level</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="668" />
        <source>Audio</source>
        <translation>Audio</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="677" />
        <source>CW-Taste</source>
        <translation>CW key</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="678" />
        <source>Farbschemata</source>
        <translation>Colour schemes</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="834" />
        <source>Frequenz am Mauszeiger</source>
        <translation>Frequency at the mouse pointer</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="55" />
        <location filename="../qml/SettingsDialog.qml" line="980" />
        <source>Instrumente</source>
        <translation>Meters</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="789" />
        <source>Bandscope</source>
        <translation>Bandscope</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="790" />
        <source>Zeilen für DX-Spots</source>
        <translation>Rows for DX spots</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="799" />
        <source>Höhe des Bandscope</source>
        <translation>Height of the band scope</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="976" />
        <source>Bedienspalte</source>
        <translation>Control column</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="984" />
        <source>Gruppenname</source>
        <translation>Group names</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="991" />
        <source>Gruppenwechsel RX/TX</source>
        <translation>Switch groups RX/TX</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="996" />
        <source>Pegelanzeigen</source>
        <translation>Level meters</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1005" />
        <source>Durchgehend</source>
        <translation>Continuous</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1011" />
        <source>Trägheit der Pegelanzeigen</source>
        <translation>Level meter inertia</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1019" />
        <source>Ohne</source>
        <translation>None</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1020" />
        <source>Mittel</source>
        <translation>Medium</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1021" />
        <source>Stark</source>
        <translation>Strong</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="57" />
        <source>Empfang</source>
        <translation>Receive</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="917" />
        <source>Hauptfenster</source>
        <translation>Main window</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1030" />
        <source>Vollbild</source>
        <translation>Full screen</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="59" />
        <location filename="../qml/SettingsDialog.qml" line="1055" />
        <source>Panel-Reihe 2</source>
        <translation>Panel row 2</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1004" />
        <source>Segmente</source>
        <translation>Segments</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1006" />
        <source>Band</source>
        <comment>meter style</comment>
        <translation>Bar</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="59" />
        <location filename="../qml/SettingsDialog.qml" line="1043" />
        <source>Panel-Reihe 1</source>
        <translation>Panel row 1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1034" />
        <source>StyXmtr startet mit Vollbild</source>
        <translation>StyXmtr starts in full screen</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1047" />
        <location filename="../qml/SettingsDialog.qml" line="1059" />
        <source>Nur ein Panel zugleich</source>
        <translation>Only one panel at a time</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1870" />
        <source>Pluto empfängt und sendet direkt (ohne Konverter). Transverter folgen später</source>
        <translation>The Pluto receives and transmits directly (no converter). Transverters will follow later</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="61" />
        <location filename="../qml/SettingsDialog.qml" line="2033" />
        <source>Rufzeichen</source>
        <translation>Callsign</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1910" />
        <source>Offset-Kompensation</source>
        <translation>Offset compensation</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1920" />
        <source>RX-Offset</source>
        <translation>RX offset</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1921" />
        <source>TX-Offset</source>
        <translation>TX offset</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1526" />
        <source>Taktkorrektur</source>
        <translation>Clock correction</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1566" />
        <source>Beim Verbinden anwenden</source>
        <translation>Apply when connecting</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1582" />
        <source>wird beim nächsten Verbinden geschrieben</source>
        <translation>written at the next connection</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1585" />
        <source>im Pluto: %1 Hz, %2 ppm gegen %3 MHz</source>
        <translation>in the Pluto: %1 Hz, %2 ppm against %3 MHz</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1590" />
        <source>mehr als 100 ppm daneben, Senden gesperrt</source>
        <translation>more than 100 ppm off, transmitting blocked</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1594" />
        <source>bleibt, bis der Pluto stromlos ist</source>
        <translation>stays until the Pluto loses power</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1675" />
        <location filename="../qml/SettingsDialog.qml" line="1682" />
        <source>2R2T-Modus</source>
        <translation>2R2T mode</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1960" />
        <location filename="../qml/SettingsDialog.qml" line="1967" />
        <source>Bakenkorrektur</source>
        <translation>Beacon correction</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1515" />
        <source>Pluto</source>
        <translation>Pluto</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1074" />
        <source>Reihenfolge linke Spalte</source>
        <translation>Order of the left column</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1075" />
        <source>Sieben Plätze, „–“ lässt einen frei. Eine Gruppe darf links und rechts stehen, die Memory-Receiver nur einmal. Die Taste &lt; links über dem Bandscope klappt die Spalte ein.</source>
        <translation>Seven places, “–” leaves one empty. A group may stand on the left and on the right, the memory receivers only once. The button &lt; at the left above the band scope folds the column in.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1076" />
        <source>Reihenfolge rechte Spalte</source>
        <translation>Order of the right column</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="55" />
        <source>Instrumente RX</source>
        <translation>Meters RX</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="56" />
        <source>Instrumente TX</source>
        <translation>Meters TX</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="56" />
        <source>Instrumente Status</source>
        <translation>Meters status</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="61" />
        <location filename="../qml/SettingsDialog.qml" line="1159" />
        <source>Memory-Receiver</source>
        <translation>Memory receivers</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="67" />
        <source>Memory-Receiver %1</source>
        <translation>Memory receiver %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="877" />
        <source>Feinansicht</source>
        <translation>Fine view</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="880" />
        <source>Beim Abstimmen einblenden</source>
        <translation>Show while tuning</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="951" />
        <source>Name des Layouts</source>
        <translation>Layout name</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="965" />
        <location filename="../qml/SettingsDialog.qml" line="4297" />
        <source>Löschen</source>
        <translation>Delete</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1042" />
        <source>Panel-Reihe 1: ein Panel zugleich (Haken) oder beliebig viele untereinander (ohne Haken).</source>
        <translation>Panel row 1: one panel at a time (ticked) or any number one below the other (unticked).</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1077" />
        <source>Sieben Plätze, „–“ lässt einen frei. In einer Spalte steht jede Gruppe nur einmal, eine schon vergebene tauscht den Platz. Jedes Layout für sich.</source>
        <translation>Seven places, “–” leaves one empty. In one column each group stands only once, one already placed swaps places. Each layout on its own.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1267" />
        <source>Die drei Einsteller gelten für alle Memory-Receiver.</source>
        <translation>The three controls apply to all memory receivers.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="887" />
        <location filename="../qml/SettingsDialog.qml" line="1268" />
        <source>Ref.-Pegel</source>
        <translation>Ref. level</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="476" />
        <source>Standard-Layout</source>
        <translation>Standard layout</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="488" />
        <source>„%1“ ist ein Standard-Layout und lässt sich nicht ändern. Legen Sie zuerst eine eigene Kopie an: unter „Layout“ einen Namen eintippen und „Speichern“ klicken. Die Kopie können Sie dann nach Belieben anpassen.</source>
        <translation>“%1” is a standard layout and cannot be changed. First make a copy of your own: type a name under “Layout” and click “Save”. You can then adjust the copy as you like.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="496" />
        <source>Kopie anlegen</source>
        <translation>Make a copy</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="670" />
        <source>IO-Steuerung</source>
        <translation>IO control</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="680" />
        <source>Frequenzlabels</source>
        <translation>Frequency labels</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="896" />
        <location filename="../qml/SettingsDialog.qml" line="1277" />
        <source>Umfang</source>
        <translation>Range</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="905" />
        <location filename="../qml/SettingsDialog.qml" line="1286" />
        <source>Aufteilung Spektrum | Wasserfall</source>
        <translation>Split spectrum | waterfall</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1180" />
        <source>Der Empfänger spielt auf dieses Kabel, solange er an ist, unabhängig von Lautsprechertaste, AF und AF Mute. Jeder Empfänger braucht sein eigenes virtuelles Kabel (z. B. VB-Cable), im anderen Programm dasselbe als Eingang wählen.</source>
        <translation>The receiver plays on this cable while it is on, regardless of speaker button, AF and AF Mute. Each receiver needs its own virtual cable (e.g. VB-Cable); choose the same one as input in the other program.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1181" />
        <source>Virtuelles Audiokabel</source>
        <translation>Virtual audio cable</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="591" />
        <location filename="../qml/SettingsDialog.qml" line="1202" />
        <source>kein Kabel</source>
        <translation>no cable</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1479" />
        <source>Signal schwach: Bei %1 dB Verstärkung bleiben %2 dB Luft (Ziel %3 dB). Empfang geht trotzdem.</source>
        <translation>Weak signal: at %1 dB gain, %2 dB headroom remains (target %3 dB). Reception still works.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1483" />
        <source>Signal stark: Schon bei %1 dB Verstärkung nur %2 dB Luft (Ziel %3 dB). Ein Dämpfungsglied hilft.</source>
        <translation>Strong signal: even at %1 dB gain only %2 dB headroom (target %3 dB). An attenuator helps.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1487" />
        <source>Messung unruhig: Die Läufe streuen um %1 dB (Grenze %2 dB). Besser später noch einmal kalibrieren.</source>
        <translation>Unsteady measurement: the runs scatter by %1 dB (limit %2 dB). Better calibrate again later.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2020" />
        <source>Leistungsschwache Rechner</source>
        <translation>Low-power computers</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1534" />
        <source>Takt-Korrektur des Sticks (−100 bis +100 ppm), wirkt auf Empfang und Abtastrate. QO-100: 1 ppm ≈ 0,74 kHz. StyXmtr schreibt sie bei jedem Verbinden, denn der Stick merkt sie sich nicht. Einfache Sticks liegen oft um einige 10 ppm daneben. Für die Ablage des LNB ist der RX-Offset da. Verbindet kurz neu.</source>
        <translation>Clock correction of the stick (−100 to +100 ppm), acts on receive and sample rate. QO-100: 1 ppm ≈ 0.74 kHz. StyXmtr writes it at every connection, because the stick does not remember it. Simple sticks are often off by some tens of ppm. The RX offset is there for the offset of the LNB. Reconnects briefly.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1609" />
        <source>Abtastrate des Sticks. Wasserfall: ca. 80 %. Sparsam: weniger Last, auf QO-100 nicht der ganze Transponder. Breit: mehr Spektrum, aber mehr Rechenleistung. Ändern verbindet kurz neu.</source>
        <translation>Sample rate of the stick. Waterfall: about 80 %. Economical: less load, on QO-100 not the whole transponder. Wide: more spectrum, but more computing power. Changing it reconnects briefly.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1693" />
        <source>Misst Verstärkung und Rauschboden (Schüssel ausgerichtet, Baken sichtbar). Dauert ca. 30 s und unterbricht die Verbindung. Wirkt auf S/N, Rauschsperre und Tonregelung. Gilt nur für die Abtastrate, mit der kalibriert wurde. Sendet nicht.</source>
        <translation>Measures gain and noise floor (dish aligned, beacons visible). Takes about 30 s and interrupts the connection. Affects S/N, squelch and audio gain control. Only valid for the sample rate it was calibrated at. Does not transmit.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1790" />
        <source>Kalibriert bei %1 MS/s, eingestellt sind %2 MS/s. Die Kalibrierung gilt nur für ihre Abtastrate: bitte neu kalibrieren.</source>
        <translation>Calibrated at %1 MS/s, set to %2 MS/s. The calibration only holds for its own sample rate: please calibrate again.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1829" />
        <source>StyXmtr</source>
        <translation>StyXmtr</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2064" />
        <source>PTT-Timer: max. Sendedauer am Stück (Standard 5 min, höchstens 15), gilt für alle PTT-Quellen. Restzeit im Balken PTT unter Instrumente. 0 = aus, dann keine Überwachung mehr. Gilt sofort.</source>
        <translation>PTT timer: maximum continuous transmit time (default 5 min, at most 15), applies to every PTT source. Remaining time in the PTT bar under Meters. 0 = off, then no monitoring at all. Takes effect at once.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1983" />
        <source>S-Meter-Korrektur für alles ohne Bake (S9 = −93 dBm nach IARU Region 1). Der Bezug stammt vom Pluto, beim Stick ist die Anzeige deshalb nur ein Anhalt. Mit einem bekannten Signal einstellen. Zeigt es zu wenig: erhöhen, zu viel: senken. −30 bis +30 dB, gilt sofort.</source>
        <translation>S-meter correction for everything without a beacon (S9 = −93 dBm per IARU Region 1). The reference comes from the Pluto, so with a stick the reading is only a rough guide. Set it with a known signal. Shows too little: raise, too much: lower. −30 to +30 dB, applies at once.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2097" />
        <source>FreeDV</source>
        <translation>FreeDV</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2104" />
        <source>FreeDV auf dem ganzen NB-Transponder</source>
        <translation>FreeDV on the whole NB transponder</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2161" />
        <source>Fußschalter (serieller Eingang)</source>
        <translation>Foot switch (serial input)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2172" />
        <source>PTT über Fußschalter</source>
        <translation>PTT via foot switch</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2199" />
        <source>Leitung</source>
        <translation>Line</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2211" />
        <source>Verhalten</source>
        <translation>Behaviour</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2215" />
        <source>Halten</source>
        <translation>Hold</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2215" />
        <source>Rastend</source>
        <translation>Latch</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2226" />
        <source>Umkehren (Schalter mit Öffner)</source>
        <translation>Invert (normally closed switch)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2240" />
        <location filename="../qml/SettingsDialog.qml" line="3898" />
        <source>Suche den Adapter …</source>
        <translation>Looking for the adapter …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2241" />
        <source>%1: Schalter %2</source>
        <translation>%1: switch %2</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2242" />
        <location filename="../qml/SettingsDialog.qml" line="3851" />
        <location filename="../qml/SettingsDialog.qml" line="3900" />
        <location filename="../qml/SettingsDialog.qml" line="3901" />
        <location filename="../qml/SettingsDialog.qml" line="3902" />
        <source>gedrückt</source>
        <translation>pressed</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2242" />
        <location filename="../qml/SettingsDialog.qml" line="3851" />
        <location filename="../qml/SettingsDialog.qml" line="3900" />
        <location filename="../qml/SettingsDialog.qml" line="3901" />
        <location filename="../qml/SettingsDialog.qml" line="3902" />
        <source>offen</source>
        <translation>open</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2252" />
        <location filename="../qml/SettingsDialog.qml" line="3911" />
        <source>Kein FTDI-Adapter gefunden.</source>
        <translation>No FTDI adapter found.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2253" />
        <location filename="../qml/SettingsDialog.qml" line="3912" />
        <source>FTDI: %1</source>
        <translation>FTDI: %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2282" />
        <source>Steuerung und Ton ohne virtuelle Soundkarte, nur für Programme auf diesem PC. WSJT-X-Einstellung: TCI Client RX1, 127.0.0.1:%1, PTT CAT, Mode Data/Pkt, Split None, Use TCI Audio.</source>
        <translation>Control and audio without a virtual sound card, only for programs on this PC. WSJT-X setting: TCI Client RX1, 127.0.0.1:%1, PTT CAT, Mode Data/Pkt, Split None, Use TCI Audio.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1223" />
        <location filename="../qml/SettingsDialog.qml" line="2285" />
        <source>TCI-Server</source>
        <translation>TCI server</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="669" />
        <source>Radio</source>
        <translation>Radio</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1222" />
        <source>Empfangston und Abstimmung ohne virtuelles Kabel, nur für Programme auf diesem PC. Das Programm darf Frequenz, Betriebsart, Filter, NR und Squelch dieses Empfängers ändern. Senden ist gesperrt.</source>
        <translation>Receive audio and tuning without a virtual cable, only for programs on this PC. The program may change frequency, mode, filter, NR and squelch of this receiver. Transmitting is blocked.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1245" />
        <location filename="../qml/SettingsDialog.qml" line="2295" />
        <source>Port</source>
        <translation>Port</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1325" />
        <source>AF-Set %1 (Lautsprecher)</source>
        <translation>AF set %1 (speaker)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2023" />
        <source>Stellt StyXmtr auf die geringste Rechenlast: Abtastrate 0,768 MS/s, Resolution coarse, alle Memory-Receiver aus, QTOC-Decode aus, Transcription, CW Decoder, HamDRM, ALT-Modem und Mic NR aus, Sendepuffer 500 ms (mehr Verzögerung beim Senden). Verbindet kurz neu. Zurück: die Werte von Hand wieder einstellen. RADE braucht zusätzlich Rechenleistung.</source>
        <translation>Sets StyXmtr to the lowest computing load: sample rate 0.768 MS/s, Resolution coarse, all memory receivers off, QTOC-Decode off, Transcription, CW Decoder, HamDRM, ALT-Modem and Mic NR off, TX buffer 500 ms (more delay when transmitting). Reconnects briefly. To go back, set the values again by hand. RADE needs extra computing power.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1532" />
        <source>Takt-Korrektur des Airspy (−100 bis +100 ppm), wirkt auf den Empfang. Der Airspy ist ab Werk abgeglichen, meist passt 0. Die Korrektur kommt zum Werkswert dazu. StyXmtr schreibt sie bei jedem Verbinden und ändert im Gerät nichts dauerhaft. Verbindet kurz neu.</source>
        <translation>Clock correction of the Airspy (−100 to +100 ppm), applies to reception. The Airspy is calibrated at the factory, 0 usually fits. The correction is added to the factory value. StyXmtr writes it on every connection and changes nothing in the device permanently. Reconnects briefly.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="538" />
        <source>Empfangsfrequenz veröffentlichen?</source>
        <translation>Publish the receive frequency?</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="550" />
        <source>StyXmtr veröffentlicht dann Ihr Rufzeichen %1, Ihre Empfangsfrequenz und den Modus im Internet. Jeder kann sehen, wann Sie auf QO-100 hören. Der Eintrag verschwindet, wenn Sie die Funktion ausschalten, das Radio trennen oder StyXmtr beenden, ohne Internetverbindung spätestens nach 60 Minuten.</source>
        <translation>StyXmtr will then publish your callsign %1, your receive frequency and the mode on the internet. Everyone can see when you are listening on QO-100. The entry disappears when you switch the function off, disconnect the radio or quit StyXmtr, and without an internet connection after 60 minutes at the latest.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="558" />
        <source>Einschalten</source>
        <translation>Switch on</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1149" />
        <source>Stellt die Betriebsart nach dem Bandplan ein, wenn der VFO in einen anderen Abschnitt kommt: auf QO-100, 2 m, 70 cm, 23 cm und 13 cm. Wo der Plan mehrere Betriebsarten erlaubt, bleibt Ihre Wahl. Von Hand gewählt, gilt eine Betriebsart bis zum nächsten Abschnitt.</source>
        <translation>Sets the mode according to the band plan when the VFO reaches another segment: on QO-100, 2 m, 70 cm, 23 cm and 13 cm. Where the plan allows several modes, your choice stays. A mode chosen by hand applies until the next segment.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1607" />
        <source>Der Airspy HF+ arbeitet hier mit 0,768 MS/s, der Wasserfall zeigt davon ca. 80 %.</source>
        <translation>The Airspy HF+ runs at 0.768 MS/s here, the waterfall shows about 80 % of it.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1981" />
        <source>S-Meter-Korrektur für alles ohne Bake. Nach IARU Region 1 ist S9 bis 30 MHz −73 dBm, ab 144 MHz −93 dBm. Der Bezug stammt vom Pluto, beim Airspy ist die Anzeige deshalb nur ein Anhalt. Mit einem bekannten Signal einstellen. Zeigt es zu wenig: erhöhen, zu viel: senken. −30 bis +30 dB, gilt sofort.</source>
        <translation>S-meter correction for everything without a beacon. According to IARU Region 1, S9 is −73 dBm up to 30 MHz and −93 dBm from 144 MHz. The reference comes from the Pluto, so with the Airspy the reading is only a rough guide. Set it with a known signal. Reads too low: raise it, too high: lower it. −30 to +30 dB, takes effect at once.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2012" />
        <source>Radio-Übergreifend</source>
        <translation>For all radios</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2169" />
        <source>Fußschalter (FTDI-Adapter) wie PTT. Anschluss: RTS–CTS (Pin 7/8) oder DTR–DSR (Pin 4/6), TTL: CTS auf Masse. RTS/DTR sind Ausgänge, beide auf „an“. Halten = sendet solange gedrückt, Rastend = Umschalten pro Tritt. Ende spätestens mit PTT-Timer (Radio). Beim Start erst nach Loslassen. Auch bei RemoteRig.</source>
        <translation>Foot switch (FTDI adapter) like PTT. Wiring: RTS–CTS (pin 7/8) or DTR–DSR (pin 4/6), TTL: CTS to ground. RTS/DTR are outputs, both set “on”. Hold = transmits while pressed, Latch = toggles with each press. Ends at the latest with the PTT timer (Radio). At start only after one release. Also with RemoteRig.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2315" />
        <source>Pegel des Tons über TCI: RX zum Programm, TX vom Programm (−30 bis +12 dB, Standard 0 dB). Über Vollausschlag wird begrenzt. TX über 0 dB verzerrt schnell und macht das Signal breit: nur anheben, wenn das Programm zu leise liefert.</source>
        <translation>Level of the audio over TCI: RX to the program, TX from the program (−30 to +12 dB, default 0 dB). Anything above full scale is limited. TX above 0 dB soon distorts and makes the signal wide: raise it only if the program delivers too little.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2316" />
        <source>RX-Pegel</source>
        <translation>RX level</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2317" />
        <source>TX-Pegel</source>
        <translation>TX level</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2363" />
        <source>Nicht gekoppelt</source>
        <translation>Not paired</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2364" />
        <source>Gekoppelt, ausgeschaltet</source>
        <translation>Paired, switched off</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2365" />
        <source>Verbindet …</source>
        <translation>Connecting …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2366" />
        <source>Verbunden, das Gerät ist öffentlich sichtbar</source>
        <translation>Connected, the device is publicly visible</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2368" />
        <source>Offline: simulierter Transponder</source>
        <translation>Offline: simulated transponder</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2369" />
        <source>Offline: I/Q-Wiedergabe</source>
        <translation>Offline: I/Q playback</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2370" />
        <source>Offline: außerhalb der gezeigten Bänder oder WFM</source>
        <translation>Offline: outside the bands shown, or WFM</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2371" />
        <source>Wartet: ein anderes StyXmtr meldet dieses Gerät gerade</source>
        <translation>Waiting: another StyXmtr is reporting this device right now</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2372" />
        <source>Fehler: RigMirror nimmt die Meldung nicht an</source>
        <translation>Error: RigMirror does not accept the message</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2373" />
        <source>Angehalten: Schlüssel ungültig oder gesperrt, bitte neu koppeln</source>
        <translation>Stopped: key invalid or revoked, please pair again</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2374" />
        <source>Angehalten: das Gerät ist im RigMirror-Konto gelöscht, bitte neu koppeln</source>
        <translation>Stopped: the device was deleted in the RigMirror account, please pair again</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2375" />
        <location filename="../qml/SettingsDialog.qml" line="4358" />
        <source>Pause: zu viele Meldungen</source>
        <translation>Pause: too many messages</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2376" />
        <source>Fehler: rigmirror.de ist nicht erreichbar, neuer Versuch folgt</source>
        <translation>Error: rigmirror.de cannot be reached, trying again</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2377" />
        <source>Fehler: rigmirror.de antwortet nicht wie erwartet, neuer Versuch folgt</source>
        <translation>Error: rigmirror.de does not answer as expected, trying again</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2384" />
        <source>Zeigt Ihr Funkgerät live und für alle sichtbar auf rigmirror.de. Öffentlich werden das Rufzeichen Ihres RigMirror-Kontos, Frequenz, Band, Betriebsart, Senden oder Empfang, VFO, Split, RIT, XIT, Filter, AGC, NR, Notch, S-Meter, S/N und Bake. Daran sieht jeder auch, wann Sie an der Station sind. RigMirror kann nichts bedienen. Gezeigt werden nur QO-100, 2 m, 70 cm, 23 cm und 13 cm, WFM nie.</source>
        <translation>Shows your rig live on rigmirror.de, visible to everyone. Public are the callsign of your RigMirror account, frequency, band, mode, transmit or receive, VFO, split, RIT, XIT, filter, AGC, NR, notch, S-meter, S/N and beacon. Everyone can also tell from this when you are at the station. RigMirror cannot operate anything. Only QO-100, 2 m, 70 cm, 23 cm and 13 cm are shown, WFM never.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2387" />
        <source>Getrennt, aber rigmirror.de hat das nicht bestätigt. Sperren Sie den Schlüssel bitte in Ihrem RigMirror-Konto.</source>
        <translation>Unpaired, but rigmirror.de did not confirm it. Please revoke the key in your RigMirror account.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2389" />
        <source>Der Code hat sechs Zeichen, Buchstaben und Ziffern ohne I, O, 0 und 1.</source>
        <translation>The code has six characters, letters and digits without I, O, 0 and 1.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2390" />
        <source>Der Code ist falsch oder abgelaufen.</source>
        <translation>The code is wrong or has expired.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2391" />
        <source>Zu viele Versuche. Bitte warten Sie eine Minute.</source>
        <translation>Too many attempts. Please wait a minute.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2392" />
        <source>rigmirror.de ist nicht erreichbar.</source>
        <translation>rigmirror.de cannot be reached.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2393" />
        <source>rigmirror.de antwortet nicht wie erwartet.</source>
        <translation>rigmirror.de does not answer as expected.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2394" />
        <source>Der Schlüssel ließ sich nicht speichern.</source>
        <translation>The key could not be saved.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2417" />
        <source>Name im Konto</source>
        <translation>Name in the account</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2429" />
        <source>Code</source>
        <translation>Code</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2444" />
        <source>Koppeln</source>
        <translation>Pair</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2450" />
        <source>Konto</source>
        <translation>Account</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2462" />
        <source>Trennen</source>
        <translation>Disconnect</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2477" />
        <source>Nur mit Haken öffentlich. Die Leistung ist die am Pluto eingestellte, nicht die hinter der Endstufe. Ohne den zweiten VFO fehlt bei Split auch die Sendefrequenz. Den Code erhalten Sie auf rigmirror.de, wenn Sie dort das Gerät StyXmtr anlegen. Er gilt zehn Minuten.</source>
        <translation>Public only when ticked. The power is the one set at the Pluto, not the one behind the amplifier. Without the second VFO the transmit frequency is missing as well during split. You get the code on rigmirror.de when you add the device StyXmtr there. It is valid for ten minutes.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2481" />
        <source>RigMirror: Leistung zeigen</source>
        <translation>RigMirror: show power</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2487" />
        <source>RigMirror: Temperaturen zeigen</source>
        <translation>RigMirror: show temperatures</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2493" />
        <source>RigMirror: zweiten VFO zeigen</source>
        <translation>RigMirror: show second VFO</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2603" />
        <source>Belegung auf Vorlage zurücksetzen</source>
        <translation>Reset the assignment to the template</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2623" />
        <location filename="../qml/SettingsDialog.qml" line="2892" />
        <source>Belegung als Vorlage speichern (%1)</source>
        <translation>Save the assignment as a template (%1)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2645" />
        <source>1. Funktion wählen. 2. „Lernen“. 3. Taste drücken oder Regler nach rechts drehen (ohne Wirkung auf StyXmtr).</source>
        <translation>1. Choose a function. 2. “Learn”. 3. Press a key or turn a knob to the right (no effect on StyXmtr).</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2825" />
        <source>Options+ läuft im Hintergrund weiter und blockiert die Konsole für StyXmtr. Entweder Options+ anhalten (StyXmtr übernimmt) oder den Haken oben abnehmen. Nach einem Neustart startet Options+ wieder.</source>
        <translation>Options+ keeps running in the background and blocks the console for StyXmtr. Either stop Options+ (StyXmtr takes over) or untick the box above. After a restart Options+ starts again.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2829" />
        <source>Options+ anhalten</source>
        <translation>Stop Options+</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2860" />
        <source>Vorlage laden (ersetzt alles)</source>
        <translation>Load template (replaces everything)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2921" />
        <source>Letzte Seite ist leer, jede Belegung erzeugt eine neue.</source>
        <translation>The last page is empty, every assignment there creates a new one.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2991" />
        <source>Nächste Seite</source>
        <translation>Next page</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3211" />
        <source>Schritt</source>
        <translation>Step</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3224" />
        <source>Zuweisen</source>
        <translation>Assign</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3249" />
        <source>Auswählen (Klick im Bild oder am Gerät), Funktion wählen, „Zuweisen“. Oder „Lernen“, dann an der Konsole betätigen.</source>
        <translation>Select (click in the picture or on the device), choose a function, “Assign”. Or “Learn”, then operate the console.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3277" />
        <source>Registriert für %1%2.</source>
        <translation>Registered to %1%2.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3278" />
        <source>Beta, frei bis %1.</source>
        <translation>Beta, free until %1.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3279" />
        <source>Ohne Registrierung noch %1 Tage, bis %2.</source>
        <translation>%1 days left without registration, until %2.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3280" />
        <source>Diese Beta ist abgelaufen.</source>
        <translation>This beta has expired.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3281" />
        <source>Nicht registriert.</source>
        <translation>Not registered.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3303" />
        <source>Schlüssel angenommen. Registriert für %1%2.</source>
        <translation>Key accepted. Registered to %1%2.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3330" />
        <source>Unterstützung</source>
        <translation>Support</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3340" />
        <source>Gefällt Dir StyXmtr? Ein virtueller Kaffee unterstützt Weiterentwicklung, neue Funktionen und Prototypen.</source>
        <translation>Do you like StyXmtr? A virtual coffee supports further development, new features and prototypes.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3346" />
        <source>Kaffee spendieren (Ko-fi)</source>
        <translation>Buy a coffee (Ko-fi)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3351" />
        <source>Über PayPal unterstützen</source>
        <translation>Support via PayPal</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3405" />
        <source>ADALM-Pluto-Transceiver für QO-100 und 2 m bis 13 cm.</source>
        <translation>ADALM-Pluto transceiver for QO-100 and 2 m to 13 cm.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3423" />
        <source>GitHub nicht erreichbar, Internetverbindung prüfen.</source>
        <translation>GitHub not reachable, check the internet connection.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3424" />
        <source>GitHub hat nicht geantwortet: %1</source>
        <translation>GitHub did not answer: %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3425" />
        <source>Antwort von GitHub nicht lesbar.</source>
        <translation>GitHub's reply could not be read.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3426" />
        <source>Für Version %1 gibt es auf GitHub keine Datei für dieses System.</source>
        <translation>GitHub has no file for this system for version %1.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3427" />
        <source>Die Datei ließ sich nicht speichern: %1</source>
        <translation>The file could not be saved: %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3428" />
        <source>Download unvollständig oder fehlerhaft, bitte wiederholen.</source>
        <translation>Download incomplete or damaged, please try again.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3429" />
        <source>Der Installer ließ sich nicht starten: %1</source>
        <translation>The installer could not be started: %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3430" />
        <source>Das Archiv ließ sich nicht entpacken: %1</source>
        <translation>The archive could not be unpacked: %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3436" />
        <source>StyXmtr sieht auf GitHub nach …</source>
        <translation>StyXmtr is checking GitHub …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3438" />
        <source>Neue Version %1 (installiert: %2).</source>
        <translation>New version %1 (installed: %2).</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3440" />
        <source>Sie haben die neueste Version.</source>
        <translation>You have the latest version.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3441" />
        <source>Noch nicht nachgesehen.</source>
        <translation>Not checked yet.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3447" />
        <source>„Installieren“: entpackt, beendet StyXmtr, installiert die neue Fassung und startet sie. Bei fehlenden Systempaketen fragt ein Terminal nach dem sudo-Passwort. Einstellungen bleiben.</source>
        <translation>“Install”: unpacks, quits StyXmtr, installs the new version and starts it. If system packages are missing, a terminal asks for the sudo password. Settings are kept.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3449" />
        <source>„Installieren“: Installer starten, StyXmtr beenden (Einstellungen bleiben).</source>
        <translation>“Install”: starts the installer, quits StyXmtr (settings are kept).</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3451" />
        <source>ZIP entpacken, StyXmtr.app in „Programme“ ziehen, alte Fassung ersetzen.</source>
        <translation>Unpack the ZIP, drag StyXmtr.app into “Applications”, replace the old version.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3452" />
        <source>Installation: Archiv entpacken, bash StyXmtr/install.sh ausführen.</source>
        <translation>Installation: unpack the archive, run bash StyXmtr/install.sh.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3455" />
        <source>Neue Version</source>
        <translation>New version</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3477" />
        <source>Jetzt nachsehen</source>
        <translation>Check now</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3486" />
        <source>Herunterladen (%1 MB)</source>
        <translation>Download (%1 MB)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3487" />
        <source>Herunterladen</source>
        <translation>Download</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3493" />
        <source>Installieren</source>
        <translation>Install</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3499" />
        <source>Im Ordner zeigen</source>
        <translation>Show in folder</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3505" />
        <source>Auf GitHub ansehen</source>
        <translation>View on GitHub</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3524" />
        <source>%1 von %2 MB</source>
        <translation>%1 of %2 MB</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3539" />
        <source>Gespeichert unter %1</source>
        <translation>Saved to %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3543" />
        <source>Beim Start nach einer neuen Version sehen</source>
        <translation>Check for a new version at startup</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3561" />
        <source>Gemeinsame Konfiguration mit LogRunner (nur lesen), eigene Einstellungen getrennt.</source>
        <translation>Configuration shared with LogRunner (read only), own settings kept separately.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3603" />
        <source>Lizenz</source>
        <translation>License</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3610" />
        <source>StyXmtr: GNU GPL v3+, © 2026 DL1EGL, ohne Gewährleistung. Quelltext: %1.</source>
        <translation>StyXmtr: GNU GPL v3+, © 2026 DL1EGL, without any warranty. Source code: %1.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3624" />
        <source>Bibliotheken: Qt 6, Qt WebEngine (LGPL), miniaudio, pocketfft, RtMidi, RADE (FreeDV). Lizenztexte unter „licenses“.</source>
        <translation>Libraries: Qt 6, Qt WebEngine (LGPL), miniaudio, pocketfft, RtMidi, RADE (FreeDV). Licence texts under “licenses”.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3642" />
        <source>Fehlermeldungen</source>
        <translation>Reporting problems</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3648" />
        <source>Fehler? Der „Fehlerbericht“ liefert alles zur Fehlersuche.</source>
        <translation>Something wrong? The “Problem report” gathers everything for troubleshooting.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3652" />
        <source>Zum Fehlerbericht</source>
        <translation>Open problem report</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3694" />
        <source>Probleme mit StyXmtr? Dieser Bericht (System, Verbindung, Ton, Einstellungen, Protokollende; ohne Schlüssel und Kennwörter) hilft bei der Fehlersuche. In die E-Mail einfügen und kurz schildern, was passiert ist.</source>
        <translation>Problems with StyXmtr? This report (system, connection, audio, settings, end of the log; without keys and passwords) helps with troubleshooting. Paste it into the e-mail and briefly describe what happened.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3711" />
        <source>Wird zusammengestellt …</source>
        <translation>Collecting …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3722" />
        <source>In die Zwischenablage kopieren</source>
        <translation>Copy to clipboard</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3735" />
        <source>Als Datei speichern</source>
        <translation>Save as file</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3739" />
        <source>Gespeichert: %1</source>
        <translation>Saved: %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3740" />
        <source>Nicht gespeichert: %1</source>
        <translation>Not saved: %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3746" />
        <source>Neu erstellen</source>
        <translation>Create again</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3765" />
        <source>Startet StyXmtr gar nicht: „StyXmtr Fehlerbericht“ (Startmenü, Windows) oder „styxmtr --diagnose“ erstellt denselben Bericht als Datei und öffnet ihn im Editor.</source>
        <translation>StyXmtr does not start at all: “StyXmtr Problem report” (Start menu, Windows) or “styxmtr --diagnose” writes the same report to a file and opens it in the editor.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3792" />
        <source>Quelle</source>
        <translation>Source</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3795" />
        <source>Handtaste/Paddles am FTDI-Adapter. Handtaste: RTS–CTS (Pin 7/8). Paddles: gemeinsam RTS (7), Punkt CTS (8), Strich DSR (6); TTL-Kabel: gemeinsam an GND. Betrieb, WPM, Gewicht, Vertauschen und Iambic wie beim ESP32-Keyer. Kein Mithörton (Übungsoszillator), Fußschalter: eigener Adapter. Windows: Latenz auf 1 ms (Geräte-Manager), sonst Flankenzittern bis 16 ms.</source>
        <translation>Straight key/paddles on the FTDI adapter. Straight key: RTS–CTS (pin 7/8). Paddles: common RTS (7), dot CTS (8), dash DSR (6); TTL cable: common to GND. Keyer mode, WPM, weight, swap and Iambic as with the ESP32 keyer. No sidetone (use a practice oscillator), foot switch: separate adapter. Windows: latency 1 ms (Device Manager), otherwise edges jitter by up to 16 ms.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3796" />
        <source>ESP32-S3-Keyer für CW/CW-R: Taste, Paddles, Iambic, Bug und Mithörton laufen im ESP32. Sendet ab dem ersten Zeichen, 0,8 s nach dem letzten Empfang. Verzögerung ca. 130 ms. Nur CW/CW-R, nicht QO-100. Auch über RemoteRig.</source>
        <translation>ESP32-S3 keyer for CW/CW-R: key, paddles, Iambic, bug and sidetone run in the ESP32. Transmits from the first character, receives 0.8 s after the last. Delay about 130 ms. Only CW/CW-R, not QO-100. Also via RemoteRig.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3798" />
        <source>Nach 10 s Dauerdruck gibt StyXmtr die Taste frei.</source>
        <translation>After 10 s of continuous pressing StyXmtr releases the key.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3799" />
        <source>Taste wird losgelassen: nach 10 s Dauerdruck oder wenn der Keyer 0,5 s nichts meldet.</source>
        <translation>The key is released after 10 s of continuous pressing or when the keyer reports nothing for 0.5 s.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3803" />
        <source>ESP32-Keyer</source>
        <translation>ESP32 keyer</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3803" />
        <source>FTDI-Adapter</source>
        <translation>FTDI adapter</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3995" />
        <source>Im Netz</source>
        <translation>Over the network</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4000" />
        <source>Nur für RemoteRig. Der Dienst tastet die Flanken um den Puffer verzögert nach; ist der Puffer größer als das Leitungszittern, bleiben die Zeichen unverzerrt. Richtwerte: Internet 150 ms, eigenes Netz 50 ms.</source>
        <translation>Only for RemoteRig. The service keys the edges delayed by the buffer; if the buffer is larger than the line jitter, the characters stay undistorted. Guide values: internet 150 ms, own network 50 ms.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4003" />
        <source>Netzpuffer</source>
        <translation>Network buffer</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4039" />
        <source>Bereich User-Btn</source>
        <translation>User-Btn area</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4043" />
        <source>Wie viele Spalten User-Btn nebeneinander zeigt, gleich breit. Jedes Layout für sich.</source>
        <translation>How many columns User-Btn shows side by side, all of equal width. Each layout on its own.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4044" />
        <source>Anzahl der Spalten</source>
        <translation>Number of columns</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4061" />
        <source>Aus: Die Spalten teilen sich die Breite gleichmäßig. Ein: Jede Spalte ist so breit wie die Bedienspalte, mit einem Memory-Receiver so breit wie die linke Spalte; der Platz rechts davon bleibt frei. Jedes Layout für sich.</source>
        <translation>Off: the columns share the width equally. On: each column is as wide as the control column, with a memory receiver as wide as the left column; the space to the right stays free. Each layout on its own.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4062" />
        <source>Breite</source>
        <translation>Width</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4066" />
        <source>Bedienelemente behalten ihre Standardbreite</source>
        <translation>Controls keep their standard width</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4086" />
        <source>Standard-Layout, nicht änderbar. Zum Ändern unter Darstellung ein Layout unter neuem Namen speichern.</source>
        <translation>Standard layout, cannot be changed. To change it, save a layout under a new name under Appearance.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4087" />
        <source>User-Btn (Panel-Reihe 2) klappt die Spalten auf. Je Spalte bis zu drei Gruppen der linken oder rechten Spalte oder einzelne Memory-Receiver untereinander, „–“ lässt einen Platz frei. In einer Spalte steht jede Gruppe nur einmal, eine schon vergebene tauscht den Platz; in mehreren Spalten darf dieselbe Gruppe stehen. Jedes Layout für sich.</source>
        <translation>User-Btn (panel row 2) opens the columns. Each column holds up to three groups of the left or right column or single memory receivers, one below the other; “–” leaves a place empty. In one column each group stands only once, one already placed swaps places; the same group may stand in several columns. Each layout on its own.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4090" />
        <source>Spalte %1</source>
        <translation>Column %1</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4130" />
        <source>Tasten der Gruppe GPO</source>
        <translation>Buttons of the group GPO</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4135" />
        <source>Eigene Bezeichnung der Tasten, leer = GPO 1 bis GPO 8. Gilt für alle Layouts. Welches Relais eine Taste schaltet, steht unter IO-Steuerung.</source>
        <translation>Your own names for the buttons, empty = GPO 1 to GPO 8. Applies to all layouts. Which relay a button switches is set under IO control.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4193" />
        <source>Die angehakten Frequenzen stehen als grüne Marke über dem Wasserfall. Ein Klick auf die Marke stimmt dorthin ab und stellt Mode, Filter und NR ein. Bei „–“ bleibt die Einstellung, wie sie ist. In USB-D, LSB-D, CW-D, CW-R-D und RADE regelt StyXmtr Filter und NR selbst. Gilt für alle Layouts.</source>
        <translation>The ticked frequencies appear as a green flag above the waterfall. A click on the flag tunes there and sets mode, filter and NR. With “–” the setting stays as it is. In USB-D, LSB-D, CW-D, CW-R-D and RADE, StyXmtr controls filter and NR itself. Applies to all layouts.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4199" />
        <source>Anzeige</source>
        <translation>Display</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4200" />
        <source>Frequenz (kHz)</source>
        <translation>Frequency (kHz)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4201" />
        <source>Mode</source>
        <translation>Mode</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4202" />
        <source>Filter</source>
        <translation>Filter</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4203" />
        <source>NR</source>
        <translation>NR</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4204" />
        <source>Marke</source>
        <translation>Flag</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4205" />
        <source>Beschreibung</source>
        <translation>Description</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4310" />
        <source>Hinzufügen</source>
        <translation>Add</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4312" />
        <source>Neue Zeile mit der Frequenz des VFO</source>
        <translation>New row with the VFO frequency</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4325" />
        <source>Standardwerte</source>
        <translation>Defaults</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4327" />
        <source>Die fünf vorgegebenen Zeilen wie ab Werk, eigene Zeilen bleiben</source>
        <translation>The five preset rows as delivered, your own rows stay</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4347" />
        <source>Ausgeschaltet</source>
        <translation>Switched off</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4348" />
        <source>Meldung folgt in Kürze …</source>
        <translation>Report follows shortly …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4349" />
        <source>Gemeldet um %1 UTC</source>
        <translation>Reported at %1 UTC</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4350" />
        <source>Keine Meldung: kein Radio verbunden</source>
        <translation>No report: no radio connected</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4351" />
        <source>Keine Meldung: nachgebauter Transponder</source>
        <translation>No report: simulated transponder</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4352" />
        <source>Keine Meldung: Web-SDR, nicht Ihr eigener Empfänger</source>
        <translation>No report: Web-SDR, not your own receiver</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4353" />
        <source>Keine Meldung: I/Q-Wiedergabe</source>
        <translation>No report: I/Q playback</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4354" />
        <source>Keine Meldung: außerhalb des QO-100-Schmalbandtransponders</source>
        <translation>No report: outside the QO-100 narrowband transponder</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4355" />
        <source>Keine Meldung: Rufzeichen fehlt oder ist ungültig</source>
        <translation>No report: callsign missing or invalid</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4356" />
        <source>Der Server nimmt dieses Rufzeichen nicht an</source>
        <translation>The server does not accept this callsign</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4357" />
        <source>Der Server nimmt die Meldung nicht an</source>
        <translation>The server does not accept the report</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4359" />
        <source>Keine Verbindung zum Server, neuer Versuch folgt</source>
        <translation>No connection to the server, trying again soon</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4360" />
        <source>Der Server antwortet nicht wie erwartet, neuer Versuch folgt</source>
        <translation>The server does not answer as expected, trying again soon</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4372" />
        <source>Zeigt anderen Stationen, auf welcher QO-100-Frequenz Sie hören. Rufzeichen, Empfangsfrequenz und Modus stehen dann für alle sichtbar im Internet, unter logrunner.dl1egl.de/StyXmtr-Reporter. StyXmtr meldet alle 5 Minuten und nach einem Frequenzwechsel, höchstens einmal je Minute. Beim Ausschalten verschwindet der Eintrag sofort.</source>
        <translation>Shows other stations which QO-100 frequency you are listening on. Your callsign, receive frequency and mode are then visible to everyone on the internet, at logrunner.dl1egl.de/StyXmtr-Reporter. StyXmtr reports every 5 minutes and after a change of frequency, at most once a minute. When you switch it off, the entry disappears at once.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4374" />
        <source>Tragen Sie zuerst auf der Seite „Radio“ Ihr Rufzeichen ein.</source>
        <translation>First enter your callsign on the “Radio” page.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4378" />
        <source>Empfangsfrequenz melden</source>
        <translation>Report receive frequency</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4402" />
        <source>Die Liste zeigt, wer gerade wo hört. Ein Doppelklick auf eine Zeile stimmt dorthin ab. Mitlesen können Sie auch, ohne selbst zu melden. Die Einstellungen schließen sich dabei.</source>
        <translation>The list shows who is listening where. A double-click on a row tunes there. You can also read along without reporting yourself. The settings close when it opens.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4405" />
        <source>Liste anzeigen</source>
        <translation>Show the list</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4413" />
        <source>Zeigt die Rufzeichen über dem Wasserfall, auf der Frequenz, auf der die Station hört. Ein Klick stellt Frequenz und Modus ein. Hören mehrere dort, steht die Anzahl dahinter, und der Hinweis unter der Maus nennt alle. Ihre anderen Marken haben Vorrang. Die Zeitspanne gilt auch für die Liste.</source>
        <translation>Shows the callsigns above the waterfall, on the frequency the station is listening on. A click takes frequency and mode. If several listen there, the number stands behind the callsign and the tooltip names them all. Your other labels come first. The time span also applies to the list.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4416" />
        <source>StyXmtr-Reporter-Label anzeigen</source>
        <translation>Show StyXmtr-Reporter labels</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4420" />
        <source>Meldungen der letzten</source>
        <translation>Reports of the last</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="4425" />
        <source>%1 min</source>
        <translation>%1 min</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2035" />
        <source>Rufzeichen (3–10 Zeichen: A–Z, 0–9, / und -). Wird im QTOC-Messsignal mitgesendet, damit StyXmtr das eigene Echo erkennt. Leer = registriertes Rufzeichen.</source>
        <translation>Callsign (3–10 characters: A–Z, 0–9, / and -). Sent along in the QTOC measuring signal so StyXmtr recognises its own echo. Empty = registered callsign.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1637" />
        <source>Pluto-Ausgangsleistung bei 100 % Leistung/Tune-PWR, −35 bis 0 dBm. Leer = 0 dBm. Änderung verbindet kurz neu.</source>
        <translation>Pluto output power at 100 % Power/TX tune power, −35 to 0 dBm. Empty = 0 dBm. Changing it reconnects briefly.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1839" />
        <source>Konverter-LO: leer = kein Konverter. QO-100-LNB: Oszillator wie aufgedruckt (meist 9750, auch 10000 oder 10600 MHz). Leer = %1 MHz (Konfiguration). Bakensuche nur ±600 kHz, anderer LO-Typ hier eintragen. QO-100-TX: Oszillator eines Aufwärtsmischers für 2 m oder 70 cm (z. B. 1968 MHz), leer = Pluto sendet auf 2400 MHz. Verbindet kurz neu.</source>
        <translation>Converter LO: empty = no converter. QO-100 LNB: oscillator as printed on it (usually 9750, also 10000 or 10600 MHz). Empty = %1 MHz (configuration). Beacon search only ±600 kHz, enter a different LO type here. QO-100 TX: oscillator of an up-converter for 2 m or 70 cm (e.g. 1968 MHz), empty = the Pluto transmits on 2400 MHz. Reconnects briefly.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1913" />
        <source>Ausgleich fester Frequenzfehler (−100000 bis +100000 Hz). RX-Offset: Bake 500 Hz zu tief = +500. TX-Offset: Signal 300 Hz zu hoch = −300. TX sofort wirksam, RX verbindet kurz neu.</source>
        <translation>Compensates fixed frequency errors (−100000 to +100000 Hz). RX offset: beacon 500 Hz too low = +500. TX offset: signal 300 Hz too high = −300. TX applies at once, RX reconnects briefly.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1964" />
        <source>Ab Werk an: gleicht die LNB-Drift per Bakenmessung aus (Empfang und Wasserfall). Mit GPS-Referenz nicht nötig. Ohne Haken keine Frequenzverschiebung durch Fehlrastung. Baken-Sync. zeigt den Versatz weiter, S9-Bezug und MM-Bake bleiben. Gilt sofort.</source>
        <translation>On by default: compensates the LNB drift by measuring the beacon (receive and waterfall). Not needed with a GPS reference. Unticked, a false lock cannot shift the frequency. Beacon sync still shows the offset, S9 reference and MM beacon remain. Applies at once.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2083" />
        <source>N-FM-Hub: ±2,5 kHz (12,5-kHz-Raster, Bandplan) oder ±5 kHz (16K0F3E). Gilt sofort.</source>
        <translation>N-FM deviation: ±2.5 kHz (12.5 kHz raster, band plan) or ±5 kHz (16K0F3E). Applies at once.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1984" />
        <source>S-Meter-Korrektur für 2 m bis 13 cm (keine Bake, S9 = −93 dBm nach IARU Region 1). Der Pegel wird aus HF-Verstärkung und einem Pluto-Nennwert geschätzt (nicht nachgemessen). Zeigt es bei bekanntem Signal zu wenig: erhöhen, zu viel: senken. −30 bis +30 dB, gilt sofort.</source>
        <translation>S-meter correction for 2 m to 13 cm (no beacon, S9 = −93 dBm per IARU Region 1). The level is estimated from the RF gain and a nominal Pluto value (not measured). Shows too little for a known signal: raise, too much: lower. −30 to +30 dB, applies at once.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1979" />
        <source>S-Meter-Korrektur für den Web-SDR. KiwiSDR und UberSDR melden ihren Pegel in dBm, StyXmtr rechnet ihn nach IARU Region 1 in S-Stufen um. OpenWebRX ist nicht geeicht, dort ist die Anzeige nur ein Anhalt. Zeigt es bei bekanntem Signal zu wenig: erhöhen, zu viel: senken. −30 bis +30 dB, gilt sofort.</source>
        <translation>S-meter correction for the Web-SDR. KiwiSDR and UberSDR report their level in dBm, StyXmtr converts it to S units per IARU Region 1. OpenWebRX is not calibrated, the display is only a rough guide there. If it shows too little with a known signal: raise it, too much: lower it. −30 to +30 dB, effective at once.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2101" />
        <source>RADE/RADE V2: FreeDV nur im DIGI-Bereich (10489,580–10489,650 MHz), sonst USB. Mit Haken im ganzen NB-Transponder (10489,500–10490,000 MHz), ohne Sprung auf die Anruffrequenz 10489,640 MHz. Ab Werk aus.</source>
        <translation>RADE/RADE V2: FreeDV only in the DIGI segment (10489.580–10489.650 MHz), otherwise USB. Ticked: across the whole NB transponder (10489.500–10490.000 MHz), without jumping to the calling frequency 10489.640 MHz. Off by default.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2138" />
        <source>Haken bei „Aktiv“: StyXmtr schaltet das Modul, auch mehrere zugleich. Jedes Relais folgt PTT, CONNECT oder einer Taste GPO 1 bis GPO 8, mit eigener Verzögerung. PTT: Zeit vom Anzug bis zur Leistung, mindestens 30 ms, Abfall nach dem Senden, nie unter HF. CONNECT: Zeit vom Verbinden mit dem Pluto bis zum Anzug, Abfall beim Trennen. GPO: Zeit vom Tastendruck bis zum Anzug, auch ohne Pluto; die Gruppe GPO legen Sie unter Darstellung oder User-Btn in eine Spalte. Fehlt ein Modul mit PTT-Relais, sendet StyXmtr nicht. „Prüfen“: 0,5 s Anzug ohne Senden, nur Relais, die gerade nicht in Betrieb sind. Im Netz (StyXmtr-Bridge) gilt eine eigene Liste mit den Modulen am Rechner des Dienstes, etwa am Raspberry Pi. Dort schalten sie PTT, CONNECT und GPO; die GPO-Tasten schalten dann nur Module am Rechner des Dienstes, und die fallen ab, wenn die Verbindung endet.</source>
        <translation>Tick “Active” and StyXmtr switches the module, several at once if you like. Each relay follows PTT, CONNECT or one of the buttons GPO 1 to GPO 8, with a delay of its own. PTT: time from closing to power, at least 30 ms, opens after transmitting, never under RF. CONNECT: time from connecting to the Pluto to closing, opens on disconnecting. GPO: time from the click to closing, also without a Pluto; you place the group GPO in a column under Appearance or User-Btn. If a module with PTT relays is missing, StyXmtr does not transmit. “Test”: closes for 0.5 s without transmitting, only relays not in use at the moment. Over the network (StyXmtr-Bridge) a list of its own applies, with the modules at the service's computer, such as a Raspberry Pi. There they switch PTT, CONNECT and GPO; the GPO buttons then only switch modules at the service's computer, and those drop when the connection ends.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2270" />
        <source>WSJT-X-Einstellung: Hamlib NET rigctl, 127.0.0.1:%1, PTT CAT, Mode Data/Pkt, Split None.</source>
        <translation>WSJT-X settings: Hamlib NET rigctl, 127.0.0.1:%1, PTT CAT, Mode Data/Pkt, Split None.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2324" />
        <source>LogRunner: TRX-Steuerung Pluto (PlutoTRX rechnet im Netz), Adresse und Schlüssel von hier, zuletzt tastende Station hat die PTT.</source>
        <translation>LogRunner: TRX control Pluto (“PlutoTRX runs” on the network), address and key from here, whoever keys last owns the PTT.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2367" />
        <source>Offline: kein Radio verbunden</source>
        <translation>Offline: no radio connected</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3848" />
        <source>Suche den Keyer …</source>
        <translation>Looking for the keyer …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3849" />
        <source>%1: Firmware %2, Taste %3</source>
        <translation>%1: firmware %2, key %3</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3852" />
        <source>Einstellung wird übertragen …</source>
        <translation>sending settings …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3861" />
        <source>Kein Keyer (USB 303A:1001) gefunden.</source>
        <translation>No keyer (USB 303A:1001) found.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3899" />
        <source>%1: Punkt (CTS) %2, Strich (DSR) %3, Taste %4</source>
        <translation>%1: dot (CTS) %2, dash (DSR) %3, key %4</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3917" />
        <source>Geben</source>
        <translation>Keying</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3922" />
        <source>Wert in StyXmtr und ESP32. Beim Verbinden gelten die von StyXmtr. Gewicht 50 = 1:1 (Punkt zu Pause). Tempo auch im Bereich Senden.</source>
        <translation>Value in StyXmtr and in the ESP32. On connecting, StyXmtr's values apply. Weight 50 = 1:1 (dot to space). Speed also in the Transmit section.</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3925" />
        <source>Betrieb</source>
        <translation>Keyer mode</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3930" />
        <source>Handtaste</source>
        <translation>Straight key</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3930" />
        <source>Bug</source>
        <translation>Bug</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3946" />
        <source>Gewicht</source>
        <translation>Weight</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3953" />
        <source>Paddles vertauschen</source>
        <translation>Swap paddles</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3962" />
        <source>Mithörton</source>
        <translation>Sidetone</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3968" />
        <source>Ton kommt verzögerungsfrei vom ESP32-Lautsprecher, auch wenn der Pluto nicht sendet (Üben).</source>
        <translation>The tone comes without delay from the ESP32 speaker, even when the Pluto is not transmitting (practice).</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3971" />
        <source>Mithörton im ESP32</source>
        <translation>Sidetone in the ESP32</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3978" />
        <source>Tonhöhe</source>
        <translation>Pitch</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3986" />
        <source>Lautstärke</source>
        <translation>Volume</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="385" />
        <location filename="../qml/SettingsDialog.qml" line="2600" />
        <location filename="../qml/SettingsDialog.qml" line="2858" />
        <location filename="../qml/SettingsDialog.qml" line="3295" />
        <source>Übernehmen</source>
        <translation>Apply</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1374" />
        <source>CW-Daten (CW-D, CW-R-D)</source>
        <translation>CW data (CW-D, CW-R-D)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1377" />
        <source>Ausgang zum CW-Programm</source>
        <translation>Output to the CW program</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="1386" />
        <source>Eingang vom CW-Programm</source>
        <translation>Input from the CW program</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2130" />
        <source>USB-Relais (CH340, TINY45)</source>
        <translation>USB relays (CH340, TINY45)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2786" />
        <source>Direktanbindung MX Creative Console (ohne Logi Options+)</source>
        <translation>Direct connection to the MX Creative Console (without Logi Options+)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="2805" />
        <source>○ Nicht gefunden. Einmal über Bluetooth-Einstellungen koppeln</source>
        <translation>○ Not found. Pair it once via the Bluetooth settings</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3248" />
        <source>Taste oder Knopf an der Konsole betätigen …</source>
        <translation>Press a key or turn a knob on the console …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3268" />
        <source>Bitte einmalig registrieren, um StyXmtr dauerhaft zu nutzen. Kostenlos, unverbindlich, nur damit wir wissen, wer StyXmtr nutzt. Danke!</source>
        <translation>Please register once to keep using StyXmtr. Free, without obligation, only so we know who uses StyXmtr. Thank you!</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3322" />
        <source>Registrieren (Website)</source>
        <translation>Register (website)</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3445" />
        <source>Archiv wird entpackt, StyXmtr beendet sich …</source>
        <translation>Unpacking the archive, StyXmtr will quit …</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3569" />
        <source>Datenordner</source>
        <translation>Data folder</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3013" />
        <source>Seite %1 von %2</source>
        <translation>Page %1 of %2</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3130" />
        <source>auf allen Seiten</source>
        <translation>on every page</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3555" />
        <source>Wo die Daten liegen</source>
        <translation>Where the data is</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3569" />
        <source>Konfiguration</source>
        <translation>Configuration</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3570" />
        <source>Multimedia-Bake</source>
        <translation>Multimedia beacon</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3570" />
        <source>Voice-Keyer</source>
        <translation>Voice-Keyer</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3571" />
        <source>Einstellungen von StyXmtr</source>
        <translation>StyXmtr settings</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3618" />
        <source>Mitgeliefert</source>
        <translation>Included</translation>
    </message>
    <message>
        <location filename="../qml/SettingsDialog.qml" line="3722" />
        <source>Kopiert</source>
        <translation>Copied</translation>
    </message>
</context>
<context>
    <name>SplitHandle</name>
    <message>
        <location filename="../qml/SplitHandle.qml" line="51" />
        <source>Spektrum | Wasserfall</source>
        <translation>Spectrum | waterfall</translation>
    </message>
</context>
<context>
    <name>TranscriptionPanel</name>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="33" />
        <source>Für die Transkription mit %1 fehlen noch %2 MB. StyXmtr lädt sie einmal von %3 in den Ordner %4. Danach läuft alles ohne Internet.</source>
        <translation>Transcription with %1 still needs %2 MB. StyXmtr downloads them once from %3 into the folder %4. After that everything runs without the internet.</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="36" />
        <source>Für die Übersetzung (%1) fehlen noch %2 MB. StyXmtr lädt sie einmal von %3 in den Ordner %4. Danach läuft alles ohne Internet.</source>
        <translation>The translation (%1) still needs %2 MB. StyXmtr downloads them once from %3 into the folder %4. After that everything runs without the internet.</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="58" />
        <source>Auf dem Raspberry Pi gibt es Transcription nicht. Für die Spracherkennung reicht dort die Rechenleistung nicht: Selbst das kleine Modell kommt kaum mit, und der Pi drosselt sich dabei vor Wärme.</source>
        <translation>Transcription is not available on the Raspberry Pi. It lacks the computing power for speech recognition: even the small model barely keeps up, and the Pi throttles itself from the heat.</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="78" />
        <source>Laden fehlgeschlagen: %1</source>
        <translation>Download failed: %1</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="82" />
        <source>Modell wird geladen …</source>
        <translation>Loading model …</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="86" />
        <source>läuft</source>
        <translation>running</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="88" />
        <source>%1 × Echtzeit</source>
        <translation>%1 × real time</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="90" />
        <source>Sprache: %1</source>
        <translation>Language: %1</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="92" />
        <source>Übersetzung: %1</source>
        <translation>Translation: %1</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="96" />
        <source>%1 s verloren, Model Small rechnet schneller</source>
        <translation>%1 s lost, model Small is faster</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="98" />
        <source>kommt nicht nach, Model Small rechnet schneller</source>
        <translation>cannot keep up, model Small is faster</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="118" />
        <source>Modell</source>
        <translation>Model</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="127" />
        <source>Sprache</source>
        <translation>Language</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="136" />
        <source>Übersetzen</source>
        <translation>Translate</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="175" />
        <source>Eigene Sendung mitschreiben (nur QO-100)</source>
        <translation>Transcribe your own transmission (QO-100 only)</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="232" />
        <source>%1 von %2 MB</source>
        <translation>%1 of %2 MB</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionPanel.qml" line="248" />
        <source>Experimentelle Funktion. Der Text kann falsch sein, besonders bei schwachen Signalen und bei Rufzeichen. Gerechnet wird auf diesem Rechner, nichts geht ins Netz außer dem einmaligen Laden der Modelle. Wer die Sprache fest einstellt, bekommt bei einer anderen Sprache eine heimliche, schlechte Übersetzung, deshalb steht sie ab Werk auf Auto. Die eigene Sendung wird nur mit Own TX mitgeschrieben. Die Übersetzung ist maschinell und kann den Sinn verfehlen.</source>
        <translation>Experimental feature. The text can be wrong, especially with weak signals and with callsigns. Everything is computed on this computer, nothing goes to the internet except the one-time download of the models. Setting the language to a fixed one gives a hidden, poor translation when another language is spoken, so it is set to Auto by default. Your own transmission is written down only with Own TX. The translation is done by machine and can miss the meaning.</translation>
    </message>
</context>
<context>
    <name>TranscriptionWindow</name>
    <message>
        <location filename="../qml/TranscriptionWindow.qml" line="17" />
        <source>Transkription</source>
        <translation>Transcription</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionWindow.qml" line="109" />
        <source>Sprache</source>
        <translation>Language</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionWindow.qml" line="110" />
        <source>Text</source>
        <translation>Text</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionWindow.qml" line="202" />
        <source>Noch nichts erkannt.</source>
        <translation>Nothing recognised yet.</translation>
    </message>
    <message>
        <location filename="../qml/TranscriptionWindow.qml" line="213" />
        <source>%1 Durchgänge</source>
        <translation>%1 overs</translation>
    </message>
</context>
<context>
    <name>TunePanel</name>
    <message>
        <location filename="../qml/TunePanel.qml" line="87" />
        <source>Wartet auf die eingerastete Bake …</source>
        <translation>Waiting for the locked beacon …</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="88" />
        <source>Hört, ob die Frequenz frei ist …</source>
        <translation>Listening whether the frequency is free …</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="89" />
        <source>Sendet das Messsignal …</source>
        <translation>Transmitting the measuring signal …</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="90" />
        <source>Wartet auf das Echo …</source>
        <translation>Waiting for the echo …</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="91" />
        <source>Wertet aus …</source>
        <translation>Evaluating …</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="92" />
        <source>Beginnt …</source>
        <translation>Starting …</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="101" />
        <source>QTOC startet erst, wenn die Bake eingerastet ist. Warte, bis ihre Anzeige grün wird, und drück dann noch einmal.</source>
        <translation>QTOC only starts once the beacon is locked. Wait until its indicator turns green, then press again.</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="104" />
        <source>Kontrolle: </source>
        <translation>Check: </translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="109" />
        <source>Vor QTOC die Tune-PWR stark zurücknehmen, sonst verzerrt das Messsignal.</source>
        <translation>Turn Tune-PWR well down before QTOC, otherwise the measuring signal distorts.</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="114" />
        <source>Sendefrequenz wanderte während der Messung (%1 Hz, erlaubt %2 Hz). Messwert verworfen, bitte QTOC wiederholen.</source>
        <translation>The transmit frequency wandered during the measurement (%1 Hz, %2 Hz allowed). Reading discarded, please repeat QTOC.</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="121" />
        <source>Kontrolle: Ablage %1, C/N0 %2 dBHz</source>
        <translation>Check: deviation %1, C/N0 %2 dBHz</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="123" />
        <source>Ablage %1, C/N0 %2 dBHz. Vorgeschlagener TX-Offset: %3 Hz</source>
        <translation>Deviation %1, C/N0 %2 dBHz. Suggested TX offset: %3 Hz</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="157" />
        <source>Tuning-Leistung</source>
        <translation>Tuning power</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="184" />
        <source>Testsignale</source>
        <translation>Test signals</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="211" />
        <source>Nach 2 s Frequenzprüfung senden (max. 90 s)</source>
        <translation>Transmit after a 2 s frequency check (max. 90 s)</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="239" />
        <source>Nicht gesendet: %1</source>
        <translation>Not transmitted: %1</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="256" />
        <source>QO-100 TX-Offset-Kalibration</source>
        <translation>QO-100 TX offset calibration</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="277" />
        <source>TX-Abgleich abbrechen</source>
        <translation>Abort TX calibration</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="278" />
        <source>Misst die TX-Ablage über das Echo und schlägt einen Offset vor. Sendet ca. 4 s. Siehe Handbuch</source>
        <translation>Measures the TX offset via the echo and suggests a correction. Transmits approx. 4 s. See the manual</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="289" />
        <source>Offset übernehmen und erneut prüfen</source>
        <translation>Apply the offset and check again</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="303" />
        <source>Decodiert QTOC-Messsignale anderer Stationen, Rufzeichen 5 s über dem Bandscope</source>
        <translation>Decodes QTOC measuring signals of other stations, callsign above the band scope for 5 s</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="319" />
        <source>QTOC sendet dein Rufzeichen mit. Wie lautet es?</source>
        <translation>QTOC transmits your callsign. What is it?</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="238" />
        <source>hört, ob die Frequenz frei ist …</source>
        <translation>listening whether the frequency is free …</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="98" />
        <source>QTOC braucht die Bakenkorrektur, sonst misst es die Drift des LNB mit. Schalte sie unter Einstellungen &gt; Radio ein und drück dann noch einmal.</source>
        <translation>QTOC needs the beacon correction, otherwise it measures the LNB drift as well. Switch it on under Settings &gt; Radio, then press again.</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="228" />
        <source>noch %1 s</source>
        <translation>%1 s left</translation>
    </message>
    <message>
        <location filename="../qml/TunePanel.qml" line="161" />
        <source>Tune-PWR</source>
        <translation>TX tune power</translation>
    </message>
</context>
<context>
    <name>VfoBlock</name>
    <message>
        <location filename="../qml/VfoBlock.qml" line="102" />
        <source>Frequenz mit Tausenderpunkten (10.489.750). Angehängte Einheit (kHz, M) überschreibt die Auswahl</source>
        <translation>Frequency, thousands may be grouped with dots (10.489.750). A unit at the end (kHz, M) overrides the list</translation>
    </message>
    <message>
        <location filename="../qml/VfoBlock.qml" line="216" />
        <source>Klick = ein/aus, lang drücken = Ablage 0 Hz</source>
        <translation>Click = on/off, long press = offset 0 Hz</translation>
    </message>
    <message>
        <location filename="../qml/VfoBlock.qml" line="268" />
        <source>Ablage</source>
        <translation>Offset</translation>
    </message>
    <message>
        <location filename="../qml/VfoBlock.qml" line="269" />
        <source>XIT-Ablage</source>
        <translation>XIT offset</translation>
    </message>
    <message>
        <location filename="../qml/VfoBlock.qml" line="286" />
        <source>VFO auf Gegenstation (einmalig)</source>
        <translation>VFO onto the other station (once)</translation>
    </message>
    <message>
        <location filename="../qml/VfoBlock.qml" line="300" />
        <source>RX-Ablage folgt der Gegenstation, TX bleibt</source>
        <translation>RX offset follows the other station, TX stays</translation>
    </message>
    <message>
        <location filename="../qml/VfoBlock.qml" line="287" />
        <location filename="../qml/VfoBlock.qml" line="301" />
        <source>Nur in USB und LSB.</source>
        <translation>USB and LSB only.</translation>
    </message>
    <message>
        <location filename="../qml/VfoBlock.qml" line="311" />
        <source>RIT %1 Hz</source>
        <translation>RIT %1 Hz</translation>
    </message>
</context>
<context>
    <name>VoiceKeyer</name>
    <message>
        <location filename="../qml/VoiceKeyer.qml" line="88" />
        <source>Wiederholen</source>
        <translation>Repeat</translation>
    </message>
    <message>
        <location filename="../qml/VoiceKeyer.qml" line="99" />
        <source>Pause</source>
        <translation>Pause</translation>
    </message>
    <message>
        <location filename="../qml/VoiceKeyer.qml" line="113" />
        <source>s</source>
        <translation>s</translation>
    </message>
    <message>
        <location filename="../qml/VoiceKeyer.qml" line="127" />
        <source>In USB-D, LSB-D, CW-D und CW-R-D sendet der Voice-Keyer nicht.</source>
        <translation>The voice keyer does not transmit in USB-D, LSB-D, CW-D and CW-R-D.</translation>
    </message>
    <message>
        <location filename="../qml/VoiceKeyer.qml" line="128" />
        <source>Klick sendet sofort, ● nimmt auf (höchstens 30 s). Ein zweiter Klick bricht ab.</source>
        <translation>A click transmits at once, ● records (30 s at most). A second click stops.</translation>
    </message>
</context>
<context>
    <name>licensing</name>
    <message>
        <location filename="../../core/licensing.cpp" line="77" />
        <source>Das ist ein LogRunner-Schlüssel. StyXmtr braucht einen eigenen, beginnend mit PT1-.</source>
        <translation>This is a LogRunner key. StyXmtr needs its own, starting with PT1-.</translation>
    </message>
    <message>
        <location filename="../../core/licensing.cpp" line="81" />
        <source>Das ist kein StyXmtr-Schlüssel.</source>
        <translation>This is not a StyXmtr key.</translation>
    </message>
    <message>
        <location filename="../../core/licensing.cpp" line="91" />
        <source>Der Schlüssel ist beschädigt.</source>
        <translation>The key is damaged.</translation>
    </message>
    <message>
        <location filename="../../core/licensing.cpp" line="98" />
        <source>Die Unterschrift des Schlüssels ist ungültig.</source>
        <translation>The key’s signature is not valid.</translation>
    </message>
    <message>
        <location filename="../../core/licensing.cpp" line="106" />
        <location filename="../../core/licensing.cpp" line="124" />
        <location filename="../../core/licensing.cpp" line="130" />
        <source>Der Schlüssel ist unvollständig.</source>
        <translation>The key is incomplete.</translation>
    </message>
    <message>
        <location filename="../../core/licensing.cpp" line="112" />
        <source>Der Schlüssel gehört zu einer anderen Anwendung, nicht zu StyXmtr.</source>
        <translation>The key belongs to another application, not to StyXmtr.</translation>
    </message>
</context>
<context>
    <name>styxmtr::app::Console</name>
    <message>
        <location filename="../console.cpp" line="445" />
        <source>%1 passt nicht zu dieser Funktion.</source>
        <translation>%1 does not suit this function.</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="476" />
        <source>%1 %2</source>
        <translation>%1 %2</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="477" />
        <source>%1 gedrückt</source>
        <translation>%1 pressed</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="478" />
        <source>%1 losgelassen</source>
        <translation>%1 released</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="601" />
        <source>Großer Knopf</source>
        <translation>Large knob</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="603" />
        <source>Roller</source>
        <translation>Roller</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="606" />
        <source>Taste %1</source>
        <translation>Key %1</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="690" />
        <source>StyXmtr ab Werk</source>
        <translation>StyXmtr default</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="747" />
        <source>Bitte einen Namen angeben.</source>
        <translation>Please enter a name.</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="750" />
        <source>Diesen Namen hat schon die Belegung ab Werk.</source>
        <translation>The default layout already has this name.</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="753" />
        <source>Es ist noch nichts belegt.</source>
        <translation>Nothing is assigned yet.</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="762" />
        <source>Der Ordner %1 lässt sich nicht anlegen.</source>
        <translation>The folder %1 cannot be created.</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="770" />
        <source>%1 lässt sich nicht schreiben.</source>
        <translation>%1 cannot be written.</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="804" />
        <source>Seite %1 von %2</source>
        <translation>Page %1 of %2</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="960" />
        <source>hidapi startet nicht.</source>
        <translation>hidapi does not start.</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="1030" />
        <source>%1 gefunden, aber %2 lässt sich nicht öffnen (%3). Fehlt die udev-Regel für die Konsole?</source>
        <translation>%1 found, but %2 cannot be opened (%3). Is the udev rule for the console missing?</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="1035" />
        <source>%1 lässt sich nicht öffnen (%2).</source>
        <translation>%1 cannot be opened (%2).</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="1044" />
        <source>%1 lässt sich nicht öffnen: macOS verlangt die Freigabe. Systemeinstellungen &gt; Datenschutz &amp; Sicherheit &gt; Eingabeüberwachung: StyXmtr einschalten, dann StyXmtr neu starten.</source>
        <translation>%1 cannot be opened: macOS needs your permission. System Settings &gt; Privacy &amp; Security &gt; Input Monitoring: turn on StyXmtr, then restart StyXmtr.</translation>
    </message>
    <message>
        <location filename="../console.cpp" line="1259" />
        <source>Diese Fassung ist ohne Konsole gebaut (libudev-dev fehlte).</source>
        <translation>This build has no console support (libudev-dev was missing).</translation>
    </message>
</context>
<context>
    <name>styxmtr::app::Midi</name>
    <message>
        <location filename="../midi.cpp" line="37" />
        <source>Lautstärke</source>
        <translation>Volume</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="38" />
        <source>HF-Verstärkung</source>
        <translation>RF gain</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="39" />
        <source>Rauschsperre</source>
        <translation>Squelch</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="40" />
        <source>NR-Level</source>
        <translation>NR level</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="41" />
        <source>HW AGC</source>
        <translation>HW AGC</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="42" />
        <source>Leistung</source>
        <translation>Power</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="43" />
        <source>Mikrofon</source>
        <translation>Microphone</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="44" />
        <source>Kompression</source>
        <translation>Compression</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="45" />
        <source>VOX-Delay</source>
        <translation>VOX delay</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="46" />
        <source>Anti-VOX</source>
        <translation>Anti-VOX</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="47" />
        <source>Betriebsart</source>
        <translation>Mode</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="48" />
        <source>Band</source>
        <translation>Band</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="49" />
        <source>Filter</source>
        <translation>Filter</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="50" />
        <source>Filterbreite</source>
        <translation>Filter width</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="51" />
        <source>NR-Art</source>
        <translation>NR type</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="52" />
        <source>FM-Hub</source>
        <translation>FM deviation</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="53" />
        <source>Höchstleistung</source>
        <translation>Maximum power</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="54" />
        <source>Clipping</source>
        <translation>Clipping</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="55" />
        <source>TBW</source>
        <translation>TBW</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="56" />
        <source>Präsenz</source>
        <translation>Presence</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="57" />
        <source>Hochpass</source>
        <translation>High-pass</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="58" />
        <source>Mute-Tiefe</source>
        <translation>Mute depth</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="59" />
        <source>Roger-Peep</source>
        <translation>Roger beep</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="60" />
        <source>Roger-Peep-Art</source>
        <translation>Roger beep type</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="61" />
        <source>CW-ID</source>
        <translation>CW ID</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="62" />
        <source>QTOC-Decode</source>
        <translation>QTOC-Decode</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="63" />
        <source>Memory-Receiver</source>
        <translation>Memory receivers</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="64" />
        <source>Roger-Peep-Pegel</source>
        <translation>Roger beep level</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="65" />
        <source>CW-ID-Pegel</source>
        <translation>CW ID level</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="66" />
        <source>Tune-Signal</source>
        <translation>Tune signal</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="67" />
        <source>Tune-PWR</source>
        <translation>TX tune power</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="68" />
        <source>VOX-Schwelle</source>
        <translation>VOX threshold</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="69" />
        <source>EQ Low Cut</source>
        <translation>EQ low cut</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="70" />
        <source>Voice-Keyer-Pause</source>
        <translation>Voice keyer pause</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="71" />
        <source>Scope-Modus</source>
        <translation>Scope mode</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="72" />
        <source>Span</source>
        <translation>Span</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="73" />
        <source>Kanten</source>
        <translation>Edges</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="74" />
        <source>Ref.-Pegel</source>
        <translation>Ref. level</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="75" />
        <source>Umfang</source>
        <translation>Range</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="76" />
        <source>Auflösung</source>
        <translation>Resolution</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="77" />
        <source>Speed</source>
        <translation>Speed</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="78" />
        <source>Fenster</source>
        <translation>Window</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="79" />
        <source>Peak</source>
        <translation>Peak</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="80" />
        <source>Zoom</source>
        <translation>Zoom</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="81" />
        <source>Zoom-Lage</source>
        <translation>Zoom position</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="82" />
        <source>NR</source>
        <translation>NR</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="83" />
        <source>Auto-Notch</source>
        <translation>Auto notch</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="84" />
        <source>AF Mute</source>
        <translation>AF Mute</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="85" />
        <source>Kompressor</source>
        <translation>Compressor</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="86" />
        <source>VOX</source>
        <translation>VOX</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="87" />
        <source>RIT</source>
        <translation>RIT</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="88" />
        <source>XIT</source>
        <translation>XIT</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="89" />
        <source>Auto-RIT</source>
        <translation>Auto-RIT</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="90" />
        <source>Auto-VFO</source>
        <translation>Auto-VFO</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="91" />
        <source>TX-Tune</source>
        <translation>TX tune</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="92" />
        <source>Clip auf Hüllkurve</source>
        <translation>Envelope clipping</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="93" />
        <source>RX-Mute</source>
        <translation>RX mute on TX</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="94" />
        <source>Mic +20 dB</source>
        <translation>Mic +20 dB</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="95" />
        <source>Mic-Mute</source>
        <translation>Mic Mute</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="96" />
        <source>EQ</source>
        <translation>EQ</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="97" />
        <source>Voice-Keyer Wiederholen</source>
        <translation>Voice keyer repeat</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="98" />
        <source>A = B</source>
        <translation>A = B</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="99" />
        <source>A ⇄ B</source>
        <translation>A ⇄ B</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="100" />
        <source>VFO A/B</source>
        <translation>VFO A/B</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="101" />
        <source>Schritt höher</source>
        <translation>Step up</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="102" />
        <source>Schritt tiefer</source>
        <translation>Step down</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="103" />
        <source>Band auf</source>
        <translation>Band up</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="104" />
        <source>Band ab</source>
        <translation>Band down</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="105" />
        <source>B = A</source>
        <translation>B = A</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="106" />
        <source>Bake automatisch</source>
        <translation>Beacon automatic</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="107" />
        <source>EQ flach</source>
        <translation>EQ flat</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="108" />
        <source>Speicher auf</source>
        <translation>Memory up</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="109" />
        <source>Speicher ab</source>
        <translation>Memory down</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="110" />
        <source>QTOC senden</source>
        <translation>Send QTOC</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="111" />
        <source>QTOC Apply</source>
        <translation>QTOC Apply</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="112" />
        <source>Lautstärke +5 %</source>
        <translation>Volume +5 %</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="113" />
        <source>Lautstärke −5 %</source>
        <translation>Volume −5 %</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="114" />
        <source>AF-Set 1</source>
        <translation>AF set 1</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="115" />
        <source>AF-Set 2</source>
        <translation>AF set 2</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="116" />
        <source>Tune 1000-Hz-Ton</source>
        <translation>Tune 1000 Hz tone</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="117" />
        <source>Tune zwei Töne</source>
        <translation>Tune two tones</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="118" />
        <source>Tune Pulston</source>
        <translation>Tune pulse tone</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="119" />
        <source>Tune Rauschen</source>
        <translation>Tune noise</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="120" />
        <source>Tune Sprachrauschen</source>
        <translation>Tune speech noise</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="121" />
        <source>Squelch</source>
        <translation>Squelch</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="122" />
        <source>Squelch-Art</source>
        <translation>Squelch mode</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="123" />
        <source>Record</source>
        <translation>Record</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="124" />
        <source>Play</source>
        <translation>Play</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="125" />
        <source>IQ Record</source>
        <translation>IQ Record</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="126" />
        <source>IQ Play</source>
        <translation>IQ Play</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="127" />
        <source>Baken-Sync.</source>
        <translation>Beacon sync</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="128" />
        <source>Detail</source>
        <translation>Detail</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="129" />
        <source>MM-Bake</source>
        <translation>MM beacon</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="130" />
        <source>S-Plot</source>
        <translation>S-Plot</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="131" />
        <source>Memory</source>
        <translation>Memory</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="132" />
        <source>FreeDV</source>
        <translation>FreeDV</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="133" />
        <source>Bandscope</source>
        <translation>Bandscope</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="134" />
        <source>Anzeigen durchschalten</source>
        <translation>Cycle displays</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="135" />
        <source>Bereiche durchschalten</source>
        <translation>Cycle sections</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="136" />
        <source>Datum</source>
        <translation>Date</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="137" />
        <source>Uhrzeit UTC</source>
        <translation>UTC time</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="138" />
        <source>Ortszeit</source>
        <translation>Local time</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="139" />
        <source>Uhr</source>
        <translation>Clock</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="140" />
        <source>VFO-DYN (1 Hz bis 1 kHz nach Drehtempo)</source>
        <translation>VFO-DYN (1 Hz to 1 kHz by turning speed)</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="141" />
        <source>VFO (eigener Schritt)</source>
        <translation>VFO (own step)</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="142" />
        <source>VFO STEP UP</source>
        <translation>VFO STEP UP</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="143" />
        <source>VFO STEP DOWN</source>
        <translation>VFO STEP DOWN</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="144" />
        <source>PTT (halten)</source>
        <translation>PTT (hold)</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="145" />
        <source>PTT (rastend)</source>
        <translation>PTT (latch)</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="146" />
        <source>VFO A</source>
        <translation>VFO A</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="147" />
        <source>VFO B</source>
        <translation>VFO B</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="148" />
        <source>RIT-Ablage</source>
        <translation>RIT offset</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="149" />
        <source>XIT-Ablage</source>
        <translation>XIT offset</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="150" />
        <source>Split</source>
        <translation>Split</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="151" />
        <source>Voice-Keyer Stopp</source>
        <translation>Voice keyer stop</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="152" />
        <source>VFO</source>
        <translation>VFO</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="153" />
        <source>Empfang</source>
        <translation>Receive</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="154" />
        <source>Senden</source>
        <translation>Transmit</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="155" />
        <source>Audio</source>
        <translation>Audio</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="156" />
        <source>Scope</source>
        <translation>Scope</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="157" />
        <source>Voice-Keyer</source>
        <translation>Voice-Keyer</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="158" />
        <source>Speicher</source>
        <translation>Memory</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="159" />
        <source>Tune</source>
        <translation>Tune</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="160" />
        <source>Recording</source>
        <translation>Recording</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="161" />
        <source>Bereiche</source>
        <translation>Sections</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="199" />
        <source>Schritt %1</source>
        <translation>Step %1</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="202" />
        <source>Betriebsart %1</source>
        <translation>Mode %1</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="205" />
        <source>Voice-Keyer M%1</source>
        <translation>Voice keyer M%1</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="208" />
        <source>Speicher %1</source>
        <translation>Memory %1</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="211" />
        <source>MR%1 an/aus</source>
        <translation>MR%1 on/off</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="214" />
        <source>MR%1 Ton an/aus</source>
        <translation>MR%1 audio on/off</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="220" />
        <source>EQ Band %1</source>
        <translation>EQ band %1</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="232" />
        <source>Note %1, Kanal %2</source>
        <translation>Note %1, channel %2</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="236" />
        <source>Pitch Bend, Kanal %1</source>
        <translation>Pitch bend, channel %1</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="238" />
        <source>CC %1, Kanal %2</source>
        <translation>CC %1, channel %2</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="325" />
        <location filename="../midi.cpp" line="334" />
        <location filename="../midi.cpp" line="392" />
        <location filename="../midi.cpp" line="448" />
        <source>%1 ist nicht angeschlossen.</source>
        <translation>%1 is not connected.</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="484" />
        <source>, Wert %1</source>
        <translation>, value %1</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="580" />
        <source>Bitte einen Namen angeben.</source>
        <translation>Please enter a name.</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="583" />
        <source>Es ist noch nichts belegt.</source>
        <translation>Nothing is assigned yet.</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="592" />
        <source>Der Ordner %1 lässt sich nicht anlegen.</source>
        <translation>The folder %1 cannot be created.</translation>
    </message>
    <message>
        <location filename="../midi.cpp" line="602" />
        <source>%1 lässt sich nicht schreiben.</source>
        <translation>%1 cannot be written.</translation>
    </message>
</context>
<context>
    <name>styxmtr::app::Radio</name>
    <message>
        <location filename="../radio.cpp" line="411" />
        <source>Der Schlüssel ließ sich nicht speichern (%1).</source>
        <translation>The key could not be saved (%1).</translation>
    </message>
    <message>
        <location filename="../radio.cpp" line="416" />
        <source>Der Schlüssel gehört zu einem anderen Rufzeichen.</source>
        <translation>The key belongs to another callsign.</translation>
    </message>
    <message>
        <location filename="../radio.cpp" line="417" />
        <source>Der Schlüssel gilt hier nicht.</source>
        <translation>The key is not valid here.</translation>
    </message>
    <message>
        <location filename="../radio.cpp" line="999" />
        <source>Erst mit dem Dienst verbinden, dann schalten.</source>
        <translation>Connect to the service first, then switch.</translation>
    </message>
    <message>
        <location filename="../radio.cpp" line="1005" />
        <source>GPO %1 hat am Dienst nicht geschaltet. Steckt das USB-Relais am Rechner des Dienstes?</source>
        <translation>GPO %1 did not switch at the service. Is the USB relay plugged into the service's computer?</translation>
    </message>
    <message>
        <location filename="../radio.cpp" line="1165" />
        <source>Kein USB-Relais gewählt.</source>
        <translation>No USB relay selected.</translation>
    </message>
    <message>
        <location filename="../radio.cpp" line="1168" />
        <source>Die Verbindung zum Pluto wird gerade aufgebaut. Gleich noch einmal prüfen.</source>
        <translation>The connection to the Pluto is being set up. Check again in a moment.</translation>
    </message>
    <message>
        <location filename="../radio.cpp" line="1173" />
        <source>Im Netz prüft der Dienst nur Module mit Haken bei „Aktiv“.</source>
        <translation>Over the network the service only tests modules with “Active” ticked.</translation>
    </message>
    <message>
        <location filename="../radio.cpp" line="1176" />
        <source>Erst mit dem Dienst verbinden, dann prüfen.</source>
        <translation>Connect to the service first, then test.</translation>
    </message>
    <message>
        <location filename="../radio.cpp" line="1050" />
        <location filename="../radio.cpp" line="1187" />
        <source>Der Dienst hält kein USB-Relais. Ist der Dienst ein StyXmtr-Dienst?</source>
        <translation>The service holds no USB relay. Is it a StyXmtr service?</translation>
    </message>
    <message>
        <location filename="../radio.cpp" line="1198" />
        <source>Alle Relais dieses Moduls sind schon in Betrieb (CONNECT oder eingeschalteter GPO).</source>
        <translation>All relays of this module are already in use (CONNECT or a GPO that is on).</translation>
    </message>
</context>
<context>
    <name>styxmtr::app::ScopeSchemes</name>
    <message>
        <location filename="../scope_schemes.cpp" line="327" />
        <source>Das Farbschema braucht einen Namen.</source>
        <translation>The colour scheme needs a name.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="330" />
        <source>Der Name ist länger als %1 Zeichen.</source>
        <translation>The name is longer than %1 characters.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="333" />
        <source>So heißt schon ein eingebautes Farbschema; bitte einen anderen Namen wählen.</source>
        <translation>A built-in colour scheme already has this name; please choose another one.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="336" />
        <source>Ein Farbschema „%1“ gibt es schon.</source>
        <translation>A colour scheme “%1” already exists.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="356" />
        <source>Der Ordner %1 lässt sich nicht anlegen.</source>
        <translation>The folder %1 cannot be created.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="373" />
        <source>%1 lässt sich nicht schreiben.</source>
        <translation>%1 cannot be written.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="392" />
        <location filename="../scope_schemes.cpp" line="403" />
        <location filename="../scope_schemes.cpp" line="522" />
        <source>„%1“ ist keine Farbe im Format #RRGGBB.</source>
        <translation>“%1” is not a colour in the format #RRGGBB.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="397" />
        <source>Ein Farbschema hat 2 bis %1 Farben.</source>
        <translation>A colour scheme has 2 to %1 colours.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="409" />
        <source>„%1“ ist keine Darstellung des Spektrums (gradient, solid oder line).</source>
        <translation>“%1” is not a spectrum style (gradient, solid or line).</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="416" />
        <location filename="../scope_schemes.cpp" line="444" />
        <location filename="../scope_schemes.cpp" line="469" />
        <location filename="../scope_schemes.cpp" line="557" />
        <source>Ein Farbschema „%1“ gibt es nicht.</source>
        <translation>There is no colour scheme “%1”.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="472" />
        <source>%1 lässt sich nicht löschen.</source>
        <translation>%1 cannot be deleted.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="484" />
        <source>%1 lässt sich nicht lesen.</source>
        <translation>%1 cannot be read.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="506" />
        <source>Zeile %1 ist keine Farbe im Format R;G;B.</source>
        <translation>Line %1 is not a colour in the format R;G;B.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="515" />
        <source>%1 ist kein gültiges JSON.</source>
        <translation>%1 is not valid JSON.</translation>
    </message>
    <message>
        <location filename="../scope_schemes.cpp" line="534" />
        <source>%1 enthält keine Farben.</source>
        <translation>%1 contains no colours.</translation>
    </message>
</context>
</TS>