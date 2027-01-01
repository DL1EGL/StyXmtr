# How StyXmtr is built

This is the map. It tells you which part does what and where to look. The detailed signal path, stage by stage with file and line references, is in [docs/Signal-Flow-Plan.md](docs/Signal-Flow-Plan.md).

## The idea in one paragraph

The user interface never talks to the Pluto directly. It talks to a *rig*, and it calls the rig by name: `call("set_frequency", …)`, `call("set_ptt", …)`. These names are the wire protocol that LogRunner also uses (`contract/api.json`). Behind the name sits either the real rig in the same process, a rig on another computer over TCP, or a fake. The user interface cannot tell them apart, and that is on purpose: the same code runs on a desktop with the Pluto on USB, and on a laptop whose Pluto hangs off a Pi in the garden.

## Layers

The C++ code is split into static libraries. Each one may only use the ones to its left:

```
wire ← base ← core ← dsp ← iq ← device ← rig ← service ← app
                       ↖ pathcheck
```

| Library | Folder | What it holds |
|---|---|---|
| `styxmtr_wire` | `src/wire` | Wire protocol: framing, a JSON writer that matches Python's `json.dumps` byte for byte, the `Value` type. No Qt. |
| `styxmtr_base` | `src/base` | Logging that never blocks, named threads with CPU time, loading optional libraries at run time. |
| `styxmtr_core` | `src/core` | Configuration, bands, the QO-100 band plan and LO planning, registration keys (Ed25519 verification), numbers as text. |
| `styxmtr_dsp` | `src/dsp` | All signal processing: receive chain, transmit chain, waterfall, beacon tracking, decoders. Pure computation, no device. |
| `styxmtr_iq` | `src/iq` | I/Q files (raw and WAV/RF64) and level measurements. |
| `styxmtr_device` | `src/device` | The Pluto behind a thin `Backend` interface (libiio, RTL-SDR stick, Airspy HF+, memory, synthetic transponder), TX safety, PTT outputs, serial lines, MQTT. |
| `styxmtr_rig` | `src/rig`, `src/txcal` | The rig: `PlutoRig` (real), `FakeRig` (answers like the Python fake), `RigHub` (one rig, many views). `src/txcal` holds the safety rules and the run of the TX offset calibration behind a small `Port`, so the run is tested without a device. |
| `styxmtr_service` | `src/service` | The network service: server, sessions, mDNS announcement. |
| `styxmtr_pathcheck` | `src/pathcheck` | The path checker, on top of `dsp`. |
| `styxmtr_ui` | `src/app` | The Qt user interface: C++ objects for QML, the QML files, audio, MIDI, the MX Creative Console, rigctld, TCI, RigMirror, the StyXmtr-Reporter. |

The programs on top: `styxmtr` (the application, `src/app/main.cpp`), `styxmtr-service` (`src/app/service_main.cpp`) and a few measuring tools from `tools/`.

A dependency against this direction shows up at the latest when GNU ld links on Linux; MSVC would let it pass.

## Three ways to reach a rig

`app::RigClient` (`src/app/rig_client.h`) is what the user interface holds. It has two implementations:

- **`LocalRig`**: the rig lives in the same process. Normally that is a view of a `RigHub`, which owns the one real `PlutoRig`.
- **`RemoteRig`**: a service on the network (`styxmtr-service --net`, or LogRunner's Python service). It speaks the wire protocol over TCP, pings every 0.5 s and gives up after 15 s of silence.

The third way goes the other direction. With sharing turned on (`app/share_host.h`), the application runs the service on its own `RigHub`, so guests such as LogRunner or a second StyXmtr can use the rig this window has open. `RigHub` (`src/rig/hub.h`) sets the rules: every view gets every waterfall line and its own audio reader, and whoever pressed PTT last owns it.

## Simplex and the PTT output of a radio

Both belong to the radio (`app/radio_profiles.h`) and go into the configuration when it opens (`Radio::applyTransmitter`): `simplex` and `ptt_output`. In simplex the rig does on QO-100 what it always does on a direct band (`PlutoRig::deafWhileTransmitting`): the receive chain rests, silence goes out and no sweeps arrive, until the transmit buffers have run empty. Only the beacon is still followed, because it also holds the transmit frequency. `ptt_output` is `power` (the firmware keys by itself), `mio` (Pluto Plus, `device/mio.h`), `usbrelay`, or `mio+usbrelay` when USB relays are switched on as well (`device/joint_ptt.h`): relays first, pin last, and if one fails nothing is transmitted.

## An RTL-SDR stick instead of the Pluto

An address `rtl:0` (or `rtl:<serial number>`) opens an RTL2832 stick instead of the Pluto: `device::RtlBackend` (`src/device/rtl_backend.h`) on librtlsdr. `device::openBackend` picks the backend by the address. In the application it is the model „RTL-SDR“ of a radio (`app/radio_profiles.h`), always a receiver on USB. The rig refuses to transmit as well: `makeRig` creates it without permission, whatever the application says, and `Backend::isPluto()` keeps the AD9361's FIR and target state out of it. The RTL2832 has no sample rate between 300 and 900 kS/s, so 0.768 MS/s is taken at twice the rate and halved in the backend. The gain follows the tuner's table, and the AGC is our own, because the tuner's automatic does not report its gain. The stick forgets its clock correction, so it is written at every connection. The USB stream runs from the first connection on and is only muted in between; on Windows even closing leaves the stick open for the next connection (`RtlStream`), because librtlsdr itself crashed there in about one of twenty stops.

## An Airspy HF+ Discovery

An address `airspyhf:0` (or `airspyhf:<serial number>`) opens an Airspy HF+ through `device::AirspyHfBackend` (`src/device/airspyhf_backend.h`) on libairspyhf, built like the stick; both load their library with `device::loadOptionalLibrary`. It runs at 768 kS/s only. The reach of every device is in one place, `bands::reachOf`: 0.5 kHz to 31 MHz and 60 to 260 MHz here, and a lowest LO of 200 kHz, because the library silently clamps anything below about 180 kHz. `hardwaregain` counts in steps of 6 dB: 48 dB is no attenuation, 54 dB adds the preamplifier, whose digital compensation in the library is undone so that the level follows the gain. The clock correction is added to the factory calibration and lasts until the device is closed; nothing is ever written into its flash.

`bands::receiveOnlyBands` holds the amateur bands StyXmtr only receives on. `bands::directBands` stays the list of where the transmitter may go; a band never belongs into both.

## A Web-SDR

Published builds do not offer it: without the CMake option `STYXMTR_WEBSDR` the model is missing in the list, and a stored Web-SDR stays as it is but is not opened (`RadioProfiles::webOffered`). The code is always built and tested.

An address `web:<as in the browser>` is not a device: a KiwiSDR, an OpenWebRX or an UberSDR delivers finished audio and a finished spectrum instead of I/Q. So it does not sit below the rig but takes its place: `app::WebRig` (`src/app/web_rig.h`) is a `rig::Rig` of its own in the application, because only the application links QtWebSockets. Behind it stands a `web::Receiver` (`src/app/web_receiver.h`), one class per protocol (`web_kiwi`, `web_openwebrx`, `web_ubersdr`); `web::detect` asks the server for known pages and finds out which one it is. Receiver, sockets and processing live in one thread with an event loop. What the program asks goes there as a posted call, and tuning and view at most every 50 ms, so that turning the VFO does not flood a public receiver.

The distant receiver tunes, filters and demodulates. `WebRig` resamples its audio from the exact reported rate to 48 kHz, runs noise reduction, limiter and squelch over it, cuts the waterfall out of the spectrum and takes the S/N from there. Whatever needs I/Q is not in `names()`, so the interface leaves it out. Settings that have no effect here are accepted in silence, otherwise the program would forget them for the other radios. A connection that breaks off is reported through `Rig::gone()` and not opened again by itself, because many public receivers limit the time. It is never shared through the hub.

## From the antenna to the speaker

1. `device::IioBackend` reads I/Q blocks from the Pluto through libiio (thread `plutotrx-rx`).
2. `PlutoRig`'s processing thread (`plutotrx-dsp`) runs `dsp::RxChain` and `dsp::Spectrum`. The chain has NCO, decimator, resampler, channel filter, AGC, demodulation, noise reduction and limiter; WFM takes its own wide branch (`dsp/wfm.h`). Beacon tracking runs in its own thread (`plutotrx-bake`) and slides its correction smoothly into reception.
3. Waterfall lines go out through a callback into a small queue. Nobody polls for them.
4. The audio leaves the chain at 48 kHz. Every reader opens its own buffer at the rate it asks for (`Rig::openAudio`); towards LogRunner the wire carries 16 kHz.
5. `app::AudioOut` pulls 48 kHz audio with `readAudio` from its feed thread and plays it through miniaudio. On the way, the recorder gets a copy.

On the network, the rig waits at least 2 ms before asking for the next block (`kNetRefillGapMs` in `device/backend.h`). An ADALM-Pluto behind a USB Ethernet adapter otherwise loses small packets from the computer, and every loss costs a good 200 ms of audio.

## From the microphone to the Pluto

1. `app::AudioIn` records the microphone at 16 kHz. `app::Transmit` applies the microphone equalizer (`dsp/mic_eq.h`) and, if switched on, Mic NR.
2. `Transmit` sends the PCM to the rig with `writeTx`. In the rig, `TxAudioFeed` (`rig/tx_feed.h`) converts it to the chain's rate.
3. `dsp::TxChain` (thread `plutotrx-tx`) first shapes the audio in its `TxAudioChain`: highpass, presence, compressor, clipper, bandpass, safety limiter (`dsp/txaudio.h`).
4. Then it turns the audio into I/Q for the Pluto: sideband, envelope, ALC, upsampling and NCO, limiter. Tuning happens only in the NCO; the TX LO stays put.
5. `device::TxGuard` in `device/safety.h` keys the transmitter. **This is the only place where the Pluto's power is raised.** It has two locks that work independently, plus a watchdog.

On the network, the service adds its own safety net: two seconds without a sign of life from the client, and it releases the PTT (`kPttWatchdogS` in `service/server.h`). After 15 s the connection counts as gone.

## Threads

Every thread has a name you can see in Task Manager or `top -H`, and its CPU time can be queried over the wire (request `threads`). The main ones:

| Thread | Where | Job |
|---|---|---|
| GUI thread | Qt | QML, `Radio`, all calls to the rig except `open` |
| `plutotrx-rx` | `rig/pluto_rig.cpp` | reads I/Q from the Pluto |
| `plutotrx-dsp` | `rig/pluto_rig.cpp` | receive chain, waterfall, detail view |
| `plutotrx-bake` | `rig/pluto_rig_beacon.cpp` | beacon tracking |
| `plutotrx-tx`, `plutotrx-ptt` | `rig/pluto_rig_tx.cpp` | transmit stream, PTT sequence |
| `plutotrx-watchdog`, `plutotrx-lo-off` | `device/safety.cpp` | TX guard |
| `plutotrx-audio-feed`, `plutotrx-mic` | `app/audio_out.cpp`, `app/audio_in.cpp` | audio in and out |
| `pluto-session` | `service/session.cpp` | one network session; its calls run in a pool of 8 threads |
| `pluto-log` | `base/log.cpp` | writes the log, so a log line never blocks |

On Windows the threads also differ in priority (`threads::setPriority`), so that a busy computer with few cores delays the right things. The I/Q streams, audio, keying and the TX guard come first, then the receive chain. The beacon search and the multimedia beacon lower themselves while they compute, and so does the transcription where it runs on a single thread. It uses the real cores less one, at most eight.

Short-lived helper threads exist for Auto-VFO, Auto-RIT, the roger peep, the CW hang time and the end of a RADE transmission. `Radio::open` runs in its own thread, because opening the device can take seconds.

## The user interface

`app::Radio` (`src/app/radio.h`) is the only bridge between QML and the rig. QML reads its properties and calls its `Q_INVOKABLE` methods, and Radio calls the rig by name. `app::Transmit` does the same for the transmit section. Everything that controls the rig from outside (rigctld, MIDI, the console, the foot switch, the CW inputs) goes through one adapter, `RigctldPort` (made by `makeRigctldPort` in `app/rigctld_port.h`), into the same Radio methods. That way a turn of a MIDI knob behaves exactly like a turn of the mouse wheel.

`app::RigMirror` (`app/rig_mirror.h`) goes the other way: it posts the state of the rig to rigmirror.de and never operates it. What may leave the computer is one list, `mirror::snapshotOf`; everything else stays here. `STYXMTR_RIGMIRROR_URL` points it at a test server on this computer. Public builds leave it out: only with the CMake option `STYXMTR_RIGMIRROR=ON` does it appear in the settings and send anything.

`app::Reporter` (`app/reporter.h`) is the StyXmtr-Reporter: it tells the website which QO-100 frequency this station listens on. What goes out is `report::snapshotOf`: callsign, receive frequency and mode, nothing for a simulated receiver, during I/Q playback or outside the narrowband transponder. `STYXMTR_REPORTER_URL` points it at a test server on this computer; the tests never reach the website.

The QML lives in `src/app/qml`; `Main.qml` is the window. Colors, sizes and fonts come from the design tokens (`design/`, generated into `styleguide/`). The strings are written in German and translated into five languages (`src/app/i18n`).

## The contract

`contract/` holds the wire protocol as StyXmtr and LogRunner share it: `api.json` (the methods), `WIRE_PROTOCOL.md` (the format), `wire_examples.json` (37 example messages) and `golden.json`. `tst_wire_examples` reads every example and writes it back byte for byte.

LogRunner's service tests can run against this program. From a LogRunner checkout next to this one:

```
cd ..\LogRunner
set PATH=C:\Qt\6.8.3\msvc2022_64\bin;%PATH%
.venv\Scripts\python.exe -m pytest tests\test_pluto_contract.py tests\test_pluto_process.py tests\test_pluto_bridge.py --service-exe="..\StyXmtr\build\windows\styxmtr-service.exe"
```

## Ported from Python

Most of `dsp`, `device`, `rig` and `service` is a port of *plutotrx*, the Python predecessor in the AdalmPluto project. plutotrx itself is not published; the header comments still name the Python file each part comes from, so the origin stays traceable. The tests check the C++ code against reference values that the Python version produced (`tests/data/`, written by the `tools/make_*_vectors.py` scripts). Those files are a frozen reference: the tests compare against them, and nobody needs the Python tools to work on StyXmtr.

Where the beacon tracking decides at thresholds, it computes exactly like numpy (`dsp/npy.h`: pairwise sum, median, complex division, FFT in float32). Otherwise a hair's difference could make C++ and Python lock onto the beacon at different moments.

## Words you will meet

- **LogRunner**: a logging program by the same author. It can use StyXmtr's rig over the wire protocol; that is where the protocol comes from.
- **Wire protocol, contract**: the messages between a client and the rig (`contract/`). "Call a method by name" means one of these messages.
- **Middle beacon**: QO-100's narrowband transponder carries beacons; the middle one is a PSK beacon whose known frequency lets StyXmtr measure how far the LNB has drifted.
- **LNB drift**: the downconverter at the dish runs on its own oscillator, which drifts with temperature. Without correction, every station would slowly walk across the waterfall.
- **2r2t**: a Pluto firmware mode with two receive and two transmit ports.
- **Golden data**: reference results of the Python version for `tst_dsp`, kept outside this repository (`STYXMTR_GOLDEN_DIR`). Without them those comparisons are skipped.

## Things that surprise newcomers

- **Old names.** Until November 2026 the program was called PlutoTRX. Some names stay, because LogRunner and the Python version use them too: the mDNS service `_plutotrx._tcp.local.`, most thread names (`plutotrx-*`, `pluto-*`), the environment variables `PLUTOTRX_CONFIG`, `PLUTOTRX_LIBIIO_DIR` and `PLUTOTRX_RADE_LIB`, and the configuration folder with `mmbeacon`.
- **Numbers and the system language.** On Linux, Qt adopts the system locale. On a German Pi, `snprintf` once wrote "0,600" and `std::stod` read "0.5" as 0. Numbers therefore go through `core/numtext.h` and `wire/float_chars.h`, which always use a decimal point.
- **`std::from_chars` for `double`** only exists on macOS 26 and later, but StyXmtr runs from macOS 13.3. `wire/float_chars.h` covers the gap.
- **Platform code** sits in files of its own where it is large (`device/serial_lines_win.cpp`, `serial_lines_posix.cpp`, chosen by CMake). Elsewhere `#ifdef _WIN32`, `__APPLE__` and `__linux__` are used, never Qt's `Q_OS_*`, because those only work after a Qt header.
- **Optional libraries are loaded, not linked.** RADE and ONNX Runtime go through `base/dynlib.h`, on Windows only from a full path and never from `PATH`, because Windows ships its own older `onnxruntime.dll` in System32. libiio and LAME are loaded by name and found on the usual search path (`device/iio_backend.cpp`, `app/audio_file.cpp`).

## Where new code goes

- A new DSP block: `src/dsp`, pure computation, with a test in `tst_dsp`.
- A new rig command: `PlutoRig::call` in `rig/pluto_rig.cpp`, the same name in `FakeRig`, and an entry in `contract/api.json` so LogRunner knows it.
- Something the user can see: a property or method on `Radio` (or `Transmit`), then QML. Only use the design tokens for colors and sizes.
- Something that talks to hardware other than the Pluto: `src/device` for the pure logic (testable without the device), `src/app` for the part that opens the port.
