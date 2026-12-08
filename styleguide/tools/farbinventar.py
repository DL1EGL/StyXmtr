"""Colour inventory for StyXmtr: collects every colour literal under src/, plus tests/ and third_party/ (flagged).

Usage:   python -I farbinventar.py <repo-root> [<output.csv>]
Output:  CSV with datei, zeile, art, literal, hex_normalisiert, test, third_party, kontext
         (file, line, kind, literal, normalised hex, test, third_party, context).

Collects:
  - "#RGB", "#RRGGBB", "#AARRGGBB" (in strings/CSS; in CSS also outside quotes)
  - QColor(r, g, b[, a]) with integers (decimal or 0x..), QColor("..."), QColor(Qt::name)
  - qRgb(r, g, b), qRgba(r, g, b, a)
  - Qt.rgba(r, g, b, a) with fractions 0..1 (QML/JS)
  - rgb(...)/rgba(...) in strings (Canvas/CSS)
  - named colours in QML/JS strings ("white", "black", "transparent", ...)
  - Qt::white, Qt::black, Qt::transparent etc.
  - palette stops {fraction, r, g, b} in C++
  - setAlphaF(x) is recorded as a hint (art=alphaF), without hex.
Hex normalisation: #RRGGBB at opacity 255, otherwise #AARRGGBB (Qt order).
"""
import csv
import os
import re
import sys

EXTS = {".qml", ".cpp", ".h", ".hpp", ".c", ".js", ".mjs", ".css", ".html"}

NAMED = {
    "white": (255, 255, 255, 255), "black": (0, 0, 0, 255), "transparent": (0, 0, 0, 0),
    "red": (255, 0, 0, 255), "green": (0, 128, 0, 255), "blue": (0, 0, 255, 255),
    "yellow": (255, 255, 0, 255), "orange": (255, 165, 0, 255), "gray": (128, 128, 128, 255),
    "grey": (128, 128, 128, 255), "lightgray": (211, 211, 211, 255), "lightgrey": (211, 211, 211, 255),
    "darkgray": (169, 169, 169, 255), "darkgrey": (169, 169, 169, 255), "silver": (192, 192, 192, 255),
    "gold": (255, 215, 0, 255), "cyan": (0, 255, 255, 255), "magenta": (255, 0, 255, 255),
    "lime": (0, 255, 0, 255), "navy": (0, 0, 128, 255), "steelblue": (70, 130, 180, 255),
    "orangered": (255, 69, 0, 255), "crimson": (220, 20, 60, 255), "darkred": (139, 0, 0, 255),
    "darkgreen": (0, 100, 0, 255), "limegreen": (50, 205, 50, 255), "dodgerblue": (30, 144, 255, 255),
    "tomato": (255, 99, 71, 255), "salmon": (250, 128, 114, 255), "pink": (255, 192, 203, 255),
    "purple": (128, 0, 128, 255), "brown": (165, 42, 42, 255), "skyblue": (135, 206, 235, 255),
    "lightblue": (173, 216, 230, 255), "darkorange": (255, 140, 0, 255), "goldenrod": (218, 165, 32, 255),
}
QT_ENUM = {
    "white": (255, 255, 255, 255), "black": (0, 0, 0, 255), "transparent": (0, 0, 0, 0),
    "red": (255, 0, 0, 255), "green": (0, 255, 0, 255), "blue": (0, 0, 255, 255),
    "cyan": (0, 255, 255, 255), "magenta": (255, 0, 255, 255), "yellow": (255, 255, 0, 255),
    "gray": (160, 160, 164, 255), "darkGray": (128, 128, 128, 255), "lightGray": (192, 192, 192, 255),
    "darkRed": (128, 0, 0, 255), "darkGreen": (0, 128, 0, 255), "darkBlue": (0, 0, 128, 255),
    "darkCyan": (0, 128, 128, 255), "darkMagenta": (128, 0, 128, 255), "darkYellow": (128, 128, 0, 255),
}

NUM = r"(0x[0-9a-fA-F]+|\d+(?:\.\d+)?)"
SEP = r"\s*,\s*"
RE_HEX = re.compile(r"(?<![0-9A-Za-z_&])#([0-9a-fA-F]{8}|[0-9a-fA-F]{6}|[0-9a-fA-F]{3})(?![0-9A-Za-z_])")
RE_QCOLOR_NUM = re.compile(r"QColor\s*[\(\{]\s*" + NUM + SEP + NUM + SEP + NUM + r"(?:" + SEP + NUM + r")?\s*[\)\}]")
RE_QCOLOR_STR = re.compile(r"QColor\s*\(\s*(?:QStringLiteral\s*\(\s*)?\"([^\"]+)\"")
RE_QCOLOR_ENUM = re.compile(r"\bQt::(" + "|".join(QT_ENUM) + r")\b")
RE_QRGB = re.compile(r"\bqRgba?\s*\(\s*" + NUM + SEP + NUM + SEP + NUM + r"(?:" + SEP + NUM + r")?\s*\)")
RE_QT_RGBA = re.compile(r"\bQt\.rgba\s*\(\s*([\d.]+)" + SEP + r"([\d.]+)" + SEP + r"([\d.]+)(?:" + SEP + r"([\d.]+))?\s*\)")
RE_CSS_RGB = re.compile(r"\brgba?\s*\(\s*(\d+(?:\.\d+)?)" + SEP + r"(\d+(?:\.\d+)?)" + SEP + r"(\d+(?:\.\d+)?)(?:" + SEP + r"(\d*\.?\d+))?\s*\)")
RE_NAMED = re.compile(r"[\"'](" + "|".join(sorted(NAMED, key=len, reverse=True)) + r")[\"']")
RE_ALPHAF = re.compile(r"setAlphaF\s*\(\s*([\d.]+)")
# Palette stop in C++: {fraction, r, g, b} (trace_item.cpp, waterfall_item.cpp)
RE_STOP = re.compile(r"\{\s*([01]\.\d+)\s*,\s*(\d{1,3})\s*,\s*(\d{1,3})\s*,\s*(\d{1,3})\s*\}")


def num(text):
    return int(text, 16) if text.lower().startswith("0x") else float(text)


def norm(r, g, b, a=255):
    r, g, b, a = (max(0, min(255, int(round(v)))) for v in (r, g, b, a))
    return "#%02x%02x%02x" % (r, g, b) if a == 255 else "#%02x%02x%02x%02x" % (a, r, g, b)


def hex_norm(h):
    h = h.lower()
    if len(h) == 3:
        return "#" + "".join(c * 2 for c in h)
    if len(h) == 8:
        return "#" + h if h[:2] != "ff" else "#" + h[2:]
    return "#" + h


def scan_line(line, ext):
    out = []
    spans = []

    def add(kind, m, hexv):
        spans.append((m.start(), m.end()))
        out.append((kind, m.group(0), hexv))

    for m in RE_QCOLOR_NUM.finditer(line):
        vals = [num(v) for v in m.groups() if v is not None]
        add("QColor(r,g,b[,a])", m, norm(*vals))
    for m in RE_QCOLOR_STR.finditer(line):
        s = m.group(1)
        hv = hex_norm(s[1:]) if s.startswith("#") and re.fullmatch(r"#[0-9a-fA-F]{3,8}", s) else (
            norm(*NAMED[s.lower()]) if s.lower() in NAMED else "")
        add("QColor(\"..\")", m, hv)
    for m in RE_QRGB.finditer(line):
        vals = [num(v) for v in m.groups() if v is not None]
        add("qRgb/qRgba", m, norm(*vals))
    for m in RE_QT_RGBA.finditer(line):
        vals = [float(v) for v in m.groups() if v is not None]
        r, g, b = (v * 255 for v in vals[:3])
        a = vals[3] * 255 if len(vals) > 3 else 255
        add("Qt.rgba", m, norm(r, g, b, a))
    for m in RE_CSS_RGB.finditer(line):
        if any(s <= m.start() < e for s, e in spans):
            continue
        vals = [float(v) for v in m.groups() if v is not None]
        a = vals[3] * 255 if len(vals) > 3 else 255
        add("rgb()/rgba() String", m, norm(vals[0], vals[1], vals[2], a))
    for m in RE_HEX.finditer(line):
        if any(s <= m.start() < e for s, e in spans):
            continue
        # The C/C++ preprocessor (#include, #if ...) has no pure hex digits; 'add', 'bad' etc. do, though:
        if ext in (".cpp", ".h", ".hpp", ".c") and '"' not in line[:m.start()]:
            continue
        add("#hex", m, hex_norm(m.group(1)))
    if ext in (".qml", ".js", ".mjs", ".html", ".css"):
        for m in RE_NAMED.finditer(line):
            if any(s <= m.start() < e for s, e in spans):
                continue
            add("benannt (String)", m, norm(*NAMED[m.group(1).lower()]))
    for m in RE_QCOLOR_ENUM.finditer(line):
        add("Qt::enum", m, norm(*QT_ENUM[m.group(1)]))
    if ext in (".cpp", ".h", ".hpp", ".c"):
        for m in RE_STOP.finditer(line):
            r, g, b = (int(v) for v in m.groups()[1:])
            if max(r, g, b) <= 255:
                add("Palettenstuetze {t,r,g,b}", m, norm(r, g, b))
    for m in RE_ALPHAF.finditer(line):
        out.append(("alphaF", m.group(0), ""))
    return out


def main():
    repo = sys.argv[1]
    dest = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "farbinventar.csv")
    rows = []
    walk = []
    for top in ("src", "tests", "third_party"):
        if os.path.isdir(os.path.join(repo, top)):
            walk.extend(os.walk(os.path.join(repo, top)))
    for root, dirs, files in walk:
        dirs.sort()
        for name in sorted(files):
            ext = os.path.splitext(name)[1].lower()
            if ext not in EXTS:
                continue
            path = os.path.join(root, name)
            rel = os.path.relpath(path, repo).replace("\\", "/")
            low = rel.lower()
            is_test = (low.startswith("tests/") or "/test" in low or "/tests/" in low or name.lower().startswith(("tst_", "test_"))
                       or name.lower().endswith(("_test.cpp", "_tests.cpp")))
            is_third = "third_party/" in low or "3rdparty/" in low
            with open(path, encoding="utf-8", errors="replace") as fh:
                for no, line in enumerate(fh, 1):
                    for kind, lit, hv in scan_line(line, ext):
                        ctx = line.strip()
                        if len(ctx) > 160:
                            ctx = ctx[:157] + "..."
                        rows.append([rel, no, kind, lit, hv, "ja" if is_test else "", "ja" if is_third else "", ctx])
    with open(dest, "w", newline="", encoding="utf-8-sig") as fh:
        w = csv.writer(fh, delimiter=";")
        w.writerow(["datei", "zeile", "art", "literal", "hex_normalisiert", "test", "third_party", "kontext"])
        w.writerows(rows)
    print(f"{len(rows)} occurrences -> {dest}")


if __name__ == "__main__":
    main()
