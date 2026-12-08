"""Reference values for the path checker from plutotrx (the Python predecessor in the
AdalmPluto project).

Three cross-checks for ``tests/tst_pathcheck.cpp``:

1. **Sequence:** a short sequence (profile in ``pathcheck_vectors.json``) from the
   Python generator. The noise segment comes along as float32 in
   ``tests/data/pathcheck_noise.f32``, because C++ has its own
   random generator; compared are position of the segments, sums and
   samples.
2. **Evaluation:** the same sequence through a fixed, synthetic path
   (FIR low-pass, slight nonlinearity, 0.7 Hz frequency offset, delay, once
   with 60 ppm drift). C++ recomputes the path and must deliver the same
   measurements.
3. **Layer A:** a complete run with the default configuration and the
   German speech sample through the Python chains. The C++ chains are not
   bit-identical; the comparison allows some tolerance.

    cd ../AdalmPluto
    PYTHONPATH=. "../LogRunner/.venv/Scripts/python.exe" ../StyxMTR/tools/make_pathcheck_vectors.py
"""

from __future__ import annotations

import json
import math
import tempfile
import wave
from pathlib import Path

import numpy as np

from plutotrx.config import Config
from plutotrx.pathcheck import generator as gen
from plutotrx.pathcheck import run as run_mod
from plutotrx.pathcheck import analyze as an
from plutotrx.pathcheck.profile import Profile, load_profile

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "tests" / "data"
SPEECH_SRC = ROOT / "src" / "pathcheck" / "data" / "sprache_de.wav"
SPEECH_CUT = DATA / "pathcheck_speech.wav"
NOISE = DATA / "pathcheck_noise.f32"
RATE = 48_000.0

SHORT_PROFILE = {
    "name": "kurz",
    "sequence": {
        "pilot_s": 1.0,
        "sweep_s": 2.0,
        "noise_s": 1.5,
        "twotone_s": 1.0,
        "stair_step_s": 0.25,
        "silence_s": 0.5,
        "speech_wav": "",
    },
}


def clean(v: float) -> float | None:
    return float(v) if math.isfinite(v) else None


def cut_speech() -> None:
    """The first 2.5 s of the German sample as a separate file (CC0)."""
    with wave.open(str(SPEECH_SRC), "rb") as w:
        params = w.getparams()
        frames = w.readframes(int(2.5 * w.getframerate()))
    with wave.open(str(SPEECH_CUT), "wb") as out:
        out.setparams(params)
        out.writeframes(frames)


def fir_taps() -> np.ndarray:
    """Low-pass 3 kHz, 63 coefficients, Hamming."""
    n = np.arange(63) - 31
    h = np.sinc(2 * 3000.0 / RATE * n) * (2 * 3000.0 / RATE)
    return h * np.hamming(63)


def path(x: np.ndarray, taps: np.ndarray, drift_ppm: float) -> np.ndarray:
    y = np.convolve(x, taps)[: x.size]
    y = 0.5 * y + 0.05 * y**3
    y = an.shift_frequency(y, RATE, 0.7)
    y = np.concatenate([np.zeros(2345), y, np.zeros(1000)])
    y = y.astype(np.float32).astype(np.float64)
    if drift_ppm:
        pos = np.arange(y.size) * (1.0 + drift_ppm * 1e-6)
        y = np.interp(pos, np.arange(y.size), y, left=0.0, right=0.0)
        y = y.astype(np.float32).astype(np.float64)
    return y


def short_signal() -> tuple[Profile, gen.TestSignal, np.ndarray]:
    profile = load_profile(None)
    roh = SHORT_PROFILE["sequence"]
    for k, v in roh.items():
        setattr(profile.sequence, k, v)
    profile.name = SHORT_PROFILE["name"]
    profile.sequence.speech_wav = str(SPEECH_CUT)
    noise = gen.band_noise(profile.sequence).astype(np.float32).astype(np.float64)
    original = gen.band_noise
    gen.band_noise = lambda seq: noise  # type: ignore[assignment]
    try:
        sig = gen.build(profile.sequence)
    finally:
        gen.band_noise = original  # type: ignore[assignment]
    return profile, sig, noise


def measure(profile: Profile, sig: gen.TestSignal, rx: np.ndarray) -> dict[str, object]:
    notes: list[str] = []
    measured, details, ausr = run_mod._align_and_measure(sig, profile, rx, "A", "USB", None, notes)
    return {
        "values": {k: clean(v) for k, v in measured.items()},
        "pilot_prominence_db": clean(float(details.get("pilot_prominence_db", float("nan")))),
        "match": ausr.match,
        "notes": notes,
    }


def level_a() -> dict[str, object]:
    profile = load_profile(None)
    profile.sequence.speech_wav = str(SPEECH_SRC)
    with tempfile.TemporaryDirectory() as tmp:
        result = run_mod.run("A", "USB", profile, Config(), data_dir=tmp, save_iq=False)
    return {k: clean(v) for k, v in result.values.items()}


def main() -> None:
    DATA.mkdir(parents=True, exist_ok=True)
    cut_speech()
    profile, sig, noise = short_signal()
    noise.astype("<f4").tofile(NOISE)
    audio = sig.audio.astype(np.float64)
    picks = np.linspace(0, audio.size - 1, 400).astype(int)
    taps = fir_taps()
    out = {
        "profile": SHORT_PROFILE,
        "signal": {
            "size": int(audio.size),
            "segments": [[s.name, s.start, s.stop] for s in sig.segments],
            "sum": float(np.sum(audio)),
            "sum_sq": float(np.sum(audio * audio)),
            "picks": picks.tolist(),
            "values": audio[picks].tolist(),
            "stair_levels": gen.stair_levels(profile.sequence).tolist(),
        },
        "taps": taps.tolist(),
        "path": measure(profile, sig, path(audio, taps, 0.0)),
        "path_drift": measure(profile, sig, path(audio, taps, 60.0)),
        "level_a": level_a(),
    }
    (DATA / "pathcheck_vectors.json").write_text(json.dumps(out, indent=1), encoding="utf-8")
    print("geschrieben:", DATA / "pathcheck_vectors.json")


if __name__ == "__main__":
    main()
