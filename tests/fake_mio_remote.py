"""Emulates the shell program on the Pluto Plus (src/device/mio.cpp, remoteScript).

For tests/tst_ptt.cpp: instead of ``ssh ... <script>`` the test starts
``python fake_mio_remote.py <mode> <script>``. The script is only
inspected (idle level, timeout), not executed - there is no /sys/class/gpio
here.

Modes:
  ok       behaves like the program on the Pluto
  refuse   never reports "ready" (login fails)
  stuck    always answers "v" with the idle level (pin stuck)

Every incoming line is written to stderr with a timestamp -
the tests do not evaluate it, it only helps when inspecting.
"""

import re
import select  # noqa: F401 - only usable on Linux; here readline with a timeout is enough
import sys
import threading
import time

mode = sys.argv[1]
script = sys.argv[2]
idle = int(re.search(r"if \[ (\d) = 1 \]", script).group(1))
timeout = int(re.search(r"read -t (\d+)", script).group(1))
level = idle

if mode == "refuse":
    print("error zynq_gpio fehlt", flush=True)
    sys.exit(1)

print(f"ready 906 {level}", flush=True)

lines: list[str] = []
got = threading.Event()


def reader() -> None:
    for raw in sys.stdin:
        lines.append(raw)
        got.set()
    lines.append("")
    got.set()


threading.Thread(target=reader, daemon=True).start()
while True:
    if not got.wait(timeout):
        break  # timeout without a line: idle level and stop - like read -t
    got.clear()
    stop = False
    while lines:
        raw = lines.pop(0)
        if raw == "":
            stop = True
            break
        c = raw.rstrip("\n").rstrip("\r")
        if c in ("0", "1"):
            level = idle if mode == "stuck" else int(c)
            print(f"v {level}", flush=True)
        elif c == "q":
            stop = True
            break
    if stop:
        break
level = idle
print(f"bye {level}", flush=True)
