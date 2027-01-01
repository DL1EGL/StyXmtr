# StyXmtr (Pronunciation: /ˈstaɪksmɪtə/)

StyXmtr is a transceiver program for the ADALM-Pluto and the Pluto Plus. It is built for the QO-100 satellite and also covers the Pluto's direct bands (2 m to 13 cm). It is written in C++20 with Qt 6 and runs on Windows, macOS (Apple silicon) and the Raspberry Pi 5. It is written by Claude Code in co-operation with Robert Breuer, DL1EGL.

<img width="1349" height="984" alt="StyXmtr 0.7.1b23" src="https://github.com/user-attachments/assets/4b17e7a3-2870-444d-b53f-6b4ccb31e901" />

The Pluto delivers raw I/Q samples. Everything else happens on the computer: receive chain, waterfall, demodulation, beacon tracking, the transmit chain and the user interface. A separate service program (`styxmtr-service`) offers the same rig over the network. That way a Pi next to the dish can do the radio work while you operate from your desk.

**Status:** pre-release, version 0.8.0 in betas. The user manual is [docs/MANUAL.md](docs/MANUAL.md), with translations into German, Spanish, French, Italian and Portuguese next to it.

**Download:** ready-made builds for Windows, the Mac and the Raspberry Pi 5, the plugin for the Logitech MX Creative Console and the manual as PDF in six languages are on the [Releases](https://github.com/DL1EGL/StyXmtr/releases) page. More about the program: https://logrunner.dl1egl.de/styxmtr

**License:** GNU General Public License, version 3 or (at your option) any later version (`GPL-3.0-or-later`); the full text is in [LICENSE](LICENSE). Copyright © 2026 DL1EGL. The code under `third_party/` keeps its own licenses, listed at the end of this file.

**Registration:** a beta build runs for 90 days from its build date. A full version runs for 30 days from its first start, after that it needs a registration key bound to a callsign (`src/core/licensing.h`).

## What it does

- Receive: USB, LSB, CW, CW-R, USB-D, LSB-D, AM, FM, WFM (FM broadcast, mono) and RADE V1/V2 (FreeDV digital voice, needs an optional library).
- Band scope with waterfall, zoom and a detail view (IF, AF, oscilloscope). The S-meter is referenced to the QO-100 beacon.
- Beacon tracking: finds the middle beacon, follows the LNB drift and corrects reception and transmission.
- Reads the beacon text and the multimedia beacon (DX spots, skimmer, spectra, files).
- Transmit: speech chain, roger peep, VOX, a voice keyer with eight memories, CW from paddles, a straight key or an ESP32 keyer.
- External control: a rigctld-compatible port for WSJT-X and similar programs ([docs/RIGCTLD.md](docs/RIGCTLD.md)), a TCI server that also carries the audio and I/Q data, MIDI controllers, the Logitech MX Creative Console and a foot switch.
- Path checker: sends a test sequence through the transmit chain and back through the receive chain, then scores the result.

## Transmitting safely

StyXmtr raises the Pluto's transmit power in one place only (`device::TxGuard`), with two independent locks and a watchdog. One gap remains: if the StyXmtr process dies while transmitting (a crash, the computer losing power, the network to the Pluto going down), the Pluto keeps its transmit gain, and with `ptt_output = "power"` the transmitter stays keyed. The next time StyXmtr opens the Pluto, it puts it back into its quiet state first (`device::assertQuiet`). What the Pluto radiates in between has not been measured. Keep a way to switch off your power amplifier that does not depend on the computer.

## Building

You need CMake 3.24 or newer, Ninja, a C++20 compiler and Qt 6.8 with Qt Quick, Qt Network, Qt WebSockets and Qt WebEngine. The first build loads libaom (AV1, for the pictures of the ALT-Modem) from the project's release server and checks its SHA-256; it needs Perl and, on x86-64, the assembler `nasm`. Without `nasm` StyXmtr builds as well, but compresses these pictures much more slowly. `CMakePresets.json` has one preset per system. If your Qt lives somewhere else, put your own paths into a `CMakeUserPresets.json`, which git ignores.

### Windows

Visual Studio with MSVC (with its CMake and Ninja) and Qt 6.8.3 under `C:\Qt\6.8.3\msvc2022_64`. The scripts expect Visual Studio 2026 Community (`tools\build_windows.cmd` has the path in line 6); the manual GitHub workflow builds with Visual Studio 2022. Perl comes with Git for Windows; install `nasm` yourself, for example with `scoop install nasm`.

```
tools\build_windows.cmd
```

This builds into `build\windows` and runs the tests. `tools\start_windows.cmd` starts the program with the Qt DLLs on the `PATH`.

### Linux: Raspberry Pi 5 and x86_64 PC (Debian 13 "trixie")

Debian ships Qt 6.8.2. The same packages work on the Pi (aarch64) and on a PC (x86_64). Other distributions need Qt 6.8 or newer; Ubuntu 24.04 ships only 6.4. Install once:

```
sudo apt-get install --no-install-recommends cmake ninja-build g++ \
  qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qt6-declarative-dev-tools \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-window qml6-module-qtquick-templates qml6-module-qtqml \
  qml6-module-qtqml-models qml6-module-qtqml-workerscript libgl-dev \
  qt6-websockets-dev qt6-webengine-dev qml6-module-qtwebengine qml6-module-qtwebchannel \
  libasound2-dev libudev-dev nasm
```

Without `libasound2-dev` the build has no MIDI, without `libudev-dev` no MX Creative Console; CMake only warns. Then:

```
cmake --preset linux
cmake --build --preset linux -j4
ctest --preset linux
```

A build takes a little under a minute on the Pi 5. miniaudio loads ALSA, PulseAudio or PipeWire at run time, so you need no audio development packages.

`tools/build_release_linux.sh` packages a release for the machine it runs on: `StyXmtr-<version>-linux-arm64.tar.gz` on the Pi, `-linux-x64.tar.gz` on a PC. `install.sh` in the archive refuses an archive built for the other architecture and a system with a Qt older than 6.8.

For Linux Mint 22 and Ubuntu 24.04 (Qt 6.4) the archive brings its own Qt: build on Ubuntu 24.04 (so that the glibc fits) with Qt 6.8.3 from aqt (`aqt install-qt linux desktop 6.8.3 linux_gcc_64 -m qtwebengine qtwebchannel qtpositioning qtwebsockets`) and `bash tools/build_release_linux.sh --qt /opt/Qt/6.8.3/gcc_64`. The result is `-linux-x64-qt.tar.gz` (about 140 MB) with Qt's libraries, plugins, QML modules and Qt WebEngine next to the programs; it needs `patchelf`. Its `install.sh` fetches only the system libraries Qt loads, and the update check stays with that kind of archive.

### macOS (arm64)

Qt 6.8.3 installed with aqtinstall under `~/Qt/6.8.3/macos` (with the modules qtwebengine, qtwebchannel, qtwebsockets and qtpositioning), plus CMake and Ninja, for example from Homebrew.

```
cmake --preset macos
cmake --build --preset macos
ctest --preset macos
```

The deployment target is macOS 13.3. One trap: with the macOS 27 SDK, Qt 6.8.3's `lib/cmake/Qt6/FindWrapOpenGL.cmake` links the AGL framework, which that SDK no longer contains. The link then fails with `framework 'AGL' not found` until AGL is removed from that file.

### Optional libraries

StyXmtr builds and runs without them, and the tests skip what is missing. All of them are loaded at run time, not linked.

- **libiio** 0.25/0.26 talks to the Pluto. Install it from your system (on Debian `apt install libiio0`) or name its folder in the environment variable `PLUTOTRX_LIBIIO_DIR`. Without it the program starts anyway, only the real Pluto is unavailable.
- **libairspyhf** talks to an Airspy HF+ Discovery (receive only, address `airspyhf:0`). On Debian `apt install libairspyhf1`, on the Mac `brew install airspyhf`; on Windows put `airspyhf.dll` with `libusb-1.0.dll` and `pthreadVC2.dll` into `~/StyXmtr/AIRSPY` or name the folder with `STYXMTR_AIRSPYHF_DIR`. It is loaded at run time and not shipped.
- **librtlsdr** talks to an RTL-SDR stick (receive only, address `rtl:0`). On Debian `apt install librtlsdr2`, on the Mac `brew install librtlsdr`; on Windows put `rtlsdr.dll` and `libusb-1.0.dll` into `~/StyXmtr/RTL` or next to the program, or name the folder in `STYXMTR_RTLSDR_DIR`.
- A **Web-SDR** (KiwiSDR, OpenWebRX or UberSDR on the Internet, receive only) needs no library. Published builds do not offer it, only a build configured with `-DSTYXMTR_WEBSDR=ON` does.
- **RADE** for RADE V1/V2: `rade_speech`, a thin wrapper around FreeDV's rade_c and parts of Opus. `bash native/rade/build.sh` fetches both at pinned versions and builds the library into `build/rade/` (needs git, CMake and autotools; on Windows the MSYS2 MINGW64 shell). A build folder configured after that finds it there by itself; for an existing build folder pass `-DSTYXMTR_RADE_DEV_DIR=<repository>/build/rade`, or put the library next to the program.
- **ONNX Runtime** 1.32 for the translation of the transcription. The C API headers are in `third_party/onnxruntime`.
- **LAME** (`libmp3lame`) for MP3 recordings.

The CMake variables for RADE, ONNX Runtime and LAME are listed in [tools/README.md](tools/README.md).

## Running

```
styxmtr                      connects as last time; the first time, the synthetic transponder (synth:)
styxmtr --uri ip:192.168.2.1 the Pluto at this address
styxmtr --remote host --token-file key.txt
                             a StyXmtr service on the network
styxmtr --no-tx              transmitting locked (the transmit section stays visible)
styxmtr --null-audio         without a sound card
styxmtr --diagnose           write an error report and open it
styxmtr-service --net        the service on the network (default port 52100)
```

The full list of options is at the top of `src/app/main.cpp` and `src/app/service_main.cpp`. You choose the Pluto or the network service in the connection window, and StyXmtr remembers the choice for the next start.

Where things are stored:

- The settings of the user interface: `~/StyXmtr/StyXmtr.ini` on all three systems (`STYXMTR_HOME` points elsewhere).
- The voice keyer's recordings: `~/StyXmtr/voicekeyer/m1.wav` … `m8.wav` (WAV, PCM, mono, 16 bit, 16 kHz). Recordings from the old place next to the rig configuration (`voicekeyer/StyxMTR`) are copied over once, as long as the new folder does not exist.
- The rig configuration: `~/.plutotrx/config.json`, or `~/LogRunner/plutotrx/AdalmPluto.json` if only that one exists (`PLUTOTRX_CONFIG` points elsewhere). It is only read.
- The service: its key (`schluessel.txt`) and log (`dienst.log`) in `~/LogRunner/pluto-service/` (`LOGRUNNER_HOME` points elsewhere). The key is created on the first start; a client needs the same key, for example with `--token-file`.

## Tests

`ctest` runs eight test programs:

| Test | Covers |
|---|---|
| `tst_json`, `tst_wire_examples` | JSON and the wire protocol, byte for byte against `contract/wire_examples.json` |
| `tst_core` | configuration, bands, QO-100 planning, registration keys, I/Q files |
| `tst_dsp` | the DSP blocks against reference vectors; the golden data set is optional |
| `tst_ptt` | TX safety, PTT sources, foot switch, CW keyer |
| `tst_rig` | the whole rig on a simulated Pluto, in real time |
| `tst_pathcheck` | the path checker |
| `tst_rigmirror` | what goes out to rigmirror.de, and the sender against a local test server |
| `tst_app` | the user interface, offscreen: main window, settings, network, rigctld, TCI, MIDI, console |

`tst_rig` and `tst_app` run in real time and need an optimized build. In a Debug build, or on a busy shared machine, they can fail on timing alone. Point `STYXMTR_HOME` to an empty folder so the tests do not touch your own settings, and set `QT_QPA_PLATFORM=offscreen` so they open no windows.

One test program: `ctest --preset windows -R tst_core`. One test function: run the program directly with its name, for example `build/windows/tst_app sharedRigTakesGuests`.

You can build and test on several machines at once without a CI service. `tools/check_all.ps1` runs the checks on a Windows PC and, over SSH, on a Mac and a Pi; see "Checking without GitHub" in [tools/README.md](tools/README.md).

## Code layout

```
src/wire        wire protocol: framing, JSON, values
src/base        logging, named threads, loading libraries at run time
src/core        configuration, bands, QO-100 plan, registration
src/dsp         signal processing: receive and transmit chains, beacon, decoders
src/iq          I/Q files and measurements
src/device      the Pluto (libiio, simulation), RTL-SDR stick (librtlsdr), Airspy HF+ (libairspyhf), TX safety, PTT outputs, serial lines
src/rig         the rig behind the wire protocol: PlutoRig, FakeRig, RigHub
src/service     the network service: server, session, mDNS
src/pathcheck   the path checker
src/app         Qt user interface (C++ and QML), audio, external control
tests/          the test programs and their reference data
tools/          build, check and measurement tools
contract/       the wire protocol contract shared with LogRunner
firmware/       ESP32 CW keyer
native/rade/    the RADE wrapper library (built separately)
docs/           user manuals, signal flow plan, control matrix
design/         design rules and tokens; styleguide/ holds the generated theme
packaging/      installer files, third-party notices and licenses
```

[ARCHITECTURE.md](ARCHITECTURE.md) explains how the parts fit together. The detailed signal path, with file and line references, is in [docs/Signal-Flow-Plan.md](docs/Signal-Flow-Plan.md).

## Code style

The style is in `.clang-format`. `python tools/format.py` formats `src`, `tests` and `tools`; with `--check` it only lists the files that differ. Code comments are in English. The user interface strings are written in German and translated with Qt Linguist (`tools/update_translations.cmd`).

## Third-party code

- `third_party/mdns/mdns.h` 1.4.3 by Mattias Jansson, public domain (license text next to it).
- `third_party/pocketfft/pocketfft_hdronly.h` from the cpp branch, BSD-3 (version in `COMMIT`).
- `third_party/miniaudio/miniaudio.h` 0.11.22 by David Reid, public domain or MIT-0 (version in `VERSION.txt`).
- `third_party/rtmidi` (RtMidi) and `third_party/hidapi` (hidapi 0.16.0), each with its license file.
- `third_party/onnxruntime`: the C API headers of ONNX Runtime 1.32.0.
- `third_party/openjpeg`: JPEG 2000 for the pictures of digital SSTV, BSD license (its `README.md`).
- `third_party/zstd`: the decoder of Zstandard for the audio of an UberSDR, BSD license (its `README.md`).
- `third_party/onair_hamdrm`: the HamDRM receiver and transmitter of OnAir SDR, GPL-3.0-or-later with an attribution that must stay on the page "Über" (its `README.md`). Based on OnAir by Kristijonas Adomaitis - https://on-air.dev

The full list for the packages is in `packaging/THIRD-PARTY-NOTICES.txt`.
