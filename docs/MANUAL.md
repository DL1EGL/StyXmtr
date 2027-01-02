# StyXmtr – Manual

*Version 0.8.4b31 (beta), 2 January 2027*

---

## 1. What it is

**StyXmtr** turns an ADALM-Pluto or Pluto Plus into a transceiver. It
receives and transmits via the QO-100 satellite and directly on 2 m, 70 cm,
23 cm and 13 cm. As far as your Pluto covers the frequency range, you can
also receive anywhere from 70 MHz to 6 GHz.

The program runs on Windows, on Macs with Apple silicon and on the Raspberry
Pi. The Pluto can sit on the same computer or on a Pi at the dish, which
StyXmtr reaches over the network. LogRunner, the logbook by the same author,
can join StyXmtr and share the device.

### What StyXmtr can do

* **Receive** in USB, LSB, CW, CW-R, AM, N-FM, the data modes USB-D, LSB-D, CW-D and
  CW-R-D, plus RADE V1 and V2 (FreeDV digital voice) and
  FM broadcast (WFM, receive only).
* **Large waterfall** with band plan, DX spots and memory markers, plus a
  detail view around the VFO and of the audio.
* **Beacon correction on QO-100**: The LNB drifts with temperature. StyXmtr
  measures the beacon continuously and removes the offset, on receive only.
  StyXmtr does not synchronise the transmit signal.
* **Transmit** with compressor, clipper, transmit bandwidth, roger beep, VOX
  with anti-VOX, microphone equalizer, tuning aid and a voice keyer with eight
  memories.
* **Simplex on the direct bands**: While you transmit there, the receiver is
  muted and the waterfall stops.
* **VFO A and B**, split, RIT and XIT, memory keys, Auto-VFO and Auto-RIT.
* **Meters** for signal, signal-to-noise ratio, output power and
  temperatures, plus an S-meter history of up to one hour.
* **Transcription** (experimental): StyXmtr writes down what is said on QO-100
  and translates it into German or English if you like. Your own computer does
  the work.
* **CW Decoder** (experimental): StyXmtr writes received CW down as text,
  without the internet and without a second program.
* **HamDRM** (experimental): send and receive pictures and small files digitally, as EasyPal and QSSTV do.
  Missing parts can be requested again.
* **ALT-Modem** (experimental): exchange pictures and small files between two StyXmtr, faster than with HamDRM or with less signal.
* **Multimedia beacon** from AMSAT-DL: DX spots, bulletins and files.
* **Output for WSJT-X and FreeDV** in the protocol of Hamlib's `rigctld`, with
  its own audio path for the data modes.
* **TCI server**: control and audio for WSJT-X in one connection, without a
  virtual cable. Plus I/Q data for skimmers and panorama programs.
* **Sharing with LogRunner**: Both programs work on the same Pluto at once.
* **Control surfaces**: Logitech MX Creative Console and any MIDI controller,
  with learning and ready-made templates. The console also works without Logi
  Options+, on the Raspberry Pi as well as on Windows and macOS.
* User interface in six languages, light and dark design.


## 2. Installation

### 2.1 Windows

Run `StyXmtr-<version>-win64-setup.exe`. Without further choices it installs
for your account only and needs no administrator rights. If you share the
computer with other accounts, choose "for all users" in the first dialog.

StyXmtr brings the Pluto library, libiio, along. For a Pluto on the network
you need nothing else. If the Pluto is on USB and Windows does not recognise
it, install the USB driver from Analog Devices (PlutoSDR-M2k-USB-Drivers).

The installer first asks for its language. On the first installation,
StyXmtr also uses this language for its user interface. You can change it at
any time under *Settings > Appearance*.

You install an update the same way, and the installer replaces the old
version. The language you set in StyXmtr stays as it is, as long as
you pick the same language in the installer as last time. Pick a different
one there, and StyXmtr switches to it. Uninstalling keeps your settings and recordings, because they do not
live in the program folder.

### 2.2 Mac

You need macOS 13.3 or later on a Mac with Apple silicon (M1 or newer).
libiio comes inside the app, so there is nothing else to install.

1. Unpack `StyXmtr-<version>-macos-arm64.zip` and drag `StyXmtr.app` into
   your *Applications* folder.
2. Apple has not notarised StyXmtr. The first time, right-click the app,
   choose *Open* and confirm. After that it starts normally.
3. macOS asks for the microphone and for the local network. StyXmtr needs
   both: the microphone to transmit, the local network to reach the Pluto and
   the Pi at the dish. If you declined by mistake, turn it back on under
   *System Settings > Privacy & Security*. If the local network still does not
   work, switch StyXmtr off and on again there and restart it.

For transmitting, connect the Mac to the network by cable if you can. Over
Wi-Fi the data stream to the Pluto easily gets gaps, and you can hear them in
the transmit signal.

### 2.3 Raspberry Pi and Linux PC

You need Raspberry Pi OS in 64 bit. Unpack the archive and run the
installation script:

```
tar xzf StyXmtr-<version>-linux-arm64.tar.gz
bash StyXmtr/install.sh
```

The script fetches the packages it needs (Qt 6 and libiio0), puts the program
into `~/Programme/StyxMTR` and adds it to the start menu under *Hamradio*. It
moves an existing version aside and does not delete it. For the Logitech MX
Creative Console it adds a udev rule so that StyXmtr may read the keypad and
the dialpad without administrator rights. It asks for the sudo password once
for this (section 9.5).

On a Linux PC (x86_64) it works the same way. Which archive fits depends on
the Qt of your system. Debian 13, LMDE 7, Ubuntu 26.04 and Linux Mint 23, which
is built on it, come with Qt 6.8 or newer; there you take
`StyXmtr-<version>-linux-x64.tar.gz`. Linux Mint 22 and Ubuntu 24.04 only have
Qt 6.4. For them there is `StyXmtr-<version>-linux-x64-qt.tar.gz`. It brings
its own Qt and is therefore about 140 MB. The script then only fetches the
system libraries Qt needs. If you pick the wrong archive, the script tells you
which one fits. The search for a new version also sticks to the kind you
installed.

From version 0.8.1b10 on, StyXmtr draws its window on the Pi without the
graphics chip, with the processor alone. That sounds the wrong way round, but
it's measured: StyXmtr paints the waterfall and the spectrum with the processor
anyway, and with the graphics chip it would have to upload every finished
picture once more. Without the graphics chip StyXmtr needs about half a CPU core
at 0.768 MS/s instead of just under six tenths, at the same number of pictures
per second. If you still want the graphics chip, start StyXmtr with
`QSG_RHI_BACKEND=opengl ~/Programme/StyxMTR/styxmtr`. On Windows, macOS and Linux PCs nothing
changes.

If the Pi runs without a screen next to the Pluto at the dish, the service is
enough:

```
bash StyXmtr/install.sh --service-only
```

Then `styxmtr-service` starts every time the Pi boots and waits on port 52100
for StyXmtr or LogRunner on the PC. The script shows the key for the
connection at the end. You also find it in
`~/StyXmtr/PlutoService/schluessel.txt`.

The service creates the key itself on its first start, a random string of 32
characters. So there is nothing to enter on the Pi. You only need it on the
PC: in StyXmtr under *Settings > Radio > Pluto via StyXmtr-Bridge*
(section 3.1), in LogRunner in its connection settings. Both remember it, so
you enter it only once. If you no longer have it at hand, one command on the
Pi shows it, also from a PC over SSH:

```
cat ~/StyXmtr/PlutoService/schluessel.txt
```

The key stays the same until you delete the file. Then the service creates a
new one at its next start, and every PC has to enter it again. That is how you
lock out a PC that should no longer have access.

If LogRunner's service already runs on the Pi, the script does not put a
second one next to it, because both use the same port. It asks whether to
switch LogRunner's service off. By the way, StyXmtr on the PC connects to
LogRunner's service just as well.

#### StyXmtr-Bridge: the Raspberry Pi 5 as a bridge to the station computer

If the ADALM-Pluto or one of its relatives is mounted near the dish, it is
usually connected to the station computer by an Ethernet cable. With the
StyXmtr-Bridge, StyXmtr also lets you make this link over WLAN. The Raspberry
Pi 5 then does all the signal processing and sends only the waterfall,
spectrum and audio to the station computer. At 0.768 MS/s this cuts the amount
of data to about a twelfth. StyXmtr on the station computer is then only there
for display, operation and audio in and out.

To use this on the PC, choose *Pluto via StyXmtr-Bridge* (section 3.1).
As the Pluto and the Raspberry Pi 5 are connected directly by a network cable
and no router hands out addresses, both need a fixed IP address. If your WLAN
uses the same address range as the Pluto, for example both in 192.168.1.x, the
Pi's RJ45 port must be set up so that it talks to the Pluto only. With the
NetworkManager of Raspberry Pi OS it looks like this, for a Pluto at
192.168.1.100 and the Pi at 192.168.1.10:

```
sudo nmcli con add type ethernet ifname eth0 con-name pluto-koffer \
  ipv4.method manual ipv4.addresses 192.168.1.10/32 \
  ipv4.routes "192.168.1.100/32" ipv4.never-default yes ipv6.method disabled
sudo nmcli con modify "Wired connection 1" connection.autoconnect no
sudo nmcli con modify <your WLAN> 802-11-wireless.powersave 2
```

The second line switches off the previous cable profile, which waits for a
router. On a German Raspberry Pi OS it is called “Kabelgebundene Verbindung
1”. The third line switches off WLAN power saving, so the steady data stream
to the PC does not stall.

This is how much goes over the links. We measured it on 19 December 2026 with
a Pi 5, a Pluto at 0.768 MS/s and a WLAN in the 5 GHz band with a link rate
of 540 Mbit/s, for 30 to 60 seconds each:

| | Receive | Transmit |
|---|---|---|
| Cable Pluto → Pi | 25.6 Mbit/s | 25.7 Mbit/s |
| Cable Pi → Pluto | 25.3 Mbit/s | 25.3 Mbit/s |
| WLAN Pi → PC | 2.1 Mbit/s | 1.9 Mbit/s |
| WLAN PC → Pi | 0.13 Mbit/s | 0.4 Mbit/s |
| Pi, all four CPU cores together | 16 % | 15 to 21 % |
| StyXmtr on the Windows PC, through the Pi with the StyXmtr-Bridge | 16 % of one CPU core | 17 % of one CPU core |
| StyXmtr on the Windows PC, Pluto directly at the PC | about 38 % of one CPU core | not measured |

On the cable nothing changes when you transmit. StyXmtr always keeps the
transmit stream to the Pluto open, in receive it is just silent. About a
twelfth of the raw data goes over WLAN, because the Pi only sends the finished
result. When you transmit, your microphone comes along in the other
direction. Even then the Pi is at most one fifth busy, and the WLAN uses less
than one percent of its link rate. If the WLAN gets weaker, for example
because the Pi sits in a closed housing at the dish or far from the router,
there is plenty of headroom.

The bridge takes a clear load off the PC. In a direct comparison, with the
same layout and the beacon locked on a PC with an Intel Core i5-13600K,
StyXmtr needed 13 % of one CPU core through the Pi and about 38 % with the
Pluto directly at the PC. So only about a third is left on the PC, because the
Pi then handles the beacon, QTOC and the multimedia beacon. On a fast PC this
hardly matters, on a laptop or mini PC it may well.

For the roughly 2 Mbit/s, the Pi 5's built-in WLAN is enough. You only need a
USB WLAN stick if the range falls short, for example because the Pi sits
outdoors at the dish. In that case pick a stick whose driver is already in the
Linux kernel. We used a TP-Link Archer T3U Plus (chip RTL8812BU, driver
`rtw88_8822bu`). Raspberry Pi OS recognises it without extra software. Newer
Realtek sticks with Wi-Fi 6 or 7, on the other hand, often don't run reliably
on Linux yet, because their USB driver is still very young.

Keep the WLAN in the 5 GHz band if you can. The QO-100 uplink sits at
2400 MHz, right below WLAN channel 1. If the Pluto transmits through a power
amplifier next to the Pi, it can swamp the stick's 2.4 GHz receiver, and the
link drops exactly while you transmit. We saw one more thing: the TP-Link
stick worked perfectly on 5 GHz, but on 2.4 GHz it lost the connection after a
few seconds because its reception there was much weaker. A stick with the
same chip from another maker held on 2.4 GHz in the same spot. So try your
stick on the band you actually want to use before the Pi goes up to the dish.

To switch off the built-in WLAN, add this line at the end of
`/boot/firmware/config.txt`:

```
dtoverlay=disable-wifi
```

After the reboot the stick is called `wlan0`. A WLAN profile you set up for
the stick as `wlan1` beforehand has to be switched over to that name. Check
first that you can reach the Pi through the stick. Otherwise the only way back
in is a screen and keyboard, or the SD card.

### 2.4 New version

At startup StyXmtr checks GitHub for a newer version. If there is one, the
status bar shows it in green at the bottom right, for example *New version
0.7.1b1*. Click it to open *Settings > About*.

![Settings, About page. Next to the logo StyXmtr looks for a new version.](images/en/settings_about.png)

There, **Download** fetches the right file for your computer into your
Downloads folder. A bar shows the progress, and **Cancel** stops it. GitHub
lists a checksum for every file, and StyXmtr uses it to check the download. If
the file arrives damaged, StyXmtr discards it and you simply download it again.

On Windows, **Install** starts the installer and StyXmtr closes. The installer
replaces the old version as in section 2.1, and your settings are kept.

On Linux, that is on the Pi and on a PC, **Install** unpacks the archive and
StyXmtr closes. Then `install.sh` installs the new version without asking
anything and starts it. That takes a few seconds. A service you set up keeps
running as before. If the new version needs a system package that is still
missing, a terminal opens with the usual `install.sh`, and you type the sudo
password there. The previous version stays as `~/Programme/StyxMTR.alt-…`;
`install.sh` deletes older ones. What happened during the update is in
`~/.cache/styxmtr-update.log`.

On the Mac, **Show in folder** shows you the file. You then install it as in
section 2.2.

**Check now** asks GitHub right away. **View on GitHub** opens the page of the
new version, which lists what has changed. If you don't want StyXmtr to go
online at startup, untick *Check for a new version at startup*. Without
internet StyXmtr stays quiet. Only *About* then says that GitHub could not be
reached.


## 3. First start

On its first start, StyXmtr runs against a **simulated transponder**. You see
the QO-100 beacons and a tone, and none of it comes from a real device. That
way you can try everything in peace.

### 3.1 Connecting the Pluto

You set up your devices as **radios** under *Settings > Radio*. A click
on the connection field in the status bar takes you straight there. Only one
radio is in use at a time, the one selected in the list at the top.

The **simulated transponder** is always there. It needs no device, is meant for
trying things out, and can be neither changed nor deleted. If you have used
StyXmtr before, you will find your Pluto with all its values as a ready-made
radio, and a StyXmtr-Bridge you had set up as well.

* **New** creates a radio. It starts with −20 dBm maximum power and without
  calibration.
* **Copy** takes everything from the selected radio except calibration and
  clock correction, because those hold for one particular device only.
* **Delete** removes the selected radio at once, without asking.

Each radio has:

* **Name**: whatever you like. If the field stays empty, StyXmtr uses model and
  address.
* **Model**: ADALM-Pluto, Pluto Plus, LibreSDR, RTL-SDR or Airspy HF+ Discovery
  (see below).
* **Kind**: transmitter or receiver. With a receiver StyXmtr never transmits,
  even if the device could. Everything that only serves transmitting then
  disappears: the Transmit group, the TX meters, Split and XIT, the sections
  Audio, Transmit and Voice keyer, the microphone slider, the transmit columns in
  HamDRM and the ALT modem and, in the settings, for example maximum power, foot
  switch and CW key. Keys on a MIDI controller or the console that would transmit
  do nothing. Your assignments and columns stay stored and return with the next
  transmitter.
* **Range**: what the device is to receive, between 70 and 6000 MHz. It holds
  at the device, that is behind the converter: with a common LNB, QO-100
  arrives at about 740 MHz. It does not unlock any additional transmit ranges.
  The band selection only shows the bands inside it. You can transmit on 2 m,
  70 cm, 23 cm, 13 cm and QO-100. The other amateur bands from 2200 m to 6 cm
  are for receiving only. Between the bands it reads *Band ---*.
* **Connection** and **Address**: On *USB* the Pluto appears as a network
  device, usually at `ip:192.168.2.1`. On a network cable (*Ethernet*) it has
  the address your router gives it. You can leave out the “ip:” in front.
  *StyXmtr-Bridge* is the Pi at the dish, with its address (`plutopi.local` or
  something like `192.168.1.50:52100`) and the key from
  `~/StyXmtr/PlutoService/schluessel.txt` on the Pi. *Device* then says where
  the Bridge finds the Pluto.
* **Mode**: *Duplex* or *Simplex*. In duplex you hear yourself via the satellite
  while transmitting on QO-100. In simplex, reception is silent while you
  transmit, and the waterfall and S-meter stand still, the memory receivers too.
  That helps when your station cannot receive while transmitting. The device
  itself keeps running in both directions, so simplex does not replace an antenna
  changeover. StyXmtr keeps following the beacon. The self-test in HamDRM and
  ALT-Modem and the TX calibration need duplex.
* **PTT output**: what keys the amplifier, see below.

StyXmtr also remembers for each radio: VFO frequency, mode, a filter width set
by hand, clock correction, sample rate, maximum power, power and Tune power, TX
buffer, 2R2T mode and antennas, calibration, RF gain, HW AGC, converters, offsets,
beacon correction, level without beacon and the USB relays. Everything else
holds for all radios.

When you change the radio, StyXmtr closes the connection and waits for
*Connect*. The VFO then returns to the frequency you last used with that radio,
in the same mode. The first time, a new radio takes over the frequency and mode
of the one before. If it cannot receive that frequency, the VFO starts at the
beginning of its range. While transmitting, the change is locked. Kind, range
and connection can be changed while disconnected.

*Connect* opens the device. Once connected, the button reads *Disconnect* and
closes the connection again. Both are quicker with **Connect** on the left
of the status bar, which reads **Disconnect** while connected. StyXmtr
remembers the radio last used and starts with it again next time.

#### The PTT output of the radio

With *Firmware*, the Pluto switches its PTT output by itself as soon as StyXmtr
transmits. The PlutoDVB2 firmware does this, for example. The Pluto Plus also
offers *MIO0 (Pluto Plus)*: StyXmtr then switches the optocoupler in the device
directly. That only works over the network, with an encrypted connection (SSH) and
a key instead of a password. You set it up once:

1. Create a key without a password: `ssh-keygen -t ecdsa -f pluto_ecdsa`. Both
   files belong in the folder `.ssh` in your user folder. It has to be ECDSA, the
   Pluto does not know Ed25519.
2. Log in with `ssh root@` and the address of the Pluto and enter the content of
   `pluto_ecdsa.pub` there: `mkdir -p /root/.ssh`, then
   `echo 'content of the file' >> /root/.ssh/authorized_keys`.
3. Run `device_persistent_keys` on the Pluto. Otherwise the key is gone after the
   next restart of the Pluto.

With the StyXmtr-Bridge the key belongs on the Pi, because the Pi does the
switching.

*Check PTT* keys the output for half a second, without RF. A connected amplifier
switches to transmit meanwhile. The check only works while disconnected and not via
the Bridge. If StyXmtr cannot reach the output, it does not transmit and tells you
why.

USB relays switch in addition to this setting. You find them under **IO control**.

#### An RTL-SDR stick as a receiver

A stick with an RTL2832 can be a radio as well. Create a radio with **New** and
choose the model **RTL-SDR**. The stick can only receive, so the kind is fixed.
As the address, `rtl:0` means the first stick and `rtl:1` the second. If you
have several, use the serial number instead, for example `rtl:00000001`. That
finds the same stick in another socket too.

StyXmtr talks to the stick through the library librtlsdr. It is not included:

* **Windows**: put `rtlsdr.dll` (64 bit) and `libusb-1.0.dll` into the folder
  `StyXmtr\RTL` in your user folder. The stick also needs the WinUSB driver,
  which the program Zadig sets up.
* **Raspberry Pi and Linux**: the package `librtlsdr2`, on older systems
  `librtlsdr0`.
* **Mac**: `brew install librtlsdr`.

The stick can also be plugged into the computer of the StyXmtr-Bridge, for
example the Raspberry Pi. Then choose *StyXmtr-Bridge* as the **Connection**.
Address and key are those of the Bridge, and *Device* holds the stick, for
example `rtl:0`. In this case the library librtlsdr belongs on the computer of
the Bridge. If a Pluto is connected there as well, create a radio of its own for
it and switch with the selection.

This is different from the Pluto:

* The range goes from 24 to 1766 MHz. That is what the tuners R820T and R828D
  reach, other sticks manage less. QO-100 works with a common LNB.
* The sample rates are 0.768, 1.344 and 2.304 MS/s. In a test, more did not
  arrive completely.
* StyXmtr writes the clock correction at every connection, because the stick
  forgets it. Simple sticks are often off by some tens of ppm.
* The RF gain moves in the steps of the tuner.
* On Windows the stick stays in use after *Disconnect* until you quit StyXmtr.
  Only then can another program use it.
* Without a beacon the S-meter is only a rough guide. Its reference comes from
  the Pluto. Set it with a known signal under **Level without beacon**.

If you choose the model RTL-SDR for an existing Pluto, StyXmtr keeps its address
and values and brings them back as soon as you change the model back. The kind
then stays on receiver until you change it.

**Caution:** unplug the stick's antenna when you transmit with another device
nearby. Too much power destroys its input.

#### An Airspy HF+ Discovery as a receiver

For shortwave and below, an Airspy HF+ Discovery is a good choice. Add a radio
with **New** and choose the model **Airspy HF+ Discovery**. It too can only
receive and always hangs on USB. The address `airspyhf:0` means the first one.
If you have several, use the serial number.

StyXmtr talks to it through the library libairspyhf, which is not included:

* **Windows**: put `airspyhf.dll` (64 bit) and the DLLs that come with it
  (`libusb-1.0.dll` and `pthreadVC2.dll`) into the folder `StyXmtr\AIRSPY` in
  your user folder.
* **Raspberry Pi and Linux**: the package `libairspyhf1`.
* **Mac**: `brew install airspyhf`.

What differs from the Pluto:

* It receives from 0.5 kHz to 31 MHz and from 60 to 260 MHz. Nothing works in
  between or above, not even QO-100 with a common LNB.
  Turn the VFO into the gap and it jumps to the other side. StyXmtr refuses a
  frequency typed in there.
* The sample rate is always 0.768 MS/s.
* It is calibrated at the factory. Your clock correction is added to the factory
  value, StyXmtr changes nothing in the device permanently.
* The RF gain moves in steps of 6 dB, the top one switches the preamplifier on.
* Up to 30 MHz, S9 is −73 dBm. The reference comes from the Pluto and is only a
  rough guide here. Set it with a known signal under **Level without beacon**.

Unplug its antenna too when you transmit nearby.

### 3.2 The configuration

If LogRunner already has a Pluto configuration
(`~/LogRunner/plutotrx/AdalmPluto.json`), StyXmtr reads its values: LNB,
sample rate, gain, transmit power and so on. StyXmtr never writes to this
file. You name a file of your own with `--config <file.json>`.

StyXmtr stores your own settings in a file in your user folder:
`~/StyXmtr/StyXmtr.ini`, on Windows `C:\Users\<name>\StyXmtr\StyXmtr.ini`.
It holds frequency, mode, equalizer presets, the last connection and
everything else you set in StyXmtr. You can back the file up, copy it to
another computer or delete it to start afresh, while StyXmtr is closed. At every start StyXmtr puts a backup `StyXmtr.ini.bak` next to it. If settings get lost, close StyXmtr and rename the backup to `StyXmtr.ini`. If the file has fewer than half as many entries as the backup at the start, the old backup stays. StyXmtr does not use the registry. *Settings > About*
shows where everything lives.

### 3.3 Enabling transmit

Transmitting is enabled out of the box. If you want to block it, for a demo
for instance, start StyXmtr with `--no-tx`:

```
styxmtr --no-tx
```

You set how much power StyXmtr transmits at most with *Maximum power* under
*Settings > Radio* (chapter 10). If the Pluto is connected, StyXmtr
reconnects briefly after a change, never in the middle of a transmission. On
QO-100 the rule is: your signal should arrive weaker than the beacon. Start low
and work your way up.


## 4. The main window at a glance

On the left is the large waterfall with the frequency display below it. Below
that, the sections you need right now open up, such as *Detail* or *Audio*.
On the right is the side bar with meters, band and mode, VFO, volume and the
PTT. The status bar sits at the very bottom.

![The main window on QO-100 in the light design. The beacon is locked, the scale shows S units.](images/en/main_qo100.png)

### 4.1 The side bar

![The side panel with instruments, band, VFO, volume and PTT.](images/en/sidebar.png)

The **<** button at the top right above the band scope folds the side bar away. The waterfall then takes the full width of the window, and the button shows **>**. A click on it brings the side bar back. StyXmtr remembers whether it is open. Without the side bar the PTT button is gone too; you can still transmit with the ^ key and the other PTT paths. While the side bar is folded away, StyXmtr shows the instruments in the top right corner of the spectrum: the RX group while receiving, the TX group while transmitting, without the Status group. The bars follow the level meter style you have chosen (section 4.2).

The **Meters** are at the top (section 4.2). Below them are four lists for
band, mode, filter and NR. They have no heading; each value says what it
belongs to: *Band 13cm/3cm*, *Mode USB*, *Filter FIL 2*, *NR Off*. If your
Pluto has two inputs and outputs (firmware `2r2t`), *ANT RX1/RX2* sits above
Band and *ANT TX1/TX2* above Mode (sections 5.5 and 7.2). Both only appear with **2R2T mode** switched on under *Settings > Radio*. Below
them are **Auto notch** and **HW AGC**, then **Squelch** (section 5.7). Then comes a field for the
frequency with its unit next to it (Hz, kHz or MHz): type the frequency and
press Enter. You may group the thousands with spaces, as in the large display,
for example `10 489 750` in kHz, or with dots. A unit typed at the end (`145.5 MHz`,
`145500k`) takes precedence over the list. You don't need dots or commas: if the chosen unit gives no frequency
StyXmtr can receive, the field takes the unit that does. `144` becomes 144 MHz,
`144300` becomes 144.300 MHz, `10489750` becomes 10489.750 MHz. After that come the VFO buttons with RIT, XIT, Auto-VFO and
Auto-RIT (chapter 6), then the keys **AF-Set 1** and **AF-Set 2** (the AF sets), below them **Volume**, labelled *AF*, and **MIC**, and at the bottom AF Mute and Mic Mute.

An AF set is a pair of speaker and microphone, for example the headset, or the
desk microphone with the PC speakers. Which devices belong to which set, you
choose under *Settings > Audio* (chapter 10). A click on the key switches at
once, and the key of the active set is highlighted. Hover over it to see its
devices. The volume and everything in the Audio section change with the set
(section 7.3). **MIC** is the microphone gain from the Audio section, here once
more within easy reach.

Which modes the **Mode** list offers is up to you: set it under
*Settings > Appearance* (chapter 10).

Four buttons switch things quickly. **AF Mute** turns the receive audio off. In
USB-D, LSB-D, CW-D and CW-R-D the button is locked, because there the program
always gets the receiver.
**Mic Mute** silences the microphone: StyXmtr then transmits silence, and the
VOX does not key. **VOX** and **Roger beep** turn these two functions on and
off. With VOX there is no roger beep. **Roger beep** switches on the kind you
last chose in the Audio section: the Quindar tone or the CW ID. The button
carries the name of that kind: **Roger beep** for the Quindar tone, **CW ID**
for the CW ID.

Above them, under the heading Transmit, **PWR** sets the transmit power, on the
same scale as TX tune power (section 7.1). Next to it you see right away how
many dBm that gives. What 100 % means is set by the maximum power under
*Settings > Radio* (chapter 10). Move PWR all the way to the right and it
shows the maximum power in dBm. If you change the maximum power during a
transmission, StyXmtr reconnects as soon as the transmission is over.

The large **PTT** button switches between receive and transmit and turns red
while you transmit. Below it sit the buttons for the sections, in two groups
one below the other, each sorted alphabetically. **Panel row 1**
holds the displays Beacon sync, Detail, MM beacon and S-Plot, **panel row 2**
everything from Audio to Voice-Keyer. One click opens a section, a second
click closes it. In Def#2 and Def#3 the two rows sit as bars above the sections
instead (section 4.5).

All buttons and the values in the lists of the main window are the same in
every language, in English. A friend running StyXmtr in French sees the same
buttons as you. Headings, labels, hints and the *Settings* dialog follow the
language you chose.

If the window gets narrow, the large frequency moves above the waterfall
controls. That way everything fits on a screen 1280 pixels wide
when you fold in the memory column at the left edge. Folded out, StyXmtr
needs just under 1600 pixels.

### 4.2 Meters

The meters come in three groups. **RX** for receiving: AF, Level, S and S/N.
**TX** for transmitting: ALC, MIC, PO and PTT. **Status** for the Pluto:
Beacon, FPGA and RF. The heading **Meters** sits above the large band scope,
level with the first row of memory markers.

**S** shows the signal strength. On QO-100 StyXmtr calibrates it against the
beacon: the beacon counts as S9, measured as its power spread evenly across
its 800 Hz. So S9 stays steady even while the beacon's trace pumps with its
data. An SSB signal as strong as the beacon reads about S9, a carrier of the
same power clearly more. If you set the unit to dBm or dBµV, StyXmtr takes the
beacon as −93 dBm. These values are a scale tied to the beacon, not a measured
level at the input. On 2 m, 70 cm, 23 cm and 13 cm S9 = −93 dBm according to
IARU Region 1, meaning an unmodulated carrier at the input. There StyXmtr estimates the level from the RF
gain, see chapter 10. **S/N** is the signal-to-noise ratio in the
filter. Strictly it is (S+N)/N, signal and noise together against the noise alone, so a free spot shows about 0 dB. The display averages over 0.3 s and never goes below 0.0 dB, since a value below that would only be the noise wavering. After calibration the noise reference follows the RF gain, so you can still change the gain afterwards. The filter width (FIL 0 to FIL 3) counts too, because StyXmtr scales the noise reference to the noise bandwidth of the selected filter. A narrow signal such as a beacon or a CW carrier therefore shows more S/N with a narrow filter, just as it also sounds clearer. So only compare readings taken with the same filter. While you transmit, **PO** shows the peak power at the Pluto output in dBm and **ALC** the control
loop that protects the transmitter from overdrive. PO sits 6 dB below the set power: at 0 dBm with Tune and the sine, PO shows −6 dBm. That is no fault. The set power applies to transmit samples at full scale (0 dBFS), but StyXmtr drives them only up to −6 dBFS and keeps that as headroom against overdrive. PO works out the power from the setting and the peak of the transmit samples, so it shows what the Pluto really puts out. A power meter at the output should read about 6 dB less as well. **RF** and **FPGA** are
temperatures inside the Pluto in °C. If it gets hot at the dish in summer,
you see it here first.

**PTT** shows how much time is left until the PTT timer (section 10). The bar
is full while you receive and shrinks to the left while you transmit. Green
means at least half is left, yellow less than half, red the last 5 percent. If
the PTT timer is set to 0, the bar is not shown.

**MIC** shows the level of the microphone or transmit audio, **AF** the
receive audio at the sound card. For both, 0 dB = −18 dBFS. dBFS means
"decibels below full scale": 0 dBFS is the loudest value the hardware can
represent, and everything below it is negative. **Level** shows the receive
level in the channel filter, before the gain control steps in. **Beacon**
shows with a coloured dot whether the beacon correction is working.

Under Settings > Appearance you choose how the meters look. **Meters** has
two ticks that you can set alone or together. Both are off by default, and all
groups stand without a heading. *Group names* puts RX, TX and Status above them
as headings on the left. With *Switch groups RX/TX* you see only RX while
receiving and only TX while transmitting, and Status always stays. The space is
as tall as the larger of the two groups, so nothing below jumps. With both
ticks set, the group on show keeps its name. **Level meters** applies to
every bar, the VU meter in Audio included. *Segments* divides every bar alike, into narrow 4 px boxes. *Continuous* shows the colour zones undivided as a background, and a single line runs along with the level. *Bar* has the same background but fills it brightly from 0 up to the level, without gaps. **Level meter inertia** calms the bars.
*None* shows every reading at once; that is the default. *Medium* rises at
once and falls in about 300 ms, much like a VU meter. *Strong* rises in about
100 ms and falls in about 1.5 s. The peak mark always follows the real value.
PTT, RF and FPGA have no inertia.

### 4.3 The status bar

At the far left is the radio in use. A click on it opens the page *Radio* in
the settings. If the name is too long, the mouse shows it in full. Next to it
are two buttons. **Connect** opens the connection set under *Radio*. Once it is open, the button reads **Disconnect** and closes it
again; a transmission in progress ends. Next to it, **Settings** opens the
settings.

Then comes the connection with a dot: green means open, yellow means
"opening", grey means closed. A click on it opens *Radio*. Next come
frequency and mode. While you transmit, a red **On Air** shows there.

Then comes the data stream: the sample rate, lost blocks and dropouts in the
audio. If these numbers climb, something is stalling between the Pluto and
the computer. After that follow the beacon state and error messages. If
StyXmtr refuses to transmit, the reason shows there too, for example that the
frequency lies on a beacon. At the far right appear *New version*, when there
is one, and **Exit** in full screen.

### 4.4 The sections

| Section | Contents | Section no. |
|---|---|---|
| Audio | microphone, equalizer, VOX, RX mute, roger beep, CW ID | 7.3 |
| Bandscope | resolution, speed, window function, colours, zoom, peaks | 5.3 |
| Beacon sync | middle beacon, offset, state | 8.1 |
| CW Decoder | write received CW down as text | 5.9 |
| Detail | spectrum and waterfall around the VFO and of the audio | 5.4 |
| FreeDV | RADE V1 and V2 | 7.6 |
| HamDRM | send and receive pictures and small files digitally | 7.8 |
| ALT-Modem | exchange pictures and small files faster or with less signal, StyXmtr only | 7.9 |
| Memory | memory keys | 6.4 |
| MM beacon | multimedia beacon | 8.3 |
| Receive | HW AGC, RF gain, filter, NR, notch, FM deviation | 5.5 |
| Recording | record the receiver, transmit recordings, record and play I/Q | 7.7 |
| S-Plot | signal strength over time | 5.6 |
| Transmit | power, compressor, bandwidth | 7.2 |
| Transcription | transcribe and translate the reception | 5.8 |
| Tune | tuning aid | 7.1 |
| Voice-Keyer | eight voice memories | 7.5 |

Beacon sync, Detail, MM beacon and S-Plot form **panel row 1**, all others
**panel row 2**. Beacon sync and MM beacon only appear while StyXmtr works on
QO-100, FreeDV only with the RADE library. StyXmtr remembers which sections
were open.

### 4.5 Two base forms

Under *Settings > Appearance* you choose how the sections below the waterfall
are arranged. Def#1 has one base form, Def#2 and Def#3 the other. An own layout takes the base form of the layout you saved it from.

In **Def#1** all sections sit one below the other, and the whole window
scrolls. Each button below PTT turns its section on and off by
itself, as many at once as you like.

Def#2 is the default on a new installation. **Def#2** and **Def#3** split
the area below the waterfall into two parts:

* **Panel row 1 on top, the displays:** Beacon sync, Detail, MM beacon and S-Plot. By default only one of them shows at a time. A click on another button switches the display, a second click on the same one closes it. All four are then the same height, so nothing jumps when you switch. Without the tick at **Panel row 1: Only one panel at a time**, several displays stand one below the other, each as high as its content needs.
* **Panel row 2 below, the controls:** ALT-Modem, Audio, Bandscope, CW Decoder, Receive, FreeDV, HamDRM, Memory, Recording,
  Transmit, Transcription, Tune, User-Btn and Voice-Keyer, as many at once as you like (or only one,
  see **Only one panel at a time** in chapter 10). This part fills
  the rest of the window and scrolls on its own. Its button bar stays in
  place. Each section in it is only as tall as its content needs.

In Def#2 and Def#3 the buttons do not sit below PTT but as a bar right above their
part. So the waterfall and the
display stay put while you browse the controls.

If the window is too short for this, it grows by itself. When you open a
display at the top, StyXmtr stretches the window downwards until the display,
the button bar of panel row 2 and a part of the controls below it fit.
When you open an area at the bottom, the window gets tall enough to show it
in full. It never takes more than the screen height, and it does not shrink
again when you close something. Maximized or in full screen the size stays as
it is.


## 5. Receiving

### 5.1 The large waterfall

The curve at the top shows the spectrum, and the waterfall runs below it.

A click tunes to that frequency, and the red line shows the receive
frequency. The mouse wheel moves the VFO by one step. That also works with a
Magic Mouse and a trackpad: one notch, one step.

You can also **drag** the red line. Over it the pointer turns into a horizontal
double arrow. Hold down the left mouse button and the line follows the pointer
until you let go, and the audio follows too. The frequency snaps to the tuning
step, which is the underlined digit of the large frequency display. Without zoom,
each pixel covers a few hundred hertz. For the last few hertz, zoom in or use the
mouse wheel.

In CENT mode the line cannot be dragged, because there the image moves with the
VFO. It also stays put while transmitting and in RADE. If a transmission starts
while you are dragging, the VFO stays where it is at that moment.

Above the waterfall, a strip shows the DX spots from the multimedia beacon and
your occupied memory keys, each above its frequency. A dashed line runs from
each label straight down into the waterfall, from the *FreeDV* marker too
(section 7.6). You set how many rows
this strip has under *Settings > Appearance*.

Below the waterfall, a coloured strip shows the **band plan**: on QO-100 that
of the narrowband transponder, on 2 m, 70 cm, 23 cm and 13 cm the DARC band
plan for IARU Region 1. It shows where CW, SSB, digital, beacons, FM,
repeaters and satellites are.

**Mode Follow Bandplan** under *Settings > Appearance* sets the mode to match the band plan.
It is off by default. Tick it, and StyXmtr changes the mode as soon as the VFO comes to
rest in another segment:

| Segment | Mode |
|---|---|
| CW and beacons | CW |
| Digital on QO-100, MGM on 2 m | USB-D |
| SSB | USB |
| FM and repeaters, also DIGI on 2 m (packet radio and APRS) | N-FM |
| MIX, SAT, ATV, DATV, LINK/DV, on QO-100 the middle and the upper beacon | stays as it is |

If you then choose another mode by hand, it applies until the next segment. Whatever
fits anyway stays too, for example CW-R in the CW segment or RADE V2 in the digital
segment. Memory buttons, memory receivers and frequency labels bring their own mode,
which takes precedence. The same goes for WSJT-X and other programs that tune through
rigctld or TCI in a data mode. Nothing changes while you transmit. On bands without the
band plan strip, such as shortwave, the tick does nothing.

Green flags above the waterfall are the frequency labels. As delivered
there are five on QO-100: **WSJT-X** on 10489.540 MHz, **FreeDV** on
10489.640 MHz, **HamDRM** on 10489.630 MHz, **BC** for Broadcast on
10489.855 MHz and **EM** for Emergency on 10489.860 MHz. Hover over one and
StyXmtr shows the frequency and the description. A click tunes there
and also sets mode, filter and NR. As delivered, WSJT-X and HamDRM switch to
USB-D, FreeDV to RADE V2, BC and EM to USB with FIL 1 and NR OM-LSA. Choose
which flags appear under *Settings > Frequency labels*; that is also where
you enter your own (section 10).

While the beacon is locked, StyXmtr does not transmit anywhere between
10489.745 and 10489.755 MHz. That range belongs to the middle beacon. Tune
there and press PTT, and StyXmtr refuses and gives the reason in the status
bar. Before the lock only the beacon itself is blocked.

The waterfall stays dark in the light design, too. On a light background weak
signals disappear.

### 5.2 Span and colours

Below the waterfall you set what it shows. In **FIX mode** it shows a fixed
span that you pick with *Edge 1* to *Edge 7*. On a direct band, FIX shows the
whole window the Pluto is sampling. In **CENT mode** the span follows the
VFO. You choose its width under *Span*, from ±2.5 kHz to ±1 MHz. You only get what the **sample rate**
allows: up to ±250 kHz at 0.768 MS/s, ±500 kHz at 1.344 MS/s, ±750 kHz at
2.304 MS/s and ±1 MHz at 3.072 MS/s. If you lower the rate, StyXmtr takes the
widest span that still fits and returns to your choice at the higher rate.

In FIX mode you can also **zoom in**, from the *Mode* list: *FIX x2* to
*FIX x16* switch to FIX with that zoom level, plain *FIX (fixed edges)* means 1x.
You only get levels that leave a view of at least 5 kHz. The bandscope then shows only part of the fixed span, a quarter
at *4x*. A horizontal bar appears at the bottom of the bandscope, just above
the band plan. Its handle shows which part you are looking at. Drag it, click
next to it or turn the mouse wheel over the bar, and the view moves along. A
double-click on the bar brings the view back to the VFO. While you drag the
handle, StyXmtr computes the image coarsely (*coarse*) so that it follows
faster. When you let go, your resolution applies again. At a new zoom level the waterfall starts afresh.

In CENT and when zoomed, the bandscope also shows the receive filter, just like
the detail view: a light area with two dashed red edges. At FIX 1x you only see
the VFO line, because the filter would be just a few pixels wide.

![Zoom 8x on QO-100. The bar at the bottom of the bandscope shows where the view lies. The VFO is off to the right, which the arrow at the edge points to.](images/en/main_zoom.png)

The mouse wheel over the bandscope still tunes the VFO. The VFO may run out of
the view, and the view does not follow it. An arrow at the left or right edge
then shows on which side the VFO is. To tune to a frequency in the view, click
on it as usual.

The VFO buttons *VFO A*, *VFO B*, *A = B*, *B = A* and *A ⇄ B* are different:
they jump to another frequency. If it lies outside the view, the view jumps
along and puts the VFO in the middle, as far as the edges allow. If it lies
inside the view, the view stays where it is. The memory keys *M1*, *M2* and so
on do the same, also when you recall them through MIDI or rigctld.

Zooming also makes the resolution finer. StyXmtr computes the spectrum for the
view afresh, so at *16x* the frequency points sit sixteen times closer. That
separates signals which merge into one line without zoom. Because each point
covers less bandwidth, it also catches less noise, about 12 dB less at *16x*.
StyXmtr makes up for that: the noise stays at its height when you zoom, and the
S scale moves along. A signal still reads its S value and stands out more
clearly from the noise. *Ref. level* keeps your setting.

**Ref. level** and **Range** control the colours. The reference level sets
where it starts to get bright, the range how many dB the colour scale covers.
It works like brightness and contrast on a monitor.

The **S9 line** in the spectrum can be grabbed with the mouse. Over it the
pointer becomes a vertical double arrow. Drag the line up and the display
spreads: the bottom edge with the noise stays where it is, and the part
between noise and S9 gets more height. Dragged down, it compresses again.
StyXmtr sets ref. level and range so that S9 lies under the pointer, and both
controls follow. Hold Shift to only move the scale; the range stays. A
double-click on the line sets both back to 0 dB and 60 dB. A click on the line
does not tune. When one of the controls reaches its limit, the line stops.
The ref. level goes from −20 to +40 dB, as far up as in Detail, so from the default setting S9 can be
dragged up to the top edge.
The line only exists with the unit S, dBm or dBµV and a reference for S9 (see
*Unit* in 5.3). With dBm and dBµV it is the yellow line at −93 dBm or
14 dBµV. The range is set in steps of 1 dB.

### 5.3 Bandscope section

![The Bandscope section.](images/en/rig_scope.png)

Each list puts its name in front of the value, for example *Resolution coarse*. The lists come in three groups. **Bandscope** holds what applies to spectrum and waterfall alike (*Window* and *Colors*). **Waterfall** holds *Speed* and *Levels*. **Spectrum** has three columns: *Resolution* and *Smoothing*, next to them *Peak*, *Peak label* and *Unit*, and on the right *Max hold* with its tick box below.

**Resolution** goes from *coarse* to *very fine*. Finer separates signals
that are close together but takes more computing time. **Speed** sets how
fast the waterfall runs (*fast*, *medium*, *slow*).

**Levels** decides how the waterfall spreads its colours. With *Auto* it finds them by itself: the noise stays in the dark lower part of the colour map and keeps its fine gradations, signals become bright. With *Ref/Range* it uses ref. level and range like the spectrum, as SDR# does. These two sliders then set the waterfall as well. *Levels* applies in the same way to the waterfalls in *Detail*, around the VFO and of the audio. With *Ref/Range* they follow the ref. level and range sliders of the Detail view itself.

**Window** chooses the window function for the spectrum calculation: Hann,
Blackman-Harris, Youssef-Touil or Kaiser-Bessel. Think of them as different
lenses. One shows signals more sharply, another lets strong signals spill
less into their neighbourhood. Hann fits almost always.

**Colors** picks the colour scheme for every display at once: Bandscope,
Detail, AF, MM beacon and S-Plot. *StyXmtr Def#1*, *StyXmtr Def#2* and *StyXmtr Def#3* run from night blue
through turquoise and yellow to almost white, with a yellow trace. They differ
only in the area below the spectrum trace: Def#1 draws just the line, Def#2
fills it evenly, Def#3 with a gradient. Def#1 is the default. *Spectravue* comes from the SDR program of that name and runs from black through blue, turquoise and green to yellow, red and pink; its curves are orange as well. Switching also recolours what is already in the
waterfall.

StyXmtr also comes with ten colour schemes as files: the waterfall palettes
Alexandru Csete put together for SatNOGS (Black-white, Blue-white, Current,
Glow, Linrad, Nature, RGB1, RGB2 and SDR#) and *WebSDR* with the colours of the WebSDR pages, from black through blue, violet and orange to yellow and white. On the first start StyXmtr puts them into the folder for own
colour schemes. There you change, rename or delete them like your own. What you
delete does not come back. If one of your schemes already has the same name,
yours stays untouched.

Each colour scheme also sets how StyXmtr draws the area below the spectrum
trace. For an own scheme you pick it under *Settings > Colour schemes* at
**Area** and keep it with *Save*, like the colours. *Gradient* draws in the
colour of the trace, strong at the noise floor, pale towards the bottom edge.
StyXmtr Def#3 and Spectravue draw it that way too. *Even* fills the area equally strong
everywhere. *Line only* leaves the area out and draws the trace alone. This
applies to the band scope and the detail view. If you want a built-in scheme
with a different area, make a copy with *New*. In the scheme's file the choice
is stored as `"fill"` with `gradient`, `solid` or `line`. Without that field, as
in a colour scheme from SDR++, the gradient applies.

**Peak** marks the 3, 5 or 7 strongest signals. Under **Peak label** you
choose what the markers show: a symbol, the level or the frequency. **Unit**
sets the scale to S, dBm or dBµV. On QO-100 that only
works once the beacon is locked, because it provides the reference for S9. On
2 m, 70 cm, 23 cm and 13 cm S9 = −93 dBm applies, and the unit can always be
selected there.

**Max hold** works like on the IC-7300: for each frequency the spectrum keeps
the highest level as a thin white line above the curve. That way you also see
a signal that only shows up briefly. Choose *Off*, *3 s*, *10 s*, *30 s* or
*Permanent*. When the hold time runs out, the line jumps to the current level
at that spot; with *Permanent* it stays. Choose the value again and the line
starts over. The same happens when you change the span, *Ref. level*
or *Range*.

Below it sits the tick box **Max hold smoothed**. Without the tick, max hold
keeps the peaks of the unsmoothed frames. That way even a short signal stays
visible that the smoothing would take out of the curve, so the line often sits
well above the curve. With the tick, max hold uses the smoothing from
*Smoothing*, and the line stays close to the curve. The tick is off
by default and greyed out while max hold is off.

**Smoothing** smooths the spectrum curve in four steps: *Off*, *low*,
*medium* and *high*. It blends each frame with the previous ones: the noise
floor calms down, yet a new signal still shows up at once. It acts on the
curve only, not on the waterfall, but on every spectrum, the one in the
Detail view included. In the large band scope each step works equally hard
at every sample rate. It always delivers the same number of frames per second;
at 1.344 MS/s each frame averages more FFTs instead. That is also why the
waterfall runs at the same speed at every sample rate. You set the height of the waterfall under
*Settings > Appearance*.

### 5.4 Detail section

The detail view has two halves, a kind of magnifying glass. On the left you
see the surroundings of the VFO, a few kHz to either side. On the right you
see the receive audio itself, meaning what comes out of the speaker. Each
half shows spectrum and waterfall, and the right one can also show the
waveform. Below them you choose what to see (*All*, *Spectrum*, *Waterfall*,
*Spectrogram*, *Waveform*), plus span, reference level and range. A click on the left half
tunes the VFO to that spot. You can also drag the red VFO line in the middle, as in
the large waterfall (5.1) and with the same tuning step. The image stands still
while the line and the filter move through it. One edge may be empty meanwhile.
When you let go, the VFO is back in the middle.

As in the large waterfall, a red line on the left marks the receive frequency.
Two dashed red lines mark where the selected filter (FIL 0 to FIL 3) starts
and ends, and the area between them is slightly lightened. The large waterfall
shows only the VFO line.

When the right half is set to *Spectrum*, a dashed line in the shade of the vertical lines in the band scope marks 1 kHz.
That lets you judge the pitch at a glance, for example when zero-beating a
beacon. The other views do not show the line.

Set the span small and the display gets finer. StyXmtr then computes only
the part you see and samples it more densely, up to four times as fine as
usual (about 3 Hz instead of 11.7 Hz per point). That way you can separate
two tones only a few hertz apart. In return the picture reacts a little more
slowly; at the finest level one line covers about 0.3 s. A tone also stands
higher above the noise, because the noise spreads over more points.

In WFM the left half shows the whole broadcast station, up to ±100 kHz
around the VFO. The right half reaches 20 kHz, so you also see the pilot tone
at 19 kHz. StyXmtr keeps separate span values for WFM, the other modes keep
theirs.

The right half also offers *Spectrogram*. It then shows the receive audio as a
spectrogram: frequency runs vertically, 0 Hz at the bottom and the span at the
top. Time runs horizontally, the newest column is on the left and moves to
the right. You read the frequency on the left and the seconds at the bottom. A
steady whistle shows up as a horizontal line.

*Waveform* runs from left to right as well: the newest part is on the left,
and the axis below counts back from 0 in milliseconds.

### 5.5 Receive section

![The Receive section.](images/en/rig_rx.png)

**HW AGC** is the automatic gain control inside the Pluto. You choose *HW AGC Off*, *HW AGC Slow* or
*HW AGC Fast*. **Filter** and **NR** carry their names in the value too. When it is off, the fixed **RF gain** of 0 to 70 dB applies.

**DSP AGC** is the second control. It works in the computer, behind the filter, and keeps the audio
equally loud. The list is below the RF gain, with the slider **DSP gain** under it. With
*DSP AGC Auto* StyXmtr sets the gain itself, and the slider shows the gain in use. If you
choose *DSP AGC Off*, the fixed gain applies that you set with the slider, from
-20 to 60 dB. StyXmtr starts with the last value of the control, so the audio does not jump. With
Off, loud signals stay loud and quiet ones quiet. If the level gets much higher, StyXmtr limits
the audio and it sounds distorted. Set the gain lower then. In FM, WFM, RADE and RADE V2 there is
nothing to choose, the list is grey there. The memory receivers always control their level
themselves. StyXmtr remembers the setting for each radio.

**Filter** picks one of four filter widths per mode (FIL 0 to FIL 3). With
**Filter width** you adjust the chosen filter: in SSB and CW from 100 to
3500 Hz, in AM and FM from 2 to 20 kHz.

**NR** turns on noise reduction. The method is called OM-LSA. It learns what
the steady noise sounds like and pulls it out, much like your ear stops
noticing the hum of a fan after a while. **NR level** sets how hard it works.
In RADE and the data modes it stays off, because there it would distort the
signal.

**ANT RX** sits in the side bar above Band and only appears if your Pluto
offers two receive inputs. For that its
firmware has to be in `2r2t` mode (`fw_setenv mode 2r2t`, then reboot); a
Pluto Plus often comes that way. You pick *ANT RX1* or *ANT RX2*. StyXmtr
remembers the choice for each band. With the LNB on RX1 and the 2 m antenna
on RX2, reception switches over by itself when you change bands. Only one
input travels over the network at a time, so the amount of data stays the
same. A switch drops about 20 ms of reception. You choose the transmitter
separately with ANT TX next to it (section 7.2). ANT RX only appears with 2R2T mode switched on (*Settings > Radio*, chapter 10).

**Auto notch** (in the side panel) looks for whistles, such as a carrier in the middle of a
conversation, and cuts them out by itself.

**FM deviation** applies to receive and transmit in N-FM. Choose *±2,5 kHz*
for the 12.5 kHz channel raster, as the DARC band plan intends, or *±5 kHz*
for radios on the 25 kHz raster. If a station sounds distorted or very quiet,
the deviation often does not match.

### 5.6 S-Plot section

The plot shows the signal strength of the last 1, 5, 15 or 60 minutes, one value
per second. That way you can tell, for instance, whether a station is slowly
fading. You choose the unit as for the waterfall (S, dBm, dBµV), plus *S/N* and
*Beacon S/N*. On the right are the current value and the maximum, average and minimum of
the period. For S, dBm and dBµV the plot needs the locked beacon as its
reference. Trace and fill look like the spectrum in the band scope, in the
colour scheme set there under *Colors*.

**S/N** shows the history of the S/N you also find among the meters
(section 4.2): how far the signal at the VFO stands above the noise, in dB. It
doesn't need a locked beacon.

Below the unit there's **Smooth**. Tick it and the curve calms down, because
each point then shows the average of the last few seconds. How many depends on
the period: 5 s at 1 min, 10 s at 5 min, 30 s at 15 min and 60 s at 60 min. The
right edge still shows the present. The values to the right of the plot are not
smoothed, so real peaks and dips still show there.

**Beacon S/N** helps you point the dish. Signal strength is no use for that,
because the beacon is the reference for S9: with the VFO on it, the plot always
shows roughly S9. With *Beacon S/N* you see instead, in dB, how far the beacon
stands above the noise next to it. That includes the noise of LNB and
transponder, and you need no calibration. The beacon doesn't have to be locked
either. StyXmtr only has to have found it; until then you see a dash. The
heading names the beacon being measured. By default that is the middle one.

Turn the dish in small steps and wait about a second after each one, which is
how often a new value arrives. All that counts is whether the curve rises or
falls. The number itself is higher than the S/N among the meters
(section 4.2), because StyXmtr
measures a very narrow slice around the beacon. Values from different beacons
can't be compared. StyXmtr records all units
at once. When you switch the unit, the history so far is there straight away.

### 5.7 Volume and squelch

**Volume** (labelled *AF* in the side panel) goes from 0 to 200 %. In USB-D, LSB-D, CW-D and CW-R-D the slider stops at 100 %, because above that the limiter would mix the data signals with each other. RADE and RADE2 go up to 200 %, since there the limiter only sees the decoded speech. **Squelch** keeps the speaker quiet as long
as only noise comes in. The selection sits on the left, with the **threshold** to
its right:

* **SQL-Off**: squelch is off, you hear everything.
* **SQL-Level**: it opens as soon as the signal is above the threshold.
* **SQL-Level&Voice**: it opens only when the signal is above the threshold and
  someone speaks. A carrier or noise stays muted.

While squelch is on, the selection is highlighted in colour. The threshold goes
from 0 to 100 % and sets how clear the signal has to be. It works with SQL-Level
and with SQL-Level&Voice. With SQL-Level&Voice, 0 % means that only the speech detection decides.

### 5.8 Transcription section

Transcription writes down what is said and shows it in a window of its own. If
you like, the translation into German or English stands under every line. That
way you can follow a QSO in French or Italian without speaking the language.

**Note:** Transcription is experimental. The text can be wrong, especially with
weak signals and with callsigns. The translation is done by a machine, and it
sometimes misses the meaning. Also expect behaviour and controls to change in
coming versions.

The feature is meant for QO-100. It exists in both layouts, but not on the
Raspberry Pi. The Pi lacks the computing power: even the small model barely
keeps up, and the Pi throttles itself from the heat. On the Pi the section
therefore shows only a note. At the top the
section has the button and three choices:

* **Transcription** switches the recognition on and opens the window. A second
  click switches both off, and so does closing the window.
* **Model**: *Turbo* recognizes best, dialect included. *Small* is smaller and
  faster but makes more mistakes. The default is Turbo.
* **Language**: leave this at *Auto*. StyXmtr then works out for every over
  which language is spoken. If you set a fixed language and another one comes,
  the model quietly translates it, and badly.
* **Translate**: *Off*, *German* or *English*. If the text is already in the
  target language, there is no translation.

Below come the **Save text** button and the **Own TX** check box (see below). While Save text is on, StyXmtr writes every line at once
into a text file in the recordings folder. It is named like a recording but
ends in `.txt`, for example `20261213_092600UTC_10489850kHz.txt`. Next to it
the section says what is going on: *Loading model …*, later for example
*running · 0.65 × real time · Language: German*. The number tells how much time
StyXmtr needs for one second of sound. If it is above 1 or the line says
*cannot keep up*, choose Small.

![The Transcription window. The translation stands under every line, callsigns are bold.](images/en/transcription.png)

**The window** shows one line per over: time in UTC, frequency in kHz, the
recognized language and the text. The newest line is at the bottom. Callsigns
are bold, even when they were spelled out: "Delta Lima One Echo Golf Lima"
becomes DL1EGL. Locators too:
"Juliet Oscar 31 India Echo" becomes JO31IE. The translation stands in the line below, a little lighter. If
you change the frequency by more than 1 kHz, a line with the new frequency
separates the rows. **Copy** puts everything into the clipboard as text,
**Clear** empties the window.

Out of the box StyXmtr does not write down your own transmission. While PTT is
pressed, the recognition rests. On QO-100, though, you hear yourself back from
the satellite. Tick **Own TX** and StyXmtr writes down your own over as
well, the way it comes back from the satellite. These lines carry *TX* before
the language, for example *TX EN*. That shows you how well others understand
you. On the other bands nothing comes back while you transmit, so there the
button has no effect.

**Downloading the models.** The models are too big for the installer. So the
first time you switch on, the section asks first. It says how many MB are
missing, where they come from and which folder they go to. With **Download**
StyXmtr fetches them, a bar shows the progress, and **Cancel** stops. After
that the window opens. The first time you choose a translation, the section
asks in the same way. The sizes:

| What | Size | Source |
|---|---|---|
| Model Turbo | 575 MB | huggingface.co |
| Model Small | 191 MB | huggingface.co |
| Translation into German | 717 MB | github.com |
| Translation into English | 753 MB | github.com |

Afterwards the models are in the folder `StyXmtr/Modelle` in your home folder.
StyXmtr checks every file with a checksum before using it. The download is the
only time Transcription goes onto the internet. Your computer does the
recognition and the translation itself, and none of it leaves the machine.

StyXmtr translates from German, English, French, Italian, Spanish and Dutch.
Dutch goes into German by way of English, which costs some accuracy.
Transcription recognizes more languages than it translates. A line in another
language then stands without a translation, and the status line gives the
reason.


### 5.9 CW Decoder section

The CW Decoder writes received CW down as text. It runs on your computer and needs
no internet, no second program and no virtual cable. There is nothing to download
either, the recognition model is already inside StyXmtr.

**Note:** The CW Decoder is experimental. The text can be wrong, especially with weak
signals and uneven hand keying. Check a callsign by ear before you put it in the
log.

![The CW Decoder section. Callsigns are bold, the grey text at the end may still change.](images/en/cw_decoder.png)

How to read along:

1. Set CW, CW-R, CW-D or CW-R-D. In other modes the decoder does not read, and the
   section says so.
2. Open the section with its **CW Decoder** button and click the **CW Decoder** button
   inside it. A second click switches it off. It is off after every start of StyXmtr.
3. Tune the station the way you always listen to CW. You do not have to hit the pitch
   exactly. The decoder finds the tone by itself and follows it when it drifts slowly.

Next to the button you see what is going on:

| Display | Meaning |
|---|---|
| *looking for a tone* | It is running but hears no keying. |
| *tone at 612 Hz* | This is the station it is reading. |
| *paused, own transmission* | You are transmitting, so it rests. |
| *3 s lost, the computer cannot keep up* | The computer is overloaded, a piece of the text is missing. |

**The text** stands right in the section, with the time in UTC and the frequency in
kHz in front of it. The newest line is at the bottom. Anything that looks like a callsign is bold. The end of the running line is grey, because it may
still change. After two or three seconds it is settled. A new line begins after a
pause, with another station, after your own transmission and when you change the
frequency by more than 50 Hz. StyXmtr splits very long overs after 300 characters.
If you scroll up, the list stays there. It follows again once you are back at the
bottom. **Copy** puts everything on the clipboard as text, **Clear** empties the
list. StyXmtr keeps the last 500 lines, but only until you quit.

If you close the section, the decoder goes on reading in the background. You find the
text when you open it again. To switch it off, click the **CW Decoder** button inside
the section.

**Several stations in the filter.** The decoder reads only one at a time. It takes the
strongest keyed tone and prefers tones close to your CW pitch, 600 Hz by default. It
ignores a steady carrier. If it reads the wrong station, tune the one you want to
your CW pitch or choose a narrower filter.

**What it can and cannot do.** It knows the letters A to Z, the digits and the full
stop, comma, slash and question mark. It does not know umlauts or prosigns such as
SK. In our tests with generated signals from 16 to 30 WPM it read almost without errors down
to about 8 dB below the noise, measured in 2.5 kHz bandwidth. At 12 dB below the
noise every fourth character was already wrong. Expect more errors with hand keying
and on a crowded band. Often the characters are right then, but the word spaces are
not.

The decoder does not write down your own transmission. It starts again one second
after you release the PTT, so that on QO-100 your echo from the satellite stays out of
the text as well. It always reads the main receiver, even while you are listening to a
memory receiver.


## 6. VFO, bands and memories

### 6.1 The frequency display

The large display shows the receive frequency. In front of it you see which VFO is active, **VFO A** or **VFO B**. With split on, **RX** follows it: the VFO shown receives, the other one transmits. As soon as you transmit in split, the display switches to the transmitting VFO and shows its frequency with **TX**. It can't be tuned while that lasts. With the mouse wheel over a
digit you tune exactly that position. A click on a digit makes its position
the tuning step for the mouse wheel on the waterfall, and it is then
underlined. The display counts in kHz and writes the unit after the digits. The three places after the decimal point are the hertz, and a space separates the groups of three before it: `10 489 750.000 kHz`. Below it you see in MHz which frequency you transmit on, and on QO-100
also the uplink. If a TX converter is entered, the frequency the Pluto itself transmits on follows. In this line the decimals are in groups of three as well: `10 489.750 000 MHz`. The footer shows the frequency in MHz as well, with six decimals.

A click in the upper half of a digit tunes up by that position, a click in
the lower half tunes down. The position becomes the tuning step as well.

Hold the mouse button down on the display, and after a little under a second
a ten-key pad opens. The field already holds the frequency of the VFO, marked
in blue. Just start typing and the first digit replaces the marked frequency.
To change it instead, click where you want to change it or go there with the
arrow keys. New digits go in at the cursor, **⌫** erases the digit before it,
Del the one after it. **MHz**, **kHz** and **Hz** choose the unit, also before
the first digit. StyXmtr converts the number in the field, so the frequency
stays the same. Only **Enter** at the bottom right, or your computer's Enter
key, applies it. So 144.3 in **MHz** and **Enter** tunes to 144.300 MHz. The
unit chosen is named on the Enter key, and StyXmtr remembers it for next time,
together with the unit next to the frequency field in the VFO group. Ctrl+C
puts the selection on the clipboard, or the whole entry if nothing is
selected. Ctrl+V inserts a frequency from the clipboard at the cursor; on the
Mac use Cmd+C and Cmd+V. Spaces do no harm, a point or a comma counts as the
decimal separator, and if a unit follows, StyXmtr chooses it as well. With the
mouse, right-click in the field: a menu opens with **Cut**, **Copy**,
**Paste** and **Select all**. **C** erases the whole entry, and Esc or **Cancel** close
the pad. You can drag the pad by its title bar with the mouse. The next time
it opens in the middle again. If the frequency is outside what StyXmtr can
receive, the pad stays open and says so.

The arrow keys tune as well. **Left** and **right** move the underline by one
position, **up** and **down** change the frequency by exactly that step. This
works as long as no input field, slider or list needs the keys itself. After
Enter in the frequency field, or a click on a digit, they belong to the display
again.

When you tune in steps of 100 Hz or finer, StyXmtr shows a fine view in the top left corner, level with and as large as
the instruments on the right. It shows the IF around the VFO, the spectrum
above and the waterfall below, half each. The red line is the VFO, the dashed lines are the filter edges. The section starts at the VFO and runs over the filter set, FIL0 to FIL3, to its far edge. In USB it shows exactly the passband above the VFO, in LSB the one below, and the top left then reads something like "0 … +2.80 kHz". If the filter lies on both sides of the VFO, as in CW, AM or FM, it runs from filter edge to filter edge. Choose another filter and the section follows at once. You set reference level, range and the split between spectrum and waterfall under *Settings > Appearance > Fine view*; the defaults are 0 dB, 60 dB and half each. WFM has no fine view. A click in the fine view tunes there to within 10 Hz, and the
mouse wheel over it keeps tuning. Ten seconds after the last tuning step it
goes away by itself. It does not matter what you tune with: the mouse wheel on
the band scope, the large frequency display, the arrow keys, a MIDI control or
the Logitech console.

Under *Settings > Appearance* the fine view has a heading of its own, **Fine view**. If you do not need it, untick **Show while tuning** there. It is ticked by default. Below it you set **Ref. level** (−40 to +40 dB), **Range** (20 to 120 dB) and **Split spectrum | waterfall** (15 to 85 %). As soon as you move one of the three controls, StyXmtr shows the fine view on the band scope, even without the tick, so you see the effect right away. It goes away again after 10 s without another change. The Pluto has to be connected for this. The tick and the three controls belong to no layout and can always be changed, in a standard layout too.

**Guide lines for digital modes:** Here you see at a glance whether a digital
signal is in the right place. The fine view shows two dashed lines for this; that
is where the two edges of the signal belong. The colored strip around each line
shows how far off it may be. Tune so that both edges lie in their strips, and the
decoder can catch the signal. It still has to be strong enough, of course.

StyXmtr only shows the lines that fit what you are doing:

* in the modes **RADE** and **RADE V2**, those of that mode,
* in USB-D and LSB-D, those of **HamDRM** or **ALT-Modem** while its panel is
  open. With both open you see the lines of both.

| Mode | Signal in the audio | May be off by |
|---|---|---|
| RADE V1 | 720 to 2230 Hz | ±50 Hz |
| RADE V2 | 1040 to 1950 Hz | ±30 Hz, with *AFC* ±85 Hz |
| HamDRM | 350 to 2830 Hz | ±140 Hz |
| ALT-Modem | 290 to 2810 Hz | ±320 Hz |

The fine view only shows as much as the filter lets through. With FIL 0, which
StyXmtr sets when you switch to USB-D or LSB-D, everything fits in. With a
narrower filter, the upper line may be missing.

For HamDRM, go by the lower edge. It is always in nearly the same place, while a
narrower signal ends up to 350 Hz earlier at the top.

### 6.2 VFO A and B, RIT and XIT

**VFO A** and **VFO B** switch between two frequencies. **A = B** copies A to
B, **B = A** the other way round, **A ⇄ B** swaps them. The VFOs may sit on
different bands. **Split** listens on one VFO and transmits on the other.

**RIT** shifts only the receive frequency, by up to ±2500 Hz in steps of
10 Hz. You use it to pull in a station without leaving your transmit
frequency. On QO-100 this is the normal case, because the other station's
LNB wanders with its temperature. **XIT** shifts only the transmit frequency
in the same way. A click turns RIT or XIT on and off, a long press sets the
offset to 0 Hz.

### 6.3 Auto-VFO and Auto-RIT

Both exist in USB and LSB on QO-100.

**Auto-VFO** moves the VFO once onto the other station's carrier. Tune
roughly to a voice signal and press the button. StyXmtr evaluates the last
five seconds of reception right away and listens for up to 15 more seconds if
needed. Once the result is clear, the VFO jumps, and the transmitter follows.
Without a clear result the VFO stays put. The display then says *ambiguous*
or *no speech*.

**Auto-RIT** turns RIT on and keeps adjusting the offset as long as the other
station talks. The transmitter stays on the VFO. If you tune the VFO to a
different station, Auto-RIT starts over there.

### 6.4 Memory section

The memory keys **M1**, **M2** and so on store frequency, mode, filter, NR and SQL. An
occupied key shows its frequency, and the waterfall shows a marker with a
line at that spot. A click on an occupied key tunes there and sets filter, NR and SQL back to how they were when you stored it.

To store, hold the key down for about a second. If it was already occupied, StyXmtr
overwrites it. A short press on **Clr** followed by a key clears only that key. Hold
**Clr** down for about a second, and StyXmtr clears all memories. With **+** and **−** you
set how many keys there are, from 8 to 50.

#### Memory receivers

A memory receiver keeps a frequency in view and in your ear while the VFO is somewhere else. The eight receivers MR1 to MR8 sit in the column at the left edge of the main window, under the header "Memory receivers". They have their own storage and nothing to do with the memory keys M1, M2 and so on. Under **Settings > Appearance** you can put them in the right column as well (section 10, order of the columns).

![Two memory receivers: MR1 on the lower CW beacon, MR2 on the middle beacon. MR2 is being heard right now, which is why its speaker button is green.](images/en/memory_rx.png)

To fill a receiver, tune the VFO and hold the button **MR1** (up to **MR8**) of the receiver you want for about a second. StyXmtr stores frequency, mode, filter, NR and SQL in it and switches it on. The stored SQL then also applies to the audio of this receiver. Anything stored there before is overwritten. From top to bottom each receiver shows:

- while it is on, a small band scope: spectrum and waterfall ±3 kHz around its frequency, like the left half of the Detail panel, with the filter. StyXmtr runs a receiver of its own for this, and the main receiver does not notice. You set reference level, range and split for all receivers together under *Settings > Appearance > Memory receivers*; the controls of the large band scope do not affect them. Colors, smoothing and levels come from the large band scope. The band scope is always 85 pixels high. If not all receivers fit into the window, the column scrolls with the window.
- a row of three buttons. On the far left, the wide button **MR1**. Once a frequency is stored, the button shows it. A click switches the receiver off and on again, and its data stay. A long press stores the VFO anew. Rest the mouse on the button to see mode, filter, NR and SQL. The speaker button holds its audio, see "Listening". On the right, **MR > VFO** tunes the VFO to the receiver, and you hear the main receiver again.

If you need fewer receivers, choose a smaller number under **Settings > Appearance** in **Number of memory receivers**. The column then shows only MR1 up to that number. Hidden receivers rest but keep their frequency and settings, and they're back as soon as you raise the number.

Every receiver that is on costs some computing power, on a typical Windows PC about 3 % of one CPU core. A receiver that is off costs nothing, even if it still holds a frequency. While you are not listening to a receiver, StyXmtr only computes its S value, S/N and band scope. It computes the audio with demodulator and NR only when you listen or the receiver plays on an audio cable or over TCI. If your computer runs short, switch off the receivers you do not need at the moment.

The column scrolls with the rest of the main window through its scroll bar; it has none of its own. A click on the header "Memory receivers" folds the receivers away. If you need the room, fold the whole column with the **<** button at the left above the band scope. If the receivers stand on the right, it is the button at the right above the band scope. Either way the receivers keep running and you hear the main receiver again. **>** brings the column back, and so does storing a receiver by MIDI or the console. While the column is shown the main window is 297 pixels wider, so everything else keeps its usual place.

**Listening:** While the pointer rests on a receiver that is on, you hear it instead of the main receiver, and its speaker button turns green. Move the mouse away and the main receiver is back. The speaker button holds the audio even when the mouse moves on. A second click lets it go, and the speaker button of another receiver takes over. On a touchscreen, just tap the speaker button. Volume and AF Mute work as for the main receiver.

In the data modes (USB-D, LSB-D, CW-D, CW-R-D) you always hear the main receiver, so WSJT-X never gets the wrong audio. Recording and Transcription also always record the main receiver.

**Limits:** A receiver only hears what the Pluto receives anyway. At 1.344 MS/s that is about ±537 kHz around the centre of the receive range, at 0.768 MS/s about ±307 kHz. The whole narrowband transponder fits in either way. If the frequency lies outside, on another band for example, the band scope says "VFO offset too large". When the VFO comes back it carries on by itself. On a direct band the receiver rests while you transmit, like the main receiver. WFM is not available in a memory receiver, and with RADE you see the signal but hear nothing.

**When "VFO offset too large" appears:** The radio only ever receives one piece of the band at a time, like a window through which you look at the street. This window moves with the VFO. A memory receiver, however, stays on its frequency. If you tune the VFO too far away, that frequency is no longer in the window and the message appears. Nothing is broken, and the stored frequency is kept.

How far it reaches depends on the sample rate:

| Sample rate | Width of the window | Distance between VFO and MR |
|---|---|---|
| 0.768 MS/s | 610 kHz | up to 460 kHz |
| 1.344 MS/s | 1080 kHz | up to 810 kHz |
| 2.304 MS/s | 1840 kHz | up to 1380 kHz |
| 3.072 MS/s | 2460 kHz | up to 1840 kHz |

Within this distance the memory receiver is sure to receive, whether it lies above or below the VFO. StyXmtr places the window so that the VFO and the memory receiver both fit in. If several memory receivers are on, they and the VFO have to fit into one window together, otherwise one of them drops out. While transmitting and during an I/Q recording, StyXmtr does not move the window just for a memory receiver.

Tune the VFO closer to the frequency of the memory receiver again and it carries on by itself. If you need more distance all the time, choose a higher **Sample rate** (chapter 10). An RTL-SDR manages 2.304 MS/s at most.

**An audio cable of its own:** Each memory receiver can also pass its audio to another program, a second decoder for example. Under **Settings > Appearance > Memory receivers**, choose a virtual cable (such as VB-Cable) for MR1, MR2 and so on in **Virtual audio cable**, and set the same cable as the input in the other program. The receiver plays there as long as it is on. The speaker button, the volume and AF Mute change nothing about that; the cable always gets the full audio. It also keeps running in the data modes. Give every receiver its own cable, otherwise the audio mixes. If the chosen cable is missing, the receiver stays silent there and does not switch to the speaker.

**A TCI port of its own:** Instead of a cable, a memory receiver can also use TCI, for a second WSJT-X next to the main receiver for example. Under **Settings > Appearance > Memory receivers**, tick the receiver in **TCI server**. By default MR1 has port 50011, MR2 has port 50012 and so on up to 50018. In WSJT-X choose *TCI Client RX1* as for the main receiver, but enter the port of this receiver, such as `127.0.0.1:50011`. Every further WSJT-X needs an instance of its own (start option `--rig-name`).

The program gets the audio and the S meter of this receiver and may tune it: frequency, mode, filter width, NR and squelch. What it sets is then in the memory receiver and **replaces the stored values**. The VFO stays where it is. You cannot transmit over this port, not even with TX Tune, and I/Q data is only available from the TCI server under *Interfaces*. The receiver must hold a frequency and be switched on, otherwise the port reports a radio that is switched off. The speaker button, the volume and AF Mute do not change the audio. If it is too quiet or too loud, use the **RX level** under *Interfaces*; it applies to all TCI ports.

StyXmtr remembers all eight receivers and switches the ones that were on back on at the next start. All this also works when the Pluto hangs on the Pi and StyXmtr is connected over the network. The audio of each receiver you listen to or that plays on an audio cable or over TCI then costs about 96 kB/s extra.

### 6.5 Bands

![There is no beacon on 2 m. The scale uses S9 = −93 dBm according to IARU Region 1.](images/en/main_2m.png)

The **Band** list jumps to **QO-100** or to 2 m, 70 cm, 23 cm and 13 cm. On
QO-100, StyXmtr returns to the frequency you last used there.

On the direct bands, the frequency shown is the frequency at the antenna,
without LNB and without transponder. The beacon correction rests there. The
Pluto has a spurious spot in the middle of its receive window, the so-called
DC offset, much like a speck of dust in the middle of a camera lens. StyXmtr
therefore places the window so that this spot does not sit on your frequency,
and moves it along as soon as you run off the edge.

Outside the amateur bands StyXmtr only receives. It then says *receive only*.

You enter converters and the LNB under *Settings > Radio* (chapter 10).


## 7. Transmitting

The PTT button in the side bar switches to transmit and back. The key **^**
left of the 1 (on a German keyboard) does the same: one press switches to
transmit, the next one back to receive. It does not type a character. This
works on Windows and on the Mac.

You can transmit USB, LSB and RADE wherever transmitting is allowed. StyXmtr
sends **CW** only on the direct bands, as a keyed carrier. The PTT stays on
for 0.8 seconds after you let go, so that no relay clatters between two
characters. On QO-100 there is only the tuning aid in CW. **AM** and **N-FM**
also work only on the direct bands, because the narrowband transponder allows
no more than 2.7 kHz bandwidth. **WFM** is receive only.

Every transmission ends with the PTT timer at the latest, after 5 minutes in a
row from the factory. That goes for the button, the key **^**, VOX, foot
switch, MIDI and console alike (section 10). The **PTT** bar under the meters
shows how much time is left (section 4.2).

CW on QO-100 still works with a CW program in the modes **CW-D** and
**CW-R-D** (section 9.6). StyXmtr then transmits the program's tone as in
USB-D.

**Simplex on the direct bands:** On 2 m, 70 cm, 23 cm and 13 cm the receiver
would only hear your own signal while you transmit. StyXmtr therefore mutes it
completely there while you transmit and stops the waterfall. After you let go, reception stays muted for about half a second until the Pluto has sent everything. Then audio and waterfall carry on.

On QO-100 it stays duplex unless the radio is set to *Simplex* (section 3.1): you hear yourself via the satellite. How quiet
that should be, you set with *RX mute on TX*.

### 7.1 Tune section

Three headings divide the section: *Tuning power* above TX tune power, *Test
signals* above the signal buttons and *QO-100 TX offset calibration* above
**QTOC**. QTOC stands for QO-100 TX Offset Calibration. This group only appears
when the 13 cm/3 cm band is selected.

On the left, **TX tune power** sets the power, and next to it you see right
away how many dBm that gives. To the right, the signals sit in three columns.
The first holds **Sine** (1000 Hz). The second column has **Two-tone** (700
and 1900 Hz) and **Pulsed tone** (1000 Hz, 100 ms on, 400 ms off), the third
**Noise** (0 to 3000 Hz) and **Speech noise**. A fourth column holds
**QTOC** and **Apply offset** for the TX calibration described
further down.

The noise is white: up to 3000 Hz every frequency is equally strong. Speech
noise has the average spectrum of a voice. It falls by 6 dB per octave below
100 Hz and above 500 Hz, so at 2500 Hz it is about 12 dB below 400 Hz. Both
have the same RMS value, with peaks about 12 dB above it. They load the power
amplifier much like compressed speech, on average about 9 dB less than the sine
at the same tune power. For measuring linearity, two-tone is still the signal
to use.

As with QTOC, a test signal only goes out on a free frequency. After the press,
StyXmtr listens for 2 seconds on the channel the signal would occupy: the width
of the mode at the transmit frequency, with 250 Hz of air on either side. If any
500 Hz piece there stands 2 dB or more above the noise, StyXmtr does not
transmit and gives the reason below the keys. Otherwise the signal goes out.
If StyXmtr is already transmitting, say with the PTT pressed, there is no
listening. A second press on the same key goes back to receive, also while
listening. Press another key while transmitting, and only the signal changes, so
only one ever goes out. The pressed key lights up, and the time left runs below
the keys: after 90 seconds StyXmtr goes back to receive by itself.

If you key the PTT during tune, tune stops at once. It makes no difference
whether you use the button, the key **^**, the foot switch, VOX, MIDI, the
console or the CW key. Only your own signal goes out then, never both at once.
This also holds while StyXmtr is still listening on the channel before the
test signal.

**PWR** and **TX tune power** share the same scale: 100 % is the maximum
power, 0 % is −37 dBm, just above the threshold at which the Pluto transmits
at all. In between, the percentages are spread evenly in dB. If the maximum
power is set to −12 dBm, for example, 100 % gives exactly −12 dBm and 50 %
gives −24.5 dBm.

#### Calibrating the TX offset

A Pluto without a GPS clock transmits a little off the frequency you set. The
beacon corrects reception, but not the transmitter. StyXmtr measures how far
off it is by itself: **QTOC** transmits a measuring signal over QO-100
for a little over 4 seconds and looks for its own echo in the downlink.

The measuring signal goes out with the power of **Tune-PWR**. Turn Tune-PWR
well down beforehand, otherwise the signal distorts. The line next to
**QTOC** reminds you of this too. While QTOC transmits, *On Air* lights up in
the status bar and the PTT button is red.

The measuring signal is a spread PSK signal, 1500 Hz wide, centred 1500 Hz above
the transmit frequency (below it in LSB). Think of it as quiet noise with a
fingerprint: it hardly shows in the waterfall, yet StyXmtr recognises it
reliably. The signal carries your callsign and a run number. That way StyXmtr
mistakes the echo neither for another station nor for an earlier run, and the
evaluation knows the echo is your own. You enter your callsign in Settings under
**Radio**. If the field stays empty, StyXmtr takes the registered one. If
there is none, StyXmtr asks for it right in the line at the first press on
**QTOC**: type the callsign, press **Start**, and the run begins. The callsign
stays saved.

Before transmitting, StyXmtr checks a few things. The beacon must be locked and
the mode must be USB or LSB. If the beacon is not locked yet, **QTOC** does not
take the press and says so in the line beside it. The transmit frequency and the
search range (±5 kHz) must lie in the SSB part of the band plan. This includes
the range for digital modes up to 2700 Hz bandwidth, uplink 2400.080 to
2400.150 MHz (downlink 10489.580 to 10489.650 MHz). The measuring signal is
1500 Hz wide and fits. The beacon correction must be on as well
(*Settings > Radio*), otherwise StyXmtr would measure the LNB drift too.
If it is off, **QTOC** does not take the press either and says so in the line
next to it. If it is switched off during a run, StyXmtr stops sending. The
channel must be free; StyXmtr listens to it for 2 seconds. StyXmtr does not
watch how strong your echo comes back; the power is up to you. It transmits at
TX tune power. Start low rather than high: the echo may lie below the noise. At
the start StyXmtr switches RIT, auto RIT and NR off so they do not distort
the measurement. The offset compensation stays as it is: the run measures what
is still missing on top of it. USB becomes USB-D and LSB becomes LSB-D, so the
measuring signal goes out without compressor. When the run is over, StyXmtr sets the
mode, RIT, auto RIT and NR back to what they were.

How close may QTOC get to the middle beacon (10489.750 MHz)? Around it,
10489.655 to 10489.740 MHz and 10489.765 to 10489.845 MHz are free. The whole
window in which the echo can land must lie inside one of them. It reaches 6 kHz
to either side of the signal centre: 5 kHz search range and 1 kHz for half the
signal width with some air. In USB the signal centre lies 1.5 kHz above the VFO.
Below the beacon the VFO may therefore stand at most on 10489.7325 MHz, 17.5 kHz
below it. Above it, QTOC works from 10489.7695 MHz on, 19.5 kHz above. In LSB
the signal centre lies 1.5 kHz below the VFO; then the limits are at most
10489.7355 MHz and at least 10489.7725 MHz. If the VFO is closer to the beacon,
QTOC does not transmit, and the line next to it says where the signal would
reach from and to.

XIT stays on during the measurement. With it you can pull a large transmit
error into the search window: StyXmtr looks for the echo around the VFO
frequency, but the measuring signal goes out shifted by the XIT offset. If your
echo lies 7 kHz too high, for example, set XIT to −2500 Hz. It then lands
4.5 kHz from the VFO frequency, inside the search window. The suggestion
already includes the XIT offset.

While it runs, the line next to the buttons says what is happening. A second
press on **QTOC** aborts, and the transmitter is free at once. PTT,
tune and frequency changes are locked while the calibration runs.

At the end the line shows the measured deviation, the signal-to-noise ratio
C/N0 and the suggested TX offset. StyXmtr applies nothing by itself. Only
**Apply offset** enters the suggestion as the TX offset (Settings, Radio),
and it applies at once. Right after that StyXmtr starts a check run with the new
offset by itself. If the deviation stays at 5 Hz or less, the line turns green
and the transmitter is calibrated. RIT and XIT were set against the old transmit
error, so StyXmtr sets both offsets to 0. Only now, before the control run,
does StyXmtr switch XIT off, because its offset is part of the new TX offset.
RIT and XIT stay off after the control run.

If StyXmtr finds no echo, the line gives the reason and there is no suggestion.
Usually the tune power is too low, the channel is busy or the deviation is more
than 5 kHz. A weak echo need not arrive without errors: StyXmtr compares the
80 bits with what it sent, and 64 hits are enough. A foreign signal hits only
40 on average. The Pluto still has to put out enough power. At one station with
a Pluto and a dish, StyXmtr read the echo reliably between −12 dBm and 0 dBm
output. If a run ends without a result, StyXmtr keeps the received capture in
the folder StyXmtr/QTOC; the last ten stay. They help to trace a fault.

Sometimes QTOC reports, for example: “The transmit frequency wandered during
the measurement (5.8 Hz, 5.0 Hz allowed). Reading discarded, please repeat
QTOC.” The measurement behind it uses the preamble. The preamble is the start of the measuring
signal, a pure carrier for a little over a second. StyXmtr measures its
frequency in each of its four quarters. If the quarters lie more than 5 Hz
apart, the transmitter wandered during the measurement. StyXmtr then does not
trust the result and suggests no offset. The usual cause: a Pluto without an
external clock warms up while transmitting and drifts by a few hertz. At one
station that otherwise measured correctly it was 2.9 Hz. Simply press **QTOC**
once more; a Pluto that is already warm drifts less. With a stable reference,
a GPSDO or an external clock, the drift does not occur at all.

Below **Apply offset** sits **QTOC-Decode**. With the tick set, StyXmtr also
reads the QTOC measuring signals of other stations on the set frequency. It
looks where a signal sent from that frequency would lie, 1500 Hz above (below in
LSB), ±3 kHz wide. When StyXmtr recognises a frame, the callsign appears in
green above the band scope, right over the station's transmit frequency (VFO),
that is 1500 Hz below the centre of the signal (above in LSB), just like the
FreeDV mark and the memory marks. After 5 seconds it disappears again. A click
on it tunes to the frequency the station transmitted from. Your own echo shows
up there as well when you press **QTOC** yourself.

With another station, StyXmtr does not know in advance what the frame contains.
So only a frame with a correct checksum counts here, and the signal has to be a
little stronger than your own echo. StyXmtr looks at the last 8 seconds every
3 seconds, so the callsign appears a few seconds after the frame ends. The tick
is remembered and only works on QO-100. Chapter 16 describes exactly how the
signal is built, so other programs can send and read QTOC too.

### 7.2 Transmit section

![The Transmit section with its three columns.](images/en/rig_tx.png)

The section has three columns. You set the transmit power with **PWR** in the
sidebar, under the heading Transmit (section 4.1).

The first column holds the controls that help your voice cut through. The **Compressor** lifts quiet
syllables and keeps loud ones in check. **Compression** sets its strength,
from 1 to 10. In the second column, **Clipping** also cuts off the highest peaks, from 0 to 10 dB.
With **Envelope clipping**, StyXmtr does not clip the individual samples but
the outline of the signal, and then filters back to your sideband. That makes
your signal louder without distortion landing next to your sideband.

The third column shapes the sound. **TBW** selects the transmit bandwidth:
*WIDE* 100 to 2900 Hz, *MID* 300 to 2700 Hz, *NAR* 500 to 2500 Hz.
**Presence** raises or lowers the treble, from −6 to +10 dB. **High-pass**
cuts low tones below 100 to 300 Hz, such as hum and footfall, or is off.

If you have set up a key under *Settings > CW key*, a fourth column appears on
the right: **CW WPM** sets the keyer speed, from 5 to 60 words per minute.

**ANT TX** sits in the side bar above Mode as soon as your Pluto has two
transmitters (firmware `2r2t`) and transmitting is enabled. You pick *ANT TX1* or *ANT TX2*, and
StyXmtr remembers the choice for each band, separately from the receive
antenna. It only switches while you are not transmitting. If a band change
calls for the other transmitter, StyXmtr switches just before you key next.
The transmitter that is not in use stays fully closed (−89.75 dB). The power
reading is calibrated for TX1; it is worth measuring once whether TX2 puts
out the same. This too needs 2R2T mode.

### 7.3 Audio section

This section is a small mixing desk for your microphone.

On the left is the **Microphone** with a level meter. **+20 dB** helps quiet
microphones, and the **Gain** next to it goes from −20 to +30 dB.

Next to it is the **Equalizer** with a low cut and eleven bands of ±12 dB
each, between microphone and transmitter. You save your settings as a
**preset** under a name, recall them or delete them. The preset *Flat* sets
all bands to 0 dB and cannot be overwritten. The list shows the preset that
applies right now, also after a restart. Change a slider afterwards, and it
shows “– Preset –” again.

The **Low** slider at the left of the equalizer is the low cut, a gentle
rumble filter from 50 to 300 Hz (50 means off). It looks much like
**High-pass** in the Transmit section, but it sits elsewhere. Low works at the
start of the microphone path, before gain and VOX. So footsteps, knocking on
the desk or hum no longer key the VOX, and Monitor and Recording hear the low
cut too. Low belongs to the AF set, so each microphone has its own value. The
high-pass sits later in the transmit chain, before the compressor, and cuts
steeply. For what you transmit it is usually enough on its own: with high-pass
at 150 Hz and TBW *MID* from 300 Hz, a Low below 300 Hz hardly changes the
transmitted signal. The bands from 100 to 280 Hz cut nothing; they only raise
or lower their range.

To the right of the preset list sits **Monitor**. It plays your microphone
on the audio output the way it would go out: after Mic NR, equalizer and gain.
So you can tune the equalizer without going on air. Use headphones, otherwise
the speaker feeds back into the microphone. The AF volume applies to the
monitor as well. It is off after every start.

The **VOX** sits to the right of the equalizer. It switches to transmit by itself when you
speak, so you need no key. **Threshold** sets the level at which that
happens (−70 to 0 dBFS). **Delay** holds the PTT for up to 2 seconds after
the last sound, so it does not drop out in short pauses. **Anti-VOX** keeps
the other station coming out of the speaker from triggering the VOX. For this,
StyXmtr compares what goes into the microphone with what is coming out of the
speaker. The higher you set anti-VOX (0 to 100 %), the more clearly your
voice has to stand out over the receive audio. 0 turns it off.

On the far right are the buttons **RX Mute**, **Roger beep** and **CW ID**. StyXmtr provides all three itself, not the Pluto. **RX Mute** lowers the receiver on QO-100 while you transmit, and **Mute depth** sets by how much: 100 % means silent. On the direct bands the receiver is fully muted while transmitting anyway. **Roger beep** adds a short Quindar tone when you release the PTT, in USB and LSB, and **Beep level** sets its volume, from −60 to 0 dB (default −10 dB). **CW ID** sends your own callsign in Morse instead, as a 650 Hz tone at the speed set under *CW key* as WPM. The callsign comes from *Settings > Radio*; without one the button stays grey. The CW ID has its own **ID level**. The PTT stays keyed until the callsign is out, a good three seconds for six characters at 20 WPM. Press the PTT again before that and StyXmtr stops the CW ID. While the roger beep or CW ID is still going out after you let go, the PTT button reads **PTT Roger-Peep** or **PTT CW-ID**. Afterwards it says **PTT** again. Only one kind applies at a time: switch on **CW ID** and **Roger beep** goes off, and the other way round. Each slider sits below its button. With VOX there is neither a roger beep nor a CW ID.

Everything in this section belongs to the active AF set (section 4.1): +20 dB,
gain, equalizer with low cut and preset, VOX with threshold, delay and anti-VOX,
RX mute with its depth and roger beep and CW ID,
each with its own level. The heading tells you
which set applies, for example *Audio (AF set 1)*. When you switch, StyXmtr
files the values with the old set and fetches those of the new one. A set you
have never used starts with the values that apply right now.

You choose speaker and microphone of both sets under *Settings > Audio*.

### 7.4 Remembered settings

StyXmtr remembers almost everything for the next start: frequency, mode,
receive, transmit, microphone, VOX, equalizer, open sections and the window
position. Only AF Mute, Mic Mute and the tuning aid are off again after a
start. StyXmtr does not remember RADE either: if you quit it in RADE or RADE V2, it starts in USB next time.

### 7.5 Voice-Keyer section

The voice keyer has eight memories, M1 to M8. With **●** you record, for up to
30 seconds, and a second click ends the recording. A click on the memory
transmits it at once. With **Repeat** it plays again and again, with a
**Pause** of 1 to 120 seconds in between. A click while transmitting cancels
it.

The voice keyer records the audio signal exactly as the PC delivers it.
StyXmtr does not process it on the way: neither +20 dB nor gain nor the
equalizer touch the recording. Only when transmitting does it take the
microphone's place and run through the same settings as your voice. So if
you change the equalizer later, the stored recordings sound different too,
without you having to record them again.

The recordings are stored as `m1.wav` to `m8.wav` in the `VoiceKeyer` folder
next to `StyXmtr.ini`, that is `~/StyXmtr/VoiceKeyer`, on Windows
`C:\Users\<name>\StyXmtr\VoiceKeyer`. If you recorded with an older
version, StyXmtr copies those recordings there once on the first start. The
old folder stays as it is.

Each recording is a WAV file: PCM, mono, 16 bit, 16 kHz. In this format you
can also put announcements of your own into the folder, for example from an
audio editor, under the memory's name, so `m3.wav` for M3. StyXmtr shows a
file in any other format as an empty memory and does not play it.

### 7.6 FreeDV section: RADE

RADE is the digital voice mode of FreeDV. A neural network packs your voice
into a data signal and unpacks it again at the receiver. Choose **RADE** or
**RADE V2** and talk as in SSB. Both sides need the same version.

**Note:** FreeDV released RADE V1 and V2 as fixed waveforms in December
2026. StyXmtr uses rade_c 2.0.0, the official C version. StyXmtr has not yet
been checked against the finished FreeDV 3.0, because that program is still to
come.

On receive, the section shows whether RADE is locked, along with frequency
offset and signal-to-noise ratio. RADE needs considerably more power than a
tone to get through reliably.

RADE V2 only locks when the signal is at most about 31 Hz off the expected
frequency. If it is further off, up to about 90 Hz, the section shows *off
tune, VFO up* or *off tune, VFO down*. As delivered, **AFC** helps here, the
button below **RADE V2**: the receiver jumps 60 Hz towards the signal, once, and
usually locks after about two seconds. If that does not work within three
seconds, or when the over ends, it goes back. The VFO and the transmit frequency stay put, and the
offset shown is the real one. The other station therefore still hears you off by
that amount until one of you retunes. Without AFC, turn the VFO the way shown
until RADE locks.
From about 94 Hz off, V2 can lock onto a wrong carrier, and the speech is then
unintelligible. On QO-100 the beacon correction usually keeps the offset well
below that.

RADE V2 also carries the callsign along with the speech, as FreeDV 3.0 does.
StyXmtr sends the callsign set under *Settings > Radio*, or the
registered one if that is empty. A changed callsign applies from the next
connection to the Pluto. Up to eight characters fit into one cycle of about
4.5 s; longer ones such as VE3/KG6AOV/MM need two. A received callsign appears
in a list in the FreeDV section, with time (UTC) and the other station's
frequency, as in Transcription. The newest line is at the bottom, and **Clear**
empties the list. A new line starts for another callsign or a new over. The
callsign also stands above the spectrum on the other station's frequency for
30 seconds, as with QTOC. Clicking it tunes there. RADE V1 carries no callsign.

On QO-100, RADE and RADE V2 take you to the calling frequency 10489.640
MHz, on VFO A and with split off. If you leave the DIGI segment of the band plan
(10489.580 to 10489.650 MHz) in RADE, the mode goes back to USB. Under
*Settings → Radio* you can allow FreeDV on the whole NB transponder. Above the
waterfall, the spot strip shows the marker **FreeDV**. A click on it tunes to
10489.640 MHz and, as delivered, switches RADE V2 on. You can hide the marker
under *Settings > Frequency labels*. If you have deselected RADE and RADE V2
under *Settings > Appearance*, the FreeDV section and its button are gone. The
marker then only tunes.


### 7.7 Recording section

Recording exists in both layouts. The section has two rows: audio on top,
I/Q below.

**● Record** records the receiver as it comes in. Recording starts
at once, a second click stops it. While it runs, the button shows for how
long. The file is named after date and time in UTC and the frequency in kHz,
for example `20261125_143012UTC_10489750kHz.wav`. StyXmtr does not raise
the level, and the volume only acts on the speaker: at 10 % the recording is
as loud as at 100 %.

While you transmit, Record also captures your microphone, exactly as it goes
out: after Mic NR, equalizer, gain and Mic Mute. The voice keyer and Play end
up in the file too. Receiver and microphone are mixed into one track. Over
QO-100 you will therefore hear yourself twice, directly and about a quarter of
a second later from the satellite. In the data modes Record captures only the
receiver, and the I/Q recording never contains the microphone.

**▶ Play** transmits the last recording at once. With **File …** you pick
another WAV or MP3 file instead, which Play then transmits. During playback
the button shows how long it still runs. A second click, the PTT or the VOX
stop it.

Playback takes the same path as the Voice-Keyer. The PTT goes on, and the
file takes the place of the microphone. It runs through the equalizer,
Mic Mute and the settings under Transmit. Only +20 dB and the microphone gain
do not apply, because the file is already at full level. In USB-D, LSB-D,
CW-D and CW-R-D Recording does not transmit, nor while the Voice-Keyer is
transmitting.

You set folder and format under *Settings > Audio* (section 10). Unless you
choose otherwise, the recordings are in the folder `StyXmtr/Aufnahmen` in your
home folder. StyXmtr saves MP3 at 64 kbit/s mono.

**The I/Q row.** Below that, StyXmtr can record the whole spectrum the Pluto
samples, not just the audio. Later you play it back as if it were live. This
is how Data (IQ) Recording works in SDR Console, too.

**● IQ Record** starts the recording, a second click stops it. Next to it you
see the size and the number of parts. The file goes into the same folder as
the audio recordings and is named after date, time in UTC and the centre of
the spectrum, for example `20261125_143012UTC_10489750kHz_IQ.wav`. It has two
channels, I and Q, and becomes RF64 above 4 GB. At 1.344 MS/s, 16 bit takes
about 19 GB per hour. With splitting, the files are named `_001`, `_002` and so
on. If the disk can't keep up, the row reports lost blocks.

**▶ IQ Play** plays the last I/Q recording, **IQ File …** picks another one.
The file then takes the place of the Pluto. Waterfall, demodulation, filters
and S-meter work as if live, and you can tune freely within the recording. IQ
Play joins split recordings by itself. The button shows the remaining time. At
the end, or after a second click, StyXmtr goes back to the Pluto, on the
frequency you had before.

There are a few limits. IQ Play needs the Pluto connected, because it sets the
pace, and the recording must have the same sample rate. While playing back,
StyXmtr doesn't transmit and doesn't record anything new. If the rig runs on
another computer on the network, such as the Pi at the dish, there is no I/Q
row. StyXmtr also plays other WAV files with I and Q if the centre frequency is
in the file name, for example `10489.550MHz` or `10489550kHz`.

### 7.8 HamDRM section: sending and receiving pictures and files

HamDRM is digital SSTV as EasyPal and QSSTV use it. The picture arrives either
exactly as it was sent, or with gaps you can ask for again. There is no noise
in the picture as with analogue SSTV. The section has three columns: Send with,
To send and Current picture. Small files can go this way too.

**Note:** HamDRM is experimental. Sending has been tested over QO-100. A picture, a message and a file
arrived complete via a WebSDR. The exchange with EasyPal and QSSTV has been
tested on the computer. Receiving and requesting segments with a second station
over the air are still to come.

![The HamDRM section. On the left the settings for sending, on the right a picture that is just arriving.](images/en/hamdrm.png)

**Receiving.** Set USB-D. In the digital segment of QO-100, *Mode Follow Bandplan*
(section 5.1) does that for you. USB works too, but switch NR and auto notch off there,
both harm the signal. **REQ Auto** only transmits in USB-D and LSB-D.
**Receive** starts the search. StyXmtr recognises mode, QAM and width by
itself. To the right of the picture a bar shows every segment that is already
there. Callsign, file name and the data of the signal stand in the same frame as
the picture, to its right. If
the other station sends without RS, the picture grows along with it, blurred at
first, then sharp. **Large** shows it in a window of its own.
Once everything has arrived, it says "complete" there and the bar is all
green. With RS this happens before the last segment is in.

**Folder** switches from the picture to the list of received pictures and files. A
click on an entry shows it, another one on Folder goes back without choosing. The
files are in the folder `HamDRM` next to the recordings (section 7.7). A double-click
on the picture opens it. StyXmtr makes the file name from time, frequency and
callsign. Anything that is neither a picture nor a permitted file is discarded. Reception pauses while
you transmit. Receive is on after installation: waiting takes hardly any
computing time, and you miss no transmission. If you
switch it off, it stays off after the next program start. The **Preset** for low-power
computers switches it off as well.

**Sending.** **Add …** puts pictures on the list, those with a tick are sent.
Both lists show a small preview of every picture, for files the extension.
StyXmtr scales the pictures down first and shows in the **Send** button how long the
transmission takes. Send sends one after the other, **Stop** ends it at once.
Whatever has been sent loses its tick, so the next Send does not send it again. If
you set a time under **Repeat**, the ticks stay and the round starts again after that
time, until you press Stop. As delivered, Repeat is set to “Off”. If Receive is on and a picture is just arriving, it waits until that
is over.

While you transmit, a red bar stands at the right edge of the list to send. It is full at the
start and runs empty until everything is out. Next to it you read how much there is to
send, how much has gone out, how long the transmission takes and how much time is left.

To send, StyXmtr needs your callsign from the settings. HamDRM sends in USB-D or
LSB-D. In any other mode **Send** is locked, and
StyXmtr gives the reason below it. Microphone and roger beep stay off. If a picture takes longer
than the PTT timer allows (5 minutes from the factory), StyXmtr does not let
you send it. You choose the frequency yourself; StyXmtr does not limit
HamDRM to a part of the band plan.

| Choice | Effect |
|---|---|
| Mode | A is the fastest, B copes better with multipath, E best |
| QAM | 4 gets through most reliably and works from just under 6 dB S/N. 16 and 64 are faster but need more: 16 from 11 dB, 64 from 16 dB, each in mode A |
| Width | width of the signal, 2.3 or 2.5 kHz |
| RS | error protection across the whole picture. RS1 makes up for up to 12 % lost segments, RS2 25 %, RS3 37 %, RS4 50 %. The transmission takes longer in return |
| Size | longer side of the picture, 320 to 1280 pixels. Smaller pictures stay as they are. At 1280 pixels a picture takes long: a good seven minutes with 4-QAM, which is longer than the PTT timer allows as delivered, a good three minutes with 16-QAM, in mode A with RS1 and *Normal* |
| Quality | *High* looks better and takes longer |

The factory settings are A, 4-QAM and RS1. With these, a typical picture of 320
pixels takes just under a minute.

StyXmtr always sends small pictures without RS, even if RS is selected. EasyPal
often does not show such short transmissions with RS. With RS1 in mode A the limit
is at about 3 kB with 4-QAM, 8 kB with 16-QAM and 12 kB with 64-QAM. If something
is missing, **Resend** helps.

Watch the level. The signal has high peaks and does not tolerate overdriving.
If the section reports that ALC or limiter is acting, reduce the power. On
QO-100 the usual rule applies: no louder than the beacon.

On QO-100, send in USB-D. In LSB-D your signal lies below the frequency you set,
and anyone listening there in USB receives nothing. For mode A with 4-QAM the
other station needs just under 6 dB S/N; over the air a picture arrived complete
at 7 dB. On QO-100 it is best to use 4-QAM: for 64-QAM your signal would have to be
a good 10 dB stronger and would then mostly be above the beacon.

**Monitoring your own transmission.** QO-100 is a duplex satellite, so you can watch
yourself. Tick **Monitor own transmission** and switch Receive on. While you send,
"Current picture" then shows what comes back from the satellite, with segments and
S/N. Use it to set the power: if the S/N is only just enough, give a little more, but
stay below the beacon. None of it is stored. If a picture with gaps was there before,
it is back after the transmission. On other bands the tick has no effect. The S/N is
that of your own station; at the other station it may differ.

**Recommendation.** After a monitored transmission StyXmtr knows how strong you come
back from QO-100. Below "Send with" it suggests the fastest way of sending that still
gets through safely. **Apply** sets Mode, QAM and RS accordingly. Nothing changes by
itself.

| S/N | Recommendation |
|---|---|
| below 8 dB | A, 4-QAM, RS2, the signal is weak |
| 8 to 14 dB | A, 4-QAM, RS1 |
| 14 to 19 dB | A, 16-QAM, RS1 |
| 19 dB and more | A, 64-QAM, RS1 |

This includes 3 dB in reserve. If you change the power or the band, the measurement no
longer counts and StyXmtr asks for a new one. If the other station hears less well than
you do, better go one step down.

**Files.** Besides pictures, **Add …** also takes `.txt`, `.adi`, `.csv`, `.gpx` and
`.pdf`. They go out unchanged, Size and Quality only apply to pictures. Keep an
eye on the duration: even 20 kB take about a minute and a half with A and 4-QAM.

Received files are in the list with their extension and in the folder
`HamDRM/Files`. StyXmtr only stores them and never opens them. A file comes from
somebody else's station, so look closely before you open it. EasyPal and QSSTV
accept all five kinds. EasyPal shows text itself and may open other files at
once with the program set for them.

**Messages.** To the right of the current picture you write short texts, such as "599,
thanks for the picture, 73", up to 200 characters. If the window is too narrow for
that, the messages stand below the three columns. **Send** by the text field sends the text once. Even one sentence takes a good 20 seconds, because
lead-in and header are always the same length. Your own messages are in the list with
your callsign, in dimmed type. The newest is at the top; the scroll bar takes you to
older ones. **Stop** under To send breaks off, the text then stays in the field.

**Sending with Enter.** If you press Enter in the text field, StyXmtr only sends the
message on a free frequency. Free means: for 3 seconds no signal of this mode has
come in and the S/N in the filter is below 3 dB. If the frequency is busy, the text
stays in the field and a note appears below it. StyXmtr does not notice a very weak
signal this way, so listen yourself as well. **Send** always transmits at once.

EasyPal shows your messages, and what goes out there with *Send Text* appears in
StyXmtr. Accented letters arrive correctly. Scripts EasyPal does not know, such as
Cyrillic, are only read by StyXmtr. Received messages are also stored as `.txt` in
`HamDRM/Files`. The list itself is empty after you quit.

**Missing segments.** If your picture has gaps, **REQ Missing** asks the
sending station for them. StyXmtr goes on the air briefly to do so. Until the missing parts arrive, the picture
and the bar stay as they are, with the gaps. The other way round, **Resend** appears when another
station needs segments of one of your pictures, with callsign, number and
duration below it. If several stations ask, StyXmtr combines the requests, so
that one repetition helps them all. Without the tick
**REQ Ack Auto** StyXmtr never sends anything again by itself.

**Several pictures with gaps.** If a station sends several pictures in a row, wait for
the end of the series and then click **REQ Missing** once. StyXmtr asks for all
pictures with gaps one after the other, each of them once, the one heard last first.
This also works when the last picture is complete. The number still open is shown next
to the button. Before every further request StyXmtr waits for the repetition and shows
the countdown, **Stop** cancels it. If no answer comes, it goes on with the next
picture after about 20 seconds. If you change the frequency or the mode, or close the
section, StyXmtr stops asking. With **REQ Auto** all of this happens without a click.
StyXmtr remembers the last eight transfers as long as Receive stays on, and only asks
for pictures of the last hour on the same frequency.

**REQ Auto.** With this box ticked StyXmtr asks for missing segments
without a click. After the end of the transmission it waits 5 to 8 seconds and
shows the countdown, **Stop** cancels it. The wait differs a little each time, so
that several stations do not transmit at once. At most two requests go out for one
picture, the second after about 20 seconds at the earliest if nothing new has come.
If you have changed frequency in the meantime, StyXmtr does not transmit. Do listen to the
frequency all the same: StyXmtr only recognises HamDRM there, not an SSB contact.
Tick the box only while you are at the station. It is off after every program start.

**REQ Ack Auto.** With this box ticked StyXmtr sends requested segments
without a click on **Resend**. It waits until nobody has sent HamDRM for 10 seconds,
so that all stations can ask and one repetition serves them all. The countdown is
shown below **Send**, **Stop** cancels it. StyXmtr repeats at most three times per
picture, after that you decide with **Resend**. This only works with Receive on and
on the frequency the picture went out on. Here too, listen to the frequency, and tick
the box only while you are at the station. It is cleared when you close the HamDRM
section, and it is off after every program start.

**Self-test.** This lets you try out REQ and Resend over QO-100 on your own. Tick
one picture in the list, switch on **Receive**, **Self-test**, **REQ Auto** and
**REQ Ack Auto**, and press **Send**. StyXmtr then treats your transmission like
that of another station and drops a piece of it on purpose while receiving. The
picture itself goes out complete. Afterwards StyXmtr asks for the missing piece,
hears its own request over the satellite and sends the piece again. Without the two
boxes you click **REQ Missing** and **Resend** yourself. It works the same way with
files.

StyXmtr transmits up to three times for this, so listen to the frequency first.
Nothing is stored, not in the list of received pictures either. If StyXmtr hears
another station, the test ends. It only works on QO-100, and the box is cleared when
you close the section and after every program start. The test does not show what
happens when several stations ask at the same time. The test needs duplex: if the
radio is set to *Simplex* (section 3.1), the box is disabled.

**Messages in the self-test.** If you send a message with the self-test on, it
appears twice in the list with your callsign: in dimmed type as it went out, and in
normal type as it came back over the satellite. StyXmtr puts no gap into it.

You can send segments again for the last eight pictures since the program
started. Leave Receive on until the picture is complete: switching it off
discards the segments received so far.

### 7.9 ALT-Modem section: faster, or with less signal

ALT stands for **Adaptive LDPC Transfer**. It is StyXmtr's own mode for pictures,
small files and messages. LDPC is an error protection that satellite television uses
too: the sender adds enough extra information for the receiver to work out disturbed
parts by itself. "Adaptive" means that you choose between six stages, from slow and
safe to fast. What you gain: with the same signal a picture goes out about twice as fast as
with HamDRM. Or you still get through where HamDRM no longer does.

**Note:** The ALT-Modem is experimental, and the other station needs StyXmtr too.
EasyPal and QSSTV do not understand it. Three of the six stages have been tested
over QO-100. At the same power QPSK still arrived complete there when HamDRM already
had gaps. Requesting missing parts and messages worked there in the self-test;
neither has been tested with a second station yet.

The method is open. Chapter 17 describes exactly how the signal is built, so that
other programs can send and read it too.

![The ALT-Modem section. It is laid out like HamDRM, with only four choices on the left.](images/en/alt_modem.png)

The section is laid out like HamDRM (section 7.8) and works the same way:
**Receive**, the list to send, **Folder**, **Large**, **Repeat**, monitoring your own
transmission, **Self-test**, **REQ Missing**, **REQ Auto**, **Resend**, **REQ Ack Auto** and the messages. Here too:
USB or USB-D, NR and auto notch off, and never louder than the beacon.

**Monitor own transmission** shows what comes back from the satellite while you
transmit over QO-100: picture, segments and S/N. This tells you whether your power is
sufficient, and afterwards StyXmtr can recommend a suitable stage.

**Self-test** is for practising when no other station is at hand. Your own
transmission then counts as that of another station, and a piece of every picture and
file is lost on purpose while receiving. The piece is so large that even the spare
blocks cannot replace it. This lets you try out REQ and Resend on your own. Leave the
box off for normal contacts. The steps are in section 7.8.

Only this differs from HamDRM:

* **Mode** replaces Mode, QAM and Width and only applies to your own transmission. For
  reception there is nothing to set, StyXmtr recognises the stage by itself. Every block
  carries its own identifier for this. So the other station may change the stage at any
  time, and you can also join in the middle of a transmission. You then request the
  blocks before that.
* **Reserve** appends extra blocks to the transmission. A block is a piece of the
  picture, 2 to 9 seconds long depending on the stage. Each spare block replaces any one
  block that got lost on the way, for example in a short burst of interference. So a
  picture often arrives complete without anybody having to ask for more. As delivered it
  is 10 %, which is one block for a picture of 12, and two with 20 %. *off* switches the
  reserve off. Messages, parts sent again and, at 10 %, pictures of fewer than five
  blocks go out without a reserve.
* The other station may be up to 320 Hz off your frequency, with HamDRM only 140 Hz.
  Your receive filter has to let the signal through, of course. FIL 0 in USB-D does.
* Reception counts in kB instead of segments. The bar divides the file into
  equal pieces.
* While you transmit, a red bar at the right of the list to send shows how much is left.
  It is full at the start and empty at the end. Next to it you read the amount of data,
  how much has gone out, the duration and the time left, as in the picture below.
* Messages are out quickly: with QPSK 1/2 a short sentence takes a good 2 seconds, a text
  of 200 characters a good 4 seconds. With HamDRM it is about 20 seconds.
* Missing parts go out one stage safer than the picture, all by themselves. The fast
  stage was evidently too fast.
* A picture builds up in two steps: early on you see the whole scene, still blurred.
  Then it turns sharp from top to bottom, strip by strip, in eight strips at 640 ×
  480 pixels. If a part is missing, only the strip it belongs to stays blurred.
* It uses a picture format of its own for this. At 640 pixels it needs about half as much
  data on average as JPEG 2000 with HamDRM. An older version of StyXmtr cannot read these
  pictures, so bring both stations to the same version.
* **REQ Auto** waits only 4 to 7 seconds and **REQ Ack Auto** 9 seconds, because the
  ALT-Modem notices another transmission sooner than HamDRM.
* What you receive is in the folder `ALT-Modem`. StyXmtr stores pictures in its own
  format as PNG, very large ones as JPEG, so that every program can open them.

![A transmission is running. The red bar at the right of the list runs empty, with amounts and times next to it.](images/en/alt_modem_tx.png)

| Mode | Recommended at an S/N | Duration of a picture of 640 × 480 pixels, *Normal* |
|---|---|---|
| BPSK 1/2 | below 2.3 dB | 1:40 min |
| QPSK 1/2 | from 2.3 dB | 0:50 min |
| QPSK 3/4 | from 5.4 dB | 0:35 min |
| 8PSK 2/3 | from 8 dB | 0:25 min |
| 16APSK 2/3 | from 10.3 dB | 0:20 min |
| 16APSK 3/4 | from 12 dB | 0:20 min |

The durations are without a reserve; the 10 % set as delivered usually adds one block to such a picture. They are averages. Depending on the scene it takes half as long, or almost
twice as long. The S/N values include 2 dB in reserve. Below −0.8 dB not even BPSK 1/2 is safe, and only
more power helps. As delivered, QPSK 1/2, 10 % reserve, 640 pixels and *Normal* are set. If you monitor your
own transmission over QO-100, StyXmtr then suggests the right stage, and **Apply**
sets it.

**What the offset in Hz means.** During reception a value such as *+25 Hz* is shown next
to Mode and S/N. The ALT-Modem always transmits around 1550 Hz in the audio. If a signal
arrives at 1575 Hz, StyXmtr shows +25 Hz. In USB, plus means that the other station is
higher than your receive frequency. StyXmtr measures this on the known symbols
contained in every block. The value is therefore renewed with every block read without
errors, and then stays as it is.

It contains everything that puts the two stations apart: the transmit frequency of the
other station, your own receive frequency including RIT, and whatever LNB drift the beacon
correction leaves over. The offset does not tell you which of the two is off. You need not
retune: up to ±320 Hz the receiver corrects it by itself.

If you monitor your own transmission over QO-100, the other station drops out. With RIT
and XIT off and the beacon locked, you essentially see your own transmit error. You can
measure and calibrate it precisely with **QTOC** (section 7.1).

## 8. QO-100: beacon and multimedia beacon

### 8.1 Beacon sync section

The LNB on your dish wanders with temperature, sometimes by several kHz.
Without a remedy, every station would slowly drift through the waterfall.
StyXmtr therefore searches for the transponder's beacons after opening and
follows the middle beacon. It measures how far the beacon is from its nominal
frequency of 10489.750 MHz and removes that offset on receive, like a satnav
that keeps checking its position against a lighthouse.

Besides the drift of the LNB's local oscillator (LO), there are other frequency
deviations that arise along the transmission path. StyXmtr compensates for them
in the same way:

* **Ageing of the OCXO in the satellite transponder:** it shifts the frequency by
  about -170 Hz (as of 12/2026) from the nominal value of 8089.50 MHz.
* **Doppler shift:** the satellite moves slowly around its nominal position. This
  adds about ±30 Hz, with a period of one sidereal day.

*Source: Hans J. Hartfuss - DL2MDQ*

On the left you see the **Middle beacon** in spectrum and waterfall. If the
search is off, click on the beacon. It is then *pinned*, and **Auto** releases
it again. StyXmtr remembers this for each radio separately. **Decode** opens the
beacon text (section 8.2). In the middle, **Offset** shows the measured
deviation over the last 5, 15 or 60 minutes.

On the right is the **State**: *searching*, *locked* or *lost, holding*. Below
it follow offset, drift in Hz per minute, carrier margin, quality and the
number of measurements. If *Fine tracking* says "locked", a control loop also
holds the frequency even more precisely, like cruise control that evens out
small slopes by itself.

The search only covers ±600 kHz. If your LNB has an oscillator other than
9750 MHz, enter it under *Settings > Radio*.

### 8.2 Beacon text

The middle beacon sends lines of text in PSK. The window shows them block by
block with the time, read uncoded or with error correction. Without a locked
beacon there is no text.

### 8.3 MM beacon section

AMSAT-DL's multimedia beacon transmits just below the upper CW beacon. It
carries the DX cluster, the spectra of both transponders and AMSAT bulletins.
StyXmtr always reads it along while the Pluto is on QO-100, no matter where
the VFO is.

The section shows the reception (*receiving*, *too weak*, *searching*), the
reception quality over time and the files coming in. The quality is called
MER. Picture a dartboard: the tighter the received points sit around the
centre, the higher the value. Below about 11 dB, only some of the frames get
through. A file is complete only once all its pieces are there. Missing ones
come with the next pass.

**DX spots** opens a window with the spots from the beacon, newest at the
top. The spots also appear above the waterfall. **History** shows all stored
files, including those from earlier sessions, and *Show* opens a single one.
StyXmtr stores finished files in the `mmbeacon` folder of the data folder.


## 9. Working with other programs

### 9.1 WSJT-X and FreeDV

So that WSJT-X or FreeDV can control StyXmtr, StyXmtr speaks the protocol of
Hamlib's `rigctld`. It is a kind of common language that almost all radio
programs understand. Turn the output on under *Settings > Interfaces*, or
start with `--rigctld`. In WSJT-X you then set:

* Rig: *Hamlib NET rigctl*, address `127.0.0.1:4532`
* PTT: *CAT*
* Mode: *Data/Pkt*
* Split: *None*

You route the audio through a virtual cable (VB-Cable, for example). That is a
sound card that only exists inside the computer: whatever one program plays
into it, the other one hears. *Settings > Audio* has its own data path for
this: *Output to the data program* and *Input from the data program*. As soon
as you choose USB-D or LSB-D, StyXmtr uses these cables instead of speaker
and microphone, and switches back when you change mode again. Choose the same
cables in WSJT-X.

If you need no cable, for example because WSJT-X takes the audio over TCI or
because you use HamDRM, choose **no cable**. StyXmtr then opens no sound card.
Recording, HamDRM, ALT-Modem and TCI still get the audio. With the input on *no
cable* the PTT button stays locked, because no audio would arrive. Over TCI,
HamDRM and ALT-Modem you can still transmit. The CW data path offers the same
choice (section 9.6).

The audio passes through unchanged: without +20 dB, equalizer, gain, Mic
Mute, AF, AF Mute, VOX, compressor and high-pass. The other controls of AF
set 1 and AF set 2 have no effect here either. A fixed level applies instead:
below the output and below the input there is a **Level** field in dB, from
−30 to +12 dB, 0 dB by default. So you set the level for WSJT-X there, not
with the volume.

So that you can see this at once, these buttons and sliders are dimmed and
locked in the data modes, and so is the voice keyer. Their settings are kept
and apply again as soon as you choose USB, for example. PWR, ALC and the PTT
timer still work. Section 9.8 shows the whole signal path for receive and transmit.

On QO-100 the receive audio in USB-D and LSB-D arrives 0.15 s later than in USB
and LSB. StyXmtr waits that long until the beacon correction for that very
moment is available. This removes almost all of the LNB's jitter, and HamDRM
gets through with less S/N. In WSJT-X the *DT* value rises by about 0.15 s,
which does not affect decoding.

When you switch to USB-D or LSB-D, StyXmtr turns off RIT, XIT and the squelch
(SQL). You can turn RIT and XIT back on afterwards if you need them.

If the data path stays on "same as speaker" and "same as
microphone", the data also runs through speaker and microphone.

WSJT-X keys via the same path as the PTT. With `--no-tx` it cannot transmit
either.

**Without a virtual cable: TCI.** WSJT-X from version 3 on and some other
programs also speak TCI. It carries control, receive audio and transmit audio in
a single connection, so you need no virtual cable. Turn on the **TCI server**
under *Settings > Interfaces*, or start with `--tci`. In WSJT-X you set:

* Rig: *TCI Client RX1*, address `127.0.0.1:50001`
* PTT: *CAT*
* Mode: *Data/Pkt*
* Split: *None*
* turn on *Use TCI Audio*, then restart WSJT-X

You can change the port next to the switch if another program already uses it.
The volume, AF Mute and the levels under *Audio* do not affect the audio over
TCI. While a program transmits over TCI, the microphone and the data input stay
silent. You set the transmit power with PWR as usual, or with the *Pwr* slider
in WSJT-X.

The audio over TCI has two levels of its own below the port: **RX level** for
the audio to the program and **TX level** for the audio from the program. Both
range from −30 to +12 dB and are 0 dB by default. They apply at once and in
every mode. Use the RX level to set the level meter in WSJT-X. A lower TX level
also lowers the transmit power. StyXmtr limits anything above full scale. A
limited transmit signal is distorted, gets wide and disturbs the neighbors. So
raise the TX level above 0 dB only if the program delivers too little. The hint
next to the fields then appears in the warning color.

StyXmtr goes back to receive when the program loses the connection, when it
delivers no audio for three seconds, or when you press the PTT button. The
server can only be reached on the same computer. It does not carry spots or CW.
For audio to arrive, StyXmtr itself must be able to open a speaker or output.

**Controls and readings over TCI.** A program can also use TCI to set the filter
width, the volume, AF Mute, NR, Auto Notch, squelch and HW AGC, and to turn on TX
Tune. In return it gets the S-meter, the transmit power and the transmit
frequency. A few values differ from what you might expect:

* 0 dB volume in the program is 100 % on the *AF* slider. Only StyXmtr itself can
  go louder.
* With an SSB filter the program moves only the outer edge; the inner one stays
  with the selected filter.
* `AGC_GAIN` is the **RF gain** of 0 to 70 dB in StyXmtr. It only works with *HW AGC
  Off*. While the HW AGC is running, the Pluto sets the gain itself and StyXmtr
  reports no value to the program.
* The S-meter comes in dBm, with S9 at −93 dBm. On QO-100 the beacon counts as S9,
  so there the value is a comparison with the beacon.
* The transmit power is that at the output of the Pluto, before your power
  amplifier, and shows the peak. StyXmtr does not measure SWR and reports 0.
* On QO-100 StyXmtr reports the transmit frequency as in the VFO, in the downlink.

When a program turns on TX Tune, StyXmtr transmits the selected tune signal. If
the connection breaks, TX Tune turns off at once.

**Split over TCI.** A program sees both VFOs, can tune both and turn split on and
off. For the program, channel 0 is always the VFO you hear and channel 1 the other
one, even while you are receiving on VFO B. In WSJT-X this makes *Split: Rig*
possible; *None* still works as before.

While transmitting in split, the transmit frequency stays put, even if a program
wants to change it. When a program has turned split on and then disconnects,
StyXmtr turns split off again. Split that you turned on yourself stays on. Some
programs do turn split off when they connect, WSJT-X for example. This does not
let you hear both VFOs at the same time. If the service on the bridge is older,
programs cannot turn split on.

**I/Q data over TCI.** Skimmers and panorama programs do not need the audio but a
whole section of the band. They fetch it as an I/Q stream over the same port, and
there is nothing else to turn on in StyXmtr. You set the width of the section in
the program: 48, 96, 192 or 384 kHz. The narrowband transponder is 500 kHz wide,
so even at 384 kHz you see only part of it.

At the start the section is centered on the receive frequency. When you then turn
the VFO, the section stays where it is. It only follows once you are more than
40 % of the set width away from the center, so about 77 kHz at 192 kHz. With
several programs running, the one with the narrowest section counts. The beacon
correction applies to the I/Q data as well. Volume, filters, noise reduction and
the levels for TCI do not affect it.

If StyXmtr works over the network, the I/Q data comes from the service. At
384 kHz that is a good 12 Mbit/s on top, so over WLAN you had better choose a
smaller width. The service must be as new as the program for this; an older one
delivers no I/Q.

### 9.2 LogRunner on the same Pluto

Under *Settings > Interfaces* you turn on **Share rig with LogRunner**.
StyXmtr then opens its port 52100. In LogRunner's TRX control you choose the
Pluto, "PlutoTRX runs" on the network, the address `127.0.0.1:52100` and
the key that StyXmtr shows next to it.

Both then see the same waterfall and hear the same receiver. The PTT belongs
to whoever keyed last. Whoever lets go or ends the connection takes nothing
away from the other. If LogRunner leaves, StyXmtr keeps running.


### 9.3 Control surfaces and your own programs

The same rigctld output reaches almost everything StyXmtr offers as a slider,
choice or button. It is meant for control surfaces such as the Logitech MX
Creative Console or a Loupedeck, and just as well for your own scripts.

Where Hamlib has a name, StyXmtr uses that name with Hamlib's units. `L AF 0.5`
puts the volume in the middle of the slider, which is 100 %. `U ANF 1` turns on
the auto-notch. Other programs that speak Hamlib benefit from this too.
Anything Hamlib has no name for gets its own name and uses the units of the
window: `L FILTER_WIDTH 1800` sets the filter width to 1800 Hz,
`L SCOPE_SPAN s25` the span to ±25 kHz and `L SCOPE_ZOOM 4x` the zoom in FIX
mode to four times.

The main commands:

* `L`/`l` for levels and choices, `U`/`u` for switches. `l ?` and `U ?` list
  the names.
* `J`/`j` and `Z`/`z` for the RIT and XIT offset, `N`/`n` for the tuning step.
* `V VFOA` or `V VFOB`, `S 1` for split, `G` for A = B, A ⇄ B, band change and
  one step up or down.
* `E 3` followed by `G TO_VFO` recalls memory key 3, `G MEM_STORE` stores
  frequency and mode there. `\get_memories` reports which keys hold a
  frequency.
* `\send_voice_mem 2` plays M2 of the voice keyer, `\stop_voice_mem` stops it,
  `\rec_voice_mem 2` records.
* `\set_ptt_lease 1000` turns on a dead-man timer for this connection: whoever
  keyed has to report with `\ptt_alive`, or StyXmtr lets go after one second.
  A PTT key on a control surface cannot get stuck that way.
* `\dump_controls` returns the complete list with value ranges. A control
  surface can build its keys from it.

All names, units and ranges are in `docs/RIGCTLD.md`.

Transmitting stays behind the same lock as the PTT. With `--no-tx` StyXmtr
also refuses power, TX tune and playing the voice keyer. Unlike the PTT, TX
tune and the voice keyer keep running when the connection ends. That way a
script can start a memory and log off right away. TX tune stops after 90
seconds at the latest, the voice keyer at the end of the recording. With
*Repeat* it runs until you stop it.


### 9.4 MIDI controllers

A MIDI controller with encoders, buttons and faders runs StyXmtr as well as
the mouse does, and it need not cost much. StyXmtr accepts any controller.
You show it once which control should do what, and it remembers. For two
common devices a ready-made assignment is included.

Under *Settings > MIDI* you first choose the **Input**. If the device is
plugged in, StyXmtr opens it at once. Plug it in later and StyXmtr notices
within half a second. Next to it, **Last** shows the latest message from the
device, for example "CC 1, channel 1, value 65". That tells you right away
whether the controller sends anything, and what.

![Settings, MIDI page.](images/en/settings_midi.png)

**Learning.** Under *New assignment* choose a function, press *Learn*, then
move the control or press the button. Turn an encoder a few detents to the
right. That is how StyXmtr finds out how it counts. While learning, nothing
goes to the Pluto, not even from a PTT button. If the control was already
assigned, it moves to the new function.

Below are all assignments with their **type**: *Button*, *Fader/knob
(absolute)* or encoder. Manufacturers count an encoder detent in three ways.
The list names them after the values for one detent to the right and to the
left: *Encoder 1/127*, *Encoder 65/63* and *Encoder 1/65*. The first and the
third look the same when turned to the right. If an encoder goes the wrong
way when turned left, change the type here. *Remove* deletes an assignment.
Everything applies at once and stays after a restart.

**What the functions do.** Most of them match a slider, a choice or a button
in the window. An encoder changes a level step by step, a fader across the
whole range, and a button on a choice moves on by one. Some behave as on the
dialpad of the Logitech console:

* **VFO-DYN** tunes 1 Hz per detent when you turn slowly, and 10 Hz, 100 Hz
  or 1 kHz when you turn faster. Turn back or pause briefly and it is 1 Hz
  again at once. The underline in the frequency display sits on 1 Hz.
* **VFO (own step)** tunes one step per detent. You choose the step with
  *VFO STEP UP* and *VFO STEP DOWN* or with the buttons *Step 1 Hz* to
  *Step 100 MHz*.
* An **absolute control on the VFO** works too, for devices without
  encoders. Every change then counts as a detent. It stops at its ends,
  though.
* Held down, these **repeat**: *Step up* and *Step down* every 0.1 s, the
  volume in 5 % steps every 0.15 s, *Memory up* and *down* and *VFO STEP*
  every 0.4 s, *Band up* and *down* every 0.5 s.
* **AF set 1** and **AF set 2** switch speaker and microphone (section 4.1). The
  key of the active set lights up if the device has LEDs.
* **Memory 1 to 10**: a short press recalls the memory. Hold it for half a
  second and StyXmtr stores frequency, mode, filter, NR and SQL there.
* **Voice keyer M1 to M8**: a short press plays the memory. Hold it for half
  a second and recording starts. The next press on the same button ends it.
* **MR1 to MR8 on/off**: a short press switches the memory receiver. Hold it for
  half a second and it stores the VFO, as in the window. **MR1 to MR8 audio on/off**
  keeps its audio in the speaker; the next press lets go. That works only while
  the receiver is on. *MR1 > VFO* works like the button
  MR > VFO in the window (section 6.4).
* **Roger beep**, **CW ID** and **QTOC-Decode** switch on and off. *Send QTOC*
  starts the measurement or aborts it, *QTOC Apply* takes over the value.
* **PTT (hold)** transmits only while the button is down, for no longer in a row than the PTT timer allows (5 minutes from the factory,
  section 10). If someone pulls the cable, StyXmtr releases the PTT at once.
  With `--no-tx` StyXmtr does not transmit over MIDI either.
* **PTT (latch)** transmits on the first press and receives on the second,
  like the PTT button in StyXmtr. If StyXmtr is already transmitting, for
  example from that button, a press goes back to receive. The PTT timer applies here too. If it is set to 0, StyXmtr transmits without a time limit. If someone pulls the cable,
  StyXmtr receives at once.

**LEDs and LED rings.** Choose the device once more under **Output**, and the
controller shows what applies. Buttons light up for switches that are on, the
current mode, VFO A or B, the memory in use, the chosen step and beacon
automatic. Voice keyer, tune and PTT light up while transmitting or
recording. LED rings and motor faders follow the level, even when you change
it with the mouse. A control you are turning is left alone for a third of a
second. By default StyXmtr switches an LED on with the value 127. If a device
needs a different value, its template says so. StyXmtr does not set colours.

**Templates.** Under **Template** choose a ready-made assignment and press
*Apply*. It replaces the whole assignment so far. Afterwards you change it as
usual. If nothing is assigned yet, StyXmtr picks the matching template by
itself when you plug the device in, going by its name.

Two templates are included. We derived them from the manufacturers' factory
settings and have not yet tried them on a real device. That is why their
names end in "(ungeprüft)", German for unchecked.

* **Behringer X-Touch Mini**: in standard mode on channel 11. Its encoders
  send absolute values out of the box. For tuning, set them to relative in
  the X-Touch Editor and then change the type in StyXmtr.
* **Korg nanoKONTROL2**: in CC mode on channel 1. The LEDs follow StyXmtr
  only once the LED mode is set to *External* in the Korg Kontrol Editor.

You can keep your own assignment as a template: enter a name, press *Save*.
It is then a JSON file in the `MIDI` folder next to `StyXmtr.ini`, that is
`~/StyXmtr/MIDI`. From there you can pass it on. If your own template has the
name of an included one, yours applies. The file format is described in
`docs/RIGCTLD.md`.

Without a controller you can try all this with a virtual MIDI cable, such as
loopMIDI on Windows or the IAC bus on the Mac, and an on-screen keyboard
like VMPK.


### 9.5 Logitech MX Creative Console

The keypad and the dialpad of the Logitech MX Creative Console run StyXmtr in
two ways. You choose which one:

* **Directly in StyXmtr**, without any Logitech software. This works on the
  Raspberry Pi, on Windows and on macOS. You assign the controls in the
  *Console* page of the settings (section 9.5.1).
* **Through Logi Options+ and the StyXmtr plugin**, on Windows and macOS
  (section 9.5.2). This is the way for the Loupedeck CT and Live.

Both at once does not work. Every turn of the knob would arrive twice, once
through the plugin and once through StyXmtr.

#### 9.5.1 Directly in StyXmtr

The keypad hangs on its USB cable. Pair the dialpad once in the Bluetooth
settings of the system; after that StyXmtr finds it by itself. On the Pi the
installation script sets up the rights it needs (section 2.3).

Under *Settings > Console* tick **Use the MX Creative Console directly,
without Logi Options+**. On the Pi it is ticked from the start, on Windows and
macOS it is not. Below it you see whether the keypad and the dialpad are
connected and what you last pressed or turned.

![Settings, Console page.](images/en/settings_console.png)

The picture shows both devices from above, the way they lie in front of you.
The nine display keys carry the same images as on the keypad. Assigning works
like this:

1. Click a key, the large knob, the roller or one of the four dialpad keys in
   the picture. Or press or turn it on the device: it lights up yellow in the
   picture for a moment and is selected. Below it you read which control it
   is and what it does right now.
2. Choose the function. The menu is sorted into groups such as *VFO*,
   *Receive*, *Transmit* or *Mode*. Each group opens to the right. For the
   knob and the roller it only offers turning functions, for keys only key
   functions.
3. Press **Assign**. Or press **Learn** and then the key or knob on the
   device that should get the function. If the control does not suit the
   function, StyXmtr says so and keeps waiting.

"– free –" clears a control again.

**Pages**: The display keys have up to eight pages. The two small keys at the
bottom left of the keypad turn the page, and so do the arrows in the picture
and the **Page** list. The last page in the list is always empty: whatever you
assign there becomes a new page. The dialpad stays the same on every page.

**Templates**: *StyXmtr default* is ready from the start. The large knob tunes
with VFO-DYN, the roller with its own step. The display keys hold memories,
NR, A/B, bands and volume, page 2 holds Mode, Filter, HW AGC and the fixed steps.
Store your own layout under a name; it goes into the folder `StyXmtr/Console`
next to `StyXmtr.ini`. **Apply** replaces the whole layout with the chosen
template.

The keys behave as with the plugin (section 9.5.2):

* **Memory**: a short press recalls, holding for half a second stores
  frequency, mode, filter, NR and SQL there.
* **Voice keyer M1 to M8**: a short press plays, holding records.
* **RIT and XIT**: a short press switches, holding sets the offset to 0.
* **MR1 to MR8**: the *on/off* key shows the frequency and lights up while the
  memory receiver is on. Holding it for half a second stores the VFO. The
  *audio on/off* key shows ON or OFF.
* **PTT (hold)** transmits while the key is down. **PTT (latch)** transmits on
  the first press and receives on the second. Both go back to receive with the PTT timer at the latest (section 10).
* Switches light up orange while they are on, transmit and tune red.

**VFO-DYN** on the large knob tunes in steps from 1 Hz to 1 kHz depending on
how fast you turn, as in the plugin: slowly 1, 2, 5 or 10 Hz, faster 25, 50
and 250 Hz, cranking 500 Hz and 1 kHz. Let go, and the step falls back stage
by stage to 1 Hz. Turn back, and 1 Hz applies at once.

**Logi Options+ on the same computer**: While Options+ runs, StyXmtr leaves
the console alone and shows a note on the page. Options+ keeps running in the
background even when its window is closed. You then have two choices:

* **Stop Options+**: The button in the note ends the Options+ services, and
  StyXmtr takes over at once. This also turns off the StyXmtr plugin in
  Options+. After the computer restarts, Options+ runs again and StyXmtr hands
  the console back.
* **Stay with Options+**: Untick the box and work with the plugin as in
  section 9.5.2.

#### 9.5.2 Through Logi Options+ and the plugin

With a plugin you run StyXmtr from the keypad and the dialpad of the Logitech
MX Creative Console, and from a Loupedeck CT or Live too. This works on
Windows and macOS. It does not work on the Raspberry Pi, because Logitech
does not offer its software there. Leave the box under *Settings > Console*
unticked for this.

You need three things:

1. **Logi Options+** from Logitech. You set up the console with it anyway,
   and it brings the Logi Plugin Service, which loads plugins.
2. **The plugin** `StyXmtr_<version>.lplug4` from the StyXmtr release.
   Double-click the file and Logi Options+ installs it after asking. A newer
   plugin installs the same way, over the old one.
3. **The rigctld output** in StyXmtr, under *Settings > Interfaces*. The
   plugin talks to StyXmtr through it, on the same computer at
   `127.0.0.1:4532`.

In Logi Options+ choose the console and then the StyXmtr plugin. The actions
are grouped, for example *VFO*, *Receive*, *Transmit*, *Audio*, *Scope*,
*Memory* and *Voice keyer*. Drag them onto keys and dials. If StyXmtr is not
running or the output is off, the keys stay grey and the dials read "offline".

**On a dial** go *VFO*, *VFO-DYN*, the levels such as *Volume*, *Squelch* or
*Power*, and the choices such as *Mode*, *Band* or *Filter*. *VFO* and
*VFO-DYN* behave as described in section 9.4: *VFO* with a step of its own,
pressing the dial changes the step, *VFO-DYN* from 1 Hz to 1 kHz by turning
speed. On a level, pressing the dial toggles the matching switch, for example
*Volume* the AF mute and *NR level* the noise reduction.

**On a key** go:

* the switches, for example *NR (switch)* or *Split (switch)*. They light
  orange while on, *TX tune* red.
* the choices marked *(next)*, for example *Mode (next)*. Each press takes the
  next value, and the key shows it.
* buttons such as *VFO A*, *A = B*, *Band up*, *USB*, *VFO STEP UP* or *Beacon
  auto*. The current mode, the VFO and the chosen step light up.
* **Memory 1 to 10**: a key that holds a frequency shows "M1" and the
  frequency below, as above the waterfall. A short press recalls, holding for
  half a second stores frequency and mode there.
* **Voice keyer M1 to M8**: a short press plays, holding for half a second
  starts recording, the next press ends it. Red while transmitting or
  recording.
* *AF-Set 1* and *AF-Set 2* in the group *Audio* switch speaker and microphone
  and light up orange while their set applies. They need plugin 0.49.
* *AF UP* and *AF DOWN* for the volume in 5 % steps, *TX Tune sine*,
  *two-tone* and *pulse* for tune with a fixed signal (press again to stop).
* **PTT (hold, key)**: transmits only while the key is down. If the release
  gets lost, StyXmtr drops the PTT by itself after one second without a sign
  of life, also when the connection breaks, and after 120 seconds at the
  latest. The plugin brings this limit itself. If the PTT timer from section 10 is shorter, it applies.
* **PTT (latch, key)**: the first press transmits, the second receives. If
  StyXmtr is already transmitting, a press goes back to receive. Instead of the 120 seconds, the PTT timer applies (section 10). If the
  plugin or Options+ goes away, StyXmtr receives after one second without a
  sign of life. This needs the plugin 0.32 or later.

Held keys repeat as on a MIDI controller: step up and down, volume, memory up
and down, step size and band.

### 9.6 CW programs and CW decoders

If you send your CW from a program of its own, such as MorseKeyer, or let a
decoder read along, use the modes **CW-D** and **CW-R-D**. They sit in the
**Mode** list next to CW and CW-R.

Reception works as in CW and CW-R: CW-D listens on the upper side, CW-R-D on
the lower side. The audio goes to the program unprocessed, as in USB-D, so
without noise reduction, equalizer and AF Mute. Here too a fixed level
replaces the volume, with its own **Level** fields below output and input in
the *CW data* part, 0 dB by default. The controls of the AF sets have no
effect. When you switch to CW-D or CW-R-D, StyXmtr turns off RIT, XIT and
SQL. You can turn RIT and XIT back on afterwards. Section 9.8 lists everything
else that is different.

StyXmtr transmits the tone the program delivers and shifts the transmit
frequency by the CW pitch. If the program generates its tone at the same pitch
as StyXmtr, the carrier sits exactly on the displayed frequency. This uses the
normal transmit path, so CW works on QO-100 as well. You key the PTT as in
USB-D, with the PTT button or via rigctld (section 9.3). VOX does not key in
these modes.

Choose the sound cards under *Settings > Audio* in the *CW data* part:
*Output to the CW program* and *Input from the CW program*. They are separate
from the data path for USB-D and LSB-D, so WSJT-X and the CW program each get
their own virtual cable. If the fields stay on "same as speaker" and "same as
microphone", CW-D runs over speaker and microphone.

Via rigctld StyXmtr reports CW-D as `CW` and CW-R-D as `CWR`. If a program
switches to `CW` via rigctld, StyXmtr ends up in plain CW.

Just to read along you do not need a separate program: StyXmtr has a CW decoder
built in, see section 5.9.

### 9.7 Logbook with Log4OM

StyXmtr keeps no logbook. A logging program such as Log4OM 2 does that. It
reads frequency and mode over the same rigctld output as WSJT-X. Every QSO
you enter in Log4OM then gets frequency, band and mode from StyXmtr, with
nothing to type.

In StyXmtr, turn on the rigctld output under *Settings > Interfaces*
(section 9.1). In Log4OM:

1. Open *Settings > Program configuration > CAT Interface*.
2. Choose **Hamlib** as the interface and tick **Auto start CAT**.
3. Save with *Save and apply*.
4. Open *Connect > CAT > Show CAT interface*. Choose **NET rigctl** as the
   radio, enter `127.0.0.1:4532` as the address and connect.

When the green CAT light at the bottom of Log4OM is on and the frequency from
StyXmtr shows at the top, the link is up. Turn the VFO in StyXmtr and Log4OM
follows.

Log4OM and WSJT-X may use the rigctld output at the same time. StyXmtr serves
each program over its own connection.

Two things are worth knowing. The output listens on this computer only, so
Log4OM has to run on the same PC as StyXmtr. And Log4OM may start its own
rigctld for Hamlib. If that already takes port 4532, StyXmtr reports the port
as busy, or Log4OM finds no radio. Then start StyXmtr with
`--rigctld-port 4533` and enter `127.0.0.1:4533` in Log4OM.


### 9.8 What is different in USB-D, LSB-D, CW-D and CW-R-D

In USB, LSB and CW, StyXmtr prepares the audio for your ear and your voice. A
decoder needs the opposite. It evaluates exactly those fine details that noise
reduction or a compressor changes. In the four modes with the **D**, StyXmtr
therefore clears everything out of the way that only serves speech. Sideband and
frequency are the same as in USB, LSB, CW and CW-R.

#### Receive: from the Pluto to the program

| Stage | USB, LSB, CW, CW-R | USB-D, LSB-D | CW-D, CW-R-D |
|---|---|---|---|
| HW AGC of the Pluto | as set | off when you switch | off when you switch |
| Filter | as set | FIL 0 when you switch, 100 to 3600 Hz | FIL 0 when you switch, 500 Hz around the CW pitch |
| Beacon correction on QO-100 | immediate | time-aligned, the audio arrives 0.15 s later | immediate |
| Auto notch | in USB and LSB | no effect | no effect |
| DSP AGC | as set, with Auto medium, CW has its own times | Auto when you switch, slow | Auto when you switch, slow |
| NR | as set | no effect | no effect |
| Squelch | as set | off when you switch | off when you switch |
| Volume | *AF* slider | fixed level *Data* | fixed level *CW data* |
| AF Mute, RX Mute | work | no effect | no effect |

**HW AGC:** With *HW AGC Off* the fixed **RF gain** from the Receive section applies. A
strong signal somewhere in the band then does not push down the whole
reception. Behind the filter, the **DSP AGC** in StyXmtr still runs. It keeps
the audio in the range the sound card handles well, and after a strong signal
it takes its time before turning up again. It makes all signals in the filter
louder or quieter together, so the distance between them stays the same.
If you want no control at all, set it to *DSP AGC Off* after switching (section 5.5).

**Filter:** In USB-D and LSB-D it is wide enough for the program to see the
whole usual audio range at once. In CW-D and CW-R-D it stays narrow. With the
default CW pitch of 600 Hz, the program hears from 350 to 850 Hz.

**Beacon correction:** Section 9.1 explains why USB-D and LSB-D wait 0.15 s. In
CW-D and CW-R-D there is no such wait.

**RX Mute:** On QO-100 the program gets the reception even while you transmit.
So it hears your own signal via the satellite. On the direct bands the
reception is silent during transmit, as always.

You can change by hand afterwards whatever StyXmtr sets when you switch, for
example choose a narrower filter or turn on the HW AGC. When you switch back, your
previous values for HW AGC, DSP AGC, filter, NR, auto notch, squelch and AF apply again.
StyXmtr does not remember what you changed there in the data mode. If you only
switch from one D mode to another, everything stays as it is.

**Via TCI** the two TCI levels from section 9.1 apply instead of the *Level*
fields.

#### Transmit: from the program to the Pluto

| Stage | USB, LSB | USB-D, LSB-D, CW-D, CW-R-D |
|---|---|---|
| Source | microphone, voice keyer, Recording | input from the program |
| Mic NR, +20 dB, equalizer, MIC, Mic Mute | as set | no effect |
| VOX | as set | does not key |
| Level | *MIC* slider | fixed level below the input |
| High-pass, presence, compressor, clipping | as set | off |
| Transmit bandwidth | *TBW* | always 100 to 2800 Hz |
| ALC and limiter | work | work |
| Roger beep, CW ID | as set | not transmitted |
| PWR, PTT timer | work | work |

**Transmit bandwidth:** In USB-D and LSB-D, receive goes up to 3600 Hz but
transmit only up to 2800 Hz. In the program you therefore also see signals whose
audio frequency you cannot answer on. Place your transmit tone between about 200
and 2700 Hz. If the other station is higher, retune the VFO.

**ALC and limiter** protect the transmitter from overdrive. With data they
should have as little to do as possible, because every intervention distorts the
signal, and an overdriven signal becomes wide. If the **ALC** meter moves while
you transmit, the audio is too loud. Then turn down the level in the program or
the **Level** field below the input. Even without ALC action, stay a little below
full scale. Keep in mind that quieter audio also lowers the transmit power,
because PWR refers to full level.

**Other sounds:** Whatever arrives at the input goes on the air. So use a virtual
cable of its own, otherwise the sounds of Windows or a browser end up on the band
too.

#### The transmit frequency in CW-D and CW-R-D

In USB-D and LSB-D the displayed frequency is the suppressed carrier. A tone of
1500 Hz lies 1500 Hz above it in USB-D and 1500 Hz below it in LSB-D.

In CW-D and CW-R-D, StyXmtr shows the frequency your carrier is on. To do this it
shifts receive and transmit by the CW pitch, 600 Hz by default. If your CW
program also delivers 600 Hz, it fits exactly. With 700 Hz you are 100 Hz off:
above the displayed frequency in CW-D, below it in CW-R-D.

Here too, it is the tone that is transmitted. In CW on the direct bands StyXmtr
keys a carrier itself, with soft edges and a PTT hang time of 0.8 s. In CW-D and
CW-R-D, speed and edges come from the program, and you or the program switch the
PTT.

#### If the program decodes badly

* If it shows too much or too little level, adjust the **Level** field below the
  output. The *AF* slider has no effect here.
* Stay at 0 dB or below there if you can. Above that a limiter may step in, and
  it mixes the signals with each other.
* If you have narrowed the filter, the program misses the signals outside it.
  Choose FIL 0 again.
* Check that noise reduction and sound effects are also off in the program and in
  the computer's sound settings. StyXmtr has no influence on those.

### 9.9 Analog SSTV with QSSTV

For digital pictures HamDRM is already built in (section 7.8). Analog SSTV
pictures you send and receive with a separate program, QSSTV for example. As
with WSJT-X, control runs over the rigctld output and the audio over virtual
cables. The names below are those of QSSTV-Experimental 10.3.1.

In StyXmtr:

1. Turn on the rigctld output under *Settings > Interfaces*.
2. Under *Settings > Audio*, choose a virtual cable each for *Output to the data
   program* and *Input from the data program*. Use two separate cables, one for
   each direction.
3. Choose the mode **USB-D**, or **LSB-D** in LSB band segments. StyXmtr uses
   these cables in the data modes only.

In QSSTV, open *Options > Configuration*:

1. On the *CAT* page, tick **Enable Hamlib Cat Interface**.
2. Choose **Hamlib NET rigctl** as the *Radio Model*.
3. In *Serial Port/Host*, delete the existing entry and type `127.0.0.1:4532`,
   without `http://`. The field looks like a drop-down list, but you can type
   into it. Baud rate, parity and handshake do not matter here.
4. Set *PTT Control via* to **CAT (Data port)**.
5. Press **Restart CAT Interface**.
6. On the *Sound* page, choose the same cables as in StyXmtr. The output of
   StyXmtr is the input of QSSTV and vice versa.

The entries on the *Frequencies* page of QSSTV also switch the mode. Choose
`PKTUSB` there, which is USB-D in StyXmtr, and `PKTLSB` for LSB-D. With `USB`,
StyXmtr leaves the data mode and goes back to the microphone.

#### If QSSTV does not connect

* **Invalid parameter:** *Serial Port/Host* still holds a serial port, `COM1` by
  default on Windows, or the address contains a slash. Enter `127.0.0.1:4532`.
* **failed to connect:** The rigctld output is off, or StyXmtr uses a different
  port.
* QSSTV has to run on the same computer as StyXmtr. The output accepts no
  connections from other computers.

### 9.10 Who is listening where: the StyXmtr-Reporter

On QO-100 you only hear the stations that transmit. Those who just listen stay
invisible. The StyXmtr-Reporter changes that: it shows which station is
listening on which frequency of the narrowband transponder. So before you call
CQ, you can see whether anyone is nearby. Everything is under *Settings >
StyXmtr-Reporter*.

Reporting and reading along are separate. You can use the list and the labels
without reporting yourself. Both are off by default.

#### Reporting your own frequency

First enter your callsign under *Radio*. Then tick **Report receive
frequency**. The first time, a note tells you what becomes public, and nothing
is sent until you press **Switch on**.

StyXmtr reports shortly after connecting and then every 5 minutes. If you
change frequency or mode, a new report follows, at most one a minute. While
you are still turning the VFO, StyXmtr waits. Changes below 100 Hz go out with
the next regular report. Only the main receiver counts, the memory receivers
are left out.

The line below the tick box tells you how things stand, for example "Reported
at 14:05 UTC". Outside 10489.500 to 10490.000 MHz, with the simulated
transponder and during I/Q playback, StyXmtr reports nothing.

#### What others can see about you

Your callsign, your receive frequency, the mode and the time of the latest
report are public. Anyone can read them, in StyXmtr and in the browser at
<https://logrunner.dl1egl.de/StyXmtr-Reporter/>. Keep in mind that a callsign
usually leads to a name and address, and that the list gives away when you are
at the station.

When you switch the function off, disconnect the radio, leave the narrowband
transponder or quit StyXmtr, your entry disappears at once. If there is no
internet connection at that moment, the server deletes it 60 minutes after the
latest report at the latest. There is no history, only the latest report of
each callsign is kept.

The privacy policy has the details:
<https://logrunner.dl1egl.de/en/privacy-policy/>.

#### The list

**Show the list** closes the settings and opens a window of its own with date,
UTC, frequency in kHz, callsign and mode. At the top, **Reports of the last**
sets how far back the list goes, from 5 to 60 minutes. A click on a heading
sorts, a second one turns the order round. A double-click on a row takes
frequency and mode, but not while transmitting.

While the window is open, StyXmtr fetches the list about once a minute. The
line at the bottom says how old it is.

#### The callsigns above the waterfall

With **Show StyXmtr-Reporter labels** the callsigns also stand above the
waterfall, right on the frequency the station is listening on. The window does
not have to be open for this, only the radio has to be connected. A click takes
frequency and mode; it is locked while transmitting.

If several stations listen on the same frequency, the number of the others
stands behind the callsign, for example "DL1EGL +3". The tooltip names them
with frequency, mode and age of the report. Your memories, frequency labels and
the other flags keep their places. When space gets tight, stations move
together into one label, or the label is left out. The list still shows them
all. Your own callsign gets no label.

Everyone enters their own callsign, and nobody checks it. And an entry only
means that the receiver is tuned there. Whether anyone is sitting at the radio,
the reporter does not know.

#### The status sign for your own website

Do you have a website of your own? Then you can put a small sign on it that
shows whether and where you are listening. With a green dot it says, for
example, "Listening on 10 489 666 USB", with a grey one "Not listening right
now". The sign is in English only. For it to show anything, **Report receive
frequency** has to be switched on.

In the lines below, put your own callsign in place of DL1EGL, without additions
such as /P. This sign refreshes itself every 30 seconds:

```html
<iframe src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL"
  width="340" height="64" style="border:0;border-radius:6px"></iframe>
```

If your website does not accept an iframe, use the picture. It only changes
when the visitor reloads the page:

```html
<a href="https://logrunner.dl1egl.de/StyXmtr-Reporter/"><img
  src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg"
  width="340" height="64" alt="StyXmtr-Reporter: DL1EGL"></a>
```

Light or dark follows the visitor's device. If your website is always dark or
always light, set the look in the address. Add `?theme=dark` or `?theme=light`,
directly after the callsign for the iframe and after `.svg` for the picture:

```text
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL?theme=dark
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg?theme=dark
```

When you switch reporting off, the sign changes to "Not listening right now"
the next time it loads. If the reports simply stop, for example because there
is no internet connection, it takes 11 minutes at most. Your callsign can then
still stay in the list for up to 60 minutes. The sign only shows what is public
anyway. That is why anyone else can embed it with your callsign, too.

## 10. Settings

*Settings* at the left of the status bar, right next to *Connect*, opens a window of its own. The
buttons at the top choose the page. They are sorted alphabetically in the
language you set. *Problem report*, *Registration* and *About* sit on their own
at the bottom right of the window. Esc closes the window. StyXmtr remembers its size and position.

If you typed something in a field but have not confirmed it with Enter yet,
StyXmtr asks when you close the window. *Apply* saves the value like Enter,
*Discard* keeps the old one, *Cancel* leaves the window open.
Checkboxes and drop-down lists take effect at once. If you changed one since
opening the window, StyXmtr asks as well when you close it: *Apply* keeps the
change, *Discard* restores the state from when you opened the window.

Under **Appearance** you first choose the language, which changes immediately,
and below it the design (dark, light or like the system). All numbers follow the language as well, for example whether a comma or a point comes before the decimals. Frequencies in the large display, below the band scope and in the footer always group the thousands with a space. File names and logs stay as they are. Under the heading **Bandscope** you set the **Rows for DX spots** above the waterfall and the **Height of the band scope**.

Under **Main window** you choose a layout. StyXmtr comes with three standard layouts: **Layout StyXmtr Def#1** stacks all areas one below the other. **Layout StyXmtr Def#2** and **Layout StyXmtr Def#3** show one display at the top below the waterfall and the controls below it; section 4.5 has more. A new installation starts with Def#2.
**Full screen**, **Panel row 1**, **Panel row 2**, both orders and **Modes in the Mode menu** are kept by each layout for itself. What you set there
applies to the layout currently selected, and when you change the layout,
these settings change with it.

Besides the three standard layouts you can make your own. A layout holds everything you set on the **Appearance** page; only **Language**, **Colour theme**, the settings under **Fine view** and the three controls under **Memory receivers** always apply to all. The columns of **User-Btn** belong to it as well. The standard layouts are fixed: while one of them is in use, the settings of the page are grey, and a line in orange says why. If you click a grey setting anyway, here or on the page **User-Btn**, a note opens that you need to make a copy of your own first. **Make a copy** takes you straight to the name field below the selection. To change something, type a name below the selection and click **Save**. StyXmtr then makes a copy of the layout currently selected under that name and switches to it. This works as with the presets of the equalizer. From then on your layout keeps every change at once. Pick a layout in the list and its settings apply right away. **Save** with the name of an own layout overwrites it, **Delete** removes the selected own layout, after which the standard layout of its base form applies again, Def#1 or Def#2. The standard layouts can be neither overwritten nor deleted. At the next start the layout selected at exit applies.

When the mouse pointer is over the large band scope, StyXmtr shows the
frequency a click would tune to beside it. **Frequency at the mouse pointer**
sets how fine that is: 1 Hz, 10 Hz, 100 Hz, 1 kHz, 10 kHz or 100 kHz. A click
then snaps to that step, rounding up or down to the nearer value. With 1 kHz,
10,489,751.600 kHz becomes 10,489,752.000 kHz. **Off** hides the display, and a
click tunes to the whole hertz as before. The default is "On, 1 Hz steps".

The **Status area** sits between the band scope and the large frequency display and shows at a glance what is set. The first row holds AF-Set 1 and 2, AF Mute, RX Mute, Mic Mute, Mic NR and EQ, then band and mode, after that filter, NR, Auto notch, HW AGC and SQL, and finally as many memory receivers as you set under **Memory receivers**. The second row follows with Record and IQ Record, then PTT, VOX, Roger beep and CW ID, after that QTOC, and finally VFO A and VFO B, Split, RIT and XIT with their offset, Auto-VFO and Auto-RIT. A dot separates the groups. In a narrow window a row wraps. What is on is bright, what is off is gray. Anything muted shows in orange, a running recording and PTT while transmitting in red, the QTOC decoder in green. A memory receiver counts as on only while it is switched on. When it holds the audio, it shows in green. Choose **Status**, **Interactive** or **Off**. With **Interactive**, each name sits in a small frame that turns blue as soon as the function is on. You can click the tiles; they switch like the button of the function. If a function has several values, each click brings the next one, and after the last it starts over. This applies to band, mode, filter, HW AGC and SQL. A filled memory receiver goes from off to on, then to held audio and back to off. **PTT** transmits on the first click and stops on the second. What is not possible at the moment does not react to a click. With **Status** the area only shows. The status area belongs to the layout. It is off in the three standard layouts; you can switch it on in a copy of your own. That way your usual layout does not shift.

Under the heading **Control column** come **Meters**, **Level meters** and **Level meter inertia**. Section 4.2 explains what Meters, Level meters and the inertia do. After them come **Full screen**, **Panel row 1**, **Panel row 2**, **Order of the left column** and **Order of the right column**.

**Full screen** fills the whole screen, without a title bar. With the check box
**StyXmtr starts in full screen** set, StyXmtr starts that way. The **F11** key
switches full screen on and off at any time, but only for the running
session. It does not change the check box. **Esc** leaves full screen as well. Afterwards
StyXmtr is always in the normal window at its last size, even if it was maximized before. Since full
screen has no close button, an **Exit** button then appears at the bottom right of the status bar. It asks before quitting, and so does **Ctrl+Q** (Cmd+Q on
the Mac). If StyXmtr is transmitting, the PTT drops first.

With **Panel row 2: Only one panel at a time** the buttons from Audio to
Voice-Keyer behave like the station buttons of an old radio: press one and the
previous one pops out. So only one panel of this row is open at a time, and a
second click on the same button closes it. This applies to MIDI and the console as well. In Def#1 the tick is off, then
any number can be open at once. In Def#2 and Def#3 it is set. If you set it while several are open, the
topmost one stays open.

**Panel row 1: Only one panel at a time** does the same for the displays Beacon sync, Detail, MM beacon and S-Plot. Without the tick, all open displays stand one below the other. In Def#1 the tick is off, in Def#2 and Def#3 it is set.

**Modes in the Mode menu** decides which modes the **Mode** list in the side
bar offers. Unchecked modes only disappear there; they stay available via MIDI
and rigctld. The current mode always stays in the list.

Right below it is the tick **Mode Follow Bandplan**. It sets the mode according to the
band plan (section 5.1) and applies to all layouts.

At the very bottom of the page is the heading **Memory receivers**. **Number of memory receivers** sets how many receivers the column at the left edge shows, 1 to 8, always starting at MR1. The number belongs to the layout: Def#1 and Def#3 show two, Def#2 shows four. In **Virtual audio cable** you can give each receiver shown a cable of its own to another program (section 6.4). With two receivers in the column there are two fields here as well. Below it you set the small band scopes of all memory receivers at once: **Ref. level** raises or lowers the curve (−40 to +40 dB), **Range** sets how many dB the height shows (20 to 120 dB), and **Split spectrum | waterfall** shares the height between the spectrum on top and the waterfall below (15 to 85 %). The defaults are 0 dB, 60 dB and 38 | 62 %, as in the detail view. These three values belong to no layout and can be changed in a standard layout too.

The columns beside the waterfall are split into groups. Each group has a heading with ▾ or ▸: Meters, Band/Mode, Receive (Filter to SQL), VFO (frequency entry to Auto-RIT), Audio (AF-Set 1 to Mic Mute) and Transmit (VOX to PTT). A click on the heading folds the group away or opens it again, so you hide what you do not need right now. StyXmtr remembers which groups are open. In the base form of Def#1, Panel row 1 and Panel row 2 get a heading of their own as well and fold away too.

**Order of the left column** and **Order of the right column** set what stands in the two columns beside the waterfall. Each column has seven places, 1 at the top. The numbers stand fixed on the left, and next to each you choose from a list: Meters, Meters RX, Meters TX, Meters status, Band/Mode, Receive, VFO, Audio, Transmit, GPO, in the base form of Def#1 also Panel row 1 and Panel row 2, and then Clock Local, Clock UTC, Callsign and Memory receivers. **–** leaves a place empty, and the groups below move up.

Within one column each group stands only once. If you choose a group that already stands in another place of the same column, the two swap places. The same group may stand on the left and on the right at once, VFO on both sides for example. Both then show the same thing, and a click on the heading folds the group on both sides. The memory receivers exist only once: choose them in one column and they leave the other.

Each standard layout brings its own assignment. In Def#1 and Def#2 the right column holds 1 Clock UTC, 2 Meters, 3 Band/Mode, 4 Receive, 5 VFO, 6 Audio, 7 Transmit. On the left, Def#1 has Callsign, Memory receivers, Panel row 1 and Panel row 2, Def#2 has Clock Local and the memory receivers. Def#3 spreads the meters over both sides: on the left Callsign, Meters RX, Band/Mode, Receive and Memory receivers, on the right Meters TX, VFO, Audio and Transmit. The order applies to Classic and to Groups.

**Meters RX** shows only AF, Level, S and S/N, **Meters TX** only ALC, MIC, PO and PTT. Both are always there, even when the meters otherwise switch between receive and transmit. **Meters status** shows Beacon, FPGA and RF. This way you can put the transmit meters in the left column and the receive meters in the right one, for example.

**Clock UTC** shows date and time in UTC to the minute, for example "2026-12-13  21:47  UTC", so the wrong time never ends up in your log. **Clock Local** shows the local time of your computer and adds the offset to UTC, for example "12/13/2026  22:47  UTC+1". You can place one of the two clocks or both, one above the other if you like. **Callsign** shows your callsign in the same font and size as the time: the one entered under Radio, otherwise the one of your registration. With *Groups* all three get a heading to fold them away like the others.

You fold the left column in with the **<** button at the left above the band scope and out again with **>**. If nothing stands in the left column, the column and the button disappear.

![Settings, Appearance page.](images/en/settings_display.png)

Under **Audio** you choose a speaker and a microphone for **AF set 1** and **AF
set 2** (section 4.1). Below that is the data path for USB-D and LSB-D with a fixed level for output and input
(section 9.1). Set to “same as speaker” or “same as microphone”, it follows the active AF
set.
Separately, you choose the sound cards and levels for CW-D and CW-R-D there
(section 9.6).

Plug a sound card in or out while StyXmtr runs, and it notices within
2 seconds. No restart needed. The selection lists show the new state right
away, and for 8 seconds the status bar says which of your sound cards was
unplugged or plugged in. If the chosen speaker disappears, StyXmtr keeps
playing through the system default and returns to it once it is back. The
microphone has no stand-in: while it is missing, transmitting stays locked
until it is plugged in again. Unplug it during a transmission and StyXmtr
releases the PTT at once. Every other switch waits until the transmission is
over.

Below that, under **Recordings (Recording)**, you set the folder for the
recordings and whether they are saved as WAV or MP3 (section 7.7). For I/Q you
choose 16 or 32 bit there, and whether StyXmtr splits the recording into 1 or
2 GB parts.

Under **Radio**, the **radio** in use and its connection come first
(section 3.1).

![Settings, Radio page, with the radio at the top.](images/en/settings_trx.png)

Below that is the group **Pluto**. It gathers what StyXmtr sets in the device
itself, in this order: clock correction, sample rate, maximum power, 2R2T mode,
calibrate reception and TX buffer. Below it is the group **StyXmtr**. What it
holds works only inside StyXmtr or through the LO frequency StyXmtr gives the
Pluto. StyXmtr keeps all values in these two groups for each radio separately.

The **clock correction** adjusts the Pluto's reference clock. The Pluto derives
reception, transmission and sample rate from this one clock, so if its crystal
is off, reception and transmission are off together. You enter the correction
in ppm, from −100 to +100. On QO-100, 1 ppm amounts to about 0.74 kHz in
reception and 2.4 kHz in transmission. While the Pluto is connected, the field
shows what is in the Pluto right now, even if another program wrote it. The
line below shows the same value in hertz. The Pluto keeps a correction until it
loses power, that is, until you disconnect it from USB and its power supply.

StyXmtr writes a changed value at the next connection. If the Pluto is
connected, StyXmtr reconnects briefly for it, never in the middle of a
transmission. With the check box **Beim Verbinden anwenden** (apply when
connecting), StyXmtr writes your value at every connection, 0 included. That
way your value always applies, whatever program ran before. If you tick the box
while the field shows a value from the Pluto, StyXmtr takes over exactly that
value. The Pluto works in whole hertz, so after writing, the field shows a
value rounded to about 0.025 ppm.

If the internal clock is more than 100 ppm away from 40 MHz, StyXmtr does not
transmit, because the transmit frequency would then be far off. If the Pluto is
locked to an external reference such as a GPSDO, 0 belongs here. A correction
would detune the accurate reference, and the line below the field points that
out. The clock correction is not the same as the RX offset. The RX offset
mainly compensates the LNB offset and only works inside StyXmtr; the clock
correction works in the Pluto itself. If you use both, correct the clock first
and then determine the RX offset again.

The **Sample rate** sets how fast the Pluto samples, for receiving and
transmitting. The waterfall shows about 80 % of it. You can choose 0.768 MS/s
(economical), 1.344 MS/s (standard), 2.304 MS/s (wide) and 3.072 MS/s (very
wide). Economical relieves a weak computer or a slow link to the Pluto. On
QO-100 the waterfall then no longer shows the whole transponder, and the LO sits
in a gap between the beacons instead of below them. Wide and very wide show more
of 2 m, 70 cm and the higher bands. They cost clearly more computing power,
often too much on the Raspberry Pi. Left empty, the value from the configuration
applies. A new installation enters 0.768 MS/s, because this rate arrives in full
even over a slow link. If the Pluto is connected, StyXmtr reconnects briefly
after a change, never in the middle of a transmission. If the link to the Pluto
cannot keep up with the chosen rate, the status bar shows how much of it
arrives. The audio then drops out and the beacon does not lock. In that case
choose a lower rate. In our tests a Pluto with an older USB network adapter on
a 100 Mbit port managed only up to 1.344 MS/s. With a gigabit adapter on a
gigabit port, both directions arrived almost in full at 2.304 MS/s; at
3.072 MS/s only about 85 % of the transmit stream got through. If the transmit
stream breaks off briefly, a larger TX buffer helped us (see below).

StyXmtr measures the transmit stream the same way. If too few transmit samples
reach the Pluto, the status bar shows *Transmit: Pluto gets only …*. The
transmit signal then breaks up and gets wide, even while reception is clean.
A lower rate helps here too. For the transmit stream the status bar does not
show short stalls. Now and then the Pluto holds a transmit block back for a
little over 0.2 s. The TX buffer bridges that, the stream catches up afterwards,
and nothing goes missing on the air. Such stalls only appear in the log. The
warning only shows once too few transmit samples arrive for more than 20 s.

If the smallest rate of 0.768 MS/s is already set, there is no smaller one.
The status bar then says that the computer or the link cannot keep up, and
shows how much of the computer StyXmtr is using right now. Hover over it to see
the load of all programs together as well. If the computer is busy, close other
programs and set the power plan to best performance, and run a laptop on mains
power. Otherwise the link is the cause: connect the Pluto directly by USB or
through a faster network. A problem report (chapter 15) names processor, memory
and load.

Next comes **Maximum power**: this is what the Pluto transmits at 100 % of PWR
and TX tune power, from −35 to 0 dBm. If the field is empty, 0 dBm
applies. It is the limit the transmit path takes over when connecting and then
holds on to. If the Pluto is connected, StyXmtr reconnects briefly after a
change, never in the middle of a transmission. Next to the field you see which
value is in effect right now. A new installation enters 0 dBm. Since 0.7.1b10, StyXmtr transmits stronger than before at the same maximum power, by about 12 dB at 0.768 MS/s and by about 6 dB at 1.344 MS/s and above. If a power amplifier follows the Pluto, check the power before your first over.

**2R2T mode** is meant for a Pluto with two receive and two transmit
channels and is off by default. The Pluto's firmware has to be set to `2r2t`
(`fw_setenv mode 2r2t`, then reboot). Ticked, *ANT RX1/RX2* and *ANT TX1/TX2*
appear in the side bar above Band and Mode, and StyXmtr remembers the choice
for each band (sections 5.5 and 7.2). Unticked, there is no choice: the Pluto
always receives on RX1 and transmits on TX1, even if RX2 or TX2 was chosen
before. The choice remembered per band is kept and applies again as soon as
you tick the box. If the Pluto is connected, StyXmtr reconnects briefly.

Next comes **Calibrate reception**. StyXmtr measures gain and noise
floor against the busy transponder for about half a minute. The dish has to
be in place and the beacons have to be visible. StyXmtr briefly drops an
existing connection for this and restores it afterwards. It never transmits
while doing so. With *Apply measurement* the result applies from now on. The
S/N display, the squelch and the limit of the audio gain control depend on
it. The measurement also records how the noise falls off towards the edges of
the transponder, which is less sensitive there. So S/N works against the noise
at the tuned frequency everywhere, and a free channel reads about 0 dB near the
edge too. If you last calibrated with an older version, calibrate once more.
The measurement is always made on the QO-100 transponder. The Airspy HF+ does not
reach it with a common LNB, and StyXmtr then says so. With an RTL-SDR it only counts
if the stick is connected to the LNB of your QO-100 dish.
The measurement only holds for the sample rate you calibrated at. The noise
floor per hertz shifts with the filters of another rate. So after changing the
sample rate, calibrate again. Until then a note with both rates sits below the
button, and the log reports it when connecting.
This also works through the StyXmtr-Bridge. The computer at the Pluto then
does the measuring, and this PC keeps the values and sends them along with
every connection. Both computers need at least version 0.8.4b6 for this.

Below it is the **TX buffer**, the reserve in the transmit stream to the Pluto,
from 60 to 500 ms. If the network to the Pluto stalls, for example over Wi-Fi,
the Pluto runs out of samples while transmitting. Each such gap tears a small
hole in the signal, and the other station hears you distorted or choppy. The
error report then shows a rising `tx_underflows`. In that case raise the value,
say to 300 ms. More reserve means a little more delay when transmitting. If
empty, the value from the configuration applies. If the Pluto is connected,
StyXmtr reconnects briefly after a change, never in the middle of a
transmission. A new installation enters 300 ms.

The StyXmtr group starts with **Bands and converters**, with a transmit and a receive
converter in MHz per band. An empty field means no converter. For QO-100 this is
where the LNB oscillator goes, as printed on the LNB, usually 9750, on some
10000 or 10600. If empty, the value from the configuration applies. If the Pluto
is connected, StyXmtr reconnects briefly after a change, never in the middle of
a transmission.

If you transmit on QO-100 through an up-converter, enter its oscillator as the TX
converter. With an input on 70 cm this is usually 1968 MHz, on 2 m 2256 MHz. The
Pluto then transmits on 432 or 144 MHz, and the converter moves the signal to
2400 MHz. You still tune and read the downlink, and the band limits and the beacon
guard apply as before. If the field stays empty, the Pluto itself transmits on
2400 MHz. StyXmtr rejects values that do not lead to 2 m or 70 cm.

A change of the TX converter leaves the maximum power as it is. So before the first
over, check how much power the input of the converter needs and tolerates, and set
the maximum power to suit it. If the converter is keyed by +12 V on the IF line, this
voltage must not reach the Pluto. The beacon correction only evens out reception. If
the oscillator of the converter is off, correct that with the TX offset or with QTOC.

**Offset compensation** helps stations whose receive or transmit is off by a
fixed amount, as in SDR Console. You enter the **RX offset** and the **TX
offset** in Hz, each with its own box, from −100000 to +100000 Hz. The RX offset
shifts everything received: if the beacon shows up 500 Hz too low, enter +500.
Demodulator, spectrum, waterfall and beacon move together, and on QO-100 the
whole transponder stays in view. StyXmtr transmits shifted by the TX offset: if
your signal arrives 300 Hz too high, enter −300. The TX offset applies at once.
For the RX offset, StyXmtr reconnects briefly if the Pluto is connected.

The sign follows a simple rule: take the **Offset** that the beacon sync area
shows (section 8.1) with the same sign. If it shows −23000 Hz, enter −23000.
If the field already holds an RX offset, add the offset shown to it.

On QO-100, StyXmtr puts the receive LO 25 kHz below the transponder. That keeps
the Pluto's DC spike outside the band. If the LNB drifts during operation, the
band slides within the sampled window. At 1.344 MS/s only 12.6 kHz of reserve is
left at the top; beyond that you can no longer reach the upper band edge. So
StyXmtr follows with the receive LO itself. Once the locked beacon has shown for
3 s that less than 3 kHz of reserve is left at the top or bottom, StyXmtr sets
the LO anew, once. You hear a short gap, the beacon stays locked, and the log
names the old and the new LO. While you transmit, while QTOC runs or while an
I/Q recording runs, StyXmtr waits. Your RX offset stays as it is.

Below that is **Beacon correction**, on by default. StyXmtr measures the beacon
and uses it to cancel the LNB drift in reception and in the waterfall. If your
Pluto and LNB are locked to a GPS reference, you don't need this. Without the
tick, a false lock on the beacon, for example from interference or a weak
beacon, can no longer shift the receive frequency. Measuring goes on: Beacon
sync shows the offset with the note "correction off", the S-meter keeps the
beacon as its S9 reference, and the MM beacon keeps running. The tick applies at
once, and only to the selected radio. Instead of "locked" the beacon then shows
"Correction disabled", with a grey dot.

Below that is **Level without beacon**. On 2 m, 70 cm, 23 cm and 13 cm there
is no beacon to serve as reference. There S9 = −93 dBm according to
Recommendation R.1 of IARU Region 1. StyXmtr estimates the input level from
the RF gain and a nominal value of the Pluto. This nominal value has not been
measured, and every Pluto deviates a little. If you have a signal of known
level, adjust the display here in dB: if StyXmtr shows too little, raise the
value, otherwise lower it. The correction takes effect immediately, from −30
to +30 dB.

At the end of the page is the group **For all radios**. What it holds applies to
every radio alike: low-power computers, callsign, PTT timer, FM deviation and
FreeDV. Section 5.5 explains the FM deviation.

**Low-power computers** has just one button, **Preset**. It is meant for computers
that StyXmtr pushes to their limit, an older notebook for example. One click sets
everything to the lowest computing load: sample rate 0.768 MS/s, Resolution
coarse, all memory receivers off, and QTOC-Decode, Transcription, CW Decoder,
HamDRM, ALT-Modem and Mic NR off. Mic NR goes off only in the selected AF set. The
preset sets the TX buffer to 500 ms. That saves no computing time, but gives a
slow computer reserve against gaps in the transmission; in return the others hear
you a little later. Because the sample rate changes, StyXmtr reconnects briefly.
The memory receivers keep their frequency and settings; a click on MR1 to MR8
switches them on again. There is no button to go back. Whatever you want back, you
set again by hand. The preset leaves the mode alone so that it does not interfere
with a QSO in progress. RADE does need extra computing power, though.

**Callsign** is your own callsign, 3 to 10 characters of letters, digits, / and
-. QTOC sends it in the measuring signal (section 7.1). If the field stays
empty, StyXmtr takes the registered callsign, which then shows in grey in the
field.

After that comes the **PTT timer**, from 0 to 15 minutes, 5 from the factory.
StyXmtr transmits for at most this long in a row, no matter who keys the PTT:
the button, the key **^**, VOX, foot switch, MIDI, the console, rigctld or tune.
Then it goes back to receive, and the next press or step transmits again. The
**PTT** bar under the meters shows the time left. With 0 the PTT timer is off.
StyXmtr then no longer watches the transmit time at all, and the responsibility
is yours. A change takes effect at once, without reconnecting to the Pluto,
also for a transmission already running.

At the very bottom is **FreeDV**. By default RADE and RADE V2 stay in the
DIGI segment of the band plan, 10489.580 to 10489.650 MHz. When the VFO
leaves it, StyXmtr switches to USB. Tick *FreeDV on the whole NB transponder*
and the whole narrowband transponder from 10489.500 to 10490.000 MHz is
allowed. Only outside it does the mode become USB. Switching to RADE or RADE V2
then no longer jumps to the calling frequency 10489.640 MHz; the frequency
stays where it is.

**IO control** is meant for USB relays. StyXmtr knows two kinds: modules with a CH340
chip, such as the LCUS-1, LCUS-2 or LCUS-4, and boards with an ATtiny45 (TINY45). You
can connect several modules at once, and mix both kinds. Each relay keys an amplifier
or a sequencer, switches with the connection to the Pluto, or belongs to a button in
the main window.

All modules are in one table, one row per relay. When you open the page or click
*Search*, StyXmtr looks at what is plugged into USB, and the table grows with it. This
does not switch anything on; you do that with the tick under *Active*. After all, a
CH340 may just as well sit in a CW keyer.

- **Type** and **Port** tell you which module it is: for the CH340 the port, such as
  `COM7`, for the TINY45 its serial number of five characters. If it says “missing”,
  an active module is not plugged in at the moment.
- **Count** is the number of relays on the module: 1, 2, 4 or 8. The TINY45 reports it
  itself.
- Set **Event** and **Delay** for each relay separately. Several relays may have the
  same event.

If a module is not in the list because it has a different chip, type its port below
the table and click *Add*. For the event you have the choice:

- **PTT**: the relay closes for transmitting. The delay is the time from closing to
  power, 30 to 2000 ms. If your amplifier takes longer to switch over, set more here.
  Less than 30 ms is not possible, the contact needs that long.
- **CONNECT**: the relay closes as soon as StyXmtr is connected to the Pluto and opens
  when you disconnect. Use it to switch on the amplifier's supply, for example. The
  delay is the time from connecting to closing, 0 to 60000 ms.
- **GPO 1** to **GPO 8**: the relay follows the button of that name. Use it to change
  over an antenna, for example, or to switch on the preamplifier. The delay is the
  time from the click to the relay closing, 0 to 60000 ms. When you switch off, the
  relay opens at once. Give several relays the same GPO and one button switches them
  all together.

*Test* closes the relays of this module for half a second without transmitting. It
also tells you which module is on which port; the tick under *Active* does not have to
be set for that. The test leaves out relays that are in use at the moment: CONNECT
relays while the Pluto is connected, and those of a GPO that is on.

![Settings, IO control page.](images/en/settings_ptt.png)

When you transmit, the relay closes first and the power follows only after its delay.
If several PTT relays have different times, on different modules too, the one with the
longest closes first, and the power waits for all of them. With 200 and 50 ms, the
second closes 150 ms after the first. If you let go of the PTT before that, the relays
open and no power goes out. When you let go, the Pluto goes silent first, then all PTT
relays open. So the contact never switches under RF. The PlutoDVB2 firmware keeps
keying its own PTT output by power. Over the network a list of its own applies, see
the next paragraph. When you change anything about the relays, StyXmtr
reconnects, and the CONNECT relays open briefly. GPOs that are on go off. If a module
with CONNECT relays is missing when connecting, StyXmtr tries again every five
seconds, and the other modules do not wait for it. If a module with PTT relays is
missing, StyXmtr does not transmit. If StyXmtr crashes, closed relays stay closed
until you unplug the module from USB. The Pluto itself is silent then. On Linux the
user must be in the `dialout` group; on the Raspberry Pi that is the default.

Over the network (*Pluto via StyXmtr-Bridge*, section 3.1) the service switches
the relays at its own computer, for example the Raspberry Pi at the dish. The IO
control page then shows a list of its own with the modules there. It sits next to the
list for this PC, and both stay saved. *Search* asks the service, so you have to be
connected. Enter a port by hand the way the service's computer names it, on Linux for
example `/dev/ttyUSB0`. Over the network too a relay follows PTT, CONNECT or a GPO
button. The GPO buttons then only switch the modules at the service's computer, and
the modules at this PC rest. When the connection to the service ends, all relays there
open, those on a GPO as well. *Test* closes the relay at the service
for 0.5 s, and for that the module needs *Active* ticked. All of this only works
with the StyXmtr-Bridge; LogRunner's service does not know the relays.

The buttons for the GPOs are in the group **GPO**, two side by side. From the factory
StyXmtr does not show it. Choose it under **Appearance** in the order of the left or
right column, or under **User-Btn** for one of the columns there. Both only work in a
layout of your own, not in the three standard layouts. One click switches on, the blue
frame shows it, the next click switches off. A button without a relay stays grey.

The GPOs also work without a connection to the Pluto and stay on when StyXmtr
reconnects. At the start all of them are off, and when you quit, their relays open. If
a relay cannot be switched, the button goes off again and the status bar at the bottom
gives the reason.

The **TINY45** boards show up on the PC as the USB device “USBRelay1”, “USBRelay2”,
“USBRelay4” or “USBRelay8” and need no serial port. They can do something the CH340
cannot: they report which relays have pulled in. StyXmtr asks after keying. If a PTT
relay stays open, no power follows and StyXmtr reports the error. *Test* reads the
state back as well. On Linux the user needs access to `/dev/hidraw*`. `install.sh`
sets up the udev rule for that, so on the Raspberry Pi it works out of the box. If
*Port* says “unreadable”, this access is usually what is missing.

One more note on several CH340 modules under Linux: names such as `/dev/ttyUSB0` and
`/dev/ttyUSB1` can be swapped after a restart. The wrong module would then switch. In
that case enter the fixed names from `/dev/serial/by-path/` below the table and leave
the `ttyUSB` rows unticked.

Below that comes the **foot switch**. It sits on a USB serial adapter with an
FTDI chip and keys like the PTT button, over the network (RemoteRig) too. The
PC can only read the inputs CTS, DSR and DCD. RTS and DTR are outputs, and
StyXmtr keeps both “on”. That way the switch brings its own voltage: it
connects RTS to CTS (DB9: pins 7 and 8) or DTR to DSR (pins 4 and 6). With an
FTDI cable at TTL level the switch simply pulls CTS to ground. Tick *PTT via
foot switch* and pick the input under *Line*. *Automatic* takes the one FTDI
adapter that is plugged in; otherwise pick or type the port (Windows `COM5`,
Linux `/dev/ttyUSB1`, macOS `/dev/cu.usbserial-…`).

*Hold* transmits while your foot is on the pedal. *Latch* switches between
transmit and receive with every press. Either way it ends with the PTT timer under *Radio* at the latest (5 minutes from the factory). For a normally
closed switch tick *Invert*. The line below shows live whether the switch is
open or pressed, so you can check the wiring without a Pluto. If your foot is
already on the pedal at startup or when you plug in the adapter, StyXmtr only
transmits after you have released it once. Unplug the adapter and StyXmtr goes
straight back to receive.

**Frequency labels** holds the table of the green flags above the waterfall.
Each row has a tick under **Display**, the **Frequency** in kHz,
**Mode**, **Filter** and **NR**, then the **Flag**,
which is the short word above the waterfall, and a **Description** for the hint
under the mouse. You can override every value, including those of the five
preset rows. **Add** creates a row of your own. It takes over the frequency the
VFO is on. As soon as you give it a flag, it appears above the waterfall.
A click on the flag also sets what you choose under **Mode**, **Filter** and
**NR**. With "–" the setting stays as it is. In USB-D, LSB-D, CW-D, CW-R-D and
RADE, StyXmtr controls filter and NR itself, and the two fields are grey.
**Delete** removes a row. **Defaults** brings the five preset rows back, your
own stay.
The table applies to all layouts.

Under **User-Btn** you put together the area behind the **User-Btn** button. The button sits in panel row 2 between Tune and Voice-Keyer and opens an area with columns side by side. **Number of columns** sets how many there are, one to five; from the factory three. Normally the columns share the width equally. Tick **Controls keep their standard width** and each column becomes as wide as the right column, with a memory receiver as wide as the left one. The columns then stand in the middle, with the same free space on the left and right. Each column has three places, one below the other. For each place you pick one of the groups that can also stand in the left and right column, such as VFO, Audio or Transmit, or a single memory receiver. With **–** a place stays empty and the groups below move up. Within a column each group stands only once: pick one that is already there and the two places swap. The same group may stand in several columns, though, and in a side column at the same time; they all show the same. The memory receivers are not in the list as a whole group but one by one: **Memory receiver MR1**, **MR2** and so on, as many as **Number of memory receivers** under Appearance is set to. With 4 there you find MR1 to MR4. A receiver in the User area shows the same as in its column and works the same way. A column you hide keeps its choice for later. From the factory Receive, Transmit and Audio stand side by side, one group per column. Each layout keeps its own choice and tick.

Under **Buttons of the group GPO** you give the eight GPO buttons names of your own, for example "2 m antenna". Leave a field empty and the button keeps its name GPO 1 to GPO 8. The names apply to all layouts. Which relay a button switches is set under **IO control**.

Under **StyXmtr-Reporter** you choose whether StyXmtr publishes your receive
frequency on QO-100 on the internet, and whether the callsigns of other
stations stand above the waterfall. Both are off by default. **Show the list**
opens the window with all stations (section 9.10).

Under **Interfaces** you turn on the rigctld output, the TCI server and the
sharing with LogRunner, with address and key to copy down. **MIDI** sets up a MIDI controller
(section 9.4), **Console** the Logitech MX Creative Console without Logi
Options+ (section 9.5.1). **Registration** shows the
status and the field for the key.

**About** shows version, data folders and the bundled components. This is
also where you check for a new version and download it (section 2.4).

**Problem report** gathers everything the author needs to track down a fault
(chapter 15).


## 11. Registration

StyXmtr is free. A **beta** runs for 90 days after it was built and needs no
registration. 14 days before the end it reminds you, and after that it only
starts with a note about the new version.

A **full version** runs for 30 days without registration. After that it
needs a key. You register with your callsign and e-mail address on the
website and receive a key that starts with `PT1-`. Enter it in the start
window or under *Settings > Registration*. The easiest way is to copy it
from the e-mail and paste it into the field with Ctrl+V or with the right
mouse button (*Paste*). StyXmtr removes spaces and line breaks from the
e-mail by itself. The key never expires, and StyXmtr
checks it without the internet. A key for LogRunner (`LR1-`) does not fit
here, StyXmtr needs its own.

Registration costs nothing and puts you under no obligation. We only use it to
find out who uses StyXmtr. The *Registration* page says so at the top, too.

Below the *Register (website)* button sits the **Support** section. If StyXmtr
makes operating easier for you, a virtual coffee is always welcome. The buttons
*Buy a coffee (Ko-fi)* and *Support via PayPal* open the page in your browser,
and both addresses are shown in plain text below them.


## 12. Tools

### 12.1 Calibrating on the command line

`styxmtr-calibrate` makes the same measurement as *Calibrate reception*, for
example for the Pi at the dish. It never transmits.

```
styxmtr-calibrate --config <file.json>
```

Without `--apply` it only displays. With `--apply` it writes gain and noise
floor into the given file. Close StyXmtr first so that the Pluto is free.

### 12.2 The StyXmtr-Bridge

`styxmtr-service --net` is the StyXmtr-Bridge for the Pi at the dish, as in
section 2.3. It speaks the same line protocol as LogRunner's service.


## 13. Command line

| Switch | Effect |
|---|---|
| `--config <file>` | own configuration instead of LogRunner's |
| `--uri <uri>` | compute directly on this device |
| `--remote <host[:port]>` and `--token <t>` | connect to a StyXmtr-Bridge |
| `--no-tx` | block transmitting |
| `--rigctld`, `--rigctld-port <n>` | turn on the rigctld output |
| `--tci`, `--tci-port <n>` | turn on the TCI server (port 50001 or the one given) |
| `--share`, `--share-port <n>`, `--share-lan` | share with LogRunner; with `--share-lan` also on the network instead of only on the same PC |
| `--muted`, `--no-audio` | start muted, or without any audio |
| `--version` | show the version |
| `--diagnose` | write the problem report to a file and open it, without the user interface (chapter 15) |


## 14. When something does not work

**"libiio nicht gefunden" (libiio not found)**: On Windows and on the Mac,
libiio is part of StyXmtr. If it is missing, the installation is incomplete:
install StyXmtr again. On the Pi the package `libiio0` is missing.

**The Pluto does not open**: Check the address under *Settings > Radio*. If LogRunner or a service already holds the Pluto, it is busy.

**On the Mac, StyXmtr does not find the Pluto**: Allow the local network
under *System Settings > Privacy & Security* (section 2.2).

**"Transmit disabled"**: You started StyXmtr with `--no-tx`.

**CW, AM or FM cannot be transmitted on QO-100**: That is intentional, see
chapter 7.
With a CW program you can send CW in CW-D or CW-R-D on QO-100 as well
(section 9.6).

**The unit S, dBm or dBµV cannot be selected**: On QO-100 the beacon is
not locked yet. On a direct band the frequency is below 144 MHz, where no S9
reference is defined.

**HamDRM finds no picture**: Check that USB is set and that NR and auto notch
are off. If gaps remain, REQ Missing helps (section 7.8).

**"Port … ist auf diesem PC belegt"** or **"Port … nicht frei"** (port in
use) for the rigctld output, the TCI server or the sharing: Another program already uses the
port, a running LogRunner for example.

**No sound**: Check under *Settings > Audio* which speaker is selected, and
whether AF Mute is on.

**The console stays "not found"**: On the Pi the udev rule may be missing.
Run the installation script once more. The dialpad has to be paired in the
Bluetooth settings of the system and set to this computer's channel
(Easy-Switch key). On Windows and macOS a note otherwise says that Logi
Options+ is running (section 9.5.1).

**The dialpad cannot be opened on the Mac**: Over Bluetooth the dialpad also
reports itself as a mouse. macOS only hands such devices over with the
*Input Monitoring* permission. StyXmtr asks for it on the first try. Turn on
StyXmtr under *System Settings > Privacy & Security > Input Monitoring* and
restart StyXmtr. After every update macOS asks again. The keypad on its USB
cable does not need the permission.

**The keypad shows images from Logi Options+**: Then Options+ is still running
and paints over the images from StyXmtr. Stop it with the button on the
*Console* page.

**Dropouts in the audio or gaps in the transmit signal**: The status bar
counts lost blocks and dropouts. If the numbers climb, connect the computer
and the Pluto to the network by cable instead of Wi-Fi. If the status bar says
*Pluto delivers only …* or *Transmit: Pluto gets only …*, the connection
cannot keep up with the sample rate (chapter 10, sample rate).

You can also check the path to the Pluto without StyXmtr. Three things most
often give away an unsuitable network adapter:

- **Link speed.** Many USB network adapters only connect at 100 Mbit/s. You
  won't notice in everyday use. StyXmtr moves 4 bytes per sample in each
  direction. At 0.768 MS/s that is about 3.1 MB/s (25 Mbit/s), at 1.344 MS/s
  about 5.4 MB/s (43 Mbit/s), at 2.304 MS/s about 9.2 MB/s (74 Mbit/s) and at
  3.072 MS/s about 12.3 MB/s (98 Mbit/s). That much goes to the Pluto and as
  much again comes back, plus a little for the network protocol. The cable carries both directions
  separately, so the 100 Mbit/s apply to each direction. On paper that is
  enough up to 2.304 MS/s, but not for 3.072 MS/s. On Windows, PowerShell
  shows the speed of every adapter:

  ```
  Get-NetAdapter | Format-Table Name, InterfaceDescription, LinkSpeed
  ```

  On Linux and the Pi, `ethtool eth0` (adjust the adapter name) shows the
  line `Speed`; on the Mac look under *System Settings > Network > Details >
  Hardware*.

- **Varying round-trip time.** A ping over one minute shows whether the
  packets arrive evenly. Put in the address of your Pluto:

  ```
  ping -n 60 -l 1400 192.168.2.1
  ```

  On the Mac and on Linux it is `ping -c 60 -s 1400 192.168.2.1`. Over a
  cable the times are usually below 2 ms. Single spikes above 20 ms or lost
  packets fit dropouts once a second. On Wi-Fi such spikes are normal, which
  is why the Pluto belongs on a cable.

- **Power saving on the adapter.** In the adapter's properties (Windows:
  *Device Manager > Network adapters > Properties > Advanced*), switch off
  *Energy Efficient Ethernet* or *Green Ethernet*. Under *Power Management*,
  clear "Allow the computer to turn off this device". On Windows, USB
  selective suspend in the power options belongs here too. These features
  put the adapter to sleep in short pauses, and waking up costs exactly the
  milliseconds the transmit stream is missing.

If none of this helps, choose a lower sample rate. At 0.768 MS/s StyXmtr
gets by even over a slow connection.


## 15. Sending a problem report

If nothing in chapter 14 helps, send the author an email. To make the fault
quick to find, StyXmtr prepares everything needed as plain text.

Open *Settings > Problem report*. StyXmtr puts the report together in a few
seconds: system and graphics, connection and Pluto, audio, MIDI, interfaces,
the configuration, your settings and the last 300 lines of the log. *Copy to
clipboard* takes it, and you paste it into the email. Add a few sentences on
what you did and what happened next. If you would rather attach a file,
*Save as file* writes the report as `StyXmtr-Diagnose.txt` into the `StyXmtr`
folder in your home folder.

Under *System* the report also says what machine StyXmtr runs on:
processor, CPU cores and threads, memory and, on Windows, the power plan. It adds
how much of the machine StyXmtr itself took: over the last minute, as the
highest value in 5 seconds of the last 10 minutes, and since the start. The
percentages count as in the Task Manager, relative to the whole machine. Next
to it stands the load of all programs together. If the audio stutters or
StyXmtr says the Pluto delivers too little, this shows whether the computer
cannot keep up. The peak is still there when you are already receiving again
after transmitting.

Keys, tokens and passwords are left out of the report. Your callsign and the
Pluto's address are in it, because a connection fault is hard to follow
without them. You see the whole text before you send it.

**If StyXmtr does not start at all**, you cannot reach the settings. There is
a second way for that:

- Windows: *StyXmtr Problem report* in the Start menu
- Raspberry Pi: *StyXmtr Fehlerbericht* in the menu under Hamradio
- Mac: in Terminal, `/Applications/StyXmtr.app/Contents/MacOS/StyXmtr --diagnose`

This writes the same report to the file `StyXmtr-Diagnose.txt` without the
user interface and opens it in the text editor. StyXmtr also checks what is
connected to USB and queries the Pluto address you used last.

StyXmtr also writes its log to the file `StyXmtr.log` in the same folder. Once
it grows past 1 MB, it moves aside as `StyXmtr.log.1`.

## 16. Appendix: The QTOC method

QTOC is openly documented. With the details in this chapter you can build your
own QTOC transmitter and receiver that works together with StyXmtr. The values
come from the source code (`src/dsp/pskcal.cpp`). A test recomputes the check
values at the end with every build.

QTOC is free. Anyone may rebuild it without asking, in their own programs too.
The source code of StyXmtr is public at github.com/DL1EGL/StyXmtr. Besides
`src/dsp/pskcal.cpp` you will find a small reference program in Python there,
`tools/qtoc_reference.py` (section 16.8).

### 16.1 Overview

| Quantity | Value |
|---|---|
| Modulation | BPSK, direct-sequence spread, one code pass per symbol |
| Chip rate | 1000 chips/s (chip duration Tc = 1 ms) |
| Spreading code | m-sequence, 31 chips |
| Symbol duration (period) | 31 ms, about 32.26 symbols/s |
| Pulse shape | root raised cosine, roll-off 0.5, ±4 chips long |
| Subcarrier | 1500 Hz in the audio signal |
| Occupied bandwidth | 1500 Hz, from 750 to 2250 Hz above the transmit frequency (USB) |
| Frame | 141 periods = 4371 chips, with filter ramp-up and ramp-down 4379 chips = 4.379 s |
| One run | one frame, then the transmitter stays keyed for 1 s without a signal |

StyXmtr sends the audio signal in USB-D, that is without equaliser and
compressor, on the set frequency in the SSB part of QO-100 or in the range for
digital modes (uplink 2400.080 to 2400.150 MHz, up to 2700 Hz bandwidth). In
LSB-D it lies mirrored below. A receiver needs to know nothing about level or
carrier phase; the method is designed for that.

### 16.2 The spreading code

The code is the m-sequence of the polynomial x⁵ + x³ + 1, produced by a 5-bit
shift register that starts with all ones. Every step outputs the lowest bit. A
1 becomes chip −1, a 0 becomes chip +1:

```
state = 0b11111                       # 5 bits
for i in 0..30:
    bit     = state & 1
    chip[i] = -1 if bit else +1
    fb      = (state ^ (state >> 3)) & 1
    state   = (state >> 1) | (fb << 4)
```

This gives (+ for +1, − for −1) `-----++--+-++-++++-+-+---+--+++`. The cyclic
autocorrelation is 31 at shift 0 and −1 everywhere else. Every period of the
frame starts with chip 0.

### 16.3 The frame

Every period k carries a sign s[k], +1 or −1. All 31 chips of the period are
multiplied by it. The frame has three parts:

| Periods | Part | Sign |
|---|---|---|
| 0 to 47 | preamble | all +1 |
| 48 to 60 | sync | s[k] = s[k−1] · d, with d from the negated Barker 13: − − − − − + + − − + − + − |
| 61 to 140 | payload, 80 bits | s[k] = s[k−1] · (bit 1 gives −1, bit 0 gives +1) |

Sync and payload are therefore differentially encoded: a 1 flips the sign, a
0 keeps it. An unknown carrier phase does no harm that way. The preamble ends
with +1, so the sync periods 48 to 60 carry `-+-+---+--++-`. The first payload
bit refers to the last sync period (−1).

### 16.4 The payload

The 80 bits go out most significant bit first:

| Bits | Content |
|---|---|
| 0 to 59 | callsign, 10 characters of 6 bits each |
| 60 to 63 | run number 0 to 15 |
| 64 to 79 | CRC-16/CCITT-FALSE over bits 0 to 63 |

The alphabet: 0 is the space and pads short callsigns, 1 to 26 are A to Z, 27 to
36 the digits 0 to 9, 37 is "/" and 38 is "-". The values 39 to 63 do not occur;
a receiver then discards the frame. Before sending, the callsign is upper-cased,
all other characters are dropped, and it stops after 10 characters. When
reading, trailing spaces are removed.

The run number tells consecutive runs of the same station apart. StyXmtr counts
it up with every run; after 15 comes 0.

For the checksum, bits 0 to 63 are packed into 8 bytes, most significant bit
first. CRC-16/CCITT-FALSE means: polynomial 0x1021, initial value 0xFFFF, no bit
reflection, no final XOR. The 16 bits also follow most significant first.

An example: "DL1EGL" gives the character values 4, 12, 28, 5, 7, 12 and four
times 0 as padding. With run number 3 and the checksum, these are the 80 bits in
16.7.

### 16.5 The waveform

Every chip is shaped with a root raised cosine pulse (roll-off 0.5), truncated
to ±4 chips and scaled to a peak of 1. Chip 0 of the first period lies 4 chips
after the first sample. The baseband signal x(t) is multiplied by a 1500 Hz
cosine whose phase is 0 at the first sample:

```
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(t) otherwise  = (sin(pi t (1-b)) + 4 b t cos(pi t (1+b))) / (pi t (1 - (4 b t)^2))
p(t)            = h(t) / h(0)  for |t| <= 4,  else 0        (t in chips, b = 0.5)

x(t)  = sum over i = 0..4370 of  s[i div 31] * chip[i mod 31] * p(t/Tc - 4 - i)
a(t)  = x(t) * cos(2 pi * 1500 Hz * t)                     (Tc = 1 ms, t = 0 at sample 0)
```

Finally StyXmtr scales the result to a peak of 1. The sample rate is free.
Tune-PWR sets the transmit level.

### 16.6 Receiving

How a receiver works is up to you. This is how StyXmtr does it, and it is easy
to rebuild:

1. Mix the reception (on QO-100 after beacon correction) from transmit
   frequency plus 1500 Hz down to 0 Hz and decimate to about 4 kHz. A period
   then has 124 samples.
2. Coarse search: correlate blocks of 31 ms cyclically with the code (via the
   FFT), for frequency hypotheses 16 Hz apart. The magnitudes summed over
   48 blocks give code phase and frequency.
3. Despread period by period at that code phase. This gives one complex value
   z[k] per period.
4. Decide differentially: Re(z[k] · conj(z[k−1])) < 0 means bit 1. Preamble
   and sync word fix the start of the frame.
5. Fine frequency: the despread preamble is a plain carrier. Its rotation from
   period to period gives the frequency to a fraction of a hertz.
6. Read the 80 payload bits and check the checksum.

QTOC searches its own echo ±5 kHz wide, QTOC-Decode other frames ±3 kHz wide.
Because the signal is spread, it lies about 17 dB lower in the waterfall than a
carrier of the same power. Correlating over the whole frame brings that energy
back.

Steps 4 and 5 can also swap places. The square of z[k] · conj(z[k−1]) no longer
depends on the data and gives the rotation before any decision. The reference
program does it this way. It matters because a residual of 8 Hz already turns
the phase by 90° from one period to the next.

The audio of an ordinary SSB receiver in USB works as well as I/Q data. The
frame then sits at 1500 Hz in the audio band, and step 1 mixes those 1500 Hz
down to 0 Hz. For the other station's transmit frequency, subtract 1500 Hz from
the centre of the signal; in LSB, add 1500 Hz. That is how QTOC-Decode puts its
mark on the other station's VFO.

### 16.7 Check values

Use these values to test your own encoder:

```
code (31 chips)                -----++--+-++-++++-+-+---+--+++
sync, period signs 48..60      -+-+---+--++-
CRC-16/CCITT-FALSE("123456789") 0x29B1
payload "DL1EGL", run 3        10C7051CC00000032C6C
  as bytes                     10 C7 05 1C C0 00 00 03 | CRC 2C 6C
audio "DL1EGL", run 3, 8000 Hz 35032 samples, sum of squares 8505.0258
  samples 4000..4005           -0.778686 -0.327081 0.617219 0.787136 0.000000 -0.696550
```

The samples are those of the audio after scaling to a peak of 1 (section 16.5).
They check pulse shape, timing and subcarrier in one go.

### 16.8 The reference program

`tools/qtoc_reference.py` is a small encoder and decoder in Python that needs
nothing but numpy. We wrote it from this chapter alone, without any part of
StyXmtr. It produces the same signal as StyXmtr sample by sample, and a test
checks that with every build.

```
python qtoc_reference.py encode DL1EGL 3 qtoc.wav --rate 48000
python qtoc_reference.py decode recording.wav
python qtoc_reference.py selftest
```

`encode` writes one frame as a WAV file. Fed into an SSB transmitter in USB, it
is a QTOC frame on the dial frequency. Only transmit in the ranges from 16.1.

`decode` reads the audio of an SSB receiver in USB: a mono WAV file at any
sample rate, at least 4.6 s long with the whole frame in it. It prints callsign,
run number, the start of the frame and how far the subcarrier sits from 1500 Hz.
It searches ±600 Hz wide (`--search` changes that) and reads frames from about
25 dB-Hz C/N0.

`selftest` checks the values from 16.7 and reads a noisy frame.

## 17. Appendix: The ALT-Modem

The ALT-Modem (Adaptive LDPC Transfer, section 7.9) is openly documented. With the
details in this chapter you can build your own transmitter and receiver that works
together with StyXmtr. The values come from the source code
(`src/dsp/datalink*.cpp`, for the picture format `src/app/strip_picture.cpp`, for
answering automatically `src/app/file_modem.cpp`). A test recomputes the check
values in 17.9 with every build.

The method is free. Anyone may rebuild it without asking, in their own programs too.
Nothing is encrypted, and every block names the callsign of the sender. The source
code of StyXmtr is public at github.com/DL1EGL/StyXmtr. There you will also find a
small reference program in Python, `tools/alt_modem_reference.py` (section 17.10).

### 17.1 Overview

| Quantity | Value |
|---|---|
| Modulation | one carrier, BPSK, QPSK, 8PSK or 16APSK |
| Symbol rate | 2100 symbols/s |
| Pulse shape | root raised cosine, roll-off 0.2, ±12 symbols long |
| Centre in the audio | 1550 Hz |
| Occupied bandwidth | 2520 Hz, from 290 to 2810 Hz above the transmit frequency (USB) |
| Error protection | LDPC at rate 1/2, 2/3 or 3/4, codeword of 16200 or 3240 bits |
| Transmission | a row of blocks without pauses, 0.50 to 8.65 s per block |

StyXmtr sends the audio in USB-D, that is without equalizer and compressor. In LSB-D
it is mirrored, and the other station then has to set LSB too. A receiver need not
know level, stage or carrier phase, everything is in the signal.

This is how a transmission is made: file name and file become a string of bytes, the
**transfer** (17.2). The sender cuts it into pieces and packs each into a block
(17.3). The bits of the block are scrambled, given error protection and reordered
(17.4, 17.5). They become symbols, known symbols for the receiver are added (17.6),
and the result is the audio (17.7).

Throughout this chapter, numbers of several bytes begin with the highest byte, and
bytes with the most significant bit. CRC-32 is the checksum that ZIP and PNG use as
well (polynomial 0x04C11DB7, reflected, start value and final XOR 0xFFFFFFFF).

Fixed random numbers are needed in several places. They come from a small generator
(xorshift32) that begins with a different seed for each purpose:

```
next():                                  # 32-bit unsigned, state = seed at first
    state ^= state << 13
    state ^= state >> 17
    state ^= state << 5
    return state
```

### 17.2 The transfer

| Bytes | Content |
|---|---|
| 1 | length L of the file name, 0 to 80 |
| L | file name in printable ASCII (0x20 to 0x7E). StyXmtr replaces other characters with "_" and shortens names that are too long before the extension |
| rest | the file, unchanged |

The transfer has an **id**: the CRC-32 over all its bytes. So the same file with the
same name always has the same id. All positions in this chapter count from the length
byte, which has position 0.

StyXmtr accepts files up to 4 MiB (4194304 bytes) and rejects empty ones. It keeps
pictures (JPEG, JPEG 2000, PNG, GIF, BMP, AVIF and the format from 17.11) and the
extensions `.txt`, `.adi`, `.csv`, `.gpx` and `.pdf`. It discards everything else. Its
own pictures it usually scales down and sends in the format from 17.11. A JPEG or
JPEG 2000 file that is already smaller goes out unchanged.

A **message** is an ordinary file with the extension `.txt`. StyXmtr sends 200
characters at most and shows text files up to 1000 bytes as messages. The text is
UTF-8 or Windows-1252: what is not valid UTF-8, StyXmtr reads as Windows-1252. The
name is up to you. StyXmtr takes date and time in UTC and a hyphen, for example
`261227143000-.txt`.

### 17.3 The block

Every block stands on its own. It says which transfer it belongs to and where its
bytes go. Blocks may therefore arrive in any order, arrive twice, or be sent again
later at another stage.

The payload of a block:

| Bytes | Content |
|---|---|
| 1 | format: 0x10 for a piece, 0x11 for a spare block (see below). Discard other values |
| 4 | id of the transfer |
| 3 | length of the whole transfer in bytes |
| 3 | position of this piece |
| 2 | length of this piece, at least 1 |
| 9 | callsign, 12 characters of 6 bits each |
| … | the piece, then zero bytes up to the fixed size |
| 4 | CRC-32 over everything before it, including the zero bytes |

In the callsign 0 stands for "no character", ends it and fills up the rest. 1 to 26
are A to Z, 27 to 36 the digits 0 to 9, 37 is "/". 38 to 63 do not occur, StyXmtr
skips them. "DL1EGL" gives 4, 12, 28, 5, 7, 12 and six times 0.

How much fits depends on stage and block length. n are the bits of the codeword, k the
data bits in it. **Piece** is the greatest length of the piece, the payload minus 26:

| Mode number | Mode | n | k | Payload, bytes | Piece, bytes | Symbols | Duration |
|---|---|---|---|---|---|---|---|
| 0 | BPSK 1/2 | 16200 | 8100 | 1012 | 986 | 18160 | 8.65 s |
| 1 | BPSK 1/2 | 3240 | 1620 | 202 | 176 | 3760 | 1.79 s |
| 2 | QPSK 1/2 | 16200 | 8100 | 1012 | 986 | 9160 | 4.36 s |
| 3 | QPSK 1/2 | 3240 | 1620 | 202 | 176 | 1960 | 0.93 s |
| 4 | QPSK 3/4 | 16200 | 12150 | 1518 | 1492 | 9160 | 4.36 s |
| 5 | QPSK 3/4 | 3240 | 2430 | 303 | 277 | 1960 | 0.93 s |
| 6 | 8PSK 2/3 | 16200 | 10800 | 1350 | 1324 | 6160 | 2.93 s |
| 7 | 8PSK 2/3 | 3240 | 2160 | 270 | 244 | 1360 | 0.65 s |
| 8 | 16APSK 2/3 | 16200 | 10800 | 1350 | 1324 | 4660 | 2.22 s |
| 9 | 16APSK 2/3 | 3240 | 2160 | 270 | 244 | 1060 | 0.50 s |
| 10 | 16APSK 3/4 | 16200 | 12150 | 1518 | 1492 | 4660 | 2.22 s |
| 11 | 16APSK 3/4 | 3240 | 2430 | 303 | 277 | 1060 | 0.50 s |

The payload becomes bits and fills the first of the k data bits. Bits left over at the
end, because k is not a multiple of 8, are 0.

Which blocks you choose is up to you. StyXmtr sends long blocks at the chosen stage.
The rest goes out in short blocks, one mode further up in the table (after QPSK 3/4
that is QPSK 1/2, BPSK 1/2 stays as it is), if together they have fewer symbols than
one long block.

**Spare blocks** are optional. Each one replaces any block that got lost. Think of a
checksum from which a missing piece can be worked out: with two spare blocks it is two
pieces, no matter which. A transmitter may leave them out, and a simple receiver may
skip them. They are built as above, with these differences: the format is 0x11. Instead
of the position stands the number r of the spare block, from 0. The length is S, and
instead of the piece follow S bytes worked out from the whole transfer (Cauchy code):

```
K = ceil(total / S),   piece i = bytes i*S .. i*S + S-1 of the transfer, then zeros
spare block r = 0, 1, ...:
    byte j = sum over i = 0 .. K-1 of  (piece i)[j] * inverse((255 - r) XOR i)
GF(256), polynomial 0x11D:  a + b = a XOR b,   2 * a = a << 1, XOR 0x11D if above 255
K + number of spare blocks <= 256
```

S is up to you as long as it fits into the block. StyXmtr takes the largest piece of the
stage from the table and appends the spare blocks as long blocks of the same stage. With
10 or 20 % it sends that share of K, rounded. From K = 256 on, and when it sends parts
again, it sends none.

### 17.4 Scrambling and error protection

First the k data bits are **scrambled**: each bit is XORed with the uppermost bit of
the next random number, seed 5, starting afresh for every block. The zero bits left
over at the end are scrambled too.

Then comes the **LDPC code**. It appends m = n − k parity bits to the k data bits. The
data bits are divided into groups of Z bits each. For every group the table in 17.5
gives a row of numbers t:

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

For the receiver this means: check i covers all data bits that act on sum[i], plus
parity[i] and, except for i = 0, parity[i−1]. Together they always give 0.

Finally the n bits are **reordered**, so that a short disturbance hits many places of
the codeword only a little:

```
place = [0, 1, ..., n-1],   seed 4
for i = n-1 down to 1:
    j = next() mod (i + 1)
    swap place[i], place[j]
sent[place[i]] = codeword[i]                          # i = 0 .. n-1
```

### 17.5 The tables of the six codes

Every group is a row of numbers. The first groups each have a line of their own, then
follow groups of three numbers, separated by "|". The brackets say how many groups
have which length. The groups count from left to right and from top to bottom.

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

### 17.6 The symbols of a block

| Symbols | Part |
|---|---|
| 96 | preamble: known QPSK symbols, seed 4024 |
| 64 | mode number, BPSK |
| then 90 and 10 in turn | 90 data symbols, 10 pilots, until all n bits are sent |

Every block ends with 10 pilots. The next one follows at once, without a pause.

**Mapping of the bits.** Each symbol takes 1, 2, 3 or 4 bits from `sent`, the first
being the most significant. The angles in degrees; the magnitude is 1 except with
16APSK:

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

**Preamble and pilots** are QPSK symbols. Their value from 0 to 3 is the uppermost two
bits of the next random number. The pilots have seed 3 and run on through the whole
block: the first 10 values for the first group, the next 10 for the second. Every
block starts from the beginning again.

**The mode number** m is in the table in 17.3. It is sent as one of twelve Walsh
sequences. These are sequences of 64 signs, any two of which differ in exactly half of
the places, so they can be told apart even with a weak signal:

```
for i = 0 .. 63:                                      # seed 2, m = mode number
    r      = next() >> 31
    w      = (number of ones in (m AND i)) mod 2
    out[i] = -1 if r != w else +1
```

### 17.7 The waveform

The symbols of all blocks form one row of N symbols. Each is shaped with a root raised
cosine pulse, and the whole is moved to 1550 Hz:

```
T = 1 / 2100 s,   b = 0.2
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(u) otherwise  = (sin(pi u (1-b)) + 4 b u cos(pi u (1+b))) / (pi u (1 - (4 b u)^2))
h(u)            = 0  for u < -12 and for u >= 12      (u in symbols)

x(t) = sum over i = 0 .. N-1 of  symbol[i] * h(t/T - 12 - i)
a(t) = Re( x(t) * exp(j 2 pi * 1550 Hz * t) ) / max |x|       (t = 0 at sample 0)
```

The row lasts (N + 24) / 2100 seconds, rounded down to whole samples. Before it
StyXmtr sends 0.4 s of silence, so that the transmitter is certain to be on, and 0.2 s
after it. The sample rate is up to you, StyXmtr uses 16000 Hz. "max |x|" is the
highest peak of the envelope, taken over these samples. StyXmtr drives to 0.891 of it
(−1 dBFS). Do not clip the signal, that costs margin, above all with 16APSK.

### 17.8 Receiving

How a receiver works is up to you. This is how StyXmtr does it, and it is easy to
rebuild:

1. Mix the audio from 1550 Hz to 0 Hz and filter it with the same root raised cosine
   pulse. Four samples per symbol are enough.
2. Look for the preamble: compare with the 96 known symbols at every place. So that a
   frequency offset does no harm, StyXmtr adds up 8 symbols at a time and then tries
   offsets up to ±64 Hz in steps of 8 Hz. What counts is the share of the energy that
   fits the preamble. So that a larger offset does no harm either, it looks in five
   bands side by side, shifted by 0, ±128 and ±256 Hz. Each needs a filter of its own,
   because with too large an offset the filter cuts into the signal.
3. Read the mode number: try all twelve sequences. Together with the preamble they
   also give the offset to within 1 Hz. Now the length of the block is known.
4. Once the block is complete, find the clock, the exact frequency and its drift from
   preamble, mode number and pilots. The clock matters: if the sound cards differ by
   50 ppm, that is already 0.9 symbols at the end of the longest block. StyXmtr makes
   up for as much as 60 ppm.
5. Keep estimating the carrier phase from the known symbols and turn it back.
6. From every data symbol work out a probability for each bit, undo the reordering and
   decode the LDPC code iteratively (belief propagation).
7. If that does not work out, the provisional bits help: with them the phase can be
   estimated better, then decode once more. StyXmtr does this up to four times.
8. Undo the scrambling, check CRC-32 and format, and write the piece to its position.
9. If there are at least as many spare blocks with the same S as pieces (of S bytes each)
   with something missing, those can be worked out: take the known pieces out of every
   spare block, then solve the linear equations in GF(256). There is always exactly one
   solution.

Once all bytes of a transfer are there, their CRC-32 must give the id. Otherwise
discard them. Several transfers may take turns, StyXmtr keeps the last eight. Do not
trust any number from the block before you have checked it: the length of the piece
must fit into the block, position plus length into the transfer (for a spare block:
K + r at most 255), and that must not be
larger than 4 MiB plus the name. The file name can be dangerous too, for example with
a path in it.

For StyXmtr the two stations together may be at most about 320 Hz off frequency, and
the frequency may wander by up to 1.5 Hz per second. The next table gives the S/N
needed in 3 kHz bandwidth. At these values 1500 of 1500 blocks arrived in the
simulation, with white noise, up to ±30 Hz offset, ±0.5 Hz/s drift and ±20 ppm clock
error:

| BPSK 1/2 | QPSK 1/2 | QPSK 3/4 | 8PSK 2/3 | 16APSK 2/3 | 16APSK 3/4 |
|---|---|---|---|---|---|
| −2.8 dB | 0.3 dB | 3.4 dB | 6.0 dB | 8.3 dB | 10.0 dB |

**Requesting missing parts.** A request is an ordinary transfer with the file name
`req.alt`. The callsign in the block says who is asking. The file contains:

| Bytes | Content |
|---|---|
| 1 | format, always 0x01 |
| 4 | id of the transfer it is about |
| 3 | its length in bytes |
| 3 + 3 each | position and length of every missing part |

There are 1 to 100 parts, ascending, with a gap between them. If there are more gaps,
the last part reaches to the end of the last gap. StyXmtr sends requests with QPSK
1/2, or with BPSK 1/2 if the picture came that way. The rule from 17.3 applies to the
blocks, so short requests go out as a short block in BPSK 1/2. Whoever sent the file
then sends these bytes in new blocks with the same id, at any stage. StyXmtr goes one
stage sturdier than before.

**Requesting and resending automatically.** Both are optional. In StyXmtr the
operator turns them on with **REQ Auto** and **REQ Ack Auto**. If your program does
this too, it is best to keep to the same times, so that stations do not transmit
over each other:

* **Requesting:** After the end of the transmission, wait 4 s plus a random time of
  up to 3 s. If a transmission starts meanwhile, wait again after it. At most two
  requests go out per transfer. If the first brought nothing new, the second follows
  15 s after its end at the earliest, plus the same wait as before the first. The 15 s
  count anew after every signal of another station. If parts of several transfers are
  missing, StyXmtr asks for them in turn, each with a request of its own and with the
  same waits in between.
* **Resending:** Wait until no ALT-Modem signal has been heard for 9 s. That is
  longer than the wait before a request. This way all stations can ask, and one
  transmission with all the parts wanted serves them all. StyXmtr resends
  automatically three times per transfer at most.
* **Only the station that is meant:** StyXmtr keeps its last eight transfers ready.
  If it does not know the id, or a part lies outside the file, it stays silent. If
  something is missing from a request itself, nobody asks for it again.
* **Same frequency:** StyXmtr only answers if the frequency it is set to is no more
  than 100 Hz away from the one the transfer was on.

Through a satellite you hear yourself. StyXmtr therefore ignores everything that
arrives during its own transmission and up to 1 s after it. Only in the self-test
does it treat its own transmission like that of another station. For your program,
too, this is a good way to check requesting and resending without a second station.

### 17.9 Test values

With these values you can check your own transmitter step by step:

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

The samples apply to the row alone, without the silence before and after it, computed
with max |x| = 1 (17.7). They check pulse shape, timing and carrier all at once.

### 17.10 The reference program

`tools/alt_modem_reference.py` is a small encoder and decoder in Python that needs
only numpy. It was written from this chapter alone, without any part of StyXmtr. We
have checked it against StyXmtr in both directions.

```
python alt_modem_reference.py encode photo.jp2 DL1EGL 1 alt.wav --rate 48000
python alt_modem_reference.py encode photo.jp2 DL1EGL 1 alt.wav --reserve 10
python alt_modem_reference.py decode recording.wav --out folder
python alt_modem_reference.py request recording.wav DL2XYZ request.wav
python alt_modem_reference.py encode photo.jp2 DL1EGL 0 again.wav --parts 1404..4211,20500..20999
python alt_modem_reference.py pack photo.jpg photo.sxp --quality 50
python alt_modem_reference.py unpack photo.sxp photo.png
python alt_modem_reference.py selftest
```

`encode` writes a transmission as a WAV file: file, callsign, stage from 0 (BPSK 1/2)
to 5 (16APSK 3/4). Fed into an SSB transmitter in USB, it is an ALT-Modem transmission
on the dial frequency. Without `--rate` it has 48000 samples per second. `--reserve`
appends spare blocks, in percent of the long blocks.

`decode` reads the audio of an SSB receiver in USB from a mono WAV file. It names
every block with stage, callsign and position, and with `--out` stores the complete
files. It is meant for recordings, not for live reception. We read four recordings
made over QO-100 with both: with QPSK and 8PSK the same files came out, with marginal
16APSK StyXmtr read one more block in two of them.

`request` looks for the last incomplete transfer in a recording and writes the
request for it, with the callsign of the station that asks. `encode` with `--parts`
is the answer: it sends only these bytes of the transfer again. The positions are in
the output of `decode`. File and file name must be the same as the first time,
otherwise the id changes. The program does not answer by itself.

`selftest` checks the values from 17.9 and reads a noisy transmission at every stage,
plus one with two blocks missing.

`pack` and `unpack` convert pictures to the format from 17.11 and back. `unpack` also
takes a file that ends halfway and shows what can be seen up to there. Only these two
also need Pillow 11.3 or later, because it contains an AV1 codec.

### 17.11 The picture format

To the ALT-Modem a picture is a file like any other, so you can send JPEG or PNG as
well. For its own pictures StyXmtr uses a format that already shows something while it
arrives: a small **preview** of the whole picture, then the sharp picture in horizontal
**strips**. Each part can be read by itself. A gap therefore only costs the strip it
lies in.

The file name ends in `.sxp`, but the format is recognised by its first four bytes:

| Bytes | Content |
|---|---|
| 4 | Mark “SXP1” (53 58 50 31) |
| 2 | Width W in pixels |
| 2 | Height H in pixels |
| 2 | Height S of a strip, even and at least 16 |
| 3 | Length of the preview in bytes |
| 3 each | Length of every strip in bytes, from top to bottom |
| … | the preview |
| … | the strips, from top to bottom |

There are H / S strips, rounded up. All are W pixels wide and S pixels high, the last
one as high as what remains. The preview has a quarter of the width and of the height,
also rounded up. A picture may have at most 8192 pixels per side and 16 million pixels
in all.

The preview and the strips are each a single still picture in **AV1**, as found in AVIF
files:

* 8 bits per colour, colour resolution 4:2:0. Each colour value lies in the middle of
  its four pixels.
* sRGB colours, converted with the matrix from BT.601, full range 0 to 255. This always
  applies, whatever the AV1 header says.
* Every OBU, that is every section of the AV1 data stream, states its length. StyXmtr
  leaves out the temporal delimiter at the start (12 00), as it says nothing here.

How hard you compress is up to you. The receiver needs none of the following values.
They only help if your pictures are to be about as large as those of StyXmtr:

* Strips 64 pixels high. With 128 pixels you save around 4 % of the data, but the
  picture turns sharp in coarser steps. With 32 pixels it takes 16 to 19 % more.
* Encoder libaom with `tune=iq`, `cpu-used` 6 and a fixed quantizer from 0 to 63: 60
  for *Low*, 52 for *Normal*, 44 for *High* and 46 for the preview.
* At most 0.3, 0.6 or 1 bit per pixel for the whole file. If it is larger, StyXmtr
  raises the quantizer of the strips in steps of 3 until it fits or 63 is reached.

This is how a receiver shows the picture: once the header and the lengths are there, it
knows where every part lies. When the preview is complete, it enlarges it to the whole
picture. Every complete strip goes on top in its place. Here too, check every number
before you allocate memory, and discard parts whose size does not match the header.

For testing, a picture of 32 × 32 pixels in two strips, 140 bytes long:

```
5358503100200020001000002D0000260000260A081808BF6880868342322117878786218492
493E454000903EB0D3FD8AFADE26CCE04E70A5B3EB6594A61A120A091810FFED1010D0684032
1917878786218492493E400000AEBC3B178082A6FBBDED131ED00A091810FFED1010D0684032
1917878786218492493E400000AEBC3B177CB5818CC9051594D0
```

The preview begins at byte 19, the strips at 64 and 102. The upper half has the colour
RGB 200, 40, 40, the lower half 30, 60, 190. Your result may differ by 1, depending on
rounding.
