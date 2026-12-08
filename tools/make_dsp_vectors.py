"""Reference values of the detail view from plutotrx (the Python predecessor in the
AdalmPluto project).

There are no golden data for the detail view in the contract. This
tool feeds plutotrx.dsp.detail.DetailView with a fixed sequence (IF
with a tone at +700 Hz, AF with a 700 Hz tone and noise) and writes inputs and
responses to ``tests/data/detail_vectors.json``. ``tests/tst_dsp.cpp``
replays the same sequence in C++.

    "../LogRunner/.venv/Scripts/python.exe" tools/make_dsp_vectors.py
"""

from __future__ import annotations

import json
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "tests" / "data" / "detail_vectors.json"
RATE = 48_000.0
BLOCK = 960
SECONDS = 0.3


def _plain(value):
    if isinstance(value, bytes):
        return {"bytes": value.hex()}
    return value


NOTCH_SECONDS = 2.0
NOTCH_STEP = 64  # every 64th output value is compared


def lcg_noise(n: int, seed: int = 12345) -> np.ndarray:
    """Uniformly distributed noise in [-0.5, 0.5) from an LCG - tests/tst_dsp.cpp
    recomputes the same sequence, so no input has to be stored."""
    out = np.empty(n)
    x = seed
    for i in range(n):
        x = (1103515245 * x + 12345) % (1 << 31)
        out[i] = x / float(1 << 31) - 0.5
    return out


def notch_signal() -> np.ndarray:
    """Carrier at 1000 Hz from the start, from 0.5 s a second one at 1700 Hz,
    plus noise."""
    n = int(NOTCH_SECONDS * RATE)
    k = np.arange(n)
    noise = lcg_noise(2 * n)
    z = 0.3 * np.exp(2j * np.pi * 1000.0 * k / RATE)
    z = z + np.where(k >= n // 4, 0.2 * np.exp(2j * np.pi * 1700.0 * k / RATE), 0.0)
    z = z + 0.05 * (noise[0::2] + 1j * noise[1::2])
    return z.astype(np.complex64)


def notch_vectors() -> dict:
    from plutotrx.dsp.notch import AutoNotch

    notch = AutoNotch(RATE)
    notch.set_band(200.0, 2600.0)
    notch.set_enabled(True)
    z = notch_signal()
    out = np.concatenate([notch(z[s:s + BLOCK]) for s in range(0, z.size, BLOCK)])
    picked = out[::NOTCH_STEP]
    return {
        "seconds": NOTCH_SECONDS,
        "step": NOTCH_STEP,
        "band": [200.0, 2600.0],
        "notches_hz": notch.notches_hz,
        "output": picked.astype(np.complex64).tobytes().hex(),
    }


def main() -> int:
    from plutotrx.dsp.detail import DetailView

    rng = np.random.default_rng(0xD37A)
    n = int(SECONDS * RATE)
    t = np.arange(n) / RATE
    iq = (0.3 * np.exp(2j * np.pi * 700.0 * t) + 0.01 * (rng.standard_normal(n) + 1j * rng.standard_normal(n)))
    iq = iq.astype(np.complex64)
    audio = (0.4 * np.sin(2 * np.pi * 700.0 * t) + 0.01 * rng.standard_normal(n)).astype(np.float32)

    view = DetailView(RATE)
    first = view.read(300)  # sets "asked"
    for start in range(0, n, BLOCK):
        view.feed_if(iq[start:start + BLOCK], 0.0, 8250.0)
        view.feed_audio(audio[start:start + BLOCK], 3250.0)
    reads = {str(div): {k: _plain(v) for k, v in view.read(div).items()} for div in (1, 10, 300)}
    out = {
        "rate_hz": RATE,
        "block": BLOCK,
        "if_vfo_hz": 0.0,
        "if_span_hz": 8250.0,
        "audio_span_hz": 3250.0,
        "first_read": first,
        "iq": iq.tobytes().hex(),
        "audio": audio.tobytes().hex(),
        "reads": reads,
    }
    out["notch"] = notch_vectors()
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(json.dumps(out, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(f"{OUT} geschrieben ({OUT.stat().st_size / 1024:.0f} kB)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
