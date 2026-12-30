# Tools

There are two kinds of tools here. Everyone who builds or measures StyXmtr needs the first kind. Only the author needs the second: those tools expect sibling projects next to this repository (`../LogRunner`, `../AdalmPluto`, `../deps`) or a private key. If you only want to build and test, you can ignore them.

## For everyone

| Tool | Purpose |
|---|---|
| `build_windows.cmd` | Build and test on Windows (loads the MSVC environment, CMake preset `windows`). Expects Visual Studio 18 Community and Qt under `C:\Qt\6.8.3\msvc2022_64`; other paths go into your own `CMakeUserPresets.json`. |
| `start_windows.cmd` | Start StyXmtr from the build folder, with the Qt DLLs on the `PATH`. |
| `update_translations.cmd`, `translations.py` | Refresh the translations: `lupdate`, fill in the texts (with `python` from the `PATH`), `lrelease`. The `.qm` files are in the repository, so the Pi builds without Qt Linguist. |
| `format.py [--check]` | Format the C++ code in `src`, `tests` and `tools` according to `.clang-format`; `--check` only lists the files that differ. Finds clang-format through `CLANG_FORMAT`, the `PATH` or Visual Studio. The code is formatted with clang-format 22; other major versions break some lines differently. |
| `render_icons.qml` | Render the icons from `src/app/icons/*.svg` as PNG. |
| `pathcheck.cpp` → `styxmtr-pathcheck` | Path checker without a Pluto: our own transmit chain into our own receive chain. |
| `calibrate.cpp` → `styxmtr-calibrate` | Measure gain and noise floor on the Pluto. Receive only. |
| `rx_bare.cpp`, `rx_bare.py` | Read the Pluto without service and chain, and measure the block timing. Receive only. |
| `tx_bare.cpp` | Test whether the network carries the TX stream: pushes zeros with the TX LO off and both transmitters closed, by default with RX running alongside like StyXmtr, at 0.768 to 3.072 MS/s, and reports underflows and the highest clean rate. StyXmtr must not be running. |
| `hamdrm_file.cpp` → `styxmtr-hamdrm-file` | Decode digital SSTV (HamDRM) from a recording, WAV or MP3, and check the pictures: `styxmtr-hamdrm-file <recording> [--out <folder>]`. |
| `datalink_file.cpp` → `styxmtr-datalink-file` | The own data mode (`src/dsp/datalink.h`, the ALT-Modem): decode a recording, `styxmtr-datalink-file <recording> [--out <folder>]`; write the audio of a transmission, `--send <file> <new.wav> <callsign> <stage 0-5>`; count what arrives on a simulated path, `--measure <stage> <bytes> <S/N dB> <tries> [linewidth Hz]`. |
| `rx_audio_live.cpp` | Measure the application's receive path without the user interface. Never transmits. |
| `qtoc_reference.py` | QTOC encoder and decoder in Python with numpy, written from chapter 16 of the manual alone: `encode` writes a frame as WAV, `decode` reads frames from the audio of an SSB receiver, `selftest` checks the test values. Never transmits by itself. |
| `alt_modem_reference.py` | ALT-Modem encoder and decoder in Python with numpy, written from chapter 17 of the manual alone: `encode` writes a transmission as WAV, `decode` reads files from the audio of an SSB receiver, `selftest` checks the test values. Never transmits by itself. |
| `rx_port.cpp`, `tx_port.cpp` | Switch between RX1/RX2 and TX1/TX2 (firmware in 2r2t mode). `tx_port` turns the TX LO off and does not transmit. |
| `port_1r1t.cpp` | Second connector with factory firmware (1r1t): way a switches by register 0x003/0x002, way b by the driver's `adi,1rx-1tx-mode-use-rx-num`/`-tx-num` plus `initialize`. Reports enable and gain registers of both channels; RX also level and switch time. The TX part opens no stream; way b needs `init-ok`. |

## Checking without GitHub

These scripts build and run all tests in build folders of their own (`build/check-release`, `build/check-debug`). The tests get a settings folder of their own and open no windows. The last line reads `CHECK OK` or `CHECK FAILED`.

| Tool | Purpose |
|---|---|
| `check_windows.cmd [debug]` | On Windows. Needs the same tools as `build_windows.cmd`; for another Visual Studio set `STYXMTR_VCVARS` to its `vcvars64.bat`. |
| `check.sh [--debug]` | On Linux and macOS. On the Mac it looks for Qt under `~/Qt/6.8.3/macos`; otherwise set `STYXMTR_QT`. |
| `check_all.ps1 [-Debug] [-NoLocal] [-Hosts pi,mac]` | From the Windows PC: checks here and at the same time over SSH on the computers listed in `tools/check_hosts.local`; with `-Hosts` only on the ones named. They get an archive of the working tree (tracked files with their changes, plus new files under the source folders) in a folder of their own, by default `~/styxmtr-check`. At the end there is one line per computer; the logs are in `build/check-logs/`. |

`tools/check_hosts.local` is not in the repository. One line per computer: name, `user@host`, optionally an SSH key (`-` for none) and the folder. For example:

```
mac  me@mac.local  ~/.ssh/id_ed25519
pi   me@pi.local   ~/.ssh/id_ed25519  styxmtr-check
```

The Debug runs leave out `tst_app` and `tst_rig`: without optimization the DSP chain does not keep up in real time.

## For the author only

These tools only run with the sibling projects or with material that is not in the repository.

| Tool | Needs |
|---|---|
| `make_*_vectors.py`, `make_fake_defaults.py` | They import plutotrx, the Python predecessor from the AdalmPluto project, and run with the Python of `../LogRunner/.venv`. They write the reference values to `tests/data/` and `src/`. Those files are a frozen reference: the tests compare against them, and you do not need the tools to regenerate them. |
| `gen_gtcrn_reference.py` | `pip install onnxruntime numpy`. Writes `tests/data/gtcrn_reference.bin`, against which the network of Mic NR is tested. |
| `gen_cw_reference.py` | `pip install onnxruntime numpy` and a clone of github.com/e04/deepcw-engine. Writes `tests/data/cw_reference.bin`, against which the CW decoder is tested. |
| `styx_key.py` | The private signing key for registration keys. It is never in the repository. |
| `sat_tx.py` | `../LogRunner/src` and `../AdalmPluto`. Transmits over QO-100. |
| `build_release.py`, `build_release_mac.sh`, `build_release_linux.sh` (Pi and x86_64 PC; with `--qt <prefix>` an archive with its own Qt for Linux Mint 22) | Build the release packages in build folders of their own (`build/release-windows`, `-macos`, `-linux`), configured without the development search paths, so no path of the build machine ends up in the programs. They take RADE from `build/rade` or `../AdalmPluto`, ONNX Runtime from `../deps` and, on Windows, LAME from vcpkg, put them next to the programs and point the tests to them. Each script decides for itself what may be missing; `build_release.py`, for example, stops without ONNX Runtime. |
| `build_manual_pdf.py` | Typeset the manuals as PDF. Needs the font from LogRunner plus `markdown`, `pypdf` and `pypdfium2`. |

## Optional libraries at build time

StyXmtr builds and runs without them. The tests skip what is missing.

| CMake variable | Content | Default |
|---|---|---|
| `STYXMTR_RADE_DEV_DIR` | Folder with `rade_speech.dll/.so/.dylib` (FreeDV RADE), as built by `native/rade/build.sh` into `build/rade/` | `build/rade`, otherwise `../AdalmPluto/plutotrx/native`, if it exists; otherwise empty |
| `STYXMTR_ORT_DIR` | ONNX Runtime 1.32 from the NuGet package, with one subfolder per platform (translation) | `../deps/onnxruntime-1.32.0` if it exists, otherwise empty |
| `STYXMTR_LAME_DLL` | `libmp3lame.dll` for MP3 (Windows only) | `C:/vcpkg/installed/x64-windows/bin/libmp3lame.dll` |
| `STYXMTR_GOLDEN_DIR` | Golden reference data for `tst_dsp` | `../AdalmPluto/contract/golden` |

The defaults are taken when a build folder is configured for the first time; an existing build folder keeps its value until you pass a new one. The first two folders end up as search paths inside the program. For a package you pass on to others, leave them empty (`-DSTYXMTR_RADE_DEV_DIR= -DSTYXMTR_ORT_DIR=`) and put the libraries next to the program; the release scripts do exactly that.
