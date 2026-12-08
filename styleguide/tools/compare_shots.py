"""Pixel comparison of the StyleGallery against the StyXmtr original.

Compares regions of two screenshots of the same size and writes one comparison
image per region (original | gallery | difference, deviations in red).

    python -I compare_shots.py <original.png> <gallery.png> <output-folder> [name]

Regions (1280 x 1000, layout 1, main window):
  sidebar    x 984..1260, y 0..974   sidebar (without the ScrollBar column on the right)
  statusbar  x 0..1280,   y 974..1000 status bar; "On Air" excluded (it blinks)

Output: per region the number of differing pixels (channel distance > 0 and > 8)
and the largest distance. Requires Pillow.
"""
from __future__ import annotations

import sys
from pathlib import Path

from PIL import Image, ImageChops

REGIONS = {
    "sidebar": (984, 0, 1260, 974),
    "statusbar": (0, 974, 1280, 1000),
}
# Rectangles that do not count (absolute coordinates): the blinking "On Air".
MASKS = [(275, 976, 325, 998)]


def compare(original: Path, gallery: Path, out: Path, name: str) -> dict:
    a = Image.open(original).convert("RGB")
    b = Image.open(gallery).convert("RGB")
    if a.size != b.size:
        raise SystemExit(f"Groessen verschieden: {a.size} gegen {b.size}")
    out.mkdir(parents=True, exist_ok=True)
    result = {}
    for region, box in REGIONS.items():
        ca, cb = a.crop(box), b.crop(box)
        diff = ImageChops.difference(ca, cb)
        px = diff.load()
        w, h = diff.size
        any_count = strong = 0
        worst = 0
        mark = cb.copy()
        mpx = mark.load()
        for y in range(h):
            for x in range(w):
                ax, ay = x + box[0], y + box[1]
                if any(m[0] <= ax < m[2] and m[1] <= ay < m[3] for m in MASKS):
                    continue
                d = max(px[x, y])
                if d:
                    any_count += 1
                    worst = max(worst, d)
                    if d > 8:
                        strong += 1
                        mpx[x, y] = (255, 0, 0)
        sheet = Image.new("RGB", (w * 3 + 20, h), (128, 128, 128))
        sheet.paste(ca, (0, 0))
        sheet.paste(cb, (w + 10, 0))
        sheet.paste(mark, (2 * w + 20, 0))
        sheet.save(out / f"{name}_{region}.png")
        result[region] = {"pixels": w * h, "differ": any_count, "differ_gt8": strong, "max": worst}
    return result


if __name__ == "__main__":
    if len(sys.argv) < 4:
        raise SystemExit(__doc__)
    name = sys.argv[4] if len(sys.argv) > 4 else Path(sys.argv[2]).stem
    for region, r in compare(Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]), name).items():
        print(f"{name} {region}: {r['differ']} von {r['pixels']} Pixeln weichen ab "
              f"({r['differ_gt8']} um mehr als 8), groesster Abstand {r['max']}")
