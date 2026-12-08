"""Bare RX reader in Python, counterpart to tools/rx_bare.cpp.

Reads the Pluto the same way as plutotrx/device/iio_backend.py (the Python predecessor
in the AdalmPluto project): refill, read, convert to complex64 - without service,
without chain. Sets nothing: it leaves rate, LO and FIR as the C++ reader set them
before, and aborts if the rate does not match or the TX LO is running. Never transmits.

Usage: python3 rx_bare.py <uri> [rate_hz] [seconds] [work_ms]
"""

import math
import sys
import time

import iio
import numpy as np

LATE_FACTOR = 1.8
RX_FULL_SCALE = 2048.0


def main() -> int:
    uri = sys.argv[1]
    rate = float(sys.argv[2]) if len(sys.argv) > 2 else 1_344_000.0
    seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 120.0
    work_ms = float(sys.argv[4]) if len(sys.argv) > 4 else 0.0
    ctx = iio.Context(uri)
    ctx.set_timeout(5000)
    phy = ctx.find_device("ad9361-phy")
    tx_lo = phy.find_channel("altvoltage1", True)
    if tx_lo.attrs["powerdown"].value.strip() != "1":
        print("TX-LO laeuft - Abbruch, der Leser fasst TX nicht an.")
        return 3
    got = float(phy.find_channel("voltage0", False).attrs["sampling_frequency"].value)
    if abs(got - rate) > 2.0:
        print(f"Rate am Pluto {got:.0f}, erwartet {rate:.0f} - erst den C++-Leser laufen lassen.")
        return 4
    dev = ctx.find_device("cf-ad9361-lpc")
    for name in ("voltage0", "voltage1"):
        dev.find_channel(name, False).enabled = True
    block = 65536
    block_s = block / rate
    buf = iio.Buffer(dev, block, False)
    print(f"Python nackt: {rate:.0f} S/s, Block {block_s * 1e3:.1f} ms, "
          f"spaet ab {LATE_FACTOR * block_s * 1e3:.1f} ms, Arbeit {work_ms:.0f} ms")
    took = []
    late_at = []
    t0 = time.perf_counter()
    sink = 0.0
    while time.perf_counter() - t0 < seconds:
        a = time.perf_counter()
        buf.refill()
        raw = buf.read()
        b = time.perf_counter()
        iq = np.frombuffer(raw, dtype=np.int16)
        samples = (iq[0::2].astype(np.float32) + 1j * iq[1::2].astype(np.float32)) / RX_FULL_SCALE
        samples = samples.astype(np.complex64)
        took.append((b - a) * 1e3)
        if b - a > LATE_FACTOR * block_s:
            late_at.append(a - t0)
        if work_ms > 0:
            while (time.perf_counter() - b) * 1e3 < work_ms:
                sink += math.sqrt(sink + 1.0)
        sink += float(samples[0].real)
    elapsed = time.perf_counter() - t0
    buf.cancel()
    del buf
    took.sort()
    pct = lambda p: took[min(len(took) - 1, int(p * len(took)))]
    print(f"Bloecke {len(took)}, spaet {len(late_at)}, Rate gemessen {len(took) * block / elapsed:.0f} S/s")
    print(f"refill ms: Median {pct(0.5):.1f}, 99 % {pct(0.99):.1f}, Max {took[-1]:.1f}")
    print("spaet bei s:", " ".join(f"{t:.1f}" for t in late_at))
    return 0


if __name__ == "__main__":
    sys.exit(main())
