# Contributing to StyXmtr

Thanks for taking a look. StyXmtr keys a real transmitter, so a few rules here are stricter than in most projects. Read [README.md](README.md) and [ARCHITECTURE.md](ARCHITECTURE.md) first; they explain how to build, how to test and where things live.

For anything larger than a small fix, open an issue first and describe what you want to change. That saves both of us a rewrite.

By contributing, you agree that your contribution is licensed under the project's license, GPL-3.0-or-later ([LICENSE](LICENSE)).

## Before you send a change

- Build and run all tests on at least one system: `tools\build_windows.cmd`, or `cmake --preset …`, `cmake --build --preset …` and `ctest --preset …`. `tools/check.sh` and `tools/check_windows.cmd` do all of it in one go.
- Run `python tools/format.py --check`. If it lists files, run `python tools/format.py` and commit the result.
- If you touched the user interface, run the design check (see below).
- Keep commits small and about one thing. A pure formatting change gets a commit of its own.

## Code

- C++20 and Qt 6.8. The layers in ARCHITECTURE.md only depend to the left: `dsp` never includes from `app`, `core` never from `device`.
- Code comments are in English. They explain *why*, not what the next line does, and they carry no dates, build numbers or names; Git keeps that history.
- User interface strings are written in German inside `qsTr()` and translated with Qt Linguist (`tools/update_translations.cmd`).
- Numbers to and from text go through `core/numtext.h` (or `wire/float_chars.h`), never `snprintf` or `std::stod`, which follow the system locale.
- Platform code uses `_WIN32`, `__APPLE__` and `__linux__`, not Qt's `Q_OS_*`. Larger platform parts get files of their own, chosen in CMake.
- Optional libraries (libiio, RADE, ONNX Runtime, LAME) are loaded at run time. StyXmtr must build and start without them.
- No new dependency without talking about it first in an issue.

## Transmitting and safety

- The Pluto's transmit power is raised in exactly one place, `device::TxGuard` (`src/device/safety.h`). Keep it that way. A new transmit path goes through the guard, not around it.
- Changes to `src/device/safety.*`, `src/rig/pluto_rig_tx.cpp` or the PTT sources need tests in `tst_ptt` or `tst_rig` that show the transmitter is released on every path, including errors.
- Never test transmitting against a real Pluto on an antenna without a dummy load or the right to transmit on that frequency.

## The rig and the wire protocol

- A new rig command goes into `PlutoRig::call` (`src/rig/pluto_rig.cpp`), the same name into `FakeRig`, and an entry into `contract/api.json`.
- `contract/wire_examples.json` must still round-trip byte for byte (`tst_wire_examples`).

## Design rules

The look of the application is documented in `design/` and that documentation is binding.

- Before changing the layout, texts, colors or behavior of the user interface, read `design/DESIGN.md` and `design/tokens.json`.
- New or changed elements use only existing tokens and components. No hard-coded colors, sizes, spacing or fonts outside the central theme layer.
- If you need a new value or component, add it as a token or component in `design/` first, then use it in the code.
- Document every design change, including deliberate deviations, in the same commit: `design/DESIGN.md`, `design/tokens.json`, screenshots where needed, and `design/CHANGELOG.md` (date, what, why).
- If a wish conflicts with the design documentation, say so in the issue or pull request instead of quietly deviating.
- `design/APPLY.md` describes how to carry the design over to other projects. Do not apply it to this one, but update it after design changes.

The tools, run from the repository root with any Python 3:

- `design/tokens.json` is never edited by hand. Enter new or changed values in `styleguide/tools/gen_tokens.py` (with the source location `file:line`), then run `python -I styleguide/tools/gen_tokens.py`. That also writes `styleguide/tokens.css`, `tokens.h`, `tokens.qss` and the theme.
- The design check, `python -I design/check_tokens.py`, must end with "All consistent". It checks that `Theme.qml` matches `tokens.json`, that no color literal appears without a token, that nothing is animated except "On Air", and that the source locations are valid.
- New reference screenshots after visible changes: `bash styleguide/tools/refshots.sh build/windows/styxmtr.exe "$(pwd)/design/screenshots"`. It needs a current build and starts the application with a settings folder of its own and without a Pluto.
- When lines move in the files that `gen_tokens.py` and `DESIGN.md` point to, update the line numbers there as well.
