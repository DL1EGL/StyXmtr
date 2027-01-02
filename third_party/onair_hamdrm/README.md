# onair_hamdrm

The HAMDRM receiver and transmitter (digital SSTV as QSSTV and EasyPal send it) from OnAir SDR,
commit 92de7d7bc19bbe61d4dfc526ca31a04842665b8c (23 December 2026):
https://github.com/adswill/OnAir-SDR

> Based on OnAir by Kristijonas Adomaitis - https://on-air.dev
>
> OnAir contributors: https://github.com/adswill/OnAir-SDR/blob/main/CONTRIBUTORS.md

License: GPL-3.0-or-later (LICENSE) with the additional terms under section 7(b)
in ADDITIONAL-TERMS.md. They ask for the two lines above, unchanged, in the
"Appropriate Legal Notices": StyXmtr shows them in the settings on the page
"Über" (`aboutOnAir` in `src/app/qml/SettingsDialog.qml`). Do not remove or
translate them, and keep ADDITIONAL-TERMS.md and CONTRIBUTORS.md here.

The format follows QSSTV 9.5.8 by Johan Maes ON4QZ, whose DRM code comes from
Dream (TU Darmstadt, Volker Fischer et al.) and RXAMADRM (Ties Bos PA0MBO); the
Reed-Solomon file wrapper is QSSTV's use of the code by Phil Karn KA9Q.

- `src/hfdig/hfdig_hamdrm.cpp`: changed. A lock that yields two frames without a
  valid FAC and no packet is given up. Without this, mode E sometimes stayed
  locked 225 Hz off and lost the whole transmission. The places say "StyXmtr:".
- The same file and its header: `partial()` added, for showing a file while it arrives,
  and `gap()` and `gaps()`, for requesting what is missing. When the eight places for
  files are taken, a complete one goes first. Requests (transport ID 0 to 2) do not
  replace the current file, and each transmission of one counts as a new one.
- `src/drm/drm_fec.cpp`: changed. `std::popcount` instead of a gcc builtin, for MSVC.
- `include/dect2/hfdig/hfdig_rx.h`, `include/dect2/common/ring.h`: cut down to
  what the receiver needs.
- `src/hfdig/hfdig_hamdrm_tx.cpp`, `include/dect2/hfdig/hfdig_hamdrm_tx.h`: made
  from OnAir's test transmitter `core/src/hfdig/hfdig_hamdrm_gen.cpp`. The
  modulator is OnAir's. New: exactly one transmission, segments in QSSTV's order,
  chosen segments only, the transport ID from the name, the Reed-Solomon coder.
- Everything else: unchanged, in OnAir's folder layout.
- Left out: the endless test signal, so `makeHamdrmTx()`, `hamdrmSegmentBytes()`,
  `hamdrmBodySegments()` and `hamdrmTestPicture()` are declared but not defined.

`tests/data/hamdrm` holds OnAir's test recordings, made with QSSTV's own
transmitter. `rs1.bin` to `rs4.bin` (QSSTV's Reed-Solomon coder) and
`a25q64n_rs2.wav` (QSSTV-Experimental 10.3) are not from OnAir. The rest of
StyXmtr uses only `src/dsp/hamdrm.h` and `src/dsp/hamdrm_tx.h`; the test of the
Reed-Solomon coder and decoder looks inside.

QSSTV reads the number of filling bytes in a Reed-Solomon file as a signed byte. If
it is 128 or more, that many zeros too few are cut off the end; our files share this
with QSSTV's own, and pictures do not mind.
