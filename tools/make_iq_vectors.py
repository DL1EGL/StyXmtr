"""Reference values for I/Q recording and calibration from plutotrx (the Python
predecessor in the AdalmPluto project).

A synthetic block as from the Pluto: noise, a few carriers in the
transponder, some values above full scale (which the writer must
clip). plutotrx writes it as ``tests/data/iq_sample.iq`` plus
``.iq.json``, measures level and noise floor and stores the results in
``tests/data/iq_vectors.json``. ``tests/tst_core.cpp`` reads the same file
with the C++ version, writes it again and measures again.

    "../LogRunner/.venv/Scripts/python.exe" tools/make_iq_vectors.py
"""

from __future__ import annotations

import json
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "tests" / "data"
RATE = 1_344_000.0
LO = 739_475_000.0
SAMPLES = 131_072


def main() -> int:
    from plutotrx.iq.measure import measure_levels, measure_noise_floor
    from plutotrx.iq.recording import IqMeta, IqReader, IqWriter

    rng = np.random.default_rng(7)
    t = np.arange(SAMPLES) / RATE
    z = (rng.standard_normal(SAMPLES) + 1j * rng.standard_normal(SAMPLES)) * 0.01
    for offset, amp in ((-250_000.0, 0.05), (-120_000.0, 0.2), (40_000.0, 0.02)):
        z += amp * np.exp(2j * np.pi * offset * t)
    z[1000:1010] = 1.3 - 1.2j  # overdriven: gets clipped to full scale
    block = z.astype(np.complex64)

    meta = IqMeta(sample_rate_hz=RATE, lo_hz=LO, rx_gain_db=40.0, rx_gain_mode="manual",
                  started_at="2026-11-13T22:00:00.000+00:00", note="Sollwerte 6c")
    base = DATA / "iq_sample"
    with IqWriter(base, meta) as writer:
        writer.write(block)
    back = IqReader(base).read_all()
    levels = measure_levels(back)
    floor = measure_noise_floor(back, IqReader(base).meta, gain_db=40.0)
    whole = measure_noise_floor(back, IqReader(base).meta, gain_db=40.0, in_band_only=False)
    out = {
        "rate_hz": RATE, "lo_hz": LO, "samples": SAMPLES,
        "levels": {
            "rms_dbfs": levels.rms_dbfs, "peak_dbfs": levels.peak_dbfs,
            "clipped_fraction": levels.clipped_fraction, "dc_dbfs": levels.dc_dbfs,
        },
        "noise": {"dbfs_per_hz": floor.dbfs_per_hz, "rejected": floor.rejected, "region": floor.region},
        "noise_whole": {"dbfs_per_hz": whole.dbfs_per_hz, "rejected": whole.rejected, "region": whole.region},
    }
    # The input once more as complex64 - the C++ writer must produce
    # the same .iq from it byte for byte.
    (DATA / "iq_sample_input.c64").write_bytes(block.tobytes())
    (DATA / "iq_vectors.json").write_text(json.dumps(out, indent=1, ensure_ascii=False) + "\n",
                                           encoding="utf-8", newline="\n")
    print(json.dumps(out, indent=1, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
