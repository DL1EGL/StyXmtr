"""The responses of the Python fake as defaults for the C++ fake.

At first the C++ service had no signal processing yet, but
already had to behave for LogRunner like the Python service with
``uri = "fake:"``. This tool starts the fake of plutotrx (the Python predecessor in
the AdalmPluto project), calls every reading method and every attribute and writes
the responses **in wire form** (``pluto_wire.encode``, data chunks as hex) to
``src/rig/fake_defaults.json``. The C++ service unpacks them with its own
decoder - the same values, the same types, the same fields.

Needs plutotrx and LogRunner in the same Python (LogRunner's venv):

    "../LogRunner/.venv/Scripts/python.exe" tools/make_fake_defaults.py
"""

from __future__ import annotations

import json
import os
import sys
import tempfile
import time
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "src" / "rig" / "fake_defaults.json"

#: Like ``tools/contract_api.py`` in AdalmPluto: only reading methods without arguments.
READERS = (
    "auto_rit_status", "auto_vfo_status", "band_info", "beacon_pin_offset", "beacon_status",
    "beacon_text", "device_health", "multimedia_beacon", "rade_status", "read_beacon_view",
    "read_detail_view", "read_state", "read_sweep", "rx_settings", "s_meter", "scope_settings", "snr_db",
    "stream_status", "tuning_range_hz", "tx_bandwidth_now", "tx_frequency_hz", "tx_meter",
    "tx_passband_now", "tx_power_dbm_now", "tx_settings", "vfo_settings",
)

#: Attributes that go over the wire protocol (``cfg`` does not: no record).
ATTRS = (
    "HEALTH_TTL_S", "allow_tx", "band_key", "beacon_downlink_hz", "beacon_locked",
    "beacon_offset_hz", "describe", "direct", "level_dbfs", "tx_audio_pending",
)

SETTLE_S = 1.5
POLL_S = 8.0


def _encoded(wire: Any, value: Any) -> dict[str, Any]:
    blobs: list[bytes] = []
    return {"value": wire.encode(value, blobs), "blobs": [b.hex() for b in blobs]}


def main() -> int:
    from logrunner import pluto_wire as wire
    from plutotrx.config import Config
    from plutotrx.device.fake import FakeBackend
    from plutotrx.rig import PlutoRig

    with tempfile.TemporaryDirectory() as tmp:
        os.environ["PLUTOTRX_CONFIG"] = str(Path(tmp) / "config.json")
        rig = PlutoRig(Config(uri="fake:", capture_dir=tmp), backend=FakeBackend(realtime=False))
        try:
            rig.open()
            time.sleep(SETTLE_S)
            values: dict[str, Any] = {}
            deadline = time.monotonic() + POLL_S
            while True:
                for name in READERS:
                    if values.get(name) is None:
                        values[name] = getattr(rig, name)()
                if all(v is not None for k, v in values.items() if k != "beacon_pin_offset"):
                    break
                if time.monotonic() > deadline:
                    break
                time.sleep(0.2)
            methods = {name: _encoded(wire, values[name]) for name in READERS}
            attrs = {name: _encoded(wire, getattr(rig, name)) for name in ATTRS}
        finally:
            rig.close()
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(
        json.dumps({"methods": methods, "attrs": attrs}, indent=1, ensure_ascii=False) + "\n",
        encoding="utf-8", newline="\n",
    )
    size = OUT.stat().st_size
    print(f"{OUT} geschrieben ({size / 1024:.0f} kB)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
