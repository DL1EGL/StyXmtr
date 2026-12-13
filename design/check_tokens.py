"""Checks the StyXmtr code against design/tokens.json.

    python -I design/check_tokens.py            (from the project root)

Checks (exit code 1 as soon as one fails):
  1. tokens.json is up to date: equal to what styleguide/tools/gen_tokens.py generates.
  2. Theme.qml: every color role has the same values as color.theme in tokens.json (R2).
  3. Color literals: every color in the code exists as a token in tokens.json (R1, R7),
     via styleguide/tools/check_colors.py.
  4. Motion: Behavior/Transition/Animation only in Main.qml ("On Air", R11).
  5. Source references: every "file:line" in tokens.json points to an existing line
     (roughly catches outdated line numbers; the content is not checked).
  6. Numbers: QML formats numbers only via Theme.num / Theme.locale (R16), no
     toFixed and no Qt.locale() outside Theme.qml. Exception: a line with
     the comment "not displayed".
"""
from __future__ import annotations

import importlib.util
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOKENS = ROOT / "design" / "tokens.json"
THEME_QML = ROOT / "src" / "app" / "qml" / "Theme.qml"
QML_DIR = ROOT / "src" / "app" / "qml"
GEN = ROOT / "styleguide" / "tools" / "gen_tokens.py"
CHECK_COLORS = ROOT / "styleguide" / "tools" / "check_colors.py"

failures: list[str] = []


def fail(msg: str) -> None:
    failures.append(msg)
    print("  ERROR:", msg)


def check_generated(tokens: dict) -> None:
    print("1. tokens.json up to date?")
    spec = importlib.util.spec_from_file_location("gen_tokens", GEN)
    gen = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(gen)
    fresh = json.loads(json.dumps(gen.build(), ensure_ascii=False))
    if fresh != tokens:
        fail("tokens.json differs from gen_tokens.py: run python -I styleguide/tools/gen_tokens.py")
    else:
        print("  ok")


def check_theme(tokens: dict) -> None:
    print("2. Theme.qml against color.theme")
    text = THEME_QML.read_text(encoding="utf-8")
    pat = re.compile(r'property color (\w+):\s*(?:dark \? "(#[0-9a-fA-F]+)" : "(#[0-9a-fA-F]+)"|"(#[0-9a-fA-F]+)")')
    roles = tokens["color"]["theme"]
    seen = 0
    for m in pat.finditer(text):
        name = m.group(1)
        dark, light = (m.group(2), m.group(3)) if m.group(2) else (m.group(4), m.group(4))
        seen += 1
        tok = roles.get(name)
        if tok is None:
            fail(f"Theme.qml role '{name}' is missing from tokens.json")
            continue
        if tok["dark"].lower() != dark.lower() or tok["light"].lower() != light.lower():
            fail(f"'{name}': Theme.qml {dark}/{light}, tokens.json {tok['dark']}/{tok['light']}")
    print(f"  {seen} roles compared" + ("" if seen else " (none found?)"))
    if seen == 0:
        fail("no color roles recognized in Theme.qml")
    # Theme.onScope: the dark values of some roles, for what stands on the band scope.
    block = re.search(r"property var onScope:\s*\(\{(.*?)\}\)", text, re.S)
    if block is None:
        fail("Theme.qml: onScope not found")
        return
    pairs = re.findall(r'(\w+):\s*"(#[0-9a-fA-F]+)"', block.group(1))
    for name, value in pairs:
        tok = roles.get(name)
        if tok is None:
            fail(f"Theme.qml onScope '{name}' is not a role in tokens.json")
        elif tok["dark"].lower() != value.lower():
            fail(f"onScope '{name}': Theme.qml {value}, tokens.json dark {tok['dark']}")
    print(f"  onScope: {len(pairs)} dark values compared")


def check_literals() -> None:
    print("3. Color literals in the code")
    r = subprocess.run([sys.executable, "-I", str(CHECK_COLORS), str(ROOT)], capture_output=True, text=True,
                       encoding="utf-8")
    for line in r.stdout.splitlines():
        if "MISSING" in line or line.startswith("    ") and "->" not in line:
            print("  " + line.strip())
    if r.returncode != 0:
        fail("color literals without a token (list above); add them to gen_tokens.py first")
    else:
        print("  ok")


def check_motion() -> None:
    print("4. Animations only for 'On Air'")
    pat = re.compile(r"\b(Behavior|Transition|NumberAnimation|ColorAnimation|PropertyAnimation|SequentialAnimation)\b")
    for f in sorted(QML_DIR.glob("*.qml")):
        if f.name == "Main.qml":
            continue
        for i, line in enumerate(f.read_text(encoding="utf-8").splitlines(), 1):
            if pat.search(line) and not line.strip().startswith("//"):
                fail(f"{f.name}:{i} animation outside 'On Air': {line.strip()[:80]}")
    main = (QML_DIR / "Main.qml").read_text(encoding="utf-8")
    n = len(pat.findall(main))
    print(f"  Main.qml: {n} animation elements (expected: only the blinker of On Air)")


def check_sources(tokens: dict) -> None:
    print("5. Source references in tokens.json")
    files = {p.name: p for p in (ROOT / "src").rglob("*") if p.suffix in {".qml", ".cpp", ".h"}}
    lengths: dict[str, int] = {}
    ref = re.compile(r"([A-Za-z_]\w*\.(?:qml|cpp|h)):(\d+)")
    bad = 0

    def walk(node):
        nonlocal bad
        if isinstance(node, dict):
            for v in node.values():
                walk(v)
        elif isinstance(node, list):
            for v in node:
                walk(v)
        elif isinstance(node, str):
            for name, line in ref.findall(node):
                path = files.get(name)
                if path is None:
                    continue  # names from Fusion, the component kit and the like
                if name not in lengths:
                    lengths[name] = len(path.read_text(encoding="utf-8").splitlines())
                if int(line) > lengths[name]:
                    bad += 1
                    fail(f"{name}:{line} lies beyond the end of the file ({lengths[name]} lines)")

    walk(tokens)
    if not bad:
        print("  ok")


def check_numbers() -> None:
    print("6. Numbers only through Theme.num")
    pat = re.compile(r"\.toFixed\(|Qt\.locale\(")
    bad = 0
    for f in sorted(QML_DIR.glob("*.qml")):
        if f.name == "Theme.qml":
            continue
        for i, line in enumerate(f.read_text(encoding="utf-8").splitlines(), 1):
            if pat.search(line) and "not displayed" not in line and not line.strip().startswith("//"):
                bad += 1
                fail(f"{f.name}:{i} number without Theme.num: {line.strip()[:80]}")
    if not bad:
        print("  ok")


def main() -> int:
    tokens = json.loads(TOKENS.read_text(encoding="utf-8"))
    check_generated(tokens)
    check_theme(tokens)
    check_literals()
    check_motion()
    check_sources(tokens)
    check_numbers()
    print()
    if failures:
        print(f"{len(failures)} deviation(s). Design rules: design/DESIGN.md, sections 9 and 12.")
        return 1
    print("All consistent with design/tokens.json.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
