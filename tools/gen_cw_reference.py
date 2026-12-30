"""Reference for dsp/cw_decoder: what the author's example computes with DeepCW.

Writes tests/data/cw_reference.bin, little-endian: int32 number of samples, int16 audio at
3200 Hz (keying at 800 Hz in noise), for the first
12 s the 801 x 3 input and the 401 x 42 output as float32, then the text
(int32 length, ASCII). The noise is strong enough for a few wrong characters: they have to
be the same ones.

Needs: pip install onnxruntime numpy, and a clone of github.com/e04/deepcw-engine.
Usage: python tools/gen_cw_reference.py <clone>
"""

import importlib.util
import pathlib
import struct
import sys

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parent.parent
CLONE = pathlib.Path(sys.argv[1])
MORSE = dict(
    zip(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/?.,",
        ".- -... -.-. -.. . ..-. --. .... .. .--- -.- .-.. -- -. --- .--. --.- .-. ... - ..- ...- .-- -..- -.-- --.. "
        "----- .---- ..--- ...-- ....- ..... -.... --... ---.. ----. -..-. ..--.. .-.-.- --..--".split(),
    )
)
RATE, WPM, SNR_DB, LEVEL = 3200, 22, -10.5, 0.05

spec = importlib.util.spec_from_file_location("deepcw", CLONE / "examples/python/decode_morse.py")
deepcw = importlib.util.module_from_spec(spec)
sys.modules["deepcw"] = deepcw
spec.loader.exec_module(deepcw)

unit = 1.2 / WPM
key = [np.zeros(RATE)]
for word in "CQ CQ DE DL0ABC DL0ABC K F5XYZ DE DL0ABC GM UR RST 579 NAME ANNA QTH KOELN HW? K".split():
    for char in word:
        for element in MORSE[char]:
            key += [np.ones(round((1 if element == "." else 3) * unit * RATE)), np.zeros(round(unit * RATE))]
        key.append(np.zeros(round(2 * unit * RATE)))
    key.append(np.zeros(round(4 * unit * RATE)))
key = np.concatenate(key + [np.zeros(RATE)])
smooth = np.hanning(18)[1:-1]
key = np.convolve(key, smooth / smooth.sum(), "same")
noise = np.sqrt(10 ** (-SNR_DB / 10) * (RATE / 2) / 2500)
audio = key * np.sqrt(2) * np.cos(2 * np.pi * 800 * np.arange(len(key)) / RATE)
audio += np.random.default_rng(7).normal(0, noise, len(key))
pcm = np.round(audio * LEVEL * 32768).astype("<i2")
audio = (pcm / 32768).astype(np.float32)

metadata = deepcw.load_metadata(CLONE / "model_narrow.onnx.json")
decoder = deepcw.Decoder(ROOT / "src/app/models/deepcw_narrow.onnx", metadata)
end = 2 * RATE
while end < len(audio):
    decoder.step(audio, end)
    end += RATE
decoder.finalize(audio)
lines = deepcw.audio_to_spectrogram(audio[: 12 * RATE], metadata)
logits = decoder.session.run(["log_probs"], {"spectrogram": lines})[0]
text = decoder.transcript.encode("ascii")
target = ROOT / "tests/data/cw_reference.bin"
target.write_bytes(
    struct.pack("<i", len(pcm))
    + pcm.tobytes()
    + lines.astype("<f4").tobytes()
    + logits.astype("<f4").tobytes()
    + struct.pack("<i", len(text))
    + text
)
print(target, target.stat().st_size, "Bytes,", len(pcm) / RATE, "s", lines.shape, logits.shape, text.decode())
