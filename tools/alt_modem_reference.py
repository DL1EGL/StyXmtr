#!/usr/bin/env python3
"""ALT-Modem reference encoder and decoder.

Written only from the description in the manual (chapter 17, "Appendix: The
ALT-Modem"), as proof that the description is enough to build both ends.
It needs Python 3.9 or later and numpy, nothing from StyXmtr.

    python alt_modem_reference.py encode photo.jp2 DL1EGL 1 alt.wav [--rate 48000]
    python alt_modem_reference.py encode photo.jp2 DL1EGL 1 alt.wav --reserve 10
    python alt_modem_reference.py decode recording.wav [--out folder]
    python alt_modem_reference.py request recording.wav DL2XYZ request.wav
    python alt_modem_reference.py encode photo.jp2 DL1EGL 0 again.wav --parts 1404..4211,20500..20999
    python alt_modem_reference.py pack photo.jpg photo.sxp [--quality 50]
    python alt_modem_reference.py unpack photo.sxp photo.png
    python alt_modem_reference.py selftest

encode writes a whole transmission as 16-bit mono WAV: file, callsign, stage
from 0 (BPSK 1/2) to 5 (16APSK 3/4). Fed into an SSB transmitter in USB, it is
an ALT-Modem transmission on the dial frequency. --reserve adds spare blocks,
here one for every ten long blocks; each makes up for any one that gets lost.
The program itself never transmits.

decode reads the audio of an SSB receiver in USB (WAV, any rate from 8 kHz,
first channel) and prints every block with a valid CRC: when it starts, mode,
callsign, position and length of its piece, and how far the carrier sits from
1550 Hz. Pieces are put together to files; --out stores the complete ones
without ever overwriting anything. The exit code is 0 if at least one file is
complete.

request looks for the newest transfer in a recording that is not complete and
writes the transmission that asks for its missing parts. encode --parts answers
it: only these bytes of the transfer, counted as decode prints them, with the
same file under the same name.

pack and unpack are for the picture format of section 17.11, a preview and
strips in AV1. Only these two need Pillow 11.3 or later, for its AV1 codec.
unpack also takes a file that ends early and shows what is there so far.

selftest checks the test values of the manual, reads a noisy transmission at
every stage and one with two blocks lost.
"""

from __future__ import annotations

import argparse
import functools
import io
import math
import os
import re
import sys
import wave
import zlib

import numpy as np

SYMBOL_RATE = 2100
CENTRE = 1550
ROLLOFF = 0.2
HALF_SPAN = 12  # pulse length +-12 symbols
PREAMBLE = 96
MODE_SYMBOLS = 64
HEAD = PREAMBLE + MODE_SYMBOLS
DATA_RUN = 90
PILOT_RUN = 10
LEAD_S, TAIL_S = 0.4, 0.2  # silence before and after the row of blocks
DRIVE = 0.891  # peak of the envelope, -1 dBFS

SEED_MODE, SEED_PILOTS, SEED_PLACE, SEED_SCRAMBLE, SEED_PREAMBLE = 2, 3, 4, 5, 4024

FORMAT = 0x10
SPARE_FORMAT = 0x11
SPARE_SUM = 256  # pieces and spare blocks of a transfer, at most
REQUEST_FORMAT = 0x01
REQUEST_NAME = "req.alt"
OVERHEAD = 26  # payload bytes that are not the piece
MAX_FILE = 4 * 1024 * 1024
MAX_NAME = 80
MAX_TRANSFER = 1 + MAX_NAME + MAX_FILE
MAX_PARTS = 100
KEEP_TRANSFERS = 8
MAX_SIDE = 8_192
MAX_PIXELS = 16_000_000
CALL_CHARS = 12
ALPHABET = "\0ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/"

STAGES = [("BPSK 1/2", 1, 1, 2), ("QPSK 1/2", 2, 1, 2), ("QPSK 3/4", 2, 3, 4),
          ("8PSK 2/3", 3, 2, 3), ("16APSK 2/3", 4, 2, 3), ("16APSK 3/4", 4, 3, 4)]

# The tables of the six codes, copied unchanged from section 17.5.
LDPC_TEXT = """
n = 16200, k =  8100   (12 x 8, 18 x 3)
958 2372 3399 3438 3717 4186 5059 6291
1765 2306 3335 3784 5172 5591 6764 8090
203 1293 3077 3486 4093 5304 5865 6217
1118 1261 5679 6174 6299 6390 7162 7870
262 1144 1626 3198 5617 7633 7790 7990
1152 1154 3149 4531 4558 4916 5567 6405
1765 2243 2793 5277 5449 6455 6848 7726
1075 1081 2730 3133 6101 6111 6452 7908
2733 3429 3979 4040 4512 4656 6427 6536
1043 2877 2927 5895 6051 6524 6744 6862
1264 1678 2855 3062 3638 5470 7546 7710
1319 1742 2594 4405 5565 5771 7914 7990
186 851 1265 | 3198 5853 6510 | 206 796 7272 | 559 1058 1351 | 2878 4197 5584
293 1029 5609 | 2331 2647 4730 | 1633 4252 4937 | 1833 4872 7356 | 6104 6253 6985
1578 2241 5374 | 780 3729 7519 | 893 4647 5170 | 292 3007 5941 | 1901 3788 5522
1739 1755 2514 | 3688 4637 7775 | 4876 4916 5450

n = 16200, k = 10800   (4 x 13, 36 x 3)
281 378 796 1027 2929 2940 3699 4064 4103 4250 4431 4715 5292
134 2282 2447 2510 2645 3117 3193 3621 4308 4469 4806 4972 5138
440 871 1442 1715 1846 2323 2725 3417 3536 4379 4688 4774 4793
229 585 740 784 957 1081 1526 1691 1699 2203 3113 3850 4978
3456 4568 5247 | 1842 2074 3844 | 2000 2492 2735 | 125 3649 4748 | 296 2511 4917
3413 3703 4761 | 1838 2687 4355 | 319 2294 2624 | 1742 2506 2590 | 1231 2373 2932
555 863 3427 | 908 2574 5232 | 141 1497 2542 | 1686 1929 4324 | 2330 3396 4880
738 4885 5339 | 971 2206 3343 | 2618 4213 5042 | 37 368 3079 | 492 4756 4949
1075 1234 5365 | 861 1070 2940 | 2824 3607 5051 | 1950 3054 4304 | 1235 3242 4919
753 3989 4172 | 1797 2163 2741 | 245 1540 1826 | 1936 5028 5298 | 4267 4438 5255
201 434 2510 | 116 599 727 | 1769 1797 1833 | 632 666 4888 | 1340 1711 3182
3644 5303 5325

n = 16200, k = 12150   (5 x 12, 40 x 3)
85 504 544 810 1058 1557 1627 1832 2036 3043 3665 3959
20 1095 1257 1915 2494 2621 2706 3393 3399 3481 3553 3728
299 868 1000 1092 1877 2676 2753 3116 3348 3586 3589 3847
359 530 857 1068 1116 1195 1965 2047 2266 3169 3714 3883
52 582 1245 1596 2101 2168 2435 2522 2808 2816 3279 3824
1559 1868 3660 | 69 583 2267 | 146 2256 3740 | 760 3882 4039 | 258 2182 2626
2187 2564 2783 | 666 2497 2610 | 1337 2635 3256 | 864 1693 3679 | 708 2690 3161
1225 2451 3825 | 1107 1670 3286 | 364 2234 3307 | 843 1703 3943 | 2507 3714 4046
1075 1578 3474 | 1452 3606 3913 | 545 1696 3994 | 1298 1931 3412 | 239 1322 2805
873 1762 3182 | 656 2038 3387 | 1460 1666 2378 | 135 2204 2800 | 351 2059 3489
3379 3728 3768 | 1500 2556 3343 | 477 3639 3770 | 3482 3599 3730 | 2986 3041 3982
578 1422 3456 | 1451 3197 3693 | 1574 3745 3832 | 2638 3391 3770 | 2454 2640 3004
555 957 1029 | 1000 1169 3531 | 1211 3812 3983 | 1897 2599 3988 | 3151 3228 3875

n =  3240, k =  1620   (12 x 8, 18 x 3)
208 452 669 678 747 826 1009 1251
355 476 665 754 1032 1121 1364 1610
53 243 617 696 823 1074 1185 1237
34 232 301 640 1139 1508 1530 1608
216 234 628 914 917 969 1122 1289
346 443 553 1055 1106 1315 1372 1550
213 218 542 621 1219 1227 1291 1567
559 672 780 795 911 950 1286 1300
183 585 587 1192 1221 1313 1334 1363
242 359 516 871 1134 1150 1578 1615
37 161 237 245 646 720 909 1354
556 758 997 1018 1150 1291 1427 1462
418 1131 1525 | 86 1214 1265 | 139 170 353 | 48 694 1589 | 465 843 1584
732 902 1329 | 941 1388 1483 | 216 567 690 | 237 1089 1303 | 124 668 1034
262 1318 1398 | 965 1022 1547 | 196 991 1443 | 204 535 769 | 1050 1070 1117
596 702 1450 | 143 756 1109 | 261 1511 1605

n =  3240, k =  2160   (4 x 13, 36 x 3)
41 78 156 207 580 589 739 804 823 850 891 955 1052
34 442 487 510 525 633 637 721 868 889 966 992 1038
126 205 244 434 693 743 795 868 919 982 1000 1051 1056
88 94 269 273 301 337 366 591 652 850 855 963 1025
344 496 1077 | 162 198 1027 | 99 680 961 | 815 1014 1067 | 60 171 222
43 188 865 | 53 109 618 | 37 890 1052 | 164 746 779 | 236 293 527
662 996 1071 | 623 790 929 | 392 441 737 | 180 774 945 | 75 146 738
359 684 808 | 144 783 885 | 119 371 535 | 448 578 642 | 517 921 1069
12 974 1010 | 166 467 833 | 56 150 360 | 207 533 989 | 298 994 1045
171 403 762 | 0 836 912 | 395 981 1044 | 519 817 1066 | 166 668 725
259 420 950 | 493 883 1037 | 55 401 751 | 364 658 1028 | 669 734 827
252 376 742

n =  3240, k =  2430   (5 x 12, 40 x 3)
25 99 109 150 218 312 322 362 416 613 725 794
16 68 132 259 352 411 524 534 588 656 695 715
14 42 106 142 159 212 348 370 561 570 604 808
0 123 209 278 319 332 441 446 560 579 646 763
31 207 230 238 292 310 453 581 591 668 707 765
317 750 778 | 16 657 800 | 369 666 731 | 153 217 539 | 218 739 760
212 618 716 | 278 710 792 | 31 69 389 | 112 336 424 | 163 705 775
189 672 793 | 35 244 675 | 106 201 670 | 146 262 284 | 303 488 782
171 642 798 | 464 668 808 | 19 541 770 | 266 585 789 | 392 565 577
123 184 541 | 231 337 730 | 8 119 165 | 455 553 567 | 56 422 789
478 754 797 | 410 420 631 | 132 636 809 | 400 536 774 | 228 368 562
59 125 568 | 204 274 516 | 62 115 555 | 307 533 626 | 316 447 483
53 511 576 | 154 204 206 | 423 460 763 | 80 497 742 | 44 360 762
"""


class Mode:
    """One line of the table in 17.3. Even numbers are long blocks, odd ones short."""

    def __init__(self, number: int) -> None:
        self.number = number
        self.name, self.bits, num, den = STAGES[number // 2]
        self.n = 3240 if number % 2 else 16200
        self.k = self.n * num // den
        self.payload = self.k // 8
        self.piece = self.payload - OVERHEAD
        self.data_symbols = self.n // self.bits
        self.symbols = HEAD + self.data_symbols // DATA_RUN * (DATA_RUN + PILOT_RUN)
        self.label = f"{self.name} {'short' if number % 2 else 'long'}"


MODES = [Mode(i) for i in range(12)]

# --- random numbers and fixed symbols ---------------------------------------


def xorshift32(seed: int, count: int) -> np.ndarray:
    out = np.empty(count, np.int64)
    state = seed
    for i in range(count):
        state ^= (state << 13) & 0xFFFFFFFF
        state ^= state >> 17
        state ^= (state << 5) & 0xFFFFFFFF
        out[i] = state
    return out


def qpsk_values(seed: int, count: int) -> np.ndarray:
    return xorshift32(seed, count) >> 30


def mode_signs(m: int) -> np.ndarray:
    r = xorshift32(SEED_MODE, MODE_SYMBOLS) >> 31
    w = np.array([bin(m & i).count("1") % 2 for i in range(MODE_SYMBOLS)])
    return np.where(r != w, -1.0, 1.0)


def constellation(bits: int) -> np.ndarray:
    """The points, indexed by the value of the bits (first bit = most significant)."""
    degrees = {1: [0, 180],
               2: [45, 135, 315, 225],
               3: [22.5, 67.5, 157.5, 112.5, 337.5, 292.5, 202.5, 247.5],
               4: [45, 315, 135, 225, 15, 345, 165, 195,
                   75, 285, 105, 255, 45, 315, 135, 225]}[bits]
    points = np.exp(1j * np.deg2rad(degrees))
    if bits == 4:
        ratio = 2.85
        outer = ratio * math.sqrt(16 / (4 + 12 * ratio ** 2))
        points *= np.where(np.arange(16) < 12, outer, outer / ratio)
    return points


QPSK = constellation(2)
PREAMBLE_SYMBOLS = QPSK[qpsk_values(SEED_PREAMBLE, PREAMBLE)]
MODE_TABLE = np.array([mode_signs(m) for m in range(12)])


@functools.lru_cache(maxsize=None)
def layout(number: int) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Where the known symbols of a block are, their values, and where the data is."""
    mode = MODES[number]
    index = np.arange(mode.symbols)
    in_group = (index - HEAD) % (DATA_RUN + PILOT_RUN)
    is_known = (index < HEAD) | (in_group >= DATA_RUN)
    known = index[is_known]
    pilots = QPSK[qpsk_values(SEED_PILOTS, len(known) - HEAD)]
    return known, np.concatenate([PREAMBLE_SYMBOLS, MODE_TABLE[number], pilots]), index[~is_known]


# --- scrambling, LDPC code, reordering --------------------------------------


@functools.lru_cache(maxsize=None)
def scramble_bits(k: int) -> np.ndarray:
    return (xorshift32(SEED_SCRAMBLE, k) >> 31).astype(np.uint8)


@functools.lru_cache(maxsize=None)
def places(n: int) -> np.ndarray:
    place = list(range(n))
    numbers = xorshift32(SEED_PLACE, n - 1).tolist()
    for i, r in zip(range(n - 1, 0, -1), numbers):
        j = r % (i + 1)
        place[i], place[j] = place[j], place[i]
    return np.array(place)


def parse_tables(text: str) -> dict[tuple[int, int], list[list[int]]]:
    tables: dict[tuple[int, int], list[list[int]]] = {}
    rows: list[list[int]] = []
    for line in text.strip().splitlines():
        head = re.match(r"n =\s*(\d+), k =\s*(\d+)", line)
        if head:
            rows = tables.setdefault((int(head[1]), int(head[2])), [])
        elif line.strip():
            rows += [[int(t) for t in group.split()] for group in line.split("|")]
    return tables


LDPC_TABLES = parse_tables(LDPC_TEXT)


@functools.lru_cache(maxsize=None)
def data_edges(n: int, k: int) -> tuple[np.ndarray, np.ndarray]:
    """(check, data bit) of every one in the data part of the check matrix."""
    size, m = n // 60, n - k
    q = m // size
    z = np.arange(size)
    checks, bits = [], []
    for g, row in enumerate(LDPC_TABLES[(n, k)]):
        for t in row:
            checks.append((t + z * q) % m)
            bits.append(g * size + z)
    return np.concatenate(checks), np.concatenate(bits)


def ldpc_encode(data: np.ndarray, n: int) -> np.ndarray:
    k = len(data)
    checks, bits = data_edges(n, k)
    sums = np.bincount(checks, weights=data[bits], minlength=n - k).astype(np.int64) & 1
    return np.concatenate([data, np.cumsum(sums) & 1]).astype(np.uint8)


@functools.lru_cache(maxsize=None)
def all_edges(n: int, k: int) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """All ones of the check matrix sorted by check, and where each check begins."""
    checks, bits = data_edges(n, k)
    i = np.arange(n - k)
    checks = np.concatenate([checks, i, i[1:]])
    bits = np.concatenate([bits, k + i, k + i[:-1]])
    order = np.argsort(checks, kind="stable")
    checks, bits = checks[order], bits[order]
    return checks, bits, np.searchsorted(checks, i)


def ldpc_decode(llr: np.ndarray, k: int, iterations: int = 60) -> tuple[np.ndarray, bool]:
    """Sum-product belief propagation; llr > 0 means bit 0. Returns (llr, all checks fit)."""
    n = len(llr)
    checks, bits, first = all_edges(n, k)

    def phi(x: np.ndarray) -> np.ndarray:  # -log(tanh(x / 2)), its own inverse
        return np.log1p(2.0 / np.expm1(np.clip(x, 1e-9, 40.0)))

    to_bit = np.zeros(len(checks))
    total = llr
    for _ in range(iterations):
        to_check = total[bits] - to_bit
        negative = to_check < 0
        size = phi(np.abs(to_check))
        odd = np.add.reduceat(negative.astype(np.int64), first) & 1
        size = phi(np.add.reduceat(size, first)[checks] - size)
        to_bit = np.where(odd[checks] ^ negative, -size, size)
        total = llr + np.bincount(bits, weights=to_bit, minlength=n)
        if not np.any(np.add.reduceat((total[bits] < 0).astype(np.int64), first) & 1):
            return total, True
    return total, False


# --- transfer, payload, block -----------------------------------------------


def normalize_callsign(callsign: str) -> str:
    call = callsign.strip().upper()
    if not re.fullmatch(r"[A-Z0-9/]{3,12}", call) or not re.search(r"[A-Z]", call) \
            or not re.search(r"[0-9]", call):
        raise ValueError(f"'{callsign}' is not a callsign (3 to {CALL_CHARS} characters, A-Z, 0-9 and /)")
    return call


def pack_callsign(call: str) -> bytes:
    value = 0
    for c in call.ljust(CALL_CHARS, "\0"):
        value = value << 6 | ALPHABET.index(c)
    return value.to_bytes(9, "big")


def unpack_callsign(raw: bytes) -> str:
    """0 ends the callsign, codes that do not exist are skipped."""
    value = int.from_bytes(raw, "big")
    codes = [value >> 6 * i & 63 for i in range(CALL_CHARS - 1, -1, -1)]
    return "".join(ALPHABET[c] for c in codes if c < len(ALPHABET)).split("\0")[0]


def make_transfer(name: str, content: bytes) -> bytes:
    if not content:
        raise ValueError("the file is empty")
    if len(content) > MAX_FILE:
        raise ValueError(f"the file has {len(content)} bytes, at most {MAX_FILE} are possible")
    name = "".join(c if " " <= c <= "~" else "_" for c in name)
    if len(name) > MAX_NAME:  # keep the extension
        stem, ext = os.path.splitext(name)
        ext = ext[:16]
        name = stem[:MAX_NAME - len(ext)] + ext
    return bytes([len(name)]) + name.encode("ascii") + content


# The field GF(256) as powers of 2, for the spare blocks of 17.3.
GF_POWER = [1]
while len(GF_POWER) < 255:
    GF_POWER.append(GF_POWER[-1] << 1 ^ (0x11D if GF_POWER[-1] & 128 else 0))
GF_LOG = {value: exponent for exponent, value in enumerate(GF_POWER)}


def gf_inverse(a: int) -> int:
    return GF_POWER[-GF_LOG[a] % 255]


def gf_scale(factor: int, values: np.ndarray) -> np.ndarray:
    """Every byte times factor."""
    if factor == 0:
        return np.zeros_like(values)
    table = [0] + [GF_POWER[(GF_LOG[factor] + GF_LOG[v]) % 255] for v in range(1, 256)]
    return np.array(table, np.uint8)[values]


def spare_factor(number: int, piece: int) -> int:
    return gf_inverse(255 - number ^ piece)


def cut(transfer: bytes, size: int) -> np.ndarray:
    """The transfer in rows of size bytes, the last one filled up with zeros."""
    count = -(-len(transfer) // size)
    return np.frombuffer(bytes(transfer).ljust(count * size, b"\0"), np.uint8).reshape(count, size)


def spare_bytes(transfer: bytes, size: int, number: int) -> bytes:
    out = np.zeros(size, np.uint8)
    for i, piece in enumerate(cut(transfer, size)):
        out ^= gf_scale(spare_factor(number, i), piece)
    return out.tobytes()


def fill_lost(transfer: bytes, size: int, lost: list[int], spares: dict[int, bytes]) -> bytes:
    """The whole transfer from one without the pieces in lost and as many spare blocks."""
    pieces = cut(transfer, size).copy()
    pieces[lost] = 0
    rows = []  # one equation per spare block: factors of the lost pieces, then their sum
    for number, content in list(spares.items())[:len(lost)]:
        known = np.frombuffer(spare_bytes(pieces.tobytes(), size, number), np.uint8)
        factors = [spare_factor(number, i) for i in lost]
        rows.append(np.concatenate([np.array(factors, np.uint8), known ^ np.frombuffer(content, np.uint8)]))
    for i in range(len(lost)):
        rows[i] = gf_scale(gf_inverse(int(rows[i][i])), rows[i])
        for j in range(len(lost)):
            if j != i:
                rows[j] = rows[j] ^ gf_scale(int(rows[j][i]), rows[i])
    for i, row in zip(lost, rows):
        pieces[i] = row[len(lost):]
    return pieces.tobytes()[:len(transfer)]


def spare_count(total: int, stage: int, percent: int) -> int:
    pieces = -(-total // MODES[2 * stage].piece)
    return max(0, min((pieces * percent + 50) // 100, SPARE_SUM - pieces))


def make_payload(mode: Mode, transfer: bytes, position: int, length: int, call: str, spare: bool = False) -> bytes:
    """A piece of the transfer, or spare block number position."""
    content = spare_bytes(transfer, length, position) if spare else transfer[position:position + length]
    body = bytes([SPARE_FORMAT if spare else FORMAT]) + zlib.crc32(transfer).to_bytes(4, "big") \
        + len(transfer).to_bytes(3, "big") + position.to_bytes(3, "big") + length.to_bytes(2, "big") \
        + pack_callsign(call) + content
    body = body.ljust(mode.payload - 4, b"\0")
    return body + zlib.crc32(body).to_bytes(4, "big")


def parse_payload(mode: Mode, payload: bytes) -> dict | None:
    """The fields of a payload, or None if the CRC or any number in it is wrong."""
    if payload[0] not in (FORMAT, SPARE_FORMAT) or zlib.crc32(payload[:-4]) != int.from_bytes(payload[-4:], "big"):
        return None
    total = int.from_bytes(payload[5:8], "big")
    position = int.from_bytes(payload[8:11], "big")
    length = int.from_bytes(payload[11:13], "big")
    call = unpack_callsign(payload[13:22])
    spare = payload[0] == SPARE_FORMAT
    if not 2 <= total <= MAX_TRANSFER or not 1 <= length <= mode.piece:
        return None
    if -(-total // length) + position >= SPARE_SUM if spare else position + length > total:
        return None
    return {"id": int.from_bytes(payload[1:5], "big"), "total": total, "position": position,
            "length": length, "callsign": call, "spare": spare, "piece": payload[22:22 + length]}


def sent_bits(mode: Mode, payload: bytes) -> np.ndarray:
    data = np.zeros(mode.k, np.uint8)
    data[:8 * len(payload)] = np.unpackbits(np.frombuffer(payload, np.uint8))
    sent = np.empty(mode.n, np.uint8)
    sent[places(mode.n)] = ldpc_encode(data ^ scramble_bits(mode.k), mode.n)
    return sent


def block_symbols(mode: Mode, payload: bytes) -> np.ndarray:
    known, values, data = layout(mode.number)
    weights = 1 << np.arange(mode.bits - 1, -1, -1)
    out = np.empty(mode.symbols, complex)
    out[known] = values
    out[data] = constellation(mode.bits)[sent_bits(mode, payload).reshape(-1, mode.bits) @ weights]
    return out


def plan_blocks(total: int, stage: int) -> list[tuple[Mode, int, int]]:
    """(mode, position, length): long blocks, the end in short ones if that is quicker."""
    long, short = MODES[2 * stage], MODES[2 * max(stage - 1, 0) + 1]
    rest = total % long.piece
    end = total - rest
    plan = [(long, p, long.piece) for p in range(0, end, long.piece)]
    last = short if math.ceil(rest / short.piece) * short.symbols < long.symbols else long
    return plan + [(last, p, min(last.piece, total - p)) for p in range(end, total, last.piece)]


def plan_parts(parts: list[tuple[int, int]], stage: int) -> list[tuple[Mode, int, int]]:
    """The blocks for some parts of a transfer; every part starts a block of its own."""
    return [(m, begin + p, n) for begin, length in parts for m, p, n in plan_blocks(length, stage)]


def parse_parts(text: str, total: int) -> list[tuple[int, int]]:
    """Position and length of "1404..4211,20500..20999", first and last byte each."""
    parts = []
    for item in text.split(","):
        match = re.fullmatch(r"\s*(\d+)\.\.(\d+)\s*", item)
        if not match or not int(match[1]) <= int(match[2]) < total:
            raise ValueError(f"no part of a transfer with {total} bytes: {item}")
        parts.append((int(match[1]), int(match[2]) - int(match[1]) + 1))
    return parts


# --- requests ---------------------------------------------------------------


def make_request(transfer_id: int, total: int, parts: list[tuple[int, int]]) -> bytes:
    if len(parts) > MAX_PARTS:  # the last part covers all the rest
        begin = parts[MAX_PARTS - 1][0]
        parts = parts[:MAX_PARTS - 1] + [(begin, parts[-1][0] + parts[-1][1] - begin)]
    return bytes([REQUEST_FORMAT]) + transfer_id.to_bytes(4, "big") + total.to_bytes(3, "big") \
        + b"".join(p.to_bytes(3, "big") + n.to_bytes(3, "big") for p, n in parts)


def parse_request(content: bytes) -> tuple[int, int, list[tuple[int, int]]] | None:
    count, odd = divmod(len(content) - 8, 6)
    if odd or not 1 <= count <= MAX_PARTS or content[0] != REQUEST_FORMAT:
        return None
    total = int.from_bytes(content[5:8], "big")
    parts, end = [], -1
    for at in range(8, len(content), 6):
        position, length = int.from_bytes(content[at:at + 3], "big"), int.from_bytes(content[at + 3:at + 6], "big")
        if position <= end or length < 1 or position + length > total:
            return None
        parts.append((position, length))
        end = position + length
    return (int.from_bytes(content[1:5], "big"), total, parts) if 2 <= total <= MAX_TRANSFER else None


# --- the waveform -----------------------------------------------------------


def rrc(u: np.ndarray) -> np.ndarray:
    """The pulse h(u), u in symbols."""
    b = ROLLOFF
    u = np.asarray(u, dtype=float)
    out = np.empty_like(u)
    at_zero = np.abs(u) < 1e-12
    at_edge = np.abs(np.abs(u) - 1.0 / (4.0 * b)) < 1e-9
    rest = ~(at_zero | at_edge)
    out[at_zero] = 1.0 - b + 4.0 * b / math.pi
    out[at_edge] = b / math.sqrt(2.0) * ((1 + 2 / math.pi) * math.sin(math.pi / (4 * b))
                                         + (1 - 2 / math.pi) * math.cos(math.pi / (4 * b)))
    x = u[rest]
    out[rest] = (np.sin(math.pi * x * (1 - b)) + 4 * b * x * np.cos(math.pi * x * (1 + b))) \
        / (math.pi * x * (1 - (4 * b * x) ** 2))
    out[(u < -HALF_SPAN) | (u >= HALF_SPAN)] = 0.0
    return out


def envelope_chunks(symbols: np.ndarray, rate: int, chunk: int = 1 << 18):
    """x(t) in pieces, as (number of the first sample, samples)."""
    span = 2 * HALF_SPAN
    padded = np.concatenate([np.zeros(span, complex), symbols, np.zeros(span + 1, complex)])
    # Sample n lies n * 2100 / rate symbols after the start; the fraction repeats.
    step = math.gcd(rate, SYMBOL_RATE)
    fractions = np.arange(rate // step) * step / rate
    table = np.stack([rrc(fractions + i - HALF_SPAN) for i in range(span)], axis=1)
    count = (len(symbols) + span) * rate // SYMBOL_RATE
    for start in range(0, count, chunk):
        whole, part = np.divmod(np.arange(start, min(start + chunk, count), dtype=np.int64) * SYMBOL_RATE, rate)
        yield start, sum(table[part // step, i] * padded[whole - i + span] for i in range(span))


def audio_chunks(symbols: np.ndarray, rate: int):
    """a(t) of 17.7 in pieces, the peak of the envelope is 1."""
    peak = max(float(np.max(np.abs(x))) for _, x in envelope_chunks(symbols, rate))
    for start, x in envelope_chunks(symbols, rate):
        n = np.arange(start, start + len(x), dtype=np.int64)
        yield np.real(x * np.exp(2j * math.pi / rate * (n * CENTRE % rate))) / peak


def modulate(symbols: np.ndarray, rate: int) -> np.ndarray:
    return np.concatenate(list(audio_chunks(symbols, rate)))


def transmission_symbols(transfer: bytes, call: str, plan: list[tuple[Mode, int, int]],
                         spares: int = 0) -> np.ndarray:
    """The blocks of the plan, and spare blocks like its first one."""
    blocks = [block_symbols(m, make_payload(m, transfer, p, n, call)) for m, p, n in plan]
    first = plan[0][0]
    blocks += [block_symbols(first, make_payload(first, transfer, r, first.piece, call, True)) for r in range(spares)]
    return np.concatenate(blocks)


# --- the decoder: from audio to baseband ------------------------------------

PER_SYMBOL = 4
WORK_RATE = PER_SYMBOL * SYMBOL_RATE
FINE = 8  # samples per symbol while a block is measured
# A preamble is looked for in these bands side by side, in each up to SEARCH_HZ off.
BANDS = [0, 128, -128, 256, -256]


def matched_response(freqs: np.ndarray) -> np.ndarray:
    """Frequency response of the root raised cosine."""
    x = (np.abs(freqs) / SYMBOL_RATE - (1 - ROLLOFF) / 2) / ROLLOFF
    return np.cos(math.pi / 2 * np.clip(x, 0.0, 1.0))


def cut_spectrum(spectrum: np.ndarray, m: int) -> np.ndarray:
    """Shorten or lengthen a spectrum to m bins, that is, resample. Keeps the amplitude."""
    n, half = len(spectrum), min(len(spectrum), m) // 2
    out = np.zeros(m, complex)
    out[:half], out[-half:] = spectrum[:half], spectrum[-half:]
    return out * (m / n)


def to_baseband(audio: np.ndarray, rate: int) -> tuple[np.ndarray, list[np.ndarray]]:
    """1550 Hz to 0 Hz at 8.4 kHz: once flat (+-1.7 kHz), and for every band through the
    matched filter, with the middle of the band at 0 Hz."""
    step_s, margin_s = 20, 1
    seconds = math.ceil(len(audio) / rate)
    flat = np.zeros(seconds * WORK_RATE, np.complex64)
    matched = [np.zeros_like(flat) for _ in BANDS]
    size = (step_s + 2 * margin_s) * rate
    mixer = np.exp(-2j * math.pi / rate * (np.arange(size, dtype=np.int64) * CENTRE % rate))
    freqs = np.fft.fftfreq(size // rate * WORK_RATE, 1 / WORK_RATE)
    band = np.cos(math.pi / 2 * np.clip((np.abs(freqs) - 1700) / 400, 0, 1))
    shapes = [matched_response(freqs - hz) for hz in BANDS]
    for second in range(0, seconds, step_s):
        begin = (second - margin_s) * rate
        part = np.zeros(size)
        piece = audio[max(begin, 0):begin + size]
        part[max(-begin, 0):max(-begin, 0) + len(piece)] = piece
        spectrum = cut_spectrum(np.fft.fft(part * mixer), len(freqs)) * band
        lo, hi = second * WORK_RATE, min(second + step_s, seconds) * WORK_RATE
        inner = slice(margin_s * WORK_RATE, margin_s * WORK_RATE + hi - lo)
        flat[lo:hi] = np.fft.ifft(spectrum)[inner]
        for one, hz, shape in zip(matched, BANDS, shapes):
            one[lo:hi] = np.fft.ifft(spectrum * shape)[inner] \
                * np.exp(-2j * math.pi / WORK_RATE * (np.arange(lo, hi, dtype=np.int64) * hz % WORK_RATE))
    return flat, matched


# --- the decoder: find a block and measure it -------------------------------

SEARCH_HZ = np.arange(-64, 65, 8)
SEARCH_SHARE = 0.18  # noise alone stays well below


def match_preamble(matched: np.ndarray) -> list[tuple[float, int, float]]:
    """(share, sample, rough offset in Hz) wherever enough of the energy fits the preamble."""
    group = 8
    reach = (PREAMBLE - 1) * PER_SYMBOL
    centres = (np.arange(PREAMBLE // group) * group + (group - 1) / 2) / SYMBOL_RATE
    turn = np.exp(-2j * math.pi * np.outer(SEARCH_HZ, centres)).astype(np.complex64)
    x = np.concatenate([matched, np.zeros(reach, np.complex64)])
    floor = 1e-9 * float(np.max(np.abs(x)) ** 2) + 1e-30
    hits: list[tuple[float, int, float]] = []
    chunk = 1 << 17
    for start in range(0, len(matched), chunk):
        count = min(chunk, len(matched) - start)
        sums = np.zeros((PREAMBLE // group, count), np.complex64)
        energy = np.zeros(count)
        for i, symbol in enumerate(PREAMBLE_SYMBOLS.astype(np.complex64)):
            part = x[start + i * PER_SYMBOL:start + i * PER_SYMBOL + count]
            sums[i // group] += np.conj(symbol) * part
            energy += np.abs(part) ** 2
        power = np.abs(turn @ sums) ** 2
        best = np.argmax(power, axis=0)
        share = power[best, np.arange(count)] / (PREAMBLE * energy + floor)
        hits += [(float(share[i]), start + int(i), float(SEARCH_HZ[best[i]]))
                 for i in np.flatnonzero(share > SEARCH_SHARE)]
    return hits


def find_preambles(bands: list[np.ndarray]) -> list[tuple[int, float]]:
    """(sample, rough offset in Hz): the best place of each cluster."""
    hits = [(share, at, hz + middle) for band, middle in zip(bands, BANDS) for share, at, hz in match_preamble(band)]
    kept: dict[int, tuple[int, float]] = {}
    width = 10 * PER_SYMBOL
    for _, at, hz in sorted(hits, reverse=True):
        if not any(abs(kept[c][0] - at) < width for c in range(at // width - 1, at // width + 2) if c in kept):
            kept[at // width] = (at, hz)
    return sorted(kept.values())


def cut_block(flat: np.ndarray, at: float, symbols: int, offset: float) -> tuple[np.ndarray, float]:
    """Cut out a block, take out the offset, filter, double the rate. Returns (samples, symbol 0)."""
    margin = 40 * PER_SYMBOL
    begin = int(round(at)) - margin
    size = symbols * PER_SYMBOL + 2 * margin
    part = np.zeros(size, complex)
    piece = flat[max(begin, 0):max(begin + size, 0)]
    part[max(-begin, 0):max(-begin, 0) + len(piece)] = piece
    part *= np.exp(-2j * math.pi * offset / WORK_RATE * (np.arange(size) + begin - at))
    spectrum = np.fft.fft(part) * matched_response(np.fft.fftfreq(size, 1 / WORK_RATE))
    ratio = FINE // PER_SYMBOL
    return np.fft.ifft(cut_spectrum(spectrum, ratio * size)), (at - begin) * ratio


def sample_at(x: np.ndarray, where: np.ndarray) -> np.ndarray:
    """Cubic interpolation between the samples."""
    where = np.clip(where, 1, len(x) - 3)
    i = np.floor(where).astype(np.int64)
    u = where - i
    return (x[i - 1] * (-u * (u - 1) * (u - 2) / 6) + x[i] * ((u + 1) * (u - 1) * (u - 2) / 2)
            + x[i + 1] * (-(u + 1) * u * (u - 2) / 2) + x[i + 2] * ((u + 1) * u * (u - 1) / 6))


def read_mode(flat: np.ndarray, at: int, offset: float) -> tuple[int, float, float] | None:
    """(mode number, better place, better offset) from preamble and mode symbols."""
    x, zero = cut_block(flat, at, HEAD, offset)
    index = np.arange(HEAD)
    hz = np.arange(-9, 9.1, 0.5)
    turn = np.exp(-2j * math.pi * np.outer(hz, index / SYMBOL_RATE))
    expected = np.concatenate([np.tile(PREAMBLE_SYMBOLS, (12, 1)), MODE_TABLE], axis=1).conj()
    best = (0.0, 0, 0.0, 0.0)
    for shift in np.arange(-3, 4) / 8:  # in symbols
        y = sample_at(x, zero + (index + shift) * FINE)
        share = np.abs((expected * y) @ turn.T) ** 2 / (HEAD * np.sum(np.abs(y) ** 2) + 1e-30)
        m, f = np.unravel_index(np.argmax(share), share.shape)
        if share[m, f] > best[0]:
            best = (float(share[m, f]), int(m), at + shift * PER_SYMBOL, offset + float(hz[f]))
    return best[1:] if best[0] > 0.17 else None


def measure_block(x: np.ndarray, zero: float, mode: Mode) -> tuple[float, float, float, float]:
    """(clock error, shift in symbols, offset in Hz, drift in Hz/s) that fit the known symbols best.

    Known symbols are added up by tens, those over windows of 0.6 s with their
    phase, and the windows by power: that way a restless carrier does no harm.
    """
    known, values, _ = layout(mode.number)
    seconds = known.reshape(-1, 10).mean(axis=1) / SYMBOL_RATE
    windows = [np.flatnonzero((seconds / 0.6).astype(int) == w) for w in range(int(seconds[-1] / 0.6) + 1)]
    duration = mode.symbols / SYMBOL_RATE

    def best_of(clocks, shifts, offsets, drifts):
        timing = np.array([(c, s) for c in clocks for s in shifts])
        carrier = np.array([(f, d) for f in offsets for d in drifts])
        where = zero + (known * (1 + timing[:, :1]) + timing[:, 1:]) * FINE
        sums = (sample_at(x, where) * values.conj()).reshape(len(timing), -1, 10).sum(axis=2)
        turn = np.exp(-2j * math.pi * (np.outer(seconds, carrier[:, 0]) + np.outer(seconds ** 2 / 2, carrier[:, 1])))
        power = sum(np.abs(sums[:, w] @ turn[w]) ** 2 for w in windows if len(w))
        a, b = np.unravel_index(np.argmax(power), power.shape)
        return (*timing[a], *carrier[b])

    def around(centre, step, reach):
        return centre + step * np.arange(-reach, reach + 1)

    steps = [0.15 / mode.symbols, 0.1, 0.3, min(0.4 / duration, 0.5)]
    reach = [math.ceil(100e-6 / steps[0]), 2, 10, math.ceil(2.0 / steps[3])]
    found = (0.0, 0.0, 0.0, 0.0)
    for _ in range(4):
        found = best_of(*(around(c, s, r) for c, s, r in zip(found, steps, reach)))
        steps, reach = [s / 2 for s in steps], [2, 2, 2, 2]
    return found


# --- the decoder: phase, bits, payload --------------------------------------


def smooth_gain(y: np.ndarray, reference: np.ndarray, width: float) -> np.ndarray:
    """Amplitude and phase of the carrier at every symbol, averaged over neighbours.

    reference holds the known (or provisionally decided) symbols, 0 elsewhere.
    width is the standard deviation of the averaging in slots of ten symbols.
    """
    slots = len(y) // 10
    top = (y * reference.conj()).reshape(slots, 10).sum(axis=1)
    bottom = (np.abs(reference) ** 2).reshape(slots, 10).sum(axis=1)
    reach = int(4 * width)
    kernel = np.exp(-0.5 * (np.arange(-reach, reach + 1) / width) ** 2)
    gain = np.convolve(top, kernel)[reach:-reach] / (np.convolve(bottom, kernel)[reach:-reach] + 1e-12)
    centres, index = np.arange(slots) * 10 + 4.5, np.arange(len(y))
    return np.interp(index, centres, gain.real) + 1j * np.interp(index, centres, gain.imag)


def bit_table(bits: int) -> np.ndarray:
    return np.arange(1 << bits)[:, None] >> np.arange(bits - 1, -1, -1) & 1


def soft_bits(y: np.ndarray, gain: np.ndarray, noise: float, bits: int) -> np.ndarray:
    """log(P(0) / P(1)) of every bit."""
    closeness = -np.abs(y[:, None] - gain[:, None] * constellation(bits)) ** 2 / noise
    ones = bit_table(bits).astype(bool)
    llr = [np.logaddexp.reduce(closeness[:, ~ones[:, b]], axis=1)
           - np.logaddexp.reduce(closeness[:, ones[:, b]], axis=1) for b in range(bits)]
    return np.clip(np.stack(llr, axis=1).ravel(), -30, 30)


def soft_symbols(llr: np.ndarray, bits: int) -> np.ndarray:
    """The expected symbol for the given bit probabilities."""
    p_one = 1 / (1 + np.exp(np.clip(llr, -30, 30))).reshape(-1, 1, bits)
    return np.prod(np.where(bit_table(bits) == 1, p_one, 1 - p_one), axis=2) @ constellation(bits)


def read_payload(y: np.ndarray, mode: Mode, repeats: int = 4) -> dict | None:
    known, values, data = layout(mode.number)
    place = places(mode.n)
    reference = np.zeros(mode.symbols, complex)
    reference[known] = values
    width = 25.0
    for _ in range(1 + repeats):
        gain = smooth_gain(y, reference, width)
        noise = float(np.mean(np.abs(y[known] - gain[known] * values) ** 2)) + 1e-12 * float(np.mean(np.abs(y) ** 2)) + 1e-30
        llr = soft_bits(y[data], gain[data], noise, mode.bits)
        decoded, fits = ldpc_decode(llr[place], mode.k)
        if fits:
            bits = (decoded[:mode.k] < 0).astype(np.uint8) ^ scramble_bits(mode.k)
            return parse_payload(mode, np.packbits(bits[:8 * mode.payload]).tobytes())
        sent = np.empty(mode.n)
        sent[place] = decoded
        reference[data] = soft_symbols(sent, mode.bits)
        width = 10.0
    return None


def decode_blocks(audio: np.ndarray, rate: int):
    """Every valid block, in the order of time."""
    if not len(audio):
        return
    flat, matched = to_baseband(audio, rate)
    busy_until = -1.0
    for at, rough in find_preambles(matched):
        if at < busy_until:
            continue
        head = read_mode(flat, at, rough)
        if head is None:
            continue
        mode, place, offset = MODES[head[0]], head[1], head[2]
        x, zero = cut_block(flat, place, mode.symbols, offset)
        clock, shift, more, drift = measure_block(x, zero, mode)
        index = np.arange(mode.symbols)
        t = index / SYMBOL_RATE
        y = sample_at(x, zero + (index * (1 + clock) + shift) * FINE) \
            * np.exp(-2j * math.pi * (more * t + drift * t ** 2 / 2))
        block = read_payload(y, mode)
        if block is None:
            continue
        busy_until = place + (mode.symbols - 20) * PER_SYMBOL
        block.update(mode=mode, start_s=(place + shift * PER_SYMBOL) / WORK_RATE, offset_hz=offset + more,
                     drift_hz_s=drift, clock_ppm=clock * 1e6)
        yield block


# --- put the pieces together ------------------------------------------------


class Assembler:
    """Collects the pieces of the last eight transfers."""

    def __init__(self) -> None:
        self.open: dict[tuple[int, int], tuple[bytearray, bytearray]] = {}
        self.done: set[tuple[int, int]] = set()
        self.spares: dict[tuple[int, int], dict[int, bytes]] = {}  # of one length

    def add(self, block: dict) -> tuple[str, bytes] | None:
        """Name and content once the transfer is complete and its id is right."""
        key = (block["id"], block["total"])
        if key in self.done:
            return None
        data, have = self.open.pop(key, None) or (bytearray(key[1]), bytearray(key[1]))
        self.open[key] = (data, have)  # now the newest
        while len(self.open) > KEEP_TRANSFERS:
            oldest = next(iter(self.open))
            del self.open[oldest]
            self.spares.pop(oldest, None)
        size = block["length"]
        if block["spare"]:
            spares = self.spares.setdefault(key, {})
            if any(len(s) != size for s in spares.values()):
                spares.clear()
            spares[block["position"]] = block["piece"]
        else:
            begin, end = block["position"], block["position"] + size
            data[begin:end] = block["piece"]
            have[begin:end] = b"\1" * size
        self.fill(key, data, have)
        if 0 in have:
            return None
        del self.open[key]
        self.spares.pop(key, None)
        if zlib.crc32(data) != key[0] or data[0] > MAX_NAME or 1 + data[0] >= len(data):
            return None
        self.done.add(key)
        name = data[1:1 + data[0]].decode("ascii", "replace")
        return name, bytes(data[1 + data[0]:])

    def fill(self, key: tuple[int, int], data: bytearray, have: bytearray) -> None:
        """Complete the transfer if there are as many spare blocks as pieces with a gap."""
        spares = self.spares.get(key)
        if not spares:
            return
        size = len(next(iter(spares.values())))
        lost = [i for i in range(-(-len(data) // size)) if 0 in have[i * size:(i + 1) * size]]
        if 0 < len(lost) <= len(spares):
            data[:] = fill_lost(bytes(data), size, lost, spares)
            have[:] = b"\1" * len(have)

    def missing(self) -> list[tuple[int, int, list[tuple[int, int]]]]:
        """(id, length, missing parts) of every incomplete transfer."""
        return [(key[0], key[1], [(m.start(), m.end() - m.start()) for m in re.finditer(b"\0+", have)])
                for key, (_, have) in self.open.items()]


def safe_name(name: str) -> str:
    """A received name as a plain file name: no path, nothing reserved."""
    name = re.split(r"[/\\]", name)[-1]
    name = re.sub(r'[^ -~]|[<>:"|?*]', "_", name).strip(" ").rstrip(" .")
    if re.fullmatch(r"(con|prn|aux|nul|conin\$|conout\$|com\d|lpt\d)\s*(\..*)?", name, re.IGNORECASE):
        name = "_" + name
    return name[:MAX_NAME] or "unnamed"


def store(folder: str, name: str, content: bytes) -> str:
    """Write a new file, never over an existing one."""
    os.makedirs(folder, exist_ok=True)
    stem, ext = os.path.splitext(safe_name(name))
    for number in range(10000):
        path = os.path.join(folder, f"{stem}{f'-{number}' if number else ''}{ext}")
        try:
            with open(path, "xb") as f:
                f.write(content)
            return path
        except FileExistsError:
            continue
    raise OSError(f"no free name for {name} in {folder}")


def request_lines(content: bytes, call: str) -> list[str]:
    request = parse_request(content)
    if request is None:
        return [f"request from {call}: not valid"]
    transfer_id, total, parts = request
    return [f"request from {call}: transfer {transfer_id:08X}, {total} bytes, {len(parts)} part(s) missing"] \
        + [f"    bytes {p}..{p + n - 1}  ({n})" for p, n in parts]


# --- pictures as a preview and strips ----------------------------------------

PICTURE_MAGIC = b"SXP1"
PICTURE_FIXED = 13  # bytes up to and including the length of the preview
PREVIEW_SCALE = 4


TEST_PICTURE = (
    "5358503100200020001000002D0000260000260A081808BF6880868342322117878786218492493E454000903EB0D3FD8AFA"
    "DE26CCE04E70A5B3EB6594A61A120A091810FFED1010D06840321917878786218492493E400000AEBC3B178082A6FBBDED13"
    "1ED00A091810FFED1010D06840321917878786218492493E400000AEBC3B177CB5818CC9051594D0")


def picture_parts(content: bytes) -> tuple[int, int, int, list[tuple[int, int]]] | None:
    """Width, height, height of a strip and (position, length) of the preview and
    of every strip. None if the header is not valid or not complete."""
    if len(content) < PICTURE_FIXED or content[:4] != PICTURE_MAGIC:
        return None
    width, height, strip = (int.from_bytes(content[i:i + 2], "big") for i in (4, 6, 8))
    if not 1 <= width <= MAX_SIDE or not 1 <= height <= MAX_SIDE or width * height > MAX_PIXELS:
        return None
    if strip < 16 or strip % 2:
        return None
    first = PICTURE_FIXED + 3 * ((height + strip - 1) // strip)
    if len(content) < first:
        return None
    parts, at = [], first
    for i in range(PICTURE_FIXED - 3, first, 3):
        length = int.from_bytes(content[i:i + 3], "big")
        parts.append((at, length))
        at += length
    return width, height, strip, parts


def av1_units(data: bytes) -> list[tuple[int, bytes, bytes]]:
    """Type, whole unit and content of every OBU, all of which carry their size."""
    units, at = [], 0
    while at < len(data):
        head = data[at]
        if not head & 2:
            raise ValueError("OBU without a size")
        begin = at + 1 + (head >> 2 & 1)
        size = shift = 0
        while True:
            byte = data[begin]
            begin += 1
            size |= (byte & 127) << shift
            shift += 7
            if byte < 128:
                break
        units.append((head >> 3 & 15, data[at:begin + size], data[begin:begin + size]))
        at = begin + size
    return units


def as_avif(part: bytes, width: int, height: int) -> bytes:
    """The AV1 data of one part as an AVIF file, for any program that opens those."""

    def box(kind: bytes, *content: bytes) -> bytes:
        body = b"".join(content)
        return (len(body) + 8).to_bytes(4, "big") + kind + body

    sequence = next(unit for unit in av1_units(part) if unit[0] == 1)
    bits = int.from_bytes(sequence[2][:2], "big")
    reduced = bits >> 11 & 1
    level = bits >> 6 & 31 if reduced else 31
    config = bytes([0x81, (bits >> 13) << 5 | level, 0x0C, 0]) + sequence[1]
    full = bytes(4)  # version and flags
    properties = box(b"ipco", box(b"ispe", full, width.to_bytes(4, "big"), height.to_bytes(4, "big")),
                     box(b"pixi", full, b"\3\x08\x08\x08"), box(b"av1C", config),
                     box(b"colr", b"nclx", bytes([0, 1, 0, 13, 0, 6, 0x80])))  # sRGB, BT.601, full range

    def meta(position: int) -> bytes:
        return box(b"meta", full, box(b"hdlr", full, bytes(4), b"pict", bytes(13)), box(b"pitm", full, b"\0\1"),
                   box(b"iloc", full, b"\x44\0\0\1\0\1\0\0\0\1", position.to_bytes(4, "big"),
                       len(part).to_bytes(4, "big")),
                   box(b"iinf", full, b"\0\1", box(b"infe", b"\2\0\0\0\0\1\0\0av01\0")),
                   box(b"iprp", properties, box(b"ipma", full, b"\0\0\0\1\0\1\4\1\2\x83\4")))

    kind = box(b"ftyp", b"avif", bytes(4), b"avifmif1miaf")
    return kind + meta(len(kind) + len(meta(0)) + 8) + box(b"mdat", part)


def unpack_picture(content: bytes):
    """The picture as far as it is there, and how many strips are sharp."""
    from PIL import Image

    header = picture_parts(content)
    if header is None:
        raise ValueError("no picture with a preview and strips, or its header is not complete")
    width, height, strip, parts = header

    def part(number: int, w: int, h: int):
        at, length = parts[number]
        if not length or at + length > len(content):
            return None
        try:
            image = Image.open(io.BytesIO(as_avif(content[at:at + length], w, h)))
            return image.convert("RGB") if image.size == (w, h) else None
        except (OSError, ValueError, IndexError, StopIteration):
            return None

    out = Image.new("RGBA", (width, height))
    preview = part(0, -(-width // PREVIEW_SCALE), -(-height // PREVIEW_SCALE))
    if preview:
        out.paste(preview.resize((width, height), Image.Resampling.BILINEAR))
    sharp = 0
    for i in range(1, len(parts)):
        top = (i - 1) * strip
        image = part(i, width, min(strip, height - top))
        if image:
            out.paste(image, (0, top))
            sharp += 1
    return out, sharp, len(parts) - 1


def pack_picture(image, quality: int, strip: int = 64) -> bytes:
    """A picture as a preview and strips. quality is that of the AVIF encoder."""
    image = image.convert("RGB")
    width, height = image.size
    if max(width, height) > MAX_SIDE or width * height > MAX_PIXELS:
        raise ValueError("picture too large")

    def part(piece) -> bytes:
        file = io.BytesIO()
        piece.save(file, "AVIF", quality=quality, subsampling="4:2:0", range="full")
        data = file.getvalue()
        at = data.index(b"mdat") + 4  # the last box, with nothing but the picture in it
        return b"".join(unit for kind, unit, _ in av1_units(data[at:]) if kind != 2)

    pieces = [image.resize((-(-width // PREVIEW_SCALE), -(-height // PREVIEW_SCALE)))]
    pieces += [image.crop((0, y, width, min(y + strip, height))) for y in range(0, height, strip)]
    parts = [part(p) for p in pieces]
    return PICTURE_MAGIC + b"".join(v.to_bytes(2, "big") for v in (width, height, strip)) \
        + b"".join(len(p).to_bytes(3, "big") for p in parts) + b"".join(parts)


# --- files and the command line ---------------------------------------------


def write_wav(path: str, chunks, rate: int, lead: int = 0, tail: int = 0) -> int:
    """Write the pieces as 16-bit mono WAV. Returns the number of samples."""
    count = lead + tail
    with wave.open(path, "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(rate)
        f.writeframes(bytes(2 * lead))
        for audio in chunks:
            f.writeframes(np.round(np.clip(audio, -1, 1) * 32767).astype("<i2").tobytes())
            count += len(audio)
        f.writeframes(bytes(2 * tail))
    return count


def read_wav(path: str) -> tuple[np.ndarray, int]:
    with wave.open(path, "rb") as f:
        rate, width, channels = f.getframerate(), f.getsampwidth(), f.getnchannels()
        raw = f.readframes(f.getnframes())
    if width not in (1, 2, 4):
        raise ValueError(f"{8 * width}-bit samples are not supported")
    if rate < 8000:
        raise ValueError(f"the sample rate is {rate} Hz, at least 8000 Hz are needed")
    data = np.frombuffer(raw[:len(raw) // (width * channels) * width * channels], {1: np.uint8, 2: "<i2", 4: "<i4"}[width])
    data = data.reshape(-1, channels)[:, 0]
    if width == 1:
        return (data.astype(np.float32) - 128) / 128, rate
    return data.astype(np.float32) / float(1 << 8 * width - 1), rate


def run_encode(args: argparse.Namespace) -> int:
    call = normalize_callsign(args.callsign)
    if os.path.getsize(args.file) > MAX_FILE:
        raise ValueError(f"the file is larger than {MAX_FILE} bytes")
    with open(args.file, "rb") as f:
        transfer = make_transfer(os.path.basename(args.file), f.read())
    parts = parse_parts(args.parts, len(transfer)) if args.parts else [(0, len(transfer))]
    spares = 0 if args.parts else spare_count(len(transfer), args.stage, args.reserve)
    return write_transmission(args, transfer, call, args.stage, parts, spares)


def write_transmission(args: argparse.Namespace, transfer: bytes, call: str, stage: int,
                       parts: list[tuple[int, int]], spares: int = 0) -> int:
    if not 8000 <= args.rate <= 192000:
        raise ValueError("the sample rate must be 8000 to 192000 Hz")
    plan = plan_parts(parts, stage)
    seconds = (sum(m.symbols for m, _, _ in plan) + spares * plan[0][0].symbols) / SYMBOL_RATE
    if seconds * args.rate * 2 > 4.2e9:
        raise ValueError(f"the transmission lasts {seconds / 3600:.1f} h, too long for a WAV file at this rate")
    symbols = transmission_symbols(transfer, call, plan, spares)
    count = write_wav(args.wav, (DRIVE * a for a in audio_chunks(symbols, args.rate)), args.rate,
                      round(LEAD_S * args.rate), round(TAIL_S * args.rate))
    print(f"{call}, id {zlib.crc32(transfer):08X}, {len(transfer)} bytes, stage {stage} "
          f"({STAGES[stage][0]}), {len(plan)} blocks + {spares} spare, {count / args.rate:.1f} s -> {args.wav}")
    return 0


def run_request(args: argparse.Namespace) -> int:
    call = normalize_callsign(args.callsign)
    audio, rate = read_wav(args.recording)
    assembler = Assembler()
    stages: dict[int, int] = {}  # the fastest of every transfer; its end comes slower
    for b in decode_blocks(audio, rate):
        assembler.add(b)
        stages[b["id"]] = max(stages.get(b["id"], 0), b["mode"].number // 2)
    # The name stands in front. Nobody can repeat a request.
    asked = bytes([len(REQUEST_NAME)]) + REQUEST_NAME.encode("ascii")
    open_ones = [m for m in assembler.missing() if assembler.open[m[:2]][0][:len(asked)] != asked]
    if not open_ones:
        print("nothing is missing")
        return 1
    transfer_id, total, parts = open_ones[-1]
    content = make_request(transfer_id, total, parts)
    print("\n".join(request_lines(content, call)))
    transfer = make_transfer(REQUEST_NAME, content)
    return write_transmission(args, transfer, call, min(stages[transfer_id], 1), [(0, len(transfer))])


def run_decode(args: argparse.Namespace) -> int:
    audio, rate = read_wav(args.wav)
    assembler = Assembler()
    blocks = complete = 0
    for b in decode_blocks(audio, rate):
        blocks += 1
        what = f"spare block {b['position']}" if b["spare"] else \
            f"bytes {b['position']}..{b['position'] + b['length'] - 1}"
        print(f"{b['start_s']:9.3f} s  {b['mode'].label:<16}  {b['callsign']:<12}  id {b['id']:08X}  "
              f"{what} of {b['total']} ({b['length']})  "
              f"{b['offset_hz']:+6.1f} Hz", flush=True)
        done = assembler.add(b)
        if done is None:
            continue
        complete += 1
        name, content = done
        print(f"complete: {safe_name(name)}, {len(content)} bytes, id {b['id']:08X}, from {b['callsign']}")
        if name == REQUEST_NAME:
            print("\n".join(request_lines(content, b["callsign"])))
        if args.out:
            print(f"stored as {store(args.out, name, content)}")
    for transfer_id, total, parts in assembler.missing():
        ranges = ", ".join(f"{p}..{p + n - 1}" for p, n in parts[:8]) + (", ..." if len(parts) > 8 else "")
        print(f"incomplete: id {transfer_id:08X}, {total} bytes, missing {ranges}")
    if not blocks:
        print("no block with a valid CRC")
    return 0 if complete else 1


# --- selftest ---------------------------------------------------------------

# S/N in 3 kHz at which StyXmtr reads every block, one value per stage (17.8).
TABLE_SNR = [-2.8, 0.3, 3.4, 6.0, 8.3, 10.0]


def run_pack(args: argparse.Namespace) -> int:
    from PIL import Image

    with Image.open(args.picture) as image:
        content = pack_picture(image, args.quality)
    with open(args.sxp, "wb") as f:
        f.write(content)
    print(f"{args.sxp}: {len(content)} bytes")
    return 0


def run_unpack(args: argparse.Namespace) -> int:
    with open(args.sxp, "rb") as f:
        image, sharp, strips = unpack_picture(f.read(1 + MAX_FILE))
    image.save(args.picture)
    print(f"{args.picture}: {image.width} x {image.height}, {sharp} of {strips} strips sharp")
    return 0


def shift_up(audio: np.ndarray, hz: float, rate: float, drift: float = 0.0) -> np.ndarray:
    """Move a real signal up by hz, plus drift Hz/s (analytic signal, then mix)."""
    spectrum = np.fft.fft(audio)
    spectrum[np.fft.fftfreq(len(audio)) < 0] = 0.0
    t = np.arange(len(audio)) / rate
    return np.real(2.0 * np.fft.ifft(spectrum) * np.exp(2j * math.pi * (hz + drift * t / 2) * t))


def on_air(signal: np.ndarray, rate: int, snr_db: float, hz: float, drift: float, rng) -> np.ndarray:
    """Silence around the signal, offset, drift, and white noise for that S/N in 3 kHz."""
    power = float(np.mean(signal ** 2))
    sigma = math.sqrt(power / 10 ** (snr_db / 10) / 3000 * rate / 2)
    padded = np.concatenate([np.zeros(round(LEAD_S * rate)), shift_up(signal, hz, rate, drift),
                             np.zeros(round(TAIL_S * rate))])
    return (padded + rng.normal(0.0, sigma, len(padded))) * 0.1


def selftest() -> int:
    ok = True

    def check(name: str, got, want) -> None:
        nonlocal ok
        good = got == want
        ok &= good
        print(f"{'ok  ' if good else 'FAIL'} {name}: {got}" + ("" if good else f" (want {want})"))

    def text(values) -> str:
        return "".join(str(int(v)) for v in values)

    check("preamble", text(qpsk_values(SEED_PREAMBLE, 24)), "020113112230022133000120")
    check("pilots", text(qpsk_values(SEED_PILOTS, 20)), "00211031033222013203")
    check("mode symbols 1", "".join("+" if s > 0 else "-" for s in mode_signs(1)),
          "+-+-----+-++++++--+--+-++-++++-++++---++++-++---++++++-+++--+---")
    check("places 3240", places(3240)[:6].tolist(), [0, 1631, 764, 2167, 1393, 2664])
    check("places 16200", places(16200)[:6].tolist(), [10953, 41, 4838, 1821, 857, 9892])
    check("crc 123456789", f"{zlib.crc32(b'123456789'):08X}", "CBF43926")
    for (n, k), want in {(16200, 8100): "70BB044E", (16200, 10800): "6963CAEF", (16200, 12150): "0CBD54E1",
                         (3240, 1620): "0B7E1F5C", (3240, 2160): "9F57FE78", (3240, 2430): "017AB1F8"}.items():
        data = np.zeros(k, np.uint8)
        data[[0, -1]] = 1
        check(f"codeword {n} {k}", f"{zlib.crc32(np.packbits(ldpc_encode(data, n)).tobytes()):08X}", want)

    transfer = make_transfer("hallo.txt", b"Hallo")
    check("transfer", transfer.hex().upper(), "0968616C6C6F2E74787448616C6C6F")
    check("id", f"{zlib.crc32(transfer):08X}", "09B602CF")
    check("plan", [(m.number, p, n) for m, p, n in plan_blocks(len(transfer), 0)], [(1, 0, 15)])
    payload = make_payload(MODES[1], transfer, 0, len(transfer), "DL1EGL")
    check("payload", payload.hex().upper(), "1009B602CF00000F000000000F10C7051CC000000000"
          "0968616C6C6F2E74787448616C6C6F" + 161 * "00" + "ACAE8E90")
    check("sent bits", text(sent_bits(MODES[1], payload)[:48]), "000001111100110101110101000010001011011011000100")
    symbols = block_symbols(MODES[1], payload)
    check("symbols", len(symbols), 3760)
    audio = modulate(symbols, 16000)
    check("samples at 16 kHz", len(audio), 28830)
    check("sum of squares", f"{float(np.sum(audio ** 2)):.3f}", "3939.143")
    want = [-0.527524, -0.435602, -0.187894, 0.141498, 0.439789, 0.586853]
    check("samples 4000..4005", [round(float(a), 6) for a in audio[4000:4006]], want)
    request = make_request(0x9A0B1C2D, 21000, [(1404, 4211 - 1404 + 1), (20500, 500)])
    check("request", request.hex().upper(), "019A0B1C2D00520800057C000AF80050140001F4")
    check("request read", parse_request(request), (0x9A0B1C2D, 21000, [(1404, 2808), (20500, 500)]))
    check("spare factors", [spare_factor(0, i) for i in range(3)], [253, 126, 255])
    check("spare bytes", [spare_bytes(transfer, 6, r).hex().upper() for r in (0, 1)], ["24D0B8D42EE6", "23561660B5A7"])
    check("spare payload", make_payload(MODES[1], transfer, 1, 6, "DL1EGL", True).hex().upper(),
          "1109B602CF00000F000001000610C7051CC00000000023561660B5A7" + 170 * "00" + "EE6FC954")
    check("spare count", [spare_count(n, 1, p) for n, p in ((4 * 986, 10), (5 * 986, 10), (12000, 20), (250 * 986, 10),
                                                            (256 * 986, 20))], [0, 1, 3, 6, 0])
    longer = bytes(range(256)) * 4
    spares = {r: spare_bytes(longer, 100, r) for r in (1, 2, 4)}
    check("spare solved", fill_lost(longer[:300] + bytes(200) + longer[500:1000] + bytes(24), 100, [3, 4, 10], spares)
          == longer, True)
    check("parts", parse_parts("1404..4211,20500..20999", 21000), [(1404, 2808), (20500, 500)])
    check("plan of parts", [(m.number, p, n) for m, p, n in plan_parts([(1404, 2808), (20500, 500)], 1)],
          [(2, 1404, 986), (2, 2390, 986), (2, 3376, 836), (2, 20500, 500)])
    check("table 17.3", [(m.k, m.payload, m.piece, m.symbols) for m in MODES],
          [(8100, 1012, 986, 18160), (1620, 202, 176, 3760), (8100, 1012, 986, 9160), (1620, 202, 176, 1960),
           (12150, 1518, 1492, 9160), (2430, 303, 277, 1960), (10800, 1350, 1324, 6160), (2160, 270, 244, 1360),
           (10800, 1350, 1324, 4660), (2160, 270, 244, 1060), (12150, 1518, 1492, 4660), (2430, 303, 277, 1060)])
    check("safe names", [safe_name(s) for s in ("../../a.txt", "C:\\x\\b.txt", "nul.txt", "a:b?.txt", "..", "")],
          ["a.txt", "b.txt", "_nul.txt", "a_b_.txt", "unnamed", "unnamed"])

    picture = bytes.fromhex(TEST_PICTURE)
    check("picture parts", picture_parts(picture), (32, 32, 16, [(19, 45), (64, 38), (102, 38)]))
    try:
        image, sharp, strips = unpack_picture(picture)
        near = all(abs(g - w) <= 1 for at, want in (((8, 8), (200, 40, 40)), ((31, 31), (30, 60, 190)))
                   for g, w in zip(image.getpixel(at), want))
        check("picture", (sharp, strips, near), (2, 2, True))
    except ImportError:
        print("skip picture: needs Pillow")

    # Every stage through noise: one long block and the end in short ones, clock
    # 62.5 ppm fast (made for 16001 Hz, played at 16000 Hz), offset and drift.
    rng = np.random.default_rng(1)
    for stage, table_snr in enumerate(TABLE_SNR):
        content = rng.bytes(MODES[2 * stage].piece + 100)
        transfer = make_transfer("noise.bin", content)
        plan = plan_blocks(len(transfer), stage)
        snr, hz, drift = table_snr + 3.0, [37.5, -292.0, 190.0][stage % 3], [0.5, -1.0][stage % 2]
        signal = modulate(transmission_symbols(transfer, "DK0XYZ/P", plan), 16001)
        assembler = Assembler()
        files, blocks = [], []
        for b in decode_blocks(on_air(signal, 16000, snr, hz, drift, rng), 16000):
            blocks.append(b)
            files.append(assembler.add(b))
        good = [f for f in files if f] == [("noise.bin", content)] and all(b["callsign"] == "DK0XYZ/P" for b in blocks)
        check(f"stage {stage} ({STAGES[stage][0]}) at {snr:.1f} dB", (len(blocks), good), (len(plan), True))
        if blocks:
            check("    start and offset", (bool(abs(blocks[0]["start_s"] - LEAD_S - HALF_SPAN / SYMBOL_RATE) < 0.001),
                                           bool(abs(blocks[0]["offset_hz"] - hz) < 1.0)), (True, True))
    # The name and another block get lost, two spare blocks bring them back.
    content = rng.bytes(9 * MODES[10].piece)
    transfer = make_transfer("spare.bin", content)
    plan = plan_blocks(len(transfer), 5)
    spares = spare_count(len(transfer), 5, 20)
    block = MODES[10].symbols * 16000 // SYMBOL_RATE
    signal = modulate(transmission_symbols(transfer, "DL1EGL", plan, spares), 16000)
    for lost in (0, 4):
        signal[lost * block + block // 10:(lost + 1) * block] = 0
    assembler = Assembler()
    files = [assembler.add(b) for b in decode_blocks(on_air(signal, 16000, 20.0, 0.0, 0.0, rng), 16000)]
    check("two blocks lost, two spare", (spares, len(files), [f for f in files if f] == [("spare.bin", content)]),
          (2, len(plan), True))
    print("all good" if ok else "NOT all good")
    return 0 if ok else 1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="cmd", required=True)
    enc = sub.add_parser("encode", help="write a transmission as WAV")
    enc.add_argument("file")
    enc.add_argument("callsign")
    enc.add_argument("stage", type=int, choices=range(6), help="0 = BPSK 1/2 ... 5 = 16APSK 3/4")
    enc.add_argument("wav")
    enc.add_argument("--rate", type=int, default=48000)
    enc.add_argument("--parts", help="only these bytes of the transfer, such as 1404..4211,20500..20999")
    enc.add_argument("--reserve", type=int, choices=range(101), default=0, metavar="0..100",
                     help="spare blocks at the end, in percent of the long blocks")
    dec = sub.add_parser("decode", help="read transmissions from a WAV")
    dec.add_argument("wav")
    dec.add_argument("--out", help="folder for the complete files")
    req = sub.add_parser("request", help="ask for what is missing in a recording")
    req.add_argument("recording")
    req.add_argument("callsign")
    req.add_argument("wav")
    req.add_argument("--rate", type=int, default=48000)
    pack = sub.add_parser("pack", help="turn a picture into a preview and strips")
    pack.add_argument("picture")
    pack.add_argument("sxp")
    pack.add_argument("--quality", type=int, choices=range(101), default=50, metavar="0..100")
    unpack = sub.add_parser("unpack", help="turn a preview and strips into a picture")
    unpack.add_argument("sxp")
    unpack.add_argument("picture")
    sub.add_parser("selftest", help="check against the test values of the manual")
    args = parser.parse_args()
    if args.cmd == "selftest":
        return selftest()
    try:
        return {"encode": run_encode, "decode": run_decode, "request": run_request, "pack": run_pack,
                "unpack": run_unpack}[args.cmd](args)
    except (ValueError, OSError, EOFError, wave.Error) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
