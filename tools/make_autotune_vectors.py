"""Reference values for Auto-VFO and Auto-RIT from plutotrx (the Python predecessor in the
AdalmPluto project).

A synthetic SSB speech signal at 8 kHz: harmonics of a voice with a
wandering fundamental, syllables with pauses, TX filter 300 to 2700 Hz,
detuned against the VFO, with noise. The Python estimator runs over it in
chunks of 0.5 s; after each chunk its result is stored in
``tests/data/autotune_vectors.json``. The inputs are stored as complex64 in
``tests/data/autotune_*.bin``; ``tests/tst_dsp.cpp`` recomputes them.

    "../LogRunner/.venv/Scripts/python.exe" tools/make_autotune_vectors.py
"""

from __future__ import annotations

import json
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "tests" / "data"
RATE = 8000.0
SECONDS = 9.0
CHUNK = 4000


def voice(offset_hz: float, f0_base: float, seed: int, snr_db: float) -> np.ndarray:
    """USB view: carrier at offset_hz, voice above it."""
    rng = np.random.default_rng(seed)
    n = int(SECONDS * RATE)
    t = np.arange(n) / RATE
    # Speech melody: slowly wandering fundamental.
    f0 = f0_base * (1.0 + 0.18 * np.sin(2 * np.pi * 0.37 * t) + 0.07 * np.sin(2 * np.pi * 1.3 * t + 1.0))
    phase = 2 * np.pi * np.cumsum(f0) / RATE
    audio_band = np.zeros(n, dtype=np.complex128)
    for k in range(1, 40):
        freq = k * f0
        amp = 1.0 / k**0.7
        inside = (freq > 300.0) & (freq < 2700.0)
        audio_band += amp * inside * np.exp(1j * k * phase)
    # Syllables: 4 per second, pauses in between.
    syll = np.clip(np.sin(2 * np.pi * 2.1 * t) * 1.6, 0.0, 1.0) ** 2
    signal = audio_band * syll * np.exp(2j * np.pi * offset_hz * t)
    noise = (rng.standard_normal(n) + 1j * rng.standard_normal(n)) / np.sqrt(2)
    level = np.sqrt(np.mean(np.abs(signal) ** 2))
    return (signal + noise * level / 10 ** (snr_db / 20.0)).astype(np.complex64)


def run(z: np.ndarray, sideband: str, window_s: float | None) -> list[dict]:
    from plutotrx.dsp.autotune import AutotuneEstimator

    est = AutotuneEstimator(sideband, rate_hz=RATE, window_s=window_s)
    out = []
    for start in range(0, z.size, CHUNK):
        est.push(z[start : start + CHUNK])
        r = est.update()
        out.append({
            "offset_hz": r.offset_hz, "accepted": r.accepted, "margin": r.margin,
            "voiced": r.voiced, "coarse_hz": r.coarse_hz, "seconds": r.seconds,
        })
    return out


def main() -> int:
    from plutotrx.dsp.autotune import coarse_carrier

    cases = []
    for name, offset, f0, seed, snr, sideband, window in (
        ("usb_plus", 137.0, 120.0, 1, 20.0, "USB", None),
        ("usb_minus", -212.0, 190.0, 2, 10.0, "USB", None),
        ("lsb", 88.0, 140.0, 3, 15.0, "LSB", None),
        ("rit_window", -61.0, 110.0, 4, 20.0, "USB", 5.0),
    ):
        z = voice(offset, f0, seed, snr)
        if sideband == "LSB":
            z = np.conj(z).astype(np.complex64)
        path = DATA / f"autotune_{name}.bin"
        path.write_bytes(z.tobytes())
        cases.append({
            "name": name, "sideband": sideband, "window_s": window, "offset_set_hz": offset,
            "chunk": CHUNK, "steps": run(z, sideband, window),
            "coarse": coarse_carrier(z.astype(np.complex128)[: int(3 * RATE)] if sideband == "USB"
                                     else np.conj(z.astype(np.complex128)[: int(3 * RATE)]), RATE),
        })
    out = DATA / "autotune_vectors.json"
    out.write_text(json.dumps({"rate_hz": RATE, "cases": cases}, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(f"{out} geschrieben")
    for c in cases:
        last = c["steps"][-1]
        print(c["name"], c["offset_set_hz"], "->", last["offset_hz"], last["accepted"], last["margin"], last["voiced"])
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
