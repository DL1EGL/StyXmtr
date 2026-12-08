"""Checks every colour literal in the StyXmtr code against design/tokens.json.

    python -I check_colors.py [<repo-root>]

How it works: farbinventar.py collects every colour under src/, tests/ and third_party/
(CSV in a temp folder). Every normalised colour (#rrggbb, with opacity
#aarrggbb) must appear as a value in design/tokens.json. Entries without hex
(setAlphaF) count as hints. Output: matches, exceptions with their reason,
and everything that is missing. Exit code 1 if anything is missing.
"""
from __future__ import annotations

import csv
import json
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOKENS = HERE.parents[1] / "design" / "tokens.json"

# Occurrences that are deliberately not tokens, with the reason.
EXCEPTIONS = {
    ("tests/", None): "test value in a test, not user interface",
    ("third_party/", None): "third-party code (RtMidi), not user interface",
}


def token_values(node, out: set[str]) -> None:
    if isinstance(node, dict):
        for v in node.values():
            token_values(v, out)
    elif isinstance(node, list):
        for v in node:
            token_values(v, out)
    elif isinstance(node, str) and node.startswith("#"):
        out.add(node.lower())


def main() -> int:
    repo = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parents[1]
    tokens = json.loads(TOKENS.read_text(encoding="utf-8"))
    known: set[str] = set()
    token_values(tokens, known)
    with tempfile.TemporaryDirectory() as tmp:
        dest = Path(tmp) / "farbinventar.csv"
        subprocess.run([sys.executable, "-I", str(HERE / "farbinventar.py"), str(repo), str(dest)], check=True,
                       stdout=subprocess.DEVNULL)
        with open(dest, encoding="utf-8-sig", newline="") as fh:
            rows = list(csv.DictReader(fh, delimiter=";"))
    hits, hints, excepted, missing = 0, 0, [], []
    for r in rows:
        where = f"{r['datei']}:{r['zeile']}"
        reason = next((why for (prefix, _), why in EXCEPTIONS.items() if r["datei"].startswith(prefix)), None)
        if reason:
            excepted.append((where, r["literal"], reason))
            continue
        hv = (r["hex_normalisiert"] or "").lower()
        if not hv:
            hints += 1  # setAlphaF: the opacity is part of the token of the composed colour
            continue
        if hv in known:
            hits += 1
        else:
            missing.append((where, r["literal"], hv, r["kontext"]))
    print(f"Color literals in total: {len(rows)}")
    print(f"  found in design/tokens.json: {hits}")
    print(f"  setAlphaF hints without a hex of their own (the opacity is in the token): {hints}")
    print(f"  deliberately excepted: {len(excepted)}")
    for where, lit, why in excepted:
        print(f"    {where}  {lit}  -> {why}")
    print(f"  MISSING from the tokens: {len(missing)}")
    for where, lit, hv, ctx in missing:
        print(f"    {where}  {lit} = {hv}   | {ctx}")
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
