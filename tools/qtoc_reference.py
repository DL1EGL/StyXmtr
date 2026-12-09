#!/usr/bin/env python3
"""QTOC reference encoder and decoder.

Written only from the description in the manual (chapter 16, "Appendix: The
QTOC method"), as proof that the description is enough to build both ends.
It needs Python 3.9 or later and numpy, nothing from StyXmtr.

    python qtoc_reference.py encode DL1EGL 3 qtoc.wav [--rate 48000]
    python qtoc_reference.py decode recording.wav [--search 600]
    python qtoc_reference.py selftest

encode writes the audio of one frame as 16-bit mono WAV. Fed into an SSB
transmitter in USB, it is a QTOC frame on the dial frequency.

decode reads the audio of an SSB receiver in USB (mono WAV, any rate, at least
4.6 s with the whole frame in it) and prints every frame it can read with a
valid CRC: callsign, run number, where the frame starts, and how far its
subcarrier sits from 1500 Hz. --search is how far it looks on either side of
1500 Hz (default 600 Hz).

selftest encodes, adds noise and a frequency offset, decodes, and checks the
test values of the manual.
"""

from __future__ import annotations

import argparse
import math
import sys
import wave

import numpy as np

CHIP_RATE = 1000.0
CODE_CHIPS = 31
SUBCARRIER = 1500.0
ROLLOFF = 0.5
HALF_SPAN = 4  # pulse length +-4 chips
PREAMBLE = 48
SYNC = 13
CALL_CHARS = 10
RUN_BITS = 4
PAYLOAD_BITS = 6 * CALL_CHARS + RUN_BITS + 16
FRAME_PERIODS = PREAMBLE + SYNC + PAYLOAD_BITS
FRAME_CHIPS = FRAME_PERIODS * CODE_CHIPS + 2 * HALF_SPAN
ALPHABET = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-"
BARKER13 = [+1, +1, +1, +1, +1, -1, -1, +1, +1, -1, +1, -1, +1]
SYNC_DIFF = [-b for b in BARKER13]  # negated Barker 13

# --- the code, the payload, the frame ---------------------------------------


def m_sequence() -> list[int]:
    """31 chips, x^5 + x^3 + 1, register starts with all ones, bit 1 -> -1."""
    state = 0b11111
    chips = []
    for _ in range(CODE_CHIPS):
        bit = state & 1
        chips.append(-1 if bit else +1)
        feedback = (state ^ (state >> 3)) & 1
        state = (state >> 1) | (feedback << 4)
    return chips


CODE = m_sequence()


def crc16_ccitt_false(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else (crc << 1)
            crc &= 0xFFFF
    return crc


def normalize_callsign(callsign: str) -> str:
    kept = [c for c in callsign.upper() if c != " " and c in ALPHABET]
    return "".join(kept[:CALL_CHARS])


def bits_to_bytes(bits: list[int]) -> bytes:
    return bytes(int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8))


def payload_bits(callsign: str, run: int) -> list[int]:
    """80 bits, most significant first: 10 x 6 bit callsign, 4 bit run, CRC."""
    call = normalize_callsign(callsign).ljust(CALL_CHARS)
    bits: list[int] = []
    for c in call:
        bits += [int(b) for b in format(ALPHABET.index(c), "06b")]
    bits += [int(b) for b in format(run & 0xF, "04b")]
    crc = crc16_ccitt_false(bits_to_bytes(bits))
    bits += [int(b) for b in format(crc, "016b")]
    return bits


def parse_payload(bits: list[int]) -> tuple[str, int] | None:
    """Callsign and run number, or None if the CRC or a character is wrong."""
    if crc16_ccitt_false(bits_to_bytes(bits[:64])) != int("".join(map(str, bits[64:80])), 2):
        return None
    call = ""
    for i in range(CALL_CHARS):
        value = int("".join(map(str, bits[6 * i:6 * i + 6])), 2)
        if value >= len(ALPHABET):
            return None
        call += ALPHABET[value]
    return call.rstrip(), int("".join(map(str, bits[60:64])), 2)


def period_signs(callsign: str, run: int) -> list[int]:
    """The sign of each of the 141 periods."""
    signs = [+1] * PREAMBLE
    for d in SYNC_DIFF:
        signs.append(signs[-1] * d)
    for bit in payload_bits(callsign, run):
        signs.append(signs[-1] * (-1 if bit else +1))
    return signs


# --- the waveform -----------------------------------------------------------


def rrc(t: np.ndarray) -> np.ndarray:
    """Root raised cosine, t in chips, not yet normalized."""
    b = ROLLOFF
    t = np.asarray(t, dtype=float)
    out = np.empty_like(t)
    at_zero = np.abs(t) < 1e-12
    at_edge = np.abs(np.abs(t) - 1.0 / (4.0 * b)) < 1e-9
    rest = ~(at_zero | at_edge)
    out[at_zero] = 1.0 - b + 4.0 * b / math.pi
    out[at_edge] = b / math.sqrt(2.0) * ((1 + 2 / math.pi) * math.sin(math.pi / (4 * b))
                                         + (1 - 2 / math.pi) * math.cos(math.pi / (4 * b)))
    x = t[rest]
    out[rest] = (np.sin(math.pi * x * (1 - b)) + 4 * b * x * np.cos(math.pi * x * (1 + b))) \
        / (math.pi * x * (1 - (4 * b * x) ** 2))
    return out


def pulse(t: np.ndarray) -> np.ndarray:
    """p(t): peak 1, zero outside +-4 chips."""
    t = np.asarray(t, dtype=float)
    return np.where(np.abs(t) <= HALF_SPAN, rrc(t) / rrc(np.zeros(1))[0], 0.0)


def encode(callsign: str, run: int, rate: float) -> np.ndarray:
    """The audio of one frame, peak 1."""
    signs = period_signs(callsign, run)
    total = FRAME_PERIODS * CODE_CHIPS
    values = np.array([signs[i // CODE_CHIPS] * CODE[i % CODE_CHIPS] for i in range(total)], float)
    n = int(round(FRAME_CHIPS / CHIP_RATE * rate))
    t = np.arange(n) * CHIP_RATE / rate - HALF_SPAN  # time in chips, chip 0 at t = 0
    x = np.zeros(n)
    for i in range(total):  # each chip touches only +-4 chips around it
        lo = max(0, int(math.ceil((i - HALF_SPAN + HALF_SPAN) * rate / CHIP_RATE)))
        hi = min(n, int(math.floor((i + HALF_SPAN + HALF_SPAN) * rate / CHIP_RATE)) + 1)
        x[lo:hi] += values[i] * pulse(t[lo:hi] - i)
    a = x * np.cos(2 * math.pi * SUBCARRIER * np.arange(n) / rate)
    return a / np.max(np.abs(a))


# --- the decoder ------------------------------------------------------------

WORK_RATE = 4000.0  # four samples per chip
PER_CHIP = int(WORK_RATE / CHIP_RATE)
PERIOD = CODE_CHIPS * PER_CHIP  # 124 samples


def to_baseband(audio: np.ndarray, rate: float, centre_hz: float) -> np.ndarray:
    """Mix centre_hz to 0 Hz and resample to 4 kHz (FFT, keeps +-1.8 kHz)."""
    n = len(audio)
    mixed = audio * np.exp(-2j * math.pi * centre_hz * np.arange(n) / rate)
    spectrum = np.fft.fft(mixed)
    freqs = np.fft.fftfreq(n, 1.0 / rate)
    spectrum[np.abs(freqs) > 1800.0] = 0.0
    m = int(round(n * WORK_RATE / rate))
    keep = np.zeros(m, complex)
    half = m // 2
    keep[:half] = spectrum[:half]
    keep[-(m - half):] = spectrum[-(m - half):]
    return np.fft.ifft(keep) * (m / n)


def replica() -> np.ndarray:
    """One period of the shaped code at 4 kHz, circular."""
    t = np.arange(PERIOD) / PER_CHIP
    r = np.zeros(PERIOD)
    for i, chip in enumerate(CODE):
        for wrap in (-CODE_CHIPS, 0, CODE_CHIPS):
            r += chip * pulse(t - i - wrap)
    return r


def decode(audio: np.ndarray, rate: float, search_hz: float = 600.0) -> list[dict]:
    rep_fft = np.conj(np.fft.fft(replica()))
    best: dict[tuple[str, int, int], dict] = {}
    step = 16.0  # half a bin of a 31 ms block
    for coarse in np.arange(-search_hz, search_hz + step / 2, step):
        base = to_baseband(audio, rate, SUBCARRIER + coarse)
        blocks = len(base) // PERIOD
        if blocks < FRAME_PERIODS:
            continue
        # Coarse: circular correlation per block, magnitudes over 48 blocks.
        corr = np.fft.ifft(np.fft.fft(base[:blocks * PERIOD].reshape(blocks, PERIOD), axis=1)
                           * rep_fft, axis=1)
        power = np.abs(corr) ** 2
        window = np.array([power[k:k + PREAMBLE].sum(axis=0) for k in range(0, blocks - PREAMBLE + 1, 12)])
        if window.max() < 5.0 * np.median(window):
            continue
        phase = int(np.unravel_index(np.argmax(window), window.shape)[1])
        # Despread every period at that code phase.
        start = phase  # where a period begins in the samples
        count = (len(base) - start) // PERIOD
        segs = base[start:start + count * PERIOD].reshape(count, PERIOD)
        z = segs @ np.conj(replica())
        # Fine frequency from the period-to-period rotation (squared, so the
        # data sign drops out), then the differential decisions.
        w = z[1:] * np.conj(z[:-1])
        turn = np.angle(np.sum(w ** 2 / (np.abs(w) + 1e-30))) / 2.0
        d = np.real(w * np.exp(-1j * turn))
        # The frame: the sync word after a preamble.
        for k in range(PREAMBLE - 1, len(d) - SYNC - PAYLOAD_BITS + 1):
            pre = d[k - PREAMBLE + 1:k]  # preamble pairs (47)
            syn = d[k:k + SYNC]
            if np.mean(pre > 0) < 0.8 or any(np.sign(syn) != SYNC_DIFF):
                continue
            bits = [1 if v < 0 else 0 for v in d[k + SYNC:k + SYNC + PAYLOAD_BITS]]
            read = parse_payload(bits)
            if read is None:
                continue
            first = k - PREAMBLE + 1  # index of the first preamble period
            t0 = (start + first * PERIOD) / WORK_RATE - HALF_SPAN / CHIP_RATE
            offset = coarse + turn / (2 * math.pi * PERIOD / WORK_RATE)
            # The same frame reads at neighbouring hypotheses too; the one
            # with the most despread energy is the right frequency.
            energy = float(np.sum(np.abs(z[first:first + FRAME_PERIODS]) ** 2))
            key = (read[0], read[1], int(round(t0 * 2)))
            if key not in best or energy > best[key]["energy"]:
                best[key] = {"callsign": read[0], "run": read[1], "start_s": round(t0, 3),
                             "offset_hz": round(float(offset), 1) + 0.0, "energy": energy}
    found = sorted(best.values(), key=lambda h: h["start_s"])
    for h in found:
        del h["energy"]
    return found


# --- files and the command line ---------------------------------------------


def write_wav(path: str, audio: np.ndarray, rate: int) -> None:
    with wave.open(path, "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(rate)
        f.writeframes((np.clip(audio, -1, 1) * 32000).astype("<i2").tobytes())


def read_wav(path: str) -> tuple[np.ndarray, float]:
    with wave.open(path, "rb") as f:
        rate, width, channels = f.getframerate(), f.getsampwidth(), f.getnchannels()
        raw = f.readframes(f.getnframes())
    if width == 2:
        data = np.frombuffer(raw, "<i2").astype(float) / 32768.0
    elif width == 4:
        data = np.frombuffer(raw, "<i4").astype(float) / 2147483648.0
    elif width == 1:
        data = (np.frombuffer(raw, np.uint8).astype(float) - 128.0) / 128.0
    else:
        raise SystemExit(f"{path}: {8 * width}-bit samples are not supported")
    return data.reshape(-1, channels)[:, 0], float(rate)


def shift_up(audio: np.ndarray, hz: float, rate: float) -> np.ndarray:
    """Move a real signal up by hz (analytic signal, then mix)."""
    spectrum = np.fft.fft(audio)
    freqs = np.fft.fftfreq(len(audio), 1.0 / rate)
    spectrum[freqs < 0] = 0.0
    analytic = 2.0 * np.fft.ifft(spectrum)
    return np.real(analytic * np.exp(2j * math.pi * hz * np.arange(len(audio)) / rate))


def selftest() -> int:
    ok = True

    def check(name: str, got, want) -> None:
        nonlocal ok
        good = got == want
        ok &= good
        print(f"{'ok  ' if good else 'FAIL'} {name}: {got}" + ("" if good else f" (want {want})"))

    check("code", "".join("+" if c > 0 else "-" for c in CODE), "-----++--+-++-++++-+-+---+--+++")
    check("sync signs", "".join("+" if s > 0 else "-" for s in period_signs("DL1EGL", 3)[PREAMBLE:PREAMBLE + SYNC]),
          "-+-+---+--++-")
    check("crc 123456789", f"0x{crc16_ccitt_false(b'123456789'):04X}", "0x29B1")
    check("payload DL1EGL 3", "%020X" % int("".join(map(str, payload_bits("DL1EGL", 3))), 2), "10C7051CC00000032C6C")
    a = encode("DL1EGL", 3, 8000.0)
    check("samples at 8 kHz", len(a), 35032)
    check("energy at 8 kHz", f"{float(np.sum(a * a)):.4f}", "8505.0258")
    want = [-0.778686, -0.327081, 0.617219, 0.787136, 0.0, -0.696550]
    check("samples 4000..4005", all(abs(a[4000 + i] - w) < 2e-6 for i, w in enumerate(want)), True)
    # On air: 48 kHz, 2.2 s of noise before, subcarrier 37.5 Hz high, C/N0 about 40 dB-Hz.
    rng = np.random.default_rng(1)
    rate = 48000.0
    frame = encode("DK0XYZ/P", 11, rate)
    n = int(7.5 * rate)
    signal = np.zeros(n)
    at = int(2.2 * rate)
    signal[at:at + len(frame)] = shift_up(frame, 37.5, rate) * 0.05
    signal += rng.normal(0.0, 0.05, n)
    heard = decode(signal, rate)
    check("decode", [(h["callsign"], h["run"]) for h in heard][:1], [("DK0XYZ/P", 11)])
    if heard:
        check("start near 2.2 s", abs(heard[0]["start_s"] - 2.2) < 0.01, True)
        check("offset near 37.5 Hz", abs(heard[0]["offset_hz"] - 37.5) < 1.0, True)
    return 0 if ok else 1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="cmd", required=True)
    enc = sub.add_parser("encode", help="write one frame as WAV")
    enc.add_argument("callsign")
    enc.add_argument("run", type=int)
    enc.add_argument("wav")
    enc.add_argument("--rate", type=int, default=48000)
    dec = sub.add_parser("decode", help="read frames from a WAV")
    dec.add_argument("wav")
    dec.add_argument("--search", type=float, default=600.0)
    sub.add_parser("selftest", help="check against the test values of the manual")
    args = parser.parse_args()
    if args.cmd == "encode":
        write_wav(args.wav, encode(args.callsign, args.run, args.rate) * 0.9, args.rate)
        print(f"{normalize_callsign(args.callsign)} run {args.run & 15}: {FRAME_CHIPS / CHIP_RATE:.3f} s -> {args.wav}")
        return 0
    if args.cmd == "decode":
        audio, rate = read_wav(args.wav)
        heard = decode(audio, rate, args.search)
        for h in heard:
            print(f"{h['callsign']:<10} run {h['run']:>2}  at {h['start_s']:7.3f} s  "
                  f"subcarrier {h['offset_hz']:+7.1f} Hz")
        if not heard:
            print("no frame with a valid CRC")
        return 0 if heard else 1
    return selftest()


if __name__ == "__main__":
    sys.exit(main())
