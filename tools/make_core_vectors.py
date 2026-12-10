"""Reference values from plutotrx (the Python predecessor in the AdalmPluto project) for
the device layer in C++.

What the C++ version computes must be the same as in Python: the
factory configuration, the beacons, the LO plans, the
FIR coefficients, the TX locks and the configuration checks.
This tool asks plutotrx and writes everything to
``tests/data/core_vectors.json``; ``tests/tst_core.cpp`` checks the C++ version
against it. The factory configuration is additionally written to
``src/core/config_defaults.json`` - the C++ configuration builds on it.

    "../LogRunner/.venv/Scripts/python.exe" tools/make_core_vectors.py
"""

from __future__ import annotations

import json
import math
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parent.parent
VECTORS = ROOT / "tests" / "data" / "core_vectors.json"
DEFAULTS = ROOT / "src" / "core" / "config_defaults.json"

RX_RATES = (600_000.0, 768_000.0, 960_000.0, 1_344_000.0, 1_500_000.0, 2_083_333.0, 3_072_000.0)
TX_RATES = (768_000.0, 960_000.0, 1_344_000.0, 2_083_333.0)
FIR_RATES = (520_834.0, 600_000.0, 768_000.0, 960_000.0, 1_344_000.0, 1_500_000.0, 2_000_000.0)


def _plan(plan: Any) -> dict[str, Any]:
    return {
        "lo_hz": plan.lo_hz,
        "span_low_hz": plan.span_low_hz,
        "span_high_hz": plan.span_high_hz,
        "side": plan.side,
    }


def _try(call: Any) -> Any:
    try:
        return call()
    except ValueError as exc:
        return {"error": str(exc)}


def main() -> int:
    from plutotrx import config as config_module
    from plutotrx import qo100
    from plutotrx.config import Config
    from plutotrx.device import firfilter, mio, mqtt, safety

    defaults = Config().to_dict()
    # StyXmtr's own value (10.12.2026): the transmit watchdog allows 15 minutes
    # instead of plutotrx's 180 s. src/core/config.cpp reads a saved 180 or 600 as 900.
    defaults["watchdog_s"] = 900.0
    beacons = [
        {
            "key": b.key,
            "name": b.name,
            "downlink_hz": b.downlink_hz,
            "bandwidth_hz": b.bandwidth_hz,
            "allocated_low_hz": b.allocated_low_hz,
            "allocated_high_hz": b.allocated_high_hz,
        }
        for b in qo100.BEACONS
    ]
    rx_plans = []
    for rate in RX_RATES:
        for side in ("auto", "below", "above", "inside"):
            rx_plans.append({
                "rate_hz": rate, "side": side,
                "plan": _try(lambda r=rate, s=side: _plan(qo100.plan_rx_lo(r, side=s))),
            })
    tx_plans = []
    for rate in TX_RATES:
        for uplink in (None, 2_400_050_000.0, 2_400_250_000.0, 2_400_450_000.0):
            for side in ("auto", "below", "above"):
                tx_plans.append({
                    "rate_hz": rate, "side": side, "uplink_hz": uplink,
                    "plan": _try(lambda r=rate, s=side, u=uplink: _plan(
                        qo100.plan_tx_lo(r, 25_000.0, side=s, uplink_hz=u))),
                })
    firs = []
    for rate in FIR_RATES:
        for tx_gain in (-6, 0):
            fir = firfilter.design_fir(rate, tx_gain_db=tx_gain)
            firs.append({"rate_hz": rate, "tx_gain_db": tx_gain, "factor": fir.factor,
                         "coefficients": list(fir.coefficients), "text": fir.text()})
    vetoes = [
        {"downlink_hz": hz, "veto": qo100.uplink_veto(hz)}
        for hz in (10_489_400_000.0, 10_489_505_000.0, 10_489_500_000.0, 10_489_550_000.0,
                   10_489_750_000.0, 10_489_752_000.0, 10_489_800_000.0, 10_489_990_000.0,
                   10_489_995_000.0, 10_489_999_000.0)
    ]
    variants = [
        {},
        {"uri": ""},
        {"uri": "tcp:1.2.3.4"},
        {"uri": "ip:192.168.2.1"},
        {"ptt_off_dbm": -20.0},
        {"tx_power_dbm_limit": -50.0},
        {"tx_buffer_ms": 5000.0},
        {"tx_idle_hardwaregain_db": -30.0},
        {"watchdog_s": 0.0},
        {"rx_sample_rate_hz": 0.0},
        {"ptt_output": "kabel"},
        {"ptt_gpo_pin": 7},
        {"ptt_output": "mio", "uri": "usb:"},
        {"ptt_output": "mio", "uri": "ip:192.168.2.1"},
        {"tx_power_dbm": 5.0},
        {"tx_idle_hardwaregain_db": -89.75},
        {"callsign": "dl1egl"},
        {"callsign": "DL1EGL/P"},
        {"reference_beacon": "upper"},
        {"reference_beacon": "gibtsnicht"},
        {"beacon_pll_bandwidth_hz": 1.0},
    ]
    problems = []
    for overrides in variants:
        cfg = Config.from_dict({**defaults, **overrides})
        problems.append({
            "overrides": overrides,
            "problems": cfg._problems_ptt() + cfg._problems_ptt_output(),
            "connection": cfg._problems_connection(),
            "warnings_tx_power": cfg._warnings_tx_power(),
            "idle_hardwaregain": safety.idle_hardwaregain(cfg),
            "clamped_tx_power_dbm": cfg.clamped_tx_power_dbm(),
            "mqtt_host": cfg.mqtt_host(),
        })
    constants = {
        name: getattr(config_module, name)
        for name in ("PTT_OFF_DBM", "TX_IDLE_HARDWAREGAIN_DB", "TX_BUFFER_MS_MIN",
                     "TX_BUFFER_MS_MAX", "TX_FEED_RESERVE_MS_MIN", "TX_FEED_RESERVE_MS_MAX",
                     "TX_BLOCK_SAMPLES_CHOICES", "PTT_OUTPUTS", "KNOWN_URI_SCHEMES",
                     "BEACON_PLL_MIN_HZ", "BEACON_PLL_MAX_HZ", "RELAY_FLOOR_HARDWAREGAIN_DB")
        if hasattr(config_module, name)
    }
    from plutotrx import bands

    band_freqs = (
        69_999_999.0, 70_000_000.0, 100_000_000.0, 143_999_000.0, 144_000_000.0, 144_001_000.0,
        144_300_000.0, 145_999_000.0, 146_000_000.0, 146_000_500.0, 325_100_000.0, 432_200_000.0,
        439_997_500.0, 440_000_000.0, 1_240_002_000.0, 1_296_200_000.0, 2_320_200_000.0,
        2_449_999_000.0, 6_000_000_000.0, 6_000_000_001.0, 9_999_999_999.0, 10_000_000_000.0,
        10_489_750_000.0, 10_500_000_000.0,
    )
    modes = ("USB", "LSB", "CW", "AM", "FM", "RADE", "XYZ")
    band_cases = []
    for hz in band_freqs:
        direct = bands.direct_band(hz)
        receive = bands.receive_band(hz)
        band_cases.append({
            "hz": hz,
            "direct": direct.key if direct else None,
            "receive": receive.key if receive else None,
            "qo100": bands.is_qo100(hz),
            "veto": {m: bands.tx_veto(hz, m) for m in modes},
        })
    lo_cases = []
    for band in bands.DIRECT_BANDS + (bands.GENERAL_COVERAGE,):
        for hz in (band.low_hz, band.low_hz + 100_000, band.start_hz, band.high_hz - 1_000, band.high_hz):
            for rate in (768_000.0, 1_344_000.0, 2_083_333.0):
                lo_cases.append({
                    "band": band.key, "hz": float(hz), "rate_hz": rate,
                    "plan": bands.plan_lo(hz, band, rate),
                    "choices": list(bands.lo_choices(hz, band, rate)),
                })
    fits = []
    for hz, lo, rate in ((144_300_000.0, 144_031_000.0, 1_344_000.0), (144_300_000.0, 144_290_000.0, 1_344_000.0),
                         (144_300_000.0, 143_793_000.0, 1_344_000.0), (144_300_000.0, 143_808_600.0, 1_344_000.0),
                         (144_300_000.0, 144_280_000.0, 1_344_000.0), (432_200_000.0, 432_046_400.0, 768_000.0)):
        fits.append({"hz": hz, "lo": lo, "rate_hz": rate, "guard_hz": 20_000.0,
                     "fits": bands.lo_fits(hz, lo, rate, 20_000.0)})
    out_bands = {
        "cases": band_cases,
        "lo": lo_cases,
        "fits": fits,
        "labels": [b.label for b in bands.DIRECT_BANDS + (bands.GENERAL_COVERAGE,)],
        "known": bands.known_bands_text(),
        "receive_range": bands.receive_range_text(),
        "occupied": {m: list(bands.occupied_hz(m)) for m in modes},
    }
    out = {
        "bands": out_bands,
        "constants": {k: list(v) if isinstance(v, tuple) else v for k, v in constants.items()},
        "beacons": beacons,
        "rx_lo_plans": rx_plans,
        "tx_lo_plans": tx_plans,
        "fir": firs,
        "uplink_veto": vetoes,
        "config": problems,
        "callsigns": [
            {"text": c, "normalised": mqtt.normalise_callsign(c), "problems": mqtt.check_callsign(c)}
            for c in ("DL1EGL", " dl1egl ", "", "DL1EGL/P", "DL#1", "DA0ABCDEFGHIJKLMNOP", "DL-1EGL",
                      "DLÄ1", "F5OEO+")
        ],
        "remote_script": mio.remote_script(7, 1, 2),
        # The resolved home directory back as "~": it does not belong in the
        # reference values, tst_ptt only checks the end of the path.
        "ssh_args": [a.replace(str(Path.home()), "~")
                     for a in mio.ssh_command("192.168.2.1", "root", "~/.ssh/pluto_ecdsa", "/tmp/kh", "SKRIPT")[1:]],
        "kaiser_beta": [{"db": a, "beta": firfilter.kaiser_beta(a)} for a in (20.0, 40.0, 60.0, 80.0)],
    }
    for path, data in ((VECTORS, out), (DEFAULTS, defaults)):
        path.parent.mkdir(parents=True, exist_ok=True)
        text = json.dumps(data, indent=1, ensure_ascii=False, allow_nan=True)
        assert "Infinity" not in text or math.inf  # only to be safe, readable
        path.write_text(text + "\n", encoding="utf-8", newline="\n")
        print(f"{path} geschrieben ({path.stat().st_size / 1024:.0f} kB)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
