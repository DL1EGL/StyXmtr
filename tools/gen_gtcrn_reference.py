"""Reference for dsp/gtcrn: what ONNX Runtime computes with gtcrn_simple.onnx.

Writes tests/data/gtcrn_reference.bin: 60 steps, each the 514 input values (real and
imaginary part per bin) followed by the 514 output values, little-endian float32.
The input is the test speech with noise, then silence, then the speech again louder.

Needs: pip install onnxruntime numpy. Usage: python tools/gen_gtcrn_reference.py
"""

import pathlib
import wave

import numpy as np
import onnxruntime as ort

ROOT = pathlib.Path(__file__).resolve().parent.parent
FFT, HOP, STEPS = 512, 256, 60

with wave.open(str(ROOT / "tests/data/pathcheck_speech.wav")) as file:
    speech = np.frombuffer(file.readframes(file.getnframes()), "<i2") / 32768.0
speech = speech[: len(speech) // 3 * 3].reshape(-1, 3).mean(axis=1)  # 48 to 16 kHz
part = speech[8000 : 8000 + 25 * HOP]
noise = np.random.default_rng(3).normal(0.0, 0.01, len(part))
signal = np.concatenate([part + noise, np.zeros(10 * HOP), 3.0 * part + noise])
signal = np.concatenate([np.zeros(FFT - HOP), signal])

window = np.sqrt(0.5 * (1.0 - np.cos(2.0 * np.pi * np.arange(FFT) / FFT)))
session = ort.InferenceSession(str(ROOT / "src/app/models/gtcrn_simple.onnx"), providers=["CPUExecutionProvider"])
inputs = session.get_inputs()
state = {i.name: np.zeros(i.shape, np.float32) for i in inputs}
rows = []
for step in range(STEPS):
    spectrum = np.fft.rfft(signal[step * HOP : step * HOP + FFT] * window)
    mix = np.stack([spectrum.real, spectrum.imag], axis=1).astype(np.float32)
    state[inputs[0].name] = mix.reshape(inputs[0].shape)
    out = session.run(None, state)
    for i in range(1, len(inputs)):
        state[inputs[i].name] = out[i]
    rows += [mix.ravel(), out[0].ravel()]
target = ROOT / "tests/data/gtcrn_reference.bin"
target.write_bytes(np.concatenate(rows).astype("<f4").tobytes())
print(target, target.stat().st_size, "Bytes")
