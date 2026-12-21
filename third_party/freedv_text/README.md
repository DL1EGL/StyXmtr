# freedv_text

The callsign text of RADE V2 from FreeDV: `rade_text` with its LDPC(112,56)
code, taken unchanged from freedv-backend, branch `v2.0-dev` (the backend
FreeDV 3.0 builds on), commit e84318e59d3c58aa0dd58090bd0cf5a1a4bdfb41
(20 December 2026): https://github.com/freedv/freedv-backend

- `src/pipeline/rade_text.cpp`, `rade_text.h`, `ldpc_code.h`, `HRA_56_56.h`:
  unchanged, BSD 2-Clause (LICENSE).
- `src/util/audio_spin_mutex.h`, `src/util/logging/ulog.h`: stand-ins written
  for StyXmtr, so that the files above build without the rest of the backend.

The format is FreeDV's: 8 characters per block (0-9, A-Z, /), up to 4 blocks,
CRC-8, one bit per 40 ms modem frame on the V2 data symbol. When FreeDV
changes it before or after the 3.0 release, take the four files again.
