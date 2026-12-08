"""Reference values for the rigctld output from LogRunner.

The session of ``logrunner.cat.rigctld_server`` on a fixed fake:
a sequence of lines as WSJT-X (Hamlib netrigctl) and rigctl send them,
plus wrong and unknown ones. Per line the response and the state of the
fake afterwards. ``tests/tst_app/`` replays the same sequence in C++.

    "../LogRunner/.venv/Scripts/python.exe" tools/make_rigctld_vectors.py
"""

from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "tests" / "data" / "rigctld_vectors.json"

LINES = [
    "\\chk_vfo", "\\dump_state", "f", "\\get_freq", "F 10489750000", "f",
    "F 14074000.000000", "f", "F", "F abc", "F -5", "F 1",
    "m", "M PKTUSB 3000", "m", "M USB -1", "m", "M CWR 500", "m", "M SSTV 0", "M",
    "M pktlsb 0", "m", "M PKTFM 0",
    "t", "T 1", "t", "T 0", "t", "T 3", "T 0", "T x", "T",
    "v", "V VFOA", "V VFOB", "V currVFO", "V",
    "s", "S 0 VFOA", "S 1 VFOB", "S x",
    "\\get_powerstat", "\\get_lock_mode", "\\get_vfo_info VFOA",
    "\\set_freq 7074000", "\\get_freq", "\\set_mode USB 2400", "\\get_mode",
    "\\set_ptt 1", "\\get_ptt", "\\set_ptt 0",
    "", "   ", "x", "\\nonsense", "Q",
]


class FakeRig:
    """Like the fake in C++: rejects 1 Hz and FM-D, always keys."""

    def __init__(self) -> None:
        self.connected = True
        self.freq_hz = 10_489_800_000
        self.mode = "USB"
        self.tx = False

    def reading(self):
        from logrunner.cat.rigctld_server import Reading

        return Reading(self.connected, self.freq_hz, self.mode, self.tx)

    def set_frequency(self, hz: int) -> str:
        if hz == 1:
            return "abgelehnt"
        self.freq_hz = hz
        return ""

    def set_mode(self, mode: str) -> str:
        if mode == "PKTFM":
            return "FM-D gibt es hier nicht"
        self.mode = mode
        return ""

    def set_ptt(self, on: bool) -> str:
        self.tx = on
        return ""


def main() -> int:
    sys.path.insert(0, str(ROOT.parent / "LogRunner" / "src"))
    from logrunner.cat import rigctld_server as server

    rig = FakeRig()
    session = server.Session(rig)
    steps = []
    for line in LINES:
        answer = session.answer(line + "\n")
        steps.append({
            "line": line, "answer": answer, "keyed": session.keyed,
            "freq_hz": rig.freq_hz, "mode": rig.mode, "tx": rig.tx,
        })
    offline = FakeRig()
    offline.connected = False
    quiet = server.Session(offline)
    disconnected = [{"line": line, "answer": quiet.answer(line + "\n")}
                    for line in ("f", "m", "t", "\\get_powerstat", "\\get_vfo_info VFOA")]
    data = {
        "steps": steps, "disconnected": disconnected,
        "rig_to_hamlib": server.RIG_TO_HAMLIB, "hamlib_to_rig": server.HAMLIB_TO_RIG,
        "dump_state": server.DUMP_STATE,
    }
    OUT.write_text(json.dumps(data, indent=1, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
    print(f"{OUT} geschrieben, {len(steps)} Zeilen")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
