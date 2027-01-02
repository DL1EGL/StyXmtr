# StyXmtr – Handbuch

*Stand: Version 0.8.4b31 (Beta), 2. Januar 2027*

---

## 1. Worum es geht

**StyXmtr** macht aus einem ADALM-Pluto oder Pluto Plus einen Transceiver. Es
empfängt und sendet über den Satelliten QO-100 und direkt auf 2 m, 70 cm,
23 cm und 13 cm. Soweit der Pluto den Frequenzbereich abdeckt, ist auch ein
Empfangsbetrieb von 70 MHz bis 6 GHz möglich.

Das Programm läuft unter Windows, auf dem Mac mit Apple-Chip und auf dem
Raspberry Pi. Der Pluto kann am selben Rechner hängen oder an einem Pi an der
Schüssel, den StyXmtr über das Netz anspricht. LogRunner, das Logbuch vom
selben Autor, kann sich zu StyXmtr dazuschalten und das Gerät mitbenutzen.

### Was StyXmtr kann

* **Empfang** in USB, LSB, CW, CW-R, AM, N-FM, den Datenarten USB-D, LSB-D, CW-D und CW-R-D,
  dazu RADE V1 und V2 (digitale Sprache von FreeDV) und
  UKW-Rundfunk (WFM, nur hören).
* **Großer Wasserfall** mit Bandplan, DX-Spots und Speichermarken, dazu eine
  Detailansicht rund um den VFO und für den Ton.
* **Bakenkorrektur auf QO-100**: Der LNB driftet mit der Temperatur. StyXmtr
  misst die Bake laufend und rechnet die Abweichung heraus, und zwar nur im
  Empfang. Das Sendesignal synchronisiert StyXmtr nicht.
* **Senden** mit Kompressor, Clipper, Sendebandbreite, Roger-Peep, VOX samt
  Anti-VOX, Mikrofon-Equalizer, Abstimmhilfe und einem Voice-Keyer mit acht
  Speichern.
* **Simplex auf den direkten Bändern**: Beim Senden ist der Empfang dort stumm,
  und der Wasserfall bleibt stehen.
* **VFO A und B**, Split, RIT und XIT, Speichertasten, Auto-VFO und Auto-RIT.
* **Instrumente** für Signal, Rauschabstand, Sendeleistung und Temperaturen,
  dazu ein S-Meter-Verlauf über bis zu einer Stunde.
* **Transcription** (experimentell): StyXmtr schreibt mit, was auf QO-100
  gesprochen wird, und übersetzt es auf Wunsch ins Deutsche oder Englische.
  Gerechnet wird auf Ihrem Rechner.
* **CW Decoder** (experimentell): StyXmtr schreibt empfangenes CW als Text mit,
  ohne Internet und ohne ein zweites Programm.
* **HamDRM** (experimentell): Bilder und kleine Dateien digital senden und empfangen, so wie EasyPal und QSSTV.
  Fehlende Teile lassen sich nachfordern.
* **ALT-Modem** (experimentell): Bilder und kleine Dateien zwischen zwei StyXmtr austauschen, schneller als mit HamDRM oder mit weniger Signal.
* **Multimedia-Bake** von AMSAT-DL: DX-Spots, Bulletins und Dateien.
* **Ausgang für WSJT-X und FreeDV** im Protokoll von Hamlibs `rigctld`, mit
  eigenem Tonweg für die Datenarten.
* **TCI-Server**: Steuerung und Ton für WSJT-X in einer Verbindung, ohne
  virtuelles Kabel. Dazu I/Q-Daten für Skimmer und Panorama-Programme.
* **Freigabe für LogRunner**: Beide Programme arbeiten zugleich am selben Pluto.
* **Bedienteile**: Logitech MX Creative Console und jeder MIDI-Controller,
  mit Lernen und fertigen Vorlagen. Die Konsole geht auch ohne Logi Options+,
  auf dem Raspberry Pi ebenso wie unter Windows und macOS.
* Oberfläche in sechs Sprachen, helles und dunkles Farbdesign.


## 2. Installation

### 2.1 Windows

Starten Sie `StyXmtr-<Version>-win64-setup.exe`. Ohne weitere Wahl installiert
es nur für Ihr Konto und braucht keine Administratorrechte. Wer den Rechner mit
mehreren Konten teilt, wählt im ersten Dialog „für alle Benutzer“.

Die Bibliothek für den Pluto, libiio, bringt StyXmtr selbst mit. Für einen
Pluto im Netzwerk brauchen Sie sonst nichts. Hängt der Pluto am USB und erkennt
Windows ihn nicht, installieren Sie den USB-Treiber von Analog Devices
(PlutoSDR-M2k-USB-Drivers).

Der Installer fragt zu Beginn nach seiner Sprache. Beim ersten Einrichten
übernimmt StyXmtr diese Sprache auch für seine Oberfläche. Ändern lässt sie
sich jederzeit unter *Einstellungen > Darstellung*.

Ein Update installieren Sie genauso, der Installer ersetzt dabei die alte
Fassung. Die Sprache, die Sie in StyXmtr eingestellt haben, bleibt dabei
erhalten, solange Sie im Installer dieselbe Sprache wählen wie beim letzten
Mal. Wählen Sie dort eine andere, stellt sich StyXmtr auf sie um. Beim Deinstallieren bleiben Ihre Einstellungen und Aufnahmen
erhalten, denn sie liegen nicht im Programmordner.

### 2.2 Mac

Sie brauchen macOS 13.3 oder neuer auf einem Mac mit Apple-Chip (M1 und
neuer). libiio steckt in der App, Sie müssen nichts weiter installieren.

1. Entpacken Sie `StyXmtr-<Version>-macos-arm64.zip` und ziehen Sie
   `StyXmtr.app` in den Ordner *Programme*.
2. Apple hat StyXmtr nicht beglaubigt. Beim ersten Mal klicken Sie die App
   deshalb mit der rechten Maustaste an, wählen *Öffnen* und bestätigen. Danach
   startet sie ganz normal.
3. macOS fragt nach dem Mikrofon und nach dem lokalen Netzwerk. StyXmtr braucht
   beides: das Mikrofon zum Senden, das lokale Netz für den Pluto und den Pi an
   der Schüssel. Haben Sie versehentlich abgelehnt, schalten Sie es unter
   *Systemeinstellungen > Datenschutz & Sicherheit* wieder ein. Klappt das
   lokale Netz danach immer noch nicht, schalten Sie StyXmtr dort einmal aus
   und wieder ein und starten es neu.

Zum Senden hängen Sie den Mac am besten per Kabel ans Netz. Über WLAN bekommt
der Datenstrom zum Pluto leicht Lücken, und das hört man im Sendesignal.

### 2.3 Raspberry Pi und Linux-PC

Sie brauchen Raspberry Pi OS in 64 bit. Entpacken Sie das Archiv und starten
Sie das Installationsskript:

```
tar xzf StyXmtr-<Version>-linux-arm64.tar.gz
bash StyXmtr/install.sh
```

Das Skript holt die nötigen Pakete (Qt 6 und libiio0), legt das Programm nach
`~/Programme/StyxMTR` und trägt es ins Startmenü unter *Hamradio* ein. Eine
vorhandene Fassung legt es beiseite, es löscht sie nicht. Für die Logitech MX
Creative Console legt es eine udev-Regel an, damit StyXmtr Keypad und Dialpad
ohne Administratorrechte lesen darf. Dafür fragt es einmal nach dem
sudo-Passwort (Abschnitt 9.5).

Auf einem Linux-PC (x86_64) geht es genauso. Welches Archiv passt, hängt vom
Qt Ihres Systems ab. Debian 13, LMDE 7, Ubuntu 26.04 und das darauf
aufbauende Linux Mint 23 bringen Qt 6.8 oder neuer mit, dort nehmen Sie
`StyXmtr-<Version>-linux-x64.tar.gz`. Linux Mint 22 und Ubuntu 24.04 haben nur
Qt 6.4. Für sie gibt es `StyXmtr-<Version>-linux-x64-qt.tar.gz`. Es bringt sein
eigenes Qt mit und ist darum rund 140 MB groß. Das Skript holt dann nur die
Systembibliotheken, die Qt braucht. Greifen Sie zum falschen Archiv, sagt Ihnen
das Skript, welches passt. Auch die Suche nach einer neuen Version bleibt bei
der Sorte, die Sie installiert haben.

Auf dem Pi zeichnet StyXmtr die Oberfläche ab Version 0.8.1b10 ohne den
Grafikchip, nur mit dem Prozessor. Das klingt verkehrt herum, ist aber
gemessen: Wasserfall und Spektrum malt StyXmtr ohnehin mit dem Prozessor, und
mit dem Grafikchip müsste es jedes fertige Bild noch einmal hochladen. Ohne
Grafikchip braucht StyXmtr bei 0,768 MS/s etwa die Hälfte eines CPU-Kerns statt
knapp sechs Zehntel, bei gleich vielen Bildern pro Sekunde. Wollen Sie es
trotzdem mit dem Grafikchip, starten Sie StyXmtr mit
`QSG_RHI_BACKEND=opengl ~/Programme/StyxMTR/styxmtr`. Auf Windows, macOS und Linux-PCs bleibt alles
beim Alten.

Steht der Pi ohne Bildschirm am Pluto an der Schüssel, genügt die
StyXmtr-Bridge, ein Dienst ohne eigenes Fenster:

```
bash StyXmtr/install.sh --service-only
```

Dann startet `styxmtr-service` bei jedem Einschalten und wartet auf Port
52100 auf StyXmtr oder LogRunner am PC. Den Schlüssel für die Verbindung
zeigt das Skript am Ende an. Er steht auch in
`~/StyXmtr/PlutoService/schluessel.txt`.

Den Schlüssel erzeugt der Dienst beim ersten Start selbst, eine zufällige
Folge aus 32 Zeichen. Auf dem Pi tragen Sie also nichts ein. Sie brauchen ihn
nur am PC: in StyXmtr unter *Einstellungen > Radio > Pluto über
StyXmtr-Bridge* (Abschnitt 3.1), in LogRunner in dessen
Verbindungseinstellungen. Beide merken ihn sich, Sie geben ihn also nur einmal
ein. Haben Sie ihn nicht mehr zur Hand, zeigt ihn ein Befehl auf dem Pi, auch
von einem PC aus per SSH:

```
cat ~/StyXmtr/PlutoService/schluessel.txt
```

Der Schlüssel bleibt gleich, bis Sie die Datei löschen. Dann erzeugt der Dienst
beim nächsten Start einen neuen, und jeder PC muss ihn neu eintragen. So
sperren Sie zum Beispiel einen PC aus, der nicht mehr zugreifen soll.

Läuft auf dem Pi schon LogRunners Dienst, stellt das Skript keinen zweiten
daneben, denn beide benutzen denselben Port. Es fragt, ob es LogRunners Dienst
abschalten soll. StyXmtr am PC verbindet sich übrigens genauso gut mit
LogRunners Dienst.

#### StyXmtr-Bridge: der Raspberry Pi 5 als Brücke zum Stationsrechner

Ist der ADALM-Pluto oder einer seiner Verwandten in der Nähe der
Satellitenschüssel montiert, erfolgt die Anbindung an den Stationsrechner in
der Regel per Ethernetkabel. Mit der StyXmtr-Bridge bietet StyXmtr auch die
Möglichkeit, diese Anbindung per WLAN zu realisieren. Der Raspberry Pi 5
übernimmt in diesem Fall die komplette Signalverarbeitung und überträgt nur
noch Wasserfall, Spektrum und Ton zum Stationsrechner. Das zu übertragende
Datenvolumen sinkt so bei 0,768 MS/s auf etwa ein Zwölftel. StyXmtr auf dem
Stationsrechner dient dann nur noch der Darstellung, der Bedienung sowie der
Audioein- und -ausgabe.

Um die Funktion am PC zu nutzen, wählen Sie *Pluto über StyXmtr-Bridge*
(Abschnitt 3.1). Da Pluto und Raspberry Pi 5 direkt über ein Netzkabel
verbunden sind und kein Router Adressen verteilt, muss bei beiden eine feste
IP-Adresse eingestellt sein. Liegt Ihr WLAN im selben Adressbereich wie der
Pluto, etwa beide in 192.168.1.x, muss die RJ45-Schnittstelle des Pi so
eingerichtet sein, dass sie nur mit dem Pluto kommuniziert. Mit dem
NetworkManager von Raspberry Pi OS sieht das so aus, für einen Pluto auf
192.168.1.100 und den Pi auf 192.168.1.10:

```
sudo nmcli con add type ethernet ifname eth0 con-name pluto-koffer \
  ipv4.method manual ipv4.addresses 192.168.1.10/32 \
  ipv4.routes "192.168.1.100/32" ipv4.never-default yes ipv6.method disabled
sudo nmcli con modify "Kabelgebundene Verbindung 1" connection.autoconnect no
sudo nmcli con modify <Ihr WLAN> 802-11-wireless.powersave 2
```

Die zweite Zeile schaltet das bisherige Kabelprofil ab, das auf einen Router
wartet. Unter englischem Raspberry Pi OS heißt es „Wired connection 1“. Die
dritte Zeile schaltet den Stromsparmodus des WLAN ab, damit der gleichmäßige
Datenstrom zum PC nicht ins Stocken kommt.

So viel geht dabei über die Leitungen. Gemessen haben wir das am 19.12.2026
mit einem Pi 5, einem Pluto bei 0,768 MS/s und einem WLAN im 5-GHz-Band mit
540 Mbit/s Verbindungsrate, je 30 bis 60 Sekunden lang:

| | Empfang | Senden |
|---|---|---|
| Netzkabel Pluto → Pi | 25,6 Mbit/s | 25,7 Mbit/s |
| Netzkabel Pi → Pluto | 25,3 Mbit/s | 25,3 Mbit/s |
| WLAN Pi → PC | 2,1 Mbit/s | 1,9 Mbit/s |
| WLAN PC → Pi | 0,13 Mbit/s | 0,4 Mbit/s |
| Pi, alle vier CPU-Kerne zusammen | 16 % | 15 bis 21 % |
| StyXmtr auf dem Windows-PC, über Pi mit StyXmtr-Bridge | 16 % eines CPU-Kerns | 17 % eines CPU-Kerns |
| StyXmtr auf dem Windows-PC, Pluto direkt am PC | rund 38 % eines CPU-Kerns | nicht gemessen |

Am Kabel ändert sich beim Senden nichts. StyXmtr hält den Sendestrom zum
Pluto immer offen, im Empfang ist er nur still. Übers WLAN geht etwa ein
Zwölftel der Rohdaten, denn der Pi schickt nur das fertige Ergebnis. Beim
Senden kommt Ihr Mikrofon in der Gegenrichtung dazu. Selbst dann ist der Pi
höchstens zu einem Fünftel ausgelastet, und das WLAN nutzt weniger als ein
Prozent seiner Verbindungsrate. Wird das WLAN schwächer, etwa weil der Pi in einem
geschlossenen Gehäuse an der Schüssel sitzt oder weit vom Router entfernt
steht, bleibt also reichlich Luft.

Den PC entlastet die Brücke deutlich. Im direkten Vergleich, mit gleichem
Layout und eingerasteter Bake auf einem PC mit Intel Core i5-13600K, brauchte
StyXmtr über den Pi 13 % eines CPU-Kerns, mit dem Pluto direkt am PC rund
38 %. Am PC bleibt also nur etwa ein Drittel, denn Bake, QTOC und
Multimedia-Bake rechnet dann der Pi. Auf einem schnellen PC fällt das kaum ins
Gewicht, auf einem Laptop oder Mini-PC schon eher.

Für die rund 2 Mbit/s reicht das eingebaute WLAN des Pi 5. Einen USB-WLAN-Stick
brauchen Sie nur, wenn die Reichweite nicht genügt, etwa weil der Pi draußen an
der Schüssel sitzt. Nehmen Sie dann einen Stick, dessen Treiber schon im
Linux-Kernel steckt. Wir haben einen TP-Link Archer T3U Plus benutzt (Chip
RTL8812BU, Treiber `rtw88_8822bu`). Raspberry Pi OS erkennt ihn ohne zusätzliche
Software. Neuere Realtek-Sticks mit Wi-Fi 6 oder 7 laufen unter Linux dagegen
oft noch nicht zuverlässig, denn ihr Treiber ist für USB noch sehr jung.

Bleiben Sie mit dem WLAN möglichst im 5-GHz-Band. Der QO-100-Uplink liegt bei
2400 MHz, direkt unter WLAN-Kanal 1. Sendet der Pluto mit Endstufe neben dem Pi,
kann er den 2,4-GHz-Empfang des Sticks zustopfen, und dann reißt die Verbindung
genau beim Senden ab. Bei uns kam noch etwas hinzu: Der TP-Link-Stick lief auf
5 GHz einwandfrei, verlor auf 2,4 GHz aber nach wenigen Sekunden die
Verbindung, weil er dort deutlich schlechter empfing. Ein Stick mit demselben
Chip von einem anderen Hersteller hielt am selben Platz auf 2,4 GHz. Probieren
Sie Ihren Stick deshalb auf dem Band aus, das Sie wirklich benutzen wollen,
bevor der Pi an die Schüssel geht.

Das eingebaute WLAN schalten Sie mit dieser Zeile am Ende von
`/boot/firmware/config.txt` ab:

```
dtoverlay=disable-wifi
```

Nach dem Neustart heißt der Stick `wlan0`. Ein WLAN-Profil, das Sie vorher für
den Stick unter `wlan1` angelegt haben, müssen Sie darauf umstellen. Prüfen Sie
vorher, ob der Pi über den Stick erreichbar ist. Sonst kommen Sie nur noch mit
Bildschirm und Tastatur oder über die SD-Karte an ihn heran.

### 2.4 Neue Version

StyXmtr sieht beim Start auf GitHub nach, ob es eine neuere Version gibt. Gibt
es eine, steht rechts unten in der Fußzeile in Grün zum Beispiel *Neue Version
0.7.1b1*. Ein Klick darauf öffnet *Einstellungen > Über*.

![Einstellungen, Seite Über. Rechts neben dem Logo sucht StyXmtr nach einer neuen Version.](images/de/settings_about.png)

Dort lädt **Herunterladen** die passende Datei für Ihren Rechner in Ihren
Download-Ordner. Ein Balken zeigt, wie weit es ist, und **Abbrechen** hält an.
Zu jeder Datei nennt GitHub eine Prüfsumme, und damit prüft StyXmtr den
Download. Kommt die Datei beschädigt an, verwirft StyXmtr sie, und Sie laden
sie einfach noch einmal.

Unter Windows startet **Installieren** den Installer, und StyXmtr beendet sich.
Der Installer ersetzt die alte Fassung wie in Abschnitt 2.1, Ihre Einstellungen
bleiben erhalten.

Unter Linux, also am Pi und am PC, entpackt **Installieren** das Archiv, und
StyXmtr beendet sich. Danach spielt `install.sh` die neue Fassung ein, ohne
etwas zu fragen, und startet sie. Das dauert ein paar Sekunden. Ein
eingerichteter Dienst läuft danach weiter wie vorher. Braucht die neue Fassung
ein Systempaket, das noch fehlt, öffnet sich ein Terminal mit dem gewohnten
`install.sh`, und dort geben Sie das sudo-Passwort ein. Die vorige Fassung
bleibt als `~/Programme/StyxMTR.alt-…` liegen, ältere löscht `install.sh`. Was
beim Update passiert ist, steht in `~/.cache/styxmtr-update.log`.

Am Mac zeigt **Im Ordner zeigen** die Datei. Sie installieren sie dann wie in
Abschnitt 2.2.

**Jetzt nachsehen** fragt GitHub sofort. **Auf GitHub ansehen** öffnet die
Seite der neuen Version, dort steht, was sich geändert hat. Soll StyXmtr beim
Start nicht ins Internet gehen, nehmen Sie den Haken bei *Beim Start nach einer
neuen Version sehen* heraus. Ohne Internet bleibt StyXmtr still. Nur unter
*Über* steht dann, dass GitHub nicht erreichbar war.


## 3. Der erste Start

Beim ersten Start läuft StyXmtr an einem **nachgebauten Transponder**. Sie
sehen die Baken von QO-100 und einen Ton, und nichts davon kommt aus einem
echten Gerät. So können Sie alles in Ruhe ausprobieren.

### 3.1 Den Pluto verbinden

Unter *Einstellungen > Radio* legen Sie Ihre Geräte als **Radios** an.
Ein Klick auf das Verbindungsfeld in der Statuszeile führt direkt dorthin.
Benutzt wird immer nur ein Radio, das oben in der Liste gewählte.

Der **Nachgebaute Transponder** ist immer dabei. Er braucht kein Gerät, ist zum
Ausprobieren da und lässt sich weder ändern noch löschen. Haben Sie StyXmtr
schon früher benutzt, finden Sie Ihren Pluto mit allen bisherigen Werten als
fertiges Radio vor, eine eingerichtete StyXmtr-Bridge ebenso.

* **Neu** legt ein Radio an. Es beginnt mit −20 dBm Höchstleistung und ohne
  Kalibrierung.
* **Kopie** übernimmt alles vom gewählten Radio außer Kalibrierung und
  Taktkorrektur, denn die gelten nur für ein bestimmtes Gerät.
* **Löschen** entfernt das gewählte Radio sofort, ohne Rückfrage.

Zu jedem Radio gehören:

* **Bezeichnung**: ein Name Ihrer Wahl. Bleibt das Feld leer, nimmt StyXmtr
  Modell und Adresse.
* **Modell**: ADALM-Pluto, Pluto Plus, LibreSDR, RTL-SDR oder Airspy HF+
  Discovery (siehe unten).
* **Art**: Transmitter oder Empfänger. Mit einem Empfänger sendet StyXmtr nie,
  auch wenn das Gerät es könnte. Dann verschwindet alles, was nur zum Senden
  gehört: die Gruppe Senden, die TX-Instrumente, Split und XIT, die Bereiche
  Audio, Transmit und Voice-Keyer, der Mikrofonregler, in HamDRM und ALT-Modem
  die Spalten zum Senden und in den Einstellungen etwa Höchstleistung,
  Fußschalter und CW-Taste. Tasten auf MIDI-Pult und Konsole, die senden würden,
  tun nichts. Ihre Belegung und Ihre Spalten bleiben gespeichert und sind mit dem
  nächsten Transmitter wieder da.
* **Frequenzbereich**: was das Gerät empfangen soll, zwischen 70 und 6000 MHz.
  Er gilt am Gerät, also hinter dem Konverter: QO-100 kommt bei einem üblichen
  LNB mit rund 740 MHz an. Zusätzliche Sendebereiche schaltet er nicht frei.
  Die Bandwahl zeigt nur die Bänder, die darin liegen. Senden können Sie auf
  2 m, 70 cm, 23 cm, 13 cm und QO-100. Die übrigen Amateurfunkbänder von
  2200 m bis 6 cm kennt StyXmtr nur zum Empfang. Zwischen den Bändern steht
  dort *Band ---*.
* **Anschlussart** und **Adresse**: Am *USB* meldet sich der Pluto als
  Netzwerkgerät, meist unter `ip:192.168.2.1`. Am Netzkabel (*Ethernet*) hat er
  die Adresse, die ihm Ihr Router gibt. Das „ip:“ davor dürfen Sie weglassen.
  *StyXmtr-Bridge* ist der Pi an der Schüssel, mit seiner Adresse
  (`plutopi.local` oder etwa `192.168.1.50:52100`) und dem Schlüssel aus
  `~/StyXmtr/PlutoService/schluessel.txt` auf dem Pi. Unter *Gerät* steht dann,
  wo die Bridge den Pluto findet.
* **Betriebsart**: *Duplex* oder *Simplex*. Im Duplex hören Sie sich auf QO-100
  beim Senden selbst über den Satelliten. Im Simplex schweigt der Empfang beim
  Senden, Wasserfall und S-Meter stehen still, auch die Memory-Receiver. Das
  hilft, wenn Ihre Station beim Senden nichts empfangen kann. Das Gerät selbst
  läuft weiter in beiden Richtungen, eine Antennenumschaltung ersetzt Simplex
  also nicht. Der Bake folgt StyXmtr weiter. Der Selbsttest in HamDRM und
  ALT-Modem und der TX-Abgleich brauchen Duplex.
* **PTT-Ausgang**: wer die Endstufe tastet, siehe unten.

Außerdem merkt sich StyXmtr je Radio: VFO-Frequenz, Betriebsart, eine von Hand
eingestellte Filterbreite, Taktkorrektur, Abtastrate, Höchstleistung, Leistung
und Tune-Leistung, Sendepuffer, 2R2T-Modus und Antennen, Kalibrierung,
HF-Verstärkung, HW AGC, Konverter, Offsets, Bakenkorrektur, Pegel ohne Bake und die
USB-Relais. Alles andere gilt für alle Radios.

Wechseln Sie das Radio, trennt StyXmtr die Verbindung und wartet auf
*Verbinden*. Danach steht der VFO wieder auf der Frequenz, die Sie mit diesem
Radio zuletzt benutzt haben, und in derselben Betriebsart. Ein neues Radio
übernimmt beim ersten Mal Frequenz und Betriebsart des vorigen. Kann es die
Frequenz nicht empfangen, beginnt der VFO am Anfang seines Frequenzbereichs.
Während des Sendens ist der Wechsel gesperrt. Art, Frequenzbereich und
Anschluss ändern Sie bei getrennter Verbindung.

Mit *Verbinden* öffnet StyXmtr das Gerät. Steht die Verbindung, heißt der Knopf
*Trennen* und schließt sie wieder. Schneller geht beides mit **Connect** links
in der Statuszeile, verbunden heißt er **Disconnect**. StyXmtr merkt sich
das zuletzt benutzte Radio und beginnt beim nächsten Start wieder damit.

#### PTT-Ausgang des Radios

Mit *Firmware* schaltet der Pluto seinen PTT-Ausgang selbst, sobald StyXmtr
sendet. So macht es etwa die Firmware PlutoDVB2. Beim Pluto Plus gibt es
zusätzlich *MIO0 (Pluto Plus)*: Dann schaltet StyXmtr den Optokoppler im Gerät
direkt. Das geht nur über das Netz, mit einer verschlüsselten Verbindung (SSH) und
einem Schlüssel statt eines Passworts. Den richten Sie einmal ein:

1. Schlüssel anlegen, ohne Passwort: `ssh-keygen -t ecdsa -f pluto_ecdsa`. Beide
   Dateien gehören in den Ordner `.ssh` in Ihrem Benutzerordner. Es muss ECDSA
   sein, Ed25519 kennt der Pluto nicht.
2. Mit `ssh root@` und der Adresse des Pluto anmelden und dort den Inhalt von
   `pluto_ecdsa.pub` eintragen: `mkdir -p /root/.ssh`, dann
   `echo 'Inhalt der Datei' >> /root/.ssh/authorized_keys`.
3. Auf dem Pluto `device_persistent_keys` aufrufen. Sonst ist der Schlüssel nach
   dem nächsten Neustart des Pluto weg.

Mit der StyXmtr-Bridge gehört der Schlüssel auf den Pi, denn der schaltet dann.

*PTT prüfen* zieht den Ausgang eine halbe Sekunde an, ohne HF. Eine angeschlossene
Endstufe schaltet dabei auf Senden. Die Prüfung geht nur bei getrennter Verbindung
und nicht über die Bridge. Kommt StyXmtr nicht an den Ausgang heran, sendet es nicht
und nennt den Grund.

USB-Relais schalten zusätzlich zu dieser Einstellung. Sie stehen unter
**IO-Steuerung**.

#### Ein RTL-SDR-Stick als Empfänger

Auch ein Stick mit RTL2832 taugt als Radio. Legen Sie mit **Neu** ein Radio an
und wählen Sie das Modell **RTL-SDR**. Der Stick kann nur empfangen, deshalb
steht die Art fest. Als Adresse meint `rtl:0` den ersten Stick und `rtl:1` den
zweiten. Haben Sie mehrere, nehmen Sie besser die Seriennummer, etwa
`rtl:00000001`. Den gleichen Stick finden Sie so auch in einer anderen Buchse
wieder.

StyXmtr spricht den Stick über die Bibliothek librtlsdr an. Sie gehört nicht zum
Lieferumfang:

* **Windows**: `rtlsdr.dll` (64 Bit) und `libusb-1.0.dll` in den Ordner
  `StyXmtr\RTL` in Ihrem Benutzerordner legen. Der Stick braucht außerdem den
  Treiber WinUSB, den das Programm Zadig einrichtet.
* **Raspberry Pi und Linux**: das Paket `librtlsdr2`, bei älteren Systemen
  `librtlsdr0`.
* **Mac**: `brew install librtlsdr`.

Der Stick kann auch am Rechner der StyXmtr-Bridge stecken, etwa am Raspberry Pi.
Wählen Sie dann als **Anschlussart** *StyXmtr-Bridge*. Adresse und Schlüssel
sind die der Bridge, und unter *Gerät* steht der Stick, etwa `rtl:0`. Die
Bibliothek librtlsdr gehört in diesem Fall auf den Rechner der Bridge. Hängt
dort auch ein Pluto, legen Sie für ihn ein eigenes Radio an und wechseln über
die Auswahl.

Das ist anders als beim Pluto:

* Der Frequenzbereich reicht von 24 bis 1766 MHz. So weit kommen die Tuner R820T
  und R828D, andere Sticks schaffen weniger. QO-100 geht mit einem üblichen LNB.
* Als Abtastrate gibt es 0,768, 1,344 und 2,304 MS/s. Mehr kam im Test nicht
  vollständig an.
* Die Taktkorrektur schreibt StyXmtr bei jedem Verbinden, denn der Stick vergisst
  sie. Einfache Sticks liegen oft um einige 10 ppm daneben.
* Die HF-Verstärkung springt in den Stufen des Tuners.
* Unter Windows bleibt der Stick nach *Trennen* belegt, bis Sie StyXmtr beenden.
  Erst dann kann ihn ein anderes Programm benutzen.
* Das S-Meter ist ohne Bake nur ein Anhalt. Sein Bezug stammt vom Pluto. Mit
  einem bekannten Signal stellen Sie es unter **Pegel ohne Bake** ein.

Wählen Sie bei einem vorhandenen Pluto das Modell RTL-SDR, hebt StyXmtr dessen
Adresse und Werte auf und holt sie zurück, sobald Sie das Modell zurückstellen.
Die Art bleibt danach auf Empfänger, bis Sie sie wieder ändern.

**Achtung:** Ziehen Sie die Antenne des Sticks ab, wenn Sie mit einem anderen
Gerät in der Nähe senden. Zu viel Leistung zerstört seinen Eingang.

#### Ein Airspy HF+ Discovery als Empfänger

Für Kurzwelle und darunter eignet sich ein Airspy HF+ Discovery. Legen Sie mit
**Neu** ein Radio an und wählen Sie das Modell **Airspy HF+ Discovery**. Auch er
kann nur empfangen und hängt immer am USB. Als Adresse meint `airspyhf:0` den
ersten. Haben Sie mehrere, nehmen Sie die Seriennummer.

StyXmtr spricht ihn über die Bibliothek libairspyhf an. Sie gehört nicht zum
Lieferumfang:

* **Windows**: `airspyhf.dll` (64 Bit) und die DLLs, die mit ihr kommen
  (`libusb-1.0.dll` und `pthreadVC2.dll`), in den Ordner `StyXmtr\AIRSPY` in
  Ihrem Benutzerordner legen.
* **Raspberry Pi und Linux**: das Paket `libairspyhf1`.
* **Mac**: `brew install airspyhf`.

Das ist anders als beim Pluto:

* Er empfängt von 0,5 kHz bis 31 MHz und von 60 bis 260 MHz. Dazwischen und
  darüber geht nichts, auch QO-100 mit einem üblichen LNB nicht.
  Drehen Sie den VFO in die Lücke, springt er auf ihre andere Seite. Eine
  eingetippte Frequenz darin lehnt StyXmtr ab.
* Die Abtastrate ist immer 0,768 MS/s.
* Ab Werk ist er abgeglichen. Ihre Taktkorrektur kommt zum Werkswert dazu, im
  Gerät ändert StyXmtr nichts dauerhaft.
* Die HF-Verstärkung geht in Stufen von 6 dB, die oberste schaltet den
  Vorverstärker ein.
* Bis 30 MHz gilt S9 bei −73 dBm. Der Bezug stammt vom Pluto und ist hier nur
  ein Anhalt. Stellen Sie ihn mit einem bekannten Signal unter **Pegel ohne
  Bake** ein.

Ziehen Sie auch seine Antenne ab, wenn Sie in der Nähe senden.

### 3.2 Die Konfiguration

Gibt es von LogRunner schon eine Konfiguration des Pluto
(`~/LogRunner/plutotrx/AdalmPluto.json`), liest StyXmtr ihre Werte: LNB,
Abtastrate, Verstärkung, Sendeleistung und so weiter. In diese Datei schreibt
StyXmtr nie. Eine eigene Datei geben Sie mit `--config <datei.json>` an.

Ihre eigenen Einstellungen speichert StyXmtr in einer Datei in Ihrem
Benutzerordner: `~/StyXmtr/StyXmtr.ini`, unter Windows
`C:\Users\<Name>\StyXmtr\StyXmtr.ini`. Dort stehen Frequenz, Betriebsart,
Equalizer-Presets, die letzte Verbindung und alles andere, was Sie in StyXmtr
einstellen. Sie können die Datei sichern, auf einen anderen Rechner kopieren
oder zum Zurücksetzen löschen, während StyXmtr geschlossen ist. Bei jedem Start legt StyXmtr daneben eine Sicherung `StyXmtr.ini.bak` an. Gehen Einstellungen verloren, schließen Sie StyXmtr und benennen die Sicherung in `StyXmtr.ini` um. Hat die Datei beim Start weniger als halb so viele Einträge wie die Sicherung, bleibt die alte Sicherung stehen. Die Registry nutzt StyXmtr nicht. Wo alles liegt,
steht unter *Einstellungen > Über*.

### 3.3 Senden freischalten

Senden ist ab Werk freigegeben. Wollen Sie es sperren, etwa zum Vorführen,
starten Sie StyXmtr mit `--no-tx`:

```
styxmtr --no-tx
```

Wie stark StyXmtr höchstens sendet, legen Sie mit der *Höchstleistung* unter
*Einstellungen > Radio* fest (Kapitel 10). Ist der Pluto verbunden,
verbindet StyXmtr nach einer Änderung kurz neu, nie mitten in einer Sendung. Auf
QO-100 gilt: Ihr Signal soll schwächer ankommen als die Bake. Fangen Sie klein
an und tasten Sie sich hoch.


## 4. Das Hauptfenster im Überblick

Links steht der große Wasserfall mit der Frequenzanzeige darunter. Darunter
klappen die Bereiche auf, die Sie gerade brauchen, etwa *Detail* oder
*Audio*. Rechts steht die Seitenleiste mit Instrumenten, Band und Betriebsart,
VFO, Lautstärke und der PTT. Ganz unten sitzt die Statuszeile.

![Das Hauptfenster auf QO-100 im hellen Design. Die Bake ist eingerastet, die Skala steht in S.](images/de/main_qo100.png)

### 4.1 Die Seitenleiste

![Die Seitenleiste mit Instrumenten, Band, VFO, Lautstärke und PTT.](images/de/sidebar.png)

Die Taste **<** rechts oberhalb des Bandscope klappt die Seitenleiste ein. Der Wasserfall nimmt dann die ganze Breite des Fensters ein, und die Taste zeigt **>**. Ein Klick darauf holt die Seitenleiste zurück. StyXmtr merkt sich, ob sie offen ist. Fehlt die Seitenleiste, fehlt auch der PTT-Knopf. Senden können Sie dann weiter mit der Taste ^ und über die übrigen PTT-Wege. Solange die Seitenleiste eingeklappt ist, zeigt StyXmtr oben rechts im Spektrum die Instrumente: beim Empfang die RX-Gruppe, beim Senden die TX-Gruppe, ohne die Statusgruppe. Die Balken folgen den eingestellten Pegelanzeigen (Abschnitt 4.2).

Ganz oben stehen die **Instrumente** (Abschnitt 4.2). Darunter wählen Sie in
vier Listen für Band, Mode, Filter und NR. Sie haben keine Überschrift, jeder
Wert nennt selbst, wozu er gehört: *Band 13cm/3cm*, *Mode USB*,
*Filter FIL 2*, *NR Off*. Ist unter Einstellungen > Radio der
**2R2T-Modus** an und hat Ihr Pluto zwei Ein- und Ausgänge (Firmware `2r2t`),
stehen darüber noch *ANT RX1/RX2* über Band und *ANT TX1/TX2* über Mode
(Abschnitte 5.5 und 7.2). Darunter stehen **Auto notch** und **HW AGC** und dann die **Rauschsperre** (Abschnitt 5.7). Es
folgt ein Feld für
die Frequenz mit der Einheit daneben (Hz, kHz oder MHz): Tippen Sie die
Frequenz ein und drücken Sie die Eingabetaste. Die Tausender dürfen Sie wie in
der großen Anzeige mit Leerzeichen trennen, etwa `10 489 750` in kHz, oder mit Punkten. Hängen Sie
eine Einheit an (`145,5 MHz`, `145500k`), gilt sie statt der Auswahl. Punkt und Komma brauchen Sie nicht: Ergibt die gewählte Einheit keine
Frequenz, die StyXmtr empfängt, nimmt das Feld die passende. `144` wird 144 MHz,
`144300` wird 144,300 MHz, `10489750` wird 10489,750 MHz. Danach kommen die VFO-Tasten mit
RIT, XIT, Auto-VFO und Auto-RIT (Kapitel 6), dann die Tasten **AF-Set 1** und
**AF-Set 2**, darunter die **Lautstärke**, beschriftet mit *AF*, und **MIC**, und
ganz unten AF Mute und Mic Mute.

Ein AF-Set ist ein Paar aus Lautsprecher und Mikrofon, etwa das Headset und
das Tischmikrofon mit den PC-Lautsprechern. Welche Geräte zu welchem Set
gehören, legen Sie unter *Einstellungen > Audio* fest (Kapitel 10). Ein Klick
auf die Taste schaltet sofort um, die Taste des gültigen Sets ist
hervorgehoben. Fahren Sie mit der Maus darüber, nennt sie die Geräte. Mit
dem Set wechseln auch die Lautstärke und alles aus dem Bereich Audio
(Abschnitt 7.3). **MIC** ist die Verstärkung des Mikrofons aus dem Bereich
Audio, hier noch einmal zum schnellen Griff.

Welche Betriebsarten die Liste **Mode** anbietet, legen Sie unter
*Einstellungen > Darstellung* fest (Kapitel 10).

Vier Knöpfe schalten schnell um. **AF Mute** schaltet den Empfangston ab. In
USB-D, LSB-D, CW-D und CW-R-D ist die Taste gesperrt, denn dort bekommt das
Programm den Empfang immer.
**Mic Mute** schaltet das Mikrofon stumm: StyXmtr sendet dann Stille, und die
VOX tastet nicht. **VOX** und **Roger beep** schalten diese beiden Funktionen
ein und aus. Mit VOX gibt es keinen Roger-Peep. **Roger beep** schaltet die
Art ein, die Sie im Bereich Audio zuletzt gewählt haben: Quindar-Ton oder CW-ID.
Die Taste trägt den Namen dieser Art: **Roger beep** beim Quindar-Ton, **CW ID**
bei der CW-ID.

Darüber, unter der Überschrift Transmit, stellt **PWR** die Sendeleistung ein,
auf derselben Skala wie Tune-PWR (Abschnitt 7.1). Daneben steht gleich, wie
viel dBm das ergibt. Was 100 % bedeuten, legt die Höchstleistung unter
*Einstellungen > Radio* fest (Kapitel 10). Schieben Sie PWR ganz nach
rechts, sehen Sie dort die Höchstleistung in dBm. Ändern Sie die Höchstleistung
während einer Sendung, verbindet StyXmtr neu, sobald die Sendung vorbei ist.

Der große Knopf **PTT** schaltet zwischen Empfang und Senden um und leuchtet
beim Senden rot. Unter ihm sitzen die Knöpfe für die Bereiche, in zwei Gruppen
untereinander, jede für sich alphabetisch sortiert. **Panel-Reihe 1**
enthält die Anzeigen Beacon sync, Detail, MM beacon und S-Plot,
**Panel-Reihe 2** alles von Audio bis Voice-Keyer. Ein Klick klappt einen
Bereich auf, ein zweiter wieder zu. In Def#2 und Def#3 stehen die beiden Reihen
stattdessen als Leisten über den Bereichen (Abschnitt 4.5).

Alle Knöpfe und die Werte in den Auswahllisten des Hauptfensters heißen in
jeder Sprache gleich, auf Englisch. Ein Funkfreund mit französischem StyXmtr
sieht also dieselben Knöpfe wie Sie. Überschriften, Beschriftungen, Hinweise
und der Dialog *Einstellungen* bleiben deutsch. Welcher Knopf zu welchem
Bereich gehört, zeigt die Tabelle in Abschnitt 4.4.

Wird das Fenster schmal, rutscht die große Frequenz über die
Wasserfall-Einsteller. So passt alles auch auf einen Bildschirm mit 1280 Pixel
Breite, wenn Sie die Memory-Spalte am linken Rand einklappen. Ausgeklappt braucht
StyXmtr knapp 1600 Pixel.

### 4.2 Instrumente

Die Instrumente stehen in drei Gruppen. **RX** für den Empfang: AF, Pegel, S
und S/N. **TX** für das Senden: ALC, MIC, PO und PTT. **Status** für den Pluto:
Bake, FPGA und RF. Die Überschrift **Instrumente** steht über dem großen
Bandscope, auf der Höhe der ersten Reihe der Speichermarker.

**S** zeigt die Signalstärke. Auf QO-100 eicht StyXmtr sie an der Bake: Die
Bake gilt als S9, gemessen als ihre Leistung, gleichmäßig über ihre 800 Hz
verteilt. Deshalb bleibt S9 ruhig, auch wenn das Bild der Bake im Takt ihrer
Daten pumpt. Ein SSB-Signal so stark wie die Bake zeigt etwa S9, ein Träger
gleicher Leistung deutlich mehr. Stellen Sie die Einheit auf dBm oder dBµV,
setzt StyXmtr die Bake gleich −93 dBm. Diese Werte sind eine Skala, die an der
Bake hängt, kein gemessener Pegel am Eingang. Auf 2 m, 70 cm, 23 cm und 13 cm
gilt S9 = −93 dBm nach IARU Region 1, gemeint ist ein unmodulierter Träger am
Eingang. Den Pegel schätzt StyXmtr dort aus der HF-Verstärkung, mehr dazu
in Kapitel 10. **S/N** ist der Rauschabstand im Filter. Genauer ist es (S+N)/N, also Signal und Rauschen zusammen gegen das Rauschen allein. Auf einer freien Stelle zeigt es deshalb etwa 0 dB. Die Anzeige mittelt über 0,3 s und geht nie unter 0,0 dB, denn ein Wert darunter wäre nur das Schwanken des Rauschens. Nach dem Kalibrieren folgt der Rauschbezug der HF-Verstärkung, Sie dürfen sie also danach noch verstellen. Auch die Filterbreite (FIL 0 bis FIL 3) wirkt mit, denn StyXmtr rechnet den Rauschbezug auf die Rauschbandbreite des gewählten Filters um. Ein schmales Signal wie eine Bake oder ein CW-Träger zeigt deshalb mit engem Filter mehr S/N, genau wie es auch im Ohr deutlicher wird. Vergleichen Sie Werte darum nur, wenn sie mit demselben Filter gemessen sind. Beim Senden zeigen **PO** die Spitzenleistung am Ausgang des Pluto in dBm und
**ALC** die Regelung, die den Sender vor Übersteuerung schützt. PO liegt dabei 6 dB unter der eingestellten Leistung: Bei 0 dBm und Tune mit Sinus zeigt PO −6 dBm. Das ist kein Fehler. Die eingestellte Leistung gilt für Sendedaten bis zum Vollausschlag (0 dBFS). StyXmtr steuert sie aber nur bis −6 dBFS aus und hält so Reserve gegen Übersteuerung. PO rechnet aus der eingestellten Leistung und dem Spitzenwert der Sendedaten und zeigt damit, was der Pluto wirklich abgibt. Ein Leistungsmesser am Ausgang sollte also ebenfalls rund 6 dB weniger zeigen. **RF** und
**FPGA** sind Temperaturen im Pluto in °C. Wird er im Sommer an der Schüssel
heiß, sehen Sie es hier zuerst.

**PTT** zeigt, wie viel Zeit bis zum PTT-Timer bleibt (Abschnitt 10). Beim
Empfang ist der Balken voll, beim Senden schrumpft er nach links. Grün heißt,
mindestens die Hälfte ist noch übrig, gelb weniger als die Hälfte, rot die
letzten 5 Prozent. Steht der PTT-Timer auf 0, fehlt der Balken.

**MIC** zeigt den Pegel von Mikrofon oder Sendeton, **AF** den Empfangston an
der Soundkarte. Bei beiden gilt 0 dB = −18 dBFS. dBFS heißt „Dezibel unter
Vollaussteuerung“: 0 dBFS ist der lauteste Wert, den die Technik darstellen
kann, alles darunter ist negativ. **Pegel** zeigt den Empfangspegel im
Kanalfilter, bevor die Regelung eingreift. **Bake** zeigt mit einem farbigen
Punkt, ob die Bakenkorrektur arbeitet.

Unter Einstellungen > Darstellung wählen Sie, wie die Instrumente erscheinen.
Unter **Instrumente** stehen zwei Haken, die Sie einzeln oder zusammen setzen
können. Ab Werk sind beide aus, dann stehen alle Gruppen ohne Überschrift da.
*Gruppenname* setzt RX, TX und Status links als Überschrift darüber. Bei
*Gruppenwechsel RX/TX* sehen Sie beim Empfang nur RX und beim Senden nur TX,
Status bleibt immer stehen. Der Platz ist dabei so hoch wie die größere der
beiden Gruppen, damit darunter nichts springt. Sind beide Haken gesetzt,
behält die gerade sichtbare Gruppe ihren Namen. **Pegelanzeigen** gilt für alle Balken, auch für das VU-Meter
im Bereich Audio. *Segmente* teilt jeden Balken gleich, in schmale Kästchen von 4 px. *Durchgehend* zeigt die Farbzonen ohne Teilung als Hintergrund, darauf läuft ein einzelner Strich mit dem Pegel mit. *Band* hat denselben Hintergrund, füllt ihn aber von 0 bis zum Pegel hell aus, ohne Lücken. **Trägheit der Pegelanzeigen** beruhigt die
Balken. *Ohne* zeigt jeden Messwert sofort, das ist ab Werk eingestellt.
*Mittel* steigt sofort und fällt in etwa 300 ms, ungefähr wie ein VU-Meter.
*Stark* steigt in etwa 100 ms und fällt in etwa 1,5 s. Die Spitzenanzeige
folgt immer dem echten Wert. PTT, RF und FPGA bleiben ohne Trägheit.

### 4.3 Die Statuszeile

Ganz links steht das Radio, das gerade benutzt wird. Ein Klick darauf öffnet
in den Einstellungen die Seite *Radio*. Ist der Name zu lang, zeigt ihn die
Maus vollständig. Rechts daneben stehen zwei Knöpfe. **Connect** öffnet die
Verbindung, die unter *Radio* eingestellt ist. Steht sie, heißt der Knopf **Disconnect** und
trennt sie wieder. Eine laufende Sendung endet dabei. Daneben öffnet
**Settings** die Einstellungen.

Dann folgt die Verbindung mit einem Punkt: grün heißt offen, gelb heißt
„öffnet gerade“, grau heißt zu. Ein Klick darauf öffnet *Radio*.
Daneben folgen Frequenz und Betriebsart. Solange Sie senden, steht dort ein
rotes **On Air**.

Dann kommt der Datenstrom: die Abtastrate, verlorene Blöcke und Aussetzer im
Ton. Steigen diese Zahlen, stockt etwas zwischen Pluto und Rechner. Es folgen
der Zustand der Bake und Fehlermeldungen. Lehnt StyXmtr das Senden ab, steht
dort auch der Grund, etwa dass die Frequenz auf einer Bake liegt. Ganz rechts
erscheinen *Neue Version*, wenn es eine gibt, und im Vollbild **Exit**.

### 4.4 Die Bereiche

| Bereich | Knopf | Inhalt | Abschnitt |
|---|---|---|---|
| Audio | Audio | Mikrofon, Equalizer, VOX, RX-Mute, Roger-Peep, CW-ID | 7.3 |
| Baken-Sync. | Beacon sync | mittlere Bake, Versatz, Zustand | 8.1 |
| Bandscope | Bandscope | Auflösung, Tempo, Fensterfunktion, Farben, Zoom, Spitzen | 5.3 |
| CW Decoder | CW Decoder | empfangenes CW als Text mitschreiben | 5.9 |
| Detail | Detail | Spektrum und Wasserfall um den VFO und vom Ton | 5.4 |
| Empfang | Receive | HW AGC, HF-Verstärkung, Filter, NR, Notch, FM-Hub | 5.5 |
| FreeDV | FreeDV | RADE V1 und V2 | 7.6 |
| HamDRM | HamDRM | Bilder und kleine Dateien digital senden und empfangen | 7.8 |
| ALT-Modem | ALT-Modem | Bilder und kleine Dateien schneller oder mit weniger Signal austauschen, nur unter StyXmtr | 7.9 |
| Memory | Memory | Speichertasten | 6.4 |
| MM-Bake | MM beacon | Multimedia-Bake | 8.3 |
| Recording | Recording | Empfang aufnehmen, Aufnahmen senden, I/Q aufnehmen und abspielen | 7.7 |
| S-Plot | S-Plot | Verlauf der Signalstärke | 5.6 |
| Senden | Transmit | Leistung, Kompressor, Bandbreite | 7.2 |
| Transkription | Transcription | Empfang mitschreiben und übersetzen | 5.8 |
| Tune | Tune | Abstimmhilfe | 7.1 |
| Voice-Keyer | Voice-Keyer | acht Sprachspeicher | 7.5 |

Baken-Sync., Detail, MM-Bake und S-Plot bilden die **Panel-Reihe 1**, alle
anderen die **Panel-Reihe 2**. Baken-Sync. und MM-Bake erscheinen nur, wenn
StyXmtr auf QO-100 arbeitet, FreeDV nur mit der RADE-Bibliothek. StyXmtr merkt
sich, welche Bereiche offen waren.

### 4.5 Zwei Grundformen

Unter *Einstellungen > Darstellung* wählen Sie, wie die Bereiche unter dem
Wasserfall angeordnet sind. Def#1 hat die eine Grundform, Def#2 und Def#3 die andere. Ein eigenes Layout übernimmt die Grundform des Layouts, aus dem Sie es gespeichert haben.

In **Def#1** stehen alle Bereiche untereinander, und das ganze Fenster
rollt. Jeder Knopf unter PTT schaltet seinen Bereich für sich
ein und aus, beliebig viele zugleich.

Def#2 ist bei einer neuen Installation die Vorgabe. **Def#2** und **Def#3**
teilen die Fläche unter dem Wasserfall in zwei Teile:

* **Oben Panel-Reihe 1, die Anzeigen:** Baken-Sync., Detail, MM-Bake und S-Plot. Ab Werk ist davon immer nur eine zu sehen. Ein Klick auf einen anderen Knopf wechselt die Anzeige, ein zweiter Klick auf denselben schließt sie. Alle vier sind dann gleich hoch, damit beim Wechseln nichts springt. Ohne den Haken bei **Panel-Reihe 1: Nur ein Panel zugleich** stehen mehrere Anzeigen untereinander, jede so hoch, wie ihr Inhalt es braucht.
* **Darunter Panel-Reihe 2, die Bedienung:** ALT-Modem, Audio, Bandscope, CW Decoder, Empfang, FreeDV, HamDRM, Memory, Recording,
  Senden, Transcription, Tune, User-Btn und Voice-Keyer, beliebig viele zugleich (oder nur einer, siehe
  **Nur ein Panel zugleich** in Kapitel 10). Dieser Teil füllt
  den Rest des Fensters und rollt für sich. Seine Knopfleiste bleibt dabei
  stehen. Jeder Bereich darin ist nur so hoch, wie sein Inhalt es braucht.

In Def#2 und Def#3 sitzen die Knöpfe nicht unter PTT, sondern als Leiste direkt über
dem jeweiligen Teil. So bleiben
Wasserfall und Anzeige stehen, während Sie in der Bedienung blättern.

Ist das Fenster dafür zu niedrig, wächst es von selbst. Öffnen Sie oben eine
Anzeige, zieht StyXmtr das Fenster so weit nach unten, dass die Anzeige, die
Knopfleiste der Panel-Reihe 2 und ein Stück der Bedienung darunter
hineinpassen. Öffnen Sie unten einen Bereich, wird das Fenster so hoch, dass
er ganz zu sehen ist. Mehr als die Bildschirmhöhe nimmt es sich nicht, und
beim Schließen wird es nicht wieder kleiner. Maximiert oder im Vollbild
bleibt die Größe, wie sie ist.


## 5. Empfangen

### 5.1 Der große Wasserfall

Oben zeigt die Kurve das Spektrum, darunter läuft der Wasserfall.

Ein Klick stimmt auf diese Frequenz ab, die rote Linie zeigt die
Empfangsfrequenz. Das Mausrad bewegt den VFO um einen Schritt. Das klappt auch
mit Magic Mouse und Trackpad: eine Raste, ein Schritt.

Die rote Linie können Sie auch **ziehen**. Über ihr wird der Mauszeiger zum
waagerechten Doppelpfeil. Halten Sie die linke Maustaste gedrückt, dann folgt die
Linie dem Zeiger, bis Sie loslassen, und der Ton geht mit. Die Frequenz rastet
dabei auf den Abstimmschritt, also auf die unterstrichene Stelle der großen
Frequenzanzeige. Ohne Zoom überstreicht jeder Pixel einige Hundert Hertz. Für
die letzten Hertz zoomen Sie hinein oder nehmen das Mausrad.

Im Modus CENT lässt sich die Linie nicht ziehen, denn dort wandert das Bild mit
dem VFO. Auch beim Senden und in RADE bleibt sie fest. Beginnt eine Sendung
mitten im Ziehen, bleibt der VFO dort stehen, wo er gerade ist.

Über dem Wasserfall stehen in einem Streifen die DX-Spots aus der
Multimedia-Bake und Ihre belegten Speichertasten, jeweils über ihrer Frequenz.
Von jeder Beschriftung führt eine gestrichelte Linie senkrecht in den
Wasserfall, auch von der Marke *FreeDV* (Abschnitt 7.6).
Wie viele Zeilen dieser Streifen hat, stellen Sie unter
*Einstellungen > Darstellung* ein.

Unter dem Wasserfall zeigt ein farbiger Streifen den **Bandplan**: auf QO-100
den des Schmalbandtransponders, auf 2 m, 70 cm, 23 cm und 13 cm den
DARC-Bandplan der IARU Region 1. Er zeigt, wo CW, SSB, Digital, Baken, FM,
Relais und Satelliten liegen.

**Mode Follow Bandplan** unter *Einstellungen > Darstellung* stellt die Betriebsart
passend zum Bandplan ein. Ab Werk ist der Haken aus. Setzen Sie ihn, wechselt StyXmtr, sobald
der VFO in einem anderen Abschnitt zur Ruhe kommt:

| Abschnitt | Betriebsart |
|---|---|
| CW und Baken | CW |
| Digital auf QO-100, MGM auf 2 m | USB-D |
| SSB | USB |
| FM und Relais, dazu DIGI auf 2 m (Packet Radio und APRS) | N-FM |
| MIX, SAT, ATV, DATV, LINK/DV, auf QO-100 die mittlere und die obere Bake | bleibt, wie sie ist |

Wählen Sie danach von Hand eine andere Betriebsart, gilt sie bis zum nächsten Abschnitt.
Was ohnehin passt, bleibt auch stehen, zum Beispiel CW-R im CW-Bereich oder RADE V2 im
Digitalbereich. Speichertasten, Memory-Receiver und Frequenzlabels bringen ihre eigene
Betriebsart mit, die hat Vorrang. Dasselbe gilt für WSJT-X und andere Programme, die in
einer Datenbetriebsart über rigctld oder TCI abstimmen. Solange Sie senden, wechselt
nichts. Auf Bändern ohne Bandplan-Streifen, etwa auf Kurzwelle, tut der Haken nichts.

Über dem Wasserfall stehen außerdem grüne Marken, die Frequenzlabels.
Ab Werk sind es fünf auf QO-100: **WSJT-X** auf 10489,540 MHz, **FreeDV** auf
10489,640 MHz, **HamDRM** auf 10489,630 MHz, **BC** für Broadcast auf
10489,855 MHz und **EM** für Emergency, also Notfunk, auf 10489,860 MHz. Fahren
Sie mit der Maus darüber, zeigt StyXmtr die Frequenz und die Beschreibung. Ein
Klick stimmt dorthin ab und stellt auch Mode, Filter und NR ein. Ab Werk
schalten WSJT-X und HamDRM auf USB-D, FreeDV auf RADE V2, BC und EM auf USB mit
FIL 1 und NR OM-LSA. Welche Marken zu sehen sind, stellen Sie unter
*Einstellungen > Frequenzlabels* ein, dort tragen Sie auch eigene ein
(Abschnitt 10).

Ist die Bake eingerastet, sendet StyXmtr nirgends zwischen 10489,745 und
10489,755 MHz. Dieser Bereich gehört der mittleren Bake. Stimmen Sie dort hin
und drücken die PTT, lehnt StyXmtr ab und nennt in der Statuszeile den Grund.
Vor dem Einrasten ist nur die Bake selbst gesperrt.

Der Wasserfall bleibt auch im hellen Farbdesign dunkel. Auf hellem Grund
verschwinden schwache Signale.

### 5.2 Ausschnitt und Farben

Unter dem Wasserfall stellen Sie ein, was er zeigt. Im **Modus FIX** zeigt er
einen festen Ausschnitt, den Sie mit *Edge 1* bis *Edge 7* wählen. Auf einem
direkten Band zeigt FIX das ganze Fenster, das der Pluto gerade abtastet. Im
**Modus CENT** wandert der Ausschnitt mit dem VFO mit. Wie breit er ist,
wählen Sie unter *Span*, von ±2,5 kHz bis ±1 MHz. Angeboten wird nur, was die
**Abtastrate** zulässt: bei 0,768 MS/s bis ±250 kHz, bei 1,344 MS/s bis
±500 kHz, bei 2,304 MS/s bis ±750 kHz und bei 3,072 MS/s bis ±1 MHz. Senken Sie
die Rate, nimmt StyXmtr die breiteste Spanne, die noch passt, und kehrt mit der
höheren Rate zu Ihrer Wahl zurück.

Im Modus FIX können Sie außerdem **hineinzoomen**, in der Liste *Modus*:
*FIX x2* bis *FIX x16* schalten FIX mit dieser Zoomstufe ein, *FIX (fixed edges)*
allein steht für 1x. Angeboten wird nur, was einen Ausschnitt von mindestens
5 kHz übrig lässt. Das Bandscope zeigt dann nur einen Teil des festen
Ausschnitts, bei *4x* also ein Viertel. Unten im Bandscope, direkt über dem
Bandplan, erscheint eine waagerechte Leiste. Ihr Griff zeigt, welchen Teil Sie
gerade sehen. Ziehen Sie ihn, klicken Sie neben ihn oder drehen Sie das Mausrad
über der Leiste, dann wandert der Ausschnitt. Ein Doppelklick auf die Leiste
holt den Ausschnitt zum VFO zurück. Solange Sie den Griff ziehen, rechnet StyXmtr
das Bild grob (*coarse*), damit es schneller folgt. Lassen Sie los, gilt wieder
Ihre Auflösung. Bei einer neuen Zoomstufe beginnt der Wasserfall von vorn.

In CENT und im Zoom zeigt das Bandscope auch den Empfangsfilter, so wie die
Detailansicht: eine helle Fläche mit zwei rot gestrichelten Kanten. Bei FIX 1x
steht dort nur die VFO-Linie, denn der Filter wäre nur wenige Pixel breit.

![Zoom 8x auf QO-100. Die Leiste unten im Bandscope zeigt, wo der Ausschnitt liegt. Der VFO steht rechts außerhalb, darauf zeigt der Pfeil am Rand.](images/de/main_zoom.png)

Das Mausrad über dem Bandscope stimmt weiter den VFO ab. Der VFO darf dabei aus
dem Ausschnitt laufen, der Ausschnitt folgt ihm nicht. Ein Pfeil am linken oder
rechten Rand zeigt dann, auf welcher Seite der VFO liegt. Auf eine Frequenz im
Ausschnitt stimmen Sie wie gewohnt mit einem Klick ins Bild ab.

Anders bei den VFO-Tasten *VFO A*, *VFO B*, *A = B*, *B = A* und *A ⇄ B*: Sie
springen auf eine andere Frequenz. Liegt die außerhalb des Ausschnitts, springt
der Ausschnitt mit und stellt den VFO in die Mitte, so weit die Kanten es
zulassen. Liegt sie im Ausschnitt, bleibt er, wo er ist. Genauso verhalten sich
die Speichertasten *M1*, *M2* und so weiter, auch wenn Sie sie über MIDI oder
rigctld abrufen.

Mit dem Zoom wird auch die Auflösung feiner. StyXmtr rechnet das Spektrum für
den Ausschnitt neu, bei *16x* liegen die Frequenzpunkte sechzehnmal enger. So
trennen Sie Signale, die ohne Zoom zu einem Strich verschmelzen. Weil jeder
Punkt weniger Bandbreite abdeckt, fängt er auch weniger Rauschen ein, bei *16x* etwa
12 dB weniger. StyXmtr gleicht das aus: Das Rauschen bleibt beim Zoomen auf
seiner Höhe, die S-Skala rückt mit. Ein Signal steht so weiter auf seinem S-Wert
und hebt sich deutlicher vom Rauschen ab. Der *Ref.-Pegel* behält dabei Ihren
Wert.

**Ref.-Pegel** und **Umfang** steuern die Farben. Der Ref.-Pegel legt fest, ab
wo es hell wird, der Umfang, über wie viele dB sich die Farbskala spannt. Das
funktioniert wie Helligkeit und Kontrast an einem Bildschirm.

Die **S9-Linie** im Spektrum lässt sich mit der Maus greifen. Über ihr wird
der Zeiger zum senkrechten Doppelpfeil. Ziehen Sie die Linie nach oben,
spreizt sich die Anzeige: Der untere Rand mit dem Rauschen bleibt stehen, und
der Bereich zwischen Rauschen und S9 bekommt mehr Höhe. Nach unten gezogen
staucht sie wieder. StyXmtr stellt dabei Ref.-Pegel und Umfang so ein, dass S9
unter dem Zeiger liegt, die beiden Regler laufen mit. Mit gedrückter
Umschalttaste verschieben Sie die Skala nur, der Umfang bleibt. Ein Doppelklick
auf die Linie setzt beide auf 0 dB und 60 dB zurück. Ein Klick auf die Linie
stimmt nicht ab. Steht einer der Regler am Anschlag, bleibt die Linie stehen.
Der Ref.-Pegel reicht von −20 bis +40 dB, oben so weit wie in Detail. So lässt sich S9 aus der
Grundeinstellung bis an den oberen Rand ziehen.
Die Linie gibt es nur mit der Einheit S, dBm oder dBµV und einem Bezug für S9
(siehe *Unit* in 5.3). Bei dBm und dBµV ist es die gelbe Linie bei −93 dBm
oder 14 dBµV. Den Umfang stellen Sie in Schritten von 1 dB ein.

### 5.3 Bereich Bandscope

![Der Bereich Bandscope.](images/de/rig_scope.png)

Jede Auswahl nennt ihren Namen vor dem Wert, etwa *Resolution coarse*. Die Auswahlen stehen in drei Gruppen. Unter **Bandscope** steht, was für Spektrum und Wasserfall zugleich gilt (*Window* und *Colors*). Unter **Wasserfall** stehen *Speed* und *Levels*. Unter **Spektrum** stehen drei Spalten: *Resolution* und *Smoothing*, daneben *Peak*, *Peak label* und *Unit*, rechts *Max hold* mit dem Haken darunter.

**Resolution** (Auflösung) reicht von *coarse* bis *very fine*. Feiner trennt Signale, die eng
beieinanderliegen, braucht aber mehr Rechenzeit. **Speed** stellt ein, wie
schnell der Wasserfall läuft (*fast*, *medium*, *slow*).

**Levels** legt fest, wie der Wasserfall seine Farben verteilt. Mit *Auto* sucht er sie selbst: Das Rauschen bleibt im dunklen unteren Teil der Farbskala und behält seine feinen Abstufungen, Signale werden hell. Mit *Ref/Range* nimmt er Ref.-Pegel und Umfang wie das Spektrum, so wie SDR# es macht. Dann stellst du mit diesen beiden Reglern auch den Wasserfall ein. *Levels* gilt genauso für die Wasserfälle in *Detail*, um den VFO und für den Ton. Mit *Ref/Range* richten sie sich dort nach den eigenen Reglern Ref.-Pegel und Umfang der Detailansicht.

**Window** wählt die Fensterfunktion für die Spektrumberechnung: Hann,
Blackman-Harris, Youssef-Touil oder Kaiser-Bessel. Man kann sie sich wie
verschiedene Brillengläser vorstellen. Die eine zeigt Signale schärfer, die
andere lässt starke Signale weniger in die Nachbarschaft ausstrahlen. Hann
passt fast immer.

**Colors** wählt das Farbschema für alle Anzeigen auf einmal: Bandscope,
Detail, NF, MM-Bake und S-Plot. *StyXmtr Def#1*, *StyXmtr Def#2* und *StyXmtr Def#3* gehen von Nachtblau über
Türkis und Gelb zu fast Weiß, die Kurve ist gelb. Sie unterscheiden sich nur in
der Fläche unter der Spektrumkurve: Def#1 zeichnet nur die Linie, Def#2 füllt
gleichmäßig, Def#3 mit Verlauf. Ab Werk ist Def#1 eingestellt. *Spectravue* stammt von der gleichnamigen SDR-Software und läuft von Schwarz über Blau, Türkis und Grün zu Gelb, Rot und Pink. Auch hier sind die Kurven orange. Das Umschalten färbt auch das um, was schon im Wasserfall steht.

Dazu bringt StyXmtr zehn Farbschemata als Dateien mit: die Wasserfall-Paletten,
die Alexandru Csete für SatNOGS zusammengestellt hat (Black-white, Blue-white,
Current, Glow, Linrad, Nature, RGB1, RGB2 und SDR#) und *WebSDR* mit den Farben der WebSDR-Seiten, von Schwarz über Blau, Violett und Orange nach Gelb und Weiß. Beim ersten Start legt StyXmtr sie im
Ordner für eigene Farbschemata an. Dort ändern, benennen oder löschen Sie sie wie
Ihre eigenen. Was Sie löschen, kommt nicht wieder. Heißt eines Ihrer Schemata
schon genauso, bleibt Ihres unangetastet.

Jedes Farbschema legt auch fest, wie StyXmtr die Fläche unter der Spektrumkurve
zeichnet. Bei einem eigenen Schema wählen Sie das unter *Einstellungen >
Farbschemata* bei **Fläche** und sichern es mit *Speichern*, wie die Farben.
*Verlauf* zeichnet in der Farbe der Kurve, am Rauschboden kräftig, zum unteren
Rand hin blass. So zeichnen auch StyXmtr Def#3 und Spectravue. *Gleichmäßig* füllt
die Fläche überall gleich kräftig. *Nur Linie* lässt die Fläche weg und zeichnet
nur die Kurve. Das gilt für das Bandscope und die Detailansicht. Wollen Sie ein
eingebautes Schema mit einer anderen Fläche, legen Sie mit *Neu* eine Kopie an.
In der Datei des Schemas steht die Wahl als `"fill"` mit `gradient`, `solid`
oder `line`. Fehlt das Feld, etwa bei einem Farbschema aus SDR++, gilt Verlauf.

**Peak** markiert die 3, 5 oder 7 stärksten Signale. Unter **Peak label**
wählen Sie, was an den Markierungen steht: ein Symbol, der Pegel oder die
Frequenz. **Unit** stellt die Skala auf S, dBm oder dBµV. Auf QO-100 geht
das erst mit eingerasteter Bake, denn sie liefert den Bezug für S9. Auf 2 m,
70 cm, 23 cm und 13 cm gilt S9 = −93 dBm, dort ist die Einheit immer wählbar.

**Max hold** hält wie beim IC-7300 im Spektrum je Frequenz den höchsten
Pegel fest, als dünne weiße Linie über der Kurve. So sehen Sie auch ein Signal,
das nur kurz auftaucht. Wählbar sind *Off*, *3 s*, *10 s*, *30 s* und *Permanent*.
Nach der Haltezeit springt die Linie an dieser Stelle auf den jetzigen Pegel,
bei *Permanent* bleibt sie stehen. Wählen Sie den Wert noch einmal, beginnt die
Linie von vorn. Das passiert auch, wenn Sie Ausschnitt, *Ref.-Pegel* oder
*Umfang* ändern.

Darunter steht der Haken **Max Hold geglättet**. Ohne Haken hält Max hold die
Spitzen der ungeglätteten Bilder fest. So bleibt auch ein kurzes Signal
stehen, das die Glättung aus der Kurve nimmt. Die Linie liegt deshalb oft
deutlich über der Kurve. Mit Haken übernimmt Max hold die Glättung aus
*Smoothing*, die Linie liegt dann nah an der Kurve. Ab Werk
ist der Haken aus. Ohne Max hold ist er gesperrt.

**Smoothing** glättet die Spektrumkurve in vier Stufen: *Off*, *low*, *medium*
und *high*. Sie mischt jedes Bild mit den vorigen: Der Rauschboden wird ruhig,
ein neues Signal steht trotzdem sofort da. Das gilt nur für die Kurve, nicht
für den Wasserfall, aber für jedes Spektrum, auch das in der Detailansicht.
Im großen Bandscope wirkt jede Stufe bei jeder Abtastrate gleich stark. Es
liefert immer gleich viele Bilder pro Sekunde, bei 1,344 MS/s mittelt jedes
Bild dafür über mehr FFTs. Auch der Wasserfall läuft deshalb bei jeder
Abtastrate gleich schnell.
Die Höhe des Wasserfalls stellen Sie unter *Einstellungen > Darstellung* ein.

### 5.4 Bereich Detail

Die Detailansicht hat zwei Hälften, eine Art Lupe. Links sehen Sie die
Umgebung des VFO, einige kHz nach beiden Seiten. Rechts sehen Sie den
Empfangston selbst, also das, was aus dem Lautsprecher kommt. Jede Hälfte
zeigt Spektrum und Wasserfall, rechts auf Wunsch auch die Wellenform. Darunter
wählen Sie, was zu sehen ist (*All*, *Spectrum*, *Waterfall*,
*Spectrogram*, *Waveform*), sowie Span, Ref.-Pegel und Umfang. Ein Klick links stimmt den
VFO auf diese Stelle ab. Die rote VFO-Linie in der Mitte können Sie auch ziehen
wie im großen Wasserfall (5.1), mit demselben Abstimmschritt. Das Bild bleibt
dabei stehen, die Linie wandert mit dem Filter hindurch. An einem Rand kann es
solange leer sein. Lassen Sie los, steht der VFO wieder in der Mitte. Wie im großen Wasserfall zeigt links eine rote Linie
die Empfangsfrequenz. Zwei rot gestrichelte Linien markieren Anfang und Ende
des gewählten Filters (FIL 0 bis FIL 3), der Bereich dazwischen ist leicht
aufgehellt. Der große Wasserfall zeigt nur die VFO-Linie.

Steht die rechte Hälfte auf *Spectrum*, zeigt eine gestrichelte Linie im Farbton der senkrechten Linien im Bandscope
1 kHz an. So schätzen Sie die Tonhöhe auf einen Blick ab, etwa beim
Einpfeifen auf eine Bake. In den anderen Ansichten fehlt die Linie.

Stellen Sie den Span klein, wird die Anzeige feiner. StyXmtr rechnet dann
nur den gezeigten Ausschnitt und tastet ihn dichter ab, bis zu viermal so
fein wie sonst (rund 3 Hz statt 11,7 Hz je Punkt). So trennen Sie zwei Töne,
die nur wenige Hertz auseinanderliegen. Dafür reagiert das Bild etwas träger,
bei der feinsten Stufe deckt eine Zeile rund 0,3 s ab. Ein Ton steht dabei
höher über dem Rauschen, weil sich das Rauschen auf mehr Punkte verteilt.

In WFM zeigt die linke Hälfte den ganzen Rundfunksender, bis ±100 kHz um den
VFO. Die rechte reicht bis 20 kHz, so sehen Sie auch den Pilotton bei 19 kHz.
Für WFM merkt sich StyXmtr eigene Span-Werte, die anderen Betriebsarten
behalten ihre.

Rechts gibt es zusätzlich *Spectrogram*. Dann zeigt die Hälfte den
Empfangston als Spektrogramm: die Frequenz senkrecht, unten 0 Hz, oben die
Span. Die Zeit läuft waagerecht, die neueste Spalte steht links und wandert
nach rechts. Links lesen Sie die Frequenz ab, unten die Sekunden. Ein
durchgehender Pfeifton wird so zur waagerechten Linie.

Auch *Waveform* läuft von links nach rechts: Das Neueste steht links, die
Achse darunter zählt von 0 aus in Millisekunden zurück.

### 5.5 Bereich Empfang

![Der Bereich Empfang.](images/de/rig_rx.png)

**HW AGC** ist die automatische Verstärkungsregelung im Pluto. Sie wählen *HW AGC Off*, *HW AGC Slow* oder
*HW AGC Fast*. Auch **Filter** und **NR** tragen ihren Namen im Wert. Ist sie aus, gilt die feste **HF-Verstärkung** von 0 bis 70 dB.

**DSP AGC** ist die zweite Regelung. Sie arbeitet im Rechner hinter dem Filter und hält den Ton
gleich laut. Die Auswahl steht unter der HF-Verstärkung, darunter der Regler **DSP-Verstärkung**. Bei
*DSP AGC Auto* regelt StyXmtr selbst, und der Regler zeigt die gerade benutzte Verstärkung. Wählen
Sie *DSP AGC Off*, gilt die feste Verstärkung, die Sie am Regler
einstellen, von -20 bis 60 dB. StyXmtr fängt dabei mit dem Wert an, den die Regelung zuletzt
hatte, der Ton springt also nicht. Bei Off bleiben laute Signale laut und leise leise. Kommt viel
mehr Pegel an, begrenzt StyXmtr den Ton, und er klingt verzerrt. Stellen Sie die Verstärkung dann
niedriger ein. In FM, WFM, RADE und RADE V2 gibt es nichts zu wählen, die Auswahl ist dort grau. Die
Memory-Receiver regeln immer selbst. StyXmtr merkt sich die Einstellung für jedes Radio.

**Filter** wählt eine von vier Filterbreiten je Betriebsart (FIL 0 bis FIL 3).
Mit **Filterbreite** passen
Sie das gewählte Filter an: in SSB und CW von 100 bis 3500 Hz, in AM und FM
von 2 bis 20 kHz.

**NR** schaltet die Rauschminderung ein. Das Verfahren heißt OM-LSA. Es lernt,
wie das gleichbleibende Rauschen klingt, und zieht es heraus, ähnlich wie Ihr
Ohr nach einer Weile das Summen eines Lüfters überhört. **NR-Level** bestimmt,
wie kräftig sie arbeitet. In RADE und den Datenarten bleibt sie aus, weil sie
dort das Signal verfälschen würde.

**ANT RX** steht in der Seitenleiste über Band und erscheint nur, wenn der
2R2T-Modus an ist (*Einstellungen > Radio*, Kapitel 10) und Ihr Pluto
zwei Empfangseingänge liefert. Dafür muss seine Firmware auf `2r2t` stehen (`fw_setenv mode 2r2t`, dann neu
starten), wie es beim Pluto Plus oft schon ab Werk ist. Sie wählen *ANT RX1*
oder *ANT RX2*. StyXmtr merkt sich die Wahl für jedes Band. Hängt das LNB an
RX1 und die 2-m-Antenne an RX2, schaltet der Empfang beim Bandwechsel von
selbst um. Über das Netz läuft immer nur ein Eingang, die Datenmenge bleibt
also gleich. Beim Umschalten fehlen rund 20 ms Empfang. Den Sender wählen
Sie getrennt davon mit ANT TX daneben (Abschnitt 7.2).

**Auto notch** (in der Seitenleiste) sucht Pfeiftöne, etwa einen Träger mitten im Gespräch, und
schneidet sie selbsttätig heraus.

**FM-Hub** gilt für Empfang und Senden in N-FM. Wählen Sie *±2,5 kHz* für
das 12,5-kHz-Raster, wie es der DARC-Bandplan vorsieht, oder *±5 kHz* für
Geräte im 25-kHz-Raster. Klingt eine Gegenstation verzerrt oder sehr leise,
passt der Hub oft nicht zusammen.

### 5.6 Bereich S-Plot

Der Plot zeigt die Signalstärke der letzten 1, 5, 15 oder 60 Minuten, einen Wert
je Sekunde. So erkennen Sie etwa, ob eine Gegenstation langsam schwächer wird.
Die Einheit wählen Sie wie beim Wasserfall (S, dBm, dBµV), dazu gibt es *S/N*
und *Beacon S/N*. Rechts stehen der aktuelle Wert sowie Höchst-, Mittel- und Tiefstwert des
Zeitraums. Für S, dBm und dBµV braucht der Plot die eingerastete Bake als Bezug.
Kurve und Fläche sehen aus wie das Spektrum im Bandscope, in dem Farbschema, das
dort unter *Colors* eingestellt ist.

**S/N** zeigt den Verlauf des S/N, das auch bei den Instrumenten steht
(Abschnitt 4.2): wie weit das Signal am VFO über dem Rauschen liegt, in dB. Eine
eingerastete Bake braucht es dafür nicht.

Unter der Einheit steht **Glätten**. Mit Haken wird die Kurve ruhiger, denn jeder
Punkt zeigt dann den Mittelwert der letzten Sekunden. Wie viele, hängt vom
Zeitraum ab: 5 s bei 1 min, 10 s bei 5 min, 30 s bei 15 min und 60 s bei 60 min.
Der rechte Rand bleibt dabei die Gegenwart. Die Werte rechts neben dem Plot
glättet StyXmtr nicht, echte Spitzen und Einbrüche sehen Sie dort weiterhin.

**Beacon S/N** hilft beim Ausrichten der Schüssel. Die Signalstärke taugt dafür
nicht, denn die Bake ist der Bezug für S9: Steht der VFO auf ihr, zeigt der Plot
immer ungefähr S9. Mit *Beacon S/N* sehen Sie stattdessen in dB, wie weit die
Bake über dem Rauschen daneben liegt. Darin steckt das Rauschen von LNB und
Transponder, eine Kalibrierung brauchen Sie nicht. Eingerastet muss die Bake
auch nicht sein. StyXmtr muss sie nur gefunden haben, bis dahin steht dort ein
Strich. Die Überschrift nennt die Bake, die gemessen wird. Ab Werk ist das die
mittlere.

Drehen Sie die Schüssel in kleinen Schritten und warten Sie nach jedem Schritt
etwa eine Sekunde, so oft kommt ein neuer Wert. Es zählt nur, ob die Kurve
steigt oder fällt. Die Zahl selbst liegt höher als das S/N bei den Instrumenten
(Abschnitt 4.2), weil StyXmtr dafür einen sehr schmalen Ausschnitt um die Bake misst. Werte
verschiedener Baken lassen sich nicht vergleichen. StyXmtr zeichnet alle
Einheiten zugleich auf. Wechseln Sie die Einheit, steht der bisherige Verlauf
sofort da.

### 5.7 Lautstärke und Rauschsperre

**Lautstärke** (in der Seitenleiste *AF*) reicht von 0 bis 200 %. In USB-D, LSB-D, CW-D und CW-R-D endet der Regler bei 100 %, denn darüber würde der Begrenzer die Datensignale untereinander mischen. RADE und RADE2 gehen bis 200 %, weil dort die fertig decodierte Sprache durch den Begrenzer läuft. Die **Rauschsperre** (Squelch) hält den
Lautsprecher still, solange nur Rauschen kommt. Links steht die Auswahl, rechts
daneben die **Schwelle**:

* **SQL-Off**: Die Rauschsperre ist aus, Sie hören alles.
* **SQL-Level**: Sie öffnet, sobald das Signal über der Schwelle liegt.
* **SQL-Level&Voice**: Sie öffnet nur, wenn das Signal über der Schwelle liegt
  und jemand spricht. Ein Träger oder Rauschen bleibt stumm.

Ist die Rauschsperre an, ist die Auswahl farbig hinterlegt. Die Schwelle (0 bis
100 %) sagt bei beiden, wie deutlich das Signal sein muss. Bei SQL-Level&Voice
heißt 0 %: Nur die Spracherkennung zählt.

### 5.8 Bereich Transcription

Transcription schreibt mit, was gesprochen wird, und zeigt es in einem eigenen
Fenster. Auf Wunsch steht unter jeder Zeile die Übersetzung ins Deutsche oder
Englische. So können Sie einem QSO auf Französisch oder Italienisch folgen,
ohne die Sprache zu können.

**Hinweis:** Transcription ist experimentell. Der Text kann falsch sein,
besonders bei schwachen Signalen und bei Rufzeichen. Die Übersetzung macht eine
Maschine, und die verfehlt manchmal den Sinn. Rechnen Sie außerdem damit, dass
sich Verhalten und Bedienung in kommenden Versionen ändern.

Gedacht ist die Funktion für QO-100. Sie gibt es in beiden Layouts, aber
nicht auf dem Raspberry Pi. Dort reicht die Rechenleistung nicht: Selbst das
kleine Modell kommt kaum mit, und der Pi drosselt sich dabei vor Wärme. Der
Bereich zeigt auf dem Pi deshalb nur einen Hinweis. Der Bereich
hat oben die Taste und drei Auswahlen:

* **Transcription** schaltet die Erkennung ein und öffnet das Fenster. Ein
  zweiter Klick schaltet beides aus, ebenso das Schließen des Fensters.
* **Modell**: *Turbo* erkennt am besten, auch Dialekt. *Small* ist kleiner und
  rechnet schneller, macht aber mehr Fehler. Ab Werk steht Turbo.
* **Sprache**: Lassen Sie hier *Auto* stehen. Dann erkennt StyXmtr bei jedem
  Durchgang selbst, welche Sprache gesprochen wird. Stellen Sie eine Sprache
  fest ein und es kommt eine andere, übersetzt das Modell heimlich, und zwar
  schlecht.
* **Übersetzen**: *Off*, *German* oder *English*. Steht der Text schon in der
  Zielsprache, bleibt die Übersetzung weg.

Darunter folgen die Taste **Save text** und das Kästchen **Own TX** (siehe unten). Ist Save text an, schreibt StyXmtr jede Zeile
sofort in eine Textdatei im Ordner der Aufnahmen. Sie heißt wie eine Aufnahme,
endet aber auf `.txt`, etwa `20261213_092600UTC_10489850kHz.txt`. Daneben
steht, was gerade passiert: *Modell wird geladen …*, später etwa
*läuft · 0,65 × Echtzeit · Sprache: German*. Die Zahl sagt, wie viel Zeit
StyXmtr für eine Sekunde Ton braucht. Steht sie über 1 oder meldet die Zeile
*kommt nicht nach*, wählen Sie Small.

![Das Fenster Transkription. Unter jeder Zeile steht die Übersetzung, Rufzeichen sind fett.](images/de/transcription.png)

**Das Fenster** zeigt je Durchgang eine Zeile: Uhrzeit in UTC, Frequenz in kHz,
die erkannte Sprache und den Text. Die neueste Zeile steht unten. Rufzeichen
sind fett, auch wenn sie buchstabiert wurden: Aus „Delta Lima eins Echo Golf
Lima“ wird DL1EGL. QTH-Kenner ebenso:
„Juliet Oscar 31 India Echo“ wird JO31IE. Die Übersetzung steht in der Zeile darunter, etwas heller.
Wechseln Sie die Frequenz um mehr als 1 kHz, trennt eine Linie mit der neuen
Frequenz die Zeilen. **Copy** legt alles als Text in die Zwischenablage,
**Clear** leert das Fenster.

Ihre eigene Sendung schreibt StyXmtr ab Werk nicht mit. Solange die PTT
gedrückt ist, ruht die Erkennung. Auf QO-100 hören Sie sich aber selbst vom
Satelliten zurück. Setzen Sie den Haken bei **Own TX**, schreibt StyXmtr auch Ihren
Durchgang mit, so wie er vom Satelliten kommt. Diese Zeilen tragen *TX* vor
der Sprache, etwa *TX DE*. So sehen Sie, wie gut man Sie versteht. Auf den
anderen Bändern kommt beim Senden nichts zurück, dort bleibt die Taste ohne
Wirkung.

**Die Modelle laden.** Die Modelle sind zu groß für den Installer. Beim ersten
Einschalten fragt der Bereich deshalb nach. Er nennt, wie viele MB fehlen,
woher sie kommen und in welchen Ordner sie gehen. Mit **Download** lädt
StyXmtr sie, ein Balken zeigt den Fortschritt, und **Cancel** bricht ab. Danach
öffnet sich das Fenster. Wählen Sie zum ersten Mal eine Übersetzung, fragt der
Bereich genauso. Die Größen:

| Was | Größe | Quelle |
|---|---|---|
| Modell Turbo | 575 MB | huggingface.co |
| Modell Small | 191 MB | huggingface.co |
| Übersetzung ins Deutsche | 717 MB | github.com |
| Übersetzung ins Englische | 753 MB | github.com |

Die Modelle liegen danach im Ordner `StyXmtr/Modelle` in Ihrem Benutzerordner.
StyXmtr prüft jede Datei mit einer Prüfsumme, bevor es sie benutzt. Das Laden
ist das einzige Mal, dass Transcription ins Internet geht. Erkennung und
Übersetzung rechnet Ihr Rechner selbst, nichts davon verlässt ihn.

Übersetzen kann StyXmtr aus dem Deutschen, Englischen, Französischen,
Italienischen, Spanischen und Niederländischen. Ins Deutsche geht es bei
Niederländisch über das Englische, das kostet etwas Genauigkeit. Erkennen kann
Transcription mehr Sprachen, als es übersetzt. Eine Zeile in einer anderen
Sprache steht dann ohne Übersetzung da, und die Statuszeile nennt den Grund.


### 5.9 Bereich CW Decoder

Der CW Decoder schreibt empfangenes CW als Text mit. Er rechnet auf Ihrem
Rechner und braucht weder Internet noch ein zweites Programm oder ein virtuelles
Kabel. Zu laden gibt es auch nichts, das Modell für die Erkennung steckt schon in
StyXmtr.

**Hinweis:** Der CW Decoder ist experimentell. Der Text kann falsch sein, besonders
bei schwachen Signalen und unruhiger Handtastung. Prüfen Sie ein Rufzeichen mit den
Ohren, bevor Sie es ins Log schreiben.

![Der Bereich CW Decoder. Rufzeichen sind fett, der graue Text am Ende kann sich noch ändern.](images/de/cw_decoder.png)

So lesen Sie mit:

1. Stellen Sie CW, CW-R, CW-D oder CW-R-D ein. In anderen Betriebsarten liest der
   Decoder nicht, und der Bereich sagt das auch.
2. Öffnen Sie den Bereich mit dem Knopf **CW Decoder** und klicken Sie darin auf die
   Taste **CW Decoder**. Ein zweiter Klick schaltet ihn aus. Nach jedem Start von
   StyXmtr ist er aus.
3. Stimmen Sie die Station so ab, wie Sie CW sonst auch hören. Genau treffen müssen
   Sie die Tonhöhe nicht. Der Decoder sucht den Ton selbst und folgt ihm, wenn er
   langsam wandert.

Neben der Taste steht, was gerade passiert:

| Anzeige | Bedeutung |
|---|---|
| *sucht einen Ton* | Er läuft, hört aber keine Tastung. |
| *Ton bei 612 Hz* | Diese Station liest er gerade. |
| *Pause, eigene Sendung* | Sie senden, solange ruht er. |
| *3 s verloren, der Rechner kommt nicht nach* | Der Rechner ist überlastet, im Text fehlt ein Stück. |

**Der Text** steht direkt im Bereich, davor die Uhrzeit in UTC und die Frequenz in
kHz. Die neueste Zeile steht unten. Was wie ein Rufzeichen aussieht, ist fett. Das Ende der laufenden Zeile ist grau, denn dort kann
sich noch etwas ändern. Nach zwei bis drei Sekunden steht es fest. Eine neue Zeile
beginnt nach einer Pause, bei einer anderen Station, nach Ihrer eigenen Sendung und
wenn Sie die Frequenz um mehr als 50 Hz ändern. Sehr lange Durchgänge teilt
StyXmtr nach 300 Zeichen. Blättern Sie nach oben, bleibt die Liste dort stehen. Sie
folgt wieder, sobald Sie ganz unten sind. **Copy** legt alles als Text in die Zwischenablage, **Clear** leert die Liste. StyXmtr hebt
die letzten 500 Zeilen auf, aber nur bis zum Beenden.

Schließen Sie den Bereich, liest der Decoder im Hintergrund weiter. Den Text finden Sie
beim nächsten Öffnen. Zum Ausschalten klicken Sie auf die Taste **CW Decoder** im
Bereich.

**Mehrere Stationen im Filter.** Der Decoder liest immer nur eine. Er nimmt den
stärksten getasteten Ton und zieht dabei Töne nahe Ihrer CW-Tonhöhe vor, ab Werk
600 Hz. Einen Dauerträger übergeht er. Liest er die falsche Station, stimmen Sie die
gewünschte auf Ihre CW-Tonhöhe ab oder wählen Sie ein schmaleres Filter.

**Was er kann und was nicht.** Er kennt die Buchstaben A bis Z, die Ziffern und
Punkt, Komma, Schrägstrich und Fragezeichen. Umlaute und Betriebszeichen wie SK
kennt er nicht. In unseren Versuchen mit erzeugten Signalen von 16 bis 30 WPM las er bis
etwa 8 dB unter dem Rauschen fast fehlerfrei, gerechnet auf 2,5 kHz Bandbreite. Bei
12 dB unter dem Rauschen war schon jedes vierte Zeichen falsch. Mit Handtastung und
auf einem vollen Band rechnen Sie mit mehr Fehlern. Oft stimmen dann die Zeichen,
aber die Wortabstände nicht.

Ihre eigene Sendung schreibt der Decoder nicht mit. Er setzt beim Loslassen der PTT
nach einer Sekunde wieder ein, damit auf QO-100 auch Ihr Echo vom Satelliten nicht im
Text landet. Gelesen wird immer der Hauptempfang, auch wenn Sie gerade einen
Memory-Receiver hören.


## 6. VFO, Bänder und Speicher

### 6.1 Die Frequenzanzeige

Die große Anzeige zeigt die Empfangsfrequenz. Davor steht, welcher VFO gerade aktiv ist, **VFO A** oder **VFO B**. Ist Split an, steht dahinter **RX**: Der angezeigte VFO empfängt, der andere sendet. Sobald Sie im Split senden, wechselt die Anzeige auf den sendenden VFO und zeigt seine Frequenz mit **TX**. Solange lässt sie sich nicht verstellen. Mit dem Mausrad über einer
Ziffer stimmen Sie genau diese Stelle. Ein Klick auf eine Ziffer macht ihre
Stelle zum Abstimmschritt für das Mausrad am Wasserfall. Sie ist dann
unterstrichen. Die Anzeige rechnet in kHz und schreibt die Einheit dahinter. Die drei Stellen nach dem Komma sind die Hertz, die Dreiergruppen davor trennt ein Leerzeichen: `10 489 750,000 kHz`. Darunter steht in MHz, auf welcher Frequenz Sie senden, auf QO-100
zusätzlich der Uplink. Ist ein TX-Konverter eingetragen, steht dahinter auch, auf welcher Frequenz der Pluto selbst sendet. In dieser Zeile stehen auch die Nachkommastellen in Dreiergruppen: `10 489,750 000 MHz`. Auch die Fußzeile zeigt die Frequenz in MHz, mit sechs Nachkommastellen.

Ein Klick in die obere Hälfte einer Ziffer stimmt um diese Stelle nach oben,
ein Klick in die untere Hälfte nach unten. Die Stelle wird dabei zum
Abstimmschritt.

Halten Sie die Maustaste auf der Anzeige gedrückt, öffnet sich nach knapp
einer Sekunde eine Zehnertastatur. Im Feld steht schon die Frequenz des VFO,
blau markiert. Tippen Sie einfach los, ersetzt die erste Ziffer die markierte
Frequenz. Zum Ändern klicken Sie an die Stelle, die Sie ändern wollen, oder
gehen mit den Pfeiltasten dorthin. Neue Ziffern landen am Cursor, **⌫** löscht
die Ziffer davor, Entf die dahinter. **MHz**, **kHz** und **Hz** wählen die
Einheit, gern auch vor der ersten Ziffer. Die Zahl im Feld rechnet StyXmtr
dabei um, die Frequenz bleibt dieselbe. Übernommen wird sie erst mit **Enter**
unten rechts oder mit der Eingabetaste Ihres Rechners. 144,3 in **MHz** und
**Enter** stimmt also auf 144,300 MHz ab. Die gewählte Einheit steht auf der
Enter-Taste, und StyXmtr merkt sie sich fürs nächste Mal, gemeinsam mit der
Einheit neben dem Frequenzfeld in der Gruppe VFO. Strg+C legt das Markierte in die Zwischenablage, ist nichts
markiert, die ganze Eingabe. Strg+V setzt eine Frequenz aus der Zwischenablage
am Cursor ein, auf dem Mac nehmen Sie Cmd+C und Cmd+V. Leerzeichen stören
dabei nicht, Punkt und Komma gelten als Dezimalzeichen, und steht eine Einheit
dahinter, wählt StyXmtr sie gleich mit. Mit der Maus geht es über die rechte
Maustaste im Feld: Dort öffnet sich ein Menü mit **Ausschneiden**,
**Kopieren**, **Einfügen** und **Alles auswählen**. **C** löscht die ganze
Eingabe, Esc oder **Abbrechen** schließen die Tastatur. An ihrer Titelleiste
können Sie die Tastatur mit der Maus verschieben. Beim nächsten Öffnen steht
sie wieder in der Mitte. Liegt die Frequenz außerhalb dessen, was StyXmtr
empfangen kann, bleibt die Tastatur offen und sagt es.

Auch die Pfeiltasten stimmen ab. **Links** und **rechts** schieben den
Unterstrich eine Stelle weiter, **hoch** und **runter** verstellen die Frequenz
um genau diesen Schritt. Das klappt, solange kein Eingabefeld, Regler und keine
Liste die Tasten für sich braucht. Nach der Eingabetaste im Frequenzfeld oder
einem Klick auf eine Ziffer gehören sie wieder der Anzeige.

Stimmen Sie in Schritten von 100 Hz oder feiner ab, blendet StyXmtr oben links eine Feinansicht ein, auf gleicher Höhe und so groß
wie die Instrumente rechts. Sie zeigt die ZF rund um den VFO, oben als
Spektrum, unten als Wasserfall, je zur Hälfte. Die rote Linie ist der VFO, die gestrichelten Linien sind die
Filterkanten. Der Ausschnitt beginnt am VFO und reicht über das eingestellte Filter FIL0 bis FIL3 bis zu dessen äußerer Kante. In USB zeigt er also genau den Durchlassbereich über dem VFO, in LSB den darunter, oben links steht dann etwa „0 … +2,80 kHz“. Liegt das Filter auf beiden Seiten des VFO wie in CW, AM oder FM, reicht er von Filterkante zu Filterkante. Stellen Sie ein anderes Filter ein, passt sich der Ausschnitt sofort an. Ref.-Pegel, Umfang und die Aufteilung zwischen Spektrum und Wasserfall stellen Sie unter *Einstellungen > Darstellung > Feinansicht* ein, ab Werk 0 dB, 60 dB und je zur Hälfte. In WFM gibt es keine Feinansicht. Ein Klick in die Feinansicht
stimmt auf 10 Hz genau dorthin ab, das Mausrad darüber stimmt weiter. Zehn
Sekunden nach dem letzten Abstimmschritt verschwindet sie wieder von selbst.
Dabei ist egal, womit Sie abstimmen: Mausrad auf dem Bandscope, große
Frequenzanzeige, Pfeiltasten, MIDI-Regler oder Logitech-Konsole.

Unter *Einstellungen > Darstellung* hat die Feinansicht eine eigene Überschrift **Feinansicht**. Brauchen Sie sie nicht, nehmen Sie dort den Haken bei **Beim Abstimmen einblenden** weg. Ab Werk ist er gesetzt. Darunter stellen Sie **Ref.-Pegel** (−40 bis +40 dB), **Umfang** (20 bis 120 dB) und **Aufteilung Spektrum | Wasserfall** (15 bis 85 %) ein. Sobald Sie einen der drei Einsteller bewegen, blendet StyXmtr die Feinansicht im Bandscope ein, auch ohne Haken. So sehen Sie die Wirkung gleich. Nach 10 s ohne weitere Änderung verschwindet sie wieder. Dafür muss der Pluto verbunden sein. Der Haken und die drei Einsteller gehören zu keinem Layout und lassen sich immer ändern, auch in einem Standard-Layout.

**Hilfslinien für digitale Verfahren:** Hier sehen Sie auf einen Blick, ob ein
digitales Signal richtig liegt. Die Feinansicht zeigt dafür zwei gestrichelte
Linien, dort gehören die beiden Ränder des Signals hin. Der farbige Streifen um
jede Linie zeigt, wie weit es danebenliegen darf. Stimmen Sie so ab, dass beide
Ränder in ihren Streifen liegen, dann kann der Decoder das Signal fangen. Stark
genug muss es natürlich trotzdem sein.

StyXmtr zeigt nur die Linien, die gerade passen:

* in den Betriebsarten **RADE** und **RADE V2** die des jeweiligen Verfahrens,
* in USB-D und LSB-D die von **HamDRM** oder **ALT-Modem**, solange der
  zugehörige Bereich geöffnet ist. Sind beide offen, sehen Sie die Linien von
  beiden.

| Verfahren | Signal im Ton | Erlaubte Ablage |
|---|---|---|
| RADE V1 | 720 bis 2230 Hz | ±50 Hz |
| RADE V2 | 1040 bis 1950 Hz | ±30 Hz, mit *AFC* ±85 Hz |
| HamDRM | 350 bis 2830 Hz | ±140 Hz |
| ALT-Modem | 290 bis 2810 Hz | ±320 Hz |

Die Feinansicht zeigt nur so viel, wie das Filter durchlässt. Mit FIL 0, das
StyXmtr beim Wechsel in USB-D oder LSB-D einstellt, passt alles hinein. Bei einem
schmaleren Filter kann die obere Linie fehlen.

Bei HamDRM richten Sie sich am besten nach dem unteren Rand. Er liegt immer fast
an derselben Stelle, während ein schmaleres Signal oben bis zu 350 Hz früher
aufhört.

### 6.2 VFO A und B, RIT und XIT

**VFO A** und **VFO B** schalten zwischen zwei Frequenzen um. **A = B** übernimmt A nach
B, **B = A** umgekehrt, **A ⇄ B** tauscht beide. Die VFOs dürfen auf
verschiedenen Bändern stehen. **Split** hört auf dem einen VFO und sendet auf
dem anderen.

**RIT** verschiebt nur den Empfang um bis zu ±2500 Hz, in Schritten von 10 Hz.
Sie holen damit eine Gegenstation herein, ohne Ihre Sendefrequenz zu
verlassen. Auf QO-100 ist das der Normalfall, denn der LNB der Gegenstation
wandert mit seiner Temperatur. **XIT** verschiebt genauso nur das Senden. Ein
Klick schaltet RIT oder XIT ein und aus, langes Drücken stellt die Ablage
auf 0 Hz.

### 6.3 Auto-VFO und Auto-RIT

Beide gibt es in USB und LSB auf QO-100.

**Auto-VFO** schiebt den VFO einmal auf den Träger der Gegenstation. Stimmen
Sie grob auf ein Sprachsignal und drücken Sie die Taste. StyXmtr wertet die
letzten fünf Sekunden Empfang sofort aus und hört bei Bedarf bis zu 15
Sekunden weiter. Steht das Ergebnis, springt der VFO, und der Sender folgt
mit. Ohne eindeutiges Ergebnis bleibt der VFO stehen. Die Anzeige sagt dann
*nicht eindeutig* oder *keine Sprache*.

**Auto-RIT** schaltet RIT ein und führt die Ablage nach, solange die
Gegenstation spricht. Der Sender bleibt dabei auf dem VFO. Stellen Sie den VFO
auf eine andere Station, beginnt Auto-RIT dort von vorn.

### 6.4 Bereich Memory

Die Speichertasten **M1**, **M2** und so weiter merken sich Frequenz, Betriebsart, Filter, NR und SQL. Eine belegte Taste zeigt ihre Frequenz, und im Wasserfall steht
eine Marke mit Linie an dieser Stelle. Ein Klick auf eine belegte Taste stimmt dorthin ab und stellt Filter, NR und SQL wieder so ein, wie sie beim Speichern standen.

Zum Speichern halten Sie die Taste etwa eine Sekunde lang gedrückt. War sie schon belegt,
überschreibt StyXmtr sie. Ein kurzer Druck auf **Clr** und danach auf eine Taste löscht nur diese
Taste. Halten Sie **Clr** etwa eine Sekunde gedrückt, löscht StyXmtr alle
Speicher. Mit **+**
und **−** stellen Sie ein, wie viele Tasten es gibt, von 8 bis 50.

#### Memory-Receiver

Mit einem Memory-Receiver behalten Sie eine Frequenz im Blick und im Ohr, während der VFO woanders steht. Die acht Empfänger MR1 bis MR8 stehen ab Werk in der Spalte am linken Rand des Hauptfensters unter der Überschrift „Memory-Receiver“. Unter **Einstellungen > Darstellung** können Sie sie auch in die rechte Spalte stellen (Abschnitt 10, Reihenfolge der Spalten). Sie haben ihren eigenen Speicher und mit den Memory-Tasten M1, M2 und so weiter nichts zu tun.

![Zwei Memory-Receiver: MR1 auf der unteren CW-Bake, MR2 auf der mittleren Bake. MR2 ist gerade zu hören, deshalb ist seine Lautsprechertaste grün.](images/de/memory_rx.png)

So belegen Sie einen Empfänger: Stimmen Sie den VFO ab und halten Sie unter dem gewünschten Empfänger die Taste **MR1** (bis **MR8**) etwa eine Sekunde gedrückt. StyXmtr speichert Frequenz, Modus, Filter, NR und SQL darin und schaltet ihn ein. Die gespeicherte SQL gilt dann auch für den Ton dieses Empfängers. War schon etwas gespeichert, wird es überschrieben. Jeder Empfänger zeigt von oben nach unten:

- solange er an ist, ein kleines Bandscope: Spektrum und Wasserfall ±3 kHz um seine Frequenz, so wie die linke Hälfte des Bereichs Detail, mit Filter. Dafür rechnet StyXmtr einen eigenen Empfänger mit, der Hauptempfang merkt davon nichts. Ref.-Pegel, Umfang und Aufteilung stellen Sie für alle Empfänger zusammen unter *Einstellungen > Darstellung > Memory-Receiver* ein, die Regler am großen Bandscope wirken nicht darauf. Farben, Glättung und Levels kommen vom großen Bandscope. Das Bandscope ist immer 85 Pixel hoch. Passen nicht alle Empfänger ins Fenster, rollt die Spalte mit dem Fenster.
- eine Reihe mit drei Tasten. Ganz links die breite Taste **MR1**. Ist eine Frequenz gespeichert, steht sie auf der Taste. Ein Klick schaltet den Empfänger aus und wieder ein, die Daten bleiben dabei stehen. Ein langer Druck speichert den VFO neu. Betriebsart, Filter, NR und SQL sehen Sie, wenn Sie mit der Maus auf der Taste stehen bleiben. Die Taste mit dem Lautsprecher hält den Ton fest, mehr dazu unter „Hören“. Rechts stimmt **MR > VFO** den VFO auf den Empfänger ab, und Sie hören wieder den Hauptempfang.

Brauchen Sie weniger Empfänger, stellen Sie unter **Einstellungen > Darstellung** bei **Anzahl der Memory-Receiver** eine kleinere Zahl ein. Die Spalte zeigt dann nur MR1 bis zu dieser Zahl. Ausgeblendete Empfänger ruhen, behalten aber Frequenz und Einstellungen und sind wieder da, sobald Sie die Zahl erhöhen.

Jeder eingeschaltete Empfänger kostet etwas Rechenleistung, auf einem üblichen Windows-PC rund 3 % eines CPU-Kerns. Ein ausgeschalteter kostet nichts, auch wenn er noch eine Frequenz gespeichert hat. Solange Sie einen Empfänger nicht hören, rechnet StyXmtr für ihn nur S-Wert, S/N und Bandscope. Den Ton mit Demodulator und NR rechnet er erst, wenn Sie zuhören oder der Empfänger auf ein Audiokabel oder über TCI spielt. Wird Ihr Rechner knapp, schalten Sie die Empfänger aus, die Sie gerade nicht brauchen.

Die Spalte rollt wie der Rest des Hauptfensters mit dessen Scrollbar, eine eigene hat sie nicht. Ein Klick auf die Überschrift „Memory-Receiver“ klappt die Empfänger ein. Brauchen Sie den Platz, klappen Sie die ganze Spalte mit der Taste **<** links über dem Bandscope ein. Stehen die Empfänger rechts, ist es die Taste rechts über dem Bandscope. In beiden Fällen laufen die Empfänger weiter, und Sie hören wieder den Hauptempfang. Mit **>** klappen Sie die Spalte wieder aus, ebenso, wenn Sie über MIDI oder die Konsole einen Empfänger speichern. Solange die Spalte ausgeklappt ist, ist das Hauptfenster 297 Pixel breiter. So behält alles andere seinen gewohnten Platz.

**Hören:** Solange der Mauszeiger über einem eingeschalteten Empfänger steht, hören Sie ihn statt des Hauptempfangs. Der Lautsprecher auf seiner Lautsprechertaste wird dann grün. Ziehen Sie die Maus weg, ist wieder der Hauptempfang da. Mit der Lautsprechertaste halten Sie den Ton fest, auch wenn die Maus weiterwandert. Ein zweiter Klick darauf gibt ihn frei, die Lautsprechertaste eines anderen Empfängers übernimmt. Am Touchscreen tippen Sie einfach auf die Lautsprechertaste. Lautstärke und AF-Mute gelten wie beim Hauptempfang.

In den Datenbetriebsarten (USB-D, LSB-D, CW-D, CW-R-D) hören Sie immer den Hauptempfang. So bekommt WSJT-X nie den falschen Ton. Recording und Transcription nehmen ebenfalls immer den Hauptempfang auf.

**Grenzen:** Ein Empfänger hört nur, was der Pluto gerade ohnehin empfängt. Das sind bei 1,344 MS/s rund ±537 kHz um die Mitte des Empfangsbereichs, bei 0,768 MS/s rund ±307 kHz. Der ganze Schmalband-Transponder passt in beiden Fällen hinein. Liegt die Frequenz außerhalb, etwa auf einem anderen Band, steht im Bandscope „VFO-Offset zu groß“. Kommt der VFO zurück, läuft es von selbst weiter. Auf einem Direktband ruht der Empfänger beim Senden wie der Hauptempfang. WFM gibt es im Memory-Receiver nicht, und bei RADE sehen Sie das Signal, hören aber nichts.

**Wenn „VFO-Offset zu groß“ erscheint:** Das Radio empfängt immer nur ein Stück des Bandes auf einmal, wie ein Fenster, durch das Sie auf die Straße schauen. Dieses Fenster wandert mit dem VFO. Ein Memory-Receiver bleibt dagegen auf seiner Frequenz stehen. Drehen Sie den VFO zu weit weg, liegt sie nicht mehr im Fenster, und die Meldung erscheint. Kaputt ist dann nichts, auch die gespeicherte Frequenz bleibt erhalten.

Wie weit es reicht, hängt von der Abtastrate ab:

| Abtastrate | Breite des Fensters | Abstand zwischen VFO und MR |
|---|---|---|
| 0,768 MS/s | 610 kHz | bis 460 kHz |
| 1,344 MS/s | 1080 kHz | bis 810 kHz |
| 2,304 MS/s | 1840 kHz | bis 1380 kHz |
| 3,072 MS/s | 2460 kHz | bis 1840 kHz |

So weit empfängt der Memory-Receiver sicher, egal ob er über oder unter dem VFO liegt. StyXmtr legt das Fenster dafür so, dass VFO und Memory-Receiver beide hineinpassen. Sind mehrere Memory-Receiver an, müssen sie zusammen mit dem VFO in ein einziges Fenster passen, sonst fällt einer davon heraus. Beim Senden und während einer I/Q-Aufnahme verschiebt StyXmtr das Fenster nicht eigens für einen Memory-Receiver.

Drehen Sie den VFO wieder näher an die Frequenz des Memory-Receivers, dann empfängt er von selbst weiter. Brauchen Sie dauerhaft mehr Abstand, wählen Sie eine höhere **Abtastrate** (Kapitel 10). Ein RTL-SDR schafft höchstens 2,304 MS/s.

**Eigenes Audiokabel:** Jeder Memory-Receiver kann seinen Ton zusätzlich an ein anderes Programm geben, etwa an einen zweiten Decoder. Wählen Sie dafür unter **Einstellungen > Darstellung > Memory-Receiver** bei **Virtuelles Audiokabel** für MR1, MR2 und so weiter je ein virtuelles Kabel (etwa VB-Cable), und stellen Sie dasselbe Kabel im anderen Programm als Eingang ein. Der Empfänger spielt darauf, solange er an ist. Die Lautsprechertaste, die Lautstärke und AF Mute ändern daran nichts, das Kabel bekommt immer den vollen Ton. Auch in den Datenbetriebsarten läuft es weiter. Geben Sie jedem Empfänger ein eigenes Kabel, sonst mischen sich die Töne. Fehlt das gewählte Kabel, bleibt der Empfänger dort still und weicht nicht auf den Lautsprecher aus.

**Eigener TCI-Port:** Statt eines Kabels kann ein Memory-Receiver auch TCI benutzen, zum Beispiel für ein zweites WSJT-X neben dem Hauptempfang. Haken Sie unter **Einstellungen > Darstellung > Memory-Receiver** bei **TCI-Server** den Empfänger an. MR1 bekommt ab Werk den Port 50011, MR2 den Port 50012 und so weiter bis 50018. In WSJT-X wählen Sie wie beim Hauptempfang *TCI Client RX1*, tragen aber den Port dieses Empfängers ein, etwa `127.0.0.1:50011`. Für jedes weitere WSJT-X brauchen Sie eine eigene Instanz (Startoption `--rig-name`).

Das Programm bekommt Ton und S-Meter dieses Empfängers und darf ihn abstimmen: Frequenz, Betriebsart, Filterbreite, NR und Squelch. Was es einstellt, steht danach im Memory-Receiver und **ersetzt die gespeicherten Werte**. Der VFO bleibt dabei, wo er ist. Senden geht über diesen Port nicht, auch kein TX-Tune, und I/Q-Daten gibt es nur am TCI-Server unter *Schnittstellen*. Der Empfänger muss belegt und eingeschaltet sein, sonst meldet der Port ein ausgeschaltetes Funkgerät. Lautsprechertaste, Lautstärke und AF Mute ändern am Ton nichts. Ist er zu leise oder zu laut, hilft der **RX-Pegel** unter *Schnittstellen*, er gilt für alle TCI-Ports.

StyXmtr merkt sich alle acht Empfänger und schaltet die eingeschalteten beim nächsten Start wieder ein. Das alles klappt auch, wenn der Pluto am Pi hängt und StyXmtr über das Netz verbunden ist. Dann kostet der Ton jedes Empfängers, den Sie hören oder der auf ein Audiokabel oder über TCI spielt, rund 96 kB/s zusätzlich.

### 6.5 Bänder

![Auf 2 m gibt es keine Bake. Die Skala gilt mit S9 = −93 dBm nach IARU Region 1.](images/de/main_2m.png)

Die Liste **Band** springt auf **QO-100** oder auf 2 m, 70 cm, 23 cm und
13 cm. Auf QO-100 kehrt StyXmtr zur zuletzt benutzten Frequenz dort zurück.

Auf den direkten Bändern ist die angezeigte Frequenz die Frequenz an der
Antenne, ohne LNB und ohne Transponder. Die Bakenkorrektur ruht dort. Der Pluto
hat in der Mitte seines Empfangsfensters einen Störfleck, den sogenannten
Gleichanteil, ähnlich einem Staubkorn mitten auf der Kameralinse. StyXmtr legt
das Fenster deshalb so, dass dieser Fleck nicht auf Ihrer Frequenz liegt, und
zieht es nach, sobald Sie am Rand herauslaufen.

Außerhalb der Amateurbänder empfängt StyXmtr nur. Dann steht dort *nur
Empfang*.

Konverter und den LNB tragen Sie unter *Einstellungen > Radio* ein
(Kapitel 10).


## 7. Senden

Der PTT-Knopf in der Seitenleiste schaltet auf Senden und zurück. Die Taste
**^** links neben der 1 tut dasselbe: Ein Druck schaltet auf Senden, der
nächste zurück auf Empfang. Ein Zeichen schreibt sie dabei nicht. Das gilt
unter Windows und am Mac.

USB, LSB und RADE senden Sie überall, wo Senden erlaubt ist. **CW** sendet
StyXmtr nur auf den direkten Bändern, dort als getasteten Träger. Die PTT
bleibt nach dem Loslassen 0,8 Sekunden stehen, damit zwischen zwei Zeichen
kein Relais klappert. Auf QO-100 gibt es in CW nur die Abstimmhilfe. Auch
**AM** und **N-FM** gehen nur auf den direkten Bändern, denn der
Schmalbandtransponder erlaubt höchstens 2,7 kHz Bandbreite. **WFM** können Sie
nur empfangen.

Jede Sendung endet spätestens mit dem PTT-Timer, ab Werk nach 5 Minuten am
Stück. Das gilt für den Knopf, die Taste **^**, VOX, Fußschalter, MIDI und
Konsole gleichermaßen (Abschnitt 10). Wie viel Zeit noch bleibt, zeigt der
Balken **PTT** unter den Instrumenten (Abschnitt 4.2).

CW auf QO-100 geht trotzdem, und zwar mit einem CW-Programm in den
Betriebsarten **CW-D** und **CW-R-D** (Abschnitt 9.6). StyXmtr sendet dann den
Ton des Programms wie in USB-D.

**Simplex auf den direkten Bändern:** Auf 2 m, 70 cm, 23 cm und 13 cm würde
der Empfänger beim Senden nur Ihr eigenes Signal hören. StyXmtr schaltet ihn dort beim Senden deshalb ganz stumm und
hält den Wasserfall an. Nach dem Loslassen bleibt der Empfang noch etwa eine halbe Sekunde stumm, bis der Pluto alles Gesendete los ist. Dann laufen Ton und Wasserfall weiter.

Auf QO-100 bleibt es beim Duplex, solange das Radio nicht auf *Simplex* steht (Abschnitt 3.1): Sie hören sich selbst über den Satelliten. Wie leise das sein soll, stellen Sie mit *RX-Mute* ein.

### 7.1 Bereich Tune

Drei Überschriften gliedern den Bereich: *Tuning-Leistung* über Tune-PWR,
*Testsignale* über den Signaltasten und *QO-100 TX-Offset-Kalibration* über
**QTOC**. QTOC steht für QO-100 TX Offset Calibration. Diese Gruppe erscheint
nur, wenn das Band 13 cm/3 cm gewählt ist.

Links stellt **Tune-PWR** die Leistung ein, daneben steht gleich, wie viel
dBm das ergibt. Rechts davon liegen die Signale in drei Spalten. In der ersten
steht **Sine** (Sinus, 1000 Hz). Die zweite Spalte hält **Two-tone** (700 und
1900 Hz) und **Pulsed tone** (1000 Hz, 100 ms an, 400 ms aus), die dritte
**Noise** (Rauschen, 0 bis 3000 Hz) und **Speech noise** (Sprachrauschen). In
der vierten Spalte liegen **QTOC** und **Apply offset** für den
TX-Abgleich, der weiter unten beschrieben ist.

Das Rauschen ist weiß: Bis 3000 Hz sind alle Frequenzen gleich stark. Das
Sprachrauschen hat das Spektrum einer Stimme im Mittel. Unter 100 Hz und über
500 Hz fällt es um 6 dB je Oktave, bei 2500 Hz liegt es also rund 12 dB unter
400 Hz. Beide haben denselben Effektivwert, und die Spitzen liegen etwa 12 dB
darüber. Damit belasten sie die Endstufe ähnlich wie komprimierte Sprache, im
Mittel rund 9 dB weniger als der Sinus bei gleichem Tune-PWR. Zum Messen der
Linearität bleibt der Zwei-Ton das Mittel der Wahl.

Wie bei QTOC sendet ein Testsignal nur auf einer freien Frequenz. Nach dem
Druck hört StyXmtr 2 Sekunden in den Kanal, den das Signal belegen würde: die
Breite der Betriebsart an der Sendefrequenz, mit 250 Hz Luft auf jeder Seite.
Steht dort irgendwo ein Stück von 500 Hz mindestens 2 dB über dem Rauschen,
sendet StyXmtr nicht und nennt den Grund unter den Tasten. Sonst geht das Signal
hinaus. Sendet StyXmtr schon, etwa mit gedrückter PTT, entfällt das Hören. Der
zweite Druck auf dieselbe Taste schaltet auf Empfang, auch während des Hörens. Drücken Sie während des Sendens eine andere Taste, wechselt nur das
Signal, es sendet also immer nur eines. Die gedrückte Taste leuchtet, und
unter den Tasten läuft die Restzeit: Nach 90 Sekunden schaltet StyXmtr von selbst auf
Empfang.

Tasten Sie während Tune die PTT, hört Tune sofort auf. Dabei ist es egal, ob
Sie den Knopf, die Taste **^**, den Fußschalter, VOX, MIDI, die Konsole oder
die CW-Taste nehmen. Dann geht nur noch Ihr Signal hinaus, nie beides zugleich.
Das gilt auch, solange StyXmtr vor dem Testsignal noch in den Kanal hört.

**PWR** und **Tune-PWR** benutzen dieselbe Skala: 100 % sind die
Höchstleistung, 0 % sind −37 dBm, knapp über der Schwelle, ab der der Pluto
überhaupt sendet. Dazwischen verteilen sich die Prozent gleichmäßig in dB.
Steht die Höchstleistung zum Beispiel auf −12 dBm, ergeben 100 % genau
−12 dBm und 50 % −24,5 dBm.

#### TX-Offset abgleichen

Ein Pluto ohne GPS-Takt sendet ein Stück neben der eingestellten Frequenz. Den
Empfang korrigiert die Bake, den Sender nicht. Wie weit er danebenliegt, misst
StyXmtr selbst: **QTOC** sendet gut 4 Sekunden lang ein Messsignal
über QO-100 und sucht das eigene Echo im Downlink.

Das Messsignal geht mit der Leistung von **Tune-PWR** hinaus. Nehmen Sie
Tune-PWR vorher stark zurück, sonst verzerrt das Signal. Daran erinnert auch
die Zeile neben **QTOC**. Solange QTOC sendet, leuchtet *On Air* in der
Statusleiste und die PTT-Taste ist rot.

Das Messsignal ist ein gespreiztes PSK-Signal, 1500 Hz breit, mit der Mitte
1500 Hz über der Sendefrequenz (bei LSB darunter). Stellen Sie es sich wie ein
leises Rauschen mit Fingerabdruck vor: Im Wasserfall fällt es kaum auf, StyXmtr
erkennt es trotzdem sicher wieder. Im Signal stecken Ihr Rufzeichen und eine
Laufnummer. So verwechselt StyXmtr das Echo weder mit anderen Stationen noch mit
einem früheren Lauf, und bei der Auswertung steht fest, dass es Ihr eigenes Echo
ist. Ihr Rufzeichen tragen Sie in den Einstellungen unter **Radio** ein.
Bleibt das Feld leer, nimmt StyXmtr das registrierte. Gibt es keines, fragt
StyXmtr beim ersten Druck auf **QTOC** direkt in der Zeile danach: Rufzeichen
eintippen, **Start** drücken, und der Lauf beginnt. Das Rufzeichen bleibt dann
gespeichert.

Vor dem Senden prüft StyXmtr einiges. Die Bake muss eingerastet sein und die
Betriebsart USB oder LSB. Ist die Bake noch nicht eingerastet, nimmt **QTOC**
den Druck nicht an und sagt das in der Zeile daneben. Sendefrequenz und
Suchbereich (±5 kHz) müssen im SSB-Teil des Bandplans liegen. Dazu zählt auch
der Bereich für digitale Betriebsarten bis 2700 Hz Bandbreite, im Uplink
2400,080 bis 2400,150 MHz (Downlink 10489,580 bis 10489,650 MHz). Das Messsignal
ist 1500 Hz breit und passt hinein. Auch die Bakenkorrektur muss eingeschaltet
sein (*Einstellungen > Radio*), sonst würde StyXmtr die Drift des LNB
mitmessen. Ist sie aus, nimmt **QTOC** den Druck ebenfalls nicht an und sagt das
in der Zeile daneben. Wird sie während eines Laufs abgeschaltet, bricht StyXmtr
das Senden ab. Der Kanal muss frei sein, dazu hört StyXmtr 2 Sekunden lang
hinein. Wie stark Ihr Echo ankommt, überwacht StyXmtr nicht, die Leistung liegt
bei Ihnen. Gesendet wird mit Tune-PWR. Fangen Sie lieber niedrig an: Das Echo
darf unter dem Rauschen liegen. Beim Start schaltet StyXmtr RIT, Auto-RIT und
NR aus, damit sie die Messung nicht verfälschen. Die Offset-Kompensation
bleibt, wie sie ist: Gemessen wird, was darüber hinaus noch fehlt. Aus USB wird
USB-D und aus LSB wird LSB-D, damit das Messsignal ohne Kompressor hinausgeht. Ist der
Lauf zu Ende, stellt StyXmtr Betriebsart, RIT, Auto-RIT und NR wieder so ein
wie vorher.

Wie nah darf QTOC an die Mittelbake (10489,750 MHz)? Frei sind um sie herum
10489,655 bis 10489,740 MHz und 10489,765 bis 10489,845 MHz. Darin muss das
ganze Fenster liegen, in dem das Echo landen kann. Es reicht von der
Signalmitte aus 6 kHz nach jeder Seite: 5 kHz Suchbereich und 1 kHz für die
halbe Signalbreite mit etwas Luft. In USB liegt die Signalmitte 1,5 kHz über
dem VFO. Unterhalb der Bake darf der VFO also höchstens auf 10489,7325 MHz
stehen, 17,5 kHz darunter. Oberhalb geht es erst ab 10489,7695 MHz, 19,5 kHz
darüber. In LSB liegt die Signalmitte 1,5 kHz unter dem VFO; dann gelten
höchstens 10489,7355 MHz und mindestens 10489,7725 MHz. Steht der VFO näher an
der Bake, sendet QTOC nicht, und die Zeile daneben sagt, von wo bis wo das
Signal reichen würde.

XIT bleibt während der Messung eingeschaltet. Damit holen Sie einen großen
Sendefehler in den Suchbereich: StyXmtr sucht das Echo um die VFO-Frequenz
herum, das Messsignal geht aber um die XIT-Ablage verschoben hinaus. Liegt Ihr
Echo zum Beispiel 7 kHz zu hoch, stellen Sie XIT auf −2500 Hz. Dann landet es
4,5 kHz neben der VFO-Frequenz und damit im Suchbereich. Der Vorschlag rechnet
die XIT-Ablage gleich mit ein.

Während des Laufs steht in der Zeile daneben, was gerade passiert. Ein zweiter
Druck auf **QTOC** bricht ab, und der Sender ist sofort frei. PTT,
Tune und Frequenzwechsel sind gesperrt, solange der Abgleich läuft.

Am Ende zeigt die Zeile die gemessene Ablage, den Signal-Rausch-Abstand C/N0 und
den vorgeschlagenen TX-Offset. Von selbst übernimmt StyXmtr nichts. Erst
**Apply offset** trägt den Vorschlag als TX-Offset ein (Einstellungen,
Radio), und er gilt sofort. Gleich danach startet StyXmtr von selbst
einen Kontrolllauf mit dem neuen Offset. Bleibt dabei eine Ablage von höchstens
5 Hz, wird die Zeile grün, und der Sender ist abgeglichen. Weil RIT und XIT
gegen den alten Sendefehler eingestellt waren, setzt StyXmtr dabei beide Ablagen
auf 0. XIT schaltet StyXmtr erst jetzt aus, vor dem Kontrolllauf, denn seine
Ablage steckt nun im neuen TX-Offset. RIT und XIT bleiben nach dem Kontrolllauf
aus.

Findet StyXmtr kein Echo, steht der Grund in der Zeile, und es gibt keinen
Vorschlag. Meist ist Tune-PWR zu klein, der Kanal belegt oder die Ablage größer
als 5 kHz. Ein schwaches Echo muss nicht fehlerfrei ankommen: StyXmtr vergleicht
die 80 Bits mit dem, was es gesendet hat, und 64 Treffer genügen. Ein fremdes
Signal trifft im Mittel nur 40. Der Pluto muss trotzdem genug Leistung abgeben.
An einer Station mit Pluto und Spiegel las StyXmtr das Echo zwischen −12 dBm und
0 dBm Ausgangsleistung sicher. Bleibt ein Lauf ohne Ergebnis, legt StyXmtr die
Empfangsaufnahme im Ordner StyXmtr/QTOC ab, die letzten zehn bleiben. Mit diesen
Dateien lässt sich ein Fehler nachvollziehen.

Manchmal meldet QTOC zum Beispiel: „Sendefrequenz wanderte während der
Messung (5,8 Hz, erlaubt 5,0 Hz). Messwert verworfen, bitte QTOC
wiederholen.“ Gemessen wird dabei an der Präambel. Die Präambel ist der Anfang des
Messsignals, gut eine Sekunde lang ein reiner Träger. StyXmtr misst seine
Frequenz in jedem ihrer vier Viertel. Liegen die Viertel mehr als 5 Hz
auseinander, ist der Sender während der Messung gewandert. Dann traut StyXmtr
dem Ergebnis nicht und schlägt keinen Offset vor. Die übliche Ursache: Ein
Pluto ohne externen Takt erwärmt sich beim Senden und driftet dabei um einige
Hertz. An einer Station mit sonst korrekter Messung waren es einmal 2,9 Hz.
Drücken Sie **QTOC** einfach noch einmal, ein schon warmer Pluto driftet
weniger. Mit einer stabilen Referenz, also GPSDO oder externem Takt, tritt die
Drift gar nicht erst auf.

Unter **Apply offset** liegt **QTOC-Decode**. Mit Haken liest StyXmtr die
QTOC-Messsignale anderer Stationen auf der eingestellten Frequenz mit. Gesucht
wird dort, wo ein Signal von dieser Frequenz aus läge, also 1500 Hz darüber (bei
LSB darunter), und zwar ±3 kHz weit. Erkennt StyXmtr einen Rahmen, steht das
Rufzeichen grün über dem Bandscope, genau über der Sendefrequenz (VFO) der
Station, also 1500 Hz unter der Mitte des Signals (bei LSB darüber), so wie die
FreeDV-Marke und die Speichermarken. Nach 5 Sekunden verschwindet es wieder. Ein
Klick darauf stellt die Frequenz ein, von der die Station gesendet hat. Ihr
eigenes Echo erscheint dort auch, wenn Sie selbst **QTOC** drücken.

Bei einer fremden Station weiß StyXmtr nicht vorher, was im Rahmen steht.
Deshalb zählt hier nur ein Rahmen mit stimmender Prüfsumme, und das Signal muss
etwas kräftiger sein als beim eigenen Echo. StyXmtr schaut alle 3 Sekunden über
die letzten 8 Sekunden. Das Rufzeichen erscheint also ein paar Sekunden nach dem
Ende des Rahmens. Der Haken bleibt gespeichert und wirkt nur auf QO-100. Wie das
Signal genau aufgebaut ist, steht in Kapitel 16, damit auch andere Programme
QTOC senden und lesen können.

### 7.2 Bereich Senden

![Der Bereich Senden mit seinen drei Spalten.](images/de/rig_tx.png)

Der Bereich hat drei Spalten. Die Sendeleistung stellen Sie mit **PWR** in der
Seitenleiste ein, unter der Überschrift Transmit (Abschnitt 4.1).

In der ersten Spalte stehen die Regler, die Ihre Stimme durchsetzungsfähiger machen. Der **Kompressor**
hebt leise Silben an und hält laute im Zaum. **Kompression** stellt seine Stärke ein, von
1 bis 10. In der zweiten Spalte schneidet **Clipping** zusätzlich die höchsten Spitzen ab, von 0 bis
10 dB. Mit **Clip auf Hüllkurve** kappt StyXmtr nicht die einzelnen Werte,
sondern den Umriss des Signals, und filtert danach wieder auf Ihr Seitenband
zurück. So wird Ihr Signal lauter, ohne dass Verzerrungen neben Ihrem
Seitenband landen.

Die dritte Spalte formt den Klang. **TBW** wählt die Sendebandbreite: *WIDE*
100 bis 2900 Hz, *MID* 300 bis 2700 Hz, *NAR* 500 bis 2500 Hz. **Präsenz** hebt
die Höhen an oder senkt sie, von −6 bis +10 dB. **High-pass**
(Hochpass) schneidet tiefe Töne unterhalb von 100 bis 300 Hz ab, etwa Brummen und
Trittschall, oder ist aus.

Haben Sie unter *Einstellungen > CW-Taste* eine Taste eingerichtet, steht rechts
eine vierte Spalte: **CW WPM** stellt das Tempo des Keyers ein, von 5 bis 60
Wörtern pro Minute.

**ANT TX** steht in der Seitenleiste über Mode, sobald der 2R2T-Modus an ist,
Ihr Pluto zwei Sender hat (Firmware `2r2t`) und Senden freigegeben ist. Sie wählen *ANT TX1* oder *ANT TX2*, und
StyXmtr merkt sich die Wahl für jedes Band, getrennt von der Empfangsantenne.
Umgeschaltet wird nur, solange Sie nicht senden. Ändert sich mit dem Band der
Sender, schaltet StyXmtr kurz vor dem nächsten Tasten um. Der Sender, der
gerade nicht dran ist, bleibt ganz zu (−89,75 dB). Die Leistungsanzeige ist
für TX1 kalibriert. Ob TX2 genauso viel abgibt, sollten Sie einmal nachmessen.

### 7.3 Bereich Audio

Der Bereich ist ein kleines Mischpult für Ihr Mikrofon.

Links steht das **Mikrofon** mit Pegelanzeige. **+20 dB** hilft leisen
Mikrofonen, die **Verstärkung** daneben reicht von −20 bis +30 dB.

Daneben liegt der **Equalizer** mit Low Cut und elf Bändern zu je ±12 dB,
zwischen Mikrofon und Sender. Ihre Einstellungen speichern Sie als
**Preset** unter einem Namen, rufen sie wieder auf oder löschen sie. Das Preset
*Flat* stellt alle Bänder auf 0 dB und lässt sich nicht überschreiben. Die Liste zeigt das Preset,
das gerade gilt, auch nach einem Neustart. Ändern Sie danach einen Regler,
steht dort wieder „– Preset –“.

Der Regler **Low** ganz links im Equalizer ist der Low Cut, ein sanfter
Trittschallfilter von 50 bis 300 Hz (50 heißt aus). Er sieht ähnlich aus wie
**High-pass** im Bereich Senden, sitzt aber an anderer Stelle. Low wirkt am
Anfang des Mikrofonwegs, vor Verstärkung und VOX. Deshalb löst Trittschall,
Klopfen auf dem Tisch oder Brummen die VOX nicht mehr aus, und auch Monitor und
Recording hören den Low Cut. Low gehört zum AF-Set, jedes Mikrofon hat also
seinen eigenen Wert. Der High-pass sitzt erst im Sendezweig vor dem Kompressor
und schneidet steil ab. Für das, was Sie senden, reicht er meist allein: Mit
High-pass 150 Hz und TBW *MID* ab 300 Hz ändert ein Low unter 300 Hz am
Sendesignal kaum etwas. Die Bänder 100 bis 280 Hz schneiden nichts ab, sie
heben ihren Bereich nur an oder senken ihn.

Rechts neben der Preset-Auswahl liegt **Monitor**. Damit hören Sie Ihr
Mikrofon am Audioausgang, so wie es hinausginge: nach Mic NR, Equalizer und
Verstärkung. Sie stimmen den Equalizer also ab, ohne auf Sendung zu gehen. Nehmen
Sie dafür einen Kopfhörer, sonst koppelt der Lautsprecher ins Mikrofon zurück.
Die AF-Lautstärke gilt auch für den Monitor. Nach dem Start ist er aus.

Rechts neben dem Equalizer sitzt die **VOX**. Sie schaltet bei Sprache selbst auf Senden, Sie
brauchen dann keine Taste. **Schwelle** legt fest, ab welchem Pegel das
passiert (−70 bis 0 dBFS). **Delay** hält die PTT nach dem letzten Laut noch
bis zu 2 Sekunden, damit sie in kurzen Sprechpausen nicht abfällt.
**Anti-VOX** verhindert, dass die Gegenstation aus dem Lautsprecher die VOX
auslöst. Dazu vergleicht StyXmtr, was ins Mikrofon kommt, mit dem, was gerade
aus dem Lautsprecher geht. Je höher Sie Anti-VOX stellen (0 bis 100 %), desto
deutlicher muss Ihre Stimme den Empfang übertönen. 0 schaltet es ab.

Ganz rechts stehen die Knöpfe **RX Mute**, **Roger beep** und **CW ID**. Alle drei liefert StyXmtr selbst, nicht der Pluto. **RX Mute** senkt auf QO-100 den Empfang beim Senden ab, und **Mute-Tiefe** stellt ein, wie stark: 100 % heißt stumm. Auf den direkten Bändern ist der Empfang beim Senden ohnehin ganz stumm. **Roger beep** hängt beim Loslassen der PTT einen kurzen Quindar-Ton an, in USB und LSB, und **Peep-Pegel** stellt seine Lautstärke ein, von −60 bis 0 dB (Vorgabe −10 dB). **CW ID** sendet stattdessen Ihr eigenes Rufzeichen in Morse, als Ton mit 650 Hz und in dem Tempo, das unter *CW-Taste* bei WPM eingestellt ist. Das Rufzeichen kommt aus *Einstellungen > Radio*; ohne Rufzeichen bleibt der Knopf grau. Die CW-ID hat ihren eigenen **ID-Pegel**. Die PTT bleibt so lange gedrückt, bis das Rufzeichen draußen ist, bei 20 WPM sind das für sechs Zeichen gut drei Sekunden. Drücken Sie die PTT vorher wieder, bricht StyXmtr die CW-ID ab. Solange Roger-Peep oder CW-ID nach dem Loslassen noch senden, heißt die PTT-Taste **PTT Roger-Peep** oder **PTT CW-ID**. Danach steht dort wieder **PTT**. Es gilt immer nur eine Art: Schalten Sie **CW ID** ein, geht **Roger beep** aus und umgekehrt. Jeder Regler steht unter seinem Knopf. Mit VOX gibt es keinen Roger-Peep und keine CW-ID.

Alles in diesem Bereich gehört zum gültigen AF-Set (Abschnitt 4.1): +20 dB,
Verstärkung, Equalizer mit Low Cut und Preset, VOX mit Schwelle, Delay und
Anti-VOX, RX-Mute mit Tiefe und Roger-Peep und CW-ID mit je eigenem Pegel. Die Überschrift sagt,
welches Set gerade gilt, etwa *Audio (AF-Set 1)*. Schalten Sie um, legt
StyXmtr die Werte beim alten Set ab und holt die des neuen. Ein Set, das Sie
noch nie benutzt haben, beginnt mit den Werten, die gerade gelten.

Lautsprecher und Mikrofon der beiden Sets wählen Sie unter *Einstellungen > Audio*.

### 7.4 Gemerkte Einstellungen

StyXmtr merkt sich fast alles für den nächsten Start: Frequenz, Betriebsart,
Empfang, Senden, Mikrofon, VOX, Equalizer, offene Bereiche und die Lage des
Fensters. Nur AF Mute, Mic Mute und die Abstimmhilfe sind nach dem Start
wieder aus. Auch RADE merkt sich StyXmtr nicht: Haben Sie es in RADE oder
RADE V2 beendet, startet es das nächste Mal in USB.

### 7.5 Bereich Voice-Keyer

Der Voice-Keyer hat acht Speicher, M1 bis M8. Mit **●**
nehmen Sie auf, höchstens 30 Sekunden, ein zweiter Klick beendet die
Aufnahme. Ein Klick auf den Speicher sendet ihn sofort. Mit **Wiederholen**
läuft er immer wieder, mit einer **Pause** von 1 bis 120 Sekunden dazwischen.
Ein Klick während des Sendens bricht ab.

Der Voice-Keyer nimmt das Audiosignal so auf, wie der PC es liefert.
StyXmtr bearbeitet es dabei nicht: Weder +20 dB noch Verstärkung oder
Equalizer wirken auf die Aufnahme. Erst beim Senden tritt sie an die Stelle
des Mikrofons und läuft durch dieselben Einstellungen wie Ihre Stimme. Ändern
Sie also später den Equalizer, klingen auch die gespeicherten Aufnahmen
anders, ohne dass Sie sie neu aufnehmen müssen.

Die Aufnahmen liegen als `m1.wav` bis `m8.wav` im Ordner `VoiceKeyer` neben
der `StyXmtr.ini`, also in `~/StyXmtr/VoiceKeyer`, unter Windows
`C:\Users\<Name>\StyXmtr\VoiceKeyer`. Haben Sie schon mit einer älteren
Fassung aufgenommen, holt StyXmtr diese Aufnahmen beim ersten Start einmal
dorthin. Der alte Ordner bleibt unverändert.

Jede Aufnahme ist eine WAV-Datei: PCM, Mono, 16 Bit, 16 kHz. In diesem Format
können Sie auch eigene Ansagen in den Ordner legen, etwa aus einem
Audioeditor, unter dem Namen des Speichers, also `m3.wav` für M3. Eine Datei in
einem anderen Format zeigt StyXmtr als leeren Speicher an und spielt sie nicht ab.

### 7.6 Bereich FreeDV: RADE

RADE ist die digitale Sprache von FreeDV. Ein neuronales Netz verpackt Ihre
Stimme in ein Datensignal und packt sie beim Empfänger wieder aus. Wählen Sie
**RADE** oder **RADE V2** und sprechen Sie wie in SSB. Beide Seiten brauchen
dieselbe Fassung.

**Hinweis:** FreeDV hat RADE V1 und V2 im Dezember 2026 als feste
Wellenformen freigegeben. StyXmtr rechnet mit rade_c 2.0.0, der offiziellen
C-Fassung. Gegen das fertige FreeDV 3.0 ist StyXmtr noch nicht geprüft, denn
das Programm erscheint erst noch.

Im Empfang zeigt der Bereich, ob RADE eingerastet ist, dazu Frequenzablage und
Rauschabstand. RADE braucht deutlich mehr Leistung als ein Ton, um sicher
anzukommen.

RADE V2 rastet nur ein, wenn das Signal höchstens etwa 31 Hz neben der
Sollfrequenz liegt. Liegt es weiter daneben, bis etwa 90 Hz, zeigt der Bereich
*verstimmt, VFO höher* oder *verstimmt, VFO tiefer*. Ab Werk hilft hier **AFC**,
die Taste unter **RADE V2**: Der Empfang springt einmal um 60 Hz auf das Signal
zu und rastet meist nach etwa zwei Sekunden ein. Klappt das nicht innerhalb von
drei Sekunden oder endet der Durchgang, geht es zurück. VFO und Sendefrequenz bleiben dabei stehen, die
angezeigte Ablage ist die wirkliche. Ihre Gegenstation hört Sie also weiter um
diesen Betrag daneben, bis einer von Ihnen nachstimmt. Ohne AFC drehen Sie den
VFO in die angezeigte Richtung, bis RADE einrastet. Ab etwa 94 Hz Ablage kann V2 auf einem falschen
Träger einrasten, die Sprache ist dann unverständlich. Auf QO-100 hält die
Bakenkorrektur die Ablage meist weit darunter.

RADE V2 überträgt neben der Sprache auch das Rufzeichen, so wie FreeDV 3.0.
StyXmtr sendet das Rufzeichen, das unter *Einstellungen > Radio*
steht, ohne Eintrag das registrierte. Ein geändertes Rufzeichen gilt ab der
nächsten Verbindung mit dem Pluto. Bis zu acht Zeichen passen in einen
Durchlauf von etwa 4,5 s, längere wie VE3/KG6AOV/MM brauchen zwei. Ein
empfangenes Rufzeichen steht im Bereich FreeDV in einer Liste, mit Uhrzeit
(UTC) und der Frequenz der Gegenstation, so wie bei Transcription. Die neueste
Zeile steht unten, **Clear** leert die Liste. Eine neue Zeile entsteht bei
einem anderen Rufzeichen oder einem neuen Durchgang. Dazu steht das Rufzeichen
30 Sekunden lang über dem Spektrum auf der Frequenz der Gegenstation, wie bei
QTOC. Ein Klick darauf stimmt dorthin ab. RADE V1 überträgt kein Rufzeichen.

Auf QO-100 springt StyXmtr mit RADE und RADE V2 auf die Anruffrequenz
10489,640 MHz, mit VFO A und ohne Split. Verlassen Sie in RADE den
DIGI-Bereich des Bandplans (10489,580 bis 10489,650 MHz), schaltet die
Betriebsart zurück auf USB. Unter *Einstellungen → Radio* lässt sich
FreeDV für den ganzen NB-Transponder freigeben. Über dem Wasserfall steht im Streifen der Spots
der Marker **FreeDV**. Ein Klick darauf stimmt auf 10489,640 MHz ab und
schaltet ab Werk RADE V2 ein. Ausblenden können Sie den Marker unter
*Einstellungen > Frequenzlabels*. Haben Sie RADE und RADE V2 unter
*Einstellungen > Darstellung* abgewählt, fehlen der Bereich FreeDV und sein
Knopf. Der Marker stimmt dann nur noch ab.


### 7.7 Bereich Recording

Recording gibt es in beiden Layouts. Der Bereich hat zwei Zeilen: oben Ton,
unten I/Q.

**● Record** nimmt den Empfang auf, so wie er ankommt. Die
Aufnahme beginnt sofort, ein zweiter Klick beendet sie. Solange sie läuft,
zeigt der Knopf, wie lange schon. Die Datei heißt nach Datum und Uhrzeit in
UTC und der Frequenz in kHz, etwa `20261125_143012UTC_10489750kHz.wav`.
StyXmtr hebt den Pegel nicht an, und auch die Lautstärke wirkt nur am
Lautsprecher: Bei 10 % ist die Aufnahme so laut wie bei 100 %.

Während Sie senden, nimmt Record auch Ihr Mikrofon auf, und zwar so, wie es
hinausgeht: nach Mic NR, Equalizer, Verstärkung und Mic Mute. Voice-Keyer und
Play landen ebenso in der Datei. Empfang und Mikrofon stehen gemischt in einer
Spur. Über QO-100 hören Sie sich darin deshalb zweimal, direkt und etwa eine
Viertelsekunde später vom Satelliten. In den Datenarten nimmt Record nur den
Empfang auf, und die I/Q-Aufnahme enthält nie das Mikrofon.

**▶ Play** sendet die letzte Aufnahme sofort. Mit **File …** wählen Sie
stattdessen eine andere WAV- oder MP3-Datei, gesendet wird sie dann mit Play.
Während der Wiedergabe zeigt der Knopf, wie lange sie noch dauert. Ein zweiter
Klick, die PTT oder die VOX brechen ab.

Die Wiedergabe nimmt denselben Weg wie der Voice-Keyer. Die PTT geht an, und
die Datei tritt an die Stelle des Mikrofons. Sie läuft durch Equalizer,
Mic Mute und die Einstellungen unter Senden. Nur +20 dB und die Verstärkung
des Mikrofons wirken nicht, denn die Datei ist schon voll ausgesteuert. In
USB-D, LSB-D, CW-D und CW-R-D sendet Recording nicht, und während der
Voice-Keyer sendet, auch nicht.

Ordner und Format legen Sie unter *Einstellungen > Audio* fest (Abschnitt 10).
Ohne eigene Wahl liegen die Aufnahmen im Ordner `StyXmtr/Aufnahmen` in Ihrem
Benutzerordner. MP3 speichert StyXmtr mit 64 kbit/s mono.

**Zeile I/Q.** Darunter nimmt StyXmtr auf Wunsch das ganze Spektrum auf, das
der Pluto abtastet, nicht nur den Ton. Später spielen Sie es ab, als wäre es
live. So arbeitet auch Data (IQ) Recording in SDR Console.

**● IQ Record** startet die Aufnahme, ein zweiter Klick beendet sie. Daneben
stehen Größe und Zahl der Teile. Die Datei liegt im selben Ordner wie die
Tonaufnahmen und heißt nach Datum, Uhrzeit in UTC und der Mitte des Spektrums,
etwa `20261125_143012UTC_10489750kHz_IQ.wav`. Sie hat zwei Kanäle, I und Q, und
wird über 4 GB zu RF64. Bei 1,344 MS/s fallen mit 16 Bit rund 19 GB je Stunde
an. Mit Teilung heißen die Dateien `_001`, `_002` und so weiter. Kommt die
Platte nicht mit, meldet die Zeile verlorene Blöcke.

**▶ IQ Play** spielt die letzte I/Q-Aufnahme, **IQ File …** wählt eine andere.
Die Datei tritt dann an die Stelle des Pluto. Wasserfall, Demodulation, Filter
und S-Meter arbeiten wie live, und Sie stimmen innerhalb der Aufnahme frei ab.
Geteilte Aufnahmen hängt IQ Play von selbst aneinander. Der Knopf zeigt die
Restzeit. Am Ende oder nach einem zweiten Klick kehrt StyXmtr zum Pluto zurück,
auf die Frequenz von vorher.

Ein paar Grenzen gibt es. IQ Play braucht den angeschlossenen Pluto, denn er
gibt den Takt vor, und die Aufnahme muss dieselbe Abtastrate haben. Während
der Wiedergabe sendet StyXmtr nicht und nimmt auch nichts Neues auf. Läuft das
Rig an einem anderen Rechner im Netz, etwa am Pi an der Schüssel, gibt es die Zeile
I/Q nicht. Fremde WAV-Dateien mit I und Q spielt StyXmtr ebenfalls, wenn die
Mittenfrequenz im Dateinamen steht, etwa `10489.550MHz` oder `10489550kHz`.

### 7.8 Bereich HamDRM: Bilder und Dateien senden und empfangen

HamDRM ist digitales SSTV, so wie es EasyPal und QSSTV benutzen. Das Bild
kommt entweder genau so an, wie es gesendet wurde, oder mit Lücken, die Sie
nachfordern können. Rauschen im Bild wie bei analogem SSTV gibt es nicht. Der
Bereich hat drei Spalten: Senden mit, Zum Senden und Aktuelles Bild.
Auch kleine Dateien gehen auf diesem Weg.

**Hinweis:** HamDRM ist experimentell. Das Senden ist über QO-100 geprüft. Ein Bild, eine Nachricht und
eine Datei kamen über einen WebSDR vollständig an. Mit EasyPal und QSSTV ist der
Austausch am Rechner geprüft. Empfang und Nachfordern mit einer zweiten Station
über Funk stehen noch aus.

![Der Bereich HamDRM. Links die Einstellungen fürs Senden, rechts ein Bild, das gerade ankommt.](images/de/hamdrm.png)

**Empfangen.** Stellen Sie USB-D ein. Auf QO-100 erledigt das im Digitalbereich
*Mode Follow Bandplan* (Abschnitt 5.1). USB geht auch, schalten Sie dort aber NR und
Auto-Notch aus, beide schaden dem Signal. **REQ Auto** sendet nur in USB-D und LSB-D.
**Receive** startet die Suche. Mode, QAM und Breite
erkennt StyXmtr selbst. Rechts neben dem Bild zeigt ein Balken jedes Segment,
das schon da ist. Rufzeichen, Dateiname und die Daten des
Signals stehen im selben Rahmen wie das Bild, rechts davon. Sendet die Gegenstation ohne RS, wächst auch das Bild mit, erst
verwaschen, dann scharf. **Large** zeigt es groß in einem eigenen Fenster.
Ist alles angekommen, steht dort „vollständig“, und der Balken ist ganz grün. Mit RS geht das schon, bevor das letzte Segment da ist.

**Folder** wechselt vom Bild zur Liste der empfangenen Bilder und Dateien. Ein Klick
auf einen Eintrag zeigt ihn an, ein weiterer auf Folder führt ohne Auswahl zurück.
Die Dateien liegen im Ordner `HamDRM` bei den Aufnahmen (Abschnitt 7.7). Ein
Doppelklick auf das Bild öffnet ihn. Den Dateinamen vergibt StyXmtr aus Uhrzeit, Frequenz und
Rufzeichen. Was weder Bild noch erlaubte Datei ist, wird verworfen. Während Sie senden, pausiert der
Empfang. Receive ist nach der Installation an, das Warten kostet kaum
Rechenzeit, und so verpassen Sie keine Sendung. Schalten
Sie es aus, bleibt es auch nach dem nächsten Programmstart aus. Auch der **Preset** für
leistungsschwache Rechner schaltet es aus.

**Senden.** **Add …** nimmt Bilder in die Liste auf, gesendet werden die mit
Haken. Beide Listen zeigen zu jedem Bild eine kleine Vorschau, bei Dateien die
Endung. StyXmtr verkleinert die Bilder vorher und zeigt die Sendedauer in der Taste
**Send** an. Send sendet eins nach dem anderen, **Stop** bricht sofort ab.
Was gesendet ist, verliert seinen Haken und geht beim nächsten Send nicht noch
einmal hinaus. Stellen Sie unter **Repeat** eine Zeit ein, bleiben die Haken
stehen, und die Runde beginnt nach dieser Zeit von vorn, bis Sie Stop drücken. Ab
Werk steht Repeat auf „Aus“. Ist Receive an und kommt
gerade ein Bild herein, wartet sie so lange.

Während der Sendung steht rechts im Rahmen der Sendeliste ein roter Balken. Er ist am Anfang
voll und leert sich, bis alles draußen ist. Daneben lesen Sie, wie viel zu senden ist,
wie viel schon gesendet ist, wie lange die Sendung dauert und wie lange sie noch läuft.

Zum Senden braucht StyXmtr Ihr Rufzeichen aus den Einstellungen. Gesendet wird
in USB-D oder LSB-D. Steht eine andere Betriebsart an, ist
**Send** gesperrt, und StyXmtr nennt darunter den Grund. Mikrofon und Roger-Peep bleiben aus. Dauert ein Bild
länger als der PTT-Timer erlaubt (ab Werk 5 Minuten), sperrt StyXmtr das
Senden. Die Frequenz wählen Sie selbst, StyXmtr
schränkt HamDRM nicht auf einen Teil des Bandplans ein.

| Auswahl | Wirkung |
|---|---|
| Mode | A ist am schnellsten, B hält Mehrwege besser aus, E am besten |
| QAM | 4 kommt am sichersten an und reicht ab knapp 6 dB S/N. 16 und 64 sind schneller, brauchen aber mehr: 16 ab 11 dB, 64 ab 16 dB, jeweils in Mode A |
| Width | Breite des Signals, 2,3 oder 2,5 kHz |
| RS | Fehlerschutz über das ganze Bild. RS1 ersetzt bis zu 12 % verlorene Segmente, RS2 25 %, RS3 37 %, RS4 50 %. Dafür dauert die Sendung länger |
| Size | längere Seite des Bildes, 320 bis 1280 Pixel. Kleinere Bilder bleiben, wie sie sind. Mit 1280 Pixeln dauert ein Bild lange: mit 4-QAM gut sieben Minuten, also länger als der PTT-Timer ab Werk erlaubt, mit 16-QAM gut drei Minuten, in Mode A mit RS1 und *Normal* |
| Quality | *High* sieht besser aus und dauert länger |

Ab Werk stehen A, 4-QAM und RS1. Ein typisches Bild mit 320 Pixeln braucht so
knapp eine Minute.

Kleine Bilder schickt StyXmtr immer ohne RS, auch wenn RS gewählt ist. EasyPal
zeigt so kurze Sendungen mit RS oft nicht an. Mit RS1 liegt die Grenze in Mode A
bei etwa 3 kB mit 4-QAM, 8 kB mit 16-QAM und 12 kB mit 64-QAM. Fehlt etwas, hilft
**Resend**.

Achten Sie auf den Pegel. Das Signal hat hohe Spitzen und verträgt keine
Übersteuerung. Meldet der Bereich, dass ALC oder Begrenzer eingreift, nehmen
Sie die Leistung zurück. Auf QO-100 gilt wie immer: nicht lauter als die Bake.

Auf QO-100 senden Sie in USB-D. In LSB-D liegt Ihr Signal unterhalb der
eingestellten Frequenz, und wer dort in USB zuhört, empfängt nichts. Für Mode A
mit 4-QAM braucht die Gegenstation knapp 6 dB S/N, über Funk kam ein Bild mit
7 dB vollständig an. Nehmen Sie auf QO-100 am besten 4-QAM: Für 64-QAM müsste Ihr
Signal gut 10 dB stärker sein und läge dann meist über der Bake.

**Eigene Sendung mitlesen.** QO-100 ist ein Duplexsatellit, Sie können sich also
selbst zusehen. Setzen Sie den Haken **Eigene Sendung mitlesen** und schalten Sie
Receive an. Beim Senden zeigt „Aktuelles Bild“ dann, was vom Satelliten
zurückkommt, mit Segmenten und S/N. Daran stellen Sie die Leistung ein: Reicht das
S/N knapp, geben Sie etwas mehr, bleiben Sie aber unter der Bake. Gespeichert wird
davon nichts. Lag vorher ein Bild mit Lücken da, steht es nach der Sendung wieder
dort. Auf anderen Bändern wirkt der Haken nicht. Das S/N gilt für Ihre eigene
Station, bei der Gegenstation kann es anders sein.

**Empfehlung.** Nach einer mitgelesenen Sendung weiß StyXmtr, wie stark Sie über
QO-100 ankommen, und schlägt unter „Senden mit“ das schnellste Verfahren vor, das
noch sicher durchkommt. **Apply** stellt Mode, QAM und RS so ein. Von allein ändert
sich nichts.

| S/N | Empfehlung |
|---|---|
| unter 8 dB | A, 4-QAM, RS2, das Signal ist schwach |
| 8 bis 14 dB | A, 4-QAM, RS1 |
| 14 bis 19 dB | A, 16-QAM, RS1 |
| ab 19 dB | A, 64-QAM, RS1 |

Darin stecken 3 dB Reserve. Ändern Sie die Sendeleistung oder das Band, gilt die
Messung nicht mehr, und StyXmtr bittet um eine neue. Hört die Gegenstation schlechter
als Sie, nehmen Sie lieber eine Stufe weniger.

**Dateien.** Neben Bildern nimmt **Add …** auch `.txt`, `.adi`, `.csv`, `.gpx` und
`.pdf` auf. Sie gehen unverändert hinaus, Size und Quality gelten nur für Bilder.
Behalten Sie die Sendedauer im Blick: Schon 20 kB brauchen mit A und 4-QAM rund
eineinhalb Minuten.

Empfangene Dateien stehen mit ihrer Endung in der Liste und liegen im Ordner
`HamDRM/Files`. StyXmtr speichert sie nur und öffnet sie nie. Eine Datei kommt
von einer fremden Station, sehen Sie also genau hin, bevor Sie sie öffnen. EasyPal
und QSSTV nehmen alle fünf Arten an. EasyPal zeigt Text selbst an und kann
andere Dateien gleich mit dem Programm öffnen, das dafür eingestellt ist.

**Nachrichten.** Rechts neben dem aktuellen Bild schreiben Sie kurze Texte, etwa „599,
danke für das Bild, 73“, bis zu 200 Zeichen. Ist das Fenster dafür zu schmal, stehen
die Nachrichten unter den drei Spalten. **Send** beim Textfeld schickt den Text einmal. Auch ein Satz braucht gut 20 Sekunden, weil
Vorlauf und Kopf immer gleich lang sind. Eigene Nachrichten stehen mit Ihrem
Rufzeichen und in gedämpfter Schrift in der Liste. Die neueste steht oben, ältere erreichen Sie über
die Scrollleiste. **Stop** unter Zum Senden bricht ab, der Text bleibt dann im Feld.

**Mit Enter senden.** Drücken Sie im Textfeld die Eingabetaste, sendet StyXmtr die
Nachricht nur auf einer freien Frequenz. Frei heißt: Seit 3 Sekunden kommt kein
Signal des Verfahrens an, und das S/N im Filter liegt unter 3 dB. Ist die Frequenz
belegt, bleibt der Text im Feld, und darunter steht ein Hinweis. Ein sehr leises
Signal erkennt StyXmtr so nicht, hören Sie also selbst mit hin. **Send** sendet
immer sofort.

EasyPal zeigt Ihre Nachrichten an, und was dort mit *Send Text* hinausgeht, erscheint
in StyXmtr. Umlaute kommen richtig an. Schriften, die EasyPal nicht kennt, etwa
Kyrillisch, liest nur StyXmtr. Empfangene Nachrichten liegen auch als `.txt` in
`HamDRM/Files`. Die Liste selbst ist nach dem Beenden leer.

**Fehlende Segmente.** Hat Ihr Bild Lücken, fordert **REQ Missing** sie bei
der sendenden Station an. Dafür geht StyXmtr kurz auf Sendung. Bis die Nachsendung da ist, bleiben Bild
und Balken mit den Lücken stehen. Umgekehrt erscheint **Resend**, wenn eine andere
Station Segmente eines Ihrer Bilder braucht. Darunter stehen Rufzeichen, Anzahl
und Dauer. Fragen mehrere Stationen, fasst StyXmtr die Wünsche zusammen, eine
Nachsendung hilft dann allen. Ohne den Haken **REQ Ack Auto** sendet
StyXmtr nie etwas von selbst nach.

**Mehrere Bilder mit Lücken.** Schickt eine Station mehrere Bilder hintereinander,
warten Sie das Ende der Serie ab und klicken Sie dann einmal auf **REQ Missing**.
StyXmtr fragt alle lückenhaften Bilder nacheinander ab, jedes einmal, das zuletzt
gehörte zuerst. Das geht auch, wenn das letzte Bild vollständig ist. Wie viele noch
offen sind, steht neben der Taste. Vor jeder weiteren Anforderung wartet StyXmtr auf
die Nachsendung und zeigt den Countdown an, **Stop** bricht ab. Kommt keine Antwort,
geht es nach rund 20 Sekunden mit dem nächsten Bild weiter. Wechseln Sie die Frequenz
oder die Betriebsart oder schließen Sie den Bereich, fragt StyXmtr nicht weiter.
Mit **REQ Auto** läuft das Ganze ohne Klick. StyXmtr merkt sich die letzten acht
Übertragungen, solange Receive an bleibt, und fragt nur nach Bildern der letzten
Stunde auf derselben Frequenz.

**REQ Auto.** Mit diesem Haken fordert StyXmtr fehlende Segmente
ohne Klick an. Es wartet nach dem Ende der Sendung 5 bis 8 Sekunden und zeigt den
Countdown an, **Stop** bricht ab. Die Wartezeit ist jedes Mal etwas anders, damit
nicht mehrere Stationen gleichzeitig senden. Je Bild gehen höchstens zwei
Anforderungen hinaus, die zweite frühestens nach rund 20 Sekunden, wenn nichts Neues
kam. Haben Sie inzwischen die Frequenz gewechselt, sendet StyXmtr nicht. Hören Sie
trotzdem auf die Frequenz: StyXmtr erkennt dort nur HamDRM, kein Gespräch in SSB.
Schalten Sie den Haken nur ein, solange Sie an der Station sind. Nach jedem
Programmstart ist er aus.

**REQ Ack Auto.** Mit diesem Haken schickt StyXmtr angeforderte Segmente
ohne Klick auf **Resend** hinaus. Es wartet, bis 10 Sekunden lang niemand mehr
HamDRM sendet, damit alle Stationen anfordern können und eine Nachsendung für alle
reicht. Den Countdown sehen Sie unter **Send**, **Stop** bricht ab. Je Bild sendet
StyXmtr höchstens dreimal nach, danach entscheiden Sie selbst mit **Resend**. Das
geht nur mit eingeschaltetem Receive und auf der Frequenz, auf der das Bild
hinausging. Auch hier gilt: Hören Sie auf die Frequenz, und schalten Sie den Haken
nur ein, solange Sie an der Station sind. Er geht aus, sobald Sie den Bereich HamDRM
schließen, und ist nach jedem Programmstart aus.

**Selbsttest.** Damit probieren Sie REQ und Resend über QO-100 allein aus. Haken Sie
ein Bild in der Liste an, schalten Sie **Receive**, **Selbsttest**, **REQ Auto** und
**REQ Ack Auto** ein und drücken Sie **Send**. StyXmtr behandelt Ihre Sendung dann
wie die einer anderen Station und wirft beim Empfang absichtlich ein Stück davon
weg. Ausgesendet wird das Bild vollständig. Danach fordert es das fehlende Stück an,
hört die eigene Anforderung über den Satelliten und sendet das Stück nach. Ohne die
beiden Haken klicken Sie selbst auf **REQ Missing** und **Resend**. Mit Dateien geht
es genauso.

StyXmtr geht dabei bis zu dreimal auf Sendung, hören Sie also vorher auf die
Frequenz. Gespeichert wird nichts, auch nicht in „Empfangen“. Hört StyXmtr eine
andere Station, endet der Test. Er geht nur auf QO-100, und der Haken ist aus,
sobald Sie den Bereich schließen, und nach jedem Programmstart. Wie es zugeht, wenn
mehrere Stationen gleichzeitig anfordern, zeigt der Test nicht. Der Test braucht
Duplex: Steht das Radio auf *Simplex* (Abschnitt 3.1), ist der Haken gesperrt.

**Nachrichten im Selbsttest.** Schicken Sie bei eingeschaltetem Selbsttest eine
Nachricht, steht sie zweimal mit Ihrem Rufzeichen in der Liste: in gedämpfter Schrift, wie
sie hinausging, und in normaler Schrift, wie sie über den Satelliten zurückkam. Eine Lücke baut StyXmtr
hier nicht ein.

Nachsenden geht für die letzten acht Bilder seit dem Programmstart. Lassen Sie
Receive an, bis das Bild vollständig ist: Beim Ausschalten gehen die schon
empfangenen Segmente verloren.

### 7.9 Bereich ALT-Modem: schneller oder mit weniger Signal

ALT steht für **Adaptive LDPC Transfer**. Das ist ein eigenes Verfahren von StyXmtr
für Bilder, kleine Dateien und Nachrichten. LDPC ist ein Fehlerschutz, den auch das
Satellitenfernsehen benutzt: Der Sender gibt so viel Zusatzinformation mit, dass der
Empfänger gestörte Stellen selbst ausrechnet. „Adaptiv“ heißt, dass Sie zwischen
sechs Stufen wählen, von langsam und sicher bis schnell. Ihr Vorteil: Beim gleichen
Signal geht ein Bild etwa doppelt so schnell hinaus wie mit HamDRM. Oder Sie kommen
noch durch, wo HamDRM nicht mehr reicht.

**Hinweis:** Das ALT-Modem ist experimentell, und die Gegenstation braucht ebenfalls
StyXmtr. EasyPal und QSSTV verstehen es nicht. Drei der sechs Stufen sind über
QO-100 geprüft. Bei gleicher Leistung kam QPSK dort noch vollständig an, als HamDRM
schon Lücken hatte. Nachfordern und Nachrichten haben dort im Selbsttest
funktioniert, mit einer zweiten Station ist beides noch nicht geprüft.

Das Verfahren ist offen. Wie das Signal genau aufgebaut ist, steht in Kapitel 17,
damit auch andere Programme es senden und lesen können.

![Der Bereich ALT-Modem. Er ist aufgebaut wie HamDRM, links stehen nur vier Auswahlen.](images/de/alt_modem.png)

Der Bereich ist aufgebaut wie HamDRM (Abschnitt 7.8) und bedient sich genauso:
**Receive**, die Liste zum Senden, **Folder**, **Large**, **Repeat**, **Eigene Sendung
mitlesen**, **Selbsttest**, **REQ Missing**, **REQ Auto**, **Resend**, **REQ Ack Auto** und die Nachrichten.
Auch hier gelten USB oder USB-D, NR und Auto-Notch aus, und nicht lauter als die Bake.

**Eigene Sendung mitlesen** zeigt beim Senden über QO-100, was vom Satelliten
zurückkommt: Bild, Segmente und S/N. Daran sehen Sie, ob Ihre Leistung reicht, und
StyXmtr kann Ihnen danach eine passende Stufe empfehlen.

**Selbsttest** ist zum Üben da, wenn keine Gegenstation zur Hand ist. Ihre eigene
Sendung zählt dann wie die einer anderen Station, und von Bildern und Dateien geht
beim Empfang absichtlich ein Stück verloren. Das Stück ist so groß, dass auch die
Reserveblöcke es nicht ersetzen. So probieren Sie REQ und Resend allein aus. Für
normale Verbindungen lassen Sie den Haken weg. Die Schritte stehen in Abschnitt 7.8.

Anders als in HamDRM ist nur Folgendes:

* **Mode** ersetzt Mode, QAM und Width und gilt nur für Ihre eigene Sendung. Im
  Empfang müssen Sie nichts einstellen, StyXmtr erkennt die Stufe von selbst. Jeder
  Block bringt dafür eine eigene Kennung mit. Die Gegenstation darf die Stufe also
  jederzeit wechseln, und Sie können auch mitten in einer Sendung einsteigen. Die Blöcke
  davor fordern Sie dann nach.
* **Reserve** hängt zusätzliche Blöcke ans Ende der Sendung. Ein Block ist ein Stück
  des Bildes, je nach Stufe 2 bis 9 Sekunden lang. Jeder Reserveblock ersetzt einen
  beliebigen Block, der unterwegs verloren ging, etwa durch eine kurze Störung. So kommt
  ein Bild oft vollständig an, ohne dass jemand nachfordern muss. Ab Werk sind es 10 %,
  bei einem Bild aus 12 Blöcken also einer, mit 20 % sind es zwei. *off* schaltet die
  Reserve ab. Nachrichten, Nachsendungen und Bilder aus weniger als fünf Blöcken gehen
  bei 10 % ohne Reserve hinaus.
* Die Gegenstation darf bis zu 320 Hz neben Ihrer Frequenz liegen, bei HamDRM nur
  140 Hz. Ihr Empfangsfilter muss das Signal natürlich durchlassen. Mit FIL 0 in USB-D
  ist das der Fall.
* Der Empfang zählt in kB statt in Segmenten. Der Balken teilt die Datei in
  gleich große Stücke.
* Beim Senden zeigt rechts in der Sendeliste ein roter Balken, wie viel noch fehlt. Er
  ist am Anfang voll und am Ende leer. Daneben stehen Datenmenge, schon gesendete
  Menge, Dauer und Restzeit, wie im Bild unten.
* Nachrichten sind schnell draußen: Mit QPSK 1/2 braucht ein kurzer Satz gut 2 Sekunden,
  ein Text mit 200 Zeichen gut 4 Sekunden. Bei HamDRM sind es rund 20 Sekunden.
* Eine Nachsendung geht von selbst eine Stufe sicherer hinaus als das Bild. Die
  schnelle Stufe war ja offenbar zu schnell.
* Ein Bild baut sich in zwei Schritten auf: Früh sehen Sie das ganze Motiv, noch
  unscharf. Dann wird es von oben nach unten Streifen für Streifen scharf, bei 640 ×
  480 Pixeln in acht Streifen. Fehlt ein Stück, bleibt nur der Streifen unscharf, in
  dem es liegt.
* Dafür gibt es ein eigenes Bildformat. Bei 640 Pixeln braucht es im Mittel etwa halb
  so viele Daten wie JPEG 2000 bei HamDRM. Eine ältere StyXmtr-Version kann diese
  Bilder nicht lesen, bringen Sie also beide Stationen auf denselben Stand.
* **REQ Auto** wartet nur 4 bis 7 Sekunden und **REQ Ack Auto** 9 Sekunden, denn das
  ALT-Modem erkennt eine andere Sendung schneller als HamDRM.
* Empfangenes liegt im Ordner `ALT-Modem`. Bilder im eigenen Format speichert StyXmtr
  als PNG, sehr große als JPEG. So lassen sie sich mit jedem Programm öffnen.

![Eine Sendung läuft. Rechts in der Liste leert sich der rote Balken, daneben stehen Mengen und Zeiten.](images/de/alt_modem_tx.png)

| Mode | Empfohlen bei einem S/N | Dauer für ein Bild mit 640 × 480 Pixeln, *Normal* |
|---|---|---|
| BPSK 1/2 | unter 2,3 dB | 1:40 min |
| QPSK 1/2 | ab 2,3 dB | 0:50 min |
| QPSK 3/4 | ab 5,4 dB | 0:35 min |
| 8PSK 2/3 | ab 8 dB | 0:25 min |
| 16APSK 2/3 | ab 10,3 dB | 0:20 min |
| 16APSK 3/4 | ab 12 dB | 0:20 min |

Die Zeiten gelten ohne Reserve, die 10 % ab Werk kosten bei so einem Bild meist einen Block mehr. Sie sind Mittelwerte. Je nach Motiv dauert es halb so lang oder knapp doppelt
so lang. In den S/N-Werten stecken 2 dB Reserve. Unter −0,8 dB ist auch BPSK 1/2 nicht mehr sicher,
dann hilft nur mehr Leistung. Ab Werk stehen QPSK 1/2, 10 % Reserve, 640 Pixel und *Normal*. Lesen Sie Ihre
Sendung über QO-100 mit, schlägt StyXmtr danach die passende Stufe vor, und
**Apply** stellt sie ein.

**Was der Offset in Hz bedeutet.** Neben Mode und S/N steht beim Empfang ein Wert wie
*+25 Hz*. Das ALT-Modem sendet immer um 1550 Hz im Ton. Kommt ein Signal bei 1575 Hz
an, zeigt StyXmtr +25 Hz. In USB heißt Plus: Die Gegenstation liegt höher als Ihre
Empfangsfrequenz. Gemessen wird an den bekannten Symbolen, die in jedem Block
stecken. Der Wert erneuert sich deshalb mit jedem fehlerfrei gelesenen Block und bleibt
danach stehen.

Darin steckt alles, was die beiden Stationen auseinanderbringt: die Sendefrequenz der
Gegenstation, Ihre eigene Empfangsfrequenz mit RIT und der Rest an LNB-Drift, den die
Bakenkorrektur übrig lässt. Wer von beiden danebenliegt, verrät der Offset nicht.
Nachstellen müssen Sie nichts, bis ±320 Hz rechnet der Empfänger ihn selbst heraus.

Lesen Sie Ihre eigene Sendung über QO-100 mit, fällt die Gegenstation weg. Sind RIT
und XIT aus und ist die Bake gerastet, sehen Sie im Wesentlichen Ihren eigenen
Sendefehler. Genau ausmessen und abgleichen können Sie ihn mit **QTOC** (Abschnitt 7.1).

## 8. QO-100: Bake und Multimedia-Bake

### 8.1 Bereich Baken-Sync.

Der LNB an Ihrer Schüssel wandert mit der Temperatur, manchmal um einige kHz.
Ohne Gegenmittel würden alle Stationen langsam durch den Wasserfall ziehen.
StyXmtr sucht deshalb nach dem Öffnen die Baken des Transponders und verfolgt
die mittlere Bake. Es misst, wie weit sie von ihrem Sollwert 10489,750 MHz
abweicht, und rechnet diese Abweichung im Empfang heraus.

Neben der Drift des LNB-Oszillators (LO) gibt es weitere Frequenzabweichungen,
die auf dem Übertragungsweg entstehen. Auch sie gleicht StyXmtr auf diese Weise
aus:

* **Alterung des OCXO im Satelliten-Transponder:** Sie verschiebt die Frequenz um
  etwa -170 Hz (Stand 12.2026) gegenüber dem Sollwert von 8089,50 MHz.
* **Doppler-Verschiebung:** Der Satellit bewegt sich langsam um seine
  Sollposition. Das ergibt etwa ±30 Hz, periodisch mit einem siderischen Tag.

*Quelle: Hans J. Hartfuss - DL2MDQ*

Links sehen Sie die **Mittlere Bake** in Spektrum und Wasserfall. Liegt die
Suche daneben, klicken Sie auf die Bake. Sie ist dann *festgelegt*, und **Auto**
gibt sie wieder frei. StyXmtr merkt sich das für jedes Radio einzeln. **Decode**
öffnet den Bakentext (Abschnitt 8.2). In der Mitte zeigt **Versatz** die
gemessene Abweichung über die letzten 5, 15 oder 60 Minuten.

Rechts steht der **Zustand**: *sucht*, *gerastet* oder *verloren, gehalten*.
Darunter folgen Versatz, Drift in Hz pro Minute, Trägerabstand, Güte und die
Zahl der Messungen. Steht bei *Feinnachführung* „eingerastet“, hält zusätzlich
eine Regelschleife die Frequenz noch genauer, so wie ein Tempomat, der kleine
Steigungen von selbst ausgleicht.

Die Suche gleicht nur ±600 kHz aus. Hat Ihr LNB einen anderen Oszillator als
9750 MHz, tragen Sie ihn unter *Einstellungen > Radio* ein.

### 8.2 Bakentext

Die mittlere Bake sendet Textzeilen in PSK. Das Fenster zeigt sie je Block mit
Uhrzeit, unkodiert oder mit Fehlerkorrektur gelesen. Ohne eingerastete Bake
gibt es keinen Text.

### 8.3 Bereich MM-Bake

Die Multimedia-Bake von AMSAT-DL sendet knapp unter der oberen CW-Bake
DX-Cluster, die Spektren beider Transponder und AMSAT-Bulletins. StyXmtr liest
sie immer mit, solange der Pluto auf QO-100 steht, egal wo der VFO gerade ist.

Der Bereich zeigt den Empfang (*empfängt*, *zu schwach*, *sucht*), die
Empfangsgüte im Verlauf und die Dateien, die gerade hereinkommen. Die Güte
heißt MER. Stellen Sie sich eine Zielscheibe vor: Je enger die empfangenen
Punkte um die Mitte sitzen, desto höher der Wert. Unter etwa 11 dB kommt nur
noch ein Teil der Rahmen durch. Eine Datei ist erst vollständig, wenn alle
Stücke da sind. Fehlende kommen beim nächsten Durchlauf.

**DX spots** öffnet ein Fenster mit den Spots aus der Bake, der neueste steht
oben. Die Spots erscheinen auch über dem Wasserfall. **History** zeigt alle
abgelegten Dateien, auch aus früheren Sitzungen, und *Show* öffnet eine
einzelne. Fertige Dateien legt StyXmtr im Ordner `mmbeacon` des Datenordners
ab.


## 9. Zusammenarbeit mit anderen Programmen

### 9.1 WSJT-X und FreeDV

Damit WSJT-X oder FreeDV StyXmtr steuern können, spricht StyXmtr das Protokoll
von Hamlibs `rigctld`. Das ist eine Art gemeinsame Sprache, die fast alle
Funkprogramme verstehen. Schalten Sie den Ausgang unter
*Einstellungen > Schnittstellen* ein, oder starten Sie mit `--rigctld`. In
WSJT-X stellen Sie dann ein:

* Rig: *Hamlib NET rigctl*, Adresse `127.0.0.1:4532`
* PTT: *CAT*
* Mode: *Data/Pkt*
* Split: *None*

Den Ton führen Sie über ein virtuelles Kabel (etwa VB-Cable). Das ist eine
Soundkarte, die es nur im Rechner gibt: Was ein Programm hineinspielt, hört
das andere. Unter *Einstellungen > Audio* gibt es dafür einen eigenen Datenweg:
*Ausgang zum Datenprogramm* und *Eingang vom Datenprogramm*. Sobald Sie USB-D
oder LSB-D wählen, nimmt StyXmtr diese Kabel statt Lautsprecher und Mikrofon
und schaltet beim Wechsel zurück wieder um. Wählen Sie dieselben Kabel in
WSJT-X.

Brauchen Sie kein Kabel, etwa weil WSJT-X den Ton über TCI holt oder Sie HamDRM
benutzen, wählen Sie **kein Kabel**. StyXmtr öffnet dann keine Soundkarte.
Recording, HamDRM, ALT-Modem und TCI bekommen den Ton trotzdem. Steht der
Eingang auf *kein Kabel*, bleibt die PTT-Taste gesperrt, denn es käme kein Ton
an. Über TCI, HamDRM und ALT-Modem senden Sie weiter. Dieselbe Wahl gibt es bei
den CW-Daten (Abschnitt 9.6).

Der Ton geht dabei unverändert durch: ohne +20 dB, Equalizer, Verstärkung,
Mic-Mute, AF, AF Mute, VOX, Kompressor und Hochpass. Auch die übrigen Regler
von AF-Set 1 und AF-Set 2 wirken hier nicht. Es gilt ein fester Pegel: Unter
dem Ausgang und unter dem Eingang steht je ein Feld **Pegel** in dB, von −30
bis +12 dB, ab Werk 0 dB. Den Pegel für WSJT-X stellen Sie also dort ein, nicht
mit der Lautstärke.

Damit Sie das gleich sehen, sind diese Tasten und Regler in den
Datenbetriebsarten blass gezeichnet und gesperrt, ebenso der Voice-Keyer. Ihre
Einstellungen bleiben erhalten und gelten wieder, sobald Sie zum Beispiel USB
wählen. Weiter wirken PWR, ALC und der PTT-Timer. Den ganzen Signalweg für Empfang
und Senden zeigt Abschnitt 9.8.

Auf QO-100 kommt der Empfangston in USB-D und LSB-D 0,15 s später als in USB
und LSB. So lange wartet StyXmtr, bis die Bakenkorrektur für genau diesen Moment
vorliegt. Das Zittern des LNB verschwindet damit fast ganz, und HamDRM kommt
schon mit weniger S/N an. In WSJT-X steigt der Wert *DT* um rund 0,15 s, das
stört die Decodierung nicht.

Beim Wechsel in USB-D oder LSB-D schaltet StyXmtr RIT, XIT und die
Rauschsperre (SQL) aus. RIT und XIT können Sie danach wieder einschalten, wenn
Sie sie brauchen.

Bleibt der Datenweg auf „wie Lautsprecher“ und „wie
Mikrofon“, laufen auch die Daten über Lautsprecher und Mikrofon.

WSJT-X tastet über denselben Weg wie die PTT. Mit `--no-tx` sendet es deshalb
genauso wenig.

**Ohne virtuelles Kabel: TCI.** WSJT-X ab Version 3 und einige andere Programme
sprechen auch TCI. Darüber laufen Steuerung, Empfangston und Sendeton in einer
einzigen Verbindung, ein virtuelles Kabel brauchen Sie dann nicht. Schalten Sie
unter *Einstellungen > Schnittstellen* den **TCI-Server** ein, oder starten Sie
mit `--tci`. In WSJT-X stellen Sie ein:

* Rig: *TCI Client RX1*, Adresse `127.0.0.1:50001`
* PTT: *CAT*
* Mode: *Data/Pkt*
* Split: *None*
* *Use TCI Audio* einschalten und WSJT-X danach neu starten

Der Port lässt sich neben dem Schalter ändern, falls ihn schon ein anderes
Programm benutzt. Die Lautstärke, AF Mute und die Pegel unter *Audio* wirken
nicht auf den Ton über TCI. Solange ein Programm über TCI sendet, bleiben
Mikrofon und Dateneingang still. Die Sendeleistung regeln Sie wie gewohnt mit
PWR oder am Regler *Pwr* in WSJT-X.

Für den Ton über TCI gibt es unter dem Port zwei eigene Pegel: **RX-Pegel** für
den Ton zum Programm und **TX-Pegel** für den Ton vom Programm. Beide reichen
von −30 bis +12 dB, ab Werk stehen sie auf 0 dB. Sie wirken sofort und in jeder
Betriebsart. Mit dem RX-Pegel stellen Sie die Pegelanzeige in WSJT-X ein. Ein
kleinerer TX-Pegel senkt auch die Sendeleistung. Was über Vollausschlag
hinausgeht, begrenzt StyXmtr. Ein begrenztes Sendesignal ist verzerrt, wird
breit und stört die Nachbarn. Gehen Sie mit dem TX-Pegel deshalb nur über 0 dB,
wenn das Programm zu leise liefert. Der Hinweis neben den Feldern steht dann in
Warnfarbe.

StyXmtr geht auf Empfang, wenn das Programm die Verbindung verliert, wenn es
drei Sekunden lang keinen Ton mehr liefert oder wenn Sie die PTT-Taste drücken.
Erreichbar ist der Server nur auf demselben Rechner. Spots und CW überträgt er
nicht. Damit Ton ankommt, muss StyXmtr selbst einen Lautsprecher oder Ausgang
öffnen können.

**Bedienen und Anzeigen über TCI.** Ein Programm kann über TCI auch die
Filterbreite, die Lautstärke, AF Mute, NR, Auto-Notch, Squelch und die HW AGC
stellen und TX-Tune einschalten. Es bekommt außerdem das S-Meter, die
Sendeleistung und die Sendefrequenz gemeldet. Ein paar Werte sind anders, als
Sie vielleicht erwarten:

* 0 dB Lautstärke im Programm sind 100 % am Regler *AF*. Lauter wird es nur in
  StyXmtr selbst.
* Beim SSB-Filter verstellt das Programm nur die äußere Kante, die innere bleibt
  beim gewählten Filter.
* `AGC_GAIN` ist in StyXmtr die **HF-Verstärkung** von 0 bis 70 dB. Das wirkt nur
  bei *HW AGC Off*. Läuft die HW AGC, regelt der Pluto selbst, und StyXmtr meldet dem
  Programm keinen Wert.
* Das S-Meter kommt in dBm, S9 sind −93 dBm. Auf QO-100 gilt die Bake als S9, der
  Wert ist dort also ein Vergleich mit der Bake.
* Die Sendeleistung gilt für den Ausgang des Pluto, vor Ihrer Endstufe, und zeigt
  die Spitze. Das SWR misst StyXmtr nicht und meldet deshalb 0.
* Auf QO-100 meldet StyXmtr die Sendefrequenz wie im VFO, also im Downlink.

Schaltet ein Programm TX-Tune ein, sendet StyXmtr mit dem gewählten Tune-Signal.
Bricht die Verbindung ab, geht TX-Tune sofort wieder aus.

**Split über TCI.** Ein Programm sieht beide VFOs, kann beide verstellen und Split
ein- und ausschalten. Kanal 0 ist für das Programm immer der VFO, den Sie hören,
Kanal 1 der andere. Das gilt auch, wenn Sie gerade auf VFO B empfangen. In WSJT-X
geht damit auch *Split: Rig*, und *None* funktioniert weiter wie gewohnt.

Solange gesendet wird, bleibt bei Split die Sendefrequenz stehen, auch wenn ein
Programm sie ändern will. Hat ein Programm Split eingeschaltet und beendet die
Verbindung, schaltet StyXmtr Split wieder aus. Ihr eigenes Split bleibt an.
Manche Programme schalten Split allerdings beim Verbinden selbst aus, WSJT-X zum
Beispiel. Beide VFOs gleichzeitig hören Sie damit nicht. Ist der Dienst an der
Bridge älter, bleibt Split für Programme gesperrt.

**I/Q-Daten über TCI.** Skimmer und Panorama-Programme brauchen nicht den Ton,
sondern einen ganzen Ausschnitt des Bandes. Den holen sie sich als I/Q-Strom
über denselben Port, einzuschalten ist dafür in StyXmtr nichts weiter. Wie breit
der Ausschnitt ist, stellen Sie im Programm ein: 48, 96, 192 oder 384 kHz. Der
Schmalbandtransponder ist 500 kHz breit, auch mit 384 kHz sehen Sie also nur
einen Teil davon.

Beim Start liegt die Mitte des Ausschnitts auf der Empfangsfrequenz. Drehen Sie
danach am VFO, bleibt der Ausschnitt stehen. Er rückt erst nach, wenn Sie sich
um mehr als 40 % der eingestellten Breite von der Mitte entfernen, bei 192 kHz
also um rund 77 kHz. Laufen mehrere Programme, zählt das mit dem schmalsten
Ausschnitt. Die Korrektur nach der Bake gilt auch für die I/Q-Daten. Lautstärke,
Filter, Rauschminderung und die Pegel für TCI wirken darauf nicht.

Rechnet StyXmtr über das Netz, kommen die I/Q-Daten vom Dienst. Bei 384 kHz sind
das gut 12 Mbit/s zusätzlich, über WLAN nehmen Sie besser eine kleinere Breite.
Der Dienst muss dafür so neu sein wie das Programm, ein älterer liefert kein I/Q.

### 9.2 LogRunner am selben Pluto

Unter *Einstellungen > Schnittstellen* schalten Sie **Rig für LogRunner
freigeben** ein. StyXmtr öffnet dann seinen Port 52100. In LogRunners
TRX-Steuerung wählen Sie den Pluto, „PlutoTRX rechnet“ im Netz, die Adresse
`127.0.0.1:52100` und den Schlüssel, der in StyXmtr daneben steht.

Beide sehen dann denselben Wasserfall und hören denselben Empfang. Die PTT
gehört dem, der zuletzt getastet hat. Wer losgelassen oder die Verbindung
beendet hat, nimmt dem anderen nichts weg. Geht LogRunner, läuft StyXmtr
weiter.

### 9.3 Bedienteile und eigene Programme

Über denselben rigctld-Ausgang erreichen Sie fast alles, was StyXmtr als
Schieber, Auswahl oder Knopf anbietet. Gedacht ist das für Bedienteile wie die
Logitech MX Creative Console oder ein Loupedeck, aber auch für eigene Skripte.

Wo Hamlib einen Namen kennt, gilt dieser Name mit Hamlibs Einheiten. `L AF 0.5`
stellt die Lautstärke auf die Mitte des Schiebers, also 100 %. `U ANF 1` schaltet
die Auto-Notch ein. Davon profitieren auch andere Programme, die Hamlib sprechen.
Was Hamlib nicht kennt, hat einen eigenen Namen und rechnet in den Einheiten der
Oberfläche: `L FILTER_WIDTH 1800` setzt die Filterbreite auf 1800 Hz,
`L SCOPE_SPAN s25` den Ausschnitt auf ±25 kHz, `L SCOPE_ZOOM 4x` den Zoom im
Modus FIX auf das Vierfache.

Die wichtigsten Befehle:

* `L`/`l` für Pegel und Auswahlen, `U`/`u` für Schalter. `l ?` und `U ?` listen
  die Namen.
* `J`/`j` und `Z`/`z` für die RIT- und XIT-Ablage, `N`/`n` für den
  Abstimmschritt.
* `V VFOA` oder `V VFOB`, `S 1` für Split, `G` für A = B, A ⇄ B, Bandwechsel und
  einen Schritt auf oder ab.
* `E 3` und dann `G TO_VFO` ruft Speichertaste 3 ab, `G MEM_STORE` legt
  Frequenz und Betriebsart dort ab. `\get_memories` meldet, welche Tasten
  belegt sind.
* `\send_voice_mem 2` spielt M2 des Voice-Keyers, `\stop_voice_mem` bricht ab,
  `\rec_voice_mem 2` nimmt auf.
* `\set_ptt_lease 1000` schaltet für diese Verbindung einen Totmann ein: Wer
  getastet hat, muss sich mit `\ptt_alive` melden, sonst lässt StyXmtr nach
  einer Sekunde los. So bleibt eine PTT-Taste am Bedienteil nicht hängen.
* `\dump_controls` liefert die vollständige Liste mit Wertebereichen. Ein
  Bedienteil kann sich daraus seine Tasten selbst bauen.

Alle Namen, Einheiten und Bereiche stehen in `docs/RIGCTLD.md`.

Senden bleibt an dieselbe Sperre gebunden wie die PTT. Mit `--no-tx` lehnt
StyXmtr auch Leistung, TX-Tune und das Abspielen des Voice-Keyers ab. Anders
als die PTT laufen TX-Tune und Voice-Keyer weiter, wenn die Verbindung endet.
So kann ein Skript einen Speicher starten und sich gleich wieder abmelden.
TX-Tune endet nach spätestens 90 Sekunden, der Voice-Keyer am Ende der
Aufnahme. Mit *Wiederholen* läuft er, bis Sie ihn anhalten.


### 9.4 MIDI-Controller

Ein MIDI-Controller mit Drehgebern, Tasten und Fadern bedient StyXmtr so gut
wie die Maus, und das schon für wenig Geld. StyXmtr nimmt jeden Controller an.
Sie zeigen ihm einmal, welcher Regler was tun soll, und es merkt sich das. Für
zwei verbreitete Geräte liegt eine fertige Belegung bereit.

Unter *Einstellungen > MIDI* wählen Sie zuerst den **Eingang**. Ist das Gerät
angesteckt, öffnet StyXmtr es sofort. Stecken Sie es später an, merkt StyXmtr
das nach spätestens einer halben Sekunde. Daneben zeigt **Zuletzt** die
letzte Meldung des Geräts, etwa „CC 1, Kanal 1, Wert 65“. Daran sehen Sie
gleich, ob und was der Controller sendet.

![Einstellungen, Seite MIDI.](images/de/settings_midi.png)

**Lernen.** Wählen Sie unter *Neue Belegung* eine Funktion, drücken Sie
*Lernen* und bewegen Sie dann den Regler oder drücken Sie die Taste. Einen
Drehgeber drehen Sie dabei ein paar Rasten nach rechts. Daran erkennt
StyXmtr, wie er zählt. Während des Lernens geht nichts an den Pluto, auch
nicht von einer PTT-Taste. War der Regler schon belegt, zieht er zur neuen
Funktion um.

Unten stehen alle Belegungen mit ihrer **Art**: *Taste*, *Regler (absolut)*
oder Drehgeber. Hersteller zählen eine Raste am Drehgeber auf drei Weisen. Die
Liste nennt sie nach den Werten für eine Raste nach rechts und nach links:
*Drehgeber 1/127*, *Drehgeber 65/63* und *Drehgeber 1/65*. Die erste und die
dritte sehen beim Rechtsdrehen gleich aus. Läuft ein Drehgeber nach links
falsch, stellen Sie die Art hier um. *Entfernen* löscht eine Belegung. Alles
gilt sofort und bleibt nach dem Neustart.

**Was die Funktionen tun.** Die meisten entsprechen einem Schieber, einer
Auswahl oder einem Knopf im Fenster. Ein Drehgeber verstellt einen Pegel
Schritt für Schritt, ein Fader über den ganzen Bereich, und eine Taste auf
einer Auswahl blättert eine weiter. Einige verhalten sich wie am Dialpad der
Logitech-Konsole:

* **VFO-DYN** stimmt je Raste um 1 Hz ab, wenn Sie langsam drehen, und
  schneller um 10 Hz, 100 Hz oder 1 kHz. Drehen Sie zurück oder halten Sie
  kurz an, sind es sofort wieder 1 Hz. Der Unterstrich in der Frequenzanzeige
  steht dabei auf 1 Hz.
* **VFO (eigener Schritt)** stimmt je Raste um seinen Schritt ab. Den wählen
  Sie mit *VFO STEP UP* und *VFO STEP DOWN* oder mit den Tasten *Schritt 1 Hz*
  bis *Schritt 100 MHz*.
* Ein **absoluter Regler am VFO** geht auch, wenn das Gerät keine Drehgeber
  hat. Jede Änderung zählt dann als Raste. An seinen Enden stößt er aber an.
* Gehalten **wiederholen** *Schritt höher* und *tiefer* alle 0,1 s, die
  Lautstärke in Schritten zu 5 % alle 0,15 s, *Speicher auf* und *ab* sowie
  *VFO STEP* alle 0,4 s und *Band auf* und *ab* alle 0,5 s.
* **AF-Set 1** und **AF-Set 2** schalten Lautsprecher und Mikrofon um
  (Abschnitt 4.1). Die Taste des gültigen Sets leuchtet, wenn das Gerät LEDs hat.
* **Speicher 1 bis 10**: Kurz drücken ruft den Speicher ab. Halten Sie eine
  halbe Sekunde, legt StyXmtr Frequenz, Betriebsart, Filter, NR und SQL dort ab.
* **Voice-Keyer M1 bis M8**: Kurz drücken spielt den Speicher ab. Halten Sie
  eine halbe Sekunde, beginnt die Aufnahme. Der nächste Druck auf dieselbe
  Taste beendet sie.
* **MR1 bis MR8 an/aus**: Kurz drücken schaltet den Memory-Receiver. Halten Sie
  eine halbe Sekunde, speichert er wie im Fenster den VFO. **MR1 bis MR8 Ton an/aus**
  hält seinen Ton im Lautsprecher, der nächste Druck gibt ihn wieder frei. Das
  geht nur, solange der Empfänger an ist. *MR1 > VFO* arbeitet wie
  die Taste MR > VFO im Fenster (Abschnitt 6.4).
* **Roger-Peep**, **CW-ID** und **QTOC-Decode** schalten an und aus. *QTOC senden*
  startet die Messung oder bricht sie ab, *QTOC Apply* übernimmt den Wert.
* **PTT (halten)** sendet nur, solange die Taste unten ist, höchstens so lange am Stück, wie der PTT-Timer erlaubt (ab Werk 5 Minuten, Abschnitt
  10). Zieht jemand das Kabel, nimmt StyXmtr die PTT sofort zurück. Mit
  `--no-tx` sendet StyXmtr auch über MIDI nicht.
* **PTT (rastend)** geht beim ersten Druck auf Senden und beim zweiten wieder
  auf Empfang, wie der PTT-Knopf in StyXmtr. Sendet StyXmtr schon, etwa über
  den Knopf, geht ein Druck auf Empfang. Auch hier gilt der PTT-Timer. Steht er auf 0, sendet StyXmtr ohne zeitliche Grenze. Zieht jemand das Kabel, geht StyXmtr
  sofort auf Empfang.

**LEDs und Leuchtringe.** Wählen Sie unter **Ausgang** das Gerät noch einmal,
dann zeigt der Controller, was gilt. Tasten leuchten für eingeschaltete
Schalter, die gültige Betriebsart, VFO A oder B, den gültigen Speicher, den
gewählten Schritt und Bake automatisch. Voice-Keyer, Tune und PTT leuchten,
solange gesendet oder aufgenommen wird. Leuchtringe und Motorfader folgen dem
Pegel, auch wenn Sie ihn mit der Maus verstellen. Einen Regler, an dem Sie
gerade drehen, lässt StyXmtr dabei eine Drittelsekunde in Ruhe. Ab Werk
schaltet StyXmtr eine LED mit dem Wert 127 ein. Braucht ein Gerät einen
anderen Wert, steht er in seiner Vorlage. Farben steuert StyXmtr nicht.

**Vorlagen.** Unter **Vorlage** wählen Sie eine fertige Belegung und drücken
*Übernehmen*. Sie ersetzt die ganze bisherige Belegung. Danach ändern Sie
sie wie gewohnt. Ist noch nichts belegt, wählt StyXmtr die passende Vorlage
beim Anstecken selbst, am Namen des Geräts.

Mitgebracht sind zwei Vorlagen. Wir haben sie aus den Werkseinstellungen der
Hersteller abgeleitet und noch an keinem echten Gerät geprüft. Deshalb tragen
sie „ungeprüft“ im Namen.

* **Behringer X-Touch Mini**: im Standard-Modus auf Kanal 11. Seine
  Drehgeber senden ab Werk absolute Werte. Zum Abstimmen stellen Sie sie im
  X-Touch Editor auf relativ und danach die Art in StyXmtr.
* **Korg nanoKONTROL2**: im CC-Modus auf Kanal 1. Die LEDs folgen StyXmtr
  erst, wenn im Korg Kontrol Editor der LED-Modus auf *External* steht.

Eine eigene Belegung legen Sie als Vorlage ab: Namen eintragen, *Speichern*.
Sie liegt danach als JSON-Datei im Ordner `MIDI` neben `StyXmtr.ini`, also
unter `~/StyXmtr/MIDI`. Von dort können Sie sie weitergeben. Trägt eine eigene
Vorlage den Namen einer mitgebrachten, gilt die eigene. Das Format der Datei
steht in `docs/RIGCTLD.md`.

Ohne Controller probieren Sie das mit einem virtuellen MIDI-Kabel aus,
etwa loopMIDI unter Windows oder dem IAC-Bus am Mac, und einem
Bildschirm-Keyboard wie VMPK.


### 9.5 Logitech MX Creative Console

Keypad und Dialpad der Logitech MX Creative Console bedienen StyXmtr auf zwei
Wegen. Welchen Sie nehmen, entscheiden Sie selbst:

* **Direkt in StyXmtr**, ohne Software von Logitech. Das geht auf dem
  Raspberry Pi, unter Windows und unter macOS. Belegt wird auf der Seite
  *Konsole* der Einstellungen (Abschnitt 9.5.1).
* **Über Logi Options+ und das StyXmtr-Plugin**, unter Windows und macOS
  (Abschnitt 9.5.2). Das ist der Weg für Loupedeck CT und Live.

Beides zugleich geht nicht. Sonst käme jeder Dreh am Knopf doppelt an, einmal
über das Plugin und einmal über StyXmtr.

#### 9.5.1 Direkt in StyXmtr

Das Keypad hängt am USB-Kabel. Das Dialpad koppeln Sie einmal über die
Bluetooth-Einstellungen des Systems, danach findet StyXmtr es von selbst. Auf
dem Pi richtet das Installationsskript die nötigen Rechte ein (Abschnitt 2.3).

Unter *Einstellungen > Konsole* setzen Sie den Haken **MX Creative Console
direkt ansprechen, ohne Logi Options+**. Auf dem Pi ist er ab Werk gesetzt,
unter Windows und macOS nicht. Darunter steht, ob Keypad und Dialpad
verbunden sind und was Sie zuletzt gedrückt oder gedreht haben.

![Einstellungen, Seite Konsole.](images/de/settings_console.png)

Das Bild zeigt beide Geräte von oben, so wie sie vor Ihnen liegen. Die neun
Bildtasten tragen dieselben Bilder wie am Keypad. Belegen geht so:

1. Klicken Sie im Bild auf eine Taste, den großen Knopf, den Roller oder
   eine der vier Dialpad-Tasten. Oder drücken oder drehen Sie es am Gerät:
   Das Element leuchtet im Bild kurz gelb auf und ist gewählt. Darunter steht,
   welches Element es ist und was es gerade tut.
2. Wählen Sie die Funktion. Das Menü ist nach Gruppen geordnet, etwa *VFO*,
   *Empfang*, *Senden* oder *Betriebsart*. Jede Gruppe klappt nach rechts auf.
   Für Knopf und Roller bietet es nur Drehfunktionen an, für Tasten nur
   Tastenfunktionen.
3. Drücken Sie **Zuweisen**. Oder drücken Sie **Lernen** und danach am Gerät
   die Taste oder den Knopf, der die Funktion bekommen soll. Passt das
   Element nicht zur Funktion, sagt StyXmtr das und wartet weiter.

„– frei –“ macht ein Element wieder leer.

**Seiten**: Die Bildtasten haben bis zu acht Seiten. Die beiden kleinen Tasten
unten links am Keypad blättern, ebenso die Pfeile im Bild und die Liste
**Seite**. Die letzte Seite in der Liste ist immer leer: Was Sie dort belegen,
wird zu einer neuen Seite. Das Dialpad gilt auf allen Seiten gleich.

**Vorlagen**: Ab Werk liegt *StyXmtr ab Werk* bereit. Der große Knopf stimmt
mit VFO-DYN ab, der Roller mit dem eigenen Schritt. Auf den Bildtasten liegen
Speicher, NR, A/B, Bänder und Lautstärke, auf Seite 2 Mode, Filter, HW AGC und
die festen Schritte. Ihre eigene Belegung legen Sie unter einem Namen ab, sie
landet im Ordner `StyXmtr/Console` neben der `StyXmtr.ini`. **Übernehmen**
ersetzt die ganze Belegung durch die gewählte Vorlage.

Die Tasten verhalten sich wie mit dem Plugin (Abschnitt 9.5.2):

* **Speicher**: kurz drücken ruft ab, eine halbe Sekunde halten legt Frequenz,
  Betriebsart, Filter, NR und SQL dort ab.
* **Voice-Keyer M1 bis M8**: kurz drücken spielt ab, halten nimmt auf.
* **RIT und XIT**: kurz drücken schaltet, halten setzt die Ablage auf 0.
* **MR1 bis MR8**: Die Taste *an/aus* zeigt die Frequenz und leuchtet, solange der
  Memory-Receiver an ist. Eine halbe Sekunde halten speichert den VFO. Die Taste *Ton an/aus* zeigt ON oder OFF.
* **PTT (halten)** sendet, solange die Taste unten ist. **PTT (rastend)**
  sendet beim ersten Druck und empfängt beim zweiten. Beide gehen spätestens mit dem PTT-Timer auf Empfang (Abschnitt 10).
* Schalter leuchten orange, solange sie an sind, Senden und Tune rot.

**VFO-DYN** am großen Knopf stimmt je nach Drehtempo in Stufen von 1 Hz bis
1 kHz ab, wie im Plugin: langsam 1, 2, 5 oder 10 Hz, schneller 25, 50 und
250 Hz, beim Kurbeln 500 Hz und 1 kHz. Lassen Sie los, fällt der Schritt
Stufe um Stufe zurück auf 1 Hz. Drehen Sie zurück, gilt sofort wieder 1 Hz.

**Logi Options+ auf demselben Rechner**: Läuft Options+, lässt StyXmtr die
Konsole in Ruhe und zeigt auf der Seite einen Hinweis. Options+ läuft im
Hintergrund weiter, auch wenn sein Fenster zu ist. Sie haben dann zwei
Möglichkeiten:

* **Options+ anhalten**: Die Taste im Hinweis beendet die Dienste von
  Options+, und StyXmtr übernimmt sofort. Damit ist auch das StyXmtr-Plugin in
  Options+ aus. Nach einem Neustart des Rechners läuft Options+ wieder, und
  StyXmtr gibt die Konsole erneut frei.
* **Bei Options+ bleiben**: Nehmen Sie den Haken ab und arbeiten Sie mit dem
  Plugin wie in Abschnitt 9.5.2.

#### 9.5.2 Über Logi Options+ und das Plugin

Mit einem Plugin bedienen Sie StyXmtr vom Keypad und vom Dialpad der Logitech
MX Creative Console aus, ebenso von einem Loupedeck CT oder Live. Das geht
unter Windows und macOS. Auf dem Raspberry Pi geht es nicht, weil Logitech
seine Software dort nicht anbietet. Den Haken unter *Einstellungen > Konsole*
lassen Sie dafür aus.

Sie brauchen drei Dinge:

1. **Logi Options+** von Logitech. Damit richten Sie die Konsole ohnehin ein,
   und es bringt den Logi Plugin Service mit, der Plugins lädt.
2. **Das Plugin** `StyXmtr_<Version>.lplug4` aus dem Release von StyXmtr. Ein
   Doppelklick auf die Datei übergibt es an Logi Options+, das nach einer
   Rückfrage installiert. Ein neueres Plugin installieren Sie genauso darüber.
3. **Den rigctld-Ausgang** in StyXmtr, unter *Einstellungen > Schnittstellen*.
   Darüber spricht das Plugin mit StyXmtr, auf demselben Rechner unter
   `127.0.0.1:4532`.

In Logi Options+ wählen Sie dann die Konsole und dort das Plugin StyXmtr. Die
Aktionen stehen auf Englisch in Gruppen wie *VFO*, *Receive*, *Transmit*,
*Audio*, *Scope*, *Memory* und *Voice keyer*. Ziehen Sie sie auf Tasten und
Drehknöpfe. Läuft StyXmtr nicht oder ist der Ausgang aus, bleiben die Tasten
grau, und die Drehknöpfe zeigen „offline“.

**Auf einen Drehknopf** gehören *VFO*, *VFO-DYN*, die Pegel wie *Volume*,
*Squelch* oder *Power* und die Auswahlen wie *Mode*, *Band* oder *Filter*.
*VFO* und *VFO-DYN* verhalten sich wie in Abschnitt 9.4 beschrieben: *VFO*
mit eigenem Schritt, ein Druck auf den Knopf schaltet ihn weiter, *VFO-DYN*
von 1 Hz bis 1 kHz je nach Drehtempo. Bei einem Pegel schaltet ein Druck den
passenden Schalter, etwa *Volume* die Stummschaltung und *NR level* die
Rauschminderung.

**Auf eine Taste** gehören:

* die Schalter, etwa *NR (switch)* oder *Split (switch)*. Sie leuchten
  orange, solange sie an sind, *TX tune* rot.
* die Auswahlen mit *(next)*, etwa *Mode (next)*. Jeder Druck nimmt den
  nächsten Wert, die Taste zeigt ihn an.
* Knöpfe wie *VFO A*, *A = B*, *Band up*, *USB*, *VFO STEP UP* oder *Beacon
  auto*. Die gültige Betriebsart, der VFO und der gewählte Schritt leuchten.
* **Memory 1 bis 10**: Eine belegte Taste zeigt „M1“ und darunter die
  Frequenz, wie über dem Wasserfall. Kurz drücken ruft ab, eine halbe Sekunde
  halten legt Frequenz und Betriebsart dort ab.
* **Voice keyer M1 bis M8**: kurz drücken spielt ab, eine halbe Sekunde
  halten startet die Aufnahme, der nächste Druck beendet sie. Rot, solange
  gesendet oder aufgenommen wird.
* *AF-Set 1* und *AF-Set 2* in der Gruppe *Audio* schalten Lautsprecher und
  Mikrofon um und leuchten orange, solange ihr Set gilt. Sie brauchen
  Plugin 0.49.
* *AF UP* und *AF DOWN* für die Lautstärke in Schritten zu 5 %, *TX Tune
  sine*, *two-tone* und *pulse* für Tune mit festem Signal (noch ein Druck
  hört auf).
* **PTT (hold, key)**: Gesendet wird nur, solange die Taste unten ist. Kommt
  das Loslassen nicht an, nimmt StyXmtr die PTT nach einer Sekunde ohne
  Lebenszeichen selbst zurück, ebenso, wenn die Verbindung abreißt, und
  spätestens nach 120 Sekunden. Diese Grenze bringt das Plugin selbst mit. Ist der PTT-Timer aus Abschnitt 10 kürzer, gilt er.
* **PTT (latch, key)**: Der erste Druck sendet, der zweite empfängt. Sendet
  StyXmtr schon, geht ein Druck auf Empfang. Statt der 120 Sekunden gilt der PTT-Timer (Abschnitt 10). Fällt das Plugin oder Options+ aus,
  geht StyXmtr nach einer Sekunde ohne Lebenszeichen auf Empfang. Dafür
  braucht es das Plugin ab 0.32.

Gehaltene Tasten wiederholen wie beim MIDI-Controller: Schritt auf und ab,
Lautstärke, Speicher auf und ab, Schrittgröße und Band.

### 9.6 CW-Programme und CW-Dekoder

Geben Sie Ihre Zeichen mit einem eigenen Programm, etwa MorseKeyer, oder soll
ein Dekoder mitlesen, nehmen Sie die Betriebsarten **CW-D** und **CW-R-D**. Sie
stehen in der Liste **Mode** neben CW und CW-R.

Empfangen wird wie in CW und CW-R: CW-D hört auf der oberen Seite, CW-R-D auf
der unteren. Der Ton geht aber unbearbeitet an das Programm, wie in USB-D, also
ohne Rauschminderung, Equalizer und AF Mute. Statt der Lautstärke gilt auch
hier ein fester Pegel, mit eigenen Feldern **Pegel** unter Ausgang und Eingang
im Abschnitt *CW-Daten*, ab Werk 0 dB. Die Regler der AF-Sets wirken nicht.
Beim Wechsel in CW-D oder CW-R-D schaltet StyXmtr RIT, XIT und SQL aus. RIT und
XIT können Sie danach wieder einschalten. Was sonst noch anders ist, steht in
Abschnitt 9.8.

Gesendet wird der Ton, den das Programm liefert. StyXmtr verschiebt die
Sendefrequenz dabei um die CW-Tonhöhe. Erzeugt das Programm seinen Ton in
derselben Tonhöhe wie StyXmtr, liegt der Träger genau auf der angezeigten
Frequenz. Das läuft über den normalen Sendeweg, deshalb geht CW so auch auf
QO-100. Die PTT schalten Sie wie in USB-D mit dem PTT-Knopf oder über rigctld
(Abschnitt 9.3). Die VOX tastet in diesen Betriebsarten nicht.

Die Soundkarten wählen Sie unter *Einstellungen > Audio* im Abschnitt
*CW-Daten*: *Ausgang zum CW-Programm* und *Eingang vom CW-Programm*. Sie sind
vom Datenweg für USB-D und LSB-D getrennt. So bekommen WSJT-X und das
CW-Programm je ein eigenes virtuelles Kabel. Bleiben die Felder auf „wie
Lautsprecher“ und „wie Mikrofon“, läuft CW-D über Lautsprecher und Mikrofon.

Über rigctld meldet StyXmtr CW-D als `CW` und CW-R-D als `CWR`. Schaltet ein
Programm über rigctld auf `CW`, landet StyXmtr im normalen CW.

Zum bloßen Mitlesen brauchen Sie kein eigenes Programm: StyXmtr hat einen
CW-Decoder eingebaut, siehe Abschnitt 5.9.

### 9.7 Logbuch mit Log4OM

StyXmtr führt kein Logbuch. Das übernimmt ein Logprogramm wie Log4OM 2. Es
holt sich Frequenz und Betriebsart über denselben rigctld-Ausgang wie WSJT-X.
Jedes QSO, das Sie in Log4OM eintragen, bekommt dann Frequenz, Band und Mode
aus StyXmtr, ohne dass Sie etwas abtippen.

In StyXmtr schalten Sie den rigctld-Ausgang unter *Einstellungen >
Schnittstellen* ein (Abschnitt 9.1). In Log4OM gehen Sie so vor:

1. *Settings > Program configuration > CAT Interface* öffnen.
2. Als Schnittstelle **Hamlib** wählen und **Auto start CAT** ankreuzen.
3. Mit *Save and apply* speichern.
4. *Connect > CAT > Show CAT interface* öffnen. Als Gerät **NET rigctl**
   wählen und als Adresse `127.0.0.1:4532` eintragen, dann verbinden.

Leuchtet unten in Log4OM die grüne CAT-Lampe und steht oben die Frequenz aus
StyXmtr, ist die Verbindung da. Drehen Sie in StyXmtr am VFO, folgt Log4OM.

Log4OM und WSJT-X dürfen gleichzeitig am rigctld-Ausgang hängen. StyXmtr
bedient jedes Programm über eine eigene Verbindung.

Zwei Dinge sollten Sie wissen. Der Ausgang lauscht nur auf diesem Rechner.
Log4OM muss also auf demselben PC laufen wie StyXmtr. Und Log4OM startet für
Hamlib unter Umständen ein eigenes rigctld. Belegt das schon Port 4532,
meldet StyXmtr den Port als belegt, oder Log4OM findet kein Gerät. Starten
Sie StyXmtr dann mit `--rigctld-port 4533` und tragen Sie in Log4OM
`127.0.0.1:4533` ein.


### 9.8 Was in USB-D, LSB-D, CW-D und CW-R-D anders ist

In USB, LSB und CW bereitet StyXmtr den Ton für Ihr Ohr und Ihre Stimme auf.
Ein Decoder braucht das Gegenteil. Er wertet genau die Feinheiten aus, die eine
Rauschminderung oder ein Kompressor verändert. In den vier Betriebsarten mit
dem **D** nimmt StyXmtr deshalb alles aus dem Weg, was nur der Sprache dient.
Seitenband und Frequenz stimmen mit USB, LSB, CW und CW-R überein.

#### Empfang: vom Pluto zum Programm

| Stufe | USB, LSB, CW, CW-R | USB-D, LSB-D | CW-D, CW-R-D |
|---|---|---|---|
| HW AGC des Pluto | wie eingestellt | beim Wechsel aus | beim Wechsel aus |
| Filter | wie eingestellt | beim Wechsel FIL 0, 100 bis 3600 Hz | beim Wechsel FIL 0, 500 Hz um die CW-Tonhöhe |
| Bakenkorrektur auf QO-100 | sofort | zeitgenau, der Ton kommt 0,15 s später | sofort |
| Auto notch | in USB und LSB | wirkt nicht | wirkt nicht |
| DSP AGC | wie eingestellt, bei Auto mittelschnell, in CW eigene Zeiten | beim Wechsel Auto, langsam | beim Wechsel Auto, langsam |
| NR | wie eingestellt | wirkt nicht | wirkt nicht |
| Rauschsperre | wie eingestellt | beim Wechsel aus | beim Wechsel aus |
| Lautstärke | Regler *AF* | fester Pegel *Daten* | fester Pegel *CW-Daten* |
| AF Mute, RX Mute | wirken | wirken nicht | wirken nicht |

**HW AGC:** Mit *HW AGC Off* gilt die feste **HF-Verstärkung** aus dem Bereich
Empfang. Ein starkes Signal irgendwo im Band drückt so nicht den ganzen
Empfang herunter. Hinter dem Filter läuft trotzdem noch die **DSP AGC** in
StyXmtr. Sie hält den Ton in dem Bereich, den die Soundkarte gut verarbeitet,
und lässt sich nach einem starken Signal Zeit, bis sie wieder aufregelt. Alle
Signale im Filter macht sie gleichzeitig lauter oder leiser, ihr Abstand
zueinander bleibt gleich. Möchten Sie gar keine Regelung, schalten Sie sie nach
dem Wechsel auf *DSP AGC Off* (Abschnitt 5.5).

**Filter:** In USB-D und LSB-D ist es so breit, dass das Programm den ganzen
üblichen Tonbereich auf einmal sieht. In CW-D und CW-R-D bleibt es schmal. Bei
der CW-Tonhöhe von 600 Hz, wie sie ab Werk gilt, hört das Programm von 350 bis
850 Hz.

**Bakenkorrektur:** Warum USB-D und LSB-D 0,15 s warten, steht in
Abschnitt 9.1. In CW-D und CW-R-D gibt es diese Wartezeit nicht.

**RX Mute:** Auf QO-100 bekommt das Programm den Empfang auch, während Sie
senden. Es hört also Ihr eigenes Signal über den Satelliten mit. Auf den
direkten Bändern ist der Empfang beim Senden wie immer stumm.

Was StyXmtr beim Wechsel umstellt, können Sie danach von Hand ändern, zum
Beispiel ein engeres Filter wählen oder die HW AGC einschalten. Beim Zurückwechseln
gelten wieder Ihre vorherigen Werte für HW AGC, DSP AGC, Filter, NR, Auto notch,
Rauschsperre und AF. Was Sie in der Datenbetriebsart daran geändert haben,
merkt sich StyXmtr nicht. Wechseln Sie nur von einer D-Betriebsart in eine andere,
bleibt alles so stehen, wie es gerade ist.

**Über TCI** gelten statt der Felder *Pegel* die beiden TCI-Pegel aus
Abschnitt 9.1.

#### Senden: vom Programm zum Pluto

| Stufe | USB, LSB | USB-D, LSB-D, CW-D, CW-R-D |
|---|---|---|
| Quelle | Mikrofon, Voice-Keyer, Recording | Eingang vom Programm |
| Mic NR, +20 dB, Equalizer, MIC, Mic Mute | wie eingestellt | wirken nicht |
| VOX | wie eingestellt | tastet nicht |
| Pegel | Regler *MIC* | fester Pegel unter dem Eingang |
| High-pass, Präsenz, Kompressor, Clipping | wie eingestellt | aus |
| Sendebandbreite | *TBW* | immer 100 bis 2800 Hz |
| ALC und Begrenzer | wirken | wirken |
| Roger beep, CW ID | wie eingestellt | werden nicht gesendet |
| PWR, PTT-Timer | wirken | wirken |

**Sendebandbreite:** Der Empfang reicht in USB-D und LSB-D bis 3600 Hz, der
Sender nur bis 2800 Hz. Sie sehen im Programm also auch Signale, auf deren
Tonfrequenz Sie nicht antworten können. Legen Sie Ihren Sendeton zwischen etwa
200 und 2700 Hz. Liegt die Gegenstation höher, stimmen Sie den VFO nach.

**ALC und Begrenzer** schützen den Sender vor Übersteuerung. Bei Daten sollen
sie möglichst nichts zu tun haben, denn jedes Eingreifen verformt das Signal,
und ein übersteuertes Signal wird breit. Schlägt beim Senden das Instrument
**ALC** aus, ist der Ton zu laut. Nehmen Sie dann den Pegel im Programm zurück
oder das Feld **Pegel** unter dem Eingang. Bleiben Sie auch ohne ALC-Ausschlag
etwas unter Vollausschlag. Bedenken Sie dabei: Ein leiserer Ton senkt auch die
Sendeleistung, denn PWR gilt für vollen Pegel.

**Andere Töne:** Was am Eingang ankommt, geht hinaus. Benutzen Sie deshalb ein
eigenes virtuelles Kabel, sonst landen auch die Klänge von Windows oder einem
Browser auf dem Band.

#### Die Sendefrequenz in CW-D und CW-R-D

In USB-D und LSB-D ist die angezeigte Frequenz der unterdrückte Träger. Ein Ton
von 1500 Hz liegt in USB-D 1500 Hz darüber, in LSB-D 1500 Hz darunter.

In CW-D und CW-R-D zeigt StyXmtr dagegen die Frequenz, auf der Ihr Träger liegt.
Dafür verschiebt es Empfang und Senden um die CW-Tonhöhe, ab Werk 600 Hz.
Liefert Ihr CW-Programm ebenfalls 600 Hz, passt es genau. Bei 700 Hz liegen Sie
100 Hz daneben: in CW-D über der angezeigten Frequenz, in CW-R-D darunter.

Auch hier ist es der Ton, der gesendet wird. In CW auf den direkten Bändern
tastet StyXmtr selbst einen Träger, mit weichen Flanken und 0,8 s Haltezeit der
PTT. In CW-D und CW-R-D kommen Tempo und Flanken vom Programm, und die PTT
schalten Sie oder das Programm.

#### Wenn das Programm schlecht decodiert

* Zeigt es zu viel oder zu wenig Pegel an, stellen Sie das Feld **Pegel** unter
  dem Ausgang nach. Der Regler *AF* wirkt hier nicht.
* Bleiben Sie dort möglichst bei 0 dB oder darunter. Darüber kann ein Begrenzer
  eingreifen, und der mischt die Signale untereinander.
* Haben Sie das Filter enger gestellt, fehlen dem Programm die Signale außerhalb.
  Wählen Sie wieder FIL 0.
* Prüfen Sie, ob auch im Programm und in den Soundeinstellungen des Rechners
  Rauschminderung und Klangeffekte aus sind. Darauf hat StyXmtr keinen Einfluss.

### 9.9 Analoges SSTV mit QSSTV

Für digitale Bilder ist HamDRM schon eingebaut (Abschnitt 7.8). Analoge
SSTV-Bilder senden und empfangen Sie mit einem eigenen Programm, zum Beispiel
mit QSSTV. Die Steuerung läuft wie bei WSJT-X über den rigctld-Ausgang, der Ton
über virtuelle Kabel. Die Namen unten stammen aus QSSTV-Experimental 10.3.1.

In StyXmtr:

1. Schalten Sie unter *Einstellungen > Schnittstellen* den rigctld-Ausgang ein.
2. Wählen Sie unter *Einstellungen > Audio* je ein virtuelles Kabel als
   *Ausgang zum Datenprogramm* und *Eingang vom Datenprogramm*. Nehmen Sie zwei
   getrennte Kabel, eins für jede Richtung.
3. Wählen Sie die Betriebsart **USB-D**, in LSB-Bandabschnitten **LSB-D**. Nur
   in den Datenbetriebsarten benutzt StyXmtr diese Kabel.

In QSSTV öffnen Sie *Options > Configuration*:

1. Auf der Seite *CAT* **Enable Hamlib Cat Interface** ankreuzen.
2. Als *Radio Model* **Hamlib NET rigctl** wählen.
3. Bei *Serial Port/Host* den vorhandenen Eintrag löschen und `127.0.0.1:4532`
   eintippen, ohne `http://`. Das Feld sieht aus wie eine Auswahlliste, Sie
   können aber hineinschreiben. Baudrate, Parity und Handshake spielen hier
   keine Rolle.
4. *PTT Control via* auf **CAT (Data port)** stellen.
5. **Restart CAT Interface** drücken.
6. Auf der Seite *Sound* dieselben Kabel wählen wie in StyXmtr. Der Ausgang von
   StyXmtr ist der Eingang von QSSTV und umgekehrt.

Die Einträge auf der Seite *Frequencies* schalten in QSSTV auch die Betriebsart
um. Wählen Sie dort `PKTUSB`, das ist in StyXmtr USB-D, und `PKTLSB` für
LSB-D. Mit `USB` verlässt StyXmtr die Datenbetriebsart und nimmt wieder das
Mikrofon.

#### Wenn QSSTV keine Verbindung bekommt

* **Invalid parameter:** Bei *Serial Port/Host* steht noch ein serieller
  Anschluss, unter Windows ab Werk `COM1`, oder die Adresse enthält einen
  Schrägstrich. Tragen Sie `127.0.0.1:4532` ein.
* **failed to connect:** Der rigctld-Ausgang ist aus, oder StyXmtr benutzt einen
  anderen Port.
* QSSTV muss auf demselben Rechner laufen wie StyXmtr. Der Ausgang nimmt keine
  Verbindungen von anderen Rechnern an.

### 9.10 Wer hört wo: der StyXmtr-Reporter

Auf QO-100 hört man nur, wer sendet. Wer bloß zuhört, bleibt unsichtbar. Der
StyXmtr-Reporter ändert das: Er zeigt, welche Station gerade auf welcher
Frequenz des Schmalbandtransponders hört. So sehen Sie vor dem CQ-Ruf, ob
jemand in der Nähe ist. Alles dazu steht unter *Einstellungen >
StyXmtr-Reporter*.

Melden und Mitlesen sind getrennt. Die Liste und die Labels können Sie auch
benutzen, ohne selbst zu melden. Ab Werk ist beides aus.

#### Die eigene Frequenz melden

Tragen Sie zuerst unter *Radio* Ihr Rufzeichen ein. Kreuzen Sie dann
**Empfangsfrequenz melden** an. Beim ersten Mal sagt Ihnen ein Hinweis, was
öffentlich wird, und erst mit **Einschalten** geht es los.

StyXmtr meldet kurz nach dem Verbinden, danach alle 5 Minuten. Wechseln Sie
Frequenz oder Modus, folgt eine neue Meldung, höchstens eine je Minute.
Solange Sie noch am VFO drehen, wartet StyXmtr. Änderungen unter 100 Hz kommen
erst mit der nächsten regelmäßigen Meldung. Es zählt der Hauptempfänger, die
Memory-Receiver bleiben außen vor.

Die Zeile unter dem Haken sagt, wie es steht, etwa „Gemeldet um 14:05 UTC“.
Außerhalb von 10489,500 bis 10490,000 MHz, beim nachgebauten Transponder und
bei der I/Q-Wiedergabe meldet StyXmtr nichts.

#### Was andere über Sie sehen

Öffentlich sind Ihr Rufzeichen, Ihre Empfangsfrequenz, der Modus und die
Uhrzeit der letzten Meldung. Jeder kann das lesen, in StyXmtr und im Browser
unter <https://logrunner.dl1egl.de/StyXmtr-Reporter/>. Denken Sie daran: Ein
Rufzeichen führt meist zu Name und Anschrift, und die Liste verrät, wann Sie an
der Station sitzen.

Schalten Sie die Funktion aus, trennen Sie das Radio, verlassen Sie den
Schmalbandtransponder oder beenden Sie StyXmtr, verschwindet Ihr Eintrag
sofort. Fehlt in diesem Moment das Internet, löscht ihn der Server spätestens
60 Minuten nach der letzten Meldung. Einen Verlauf gibt es nicht, je
Rufzeichen steht nur die letzte Meldung da.

Mehr dazu steht in der Datenschutzerklärung:
<https://logrunner.dl1egl.de/datenschutz/>.

#### Die Liste

**Liste anzeigen** schließt die Einstellungen und öffnet ein eigenes Fenster
mit Datum, UTC, Frequenz in kHz, Rufzeichen und Modus. Oben wählen Sie unter
**Meldungen der letzten**, wie weit die Liste zurückreicht, von 5 bis
60 Minuten. Ein Klick auf eine Überschrift sortiert, ein zweiter dreht die
Reihenfolge um. Ein Doppelklick auf eine Zeile stellt Frequenz und Modus ein,
aber nicht beim Senden.

Solange das Fenster offen ist, holt StyXmtr die Liste etwa einmal je Minute.
Unten steht, von wann sie ist.

#### Die Rufzeichen über dem Wasserfall

Mit **StyXmtr-Reporter-Label anzeigen** stehen die Rufzeichen auch über dem
Wasserfall, genau auf der Frequenz, auf der die Station hört. Das Fenster
braucht dafür nicht offen zu sein, nur das Radio muss verbunden sein. Ein Klick
stellt Frequenz und Modus ein, beim Senden ist er gesperrt.

Hören mehrere Stationen auf derselben Frequenz, steht die Zahl der übrigen
dahinter, zum Beispiel „DL1EGL +3“. Der Hinweis unter der Maus nennt sie mit
Frequenz, Modus und Alter der Meldung. Ihre Speicher, Frequenzlabels und die
anderen Marken behalten ihren Platz. Wird es eng, rücken Stationen in einem
Label zusammen, oder das Label entfällt. In der Liste finden Sie trotzdem alle.
Ihr eigenes Rufzeichen bekommt kein Label.

Die Rufzeichen trägt jeder selbst ein, geprüft werden sie nicht. Und ein
Eintrag heißt nur, dass der Empfänger dort steht. Ob gerade jemand am Gerät
sitzt, weiß der Reporter nicht.

#### Das Statusschild für die eigene Webseite

Sie haben eine eigene Webseite? Dann können Sie dort ein kleines Schild
einbauen, das zeigt, ob und wo Sie gerade hören. Mit grünem Punkt steht darauf
zum Beispiel „Listening on 10 489 666 USB“, mit grauem „Not listening right
now“. Das Schild gibt es nur auf Englisch. Damit es etwas anzeigt, muss
**Empfangsfrequenz melden** eingeschaltet sein.

Setzen Sie in den folgenden Zeilen Ihr Rufzeichen statt DL1EGL ein, ohne
Zusätze wie /P. Dieses Schild aktualisiert sich alle 30 Sekunden von selbst:

```html
<iframe src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL"
  width="340" height="64" style="border:0;border-radius:6px"></iframe>
```

Nimmt Ihre Webseite kein iframe an, benutzen Sie die Grafik. Sie ändert sich
erst, wenn der Besucher die Seite neu lädt:

```html
<a href="https://logrunner.dl1egl.de/StyXmtr-Reporter/"><img
  src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg"
  width="340" height="64" alt="StyXmtr-Reporter: DL1EGL"></a>
```

Hell oder dunkel richtet sich nach dem Gerät des Besuchers. Ist Ihre Webseite
immer dunkel oder immer hell, legen Sie das Aussehen in der Adresse fest. Hängen
Sie dafür `?theme=dark` (dunkel) oder `?theme=light` (hell) an, beim iframe
direkt hinter das Rufzeichen, bei der Grafik hinter `.svg`:

```text
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL?theme=dark
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg?theme=dark
```

Schalten Sie das Melden aus, wechselt das Schild beim nächsten Laden auf „Not
listening right now“. Bleiben die Meldungen einfach aus, etwa weil das Internet
fehlt, dauert es höchstens 11 Minuten. In der Liste kann Ihr Rufzeichen dann
noch bis zu 60 Minuten stehen. Das Schild zeigt nur, was ohnehin öffentlich
ist. Deshalb kann es auch jeder andere mit Ihrem Rufzeichen einbauen.

## 10. Einstellungen

*Settings* links in der Statuszeile, gleich neben *Connect*, öffnet ein eigenes Fenster.
Oben wählen Sie mit Knöpfen die Seite. Die Knöpfe stehen alphabetisch in der
eingestellten Sprache. *Fehlerbericht*, *Registrierung* und *Über* stehen für
sich rechts unten im Fenster. Esc
schließt das Fenster. Größe und Lage merkt sich StyXmtr.

Haben Sie in einem Feld etwas getippt, aber noch nicht mit Enter übernommen,
fragt StyXmtr beim Schließen nach. *Übernehmen* speichert den Wert wie Enter,
*Verwerfen* lässt den alten stehen, *Abbrechen* lässt das Fenster offen.
Haken und Auswahlen gelten sofort. Haben Sie seit dem Öffnen einen davon
geändert, fragt StyXmtr beim Schließen ebenso nach: *Übernehmen* behält die
Änderung, *Verwerfen* stellt den Stand vom Öffnen wieder her.

Unter **Darstellung** wählen Sie oben die Sprache, die sofort wechselt, und
darunter das Farbdesign (dunkel, hell oder wie das System). Nach der Sprache richten sich auch alle
Zahlen, etwa ob ein Komma oder ein Punkt vor den Nachkommastellen steht. Frequenzen in der großen Anzeige, unter dem Bandscope und in der Fußzeile
trennen die Tausender immer mit einem Leerzeichen. Dateinamen und Protokolle bleiben, wie sie sind. Unter der Überschrift **Bandscope** stellen Sie die **Zeilen für DX-Spots** über dem Wasserfall und die **Höhe des Bandscope** ein.
Unter **Hauptfenster** wählen Sie ein Layout. StyXmtr bringt drei Standard-Layouts mit: In **Layout StyXmtr Def#1** stehen alle Bereiche untereinander. **Layout StyXmtr Def#2** und **Layout StyXmtr Def#3** zeigen oben unter dem Wasserfall eine Anzeige und darunter die Bedienung, mehr dazu in Abschnitt 4.5. Eine neue Installation startet mit Def#2.
**Vollbild**, **Panel-Reihe 1**, **Panel-Reihe 2**, die beiden Reihenfolgen und **Betriebsarten im Menü Mode** merkt sich jedes Layout für sich.
Was Sie dort einstellen, gilt für das gerade gewählte Layout. Wechseln Sie das
Layout, wechseln auch diese Einstellungen.

Neben den drei Standard-Layouts können Sie eigene anlegen. Ein Layout umfasst alles, was Sie auf der Seite **Darstellung** einstellen, nur **Sprache**, **Farbdesign**, die Einstellungen unter **Feinansicht** und die drei Einsteller unter **Memory-Receiver** gelten immer für alle. Dazu gehören auch die Spalten von **User-Btn**. Die Standard-Layouts sind fest: Solange eines davon gilt, sind die Einstellungen der Seite grau, und eine Zeile in Orange sagt, warum. Klicken Sie trotzdem auf eine graue Einstellung, hier oder auf der Seite **User-Btn**, öffnet sich ein Hinweis, dass Sie zuerst eine eigene Kopie anlegen müssen. **Kopie anlegen** führt Sie direkt zum Namensfeld unter der Auswahl. Um etwas zu ändern, tippen Sie unter der Auswahl einen Namen ein und klicken auf **Speichern**. StyXmtr legt dann eine Kopie des gerade gewählten Layouts unter diesem Namen an und schaltet auf sie um. Das funktioniert wie bei den Presets des Equalizers. Ab jetzt merkt sich Ihr Layout jede Änderung sofort. Wählen Sie ein Layout in der Liste, gelten seine Einstellungen gleich. **Speichern** mit dem Namen eines eigenen Layouts überschreibt es, **Löschen** entfernt das gewählte eigene Layout, danach gilt wieder das Standard-Layout seiner Grundform, also Def#1 oder Def#2. Die Standard-Layouts lassen sich weder überschreiben noch löschen. Beim nächsten Start gilt das Layout, das beim Beenden gewählt war.

Steht der Mauszeiger über dem großen Bandscope, zeigt StyXmtr neben ihm die
Frequenz, auf die ein Klick abstimmt. Unter **Frequenz am Mauszeiger** legen
Sie fest, wie genau: auf 1 Hz, 10 Hz, 100 Hz, 1 kHz, 10 kHz oder 100 kHz. Ein
Klick rastet dann auf diesen Schritt ein, StyXmtr rundet auf den näheren Wert
auf oder ab. Bei 1 kHz wird aus 10.489.751,600 kHz also 10.489.752,000 kHz.
Mit **Aus** verschwindet die Anzeige, ein Klick stimmt dann wie bisher aufs
Hertz genau ab. Ab Werk steht hier „Ein, 1 Hz genau“.

Der **Statusbereich** steht zwischen Bandscope und großer Frequenzanzeige und zeigt auf einen Blick, was gerade eingestellt ist. In der ersten Zeile finden Sie AF-Set 1 und 2, AF Mute, RX Mute, Mic Mute, Mic NR und EQ, dann Band und Mode, danach Filter, NR, Auto notch, HW AGC und SQL und am Ende so viele Memory-Receiver, wie Sie unter **Memory-Receiver** eingestellt haben. In der zweiten Zeile folgen Record und IQ Record, dann PTT, VOX, Roger beep und CW ID, danach QTOC und zum Schluss VFO A und VFO B, Split, RIT und XIT mit ihrer Ablage, Auto-VFO und Auto-RIT. Ein Punkt trennt die Gruppen. Ist das Fenster schmal, bricht eine Zeile um. Was an ist, steht hell, was aus ist, grau. Stummgeschaltetes erscheint in Orange, eine laufende Aufnahme und PTT beim Senden in Rot, der QTOC-Dekoder in Grün. Ein Memory-Receiver gilt nur als an, solange er eingeschaltet ist. Hält er den Ton (**Ton dieses Empfängers halten**), steht er in Grün. Wählen Sie **Status**, **Interaktiv** oder **Aus**. Bei **Interaktiv** steht jeder Name in einem kleinen Rahmen, der blau wird, sobald die Funktion an ist. Die Kacheln können Sie anklicken, sie schalten dann wie die Taste der Funktion. Hat eine Funktion mehrere Werte, bringt jeder Klick den nächsten, nach dem letzten geht es von vorn los. Das gilt für Band, Mode, Filter, HW AGC und SQL. Ein belegter Memory-Receiver wechselt von aus über an zu gehaltenem Ton und wieder zu aus. **PTT** sendet beim ersten Klick und hört beim zweiten auf. Was gerade nicht geht, reagiert nicht auf den Klick. Bei **Status** zeigt der Bereich nur an. Der Statusbereich gehört zum Layout. In den drei Standard-Layouts ist er aus, einschalten können Sie ihn in einer eigenen Kopie. So verrutscht Ihr gewohntes Layout nicht.

Unter der Überschrift **Bedienspalte** folgen **Instrumente**, **Pegelanzeigen** und **Trägheit der Pegelanzeigen**. Was Instrumente, Pegelanzeigen und Trägheit bewirken, steht in Abschnitt 4.2. Danach kommen **Vollbild**, **Panel-Reihe 1**, **Panel-Reihe 2**, **Reihenfolge linke Spalte** und **Reihenfolge rechte Spalte**.

**Vollbild** füllt den ganzen Bildschirm, ohne Titelleiste. Mit dem Haken
**StyXmtr startet mit Vollbild** beginnt StyXmtr gleich so. Die Taste **F11**
schaltet das Vollbild jederzeit ein und aus, aber nur für die laufende
Sitzung. Den Haken ändert sie nicht. **Esc** verlässt das Vollbild ebenfalls. Danach steht
StyXmtr immer im normalen Fenster in seiner zuletzt benutzten Größe, auch wenn es vorher maximiert war. Weil im Vollbild das
Schließen-Kreuz fehlt, steht dann unten rechts in der Statuszeile der Knopf **Exit**. Er fragt vor dem Beenden nach, ebenso **Strg+Q** (auf dem Mac
Cmd+Q). Sendet StyXmtr gerade, fällt zuerst die PTT ab.

Mit **Panel-Reihe 2: Nur ein Panel zugleich** verhalten sich die Knöpfe von
Audio bis Voice-Keyer wie die Stationstasten eines alten Radios: Drücken Sie
einen, springt der vorige heraus. Es ist also immer nur ein Panel dieser Reihe
offen, ein zweiter Klick auf denselben Knopf schließt es. Das gilt auch für
MIDI und die Konsole. In Def#1 ist der Haken aus, dann
lassen sich beliebig viele zugleich öffnen. In Def#2 und Def#3 ist er gesetzt. Setzen Sie ihn, während mehrere
offen sind, bleibt das oberste offen.

Mit **Panel-Reihe 1: Nur ein Panel zugleich** gilt dasselbe für die Anzeigen Baken-Sync., Detail, MM-Bake und S-Plot. Ohne Haken stehen alle geöffneten Anzeigen untereinander. In Def#1 ist der Haken aus, in Def#2 und Def#3 gesetzt.

Unter **Betriebsarten im Menü Mode** legen Sie fest, welche Betriebsarten die
Liste **Mode** in der Seitenleiste anbietet. Abgewählte fehlen nur dort, über
MIDI und rigctld bleiben sie erreichbar. Die gerade eingestellte Betriebsart
bleibt immer in der Liste.

Direkt darunter steht der Haken **Mode Follow Bandplan**. Er stellt die Betriebsart nach
dem Bandplan ein (Abschnitt 5.1) und gilt für alle Layouts.

Ganz unten auf der Seite steht die Überschrift **Memory-Receiver**. Unter **Anzahl der Memory-Receiver** wählen Sie, wie viele Empfänger die Spalte am linken Rand zeigt, 1 bis 8, immer ab MR1. Die Anzahl gehört zum Layout: Def#1 und Def#3 zeigen zwei, Def#2 zeigt vier. Unter **Virtuelles Audiokabel** geben Sie jedem angezeigten Empfänger auf Wunsch ein eigenes Kabel zu einem anderen Programm (Abschnitt 6.4). Stehen zwei Empfänger in der Spalte, sind es auch hier zwei Felder. Darunter stellen Sie die kleinen Bandscopes aller Memory-Receiver auf einmal ein: **Ref.-Pegel** hebt oder senkt die Kurve (−40 bis +40 dB), **Umfang** legt fest, wie viele dB die Höhe zeigt (20 bis 120 dB), und **Aufteilung Spektrum | Wasserfall** teilt die Höhe zwischen Spektrum oben und Wasserfall unten auf (15 bis 85 %). Ab Werk gelten 0 dB, 60 dB und 38 | 62 %, wie in der Detailansicht. Diese drei Werte gehören zu keinem Layout und lassen sich auch in einem Standard-Layout ändern.

Die Spalten neben dem Wasserfall sind in Gruppen geteilt. Jede Gruppe hat eine Überschrift mit ▾ oder ▸: Instrumente, Band/Mode, Empfang (Filter bis SQL), VFO (Frequenzeingabe bis Auto-RIT), Audio (AF-Set 1 bis Mic Mute) und Transmit (VOX bis PTT). Ein Klick auf die Überschrift klappt die Gruppe zu oder wieder auf. So blenden Sie aus, was Sie gerade nicht brauchen. StyXmtr merkt sich, welche Gruppen offen sind. In der Grundform von Def#1 bekommen auch Panel-Reihe 1 und Panel-Reihe 2 je eine Überschrift und lassen sich zuklappen.

Mit **Reihenfolge linke Spalte** und **Reihenfolge rechte Spalte** legen Sie fest, was in den beiden Spalten neben dem Wasserfall steht. Jede Spalte hat sieben Plätze, die 1 oben. Links stehen fest die Nummern, daneben wählen Sie für jeden Platz aus einer Liste: Instrumente, Instrumente RX, Instrumente TX, Instrumente Status, Band/Mode, Empfang, VFO, Audio, Transmit, GPO, in der Grundform von Def#1 dazu Panel-Reihe 1 und Panel-Reihe 2, außerdem Clock Local, Clock UTC, Rufzeichen und Memory-Receiver. Mit **–** bleibt ein Platz leer, die Gruppen darunter rücken dann auf.

In einer Spalte steht jede Gruppe nur einmal. Wählen Sie eine Gruppe, die in derselben Spalte schon auf einem anderen Platz steht, tauschen die beiden ihre Plätze. Links und rechts darf dieselbe Gruppe aber gleichzeitig stehen, etwa VFO auf beiden Seiten. Beide zeigen dann dasselbe, und ein Klick auf die Überschrift klappt die Gruppe auf beiden Seiten zu. Die Memory-Receiver gibt es nur einmal: Wählen Sie sie in einer Spalte, verschwinden sie aus der anderen.

Jedes Standard-Layout bringt seine eigene Belegung mit. In Def#1 und Def#2 stehen rechts 1 Clock UTC, 2 Instrumente, 3 Band/Mode, 4 Empfang, 5 VFO, 6 Audio, 7 Transmit. Links stehen in Def#1 Rufzeichen, Memory-Receiver, Panel-Reihe 1 und Panel-Reihe 2, in Def#2 Clock Local und die Memory-Receiver. Def#3 verteilt die Instrumente auf beide Seiten: links Rufzeichen, Instrumente RX, Band/Mode, Empfang und Memory-Receiver, rechts Instrumente TX, VFO, Audio und Transmit. Die Reihenfolge gilt für Klassisch und für Gruppen.

**Instrumente RX** zeigt nur AF, Pegel, S und S/N, **Instrumente TX** nur ALC, MIC, PO und PTT. Beide stehen immer da, auch wenn die Instrumente sonst zwischen Empfang und Senden umschalten. **Instrumente Status** zeigt Bake, FPGA und RF. So können Sie zum Beispiel die Sendeinstrumente in die linke Spalte stellen und die Empfangsinstrumente in die rechte.

**Clock UTC** zeigt Datum und Uhrzeit in UTC auf die Minute genau, etwa „2026-12-13  21:47  UTC“. So landet im Log keine falsche Zeit. **Clock Local** zeigt die Ortszeit Ihres Rechners und nennt den Abstand zu UTC mit, zum Beispiel „13.12.2026  22:47  UTC+1“. Sie können eine der beiden Uhren aufstellen oder beide, auch untereinander. **Rufzeichen** zeigt Ihr Rufzeichen in derselben Schrift und Größe wie die Uhrzeit, und zwar das unter Radio eingetragene, sonst das der Registrierung. Bei *Gruppen* haben alle drei wie die anderen eine Überschrift zum Zuklappen.

Die linke Spalte klappen Sie mit der Taste **<** links über dem Bandscope ein und mit **>** wieder aus. Steht in der linken Spalte nichts, verschwinden Spalte und Taste ganz.

![Einstellungen, Seite Darstellung.](images/de/settings_display.png)

Unter **Audio** wählen Sie für **AF-Set 1** und **AF-Set 2** je einen
Lautsprecher und ein Mikrofon (Abschnitt 4.1). Darunter liegt der Datenweg für
USB-D und LSB-D mit festem Pegel für Ausgang und Eingang (Abschnitt 9.1). Steht er auf „wie Lautsprecher“ oder „wie
Mikrofon“, folgt er dem gültigen AF-Set.
Getrennt davon wählen Sie dort die Soundkarten und Pegel für CW-D und CW-R-D
(Abschnitt 9.6).

Stecken Sie eine Soundkarte im laufenden Betrieb an oder ab, merkt StyXmtr das
nach höchstens 2 Sekunden. Ein Neustart ist nicht nötig. Die Auswahllisten
zeigen gleich die neue Lage, und die Statuszeile meldet für 8 Sekunden, welche
Ihrer Soundkarten abgezogen oder angesteckt wurde. Verschwindet der gewählte
Lautsprecher, spielt StyXmtr über die Vorgabe des Systems weiter und kehrt
zurück, sobald er wieder da ist. Beim Mikrofon gibt es keinen Ersatz: Fehlt
es, bleibt Senden gesperrt, bis es wieder steckt. Ziehen Sie es während einer
Sendung ab, gibt StyXmtr die PTT sofort frei. Alle anderen Wechsel warten, bis
die Sendung vorbei ist.

Darunter legen Sie unter **Aufnahmen (Recording)** fest, in welchem Ordner
die Aufnahmen liegen und ob sie als WAV oder MP3 gespeichert werden
(Abschnitt 7.7). Für I/Q wählen Sie dort 16 oder 32 Bit und ob StyXmtr die
Aufnahme in Teile zu 1 oder 2 GB teilt.

Unter **Radio** steht ganz oben das benutzte **Radio** mit seiner Verbindung
(Abschnitt 3.1).

![Einstellungen, Seite Radio, oben das Radio.](images/de/settings_trx.png)

Darunter steht die Gruppe **Pluto**. Sie fasst zusammen, was StyXmtr im Gerät
selbst einstellt, in dieser Reihenfolge: Taktkorrektur, Abtastrate,
Höchstleistung, 2R2T-Modus, Empfang kalibrieren und Sendepuffer. Darunter steht
die Gruppe **StyXmtr**. Was dort steht, wirkt nur in StyXmtr oder über die
LO-Frequenz, die StyXmtr dem Pluto vorgibt. Alle Werte in diesen beiden Gruppen
merkt sich StyXmtr für jedes Radio einzeln.

Die **Taktkorrektur** stellt den Referenztakt des Pluto nach. Aus diesem einen
Takt leitet der Pluto Empfang, Senden und Abtastrate ab. Weicht sein Quarz ab,
liegen deshalb Empfang und Senden gemeinsam daneben. Sie tragen die Korrektur in
ppm ein, von −100 bis +100. Auf QO-100 macht 1 ppm im Empfang rund 0,74 kHz aus
und beim Senden 2,4 kHz. Ist der Pluto verbunden, zeigt das Feld, was gerade im
Pluto steht, auch wenn ein anderes Programm es geschrieben hat. Darunter steht
derselbe Wert in Hertz. Der Pluto behält eine Korrektur, bis er stromlos ist,
also bis Sie ihn von USB und Netzteil trennen.

Einen geänderten Wert schreibt StyXmtr beim nächsten Verbinden. Ist der Pluto
verbunden, verbindet StyXmtr dafür kurz neu, nie mitten in einer Sendung. Mit
dem Haken **Beim Verbinden anwenden** schreibt StyXmtr Ihren Wert bei jedem
Verbinden, auch 0. So gilt immer Ihr Wert, egal welches Programm vorher lief.
Setzen Sie den Haken, während das Feld einen Wert aus dem Pluto zeigt,
übernimmt StyXmtr genau diesen Wert. Der Pluto rechnet in ganzen Hertz. Nach
dem Schreiben steht deshalb ein Wert im Feld, der auf etwa 0,025 ppm gerundet
ist.

Liegt der interne Takt mehr als 100 ppm neben 40 MHz, sendet StyXmtr nicht,
weil die Sendefrequenz dann weit daneben läge. Hängt der Pluto an einer
externen Referenz, etwa einem GPSDO, gehört hier 0 hin. Eine Korrektur würde
die genaue Referenz verstimmen, und die Zeile unter dem Feld weist darauf hin.
Die Taktkorrektur ist nicht dasselbe wie der RX-Offset. Der RX-Offset gleicht
vor allem die Ablage des LNB aus und rechnet nur in StyXmtr, die Taktkorrektur
wirkt im Pluto selbst. Wer beides benutzt, sollte erst den Takt korrigieren und
dann den RX-Offset neu bestimmen.

Mit der **Abtastrate** legen Sie fest, wie schnell der Pluto abtastet, für
Empfang und Senden. Der Wasserfall zeigt rund 80 % davon. Zur Wahl stehen 0,768
MS/s (sparsam), 1,344 MS/s (Standard), 2,304 MS/s (breit) und 3,072 MS/s (sehr
breit). Sparsam entlastet einen schwachen Rechner oder eine langsame Verbindung
zum Pluto. Auf QO-100 zeigt der Wasserfall dann aber nicht mehr den ganzen
Transponder, und der LO sitzt in einer Lücke zwischen den Baken statt darunter.
Breit und sehr breit zeigen mehr von 2 m, 70 cm und den höheren Bändern. Sie
kosten deutlich mehr Rechenleistung, auf dem Raspberry Pi oft zu viel. Leer gilt
der Wert aus der Konfiguration. Eine neue Installation trägt 0,768 MS/s ein,
weil diese Rate auch über eine langsame Verbindung vollständig ankommt. Ist der
Pluto verbunden, verbindet StyXmtr nach einer Änderung kurz neu, nie mitten in
einer Sendung. Schafft die Verbindung zum Pluto die gewählte Rate nicht, zeigt
die Fußzeile, wie viel davon ankommt. Dann setzt der Ton aus, und die Bake
rastet nicht ein. Wählen Sie in diesem Fall eine kleinere Rate. Ein Pluto mit
einem älteren USB-Netzwerkadapter am 100-Mbit-Anschluss schaffte bei uns nur bis
1,344 MS/s. Mit einem Gigabit-Adapter am Gigabit-Anschluss kamen bei 2,304 MS/s
beide Richtungen fast vollständig an, bei 3,072 MS/s nur noch rund 85 % des
Sendestroms. Reißt der Sendestrom kurz ab, half bei uns ein größerer
Sendepuffer (siehe unten).

Den Sendestrom misst StyXmtr genauso. Kommen beim Pluto zu wenige Sendewerte
an, steht in der Fußzeile *Senden: Pluto bekommt nur …*. Das Sendesignal reißt
dann und wird breit, auch wenn der Empfang sauber läuft. Auch hier hilft eine
kleinere Rate. Kurze Stockungen zeigt die Fußzeile beim Sendestrom nicht an.
Der Pluto hält ab und zu für gut 0,2 s einen Sendeblock an. Der Sendepuffer
überbrückt das, danach holt der Strom auf, und auf der Frequenz fehlt nichts.
Solche Stockungen stehen nur im Protokoll. Die Warnung erscheint erst, wenn
länger als 20 s zu wenige Sendewerte ankommen.

Steht schon die kleinste Rate von 0,768 MS/s, gibt es keine kleinere mehr. Die
Fußzeile sagt dann, dass der Rechner oder die Verbindung nicht nachkommt, und
nennt, wie viel vom Rechner StyXmtr gerade braucht. Fahren Sie mit der Maus
darauf, steht dort auch die Last aller Programme zusammen. Ist der Rechner
ausgelastet, schließen Sie andere Programme und stellen den Energieplan auf
Höchstleistung, einen Laptop betreiben Sie am Netz. Sonst liegt es an der
Verbindung: Binden Sie den Pluto direkt per USB oder über ein schnelleres Netz
an. Ein Fehlerbericht (Kapitel 15) nennt Prozessor, Arbeitsspeicher und Last.

Es folgt die **Höchstleistung**: so viel sendet der Pluto bei 100 % von PWR
und Tune-PWR, von −35 bis 0 dBm. Bleibt das Feld leer, gelten 0 dBm. Sie
ist die Grenze, die der Sendezweig beim Verbinden übernimmt und danach festhält.
Ist der Pluto verbunden, verbindet StyXmtr nach einer Änderung kurz neu, nie
mitten in einer Sendung. Neben dem Feld steht, welcher Wert gerade gilt. Eine
neue Installation trägt 0 dBm ein. Seit 0.7.1b10 sendet StyXmtr bei gleicher
Höchstleistung stärker als vorher, bei 0,768 MS/s um rund 12 dB, bei 1,344 MS/s
und darüber um rund 6 dB. Steht eine Endstufe hinter dem Pluto, prüfen Sie die
Leistung vor dem ersten Durchgang.

Der **2R2T-Modus** ist für einen Pluto mit zwei Empfangs- und zwei
Sendekanälen gedacht, ab Werk ist er aus. Dazu muss die Firmware des Pluto auf
`2r2t` stehen (`fw_setenv mode 2r2t`, dann neu starten). Mit Haken stehen
*ANT RX1/RX2* und *ANT TX1/TX2* in der Seitenleiste über Band und Mode, und
StyXmtr merkt sich die Wahl für jedes Band (Abschnitte 5.5 und 7.2). Ohne
Haken gibt es diese Auswahl nicht: Der Pluto empfängt immer auf RX1 und sendet
auf TX1, auch wenn vorher RX2 oder TX2 gewählt war. Die gemerkte Wahl je Band
bleibt erhalten und gilt wieder, sobald Sie den Haken setzen. Ist der Pluto
verbunden, verbindet StyXmtr dafür kurz neu.

Darunter steht **Empfang kalibrieren**. StyXmtr misst dabei rund eine halbe
Minute lang Verstärkung und Rauschboden gegen den belegten Transponder. Die
Schüssel muss dafür stehen, und die Baken müssen zu sehen sein. Eine stehende
Verbindung trennt StyXmtr dafür kurz und baut sie danach wieder auf. Es sendet
dabei nie. Mit *Messung übernehmen* gilt das Ergebnis ab jetzt. Davon
hängen S/N-Anzeige, Rauschsperre und die Grenze der Tonregelung ab.
Die Messung hält auch fest, wie das Rauschen zu den Rändern des Transponders
hin abfällt, denn dort ist er weniger empfindlich. S/N rechnet so überall gegen
das Rauschen an der eingestellten Frequenz, und ein freier Kanal zeigt auch am
Rand etwa 0 dB. Haben Sie zuletzt mit einer älteren Version kalibriert,
kalibrieren Sie einmal neu.
Gemessen wird immer auf dem QO-100-Transponder. Der Airspy HF+ erreicht ihn mit
einem üblichen LNB nicht, StyXmtr sagt das dann. Bei einem RTL-SDR gilt die Messung
nur, wenn der Stick am LNB Ihrer QO-100-Schüssel hängt.
Die Messung gilt nur für die Abtastrate, mit der Sie kalibriert haben. Der
Rauschboden je Hertz verschiebt sich mit den Filtern einer anderen Rate.
Wechseln Sie die Abtastrate, kalibrieren Sie deshalb neu. Bis dahin steht unter
dem Knopf ein Hinweis mit beiden Raten, und das Protokoll meldet es beim
Verbinden.
Das geht auch über die StyXmtr-Bridge. Dann misst der Rechner am Pluto, und
dieser PC übernimmt die Werte und schickt sie bei jedem Verbinden mit. Auf
beiden Rechnern muss dafür mindestens Version 0.8.4b6 laufen.

Darunter liegt der **Sendepuffer**, der Vorrat im Sendestrom zum Pluto, von 60
bis 500 ms. Stockt das Netz zum Pluto, etwa über WLAN, läuft dem Pluto beim
Senden der Vorrat aus. Jede solche Lücke reißt ein kleines Loch ins Signal, und
die Gegenstation hört Sie verzerrt oder abgehackt. Im Fehlerbericht steigt dann
`tx_underflows`. Erhöhen Sie den Wert in diesem Fall, zum Beispiel auf 300 ms.
Mehr Vorrat heißt etwas mehr Verzögerung beim Senden. Leer gilt der Wert aus der
Konfiguration. Ist der Pluto verbunden, verbindet StyXmtr nach einer Änderung
kurz neu, nie mitten in einer Sendung. Eine neue Installation trägt 300 ms ein.

Die Gruppe StyXmtr beginnt mit **Bänder und Konverter**, je Band ein Sende- und ein
Empfangskonverter in MHz. Ein leeres Feld heißt: kein Konverter. Bei QO-100
steht hier der Oszillator des LNB, wie er auf dem LNB steht, meist 9750, bei
manchen 10000 oder 10600. Leer gilt der Wert aus der Konfiguration. Ist der
Pluto verbunden, verbindet StyXmtr nach einer Änderung kurz neu, nie mitten in
einer Sendung.

Senden Sie auf QO-100 über einen Aufwärtsmischer, tragen Sie dessen Oszillator als
TX-Konverter ein. Beim Eingang auf 70 cm sind das meist 1968 MHz, auf 2 m 2256 MHz.
Der Pluto sendet dann auf 432 oder 144 MHz, und der Mischer setzt das Signal auf
2400 MHz um. Eingestellt und angezeigt wird weiter der Downlink, auch Bandgrenzen
und Bakenschutz gelten unverändert. Bleibt das Feld leer, sendet der Pluto selbst auf
2400 MHz. Werte, die nicht auf 2 m oder 70 cm führen, lehnt StyXmtr ab.

Eine Änderung des TX-Konverters lässt die Höchstleistung, wie sie ist. Prüfen Sie
deshalb vor dem ersten Durchgang, wie viel Leistung der Eingang des Mischers braucht
und verträgt, und stellen Sie die Höchstleistung passend ein. Schaltet der Mischer über +12 V auf der
ZF-Leitung auf Senden, darf diese Spannung nicht an den Pluto gelangen. Die
Bakenkorrektur gleicht nur den Empfang aus. Liegt der Oszillator des Mischers daneben,
korrigieren Sie das mit dem TX-Offset oder mit QTOC.

Die **Offset-Kompensation** hilft Stationen, bei denen Empfang oder Senden um
einen festen Betrag daneben liegt, wie in SDR Console. Den **RX-Offset** und
den **TX-Offset** tragen Sie in Hz ein, jeden mit eigenem Haken, von −100000
bis +100000 Hz. Der RX-Offset verschiebt alles Empfangene: Erscheint die Bake
500 Hz zu tief, tragen Sie +500 ein. Demodulator, Spektrum, Wasserfall und
Bake rücken gemeinsam, und auf QO-100 bleibt der ganze Transponder zu sehen.
Gesendet wird um den TX-Offset versetzt: Kommt Ihr Signal 300 Hz zu hoch an,
tragen Sie −300 ein. Der TX-Offset gilt sofort. Für den RX-Offset verbindet
StyXmtr kurz neu, wenn der Pluto verbunden ist.

Für das Vorzeichen gibt es eine einfache Regel: Den **Versatz**, den der
Bereich Baken-Sync. anzeigt (Abschnitt 8.1), übernehmen Sie mit demselben
Vorzeichen. Zeigt er −23000 Hz, tragen Sie −23000 ein. Steht schon ein
RX-Offset im Feld, zählen Sie den angezeigten Versatz dazu.

Auf QO-100 setzt StyXmtr den Empfangs-LO 25 kHz unter den Transponder. So
liegt die Gleichspannungsspitze des Pluto außerhalb des Bandes. Wandert der LNB
im Betrieb, rutscht das Band im abgetasteten Fenster. Bei 1,344 MS/s bleiben
oben nur 12,6 kHz Reserve, danach erreichen Sie das obere Bandende nicht mehr.
Deshalb führt StyXmtr den Empfangs-LO selbst nach. Zeigt die eingerastete Bake
3 s lang, dass oben oder unten weniger als 3 kHz Reserve übrig sind, setzt
StyXmtr den LO einmal neu. Sie hören eine kurze Lücke, die Bake bleibt
eingerastet, und das Log nennt alten und neuen LO. Solange Sie senden, QTOC
läuft oder eine I/Q-Aufnahme läuft, wartet StyXmtr damit. Ihr RX-Offset bleibt
unverändert.

Darunter steht die **Bakenkorrektur**, ab Werk an. StyXmtr misst die Bake und
gleicht damit die Drift des LNB im Empfang und im Wasserfall aus. Hängen Pluto
und LNB an einer GPS-Referenz, brauchen Sie das nicht. Ohne Haken kann eine
Fehlrastung der Bake, etwa bei Störungen oder schwacher Bake, die
Empfangsfrequenz nicht mehr verschieben. Gemessen wird weiter: Baken-Sync. zeigt
den Versatz mit dem Zusatz „Korrektur aus“, das S-Meter behält die Bake als
S9-Bezug, und die MM-Bake läuft. Der Haken gilt sofort und nur für das gewählte
Radio. Statt „eingerastet“ steht bei der Bake dann „Korrektur deaktiviert“, mit
grauem Punkt.

Darunter steht **Pegel ohne Bake**. Auf 2 m, 70 cm, 23 cm und 13 cm fehlt die
Bake als Bezug. Dort gilt S9 = −93 dBm nach der Empfehlung R.1 der IARU
Region 1. Den Pegel am Eingang schätzt StyXmtr aus der HF-Verstärkung und
einem Nennwert des Pluto. Dieser Nennwert ist nicht nachgemessen, und jeder
Pluto weicht etwas ab. Haben Sie ein Signal mit bekanntem Pegel, gleichen Sie
die Anzeige hier in dB ab: Zeigt StyXmtr zu wenig, erhöhen Sie den Wert, sonst
senken Sie ihn. Die Korrektur gilt sofort, von −30 bis +30 dB.

Am Ende der Seite steht die Gruppe **Radio-Übergreifend**. Was dort steht, gilt
für alle Radios gemeinsam: Leistungsschwache Rechner, Rufzeichen, PTT-Timer,
FM-Hub und FreeDV. Den FM-Hub erklärt Abschnitt 5.5.

**Leistungsschwache Rechner** hat nur eine Taste, **Preset**. Sie ist für Rechner
gedacht, die mit StyXmtr an ihre Grenze kommen, etwa ein älteres Notebook. Ein
Klick stellt alles auf die geringste Rechenlast: Abtastrate 0,768 MS/s, Resolution
coarse, alle Memory-Receiver aus, dazu QTOC-Decode, Transcription, CW Decoder,
HamDRM, ALT-Modem und Mic NR aus. Mic NR schaltet er nur im gewählten AF-Set aus.
Den Sendepuffer setzt er auf 500 ms. Das spart keine Rechenzeit, gibt einem
langsamen Rechner aber Reserve gegen Sendelücken. Dafür hören die anderen Sie
etwas später. Weil sich die Abtastrate ändert, verbindet StyXmtr kurz neu. Die
Memory-Receiver behalten Frequenz und Einstellungen, ein Klick auf MR1 bis MR8
schaltet sie wieder ein. Einen Rückweg per Knopf gibt es nicht. Was Sie
zurückhaben möchten, stellen Sie von Hand wieder ein. Die Betriebsart lässt der
Preset in Ruhe, damit er nicht in ein laufendes QSO eingreift. RADE braucht
allerdings zusätzlich Rechenleistung.

**Rufzeichen** ist Ihr eigenes Rufzeichen, 3 bis 10 Zeichen aus Buchstaben,
Ziffern, / und -. QTOC sendet es im Messsignal mit (Abschnitt 7.1). Bleibt das
Feld leer, nimmt StyXmtr das registrierte Rufzeichen, das dann grau im Feld
steht.

Danach kommt der **PTT-Timer**, von 0 bis 15 Minuten, ab Werk 5. So lange
sendet StyXmtr höchstens am Stück, ganz gleich, wer die PTT drückt: der Knopf,
die Taste **^**, VOX, Fußschalter, MIDI, die Konsole, rigctld oder Tune. Dann
geht es auf Empfang, und der nächste Druck oder Tritt sendet wieder. Die
verbleibende Zeit zeigt der Balken **PTT** unter den Instrumenten. Mit 0 ist
der PTT-Timer aus. StyXmtr überwacht die Sendedauer dann gar nicht mehr, die
Verantwortung liegt bei Ihnen. Eine Änderung gilt sofort, ohne neue Verbindung
zum Pluto, auch für eine laufende Sendung.

Ganz unten steht **FreeDV**. Ab Werk bleiben RADE und RADE V2 im
DIGI-Bereich des Bandplans, 10489,580 bis 10489,650 MHz. Verlässt der VFO
ihn, schaltet StyXmtr auf USB. Setzen Sie den Haken bei *FreeDV auf dem ganzen
NB-Transponder*, gilt der ganze Schmalbandtransponder von 10489,500 bis
10490,000 MHz. Erst außerhalb davon wird es USB. Außerdem springt StyXmtr
beim Wechsel auf RADE oder RADE V2 dann nicht mehr auf die Anruffrequenz
10489,640 MHz, die Frequenz bleibt stehen.

**IO-Steuerung** ist für USB-Relais gedacht. StyXmtr kennt zwei Sorten: Module mit
CH340-Chip, etwa das LCUS-1, LCUS-2 oder LCUS-4, und Platinen mit einem ATtiny45
(TINY45). Sie dürfen mehrere Module zugleich anschließen, auch beide Sorten gemischt.
Jedes Relais tastet eine Endstufe oder einen Sequenzer, schaltet mit der Verbindung
zum Pluto oder gehört zu einer Taste im Hauptfenster.

Alle Module stehen in einer Tabelle, eine Zeile je Relais. Beim Öffnen der Seite und
mit *Suchen* sieht StyXmtr nach, was am USB steckt, und die Tabelle wächst mit.
Eingeschaltet wird dabei nichts, das machen Sie mit dem Haken bei *Aktiv*. Ein CH340
kann nämlich auch in einem CW-Keyer stecken.

- **Typ** und **Anschluss** sagen, welches Modul es ist: beim CH340 die Schnittstelle,
  etwa `COM7`, beim TINY45 die Seriennummer aus fünf Zeichen. Steht dort „fehlt“, ist
  ein aktives Modul gerade nicht angesteckt.
- **Anzahl** ist die Zahl der Relais auf dem Modul: 1, 2, 4 oder 8. Der TINY45 meldet
  sie selbst.
- **Ereignis** und **Verzögerung** stellen Sie für jedes Relais einzeln ein. Mehrere
  Relais dürfen dasselbe Ereignis haben.

Fehlt ein Modul in der Liste, weil es einen anderen Chip hat, tippen Sie die
Schnittstelle unter der Tabelle ein und klicken auf *Hinzufügen*. Für das Ereignis
haben Sie die Wahl:

- **PTT**: Das Relais zieht zum Senden an. Die Verzögerung ist die Zeit vom Anzug
  bis zur Leistung, 30 bis 2000 ms. Braucht Ihre Endstufe länger zum Umschalten,
  stellen Sie hier mehr ein. Unter 30 ms geht es nicht, so lange braucht der Kontakt.
- **CONNECT**: Das Relais zieht an, sobald StyXmtr mit dem Pluto verbunden ist, und
  fällt beim Trennen ab. Damit schalten Sie etwa die Versorgung der Endstufe ein. Die
  Verzögerung ist die Zeit vom Verbinden bis zum Anzug, 0 bis 60000 ms.
- **GPO 1** bis **GPO 8**: Das Relais folgt der Taste mit diesem Namen. Damit schalten
  Sie zum Beispiel eine Antenne um oder den Vorverstärker ein. Die Verzögerung ist die
  Zeit vom Tastendruck bis zum Anzug, 0 bis 60000 ms. Beim Ausschalten fällt das
  Relais sofort ab. Geben Sie mehreren Relais denselben GPO, schaltet eine Taste alle
  zusammen.

*Prüfen* lässt die Relais dieses Moduls eine halbe Sekunde anziehen, ohne zu senden.
So finden Sie auch heraus, welches Modul an welchem Anschluss hängt, der Haken bei
*Aktiv* muss dafür nicht gesetzt sein. Relais, die gerade in Betrieb sind, lässt die
Prüfung aus: CONNECT-Relais, solange der Pluto verbunden ist, und die eines
eingeschalteten GPO.

![Einstellungen, Seite IO-Steuerung.](images/de/settings_ptt.png)

Beim Senden zieht zuerst das Relais an, erst nach seiner Verzögerung kommt die
Leistung. Haben mehrere PTT-Relais verschiedene Zeiten, auch auf verschiedenen
Modulen, zieht das mit der längsten zuerst an, und die Leistung wartet auf alle. Bei
200 und 50 ms zieht das zweite also 150 ms nach dem ersten an. Lassen Sie die PTT
vorher wieder los, fallen die Relais ab, und es geht keine Leistung hinaus. Beim
Loslassen wird erst der Pluto stumm, dann fallen alle PTT-Relais ab. So schaltet der
Kontakt nie unter HF. Die PlutoDVB2-Firmware tastet ihren eigenen PTT-Ausgang weiter
nach der Leistung. Im Netz gilt eine eigene Liste, dazu der nächste Absatz.
Ändern Sie etwas an den Relais, verbindet StyXmtr neu, und die CONNECT-Relais fallen
dabei kurz ab. Eingeschaltete GPO gehen dabei aus. Fehlt beim Verbinden ein Modul mit
CONNECT-Relais, versucht StyXmtr es alle fünf Sekunden wieder, die anderen Module
warten nicht darauf. Fehlt ein Modul mit PTT-Relais, sendet StyXmtr nicht. Stürzt
StyXmtr ab, bleiben angezogene Relais angezogen, bis Sie das Modul vom USB abziehen.
Der Pluto selbst ist dann stumm. Unter Linux muss der Benutzer in der Gruppe `dialout`
sein, auf dem Raspberry Pi ist er das ab Werk.

Im Netzbetrieb (*Pluto über StyXmtr-Bridge*, Abschnitt 3.1) schaltet der Dienst die
Relais an seinem eigenen Rechner, etwa am Raspberry Pi an der Schüssel. Die Seite
IO-Steuerung zeigt dann eine eigene Liste mit den Modulen dort. Sie steht neben der
Liste für diesen PC, beide bleiben gespeichert. *Suchen* fragt den Dienst, dafür
müssen Sie verbunden sein. Einen Anschluss von Hand tragen Sie so ein, wie ihn der
Rechner des Dienstes nennt, unter Linux etwa `/dev/ttyUSB0`. Ein Relais folgt auch im
Netz PTT, CONNECT oder einer GPO-Taste. Die GPO-Tasten schalten dann nur die Module am
Rechner des Dienstes, die Module an diesem PC ruhen. Endet die Verbindung zum Dienst,
fallen dort alle Relais ab, auch die auf einer GPO. *Prüfen*
lässt das Relais am Dienst 0,5 s anziehen, dafür braucht das Modul den Haken bei
*Aktiv*. Das alles geht nur mit der StyXmtr-Bridge, LogRunners Dienst kennt die Relais
nicht.

Die Tasten für die GPO stehen in der Gruppe **GPO**, zwei nebeneinander. Ab Werk zeigt
StyXmtr sie nicht. Wählen Sie sie unter **Darstellung** bei der Reihenfolge der linken
oder rechten Spalte aus, oder unter **User-Btn** für eine der Spalten dort. Beides
geht nur in einem eigenen Layout, nicht in den drei Standard-Layouts. Ein Klick
schaltet ein, der blaue Rahmen zeigt es an, der nächste Klick schaltet aus. Eine Taste
ohne Relais bleibt grau.

Die GPO arbeiten auch ohne Verbindung zum Pluto und bleiben an, wenn StyXmtr neu
verbindet. Beim Start sind immer alle aus, und beim Beenden fallen ihre Relais ab.
Lässt sich ein Relais nicht schalten, geht die Taste wieder aus, und unten in der
Statusleiste steht der Grund.

Die Platinen mit **TINY45** melden sich am PC als USB-Gerät „USBRelay1“, „USBRelay2“,
„USBRelay4“ oder „USBRelay8“ und brauchen keine serielle Schnittstelle. Sie können
etwas, das der CH340 nicht kann: Sie melden, welche Relais angezogen haben. StyXmtr
fragt das nach dem Tasten ab. Bleibt ein PTT-Relais aus, kommt keine Leistung, und
StyXmtr meldet den Fehler. *Prüfen* liest den Zustand ebenfalls zurück. Unter Linux
braucht der Benutzer Zugriff auf `/dev/hidraw*`. Die udev-Regel dafür legt
`install.sh` an, auf dem Raspberry Pi also ab Werk. Steht unter *Anschluss* „nicht
lesbar“, fehlt meist dieser Zugriff.

Unter Linux noch ein Hinweis zu mehreren CH340: Namen wie `/dev/ttyUSB0` und
`/dev/ttyUSB1` können nach einem Neustart vertauscht sein. Dann würde das falsche
Modul schalten. Tragen Sie in diesem Fall die festen Namen aus `/dev/serial/by-path/`
unter der Tabelle ein und lassen Sie die Zeilen mit `ttyUSB` ohne Haken.

Darunter folgt der **Fußschalter**. Er hängt an einem USB-Seriell-Adapter mit
FTDI-Chip und tastet wie die PTT-Taste, auch im Netz (RemoteRig). Lesen kann
der PC nur die Eingänge CTS, DSR und DCD. RTS und DTR sind Ausgänge, StyXmtr
setzt beide dauerhaft auf „an“. So bringt der Schalter seine Spannung gleich
mit: Er verbindet RTS mit CTS (DB9: Pin 7 und 8) oder DTR mit DSR (Pin 4 und
6). Bei einem FTDI-Kabel mit TTL-Pegel legt der Schalter einfach CTS auf Masse.
Setzen Sie den Haken bei *PTT über Fußschalter* und wählen Sie unter *Leitung*
den Eingang. *Automatisch* nimmt den einen gesteckten FTDI-Adapter, sonst
wählen oder tippen Sie die Schnittstelle (Windows `COM5`, Linux `/dev/ttyUSB1`,
macOS `/dev/cu.usbserial-…`).

*Halten* sendet, solange der Fuß auf dem Pedal steht. *Rastend* wechselt mit
jedem Tritt zwischen Senden und Empfang. Beides endet spätestens mit dem PTT-Timer unter *Radio* (ab Werk 5 Minuten). Für
einen Schalter mit Öffner setzen Sie *Umkehren*. Die Zeile darunter zeigt live,
ob der Schalter offen oder gedrückt ist. Damit prüfen Sie die Verdrahtung ohne
Pluto. Steht der Fuß beim Start oder beim Einstecken schon auf dem Pedal,
sendet StyXmtr erst, nachdem Sie einmal losgelassen haben. Ziehen Sie den
Adapter ab, geht StyXmtr sofort auf Empfang.

Unter **User-Btn** stellen Sie den Bereich hinter dem Knopf **User-Btn** zusammen. Der Knopf steht in Panel-Reihe 2 zwischen Tune und Voice-Keyer und klappt einen Bereich mit Spalten nebeneinander auf. Unter **Anzahl der Spalten** legen Sie fest, wie viele es sind, eine bis fünf. Ab Werk sind es drei. Normalerweise teilen sich die Spalten die Breite gleichmäßig. Setzen Sie den Haken bei **Bedienelemente behalten ihre Standardbreite**, wird jede Spalte so breit wie die rechte Spalte, mit einem Memory-Receiver so breit wie die linke. Die Spalten stehen dann in der Mitte, links und rechts bleibt gleich viel Platz frei. Jede Spalte hat drei Plätze untereinander. Für jeden Platz wählen Sie eine der Gruppen, die auch in der linken und rechten Spalte stehen können, etwa VFO, Audio oder Transmit, oder einen einzelnen Memory-Receiver. Mit **–** bleibt ein Platz leer, die Gruppen darunter rücken nach oben. In einer Spalte steht jede Gruppe nur einmal: Wählen Sie eine, die dort schon steht, tauschen die beiden Plätze. In mehreren Spalten darf dieselbe Gruppe dagegen stehen, auch gleichzeitig in einer Seitenspalte; alle zeigen dasselbe. Die Memory-Receiver stehen nicht als ganze Gruppe in der Liste, sondern einzeln: **Memory-Receiver MR1**, **MR2** und so weiter, so viele, wie unter Darstellung bei **Anzahl der Memory-Receiver** eingestellt sind. Steht die Zahl auf 4, finden Sie MR1 bis MR4. Ein Empfänger zeigt im User-Bereich dasselbe wie in seiner Spalte und lässt sich dort genauso bedienen. Eine Spalte, die Sie ausblenden, behält ihre Auswahl für später. Ab Werk stehen Empfang, Transmit und Audio nebeneinander, je eine Gruppe pro Spalte. Jedes Layout merkt sich seine Auswahl und den Haken für sich.

Unter **Tasten der Gruppe GPO** geben Sie den acht GPO-Tasten eigene Namen, zum Beispiel „Antenne 2 m“. Lassen Sie ein Feld leer, heißt die Taste weiter GPO 1 bis GPO 8. Die Namen gelten für alle Layouts. Welches Relais eine Taste schaltet, stellen Sie unter **IO-Steuerung** ein.

Unter **Frequenzlabels** steht die Tabelle der grünen Marken über dem
Wasserfall. Jede Zeile hat einen Haken bei **Anzeige**, die **Frequenz** in
kHz, dazu **Mode**, **Filter** und **NR**, dann die **Marke**, also das kurze Wort über dem Wasserfall, und eine
**Beschreibung** für den Hinweis unter der Maus. Alle Werte können Sie
überschreiben, auch die der fünf vorgegebenen Zeilen. Mit **Hinzufügen** legen
Sie eine eigene Zeile an. Sie übernimmt die Frequenz, auf der der VFO gerade
steht. Sobald Sie ihr eine Marke geben, erscheint sie über dem Wasserfall.
Was Sie bei **Mode**, **Filter** und **NR** wählen, stellt ein Klick auf die
Marke gleich mit ein. Steht dort „–“, bleibt die Einstellung, wie sie gerade
ist. In USB-D, LSB-D, CW-D, CW-R-D und RADE regelt StyXmtr Filter und NR
selbst, die beiden Felder sind dann grau.
**Löschen** entfernt eine Zeile. **Standardwerte** holt die fünf vorgegebenen
Zeilen zurück, Ihre eigenen bleiben stehen. Die Tabelle gilt für alle Layouts.

Unter **StyXmtr-Reporter** legen Sie fest, ob StyXmtr Ihre Empfangsfrequenz auf
QO-100 im Internet veröffentlicht und ob die Rufzeichen anderer Stationen über
dem Wasserfall stehen. Ab Werk ist beides aus. **Liste anzeigen** öffnet das
Fenster mit allen Stationen (Abschnitt 9.10).

Unter **Schnittstellen** schalten Sie den rigctld-Ausgang, den TCI-Server und die
Freigabe für LogRunner ein, mit Adresse und Schlüssel zum Abschreiben. **MIDI** richtet
einen MIDI-Controller ein (Abschnitt 9.4), **Konsole** die Logitech MX
Creative Console ohne Logi Options+ (Abschnitt 9.5.1). **Registrierung**
zeigt den Stand und das Feld für den Schlüssel.

**Über** zeigt Version, Datenordner und die mitgelieferten Bestandteile.
Hier sehen Sie auch nach einer neuen Version und laden sie herunter
(Abschnitt 2.4).

**Fehlerbericht** stellt alles zusammen, was der Autor für die Fehlersuche
braucht (Kapitel 15).


## 11. Registrierung

StyXmtr ist kostenlos. Eine **Beta** läuft 90 Tage ab ihrem Bau und braucht
keine Registrierung. 14 Tage vor dem Ende erinnert sie daran, danach startet
sie nur noch mit dem Hinweis auf die neue Version.

Eine **Vollversion** läuft 30 Tage ohne Registrierung. Danach braucht sie einen
Schlüssel. Sie registrieren sich mit Rufzeichen und E-Mail-Adresse auf der
Website und bekommen einen Schlüssel, der mit `PT1-` beginnt. Tragen Sie ihn im
Startfenster oder unter *Einstellungen > Registrierung* ein.
Am einfachsten kopieren Sie ihn aus der Mail und fügen ihn mit Strg+V oder
über die rechte Maustaste (*Einfügen*) ins Feld ein. Leerzeichen und
Zeilenumbrüche aus der Mail entfernt StyXmtr von selbst. Der Schlüssel gilt
ohne Ablauf, und StyXmtr prüft ihn ohne Internet. Ein Schlüssel für LogRunner
(`LR1-`) passt hier nicht, StyXmtr braucht seinen eigenen.

Die Registrierung kostet nichts und verpflichtet Sie zu nichts. Wir nutzen sie
nur, um zu erfahren, wer StyXmtr verwendet. Das steht auch oben auf der Seite
*Registrierung*.

Unter der Taste *Registrieren (Website)* steht der Abschnitt **Unterstützung**.
Wenn Ihnen StyXmtr den Funkbetrieb erleichtert, freuen wir uns über einen
virtuellen Kaffee. Die Tasten *Kaffee spendieren (Ko-fi)* und *Über PayPal
unterstützen* öffnen die Seite im Browser, beide Adressen stehen darunter im
Klartext.


## 12. Werkzeuge

### 12.1 Kalibrieren auf der Befehlszeile

`styxmtr-calibrate` macht dieselbe Messung wie *Empfang kalibrieren*, etwa
für den Pi an der Schüssel. Es sendet nie.

```
styxmtr-calibrate --config <datei.json>
```

Ohne `--apply` zeigt es nur an. Mit `--apply` trägt es Verstärkung und
Rauschboden in die angegebene Datei ein. Schließen Sie StyXmtr vorher, damit
der Pluto frei ist.

### 12.2 Die StyXmtr-Bridge

`styxmtr-service --net` ist die StyXmtr-Bridge für den Pi an der Schüssel, wie in
Abschnitt 2.3. Sie spricht dieselbe Leitung wie LogRunners Dienst.


## 13. Befehlszeile

| Schalter | Wirkung |
|---|---|
| `--config <datei>` | eigene Konfiguration statt der von LogRunner |
| `--uri <uri>` | gleich an diesem Gerät rechnen |
| `--remote <host[:port]>` und `--token <t>` | mit einer StyXmtr-Bridge verbinden |
| `--no-tx` | Senden sperren |
| `--rigctld`, `--rigctld-port <n>` | rigctld-Ausgang einschalten |
| `--tci`, `--tci-port <n>` | TCI-Server einschalten (Port 50001 oder der angegebene) |
| `--share`, `--share-port <n>`, `--share-lan` | für LogRunner freigeben; mit `--share-lan` auch im Netz statt nur am selben PC |
| `--muted`, `--no-audio` | stumm starten, ganz ohne Ton |
| `--version` | Version zeigen |
| `--diagnose` | Fehlerbericht ohne Oberfläche als Datei anlegen und öffnen (Kapitel 15) |


## 14. Wenn etwas nicht geht

**„libiio nicht gefunden“**: Unter Windows und am Mac gehört libiio zu
StyXmtr. Fehlt sie, ist die Installation unvollständig: Installieren Sie
StyXmtr neu. Auf dem Pi fehlt das Paket `libiio0`.

**Der Pluto öffnet nicht**: Prüfen Sie die Adresse unter
*Einstellungen > Radio*. Hält LogRunner oder ein Dienst den Pluto
schon, ist er belegt.

**Am Mac findet StyXmtr den Pluto nicht**: Erlauben Sie das lokale Netzwerk
unter *Systemeinstellungen > Datenschutz & Sicherheit* (Abschnitt 2.2).

**„Senden gesperrt“**: Sie haben StyXmtr mit `--no-tx` gestartet.

**CW, AM oder FM lassen sich auf QO-100 nicht senden**: Das ist Absicht, siehe
Kapitel 7.
Mit einem CW-Programm senden Sie CW in CW-D oder CW-R-D auch auf QO-100
(Abschnitt 9.6).

**Die Einheit S, dBm oder dBµV lässt sich nicht wählen**: Auf QO-100 ist die
Bake noch nicht eingerastet. Auf einem direkten Band liegt die Frequenz unter
144 MHz, dort gibt es keinen festgelegten Bezug für S9.

**HamDRM findet kein Bild**: Prüfen Sie, ob USB eingestellt ist und NR und
Auto-Notch aus sind. Bleiben Lücken, hilft REQ Missing (Abschnitt 7.8).

**„Port … ist auf diesem PC belegt“** oder **„Port … nicht frei“** beim
rigctld-Ausgang, beim TCI-Server oder bei der Freigabe: Ein anderes Programm benutzt den Port
schon, etwa ein laufendes LogRunner.

**Kein Ton**: Prüfen Sie unter *Einstellungen > Audio*, welcher Lautsprecher
gewählt ist, und ob AF Mute an ist.

**Die Konsole bleibt „nicht gefunden“**: Auf dem Pi fehlt vielleicht die
udev-Regel. Lassen Sie das Installationsskript noch einmal laufen. Das
Dialpad muss über die Bluetooth-Einstellungen des Systems gekoppelt sein und
auf dem Kanal dieses Rechners stehen (Taste Easy-Switch). Unter Windows und
macOS steht sonst ein Hinweis, dass Logi Options+ läuft (Abschnitt 9.5.1).

**Das Dialpad lässt sich am Mac nicht öffnen**: Über Bluetooth meldet sich
das Dialpad auch als Maus. Solche Geräte gibt macOS nur mit der Freigabe
*Eingabeüberwachung* heraus. StyXmtr fragt beim ersten Versuch danach. Schalten
Sie StyXmtr unter *Systemeinstellungen > Datenschutz & Sicherheit >
Eingabeüberwachung* ein und starten Sie StyXmtr neu. Nach jedem Update fragt
macOS noch einmal. Das Keypad am USB-Kabel braucht die Freigabe nicht.

**Das Keypad zeigt Bilder von Logi Options+**: Dann läuft Options+ noch und
zeichnet über die Bilder von StyXmtr. Halten Sie es mit der Taste auf der Seite
*Konsole* an.

**Aussetzer im Ton oder Lücken im Sendesignal**: Die Statuszeile zählt
verlorene Blöcke und Aussetzer. Steigen die Zahlen, hängen Sie Rechner und
Pluto per Kabel statt WLAN ans Netz. Meldet die Fußzeile *Pluto liefert nur …*
oder *Senden: Pluto bekommt nur …*, schafft die Verbindung die Abtastrate nicht
(Kapitel 10, Abtastrate).

Den Weg zum Pluto können Sie auch ohne StyXmtr prüfen. Drei Dinge verraten
einen ungeeigneten Netzwerkadapter am häufigsten:

- **Geschwindigkeit der Verbindung.** Viele USB-Netzwerkadapter verbinden nur
  mit 100 Mbit/s. Das fällt im Alltag nicht auf. StyXmtr überträgt je Richtung
  4 Byte pro Abtastwert. Bei 0,768 MS/s sind das rund 3,1 MB/s (25 Mbit/s),
  bei 1,344 MS/s rund 5,4 MB/s (43 Mbit/s), bei 2,304 MS/s rund 9,2 MB/s
  (74 Mbit/s) und bei 3,072 MS/s rund 12,3 MB/s (98 Mbit/s). So viel geht zum
  Pluto hin und noch einmal so viel zurück, dazu kommt etwas für das
  Netzprotokoll. Das Kabel trägt beide Richtungen getrennt, die 100 Mbit/s
  gelten also je Richtung. Rechnerisch reicht das bis 2,304 MS/s, für
  3,072 MS/s nicht mehr. Unter Windows zeigt die PowerShell die Geschwindigkeit jedes
  Adapters:

  ```
  Get-NetAdapter | Format-Table Name, InterfaceDescription, LinkSpeed
  ```

  Unter Linux und auf dem Pi zeigt `ethtool eth0` (Name des Adapters
  anpassen) die Zeile `Speed`, am Mac *Systemeinstellungen > Netzwerk >
  Details > Hardware*.

- **Schwankende Laufzeit.** Ein Ping über eine Minute zeigt, ob die Pakete
  gleichmäßig ankommen. Setzen Sie die Adresse Ihres Pluto ein:

  ```
  ping -n 60 -l 1400 192.168.2.1
  ```

  Am Mac und unter Linux heißt es `ping -c 60 -s 1400 192.168.2.1`. Über
  Kabel liegen die Zeiten meist unter 2 ms. Einzelne Ausreißer über 20 ms
  oder verlorene Pakete passen zu Aussetzern im Sekundentakt. Bei WLAN sind
  solche Ausreißer normal, deshalb gehört der Pluto ans Kabel.

- **Energiesparen am Adapter.** Schalten Sie in den Eigenschaften des
  Adapters (Windows: *Geräte-Manager > Netzwerkadapter > Eigenschaften >
  Erweitert*) *Energy Efficient Ethernet* oder *Green Ethernet* aus. Unter
  *Energieverwaltung* nehmen Sie den Haken bei „Computer kann das Gerät
  ausschalten“ heraus. Unter Windows gehört auch das selektive USB-Energiesparen
  in den Energieoptionen dazu. Diese Sparfunktionen legen den Adapter in
  kurzen Pausen schlafen, und das Aufwachen kostet genau die Millisekunden,
  die dem Sendestrom fehlen.

Hilft das alles nicht, wählen Sie eine kleinere Abtastrate. Mit 0,768 MS/s
kommt StyXmtr auch über eine langsame Verbindung aus.


## 15. Fehlerbericht schicken

Hilft nichts aus Kapitel 14, schreiben Sie dem Autor eine E-Mail. Damit er
den Fehler schnell findet, legt StyXmtr alles Nötige als Text bereit.

Öffnen Sie *Einstellungen > Fehlerbericht*. StyXmtr stellt den Bericht in ein
paar Sekunden zusammen: System und Grafik, Verbindung und Pluto, Ton, MIDI,
Schnittstellen, die Konfiguration, Ihre Einstellungen und die letzten 300
Zeilen des Protokolls. *In die Zwischenablage kopieren* übernimmt ihn, in der
E-Mail fügen Sie ihn ein. Schreiben Sie in ein paar Sätzen dazu, was Sie
getan haben und was dann passiert ist. Hängen Sie lieber eine Datei an, legt
*Als Datei speichern* den Bericht als `StyXmtr-Diagnose.txt` in den Ordner
`StyXmtr` in Ihrem Benutzerordner.

Unter *System* steht auch, auf welchem Rechner StyXmtr läuft: Prozessor,
CPU-Kerne und Threads, Arbeitsspeicher und unter Windows der Energieplan. Dazu
kommt, wie viel vom Rechner StyXmtr selbst gebraucht hat: über die letzte
Minute, als höchster Wert in 5 Sekunden der letzten 10 Minuten und seit dem
Start. Die Prozente zählen wie im Task-Manager, also bezogen auf den ganzen
Rechner. Daneben steht die Last aller Programme zusammen. Hakt der Ton oder
meldet StyXmtr, der Pluto liefere zu wenig, zeigt das, ob der Rechner nicht
nachkommt. Den Höchstwert sieht man auch dann noch, wenn Sie nach dem Senden
schon wieder empfangen.

Schlüssel, Token und Kennwörter stehen nicht im Bericht. Ihr Rufzeichen und
die Adresse des Pluto stehen darin, denn ohne sie lässt sich ein
Verbindungsfehler kaum nachvollziehen. Sie sehen den ganzen Text, bevor Sie
ihn abschicken.

**Wenn StyXmtr gar nicht startet**, kommen Sie nicht bis zu den
Einstellungen. Dafür gibt es einen zweiten Weg:

- Windows: im Startmenü *StyXmtr Fehlerbericht*
- Raspberry Pi: im Startmenü unter Hamradio *StyXmtr Fehlerbericht*
- Mac: im Terminal `/Applications/StyXmtr.app/Contents/MacOS/StyXmtr --diagnose`

Das schreibt denselben Bericht ohne Oberfläche in die Datei
`StyXmtr-Diagnose.txt` und öffnet sie im Texteditor. Dabei schaut StyXmtr
auch nach, was am USB hängt, und fragt die zuletzt benutzte Adresse des Pluto
ab.

Sein Protokoll schreibt StyXmtr auch in die Datei `StyXmtr.log` im selben
Ordner. Wird sie größer als 1 MB, rückt sie als `StyXmtr.log.1` beiseite.

## 16. Anhang: Das QTOC-Verfahren

QTOC ist offen beschrieben. Mit den Angaben in diesem Kapitel können Sie einen
eigenen Sender und Empfänger für QTOC bauen, der mit StyXmtr zusammenarbeitet.
Die Werte stammen aus dem Quelltext (`src/dsp/pskcal.cpp`). Die Prüfwerte am
Ende rechnet bei jedem Bau ein Test nach.

QTOC ist frei. Jeder darf es ohne Rückfrage nachbauen, auch in eigenen
Programmen. Der Quelltext von StyXmtr liegt offen unter
github.com/DL1EGL/StyXmtr. Neben `src/dsp/pskcal.cpp` finden Sie dort ein
kleines Referenzprogramm in Python, `tools/qtoc_reference.py` (Abschnitt 16.8).

### 16.1 Überblick

| Größe | Wert |
|---|---|
| Modulation | BPSK, direkt gespreizt, ein Codedurchlauf je Symbol |
| Chiprate | 1000 Chips/s (Chipdauer Tc = 1 ms) |
| Spreizcode | m-Folge, 31 Chips |
| Symboldauer (Periode) | 31 ms, also rund 32,26 Symbole/s |
| Impulsform | Root-Raised-Cosine, Roll-off 0,5, ±4 Chips lang |
| Hilfsträger | 1500 Hz im NF-Signal |
| Belegte Bandbreite | 1500 Hz, von 750 bis 2250 Hz über der Sendefrequenz (USB) |
| Rahmen | 141 Perioden = 4371 Chips, mit Ein- und Ausschwingen 4379 Chips = 4,379 s |
| Ein Lauf | ein Rahmen, danach bleibt der Sender 1 s ohne Signal getastet |

StyXmtr sendet das NF-Signal in USB-D, also ohne Equalizer und Kompressor,
auf der eingestellten Frequenz im SSB-Teil von QO-100 oder im Bereich für
digitale Betriebsarten (Uplink 2400,080 bis 2400,150 MHz, bis 2700 Hz
Bandbreite). In LSB-D liegt es spiegelbildlich darunter. Ein Empfänger muss
nichts über Pegel oder Trägerphase wissen, das Verfahren ist darauf ausgelegt.

### 16.2 Der Spreizcode

Der Code ist die m-Folge zum Polynom x⁵ + x³ + 1, erzeugt mit einem
5-Bit-Schieberegister, das mit lauter Einsen startet. Jeder Takt gibt das
unterste Bit aus. Eine 1 wird zum Chip −1, eine 0 zum Chip +1:

```
state = 0b11111                       # 5 bits
for i in 0..30:
    bit     = state & 1
    chip[i] = -1 if bit else +1
    fb      = (state ^ (state >> 3)) & 1
    state   = (state >> 1) | (fb << 4)
```

Das ergibt (+ für +1, − für −1) `-----++--+-++-++++-+-+---+--+++`. Die zyklische
Autokorrelation ist 31 bei Verschiebung 0 und sonst überall −1. Jede Periode des
Rahmens beginnt mit Chip 0.

### 16.3 Der Rahmen

Jede Periode k trägt ein Vorzeichen s[k], +1 oder −1. Alle 31 Chips der Periode
werden damit multipliziert. Der Rahmen hat drei Teile:

| Perioden | Teil | Vorzeichen |
|---|---|---|
| 0 bis 47 | Präambel | alle +1 |
| 48 bis 60 | Sync | s[k] = s[k−1] · d, mit d aus dem negierten Barker-13: − − − − − + + − − + − + − |
| 61 bis 140 | Nutzlast, 80 Bits | s[k] = s[k−1] · (Bit 1 ergibt −1, Bit 0 ergibt +1) |

Sync und Nutzlast sind also differentiell codiert: Eine 1 kehrt das Vorzeichen
um, eine 0 lässt es stehen. Damit stört eine unbekannte Trägerphase nicht. Die
Präambel endet mit +1, die Sync-Perioden 48 bis 60 tragen deshalb
`-+-+---+--++-`. Das erste Nutzlastbit bezieht sich auf die letzte Sync-Periode
(−1).

### 16.4 Die Nutzlast

Die 80 Bits werden mit dem höchstwertigen Bit zuerst gesendet:

| Bits | Inhalt |
|---|---|
| 0 bis 59 | Rufzeichen, 10 Zeichen zu je 6 Bit |
| 60 bis 63 | Laufnummer 0 bis 15 |
| 64 bis 79 | CRC-16/CCITT-FALSE über die Bits 0 bis 63 |

Das Alphabet: 0 ist das Leerzeichen und füllt kurze Rufzeichen auf, 1 bis
26 sind A bis Z, 27 bis 36 die Ziffern 0 bis 9, 37 ist „/“ und 38 ist „-“. Die
Werte 39 bis 63 kommen nicht vor, ein Empfänger verwirft den Rahmen dann. Vor
dem Senden wird das Rufzeichen großgeschrieben, alle anderen Zeichen fallen weg,
nach 10 Zeichen ist Schluss. Beim Lesen fallen die Leerzeichen am Ende weg.

Die Laufnummer unterscheidet aufeinanderfolgende Läufe derselben Station.
StyXmtr zählt sie mit jedem Lauf weiter, nach 15 kommt 0.

Für die Prüfsumme werden die Bits 0 bis 63 zu 8 Bytes gepackt, höchstwertiges
Bit zuerst. CRC-16/CCITT-FALSE heißt: Polynom 0x1021, Startwert 0xFFFF, keine
Bitspiegelung, kein abschließendes XOR. Die 16 Bits folgen ebenfalls mit dem
höchstwertigen zuerst.

Ein Beispiel: „DL1EGL“ ergibt die Zeichenwerte 4, 12, 28, 5, 7, 12 und viermal 0
als Füllung. Mit Laufnummer 3 und Prüfsumme sind das die 80 Bits aus 16.7.

### 16.5 Die Signalform

Jeder Chip wird mit einem Root-Raised-Cosine-Impuls (Roll-off 0,5) geformt, der
auf ±4 Chips gekürzt und auf den Spitzenwert 1 gebracht ist. Chip 0 der ersten
Periode liegt 4 Chips nach dem ersten Abtastwert. Das Basisbandsignal x(t) wird
mit einem Cosinus von 1500 Hz multipliziert, dessen Phase beim ersten Abtastwert
0 ist:

```
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(t) otherwise  = (sin(pi t (1-b)) + 4 b t cos(pi t (1+b))) / (pi t (1 - (4 b t)^2))
p(t)            = h(t) / h(0)  for |t| <= 4,  else 0        (t in chips, b = 0.5)

x(t)  = sum over i = 0..4370 of  s[i div 31] * chip[i mod 31] * p(t/Tc - 4 - i)
a(t)  = x(t) * cos(2 pi * 1500 Hz * t)                     (Tc = 1 ms, t = 0 at sample 0)
```

StyXmtr bringt das Ergebnis zum Schluss auf den Spitzenwert 1. Die Abtastrate
ist frei wählbar. Den Sendepegel bestimmt Tune-PWR.

### 16.6 Empfangen

Wie ein Empfänger arbeitet, ist frei. So macht es StyXmtr, und so lässt es sich
gut nachbauen:

1. Den Empfang (bei QO-100 nach der Bakenkorrektur) um Sendefrequenz plus
   1500 Hz nach 0 Hz mischen und auf etwa 4 kHz dezimieren. Eine Periode hat
   dann 124 Abtastwerte.
2. Grobsuche: Blöcke von 31 ms zyklisch mit dem Code korrelieren (über die
   FFT), für Frequenzhypothesen im Abstand von 16 Hz. Die Beträge über
   48 Blöcke aufsummiert ergeben Codephase und Frequenz.
3. An dieser Codephase Periode für Periode entspreizen. Das gibt einen
   komplexen Wert z[k] je Periode.
4. Differentiell entscheiden: Re(z[k] · konj(z[k−1])) < 0 heißt Bit 1.
   Präambel und Sync-Wort legen den Anfang des Rahmens fest.
5. Feinfrequenz: Die entspreizte Präambel ist ein reiner Träger. Seine Drehung
   von Periode zu Periode ergibt die Frequenz auf Bruchteile eines Hertz.
6. Die 80 Nutzlastbits lesen und die Prüfsumme prüfen.

QTOC sucht das eigene Echo ±5 kHz weit, QTOC-Decode fremde Rahmen ±3 kHz weit.
Weil das Signal gespreizt ist, liegt es im Wasserfall rund 17 dB tiefer als ein
Träger gleicher Leistung. Die Korrelation über den ganzen Rahmen holt diese
Energie wieder heraus.

Schritt 4 und 5 lassen sich auch tauschen. Das Quadrat von z[k] · konj(z[k−1])
hängt nicht mehr von den Daten ab und liefert die Drehung schon vor der
Entscheidung. So macht es das Referenzprogramm. Wichtig ist das, weil ein Rest
von 8 Hz die Phase von Periode zu Periode schon um 90° dreht.

Statt I/Q-Daten taugt auch die NF eines gewöhnlichen SSB-Empfängers in USB. Der
Rahmen liegt dann bei 1500 Hz im NF-Band, und Schritt 1 mischt diese 1500 Hz
nach 0 Hz. Für die Sendefrequenz der Gegenstation ziehen Sie von der Mitte des
Signals 1500 Hz ab, in LSB zählen Sie 1500 Hz dazu. So setzt QTOC-Decode seine
Marke auf den VFO der Gegenstation.

### 16.7 Prüfwerte

Mit diesen Werten können Sie einen eigenen Encoder prüfen:

```
code (31 chips)                -----++--+-++-++++-+-+---+--+++
sync, period signs 48..60      -+-+---+--++-
CRC-16/CCITT-FALSE("123456789") 0x29B1
payload "DL1EGL", run 3        10C7051CC00000032C6C
  as bytes                     10 C7 05 1C C0 00 00 03 | CRC 2C 6C
audio "DL1EGL", run 3, 8000 Hz 35032 samples, sum of squares 8505.0258
  samples 4000..4005           -0.778686 -0.327081 0.617219 0.787136 0.000000 -0.696550
```

Die Abtastwerte gelten für die NF nach der Normierung auf den Spitzenwert 1
(Abschnitt 16.5). Damit prüfen Sie Impulsform, Zeitlage und Hilfsträger auf
einmal.

### 16.8 Das Referenzprogramm

`tools/qtoc_reference.py` ist ein kleiner Encoder und Decoder in Python, der nur
numpy braucht. Wir haben ihn allein nach diesem Kapitel geschrieben, ohne Teile
von StyXmtr. Er erzeugt Abtastwert für Abtastwert dasselbe Signal wie StyXmtr,
und ein Test prüft das bei jedem Bau.

```
python qtoc_reference.py encode DL1EGL 3 qtoc.wav --rate 48000
python qtoc_reference.py decode aufnahme.wav
python qtoc_reference.py selftest
```

`encode` schreibt einen Rahmen als WAV-Datei. In einen SSB-Sender in USB
eingespeist, ist das ein QTOC-Rahmen auf der eingestellten Frequenz. Senden Sie
nur in den Bereichen aus 16.1.

`decode` liest die NF eines SSB-Empfängers in USB: eine Mono-WAV-Datei mit
beliebiger Abtastrate, mindestens 4,6 s lang und mit dem ganzen Rahmen darin. Es
gibt Rufzeichen, Laufnummer, den Anfang des Rahmens und die Ablage des
Hilfsträgers von 1500 Hz aus. Es sucht ±600 Hz weit (`--search` ändert das) und
liest Rahmen ab etwa 25 dB-Hz C/N0.

`selftest` prüft die Werte aus 16.7 und liest einen verrauschten Rahmen.

## 17. Anhang: Das ALT-Modem

Das ALT-Modem (Adaptive LDPC Transfer, Abschnitt 7.9) ist offen beschrieben. Mit den
Angaben in diesem Kapitel können Sie einen eigenen Sender und Empfänger bauen, der
mit StyXmtr zusammenarbeitet. Die Werte stammen aus dem Quelltext
(`src/dsp/datalink*.cpp`, für das Bildformat `src/app/strip_picture.cpp`, für das
automatische Antworten `src/app/file_modem.cpp`). Die Prüfwerte in 17.9 rechnet bei
jedem Bau ein Test nach.

Das Verfahren ist frei. Jeder darf es ohne Rückfrage nachbauen, auch in eigenen
Programmen. Verschlüsselt wird nichts, und jeder Block nennt das Rufzeichen des
Senders. Der Quelltext von StyXmtr liegt offen unter github.com/DL1EGL/StyXmtr. Dort
finden Sie auch ein kleines Referenzprogramm in Python, `tools/alt_modem_reference.py`
(Abschnitt 17.10).

### 17.1 Überblick

| Größe | Wert |
|---|---|
| Modulation | ein Träger, BPSK, QPSK, 8PSK oder 16APSK |
| Symbolrate | 2100 Symbole/s |
| Impulsform | Root-Raised-Cosine, Roll-off 0,2, ±12 Symbole lang |
| Mitte im NF-Signal | 1550 Hz |
| Belegte Bandbreite | 2520 Hz, von 290 bis 2810 Hz über der Sendefrequenz (USB) |
| Fehlerschutz | LDPC mit Rate 1/2, 2/3 oder 3/4, Codewort 16200 oder 3240 Bit |
| Übertragung | eine Reihe von Blöcken ohne Pause, 0,50 bis 8,65 s je Block |

StyXmtr sendet das NF-Signal in USB-D, also ohne Equalizer und Kompressor. In LSB-D
liegt es gespiegelt, dann muss auch die Gegenstation LSB einstellen. Ein Empfänger
muss nichts über Pegel, Stufe oder Trägerphase wissen, alles steht im Signal.

So entsteht eine Sendung: Aus Dateiname und Datei wird eine Folge von Bytes, die
**Übertragung** (17.2). Der Sender schneidet sie in Stücke und packt jedes in einen
Block (17.3). Die Bits des Blocks werden verwürfelt, mit Fehlerschutz versehen und
umsortiert (17.4, 17.5). Daraus werden Symbole, dazu kommen bekannte Symbole für den
Empfänger (17.6), und am Ende steht das NF-Signal (17.7).

In diesem Kapitel gilt immer: Zahlen aus mehreren Bytes beginnen mit dem höchsten
Byte, Bytes mit dem höchstwertigen Bit. CRC-32 ist die Prüfsumme, die auch ZIP und PNG
benutzen (Polynom 0x04C11DB7, gespiegelt, Startwert und abschließendes XOR
0xFFFFFFFF).

Mehrfach gebraucht werden feste Zufallszahlen. Sie kommen aus einem kleinen Generator
(xorshift32), der je nach Zweck mit einem anderen Startwert beginnt:

```
next():                                  # 32-bit unsigned, state = seed at first
    state ^= state << 13
    state ^= state >> 17
    state ^= state << 5
    return state
```

### 17.2 Die Übertragung

| Bytes | Inhalt |
|---|---|
| 1 | Länge L des Dateinamens, 0 bis 80 |
| L | Dateiname in druckbarem ASCII (0x20 bis 0x7E). Andere Zeichen ersetzt StyXmtr durch „_“, zu lange Namen kürzt es vor der Endung |
| Rest | die Datei, unverändert |

Die Übertragung hat eine **Kennung**: die CRC-32 über alle ihre Bytes. Dieselbe Datei
mit demselben Namen hat also immer dieselbe Kennung. Alle Positionen in diesem Kapitel
zählen ab dem Längenbyte, das die Position 0 hat.

StyXmtr nimmt Dateien bis 4 MiB (4194304 Bytes) an und verwirft leere. Es behält
Bilder (JPEG, JPEG 2000, PNG, GIF, BMP, AVIF und das Format aus 17.11) und die
Endungen `.txt`, `.adi`, `.csv`, `.gpx` und `.pdf`. Alles andere verwirft es. Eigene
Bilder verkleinert es meist und sendet sie im Format aus 17.11. Ein JPEG oder JPEG 2000,
das schon kleiner ist, geht unverändert hinaus.

Eine **Nachricht** ist eine gewöhnliche Datei mit der Endung `.txt`. StyXmtr sendet
höchstens 200 Zeichen und zeigt Textdateien bis 1000 Bytes als Nachricht an. Der
Text ist UTF-8 oder Windows-1252: Was kein gültiges UTF-8 ist, liest StyXmtr als
Windows-1252. Der Name ist frei. StyXmtr nimmt Datum und Uhrzeit in UTC und einen
Bindestrich, etwa `261227143000-.txt`.

### 17.3 Der Block

Jeder Block steht für sich. Er sagt, zu welcher Übertragung er gehört und an welche
Stelle seine Bytes kommen. Blöcke dürfen deshalb in beliebiger Reihenfolge eintreffen,
doppelt kommen oder später mit einer anderen Stufe nachgeholt werden.

Die Nutzlast eines Blocks:

| Bytes | Inhalt |
|---|---|
| 1 | Format: 0x10 für ein Stück, 0x11 für einen Reserveblock (siehe unten). Andere Werte verwerfen |
| 4 | Kennung der Übertragung |
| 3 | Länge der ganzen Übertragung in Bytes |
| 3 | Position dieses Stücks |
| 2 | Länge dieses Stücks, mindestens 1 |
| 9 | Rufzeichen, 12 Zeichen zu je 6 Bit |
| … | das Stück, dahinter Nullbytes bis zur festen Größe |
| 4 | CRC-32 über alles davor, auch über die Nullbytes |

Beim Rufzeichen steht 0 für „kein Zeichen“, beendet es und füllt den Rest auf. 1 bis
26 sind A bis Z, 27 bis 36 die Ziffern 0 bis 9, 37 ist „/“. 38 bis 63 kommen nicht
vor, StyXmtr übergeht sie. „DL1EGL“ ergibt 4, 12, 28, 5, 7, 12 und sechsmal 0.

Wie viel hineinpasst, hängt von Stufe und Blocklänge ab. n sind die Bits des
Codeworts, k die Datenbits darin. **Stück** ist die größte Länge des Stücks, also
Nutzlast minus 26:

| Mode-Nummer | Mode | n | k | Nutzlast, Bytes | Stück, Bytes | Symbole | Dauer |
|---|---|---|---|---|---|---|---|
| 0 | BPSK 1/2 | 16200 | 8100 | 1012 | 986 | 18160 | 8,65 s |
| 1 | BPSK 1/2 | 3240 | 1620 | 202 | 176 | 3760 | 1,79 s |
| 2 | QPSK 1/2 | 16200 | 8100 | 1012 | 986 | 9160 | 4,36 s |
| 3 | QPSK 1/2 | 3240 | 1620 | 202 | 176 | 1960 | 0,93 s |
| 4 | QPSK 3/4 | 16200 | 12150 | 1518 | 1492 | 9160 | 4,36 s |
| 5 | QPSK 3/4 | 3240 | 2430 | 303 | 277 | 1960 | 0,93 s |
| 6 | 8PSK 2/3 | 16200 | 10800 | 1350 | 1324 | 6160 | 2,93 s |
| 7 | 8PSK 2/3 | 3240 | 2160 | 270 | 244 | 1360 | 0,65 s |
| 8 | 16APSK 2/3 | 16200 | 10800 | 1350 | 1324 | 4660 | 2,22 s |
| 9 | 16APSK 2/3 | 3240 | 2160 | 270 | 244 | 1060 | 0,50 s |
| 10 | 16APSK 3/4 | 16200 | 12150 | 1518 | 1492 | 4660 | 2,22 s |
| 11 | 16APSK 3/4 | 3240 | 2430 | 303 | 277 | 1060 | 0,50 s |

Die Nutzlast wird zu Bits und füllt die ersten Bits der k Datenbits. Bleiben am Ende
Bits übrig, weil k nicht durch 8 teilbar ist, sind sie 0.

Welche Blöcke Sie wählen, ist frei. StyXmtr sendet lange Blöcke in der gewählten
Stufe. Der Rest geht in kurzen Blöcken hinaus, eine Zeile weiter oben im Mode (nach
QPSK 3/4 also QPSK 1/2, bei BPSK 1/2 bleibt es dabei), sofern sie zusammen weniger
Symbole haben als ein langer Block.

**Reserveblöcke** sind freiwillig. Jeder ersetzt einen beliebigen Block, der verloren
ging. Stellen Sie sich eine Prüfsumme vor, aus der sich ein fehlendes Stück
zurückrechnen lässt: Mit zwei Reserveblöcken sind es zwei, egal welche. Ein Sender darf
sie weglassen, und ein einfacher Empfänger darf sie übergehen. Der Aufbau ist derselbe
wie oben, mit diesen Unterschieden: Das Format ist 0x11. Statt der Position steht die
Nummer r des Reserveblocks, ab 0. Die Länge ist S, und statt des Stücks folgen S Bytes,
die aus der ganzen Übertragung gerechnet sind (Cauchy-Code):

```
K = ceil(total / S),   piece i = bytes i*S .. i*S + S-1 of the transfer, then zeros
spare block r = 0, 1, ...:
    byte j = sum over i = 0 .. K-1 of  (piece i)[j] * inverse((255 - r) XOR i)
GF(256), polynomial 0x11D:  a + b = a XOR b,   2 * a = a << 1, XOR 0x11D if above 255
K + number of spare blocks <= 256
```

S ist frei, solange es in den Block passt. StyXmtr nimmt das größte Stück der Stufe aus
der Tabelle und hängt die Reserveblöcke als lange Blöcke derselben Stufe ans Ende. Bei
10 oder 20 % sind es entsprechend viele, bezogen auf K und gerundet. Ab K = 256 und bei
Nachsendungen sendet es keine.

### 17.4 Verwürfeln und Fehlerschutz

Zuerst werden die k Datenbits **verwürfelt**: Zu jedem Bit kommt per XOR das oberste
Bit der nächsten Zufallszahl, Startwert 5, für jeden Block von vorn. Auch die übrigen
Nullbits am Ende werden verwürfelt.

Dann kommt der **LDPC-Code**. Er hängt an die k Datenbits m = n − k Prüfbits an. Die
Datenbits sind in Gruppen zu je Z Bits geteilt. Zu jeder Gruppe steht in der Tabelle
in 17.5 eine Reihe von Zahlen t:

```
Z = n / 60,   m = n - k,   q = m / Z,   sum[0..m-1] = 0
for every group g = 0, 1, ...                         # k / Z groups of Z data bits
    for every number t of group g in the table
        for z = 0 .. Z-1
            sum[(t + z * q) mod m] ^= data[g * Z + z]
parity[0] = sum[0]
parity[i] = parity[i-1] ^ sum[i]                      # i = 1 .. m-1
codeword  = data[0..k-1], parity[0..m-1]
```

Für den Empfänger heißt das: Prüfung i umfasst alle Datenbits, die auf sum[i] wirken,
dazu parity[i] und, außer bei i = 0, parity[i−1]. Zusammen ergeben sie immer 0.

Zum Schluss werden die n Bits **umsortiert**, damit eine kurze Störung viele Stellen
des Codeworts nur ein wenig trifft:

```
place = [0, 1, ..., n-1],   seed 4
for i = n-1 down to 1:
    j = next() mod (i + 1)
    swap place[i], place[j]
sent[place[i]] = codeword[i]                          # i = 0 .. n-1
```

### 17.5 Die Tabellen der sechs Codes

Jede Gruppe ist eine Reihe von Zahlen. Die ersten Gruppen stehen je in einer eigenen
Zeile, danach folgen Gruppen zu drei Zahlen, getrennt durch „|“. In Klammern steht,
wie viele Gruppen welche Länge haben. Die Gruppen zählen von links nach rechts und von
oben nach unten.

```
n = 16200, k =  8100   (12 x 8, 18 x 3)
958 2372 3399 3438 3717 4186 5059 6291
1765 2306 3335 3784 5172 5591 6764 8090
203 1293 3077 3486 4093 5304 5865 6217
1118 1261 5679 6174 6299 6390 7162 7870
262 1144 1626 3198 5617 7633 7790 7990
1152 1154 3149 4531 4558 4916 5567 6405
1765 2243 2793 5277 5449 6455 6848 7726
1075 1081 2730 3133 6101 6111 6452 7908
2733 3429 3979 4040 4512 4656 6427 6536
1043 2877 2927 5895 6051 6524 6744 6862
1264 1678 2855 3062 3638 5470 7546 7710
1319 1742 2594 4405 5565 5771 7914 7990
186 851 1265 | 3198 5853 6510 | 206 796 7272 | 559 1058 1351 | 2878 4197 5584
293 1029 5609 | 2331 2647 4730 | 1633 4252 4937 | 1833 4872 7356 | 6104 6253 6985
1578 2241 5374 | 780 3729 7519 | 893 4647 5170 | 292 3007 5941 | 1901 3788 5522
1739 1755 2514 | 3688 4637 7775 | 4876 4916 5450
```

```
n = 16200, k = 10800   (4 x 13, 36 x 3)
281 378 796 1027 2929 2940 3699 4064 4103 4250 4431 4715 5292
134 2282 2447 2510 2645 3117 3193 3621 4308 4469 4806 4972 5138
440 871 1442 1715 1846 2323 2725 3417 3536 4379 4688 4774 4793
229 585 740 784 957 1081 1526 1691 1699 2203 3113 3850 4978
3456 4568 5247 | 1842 2074 3844 | 2000 2492 2735 | 125 3649 4748 | 296 2511 4917
3413 3703 4761 | 1838 2687 4355 | 319 2294 2624 | 1742 2506 2590 | 1231 2373 2932
555 863 3427 | 908 2574 5232 | 141 1497 2542 | 1686 1929 4324 | 2330 3396 4880
738 4885 5339 | 971 2206 3343 | 2618 4213 5042 | 37 368 3079 | 492 4756 4949
1075 1234 5365 | 861 1070 2940 | 2824 3607 5051 | 1950 3054 4304 | 1235 3242 4919
753 3989 4172 | 1797 2163 2741 | 245 1540 1826 | 1936 5028 5298 | 4267 4438 5255
201 434 2510 | 116 599 727 | 1769 1797 1833 | 632 666 4888 | 1340 1711 3182
3644 5303 5325
```

```
n = 16200, k = 12150   (5 x 12, 40 x 3)
85 504 544 810 1058 1557 1627 1832 2036 3043 3665 3959
20 1095 1257 1915 2494 2621 2706 3393 3399 3481 3553 3728
299 868 1000 1092 1877 2676 2753 3116 3348 3586 3589 3847
359 530 857 1068 1116 1195 1965 2047 2266 3169 3714 3883
52 582 1245 1596 2101 2168 2435 2522 2808 2816 3279 3824
1559 1868 3660 | 69 583 2267 | 146 2256 3740 | 760 3882 4039 | 258 2182 2626
2187 2564 2783 | 666 2497 2610 | 1337 2635 3256 | 864 1693 3679 | 708 2690 3161
1225 2451 3825 | 1107 1670 3286 | 364 2234 3307 | 843 1703 3943 | 2507 3714 4046
1075 1578 3474 | 1452 3606 3913 | 545 1696 3994 | 1298 1931 3412 | 239 1322 2805
873 1762 3182 | 656 2038 3387 | 1460 1666 2378 | 135 2204 2800 | 351 2059 3489
3379 3728 3768 | 1500 2556 3343 | 477 3639 3770 | 3482 3599 3730 | 2986 3041 3982
578 1422 3456 | 1451 3197 3693 | 1574 3745 3832 | 2638 3391 3770 | 2454 2640 3004
555 957 1029 | 1000 1169 3531 | 1211 3812 3983 | 1897 2599 3988 | 3151 3228 3875
```

```
n =  3240, k =  1620   (12 x 8, 18 x 3)
208 452 669 678 747 826 1009 1251
355 476 665 754 1032 1121 1364 1610
53 243 617 696 823 1074 1185 1237
34 232 301 640 1139 1508 1530 1608
216 234 628 914 917 969 1122 1289
346 443 553 1055 1106 1315 1372 1550
213 218 542 621 1219 1227 1291 1567
559 672 780 795 911 950 1286 1300
183 585 587 1192 1221 1313 1334 1363
242 359 516 871 1134 1150 1578 1615
37 161 237 245 646 720 909 1354
556 758 997 1018 1150 1291 1427 1462
418 1131 1525 | 86 1214 1265 | 139 170 353 | 48 694 1589 | 465 843 1584
732 902 1329 | 941 1388 1483 | 216 567 690 | 237 1089 1303 | 124 668 1034
262 1318 1398 | 965 1022 1547 | 196 991 1443 | 204 535 769 | 1050 1070 1117
596 702 1450 | 143 756 1109 | 261 1511 1605
```

```
n =  3240, k =  2160   (4 x 13, 36 x 3)
41 78 156 207 580 589 739 804 823 850 891 955 1052
34 442 487 510 525 633 637 721 868 889 966 992 1038
126 205 244 434 693 743 795 868 919 982 1000 1051 1056
88 94 269 273 301 337 366 591 652 850 855 963 1025
344 496 1077 | 162 198 1027 | 99 680 961 | 815 1014 1067 | 60 171 222
43 188 865 | 53 109 618 | 37 890 1052 | 164 746 779 | 236 293 527
662 996 1071 | 623 790 929 | 392 441 737 | 180 774 945 | 75 146 738
359 684 808 | 144 783 885 | 119 371 535 | 448 578 642 | 517 921 1069
12 974 1010 | 166 467 833 | 56 150 360 | 207 533 989 | 298 994 1045
171 403 762 | 0 836 912 | 395 981 1044 | 519 817 1066 | 166 668 725
259 420 950 | 493 883 1037 | 55 401 751 | 364 658 1028 | 669 734 827
252 376 742
```

```
n =  3240, k =  2430   (5 x 12, 40 x 3)
25 99 109 150 218 312 322 362 416 613 725 794
16 68 132 259 352 411 524 534 588 656 695 715
14 42 106 142 159 212 348 370 561 570 604 808
0 123 209 278 319 332 441 446 560 579 646 763
31 207 230 238 292 310 453 581 591 668 707 765
317 750 778 | 16 657 800 | 369 666 731 | 153 217 539 | 218 739 760
212 618 716 | 278 710 792 | 31 69 389 | 112 336 424 | 163 705 775
189 672 793 | 35 244 675 | 106 201 670 | 146 262 284 | 303 488 782
171 642 798 | 464 668 808 | 19 541 770 | 266 585 789 | 392 565 577
123 184 541 | 231 337 730 | 8 119 165 | 455 553 567 | 56 422 789
478 754 797 | 410 420 631 | 132 636 809 | 400 536 774 | 228 368 562
59 125 568 | 204 274 516 | 62 115 555 | 307 533 626 | 316 447 483
53 511 576 | 154 204 206 | 423 460 763 | 80 497 742 | 44 360 762
```

### 17.6 Die Symbole eines Blocks

| Symbole | Teil |
|---|---|
| 96 | Präambel: bekannte QPSK-Symbole, Startwert 4024 |
| 64 | Mode-Nummer, BPSK |
| dann abwechselnd 90 und 10 | 90 Datensymbole, 10 Piloten, bis alle n Bits gesendet sind |

Jeder Block endet mit 10 Piloten. Der nächste folgt sofort, ohne Pause.

**Zuordnung der Bits.** Je Symbol werden 1, 2, 3 oder 4 Bits aus `sent` genommen, das
erste ist das höchstwertige. Die Winkel in Grad, der Betrag ist 1, außer bei 16APSK:

```
BPSK     0: 0       1: 180
QPSK     00: 45     01: 135     10: 315     11: 225
8PSK     000: 22.5  001: 67.5   010: 157.5  011: 112.5
         100: 337.5 101: 292.5  110: 202.5  111: 247.5
16APSK   0000: 45   0001: 315   0010: 135   0011: 225     r = R
         0100: 15   0101: 345   0110: 165   0111: 195     r = R
         1000: 75   1001: 285   1010: 105   1011: 255     r = R
         1100: 45   1101: 315   1110: 135   1111: 225     r = R / 2.85
         R = 2.85 * sqrt(16 / (4 + 12 * 2.85^2)) = 1.13170
```

**Präambel und Piloten** sind QPSK-Symbole. Ihr Wert von 0 bis 3 sind die obersten
zwei Bits der nächsten Zufallszahl. Die Piloten haben den Startwert 3 und laufen durch
den ganzen Block weiter: die ersten 10 Werte für die erste Gruppe, die nächsten 10 für
die zweite. Jeder Block fängt wieder von vorn an.

**Die Mode-Nummer** m steht in der Tabelle in 17.3. Sie wird als eine von zwölf
Walsh-Folgen gesendet. Das sind Folgen aus 64 Vorzeichen, die sich paarweise genau in
der Hälfte der Stellen unterscheiden und deshalb auch bei schwachem Signal
auseinanderzuhalten sind:

```
for i = 0 .. 63:                                      # seed 2, m = mode number
    r      = next() >> 31
    w      = (number of ones in (m AND i)) mod 2
    out[i] = -1 if r != w else +1
```

### 17.7 Die Signalform

Die Symbole aller Blöcke bilden eine Reihe aus N Symbolen. Jedes wird mit einem
Root-Raised-Cosine-Impuls geformt, und das Ganze wird auf 1550 Hz geschoben:

```
T = 1 / 2100 s,   b = 0.2
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(u) otherwise  = (sin(pi u (1-b)) + 4 b u cos(pi u (1+b))) / (pi u (1 - (4 b u)^2))
h(u)            = 0  for u < -12 and for u >= 12      (u in symbols)

x(t) = sum over i = 0 .. N-1 of  symbol[i] * h(t/T - 12 - i)
a(t) = Re( x(t) * exp(j 2 pi * 1550 Hz * t) ) / max |x|       (t = 0 at sample 0)
```

Die Reihe dauert (N + 24) / 2100 Sekunden, abgerundet auf ganze Abtastwerte. Davor
sendet StyXmtr 0,4 s Stille, damit der Sender sicher an ist, danach 0,2 s. Die
Abtastrate ist frei wählbar, StyXmtr nimmt 16000 Hz. „max |x|“ ist die höchste Spitze
der Hüllkurve, gemessen an diesen Abtastwerten. StyXmtr steuert auf 0,891 davon aus
(−1 dBFS). Begrenzen Sie das Signal nicht, das kostet vor allem bei 16APSK Reserve.

### 17.8 Empfangen

Wie ein Empfänger arbeitet, ist frei. So macht es StyXmtr, und so lässt es sich gut
nachbauen:

1. Die NF um 1550 Hz nach 0 Hz mischen und mit demselben Root-Raised-Cosine-Impuls
   filtern. Vier Abtastwerte je Symbol reichen.
2. Präambel suchen: An jeder Stelle mit den 96 bekannten Symbolen vergleichen. Damit
   eine Frequenzablage nicht stört, summiert StyXmtr je 8 Symbole und probiert dann
   Ablagen bis ±64 Hz in Schritten von 8 Hz. Gewertet wird der Anteil der Energie, der
   zur Präambel passt. Damit auch eine größere Ablage nicht stört, sucht es in fünf
   Bändern nebeneinander, um 0, ±128 und ±256 Hz verschoben. Jedes braucht einen
   eigenen Filter, denn bei zu großer Ablage schneidet der Filter das Signal an.
3. Mode-Nummer lesen: alle zwölf Folgen probieren. Zusammen mit der Präambel ergeben
   sie auch die Ablage auf 1 Hz genau. Jetzt ist die Länge des Blocks bekannt.
4. Ist der Block vollständig da, aus Präambel, Mode-Nummer und Piloten den Takt, die
   genaue Frequenz und ihre Drift bestimmen. Der Takt zählt: Weichen die Soundkarten
   um 50 ppm voneinander ab, sind das am Ende des längsten Blocks schon 0,9 Symbole.
   StyXmtr gleicht bis zu 60 ppm aus.
5. Die Trägerphase laufend aus den bekannten Symbolen schätzen und herausdrehen.
6. Aus jedem Datensymbol für jedes Bit eine Wahrscheinlichkeit rechnen,
   zurücksortieren und den LDPC-Code iterativ dekodieren (Belief Propagation).
7. Geht das nicht auf, helfen die vorläufigen Bits: Mit ihnen lässt sich die Phase
   genauer schätzen und noch einmal dekodieren. StyXmtr macht das bis zu viermal.
8. Zurückverwürfeln, CRC-32 und Format prüfen, das Stück an seine Position schreiben.
9. Gibt es mindestens so viele Reserveblöcke mit gleichem S wie Stücke (je S Bytes), an
   denen etwas fehlt, lassen sich diese ausrechnen: aus jedem Reserveblock die bekannten
   Stücke herausrechnen, dann das lineare Gleichungssystem in GF(256) lösen. Es hat
   immer genau eine Lösung.

Sind alle Bytes einer Übertragung da, muss ihre CRC-32 die Kennung ergeben. Sonst
verwerfen. Mehrere Übertragungen können sich abwechseln, StyXmtr hält die letzten acht
fest. Trauen Sie keiner Zahl aus dem Block, bevor Sie sie geprüft haben: Die Länge des
Stücks muss in den Block passen, Position plus Länge in die Übertragung (beim
Reserveblock: K + r höchstens 255), und diese
darf nicht größer sein als 4 MiB samt Namen. Auch der Dateiname kann gefährlich sein,
etwa mit einem Pfad darin.

Die beiden Stationen dürfen für StyXmtr zusammen höchstens rund 320 Hz neben der
Frequenz liegen, und die Frequenz darf um bis zu 1,5 Hz je Sekunde wandern. Das nötige
S/N in 3 kHz Bandbreite steht in der nächsten Tabelle. Dabei kamen in der Simulation
1500 von 1500 Blöcken an, mit weißem Rauschen, bis zu ±30 Hz Ablage, ±0,5 Hz/s Drift
und ±20 ppm Taktfehler:

| BPSK 1/2 | QPSK 1/2 | QPSK 3/4 | 8PSK 2/3 | 16APSK 2/3 | 16APSK 3/4 |
|---|---|---|---|---|---|
| −2,8 dB | 0,3 dB | 3,4 dB | 6,0 dB | 8,3 dB | 10,0 dB |

**Fehlendes anfordern.** Eine Anforderung ist eine gewöhnliche Übertragung mit dem
Dateinamen `req.alt`. Das Rufzeichen im Block sagt, wer anfordert. Die Datei enthält:

| Bytes | Inhalt |
|---|---|
| 1 | Format, immer 0x01 |
| 4 | Kennung der Übertragung, um die es geht |
| 3 | deren Länge in Bytes |
| je 3 + 3 | Position und Länge jedes fehlenden Bereichs |

Es sind 1 bis 100 Bereiche, aufsteigend, mit Abstand dazwischen. Sind es mehr Lücken,
reicht der letzte Bereich bis zum Ende der letzten Lücke. StyXmtr sendet Anforderungen
mit QPSK 1/2, oder mit BPSK 1/2, wenn das Bild so kam. Für die Blöcke gilt die Regel
aus 17.3, kurze Anforderungen gehen also als kurzer Block in BPSK 1/2 hinaus. Wer die
Datei gesendet hat, schickt diese Bytes in neuen Blöcken mit derselben Kennung, in
beliebiger Stufe. StyXmtr nimmt eine Stufe robuster als vorher.

**Von selbst anfordern und nachsenden.** Beides ist freiwillig. In StyXmtr schaltet
der Funker es mit **REQ Auto** und **REQ Ack Auto** ein. Baut Ihr Programm so etwas
auch, halten Sie sich am besten an dieselben Zeiten, dann senden die Stationen nicht
durcheinander:

* **Anfordern:** Nach dem Ende der Sendung 4 s warten, dazu eine zufällige Zeit bis
  3 s. Beginnt in dieser Zeit eine Sendung, danach neu warten. Je Übertragung gehen
  höchstens zwei Anforderungen hinaus. Kam auf die erste nichts Neues, folgt die
  zweite frühestens 15 s nach deren Ende, dazu kommt dieselbe Wartezeit wie vor der
  ersten. Die 15 s zählen nach jedem Signal einer anderen Station neu.
  Fehlt etwas aus mehreren Übertragungen, fragt StyXmtr sie reihum ab, jede mit einer
  eigenen Anforderung und mit denselben Wartezeiten dazwischen.
* **Nachsenden:** Warten, bis 9 s lang kein Signal des ALT-Modems zu hören war. Das
  ist länger als die Wartezeit beim Anfordern. So können alle Stationen fragen, und
  eine Nachsendung mit allen gewünschten Bereichen reicht für alle. Je Übertragung
  sendet StyXmtr höchstens dreimal von selbst nach.
* **Nur wer gemeint ist:** StyXmtr hält seine letzten acht Übertragungen bereit.
  Kennt es die Kennung nicht oder liegt ein Bereich außerhalb der Datei, bleibt es
  still. Fehlt etwas an einer Anforderung selbst, fordert es niemand nach.
* **Gleiche Frequenz:** StyXmtr antwortet nur, wenn die eingestellte Frequenz
  höchstens 100 Hz neben der liegt, auf der die Übertragung lief.

Über einen Satelliten hören Sie sich selbst. StyXmtr übergeht deshalb alles, was
während der eigenen Sendung und bis 1 s danach ankommt. Nur im Selbsttest wertet es
die eigene Sendung aus wie eine fremde. Das ist auch für Ihr Programm ein guter Weg,
Anfordern und Nachsenden ohne zweite Station zu prüfen.

### 17.9 Prüfwerte

Mit diesen Werten können Sie einen eigenen Sender Schritt für Schritt prüfen:

```
QPSK values, seed 4024, 0..23  020113112230022133000120        (preamble)
QPSK values, seed 3,    0..19  00211031033222013203            (pilots)
mode symbols, m = 1            +-+-----+-++++++--+--+-++-++++-+
                               +++---++++-++---++++++-+++--+---
place[0..5], n = 3240          0 1631 764 2167 1393 2664
place[0..5], n = 16200         10953 41 4838 1821 857 9892
CRC-32("123456789")            CBF43926

CRC-32 of the codeword (packed into bytes), data all 0 except first and last bit = 1:
  n = 16200, k =  8100         70BB044E
  n = 16200, k = 10800         6963CAEF
  n = 16200, k = 12150         0CBD54E1
  n =  3240, k =  1620         0B7E1F5C
  n =  3240, k =  2160         9F57FE78
  n =  3240, k =  2430         017AB1F8

file "hallo.txt" with the 5 bytes "Hallo", DL1EGL, one block with mode number 1:
  transfer                     0968616C6C6F2E74787448616C6C6F
  id                           09B602CF
  payload, 202 bytes           1009B602CF00000F000000000F10C7051CC000000000
                               0968616C6C6F2E74787448616C6C6F, 161 x 00, ACAE8E90
  sent[0..47]                  000001111100110101110101000010001011011011000100
  symbols                      3760
  audio at 16000 Hz            28830 samples, sum of squares 3939.143
    samples 4000..4005         -0.527524 -0.435602 -0.187894 0.141498 0.439789 0.586853

spare blocks for the same transfer, S = 6 (K = 3), callsign and mode as above:
  inverse of 255, 254, 253     253 126 255
  r = 0                        24D0B8D42EE6
  r = 1                        23561660B5A7
  payload for r = 1            1109B602CF00000F000001000610C7051CC000000000
                               23561660B5A7, 170 x 00, EE6FC954
request for id 9A0B1C2D, 21000 bytes, missing 1404..4211 and 20500..20999:
                               019A0B1C2D00520800057C000AF80050140001F4
```

Die Abtastwerte gelten für die Reihe allein, ohne Stille davor und danach, mit max |x|
= 1 gerechnet (17.7). Damit prüfen Sie Impulsform, Zeitlage und Träger auf einmal.

### 17.10 Das Referenzprogramm

`tools/alt_modem_reference.py` ist ein kleiner Encoder und Decoder in Python, der nur
numpy braucht. Er ist allein nach diesem Kapitel geschrieben, ohne Teile von StyXmtr.
Wir haben ihn in beiden Richtungen gegen StyXmtr geprüft.

```
python alt_modem_reference.py encode foto.jp2 DL1EGL 1 alt.wav --rate 48000
python alt_modem_reference.py encode foto.jp2 DL1EGL 1 alt.wav --reserve 10
python alt_modem_reference.py decode aufnahme.wav --out ordner
python alt_modem_reference.py request aufnahme.wav DL2XYZ request.wav
python alt_modem_reference.py encode foto.jp2 DL1EGL 0 again.wav --parts 1404..4211,20500..20999
python alt_modem_reference.py pack foto.jpg foto.sxp --quality 50
python alt_modem_reference.py unpack foto.sxp foto.png
python alt_modem_reference.py selftest
```

`encode` schreibt eine Sendung als WAV-Datei: Datei, Rufzeichen, Stufe von 0 (BPSK
1/2) bis 5 (16APSK 3/4). In einen SSB-Sender in USB eingespeist, ist das eine Sendung
des ALT-Modems auf der eingestellten Frequenz. Ohne `--rate` sind es 48000 Abtastwerte
je Sekunde. `--reserve` hängt Reserveblöcke an, in Prozent der langen Blöcke.

`decode` liest die NF eines SSB-Empfängers in USB aus einer Mono-WAV-Datei. Es nennt
jeden Block mit Stufe, Rufzeichen und Position und speichert mit `--out` die
vollständigen Dateien. Es ist für Aufnahmen gedacht, nicht für laufenden Empfang. Vier
Aufnahmen über QO-100 haben wir mit beiden gelesen: Bei QPSK und 8PSK kamen dieselben
Dateien heraus, bei knappem 16APSK las StyXmtr in zwei davon einen Block mehr.

`request` sucht in einer Aufnahme die letzte unvollständige Übertragung und schreibt
die Anforderung dazu, mit dem Rufzeichen der Station, die anfordert. `encode` mit
`--parts` ist die Antwort darauf: Es sendet nur diese Bytes der Übertragung noch
einmal. Die Positionen stehen in der Ausgabe von `decode`. Datei und Dateiname
müssen dieselben sein wie beim ersten Mal, sonst ändert sich die Kennung.
Automatisch antwortet das Programm nicht.

`selftest` prüft die Werte aus 17.9 und liest eine verrauschte Sendung in jeder
Stufe sowie eine, der zwei Blöcke fehlen.

`pack` und `unpack` wandeln Bilder in das Format aus 17.11 und zurück. `unpack` nimmt
auch eine Datei, die mittendrin endet, und zeigt, was bis dahin zu sehen ist. Nur diese
beiden brauchen zusätzlich Pillow ab Version 11.3, weil darin ein AV1-Codec steckt.

### 17.11 Das Bildformat

Für das ALT-Modem ist ein Bild eine Datei wie jede andere. Sie können also auch JPEG
oder PNG senden. StyXmtr nimmt für eigene Bilder ein Format, das schon während der
Übertragung etwas zeigt: eine kleine **Vorschau** des ganzen Bildes, danach das
scharfe Bild in waagerechten **Streifen**. Jeder Teil lässt sich für sich lesen. Eine
Lücke kostet deshalb nur den Streifen, in dem sie liegt.

Der Dateiname endet auf `.sxp`. Erkannt wird das Format aber an den ersten vier Bytes:

| Bytes | Inhalt |
|---|---|
| 4 | Kennzeichen „SXP1“ (53 58 50 31) |
| 2 | Breite B in Pixeln |
| 2 | Höhe H in Pixeln |
| 2 | Höhe S eines Streifens, gerade und mindestens 16 |
| 3 | Länge der Vorschau in Bytes |
| je 3 | Länge jedes Streifens in Bytes, von oben nach unten |
| … | die Vorschau |
| … | die Streifen, von oben nach unten |

Es gibt H / S Streifen, aufgerundet. Alle sind B Pixel breit und S Pixel hoch, der
letzte so hoch wie der Rest. Die Vorschau hat ein Viertel der Breite und der Höhe,
ebenfalls aufgerundet. Ein Bild darf höchstens 8192 Pixel je Seite und 16 Millionen
Pixel insgesamt haben.

Vorschau und Streifen sind jeweils ein einzelnes Standbild in **AV1**, wie es auch in
AVIF-Dateien steckt:

* 8 Bit je Farbe, Farbauflösung 4:2:0. Jeder Farbwert liegt in der Mitte seiner vier
  Pixel.
* Farben nach sRGB, umgerechnet mit der Matrix aus BT.601, voller Wertebereich
  0 bis 255. Das gilt immer, egal was im AV1-Kopf steht.
* Jede OBU, also jeder Abschnitt im AV1-Datenstrom, nennt ihre Länge. Den Temporal
  Delimiter am Anfang (12 00) lässt StyXmtr weg, denn er sagt hier nichts.

Wie stark Sie packen, ist frei. Der Empfänger braucht keinen der folgenden Werte.
Sie helfen nur, wenn Ihre Bilder etwa so groß werden sollen wie die von StyXmtr:

* Streifen mit 64 Pixeln Höhe. Mit 128 Pixeln spart man rund 4 % der Daten, das Bild
  wird dafür in gröberen Schritten scharf. Mit 32 Pixeln sind es 16 bis 19 % mehr.
* Encoder libaom mit `tune=iq`, `cpu-used` 6 und festem Quantizer von 0 bis 63: 60
  für *Low*, 52 für *Normal*, 44 für *High* und 46 für die Vorschau.
* Höchstens 0,3, 0,6 oder 1 Bit je Pixel für die ganze Datei. Ist sie größer, erhöht
  StyXmtr den Quantizer der Streifen in Schritten von 3, bis es passt oder 63
  erreicht ist.

So zeigt ein Empfänger das Bild: Sobald der Kopf und die Längen da sind, kennt er die
Lage aller Teile. Ist die Vorschau vollständig, vergrößert er sie auf das ganze Bild.
Jeder vollständige Streifen kommt an seine Stelle darüber. Prüfen Sie auch hier jede
Zahl, bevor Sie Speicher anfordern, und verwerfen Sie Teile, deren Größe nicht zum
Kopf passt.

Zum Prüfen ein Bild mit 32 × 32 Pixeln in zwei Streifen, 140 Bytes lang:

```
5358503100200020001000002D0000260000260A081808BF6880868342322117878786218492
493E454000903EB0D3FD8AFADE26CCE04E70A5B3EB6594A61A120A091810FFED1010D0684032
1917878786218492493E400000AEBC3B178082A6FBBDED131ED00A091810FFED1010D0684032
1917878786218492493E400000AEBC3B177CB5818CC9051594D0
```

Die Vorschau beginnt bei Byte 19, die Streifen bei 64 und 102. Die obere Hälfte hat die
Farbe RGB 200, 40, 40, die untere 30, 60, 190. Um 1 darf Ihr Ergebnis abweichen, je
nach Rundung.
