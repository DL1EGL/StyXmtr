# StyXmtr design style guide

Since 3 December 2026 this document has been merged into [design/DESIGN.md](../design/DESIGN.md). That is where the authoritative version lives, checked against the current code; the values are in [design/tokens.json](../design/tokens.json) (which replaces `design-tokens.json`). [design/APPLY.md](../design/APPLY.md) explains how to carry the design over to another project.

This folder remains the **toolkit** for the design:

| Path | Content |
|---|---|
| `tokens.css`, `tokens.h`, `tokens.qss` | tokens for the web, C++, QSS (generated) |
| `theme/StyleGuide/` | QML module `StyleGuide` (theme singleton, 20 building blocks, SgScope, SgFonts), CMake |
| `theme/StyleHelper.h`, `theme/styxmtr-*.qss` | Fusion + palette for Qt Widgets |
| `assets/` | icons, logo |
| `preview/` | StyleGallery |
| `screenshots/` | reference photos from 2 Dec, gallery, pixel comparison |
| `tools/gen_tokens.py` | the only source of all tokens; writes `design/tokens.json` and the files above |
| `tools/check_colors.py`, `farbinventar.py` | color literals against tokens (called by `design/check_tokens.py`) |
| `tools/refshots.sh`, `gallery_shots.sh`, `compare_shots.py` | photos and pixel comparison |
| `tools/fusion_derive.qml`, `fusion_metrics.qml` | measure Fusion colors and sizes |

The earlier version of this document is in the Git history (commit 6922143).
