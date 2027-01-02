# StyXmtr Design

As of 3 December 2026, checked against StyXmtr commit d39f6fc (beta 0.7.1b8), Qt 6.8.3, Windows 11, scaling 100 %.

This document is the authoritative description of the look, structure and behavior of the StyXmtr user interface. It is written so that another project can rebuild the interface without the source code, or align an existing app with it. [APPLY.md](APPLY.md) explains how.

Ground rules for this document:

- Every number comes from the code or from a measurement of the running program. Sources are given as `file:line` and refer to `src/app/` (QML under `src/app/qml/`). Fusion values were computed by Qt itself (see 2.3).
- Whatever cannot be pinned down clearly in the code or in a measurement carries the mark **⚠ unclear**.
- If a code comment and the picture disagree, the picture wins. The disagreement is then listed in section 11.
- All values are in machine-readable form in [tokens.json](tokens.json). That file is generated, not edited by hand: its source is `styleguide/tools/gen_tokens.py` (see 10.3).

User interface strings are written in German in the code (`qsTr()`) and translated with Qt Linguist. Where this document quotes them, it quotes the German source text, so that you can find it in the code.

## Contents

1. [Purpose and character](#1-purpose-and-character)
2. [Technical context](#2-technical-context)
3. [Design tokens](#3-design-tokens)
4. [Layout system](#4-layout-system)
5. [Component catalog](#5-component-catalog)
6. [Interaction and behavior](#6-interaction-and-behavior)
7. [Content and language](#7-content-and-language)
8. [Assets](#8-assets)
9. [Consistency rules](#9-consistency-rules)
10. [Implementation patterns](#10-implementation-patterns)
11. [Known inconsistencies](#11-known-inconsistencies)
12. [Design maintenance](#12-design-maintenance)

Pictures: [screenshots/](screenshots/) (the app itself, as of d39f6fc) and `styleguide/screenshots/gallery/` (every building block with its states, StyleGallery).

---

## 1. Purpose and character

StyXmtr is a radio on the screen for radio amateurs who work mainly QO-100 and the direct bands from 70 MHz up through an ADALM-Pluto. Whoever operates it watches the spectrum, the waterfall and the frequency. The controls therefore step back: gray Fusion surfaces, dense rows, small type. Only what is doing something right now gets color.

The principles that run through the whole code:

- **The display shines, the controls step back.** Spectrum and waterfall have a fixed night blue (`#060a1a`), the same in both themes. Everything else is gray.
- **Color means state.** Blue = on or selected. Red = transmitting or too much. Green = connected, locked. Yellow-orange = in between, attention. This applies everywhere.
- **The device has the last word.** Toggle buttons show what the device reports, not the last click. That is why they are not `checkable` (Main.qml:1519-1744).
- **Calm rather than lively.** No animations; "On Air" is steady while transmitting.
- **Dense but readable.** Base font 12 px, spacing mostly 4 and 6, number columns of fixed width so that nothing jumps while measuring.

Impression: technical, calm, tool-like. No branding in the controls; the logo only appears on the „Über“ (About) tab.

---

## 2. Technical context

| Topic | State |
|---|---|
| Language, framework | C++17 with Qt 6.8.3; user interface in **Qt Quick / QML** with **Qt Quick Controls** |
| Style | **Fusion**, set firmly with `QQuickStyle::setStyle("Fusion")` (main.cpp:162) |
| Theme mechanism | QML singleton `Theme` (qml/Theme.qml) with 29 color roles per theme; from them the window sets the Qt `palette` (Main.qml:83-95). Fusion computes all surfaces, gradients and frames from this palette itself. **No style sheet, no custom control styles.** |
| Custom drawing | `QQuickPaintedItem` in C++: `WaterfallItem` (waterfall_item.cpp, spectrum + waterfall), `TraceItem`/`WaveItem` (trace_item.cpp, detail view, oscilloscope). In QML: `Canvas` for the time plot (LinePlot.qml). |
| Platforms | Windows 11 (main platform, all measurements), macOS (Apple silicon), Raspberry Pi 5 (Linux, X11/Wayland). The code makes no difference in appearance between the platforms. |
| Dependencies for the look | only Qt (QtQuick, QtQuick.Controls, QtCore `Settings`, QtQuick.Dialogs for choosing files/folders). No icon library, no embedded fonts. |
| Themes | dark (the default), light, "system" (follows `Qt.styleHints.colorScheme`, Theme.qml:13-22) |
| Window | start 1280 × 800, minimum 1140 × 560; with the memory column (K24) shown, 297 px wider each: start 1577, minimum 1437, never wider than the free part of the screen (Main.qml:14-35) |
| DPI, scaling | Qt 6 default: high DPI always on, factor not rounded. StyXmtr sets no factor of its own. macOS: `NSHighResolutionCapable` (packaging, Info.plist.in:29). All sizes here are logical pixels at 100 %. The waterfall draws one line per **device pixel** (twice as many lines at 200 %). Icons come in 1×, 2×, 3×. |
| Touch | No touch variant (see 6.8). |

---

## 3. Design tokens

Colors are written `#RRGGBB`, with opacity `#AARRGGBB` as in Qt. `styleguide/tokens.css` has the same values as `rgba()`. Token paths in parentheses refer to [tokens.json](tokens.json).

### 3.1 Color roles (`color.theme`)

Theme.qml:68-95. Default dark. Two values are literals in the code and are included as roles as well (`textOnColor`, `frequencyZero`).

| Role | Dark | Light | Use |
|---|---|---|---|
| window | `#1a1a20` | `#ffffff` | window background, palette.window |
| pane | `#24242c` | `#f4f4f7` | palette.alternateBase |
| paneAlt | `#1f1f26` | `#f9f9fb` | unused (reserve) |
| field | `#24242c` | `#ffffff` | input fields, palette.base, box of CtlCheck. Dark has a tone of its own (= pane) so that fields stand out from the window; plots have the background `window` |
| shadow | `#121217` | `#d4d4dc` | status bar, palette.dark |
| button | `#2c2c36` | `#ececf1` | button color, palette.button |
| buttonOn | `#5b8cff` | `#2f6fed` | unused (reserve); until 18 Dec 2026 the face of a switched-on toggle button (K3) |
| border | `#34343f` | `#dcdce3` | separators 1 px, popup frame, palette.mid |
| light | `#3c3c48` | `#ffffff` | palette.light |
| text | `#e8e8f0` | `#1c1c22` | values, headings, palette.text/windowText/buttonText |
| textSoft | `#bfbfcb` | `#3c3c46` | band plan text, inactive signal buttons |
| dim | `#9696a5` | `#63636f` | all labels, hints, axes |
| placeholder | `#6e6e7c` | `#9a9aa6` | placeholders in fields |
| accent | `#5b8cff` | `#2f6fed` | memories in the spot strip, separators, learn mode |
| meter | `#5b8cff` | `#2f6fed` | bar meters |
| frequency | `#ffc857` | `#9a6a00` | large frequency display |
| good | `#3ba55d` | `#2f9653` | connected, locked, VU green, frequency labels, QTOC-Decode callsigns |
| warn | `#c98a1e` | `#a56a10` | intermediate state, warning text, VU yellow |
| warnStrong | `#e5484d` | `#d1373c` | errors and rate warning in the status bar |
| bad | `#e5484d` | `#d1373c` | S-meter above S9, VU red, background of "On Air" |
| power | `#c98a1e` | `#a56a10` | unused (reserve) |
| tx | `#e5484d` | `#d1373c` | PTT while transmitting |
| txIdle | `#3a2428` | `#f8e1e2` | unused (reserve) |
| txPane | `#221a1e` | `#fcf2f2` | unused (reserve) |
| popup | `#24242c` | `#ffffff` | dialogs and popups |
| highlight | `#5b8cff` | `#2f6fed` | palette.highlight (Fusion selection, selected buttons) |
| highlightText | `#ffffff` | `#ffffff` | palette.highlightedText |
| textOnColor | `#ffffff` | `#ffffff` | text on tx and bad (`"white"`, Main.qml:1766, 1878) |
| frequencyZero | `#555555` | `#555555` | frequency digits at 0 Hz (`"#555"`, FrequencyDisplay.qml:35) |

The colors go back to LogRunner (comment Theme.qml:64-67): surface, surface-alt, text, text-muted, border, accent, success, warn, danger. Whatever LogRunner does not know is mixed from these.

### 3.2 Palette of the window (`color.palette`)

Main.qml:83-95. All three groups (active, inactive, disabled) get the same values.

| Palette role | Theme role | | Palette role | Theme role |
|---|---|---|---|---|
| window | window | | buttonText | text |
| windowText | text | | highlight | highlight |
| base | field | | highlightedText | highlightText |
| alternateBase | pane | | mid | border |
| text | text | | dark | shadow |
| button | button | | light | light |
| placeholderText | placeholder | | | |

Consequence: disabled elements look almost like enabled ones; only the frame changes to `outline_disabled` (3.3). That is intended and visible in the original.

### 3.3 State colors derived from Fusion (`color.fusion`)

Fusion computes the visible colors from the palette (formulas in `qquickfusionstyle.cpp`, Qt 6.8.3). `styleguide/tools/fusion_derive.qml` had Qt itself compute the values with exactly this palette (`styleguide/tools/fusion_derived.json`). Whoever rebuilds without Fusion takes these hex values.

Formulas:

- `buttonColor(highlighted, down, hovered)`: base `palette.button`; when `highlighted`, 90 % base + 10 % `highlightedOutline.lighter(130)`. Then `lighter(100 + max(1, (180 − gray) / 6))`, saturation × 0.75. Not hovered: `darker(104)`. Pressed: `darker(110)`.
- `outline = window.darker(140)`; `highlightedOutline = highlight.darker(125)`, saturation × 0.8.
- Gradient of a button: top `buttonColor.lighter(124)`, bottom `buttonColor.lighter(102)`.
- Inner light edge 1 px inside: `#1effffff`. Shadow at the top of fields: `#12000000`.

| Token | Dark | Light | Where |
|---|---|---|---|
| outline | `#131317` | `#b6b6b6` | frame of button, field, slider |
| highlightedOutline | `#6388dd` | `#5489ec` | frame with focus or highlighted |
| outline_disabled | `#15151a` | `#d1d1d1` | frame when disabled |
| grad_normal_top / _bottom | `#44444f` / `#383841` | `#ffffff` / `#ececee` | button normal |
| grad_hover_top / _bottom | `#474752` / `#3a3a43` | `#ffffff` / `#f5f5f8` | button, hovered |
| btn_down | `#32323a` | `#d2d2d4` | pressed or checked, without gradient |
| btn_highlighted_top / _bottom | `#4d5164` / `#404352` | `#ffffff` / `#e2e5ee` | highlighted, not selected |
| btn_checked_highlighted_fill | `#393b49` | `#c9cdd4` | selected + highlighted (VFO A, AF-Set 1); confirmed by a pixel sample |
| innerContrastLine | `#1effffff` | `#1effffff` | light edge 1 px inside |
| topShadow | `#12000000` | `#12000000` | shadow at the top of fields |
| groove_top / _bottom | `#2c2c33` / `#35353e` | `#bdbdbf` / `#e4e4e7` | groove of the slider |
| groove_fill_top / _bottom | `#5b8cff` / `#8eb0ff` | `#2f6fed` / `#508bff` | filled part of the groove |
| groove_fill_border | `#5a7bc9` | `#4c7dd7` | border of the filled part |
| handle_top / _bottom | `#44444f` / `#383841` | `#ffffff` / `#ececee` | handle |
| handle_hover_top | `#474752` | `#ffffff` | handle, hovered |
| handle_pressed_top / _bottom | `#40404a` / `#35353d` | `#ffffff` / `#dfdfe1` | handle being dragged |
| handle_focus_top / _bottom | `#4d5164` / `#404352` | `#ffffff` / `#e2e5ee` | handle with focus |
| check_fill / check_pressed / check_border | `#2a2a33` / `#38383f` / `#141419` | `#ffffff` / `#dcdcdd` / `#c8c8c8` | Fusion CheckBox |
| checkmark | `#c1c1c8` | `#17171c` | check mark (alpha 210/255) |
| radio_fill / radio_border | `#2d2d38` / `#111115` | `#ffffff` / `#aaaaaa` | RadioButton |
| tab_checked_top / _bottom | `#3b3b45` / `#393942` | `#fafafd` / `#f0f0f3` | active tab |
| tab_top / _bottom | `#35353d` / `#313139` | `#dedee1` / `#cfcfd1` | inactive tab |
| tab_border | `#141419` | `#c8c8c8` | tab frame |
| focus_inner | `#286388dd` | `#285489ec` | inner focus ring in fields |
| menu_bg / menu_border | `#1a1a20` / `#131317` | `#ffffff` / `#b6b6b6` | menu, ComboBox list |
| menuitem_hover | `#5b8cff` | `#2f6fed` | highlighted menu row |
| scroll_handle / _pressed | `#34343f` / `#121217` | `#dcdce3` / `#d4d4dc` | ScrollBar handle |
| toolTipBase / toolTipText | `#3c3c3c` / `#d4d4d4` | `#3c3c3c` / `#d4d4d4` | **⚠ unclear**, Windows system palette (11.1) |

### 3.4 Display colors (`color.scope`)

These colors do **not** depend on the theme. Spectrum, waterfall and plots look the same in light and dark ("on a light background weak signals disappear", Theme.qml:3-4).

| Token | Value | Source | Use |
|---|---|---|---|
| scopeBackground | `#060a1a` | waterfall_item.cpp:288 | background of spectrum and waterfall |
| scopeFill | `#040612` | waterfall_item.cpp:53 | fill color of the item |
| scopeCurve | `#78d2eb` | LogRunner app.css | spectrum trace of PlutoTRX and LogRunner; in StyXmtr the trace of the color scheme StyXmtr Default until 12 Dec 2026, now in no scheme; scopeGrid and scopeFillTop/Bottom are derived from it |
| scopeCurveDef | `#e8c83c` | scope_colors.cpp | spectrum trace of the color schemes StyXmtr Def#1 to Def#3 (the map color at 0.75); grid and fill derived from it as for scopeCurve |
| scopeGrid | `#1a78d2eb` | trace color, alpha 0.10 | horizontal grid |
| scopeFillTop / scopeFillBottom | `#b378d2eb` / `#3878d2eb` | alpha 0.70 / 0.22 | gradient under the trace; „Farbschemata“ chooses gradient, even (alpha 0.45, between the two) or line only |
| scopeHold | `#99ffffff` | waterfall_item.cpp:723 | max hold line in the spectrum, 1 px without fill |
| scaleLine / scaleText | `#3c4b64` / `#aab9d2` | waterfall_item.cpp:636, 640; Main.qml:950 | frequency scale; scaleText halved also for the lines of the DX spots |
| levelLine / levelText | `#28ffffff` / `#aab4c8` | waterfall_item.cpp:394, 396 | level scale |
| anchorLine / anchor | `#96ffc857` / `#ffc857` | waterfall_item.cpp:394, 396, 422 | S9 line, S9 text, peak mark, marker in the beacon waterfall |
| peakText | `#ffdc8c` | waterfall_item.cpp:431 | text at the peak |
| passband | `#1affffff` | trace_item.cpp:279 | filter range (FIL 0 to FIL 3) in the detail view, 90 % transparent |
| vfoMarker | `#ff503c` | waterfall_item.cpp:564; DetailView.qml:109; RigControls.qml:774 | VFO line, VFO tag, 0 line of the detail view, center of the beacon waterfall |
| markerLabelBg | `#b4040612` | waterfall_item.cpp:606 | background of the VFO tag |
| guideLine | `#ff8cf0` | FineTuneView.qml | guide lines of the digital modes in the fine tuning view (K11d); the strip around a line has the same color at 20 % (`guideStrip`) |
| traceBackground | `#0a0c14` | trace_item.cpp:32, 380 | detail view, oscilloscope |
| traceGrid / traceDivider | `#14ffffff` / `#dce1eb` | trace_item.cpp:215, 266 | detail spectrum |
| waveGrid / waveZero | `#16ffffff` / `#3cffffff` | trace_item.cpp:392, 402 | oscilloscope |
| waveCurve / waveTriggered | `#78d2ff` / `#78e6a0` | trace_item.cpp:439 | oscilloscope trace |
| plotScopeArea / plotScopeFrame | `#0a0e1a` / `#283246` | LinePlot.qml:60, 63 | time plot in scope style |
| plotAnchorLine / plotTickLine / plotTickText | `#96ffc857` / `#29ffffff` / `#aab4c8` | LinePlot.qml:114, 119 | scale of the time plot |
| plotArea / plotCurve / plotValueText | `#45288cdc` / `#78d2ff` / `#c8d2e1` | LinePlot.qml:159 | fill and trace of the former scheme StyXmtr Default (until 12 Dec 2026, now unused), values |
| plotAreaDef / plotCurveDef | `#45e8c83c` / `#e8c83c` | scope_colors.cpp | fill and trace in the color schemes StyXmtr Def#1 to Def#3 (S-Plot, MM beacon, Baken-Sync.) |

**Color schemes** (requested by the author, 5 Dec 2026): the combo box "Colors" in the Bandscope section under Window, stored as `ui/scopeColors` (Theme.qml). It applies to all band scope displays: the large waterfall with spectrum, Detail, AF including the spectrogram, the beacon waterfall, and to the time plots in scope style (S-Plot, MM beacon, Baken-Sync.). A scheme covers the colormap, the spectrum trace (with grid and fill derived from it) and trace and fill of the time plots; background, scales and markers stay the same. When you switch, the lines already in the waterfall change color as well (scope_colors.cpp; waterfall_item.cpp, `setColors`; trace_item.cpp, `setColors`). Built in are four schemes, shown as „StyXmtr Def#1“ (id `def1`), „StyXmtr Def#2“ (`def2`), „StyXmtr Def#3“ (`def3`) and „Spectravue“ (`spectravue`), in this order (`builtinSchemes()`, scope_colors.cpp; to QML as `ScopeSchemes.builtins`). Def#1 to Def#3 share the PlutoTRX colormap and the trace `scopeCurveDef`; the area under the spectrum is a line (Def#1), solid (Def#2) or a gradient (Def#3). Def#1 is the default for a new installation, and any unknown choice counts as Def#1. Since 12 Dec 2026 (requested by the author, made by him as own schemes); before, „StyXmtr Default“ (`default`) and „StyXmtr Heat“ (`heat`) were built in, and the shipped files „StyXmtr #1“ and „StyXmtr #2“ (copies of the two) are no longer shipped either. Own schemes may not take the four names.

**Own color schemes** (requested by the author, 8 Dec 2026; concept KONZEPT_StyXmtr_Farbschemata.md, stages F1 and F2 built): besides the built-in schemes the user can keep any number of own schemes, one JSON file each in `~/StyXmtr/ColorSchemes/` (no registry), format as the colormaps of SDR++: `name`, `author`, `map` (2 to 16 colors `#RRGGBB` at equal spacing from 0 to 1), plus `curve`, the spectrum trace, freely chosen; missing, it is the color at 0.75 of the map. The time plots take the trace as their trace and, with alpha `0x45` as in Def#1, as their fill. The choice is stored as `user:<name>` in `ui/scopeColors`; a missing or broken scheme falls back to Def#1. SDR++ colormaps (JSON) and WSJT-X/JS8Call palettes (`.pal`, `R;G;B` per line) can be imported; longer lists are sampled down to 16 colors. The colors in these files are user data, not design colors, so they need no token. Ten such files come with StyXmtr and are copied into the folder once: nine palettes from SatNOGS and „WebSDR“ (requested by the author, 28 Dec 2026), the waterfall colors of the WebSDR pages: black, blue, violet, orange, yellow, white in 13 colors. Def#1 to Def#3 and Spectravue mix their colors exactly as the tables `color.waterfallLut161` and `color.waterfallLutSpectravue161` (tst_app compares them). (scope_schemes.cpp, `ScopeSchemes`; LinePlot.qml asks `ScopeSchemes.plotCurve` and `plotArea`.) In "Colors" the own schemes follow the built-in ones, sorted by name, shown with the name the user gave them (not translated); if the chosen scheme is gone, the box shows Def#1, which then applies (F2, RigControls.qml, `scopeColorsChoice`). Own schemes are made and changed on the page „Farbschemata“ (color schemes) of the settings (F3, 4.6, components K22 and K23). While the page edits a scheme, every display shows the edited state (choice `preview`, not stored); after saving, the scheme is the chosen one.

**Waterfall colormap StyXmtr Def#1 to Def#3** (`color.waterfallStops`, `color.waterfallLut161`; the PlutoTRX palette, until 12 Dec 2026 of „StyXmtr Default“): five stops, linear in RGB, rounded per channel (scope_colors.cpp:13-15).

| t | RGB | Hex |
|---|---|---|
| 0.00 | 6, 10, 26 | `#060a1a` |
| 0.25 | 14, 46, 120 | `#0e2e78` |
| 0.50 | 26, 140, 170 | `#1a8caa` |
| 0.75 | 232, 200, 60 | `#e8c83c` |
| 1.00 | 255, 255, 235 | `#ffffeb` |

**Waterfall colormap Spectravue** (`color.waterfallStopsSpectravue`, `color.waterfallLutSpectravue161`; requested by the author, 8 Dec 2026): nine stops 0.125 apart, linear in RGB, the SpectraVue palette as posted in the SatNOGS thread „Waterfall gradients“ (community.libre.space, 2017), where SatNOGS adopted it for its waterfalls. Trace `scopeCurveSpectravue` `#ff8800` (the color at 0.75), time plots `plotCurveSpectravue` and `plotAreaSpectravue` (alpha `0x45`) as in Heat (scope_colors.cpp, `kSpectravueMap`).

| t | RGB | Hex |
|---|---|---|
| 0.000 | 0, 0, 0 | `#000000` |
| 0.125 | 0, 0, 231 | `#0000e7` |
| 0.250 | 0, 148, 255 | `#0094ff` |
| 0.375 | 0, 255, 184 | `#00ffb8` |
| 0.500 | 46, 255, 0 | `#2eff00` |
| 0.625 | 255, 255, 0 | `#ffff00` |
| 0.750 | 255, 136, 0 | `#ff8800` |
| 0.875 | 255, 0, 0 | `#ff0000` |
| 1.000 | 255, 0, 124 | `#ff007c` |

The waterfall uses 161 steps (0 to 160, `kMaxLevel`, waterfall_item.cpp:19): step `i` has the color at `t = i / 160`. All 161 rounded values are in `color.waterfallLut161`.

**Band plan strip** (`color.bandplan`, Main.qml:892-898):

| Kind | Dark | Light |
|---|---|---|
| cw | `#2c3b63` | `#dfe6fb` |
| digital | `#27493a` | `#e3f2e7` |
| phone | `#4a2f39` | `#fbe7ea` |
| beacon | `#4d4430` | `#e8dcc0` |
| fm | `#3d3157` | `#ece4f8` |
| sat | `#22474b` | `#dcf0f1` |
| other | `#383b40` | `#e6e7ea` |

Marker lines in the waterfall, each with halved RGB channels, fully opaque (Main.qml:946-950): memories `accent`, frequency labels, QTOC-Decode callsigns and the stations of the StyXmtr-Reporter `good`, DX spots `scaleText` (not `text`, which is almost black in the light theme and would vanish on the waterfall, which is always dark).

### 3.5 Other colors

- **MX Creative Console, key images** (`color.consoleKey`, console.cpp:835-923): empty `#000000`, not connected `#303030`, assigned off `#14214d`, on `#e08a2c`, transmitting `#c02020`, text `#ffffff` bold, page number `#c8c8c8`.
- **Console picture in the settings dialog** (`color.settingsConsole`, SettingsDialog.qml:1588-1774): housing `#202024`, housing edge `#3a3a42`, image key `#000000` with edge `#101012`, page key `#2c2c33`, element edge `#4a4a55`, label `#d0d0d8`, muted `#9a9aa6`, large knob `#2a2a30`, knob `#33333b`, roller `#26262c`, well `#232328`.
- **Multimedia beacon, HTML page** (`color.bulletin`, mm_page.cpp:21-30, always light): background `#ffffff`, text `#1b1b1b`, h3 `#1a639b`, separator `#cccccc`; font `15px/1.55 'Segoe UI', system-ui, sans-serif`, plain text `13px/1.4 Consolas, monospace`.
- **Other**: `transparent` (`#00000000`) for the frame of the MM file list (MmBeaconPanel.qml:208).
- **Logo** (`color.logo`): see 8.2.

### 3.6 Typography (`font`)

StyXmtr sets **no font family and no base size**. Qt takes the system font.

| Token | Value | Source |
|---|---|---|
| familyUi | Windows: **Segoe UI 9 pt = 12 px**, line height 16 px (ascent 13) | measured with Qt 6.8.3 |
| familyUi macOS, Linux/Pi | system font | **⚠ unclear**, not measured |
| familyMono | **Consolas**, otherwise `QFontDatabase::systemFont(FixedFont)` | ui_fonts.h:24-28 |
| familyCanvas | `sans-serif` | LinePlot.qml:67, 108 |

Sizes in px, from largest to smallest:

| px | Weight, family, color | Use | Source |
|---|---|---|---|
| 48 | normal, `onScope.text`, opacity 0.25 | „Memory-Receiver MR1 aktiv!“ in the middle of the spectrum while a memory receiver holds the audio (K24; `heldNotePx`, until 19 Dec 2026 24 px, doubled at the author's request) | Main.qml `memoryRxHeldNote` |
| 40 | bold, mono, `frequency` | frequency digits | FrequencyDisplay.qml:10, 36-38 |
| 32 | normal, mono, opacity 0.6 | thousands separator (0.8 × 40) | FrequencyDisplay.qml:40-50 |
| 24 | normal | time in „Clock“ (twice the base size; the date above it at 12 px) | ClockDisplay.qml |
| 24 | normal, mono, `text` (selected: `highlightText` on `highlight`) | entry of the ten-key pad (K12) | FrequencyKeypad.qml |
| 20 | normal, `accent` | title of the start window | Main.qml:160 |
| 16 | normal, `dim` | hint in the empty waterfall | Main.qml:981 |
| 16 | normal, mono, `dim` | „VFO A“/„VFO B“ and „RX“/„TX“ beside the frequency digits (K12) | FrequencyDisplay.qml |
| 13 | bold | section title, collapsible header, page title in the settings window, group headings „Pluto“, „StyXmtr“ and „Radio-Übergreifend“ on Radio (topPadding 16) | Section.qml:55-56, 67-68; SettingsDialog.qml:233-234 |
| 13 | normal | check mark "✓" in CtlCheck | CtlCheck.qml:55 |
| 12 | normal | base size: labels, values, buttons, status bar, section buttons, hints | Fusion; Main.qml:1858ff, 544, 1749; HintRow.qml:40 |
| 12 | bold | PTT, „Instrumente“, subheadings in the settings dialog | Main.qml:1761; Instruments.qml:18; SettingsDialog.qml:388-389, 613 |
| 12 | bold, white | "On Air", „Neue Version“ | Main.qml:1879, 1952 |
| 11 | normal | spot strip, frequency scale, axes | SpotStrip.qml:35; waterfall_item.cpp:631 |
| 11 | bold, `accent` | memory tags in the spot strip | SpotStrip.qml:36, 102-104 |
| 11 | bold, `good` | frequency labels in the spot strip (as delivered "WSJT-X", "FreeDV", "HamDRM", "BC", "EM") | SpotStrip.qml:102-104 |
| 11 | mono | paths, error report | SettingsDialog.qml:2175, 2268 |
| 10 | normal | level scale, peak text, values of the EQ sliders | waterfall_item.cpp:373, 407; AudioPanel.qml:60 |
| 10 | bold | VFO tag | waterfall_item.cpp:595-596 |
| 9 | normal, `textSoft` | band plan strip | Main.qml:904 |

No `pointSize`, no `letterSpacing`, no embedded fonts (no .ttf/.otf in the repository, no `addApplicationFont`). Line height everywhere the Qt default of the font.

### 3.7 Spacing (`space`)

The series in px: **0, 1, 2, 3, 4, 6, 8, 10, 12, 14, 16, 18, 20, 24, 28, 32, 40**. The most frequent values and their roles:

| px | Role |
|---|---|
| 2 | inner spacing of "On Air", margin at the EQ line |
| 4 | content of a section, instruments |
| 6 | **rows of buttons and combo boxes below each other** (sidebar: Band to SQL, VFO block, mute buttons, section buttons; sections: slider rows, memories, voice keyer, recording, S-Plot; since 4 Dec 2026), label to control (slider, combo box, check box, meter), columns of the sidebar (also the AF-Set row), title line at the top, section at the bottom |
| 8 | page left (x), section content left/right, title left, dialog rows |
| 10 | sidebar between groups, status bar margin left/right, start window |
| 12 | main column to sidebar |
| 16 | sidebar right |
| 18 | status bar between entries |
| 24 | control to hint (HintRow) |

Where the code gives nothing, the Qt default of the layouts applies: 5 px. For rows of buttons and combo boxes the spacing has been set explicitly to 6 everywhere since 4 Dec 2026.

`halfGap` (Main.qml:665): `max(0, (PTT height + 2 × 10) / 2 − 2 × 10)` = **2** at a button height of 24 px. With the two gaps of 10 each, that makes 22 px of air between the groups of the sidebar.

### 3.8 Sizes (`size`)

Fusion sizes, measured with `styleguide/tools/fusion_metrics.qml` on Windows 11:

| Element | Size |
|---|---|
| Button | 80 × 24 (minimum width 80), padding 4, icon spacing 6 |
| ToolButton | 20 × 20 background; with 12 px text 83 × 28, padding 6; set to a height of 22 in the status bar |
| ComboBox | 120 × 24, arrow field 20 |
| TextField, SpinBox | 120 × 24 (SpinBox arrow field 20) |
| CheckBox, RadioButton | box 14 × 14, row 28 high |
| TabButton | 21 high, padding 4/2 |
| Slider | 13 high, groove 5, handle 13 × 13 |
| ScrollBar | Fusion 10 (handle 6); StyXmtr doubles it to **20** (Main.qml:714; SettingsDialog.qml:144) |
| Menu row | 28 |
| ToolTip, Popup | padding 6 |
| Label | line height 16 |

StyXmtr sizes (a selection; complete with sources in `size`):

| Token | px | Source |
|---|---|---|
| Window start / minimum | 1280 × 800 / 1140 × 560, with the memory column + 297 (`memoryColumnWidth`) | Main.qml:14-35 |
| Sidebar | 250, right 16 | Main.qml:1420-1428 |
| Memory column (K24) | column 280, 8 on either side | Main.qml `memoryRxColumn` |
| Status bar | 26 high | Main.qml:1843 |
| controlRow | 24 (uniform control row, as high as button and combo box) | Theme.qml:53 |
| Label / slider / value | 128 / 112 / 64 | CtlSlider.qml:21-23 |
| compact slider in the sidebar (AF, MIC) | 56 / 100 / width of "+2500 Hz" | Main.qml:1646, 1661 |
| Combo box | 150 | CtlChoice.qml:17 |
| Meter | name 44, bar 10 high, 12 or 15 boxes, gap 1 | Meter.qml |
| RIT/XIT button | 56 | VfoBlock.qml:197 |
| Tune signal button | all seven equally wide (Sine, Two-tone, Pulsed tone, Noise, Speech noise, and in a fourth column QTOC and Apply offset), fixed: the longest label + 16, at least 96; they do not grow with the window. Next to them the state of the TX offset calibration, centred on the QTOC button and broken into two lines of about half the sentence each (texts under 50 characters stay on one line; a narrow window still wraps), `dim` while it runs, `warn` without a result or with a check deviation above 5 Hz, `good` after a good check. Above the three groups a heading each, bold `dim` like in the Audio area, 6 above: „Tuning-Leistung“ (tuning power) over Tune-PWR, „Testsignale“ (test signals) over Sine, „QO-100 TX-Offset-Kalibration“ over QTOC; that heading spans QTOC and the state line, so it does not widen the column. Under Apply offset the Fusion CheckBox „QTOC-Decode“ (text fixed English, box left-aligned with the buttons); callsigns it reads appear for 5 s as marks in the spot strip, `good` like the FreeDV mark, on the station's dial frequency (VFO), 1500 Hz below the signal centre (above in LSB). The remaining tune time stands right of the signal columns in `bad`. Under the signal columns, left-aligned with Sine and no wider than the three columns (wrapping): before keying „hört, ob die Frequenz frei ist …“ (listening, 2 s like QTOC) in `warn`, and if the channel was busy „Nicht gesendet: …“ with the reason in `warn`, until the next press. The state line right of QTOC (`txCalibrationStatus`) shows before a run, in `dim`, „Vor QTOC die Tune-PWR stark zurücknehmen …“; centred on the QTOC button, at most 3 px above it | TunePanel.qml |
| Frequency field unit | 76 | VfoBlock.qml:118 |
| Section button | 120 (button bar), icon 16 | Main.qml:553-558 |
| Spot row / band plan | 15 / 14 | SpotStrip.qml:20; Main.qml:877 |
| Spectrum + waterfall | 420 (adjustable 200 to 900) | Theme.qml:26; SettingsDialog.qml:299 |
| Splitter | 8 grip area, 2 line | SplitHandle.qml:20-35 |
| Settings window | 760 × 600, at least 560 × 400 (4.6) | SettingsDialog.qml:25-28 |
| Start window | 520 wide | Main.qml:148 |
| Confirmation in the settings window | 520 wide like the start window | SettingsDialog.qml:233 |
| Device choice (audio) | 360 | SettingsDialog.qml:395 |
| Logo on „Über“ | 128 × 112 | SettingsDialog.qml:1977-1982 |

ComboBox: rendered **24 px** (measured, pixel comparison); `controlRow` has also been 24 since 4 Dec 2026.

### 3.9 Radii, lines, opacity (`radius`, `border`, `opacity`)

| Radius | Use |
|---|---|
| 0 | console key image |
| 1 | meter boxes |
| 2 | all Fusion surfaces (button, field, groove, handle), red PTT underlay |
| 3 | "On Air", box of CtlCheck, error report field |
| 4 | beacon text popup, MM file list |
| 5 | status dot 10 × 10 |
| 6 | dialogs, start window, confirmation in the settings window |

Color swatch and gradient bar (K22, K23) have radius 2 like the Fusion surfaces.

Lines: separators 1 px `border`; focus frame 1 px `highlightedOutline`; frame of the confirmation in the settings window 2 px `highlight` (K21); frame of a color swatch 1 px `border`, of the chosen one 2 px `highlight` (K22); band plan edge 0.5 px; vertical EQ line 1 px `border`; console key edge 3 px. No shadows except Fusion's `topShadow` in fields.

| Opacity | Use |
|---|---|
| 0.25 | meter box off; note „Memory-Receiver MRn aktiv!“ in the spectrum (`scopeHeldNote`, K24) |
| 0.5 | meter row without a value, disabled color swatch (K22) |
| 0.55 | EQ sliders with EQ off; elements without effect in the data modes (6.6) |
| 0.6 | thousands separator |
| 0.75 | ScrollBar handle (Fusion); background of the instruments in the spectrum (`scopeInstruments`, alpha of the dark `pane` only, rows and text opaque) |
| 0.8 | splitter line on hover or focus |

### 3.10 Icons (`icon`)

17 section icons, source `src/app/icons/*.svg`, copy in `styleguide/assets/icons/`:

- Grid 24 × 24, `fill="none"`, `stroke="#000"`, `stroke-width="2"`, round caps and joins. Line icons in the style of Feather/Lucide, but drawn for this project.
- Exceptions: `recording.svg` with a filled inner circle, `waterfall.svg` with three lines at `stroke-opacity` 0.9 / 0.6 / 0.35.
- Rendered as PNG 16, 32 (@2x), 48 (@3x), black with alpha only (that way the Pi needs no Qt SVG, CMakeLists.txt:248-249; tool tools/render_icons.qml).
- Shown at **16 × 16**, tinted through `icon.color: palette.buttonText`. One use in `good` instead of `buttonText`: `audio` on the speaker button of the memory receiver that is heard (K24; until 16 Dec 2026 evening as `IconImage` in its title); there it always stands as the only content of the button, in `buttonText` otherwise.

Files: alt_modem, audio, beacon_sync, cw, detail, freedv, hamdrm, memory, mm_beacon, receive, recording, s_plot, transcription, transmit, tune, user, voice_keyer, waterfall. `transcription.svg` (13 Dec 2026): a short sound wave on the left, three lines of text on the right. `user.svg` (18 Dec 2026, for „User-Btn“, K25): a rectangle 19 × 17, radius 2, split by three vertical lines into four columns. `hamdrm.svg` (23 Dec 2026): a picture with a line of hills, below it three short dashes for the segments. `alt_modem.svg` (27 Dec 2026): a staircase of three steps for the stages, on its left an arrow upwards. `cw.svg` (30 Dec 2026): dash, dot, dot in the first line, two lines of text below it.

### 3.11 Motion and timing (`motion`, `tooltipDelayMs`)

- **No animation.** "On Air" is steady as long as the rig transmits (requested by the author, 27 Dec 2026; until then it blinked). An animation redraws the whole window at the full frame rate, just when transmitting needs the CPU.
- ScrollBar: Fusion fades it out in 200 ms after a pause of 450 ms, **but only without overflow**. If the content does not fit into the window, the bar always shows (`policy: AlwaysOn`, Main.qml:713, 1395).
- Timers without animation: peak hold 20 s (PeakHold.qml:14), console element lights up for 700 ms (SettingsDialog.qml:1398-1402), „Kopiert“ (copied) 2 s (SettingsDialog.qml:2291).
- Tooltip delay: 300 ms (warnings, AF Mute, Main.qml:1687), 600 ms (meters, buttons, fields, AF-Set), 800 ms (splitter, RIT/XIT), otherwise the Qt default 0.
- Long press: 800 ms (`mousePressAndHoldInterval`, measured).

---

## 4. Layout system

### 4.1 Main window (layout 1)

Picture: [screenshots/main_dark.png](screenshots/main_dark.png), with all sections open [screenshots/all_dark.png](screenshots/all_dark.png).

```
x=0  8   16                                     969  977 994                   1244 1260 1280
┌────────────────────────────────────────────────────────────────────────────────────────────┐
│    │ Spot strip 40 (8 + button 24 + 8)           │       │ Sidebar 250, y 40        │ 16 │▲ │
│    ├─────────────────────────────────────────────┤       │ Instruments (spacing 4)   │    │█ │
│    │ Spectrum  (share 0.2, splitter 8 px)        │ 8│1│8 │   S S/N PO ALC RF FPGA    │    │█ │
│    │ Waterfall            height 420             │       │   MIC AF Pegel Bake       │    │█ │
│    │ Band plan strip 14 at the bottom            │       │ halfGap                   │    │  │
│    ├─────────────────────────────────────────────┤       │ Band: | Mode: (6 / 6)     │    │  │
│    │ Band start │ Downlink/Uplink 12 px │ Band end│       │ Filter: | NR:             │    │  │
│    │        10 489 800,000 kHz  (40 px)          │       │ Auto notch | HW AGC       │    │  │
│    │ Mode  edges …                 Ref. span     │       │ [SQL choice][slider] (6)  │    │  │
│    ├── 1 px border ──────────────────────────────┤       │ halfGap                   │    │  │
│    │ Title 13 px bold                            │       │ Frequency field [MHz]     │    │  │
│    │ Section content (Memory, voice keyer, …)    │       │ VFO A | A = B …  (6 / 4)  │    │  │
│    │ …                                           │       │ RIT / XIT / Auto-VFO      │    │  │
│    │                                             │       │ halfGap                   │    │  │
│    │                                             │       │ AF-Set 1 | AF-Set 2       │    │  │
│    │                                             │       │ AF · MIC · Mutes          │    │  │
│    │                                             │       │ PWR · VOX                 │    │  │
│    │                                             │       │ halfGap · PTT · halfGap   │    │  │
│    │                                             │       │ Panel-Reihe 1, 2 (2 c.)   │    │▼ │
├────────────────────────────────────────────────────────────────────────────────────────────┤
│10 ● synth: · open 18 frequency 18 [On Air] 18 current 18 beacon …… error 18 [Settings]  10│ 26
└────────────────────────────────────────────────────────────────────────────────────────────┘
```

At a width of 1280 px: the page starts at x 8 (Main.qml:723), the section content at 16 (8 page + 8 section). The sidebar stands at x = 1280 − 20 (ScrollBar) − 16 − 250 = **994** and at the top at y = 40, flush with the top edge of the spectrum (y = 36 until 14 Dec 2026, when the spot strip grew by the 8 px between fold button and band scope; the column follows the real height of the strip, Main.qml `spotStrip.height`). Left of it a vertical line 1 px `border`, like the horizontal lines, with 8 on either side and 8 from the top edge of the window and from the status bar, the distance of the horizontal lines from the left edge of the window (page spacing 8, before 12 without a line; requested by the author, 12 Dec 2026). It is drawn over the visible area and does not scroll with the page; the page keeps a 1 px slot for it (Main.qml `sidebarLine`, `sidebarLineSlot`). The main column ends at 977. Measured and confirmed in a pixel comparison.

**Memory column** (K24, since 16 Dec 2026): a column 280 wide stands at the left edge, at x 8 and 8 from the status bar; its top so that the header „Memory-Receiver“ stands level with the first header of the sidebar (both as high as a button and at the same y; at least 8 from the top edge of the window; requested by the author, 16 Dec 2026 evening, Main.qml `memoryRxColumn` topMargin), then 8, a vertical line 1 px `border` like the one left of the sidebar, 8, and the page. It is the first column of the page and scrolls with it through the vertical scroll bar of the main window, without a scroll bar of its own (requested by the author, 16 Dec 2026 late; before it stood beside the page and its list scrolled by itself); everything else moves 297 px to the right. Its width stays 280. The frequency row (4.4, `frequencyRow.room`) leaves the column's share (280 + 2 × 8 + 1) out of its room, so it wraps as before at the same width of the middle. So that the page keeps its width, the window is 297 px wider while the column is shown (start 1577, minimum 1437; unfolding the column widens a narrower window and moves it left when it would leave the screen). Since 16 Dec 2026 evening the column is always there (before only while a memory receive window was open); folded with its button (K24), column and line are gone, the minimum is 1140 again and the page looks as above.

Grid: there is no column grid. The window is one row of two columns (main column stretching, sidebar fixed at 250) above a fixed status bar; with the memory column shown, three (K24 fixed at 280 on the left). In the sidebar, pairs sit in a grid of two columns of equal width (spacing 6 horizontally, 4 or 2 vertically).

### 4.2 Layout 2

The default on a new installation (since 19 Dec 2026, requested by the author; `applyNewInstallDefaults` writes `ui/layout = 2`, an existing installation keeps its layout, the property default in Theme.qml stays 1). Selectable under Settings > Darstellung (`ui/layout = 2`). When a display opens in area 1 and it, the button bar of area 2 and the 140 px of area 2 do not fit, or an area opens in area 2 and does not fit below its button bar, the window grows by what is missing, at most to the available screen height − 40, moving up if the screen ends; only as a normal window, never shrinking (requested by the author, 11 Dec 2026; Main.qml, `requestFit`/`fitNow`). At the top **area 1** with a button bar (the displays Baken-Sync., Detail, MM beacon, S-Plot; by default at most one, all as high as the largest; without „Nur ein Panel zugleich“ of Panel-Reihe 1 several one below the other, each as high as its content and with its title, `ui/sections/area1` then a comma-separated list), below it **area 2** with its own button bar and its own scroll area (at least 140 high, until 22 Dec 2026 150; Main.qml:3382). Button bars: 1 px line at the top, buttons 120 wide, spacing 6. The section buttons of the sidebar are left out. The bars carry no name: area 1 is **Panel-Reihe 1**, area 2 **Panel-Reihe 2**, terms only for the manual and the settings (requested by the author, 12 Dec 2026). With „Nur ein Panel zugleich“ (Settings > Darstellung, `ui/panelRow2Exclusive`, default off) area 2 behaves like area 1: opening one panel closes the open one; set with several open, the topmost stays (requested by the author, 12 Dec 2026; Main.qml `setPanelShown`). Panel-Reihe 1 has the same tick since 18 Dec 2026 (requested by the author; `ui/panelRow1Exclusive1`/`2`, default off in layout 1 and on in layout 2 as before; a CheckBox „Nur ein Panel zugleich“ beside the label „Panel-Reihe 1“ right above the one of Panel-Reihe 2, each layout its own, also for MIDI and console). Picture: [screenshots/layout2_dark.png](screenshots/layout2_dark.png).

### 4.3 Sections, docking, windows

- No docking, no detachable windows. Sections lie below each other in the main column and are opened and closed with the section buttons. When collapsed, their content stays and is only invisible.
- Windows of their own exist for the settings (since 5 Dec 2026, 4.6) and for **lists that run alongside the main window**: the DX spots, the history and the viewer of the MM beacon, and the text of the transcription (since 13 Dec 2026, 4.7), for the picture of the digital SSTV in large (requested by the author, 23 Dec 2026, 4.8), and for the list of the StyXmtr-Reporter (requested by the author, 1 Jan 2027, 4.6). Nothing else gets a window of its own. The other dialogs are modal `Popup`s in the overlay of the main window (start window, beacon text); choosing files and folders uses the system dialogs (QtQuick.Dialogs).
- A window of its own is a `SideWindow` (SideWindow.qml): an `ApplicationWindow` with the palette of the program, like the settings window (SettingsDialog.qml:32-44), background `window`. A plain `Window` gets the light Fusion palette, its buttons come out light in the dark theme.

### 4.4 Sizing behavior

- Fixed: sidebar 250, status bar 26, height of spectrum + waterfall (setting 200 to 900), control rows 24, button height 24.
- Stretching: main column in width; sliders with `stretch` (down to a minimum width of 36 px); section buttons of the sidebar (two equal columns).
- Everything above the status bar scrolls together. One ScrollBar, 20 wide, its space always reserved; visible as soon as the content does not fit.
- The frequency row has five columns (controls on the left, frequency in the middle, controls on the right). Since 22 Dec 2026 (requested by the author; before side by side) the controls stand one below the other, 4 apart, centred on the frequency: on the left, flush left, „Modus“ and „Kanten“ (or „Span“), labels as wide as the longest and both boxes equally wide; on the right, flush right, „Ref.-Pegel“ and „Umfang“, labels as wide as the longer, slider 70, value 52 right-aligned, rows 24 high like the lists. If the row gets too narrow, the frequency stands alone in a row above and both blocks below it (Main.qml `frequencyRow.narrow`); stacked they need about 250 px less, so that is rare.
- With `shrinkLabel` a label is shortened ("…"), never the value. Compact controls from a label width of 104 px (RigControls.qml:76-82).
- Spectrum and waterfall: the width follows the window; when the width changes, the waterfall recomputes its image once from the stored levels.
- Full screen (a setting): the same content, without a frame. Minimum size 1140 × 560.

### 4.5 Responsive rules

Apart from the wrapping of the frequency row (4.4) and the shortening of labels there are no width breakpoints. The window cannot be dragged smaller than 1140 × 560 (1437 × 560 with the memory column shown, K24). Narrower than 1140 px the detail waterfalls slid under the control column (requested by the author, 13 Dec 2026; until then 900).

### 4.6 Settings window

A window of its own, built like a small main window (requested by the author, 5 Dec 2026): window title „StyXmtr · Einstellungen“ from the system, background `window`, the same palette as the main window, no status bar. Modal to the main window (`Qt.Dialog`, `ApplicationModal`), Esc closes it. Start 760 × 600, at least 560 × 400; size and position are remembered (`ui/settingsWindow`), the first time it opens centered over the main window (SettingsDialog.qml:12-96).

```
x=0  8   16                                           W-36  W-20  W
┌──────────────────────────────────────────────────────────────────┐
│ 8 top                                                            │
│    [Audio][CW-Taste][Darstellung][Konsole][MIDI]…  (120, 6)      │
│    [IO-Steuerung] [Radio] [Schnittstellen]                       │
│    ── 1 px border, 6 below ──────────────────────────────  │     │
│        Title 13 px bold (4 above, one title height below)  │     │
│        Content of the page (hint rows K14) …          16   │ ▲ 20│
│        …                                                   │ █   │
│                                                            │ ▼   │
│    6 gap  [Fehlerbericht] 6 [Registrierung] 6 [Über]  120  20    │
│ 8 bottom                                                         │
└──────────────────────────────────────────────────────────────────┘
```

- A **button bar** like the section buttons (K5 without icon) selects the pages: buttons 120 wide, 12 px, spacing 6, wrapping (`Flow`), left 8 like the page in the main window, top 8. Selected like K2 (`checked`, `highlighted: checked`, not `checkable`; SettingsDialog.qml:161-215).
- Below it a **line and heading** like a section with a title (K13): 1 px line `border` 6 below the bar, the name of the page 13 px bold `text`, 16 from the edge (SettingsDialog.qml:217-236).
- **Margins as in the main window**: content left 16 (page 8 + section 8), right 16 before the scroll bar like the sidebar; the bar (20) lies at the window edge, its space always reserved; with overflow it shows permanently (R15). Bottom 8 (SettingsDialog.qml:101-146). The error report does not scroll and has the same margins.
- Order of the buttons: alphabetical by the label in the selected language (`localeCompare`); in German Audio, CW-Taste, Darstellung, Farbschemata, IO-Steuerung, Konsole, MIDI, Radio, Schnittstellen. „CW-Taste“ (CW key, 6 Dec 2026) is page 10 and „Farbschemata“ (color schemes, 8 Dec 2026) page 11 and „User-Btn“ (18 Dec 2026, until the same evening „User“) page 12, so that the numbers of the others stay; it is built like PTT-Steuerung: bold subheadings, the controls on the left, the explanation on the right (HintRow), sliders as K8, a live row in `warn`, `good` or `dim`. At the top, Fusion RadioButtons in one row (spacing 6, like the color theme) choose the source „Aus“ (off), „ESP32-Keyer“ or „FTDI-Adapter“ (K3); below that only what belongs to the chosen source is shown, and the explanation on the right changes with it. At the very bottom is the part „Im Netz“ (on the network) with the slider „Netzpuffer“ (network buffer, 0 to 500 ms, step 10, K7), for all sources. The page for sound and devices is called „Audio“ (formerly „Ton“, requested by the author, 5 Dec 2026). **„Fehlerbericht“** (error report), **„Registrierung“** (registration) and **„Über“** (about) are not in the bar but at the bottom right of the window in this order, error report left of registration (requested by the author, 5 Dec 2026): buttons 120 wide, 12 px, spacing 6, right 20 like the bar, 6 above and 8 below it, selected like the others (requested by the author, 5 Dec 2026). The numbers of the pages (`currentIndex`) stay the old ones; only the display is sorted. No "close" button: the window closes through its title bar or Esc.

**Page „Darstellung“** (requested by the author, 11 Dec 2026): at the top „Sprache“, below it „Farbdesign“ (ComboBox „Dunkel“, „Hell“, „Wie das System“; until then three RadioButtons; Farbdesign first until 12 Dec 2026), both labels in `text`, all ComboBoxes of the page 200 wide (as „Pegelanzeigen“; „Sprache“ was 220, „Layout“ 360). Then three groups, each under a heading in `text`, bold, 8 px above (order since 17 Dec 2026, requested by the author: Bandscope, Hauptfenster, Bedienspalte; „Hauptfenster“ holds only „Layout“, and „Vollbild“ and „Panel-Reihe 2“ moved to „Bedienspalte“, right below „Trägheit der Pegelanzeigen“ and above „Datum und Uhrzeit“; „Reihenfolge“ is called „Reihenfolge rechte Spalte“, with „Reihenfolge linke Spalte“ above it, seven places each, and „Datum und Uhrzeit“ has no tick any more, see K11e; the text below describes the state before): **„Bandscope“** („Zeilen für DX-Spots“, „Höhe des Bandscope“ with its slider 200 wide like the ComboBoxes and the value in px to its right, „Frequenz am Mauszeiger“, „Statusbereich“ (ComboBox 200 wide, since 21 Dec 2026, until 22 Dec 2026 „Statuszeile“, part of the layout and locked like the boxes above, K26)), **„Bedienspalte“** („Instrumente“, „Pegelanzeigen“, „Trägheit der Pegelanzeigen“; „Instrumente“ as two CheckBoxes, see K11), **„Hauptfenster“** („Layout“ with the values „Layout 1“ and „Layout 2“ only, the explanation in the hint and the manual; right below it „Reihenfolge“: a HintRow with one row per place: the number of the place in `text`, fixed, right-aligned and as wide as „8“, then at 8 px a ComboBox of the group names, 200 wide like the other boxes, so the boxes line up; in layout 1 eight places with „Panel-Reihe 1“ and „Panel-Reihe 2“, in layout 2 six (places fixed and groups to choose since 12 Dec 2026; before one row per group with its name and a box of numbers 60 wide); since 12 Dec 2026, under „Bedienspalte“ until the same day; „Reihenfolge“, „Vollbild“, „Panel-Reihe 2“ and „Betriebsarten im Menü Mode“ belong to the layout chosen, each layout keeps its own (12 Dec 2026, said in the hint next to „Vollbild“); „Vollbild“ as a label above the CheckBox „StyXmtr startet mit Vollbild“, a start setting only (since 14 Dec 2026, requested by the author: F11, Esc and Exit switch full screen for the running session and leave the tick alone, `Theme.sessionFullScreen1/2`; until then „F11 zum Umschalten“, which mirrored and stored the current state; until 11 Dec 2026 one CheckBox „Vollbild (F11 schaltet um, Exit unten rechts beendet)“; Esc leaves full screen too); „Betriebsarten im Menü Mode“ with its label in `text`). At the very bottom of the page, below „Betriebsarten im Menü Mode“ and „Mode Follow Bandplan“ (K16) (requested by the author, 17 Dec 2026): „Anzahl der Memory-Receiver“ (ComboBox 1 … 8, 120 wide like „Zeilen für DX-Spots“, default 8, `ui/memoryReceivers`) (until 18 Dec 2026 below it „Aufbau der Memory-Receiver“, „MR oben“ / „Eine Tastenreihe“, `ui/memoryRxLayout`; since then only one row of buttons), its label in `text`, with its explanation on the right (HintRow, K24). Below it „Virtuelles Audiokabel“ (requested by the author, 30 Dec 2026): one row per receiver shown, „MR1“ … in `text`, at 8 px a ComboBox that fills the left column of the HintRow, with „kein Kabel“ first and then the sound cards; a chosen card that is not plugged in stays in the list. Kept in `audio/memory_rx_output1` … `8`, not part of a layout and never locked; a receiver no longer shown keeps its choice. Below it „TCI-Server“ (requested by the author, 30 Dec 2026): one row per receiver shown, a CheckBox „MR1“ …, at 8 px „Port“ in `dim` and at 8 px the port field 120 wide, both as for the TCI server on page Schnittstellen; when a port is taken, the explanation becomes the error in `warn`. Kept in `tci/memory_rx1_enabled`, `tci/memory_rx1_port` … `8` (default 50011 … 50018, off), not part of a layout and never locked. The other labels stay `dim`.

- **Confirmation for an open input** (7 Dec 2026): if the field with the focus holds a typed, valid input that neither Enter nor a change of focus has applied, the window does not close but shows the confirmation (K21). Without an open input it closes as before, without asking. This is recognized for every field in general through the focus (`textEdited` since the focus, text different from when the focus arrived, `acceptableInput`); excluded are fields that a button of their own applies (`appliedByButton`: addresses and keys of the connection, template names, registration key). SettingsDialog.qml:96-134.
- **Named layouts** (requested by the author, 18 Dec 2026; Theme.qml „Named layouts“, SettingsDialog `layoutRow`): the box „Layout“ under „Hauptfenster“ lists first the three standard layouts „Layout StyXmtr Def#1“, „Layout StyXmtr Def#2“ and „Layout StyXmtr Def#3“, then the operator's own layouts in the order saved. Below it, as with the presets of the equalizer (AudioPanel, `eqPresetRow`), one row: a TextField 200 wide („Name des Layouts“, `layoutNameField`), „Speichern“ and „Löschen“ (spacing 6). A layout holds every value of the page except „Sprache“, „Farbdesign“, the settings under „Feinansicht“ and the three controls under „Memory-Receiver“ (they stay global; the number of memory receivers belongs to the layout), plus the columns of „User-Btn“ (page „User-Btn“). The standard layouts (since 19 Dec 2026; before, „Layout 1“ and „Layout 2“, frozen per installation from the values at the first start in `ui/layoutBases`) are the author's three layouts of that evening with fixed values in the program (`Theme.standardLayouts`), the same on every installation: Def#1 is layout 1, Def#2 and Def#3 layout 2. They cannot be overwritten or deleted, whatever the case of the name; to change one, the operator saves a copy under a new name. Every start applies the standard layout in effect with its fixed values, and the other form's per-form values from its standard layout (Def#1 or Def#2). While one of them is in effect, every control of the page below „Layout“ and the boxes of the page „User-Btn“ are `enabled: false` (Theme.layoutLocked), and the HintRow shows in `warn` „Grundform, nicht änderbar. Zum Ändern unter neuem Namen speichern.“ A tap on one of the locked controls (pages „Darstellung“ and „User-Btn“; a TapHandler `LayoutLockTap` in each page that only sees taps no enabled control took) opens the note `layoutLockNote`, built like K21 (520 wide, `popup`, frame 2 px `highlight`, radius 6, title bar 28 `shadow` with „Standard-Layout“): „„%1“ ist ein Standard-Layout und lässt sich nicht ändern. …“, buttons „Kopie anlegen“ (`highlighted`; switches to „Darstellung“, scrolls to `layoutNameField` and focuses it) and „Abbrechen“; Esc closes it. „Speichern“, disabled only for want of a name, does not count (requested by the author, 20 Dec 2026). „Speichern“ stores what is set under the name (an own one of the same name is overwritten) and switches to it; an own layout keeps every change at once (`ui/ownLayouts`, JSON). „Löschen“ only for an own one; then the standard layout of its form takes over (Def#1 or Def#2). The box is `appliedByButton` and does not count for the confirmation on closing. The layout in effect at exit applies at the next start (`ui/layoutName`); an own one that is gone, or none (an installation from before 19 Dec 2026), falls back to the standard layout of the form; a new installation starts in layout 2, that is Def#2. Own layouts named like a standard one are dropped at the start.
- **Page „User-Btn“** (requested by the author, 18 Dec 2026): page 12, the name „User-Btn“ in every language like the button (button and page title, until the same evening „User“). A bold subheading „Bereich User-Btn“ (`text`), then a HintRow „Anzahl der Spalten“ with a ComboBox 1 … 5, 200 wide (`userColumnCountBox`, since 18 Dec 2026), then a HintRow: on the left the label „Spalten“ (`dim`) and as many rows „1“ … „5“ as columns, each a number in `text`, spacing 8, and a ComboBox 200 wide (`userColumnBox_1` …) with „–“ and the groups of the columns as on the page Darstellung (Theme.userChoices: the same list without „Memory-Receiver“, but with „Memory-Receiver MR1“ … for each receiver shown); the hint on the right. A choice takes effect at once; the same group may be chosen for several columns (Theme.setUserColumn). Since 21 Dec 2026 (requested by the author): below „Anzahl der Spalten“ a HintRow „Breite“ (`dim`) with the CheckBox „Bedienelemente behalten ihre Standardbreite“ (`userFixedWidthBox`, K25), then for each column a HintRow with the label „Spalte 1“ … (`dim`) and three rows built like „Reihenfolge linke Spalte“ (number in `text`, right-aligned, as wide as „8“, at 8 px a ComboBox 200 wide; `userColumnBox_<n>` for place 1, `userColumnBox_<n>_2`, `_3`); hint and lock warning on the first column only. Within a column every group stands once, choosing one already there swaps the two places, as in the columns under Darstellung (Theme.setUserPlace). Each layout its own (`ui/userColumns1`, `ui/userColumns2`, five columns separated by „,“, the places of a column by „+“, empty places at the end left out; a hidden column keeps its groups), empty = the default Empfang, Transmit, Audio (since 19 Dec 2026, requested by the author; for a while Instrumente, VFO, Empfang, Transmit, then Empfang, –, Transmit, –, Audio).
- **Page „Frequenzlabels“** (frequency labels, requested by the author, 23 Dec 2026): page 13, sorted into the bar like the others. At the top one explanation in `dim`, 12 px, wrapping. Below it a table, at most 900 wide, columns 8 apart, rows 8 apart: headings 12 px `dim` „Anzeige“ (54 wide), „Frequenz (kHz)“ (96), „Mode“ (80), „Filter“ (66), „NR“ (84), „Marke“ (80) and „Beschreibung“ (the rest); per row a CheckBox, the TextField of the frequency (right-aligned), three ComboBoxes for mode, filter and NR with „–“ (stays as it is) first, two TextFields and a Button „Löschen“. With a data mode in the row, filter and NR are disabled, because the rig manages them. In a window too narrow for 680 the page scrolls sideways. At the bottom the Buttons „Hinzufügen“ (a row with the frequency of the VFO, the focus goes to its flag) and „Standardwerte“ (the five rows as delivered come back, own rows stay), spacing 6. Ticks and lists take effect at once, fields with Enter or on leaving. As delivered: 10489540 WSJT-X and 10489630 HamDRM with USB-D, 10489640 FreeDV with RADE2, 10489855 BC and 10489860 EM with USB, FIL 1 and OM-LSA. One table for every layout (Theme.specialFrequencies). No new color, size or component.
- **Page „StyXmtr-Reporter“** (requested by the author, 1 Jan 2027; concept KONZEPT_StyXmtr_Reporter.md, R2): page 14, the same name in every language, sorted into the bar like the others. One HintRow: on the left the CheckBox „Empfangsfrequenz melden“ (`reporterEnabled`, off by default) and below it one status line, 12 px, wrapping, `dim`, in `warn` when the operator or the server has to do something. On the right what it does and what becomes public; without a callsign, in `warn`, the way to the callsign field, and the CheckBox is disabled. The first time it is ticked, a Popup built like K21 (`reporterNote`, 520 wide, title „Empfangsfrequenz veröffentlichen?“, buttons „Einschalten“, highlighted, and „Abbrechen“) says that callsign, frequency and mode become public; until „Einschalten“ the CheckBox stays empty and nothing is sent. Errors only change the status line, never a popup. Below it a HintRow with the Button „Liste anzeigen“ (`reporterShowList`): the settings are modal, so it closes them (with the usual question, K21, if something is pending) and then opens the window. Below that a HintRow with the CheckBox „StyXmtr-Reporter-Label anzeigen“ (`reporterLabels`, off by default) and „Meldungen der letzten“ over a ComboBox 200 wide (`reporterSpan`), the same value as in the window.
- **Window „StyXmtr-Reporter“** (requested by the author, 1 Jan 2027; ReporterWindow.qml), a SideWindow, 560 × 480, at least 480 × 240, margin 10, spacing 6, built like the DX spots and the transcription. At the top „Meldungen der letzten“ in `dim` and a ComboBox 120 wide (5, 10, 15, 30, 60 min, default 15). Headings in `dim`: Datum, UTC, kHz (right-aligned, as wide as „10 489 999,999“), Rufzeichen (takes the rest), Modus (70), 10 apart; a click on Datum, kHz, Rufzeichen or Modus sorts, a second click turns the order, „▴“ or „▾“ behind the name shows it; the start is the newest at the top. Rows 20 high, numbers mono, the callsign bold, the own one in `accent`. A double-click on a row takes frequency and mode like a frequency label; it is off while transmitting and without a radio. Empty: „In dieser Zeit hat niemand gemeldet.“ centred in `dim`. At the bottom one line with the server's time of the list and the number of stations in `dim`, in `warn` without a usable answer; the old rows then stay until they are too old. ScrollBar 20 wide, always visible on overflow (R15). The list is only fetched while the window is open. Size and place in `ui/reporterWindow`, the time span in `reporter/minutes`; whether the window was open is not remembered.
- **Page „Farbschemata“** (color schemes, requested by the author, 8 Dec 2026; concept KONZEPT_StyXmtr_Farbschemata.md, F3): page 11, sorted into the bar like the others. Built like the other pages: bold subheadings, controls on the left, explanation on the right (HintRow). At the top „Schema“: a combo box 220 wide with the built-in and the own schemes (as in „Colors“, 3.4), next to it the buttons „Neu“ (new, a copy of the shown scheme), „Löschen“ (delete), „Importieren…“ and „Exportieren…“ (system file dialog). Deleting asks inside the page: a row in `warn` with the question and the buttons „Löschen“ and „Abbrechen“. Below that „Bearbeiten“ (edit): fields „Name“ and „Autor“ (author, 220 wide), the gradient bar (K23) as wide as the left column, under it the color swatches (K22) in a row, spacing 6, wrapping; a click chooses a swatch and opens the system color dialog (`ColorDialog`, QtQuick.Dialogs). „Farbe einfügen“ (insert color) adds a color behind the chosen one (the middle between it and the next), „Farbe entfernen“ (remove color) takes the chosen one away; 2 to 16 colors. „Spektrum“ (spectrum): one swatch for the spectrum trace (until 9 Dec 2026 labelled „Kurve“). Under it „Fläche“ (area): a combo box 220 wide with „Verlauf“ (gradient, the built-in schemes), „Gleichmäßig“ (even, alpha 0.45) and „Nur Linie“ (line only); part of the scheme like the colours (`"fill"` in the file, missing means gradient), shown at once in the preview, locked for built-in schemes; applies to band scope and detail view. At the bottom „Speichern“ (save, `highlighted` while there are changes) and „Verwerfen“ (discard). Errors (name empty, taken, file not written) stand under the buttons in `warn`, „Gespeichert.“ (saved) in `dim`. The built-in schemes cannot be changed: name, author, swatches and „Speichern“ are disabled, the hint says to make a copy with „Neu“. A new name with „Speichern“ renames the scheme. As long as the page has unsaved changes, all displays show them (live preview, 3.4), and closing the window asks (K21) with the sentence that the scheme is not saved yet; „Übernehmen“ saves it, „Verwerfen“ goes back to the saved state. If saving fails, the window stays open and the page shows the error. Leaving the page keeps the changes and the preview until saving, discarding or closing the window. SettingsDialog.qml, ColorSchemeEditor.qml.
- **Confirmation for changed check boxes and combo boxes** (requested by the author, 7 Dec 2026): check boxes (CheckBox) and combo boxes (ComboBox) still take effect at once. If one of them has changed since the window was opened and is not back at its old value, the window also asks when closing (K21). This is recognized in general: when it opens, the window remembers the state of every choice and connects to `toggled` or `activated` of every check box and combo box; excluded are combo boxes that only a button next to them applies (`appliedByButton`: templates of MIDI and console, MIDI function). Radio buttons (RadioButton) do not count. SettingsDialog.qml:136-227.
- **Key feedback** (requested by the author, 18 Dec 2026): „Übernehmen“ next to the key field always answers in a line below it, wrapping. A wrong key gives the reason in `warn` and stays in the field. An accepted key empties the field and says „Schlüssel angenommen. Registriert für <callsign> (<holder>).“ in `good`, also when the page otherwise would not change. In the start window the same sentence in `good` replaces the key row, and the window stays open until „Weiter“, instead of vanishing at once. SettingsDialog.qml `settingsKeyResult`, Main.qml `startKeyAccepted`.
- **Page „Registrierung“, support** (requested by the author, 16 Dec 2026): below the button „Registrieren (Website)“ a bold subheading „Unterstützung“ (`text`, topPadding 8 like the other subheadings), one sentence in `text`, wrapping, a row of two Buttons „Kaffee spendieren (Ko-fi)“ and „Über PayPal unterstützen“ (spacing 6), and below them both addresses in plain text in `dim`, so one sees where a click leads. The addresses are fixed in the dialog (`supportUrls`); they open in the system's browser.
- **Page „IO-Steuerung“, table of the USB relays** (requested by the author, 26 Dec 2026; named „PTT-Steuerung“ until the same evening; until the same day a section each for CH340 and TINY45, only one module at a time): under the bold heading „USB-Relais (CH340, TINY45)“ the explanation in `dim` and the warning in `warn`, 12 px, wrapping, at most 900 wide, above the table as on the page „Frequenzlabels“. The table: columns 8 apart, rows 8 apart, headings 12 px `dim` „Aktiv“ (44 wide), „Typ“ (54), „Anschluss“ (110), „Anzahl“ (64), „Relais“ (40), „Ereignis“ (104) and „Verzögerung (ms)“ (110), then a Button „Prüfen“ (80) without a heading. One row per relay; tick, kind, port, count and button stand in the module's first row. Kind and port in `text`; the port of a module that is in use but not plugged in reads „COM7 fehlt“ in `warn`, a board without a readable serial „nicht lesbar“, its controls disabled. „Anzahl“ is disabled for a TINY45, which reports it. The rows are the modules found plus those in use, CH340 first, by port; they change only when the page opens or with „Suchen“, so no row vanishes under the mouse. Without any module the line „Kein USB-Relais gefunden. Steckt es?“ in `dim`. Below the table the result of the last test, beginning with the port, in `text` or `warn`, then a row, spacing 6: Button „Suchen“, 10 px further a TextField 200 wide (placeholder „Andere Schnittstelle“, `appliedByButton`) and the Button „Hinzufügen“. In a window too narrow for the table the page scrolls sideways. The box „Ereignis“ offers `PTT`, `CONNECT` and `GPO 1` to `GPO 8` (K28), the same words in every language. RelayTable.qml; no new color, size or component.
- **Page „Radio“ („TRX-Steuerung“ until 31 Dec 2026), radio selector** (requested by the author, 30 Dec 2026; until then three RadioButtons with their address fields): at the top, right below the page title, a HintRow with a ComboBox as wide as `leftWidth` (the radios, the simulated transponder first) and below it the Buttons „Neu“, „Kopie“ and „Löschen“ (spacing 6, applied at once, without a question). For the simulated transponder „Kopie“ and „Löschen“ are disabled and nothing else follows. For every other radio a second HintRow holds a two-column grid (labels `dim`, 108 wide, gap 5, fields fill the rest of `leftWidth`, rows 6 apart): „Bezeichnung“ (the placeholder is the suggested name, model and address), „Modell“, „Art“, „Frequenzbereich“ (two TextFields 80 wide, right-aligned, „bis“ between them, „MHz“ behind), „Anschlussart“, „Adresse“ and, only for a StyXmtr-Bridge, „Schlüssel“ and „Gerät“. While connected, everything but name and model is disabled and the hint says so in `warn`. A field takes its value over with Enter or on leaving it. Switching the radio is not a change the window asks about on closing. ConnectionPanel.qml; no new color, size or component.
- **Page „Radio“, three groups** (17 Dec 2026, the third since 31 Dec 2026, both requested by the author): below the connection and its button „Verbinden“/„Trennen“ the group heading „Pluto“, then everything StyXmtr sets in the device itself, in this order: Taktkorrektur, Abtastrate, Höchstleistung, 2R2T-Modus, Empfang kalibrieren, Sendepuffer. Then the group heading „StyXmtr“: Bänder und Konverter (LNB and TX converter of QO-100 can be entered, the other fields are disabled), Offset-Kompensation, Bakenkorrektur, Pegel ohne Bake. Every radio keeps its own values of these two groups. At the end the group heading „Radio-Übergreifend“ (`allRadiosGroupHeading`) with what is the same for every radio: Leistungsschwache Rechner, Rufzeichen, PTT-Timer, FM-Hub, FreeDV. „Leistungsschwache Rechner“ is one HintRow: a Button „Preset“ (K1, the same word in every language, `lowLoadPreset`) and its explanation. It sets the least load in one go (`Radio::applyLowLoadPreset`): sample rate 0,768 MS/s, TX buffer 500 ms, scope resolution coarse, QTOC-Decode, transcription (its window closes), CW decoder (since 31 Dec 2026), HamDRM, ALT-Modem and Mic NR (since 27 Dec 2026, in the current AF set) off, every memory receiver off but kept; one reconnect. The mode is left alone; the explanation only says that RADE needs extra computing power. Group headings 13 px bold `text`, topPadding 16, above the 12 px subheadings. **Left column of a HintRow**: nothing in it may be wider than `leftWidth` (380), else it pushes the explanation to the right. Long state lines wrap at `leftWidth` (Taktkorrektur); the fields of the radio end there too (label 108 + gap 5 + field 267), as do the fields under Schnittstellen > „Rig für LogRunner freigeben“ (grid limited to `leftWidth`, fields fill the rest).

### 4.7 Transcription (panel and window)

Experimental, only for QO-100 (KONZEPT_StyXmtr_Transkription.md in the LogRunner folder of the author).

**Panel** in panel row 2, button `Transcription`, title „Transkription“; sorted by the button text between `Recording` and `Transmit`; in layout 1 a section with a title like Recording (TranscriptionPanel.qml). Three rows, 6 apart, and while a model is asked for or loaded one more above the hint:

- `Transcription` (120 wide, K1): on starts the recognition and opens the window, off ends both. Selected while it runs (`highlighted`, R4); the text stays the same so the width does not change. Then the choices „Modell“ (`Small`, `Turbo`; 100 wide, label as wide as its text), „Sprache“ (`Auto`, `German`, `English` … ; 120 wide) and „Übersetzen“ (`Off`, `German`, `English`; 100 wide), values in English (7.2). Default Turbo; language Auto; translation Off.
- **Not on the Raspberry Pi** (since 13 Dec 2026, decided by the author: Small reached RTF 0.8 to 1.2 there and the Pi throttled, Turbo 4.3): `transcriber.supported` is false on Linux ARM64, the panel shows only the label `transcriptionUnsupported` in `dim`, wrapping, „Auf dem Raspberry Pi gibt es Transcription nicht. …“; buttons, choices, status and hint are hidden.
- `Save text` (120 wide, selected while on) and, 12 apart, the CheckBox `Own TX` (like QTOC-Decode: Fusion, text right of the box, leftPadding 0; a button selected while on until 13 Dec 2026), with the tooltip „Eigene Sendung mitschreiben (nur QO-100)“ after 600 ms, since 13 Dec 2026, off by default; next to them the state in `dim`: „Modell wird geladen …“, „läuft  ·  0,65 × Echtzeit  ·  Sprache: German  ·  file name“; when a translation fails, „Übersetzung: kein Modell fuer it > de“ before the file name. Errors (model missing, library missing) and „kommt nicht nach“ in `warn`, in the panel instead of the status bar, because only this panel can act on them. A failed download: „Laden fehlgeschlagen: …“ in `warn`. While off the state stays empty (until 13 Dec 2026 „Aus“).
- **Question before a download** (decision 7 of the concept): if the chosen model is missing, `Transcription` does not start but shows a row with the question in `text`, wrapping (size in MB, hosts, folder, „Danach läuft alles ohne Internet.“), right of it `Download` (`highlighted`) and `Cancel`, K1, 90 wide, aligned to the top, 12 apart. Choosing a translation whose models are missing asks the same way; choosing `Off` takes the question away. While loading the row shows a `ProgressBar` (Fusion, full width), „%1 von %2 MB“ in `dim` and `Cancel` (90 wide). After the model has loaded, the window opens. Files go to `<name>.part` and get their name only with the right size and SHA-256 (app/model_download.h).
- The hint „Experimentelle Funktion …“ (since T5 also: nothing goes onto the internet except the one-time download of the models) in `dim`, always there, wrapping over the full width.

**Window** „Transkription“, 820 × 560, at least 480 × 240, margin 10, spacing 6 (TranscriptionWindow.qml). One window for the whole program, whichever panel opens it; closing it switches the transcription off. Columns UTC (mono, 40), kHz (mono, right-aligned, as wide as „10.489.999,9“), „Sprache“ (code in capitals, `dim`, 50; a line of the own transmission with `Own TX` reads „TX DE“, in the text file and the clipboard too), „Text“ (`text`, wrapping, callsigns and locators bold). A translation stands in the row below in `dim`, its language code in the column „Sprache“, the text in the column „Text“, callsigns bold there too; text and translation 4 apart like the rows. The newest line at the bottom; the list follows it unless scrolled up. A change of frequency by more than 1 kHz gets a line of its own: 1 px `border`, the new frequency in `dim`, 6 above. Empty: „Noch nichts erkannt.“ centred in `dim`. At the bottom „%1 Durchgänge“ in `dim`, `Copy` (shows `Copied` for 2 s, 6.6) and `Clear`, 90 wide, 8 apart. ScrollBar 20 wide, always visible on overflow (R15). Size and place in `ui/transcriptionWindow`.

### 4.8 HamDRM (panel and window)

Digital SSTV (KONZEPT_StyXmtr_HAMDRM.md in the LogRunner folder of the author). The layout is the author's (23 Dec 2026, in three columns since 24 Dec 2026).

**Panel** in panel row 2, button and title `HamDRM` in every language; in layout 1 a section with a title like Recording (FileModemPanel.qml, shared with the ALT-Modem, 4.9; what belongs to HamDRM alone is in HamDrmPanel.qml). Three columns side by side, 12 apart, aligned to the top, rows 6 apart. The first is 150 wide, the other two 327 each, whatever the width of the window (until 23 Dec 2026 they shared the rest evenly); to their right the messages. Only on a screen too small for the page next to the memory column they give way, down to their buttons. Every column has a heading in 11 px `dim`:

1. „Senden mit“: six choices, label 56, box 84 wide: `Mode` (`A`, `B`, `E`), `QAM` (4, 16, 64), `Width` (2.3, 2.5 kHz), `RS` (`off`, `RS1` to `RS4`), `Size` (320, 480, 640, 800, 854, 960, 1024, 1280 px, the longer side) and `Quality` (`Low`, `Normal`, `High`). They count for sending only, the receiver recognises all of it by itself. From the factory A, 4-QAM, RS1. Pictures of fewer than 45 segments go out without RS whatever is chosen; the tooltip of `RS` says so, the duration shown is the real one. Below them, on QO-100 only, the recommendation (since 23 Dec 2026), 12 px, wrapping within the 150, without gaps between its lines: „S/N 9,8 dB, 23:14 UTC“ in `dim`, „Empfohlen: A, 4-QAM, RS1“ in `text`, „Für 16-QAM fehlen 4,2 dB.“ in `dim` or „Signal schwach. Mehr Leistung hilft, aber unter der Bake bleiben.“ in `warn`, 6 below `Apply` (90 wide), which sets mode, QAM and RS. If all three are set so already, „Einstellung passt.“ in `good` and no button. Nothing changes without the click. It comes from the median S/N of the last monitored own transmission, with 3 dB in reserve: below 8 dB 4-QAM RS2, from 8 dB 4-QAM RS1, from 14 dB 16-QAM RS1, from 19 dB 64-QAM RS1, always mode A. Before the first one, and after a change of power or band, only „Für eine Empfehlung einmal mit „Eigene Sendung mitlesen“ senden.“ in `dim`.
2. „Zum Senden“: between heading and list `Add …` and `Remove` (90 wide); `Remove` takes the marked entry off the list and leaves the file. Then the list of pictures and files (`txt`, `adi`, `csv`, `gpx`, `pdf`; „Bilder zum Senden“ until 23 Dec 2026) (frame like the file list of the MM beacon, radius 4, 148 high like the picture in column 3, rows 46, so three fill it), in every row a tick, the preview picture and 6 further right the name in up to two lines; a click on picture or name marks the row (`highlight`, `highlightText`). The preview (since 23 Dec 2026, both lists) is a frame 60 × 40, 1 px `border`, radius 2, with the picture as large as fits; for a file, an unreadable picture and while it is being read the extension in 11 px `dim` („PDF“). A tick never scrolls the list. Directly below it `Send` with the duration of all ticked entries in the button, „Send · 1:34 min“ (as wide as the list, 327): while sending it is selected and reads `Stop`; disabled as long as something is missing. If the data mode is missing, the line below names it and „Mode Follow Bandplan“ (K16); `Send` never changes the mode (until 2 Jan 2027 a button next to it did, then for a day `Send` and the open panel). Below `Send` the tick `REQ Ack Auto` (CtlCheck, in every language, off after every start and when the panel closes, never remembered): then requested segments go out again without a click after 10 s of silence, three times per picture at most; the line of state counts down „sendet Segmente nach in 7 s“ and `Send` reads `Stop`. To its right, 12 further, the choice `Repeat` (CtlChoice, label as wide as its text, in every language, box 90 wide): „Aus“ (from the factory) or the interval of 1 to 60 min, remembered; with „Aus“ an entry loses its tick in the list as soon as it has gone out. Below both the tick „Eigene Sendung mitlesen“ (off from the factory, remembered), to its right, 12 further, the tick „Selbsttest“ (since 29 Dec 2026, CtlCheck, off after every start and when the panel closes, never remembered). Only while another station asks for segments of a picture sent from here: `Resend` (90 wide), and below it in 12 px `text` „DL1EGL fordert 5 von 74 Segmenten an: foto.jpg, 0:21 min“; several stations are named together and served by one repetition. Below it in 12 px one line of state: „wird vorbereitet“ in `dim`, while sending in `good` (nothing for a picture or file since 31 Dec 2026, requested by the author: its time stands next to the bar) „fordert Segmente an, noch 0:12 min“, „sendet Segmente nach, noch 0:21 min“, between two pictures or rounds „nächste Sendung in 0:02 min“; and only when needed one line in `warn`: why it cannot send, longer than the PTT timer, an unreadable picture, ALC acting, outside the digital range of QO-100.
3. „Aktuelles Bild“: between heading and picture `Folder` and `Large` (90 wide each). `Folder` switches the frame between the picture and the list of what has been received (selected while the list shows, off after every start; the heading then reads „Empfangen“); `Large` opens the window. So the list in column 2 and this frame begin and end level. The list, newest first, rows as in column 2: the preview, 6 further right time in UTC, below it the callsign and for a file the extension in capitals („PDF“), 12 px, down to 11 px where the font is wider (Linux); a click shows the picture and leaves the list. A double-click on the picture opens the folder of what is shown. A file is never opened: the frame says „Eine Datei, kein Bild. Ein Doppelklick öffnet ihren Ordner.“, while it arrives „Eine Datei kommt an.“. Below the frame (K27) `Receive` (90 wide, selected while it runs) and next to it `REQ Missing` (as wide as its text, at least 90), enabled when segments of any picture are missing, nothing is arriving and the station can send. If several pictures have gaps (since 1 Jan 2027), one click asks for them one after the other, each once, with the countdown of `REQ Auto` in between; changing frequency or mode, closing the panel or `Stop` ends it. To the right of the button, 6 further, in 12 px `dim` „2 mit Lücken“, as soon as pictures other than the one shown are open. Below it the tick `REQ Auto` (CtlCheck, in every language, off after every start, never remembered): then the missing segments are asked for without a click, 5 to 8 s after the transmission has ended, one picture after the other, twice per picture at most. During this countdown column 2 says „fordert Segmente an in 7 s“ and its `Send` reads `Stop`. Without the tick nothing is ever requested without a click; the same holds for sending segments again (column 2). Below the tick, only when there is something to say, one line in `warn`: not saved, neither picture nor permitted file, computer too slow. In the frame itself (since 24 Dec 2026), at its right edge, the segments as a vertical bar (K27), 12 wide and as high as the frame within its margin; to its left, 6 apart, between picture and bar, 120 wide and 6 from the picture, in 12 px what is known of the signal, one line each: the state „sucht“ or „empfängt“ (`good`), then in `dim` callsign, name of the file, „47 von 65 Segmenten“, mode and QAM, S/N, bandwidth and offset. While the list shows, both are hidden with the picture. If the frame is narrower than 300, the texts stand below the tick instead, mode to offset in one line separated by „ · “.

**Receive from the start** (since 31 Dec 2026, requested by the author): in the ALT-Modem and in HamDRM `Receive` is on after the first start and keeps the choice of the user (`altmodem/receive`, `hamdrm/receive`); the button „Preset“ under „Leistungsschwache Rechner“ switches it off, also for the next start.

**Progress of a transmission** (since 31 Dec 2026, requested by the author, ALT-Modem first, HamDRM the same day): while sending, the frame of the list to send looks like that of the reception: at its right edge the strip of K27, 12 wide, vertical, 32 boxes, full (`tx`, red as for everything that transmits, R6) at the start and running empty from the top down (`border`); to its left, 6 apart, 120 wide, in 12 px one line each „zu senden 33,1 kB“ (`dim`), „gesendet 12,4 kB“ (`tx`), „Dauer 1:34 min“ and „noch 0:59 min“ (`dim`). Below 1000 bytes, as with a message, the amounts read „48 Byte“. They count for the transmission on the air, what is sent follows the time. The list gives way for that long. If the frame is narrower than 300, the texts stand below the line of state instead.

**Own transmission** (since 23 Dec 2026): with „Eigene Sendung mitlesen“ and `Receive` on, column 3 shows on QO-100 what comes back from the satellite while a picture, file or message goes out. The state reads „wartet auf die eigene Sendung“ (`dim`), then „liest die eigene Sendung mit“ (`good`); the line below the strip begins with „Eigene Sendung“ instead of a callsign; without a picture „Eigene Datei oder Nachricht, kein Bild.“. The result stays until another station is heard. It is never stored nor listed. If a picture with gaps was there before, it comes back at once. Requests for segments are not monitored.

**Self test** (since 29 Dec 2026, ALT-Modem and HamDRM): with „Selbsttest“ and `Receive` on, an own picture over QO-100 counts as that of another station, and a piece of it is lost on purpose while receiving, so that `REQ Missing`, `REQ Auto`, `Resend` and `REQ Ack Auto` can be tried alone. Column 3 looks as during reception; the state reads „liest die eigene Sendung mit“ and the source „Eigene Sendung“. While the own request goes out, the picture stays. The pictures of one series belong together, so each keeps its gap until it is asked for. An own message stands in the list twice, as `TX` and with the own callsign as received; it has no hole. Nothing is stored nor listed. Another station ends the test and takes over the display.

**Messages** (since 23 Dec 2026, FileModemMessages.qml) stand to the right of the picture (since 24 Dec 2026), 12 from its frame like the frames of columns 2 and 3 from each other, at least 270 and at most 666 wide (two columns and their gap), rows 6 apart: the heading „Nachrichten“ in 11 px `dim`, level with those of the columns, then a frame like the lists (radius 4, inner margin 4) level with the list to send and the picture and as high (148; the row of the buttons stays free above it), newest message first. If that does not fit (panel narrower than about 1110), they stand below the three columns over the full width, 12 apart from them, the frame three lines of 12 px text high. With more lines the scroll bar stays visible, and every new message scrolls the list back to the top, also after scrolling by hand. Each entry: time in UTC and callsign in 12 px `dim`, 12 further right the text in 12 px `text`, wrapping; time and callsign take the width of the longest in the list (at most 60 % of it, then cut off with „…“), so that the texts stand below each other (since 2 Jan 2027); beside the picture and narrower than 420 the text stands below time and callsign. An own message carries the own callsign (until 2 Jan 2027 `TX`) and is `dim` as a whole. Empty: „Noch keine Nachrichten.“ centred in `dim`. Below it a TextField that stretches (at most 200 characters, placeholder „Nachricht, höchstens 200 Zeichen“), the duration in 12 px `dim` as soon as there is a text („Sendedauer 0:22 min“), and `Send` (90 wide; narrower than 420 duration and `Send` stand in a row of their own below the field, `Send` on the right), disabled without a text or while the station cannot send. Enter sends, too (since 29 Dec 2026), but only if nothing was heard on the frequency for 3 s: no signal of the modem, and S/N below 3 dB. Otherwise the text stays and below the row, over the full width, stands in 12 px `warn` „Nicht gesendet, die Frequenz war belegt. Noch einmal Enter drücken, wenn sie frei ist, oder mit Send sofort senden.“ until the text changes or goes out. `Send` always sends at once. Nothing goes on the air without Enter or a click. While a message goes out, column 2 says „sendet Nachricht, noch 0:18 min“ and its `Stop` ends it; the field is emptied only once the message is out.

**Hint** at the very bottom, 12 below everything else, over the full width and always there, like in Transcription (4.7): „Experimentelle Funktion …“ in `dim`, naming what has not been tested over the air yet.

**Window** „HamDRM“, 820 × 560, at least 480 × 240, margin 10 (FileModemWindow.qml): K27 over the whole area. One window for the whole program; it shows the picture of column 3. Closing it does not end the reception.

### 4.9 ALT-Modem (panel and window)

ALT stands for Adaptive LDPC Transfer, StyXmtr's own mode between two StyXmtr (requested by the author, 27 Dec 2026: a button and panel of its own, the layout taken over from HamDRM as far as it suits). Button in panel row 2 and title `ALT-Modem` in every language, icon `alt_modem`. Everything is as in 4.8 (FileModemPanel.qml: sizes, columns, lists, frames, messages, ticks, lines of state, window), except (AltModemPanel.qml):

- „Senden mit“ has four choices, label 44, box 100 wide, so that they end with the 150 of the column: `Mode` (`BPSK 1/2`, `QPSK 1/2`, `QPSK 3/4`, `8PSK 2/3`, `16APSK 2/3`, `16APSK 3/4`, names not translated), `Reserve` (`off`, `10 %`, `20 %`, since 1 Jan 2027: spare blocks that stand in for lost ones), `Size` and `Quality` as in 4.8. From the factory QPSK 1/2, 10 %, 640 px, Normal.
- Recommendation: „Empfohlen: 8PSK 2/3“, „Für 16APSK 2/3 fehlen 1,9 dB.“, 2 dB in reserve: QPSK 1/2 from 2.3 dB, QPSK 3/4 from 5.4, 8PSK 2/3 from 8.0, 16APSK 2/3 from 10.3, 16APSK 3/4 from 12.0, „Signal schwach …“ below −0.8.
- Parts count in kB instead of segments: „6,2 von 10,0 kB“, „DL1EGL fordert 1,5 von 20,4 kB an: foto.png, 0:12 min“. The strip has up to 32 boxes, each for an equal share of the file.
- In the frame: state, callsign, name, count, mode, S/N, offset. No bandwidth, it is always the same.
- `REQ Auto` waits 4 to 7 s, `REQ Ack Auto` 9 s: it notices another signal sooner.
- Without an answer `REQ Auto` asks a second time after 15 s plus its usual wait (HamDRM likewise). The 15 s count anew after every signal of another station.
- The window is titled „ALT-Modem“ and remembers its own size and place.

### 4.10 CW Decoder (panel)

Experimental (KONZEPT_StyXmtr_CW_Decoder.md in the LogRunner folder of the author). **Panel** in panel row 2, button and title `CW Decoder` in every language, icon `cw`; sorted by the button text between `Bandscope` and `FreeDV`; in layout 1 a section with a title like Recording (CwPanel.qml). No window of its own, a few lines of text fit the panel. Four rows, 6 apart:

- `CW Decoder` (120 wide, K1, selected while it runs, off after every start) and, 12 apart, the state in `dim`: „sucht einen Ton“, „Ton bei 612 Hz“, „Pause, eigene Sendung“; outside CW, CW-R, CW-D and CW-R-D always, also while off, „Liest nur in CW, CW-R, CW-D und CW-R-D mit.“. Errors and „… s verloren, der Rechner kommt nicht nach“ in `warn`. Otherwise the state stays empty while off. At the right edge `Copy` (shows `Copied` for 2 s) and `Clear`, 90 wide, 8 apart, disabled without text.
- The headings `UTC`, `kHz` and „Text“ in `dim`, columns as in 4.7.
- A frame like the list of messages (1 px `border`, radius 4, 148 high), inside it with a margin of 6 the lines, 4 apart: UTC and dial frequency in Fonts.mono, the text in `text`, wrapping, callsigns bold. What may still change stands at the end of the running line in `dim`. One line per transmission; a pause, another station, a change of frequency by more than 50 Hz or the own transmission begins a new one, and so does the next word after 300 characters. Newest at the bottom; the list follows it, also while it grows, unless scrolled up. ScrollBar 20 wide, always visible on overflow (R15). Empty: „Noch nichts erkannt.“ centred in `dim`.
- The hint „Experimentelle Funktion …“ in `dim`, always there, over the full width.

The preset for weak computers leaves it alone: it computes only while a keyed tone is there.

### 4.11 Receiver (radio of the kind „Empfänger“)

Requested by the author, 30 Dec 2026. While the radio in use is a receiver (Settings > Radio, „Art“; `radio.receiveOnly`), everything that only serves transmitting is **hidden**, not disabled, and its room closes up. With `--no-tx` it stays visible and disabled as before. Nothing of the operator's choice changes: columns, User-Btn, open sections, MIDI and console assignments stay stored and return with the next transmitter.

- **Columns and User-Btn**: no group „Senden“ and no „Instrumente TX“; „Instrumente“ shows RX and Status only. In the VFO group no `Split` (`A ⇄ B` then takes both columns) and no `XIT` line. In the group Audio neither `MIC` nor `Mic Mute`. No ComboBox „ANT TX1/TX2“.
- **Sections**: `Audio` (all of it is the way to the transmitter), `Transmit` and `Voice-Keyer` are missing, buttons included. `Tune` keeps only the CheckBox „QTOC-Decode“. `Recording` has no `Play` and no `File`. HamDRM and ALT-Modem show only the current picture and the messages, without the columns „Senden mit“ and „Zum Senden“, without `Request`, its CheckBox and the input line.
- **Status line** (K26): without `RX Mute`, `Mic Mute`, `Mic NR`, `EQ`, the PTT group, `Split` and `XIT`. Large frequency display: never split. Status bar: „Downlink …“ without uplink.
- **Settings**: Audio without microphones and inputs; Radio without „Höchstleistung“, „Sendepuffer“, the TX converters, „TX-Offset“ and „PTT-Timer“; IO-Steuerung without the foot switch (the USB relays stay for CONNECT and GPO); no page „CW-Taste“. 2R2T stays, the choice RX1/RX2 needs it.
- **Console**: a key that would transmit is gray like without a device; MIDI and Hamlib refuse it.

The band selection of every radio only offers bands inside its „Frequenzbereich“.

**RTL-SDR stick and Airspy HF+ Discovery** (models „RTL-SDR“ and „Airspy HF+ Discovery“; `activeRadio.usb_receiver`): always a receiver, so „Art“ is **disabled** and shows „Empfänger“. „Anschlussart“ offers „USB“ and „StyXmtr-Bridge“ for the stick (requested by the author, 31 Dec 2026; no „Ethernet“, „Gerät“ then holds the stick, e.g. `rtl:0`); for the Airspy it is **disabled** and shows „USB“. The group „Pluto“ is headed „RTL-SDR“ or „Airspy HF+“ and has neither „2R2T-Modus“ nor the CheckBox „Beim Verbinden anwenden“ (the correction is always written); the sample rates end at 2.304 MS/s with the stick, the Airspy has 0.768 MS/s only. The explanations and the warnings about the link name the device instead of the Pluto. The fields of „Frequenzbereich“ take four decimals, because the Airspy begins at 0,0005 MHz.

**Web-SDR** (model „Web-SDR“; `activeRadio.web`; only offered in builds with the CMake option `STYXMTR_WEBSDR`, not in published ones): a KiwiSDR, OpenWebRX or UberSDR on the Internet, always a receiver, so „Art“ is **disabled** and shows „Empfänger“, „Anschlussart“ is **disabled** and shows „Internet“. „Frequenzbereich“ is hidden, the receiver says it itself. „Adresse“ shows the address as in the browser; below it „Kennwort“ (the field of „Schlüssel“, hidden text). On the page Radio everything that belongs to a device of one's own is hidden: the group „Pluto“ with its heading, „Bänder und Konverter“, „Offset-Kompensation“ and „Bakenkorrektur“; „Pegel ohne Bake“ stays. RADE is missing in the mode selection. Everything that needs I/Q is hidden, not disabled (requested by the author, 1 Jan 2027): the memory receivers with their column, button and settings, IQ Record and its settings, the area Tune and the tile QTOC, the heading FreeDV with its row in the settings, and everything about the beacon (tabs „Beacon sync“ and „MM beacon“, the beacon row of the instruments, the beacon in the status line, the unit „Beacon S/N“ of the S-meter plot). Hidden for the same reason: Auto-VFO, Auto-RIT, AGC and Auto notch (buttons and tiles), the temperatures FPGA and RF and with them the whole group Status of the instruments. Places and values stay stored and return with the next radio. What is missing at a receiver, such as a waterfall, appears in the error line while the connection goes on.

### 4.12 Mode and PTT output of the radio

Settings > Radio, a HintRow of its own below the fields of the radio (`radioTransmit`), the same label and field widths. Hidden with a receiver and with the simulated transponder. Changed like the other fields only while disconnected.

- **„Betriebsart“**: ComboBox `Duplex`, `Simplex` (both untranslated). In simplex the waterfall and the S-meter stand still while transmitting, exactly as on the direct bands, and „Selbsttest“ in HamDRM and ALT-Modem is **disabled**.
- **„PTT-Ausgang“**: ComboBox „Firmware“, `MIO0 (Pluto Plus)`; **disabled** on „Firmware“ with every model but the Pluto Plus. A GPO set in the configuration file shows as `GPO`.
- **„PTT prüfen“**: Button (K1) in the field column, only with MIO0 and without the StyXmtr-Bridge. To its right „prüft“ (`dim`), then „in Ordnung“ (`good`); an error is the warning of the HintRow (`warn`). Connect waits until the check is over.

---

## 5. Component catalog

Every component exists as a QML building block in the module `styleguide/theme/StyleGuide` (prefix `Sg…`) and in the StyleGallery (identifiers K1 to K20, pictures `styleguide/screenshots/gallery/components_{dark,light}_{1,2}.png`). In the program itself the building blocks have other names (column "in the code"). The state tables name the tokens from 3.3.

### K1 Button (Fusion `Button`)

In the code: `Button`. Surface 80 × 24 (grows with the text), padding 4, radius 2, base font, text `buttonText`.

| State | Surface | Frame |
|---|---|---|
| normal | gradient `grad_normal_top` → `grad_normal_bottom` | `outline` |
| hovered | gradient `grad_hover_top` → `grad_hover_bottom` | `outline` |
| pressed | solid `btn_down` | `outline` |
| keyboard focus | as normal | `highlightedOutline` |
| selected (checked + highlighted) | solid `btn_checked_highlighted_fill` | `highlightedOutline` |
| highlighted, not selected | gradient `btn_highlighted_top` → `_bottom` | `highlightedOutline` |
| disabled | as normal | `outline_disabled`, text unchanged |

In every state an inner light edge: a rectangle inset by 1 px, radius 2, stroke `#1effffff`.

```qml
Button { text: "Clr" }
Button { text: "VFO A"; checkable: true; highlighted: checked }   // choice button
```

### K2 Choice button with a fixed choice (AF-Set, VFO)

In the code: `Button` with `checked: <state>; highlighted: checked`, **not** `checkable`, so that a second click on the selected button does not deselect anything (Main.qml:1609-1635). Two buttons of equal width in a `GridLayout` with 2 columns, spacing 6. Looks like K1 "selected". Tooltip after 600 ms with the assigned devices.

```qml
GridLayout { columns: 2; columnSpacing: 6
  Repeater { model: [1, 2]
    delegate: Button { required property int modelData
      text: qsTr("AF-Set %1").arg(modelData)
      Layout.fillWidth: true; Layout.preferredWidth: 1
      checked: radio.afSet === modelData; highlighted: checked
      onClicked: radio.afSet = modelData } } }
```

### K3 Toggle button (device state)

In the code: `Button` with `checked: on; highlighted: on` (Main.qml). For states the device reports: AF Mute, Mic Mute, VOX, Roger beep, Auto notch, AFC (section FreeDV, below „RADE V2“, 96 wide like the mode buttons, only usable in RADE V2; since 28 Dec 2026, requested by the author), and the squelch selection (a ComboBox, see below). Not `checkable`; the frame follows the reported value.

| State | Appearance |
|---|---|
| off | as K1 normal |
| on | as K1 "selected": solid `btn_checked_highlighted_fill`, frame `highlightedOutline` (the blue frame), text `text` |

Since 18 Dec 2026 every switched-on button in the whole interface shows only the blue frame, like VFO A (requested by the author; before, these six had the solid face `buttonOn` with white text). The only exception is the PTT (K4). The squelch selection „SQL-Off / SQL-Level / SQL-Level&Voice“ is a Fusion ComboBox: it has no `highlighted` of its own, so a `Binding` sets `highlighted` of its ButtonPanel to `on || visualFocus`; while on it shows K1 "highlighted, not selected" (gradient `btn_highlighted_top` → `_bottom`, frame `highlightedOutline`).

```qml
Button { text: "VOX"; checked: on; highlighted: on; onClicked: radio.setVox(!on) }
```

### K4 PTT

Full width of the sidebar, text "PTT" bold 12 px (Main.qml:1754-1779). The text stays "PTT" while transmitting; the time left stands in the PTT bar of the instruments (K11; requested by the author, 11 Dec 2026, replacing "PTT 4:59" on the button). After release, while the rig still sends the roger peep or the CW ID, it reads "PTT Roger-Peep" or "PTT CW-ID" (`transmit.pttTail` `roger` / `cw_id`, until the next poll sees receive), then "PTT" again, so nobody wonders why it still transmits (since 19 Dec 2026, requested by the author, wording his).

| State | Appearance |
|---|---|
| ready | as K1 normal |
| transmitting | `palette.button = tx`, text white, **plus a solid surface `tx`, radius 2, behind the Fusion gradient** (z = −0.5, Main.qml:1770-1777). Result: solid `#e5484d` / `#d1373c` |
| disabled | as K1 disabled |

### K5 Section button and ToolButton

Section button: icon 16 × 16 on the left, text 12 px, `checkable`, open = `highlighted` (K1 "selected"). In the button bar 120 wide; in the sidebar two columns of equal width (6 horizontally, 6 vertically) in two groups below each other, without headings, each alphabetical by the label: **Panel-Reihe 1** (the displays Beacon sync, Detail, MM beacon, S-Plot) and **Panel-Reihe 2** (Audio to Voice-Keyer, among them „User-Btn“ since 18 Dec 2026, K25), 10 between the groups (6 + 4; requested by the author, 12 Dec 2026; Main.qml `panelRow1`/`panelRow2`, `SectionButtonGrid`). The buttons have the same English names in all languages ("Beacon sync", "Receive", "Transmit", "Bandscope" …), so the order is the same everywhere too; the title of the opened section stays translated (field `label` next to `button`, Main.qml:430-458).

ToolButton of the status bar: 12 px, 22 high, without a surface as long as the mouse is not over it. „Neue Version“ (new version) bold in `good`. "Connect"/"Disconnect" is as wide as the wider of the two words, so the row does not move when the label changes.

### K6 Combo box, input, number (Fusion)

- **ComboBox**: 24 high, arrow field 20 on the right, surface as K1. List: background `menu_bg`, border `menu_border`, row 28, highlighted `menuitem_hover` with text `highlightText`. In the squelch combo box the selected row is DemiBold (Main.qml:1566); it has no label, the values are called "SQL-Off", "SQL-Level", "SQL-Level&Voice". In the sidebar, Band, Mode, Filter and NR have no heading; the name stands in front of every value: "Band 13cm/3cm", "Mode USB", "Filter FIL 2", "NR Off". Above them, only with the check box „2R2T-Modus“ (Settings > Radio, below the offset compensation and the clock correction, off by default) and the 2r2t firmware, "ANT RX1/ANT RX2" stands above Band and "ANT TX1/ANT TX2" above Mode, in the same row of two columns (Main.qml:1465-1502); without RX2 and TX2 the row is left out.
- **Order of values**: a selection that has an off value („Aus“, „Off“, „Ohne“, „… aus“) lists it first (requested by the author, 11 Dec 2026; „Instrumente“ under Darstellung was the only one with it second).
- **TextField**: 24 high, padding 4, background `field`, border `outline`, 1 px `topShadow` at the top; with focus border `highlightedOutline` and inner ring `focus_inner`; placeholder `placeholder`. Number fields right-aligned (for example the offset compensation, 120 wide, SettingsDialog.qml:642-644); the clock correction „Taktkorrektur“ below it likewise, 120 wide with „ppm“ in `dim`, the check box „Beim Verbinden anwenden“ beside it and a state line underneath, 12 px, `dim`, `warn` while a value waits to be written, the internal clock is more than 100 ppm off or an external reference is corrected. The registration key field (`KeyField.qml`, start window and Settings > Registration) selects by mouse and opens an edit menu on the right mouse button: Ausschneiden, Kopieren, Einfügen, Alles auswählen, styled like every Menu (`menu_bg`, row 28); it removes spaces and line breaks from pasted text.
- **SpinBox**: 24 high, arrows on the right 20 wide.
- Disabled: only the frame changes (3.2). Invalid input: the `validator` does not accept it in the first place; there is no red error display in the field.

### K7 Choice row (CtlChoice / SgChoice)

A row with spacing 6: label `dim` (128 wide, or the text width with `labelWidth: -1`, shortened with "…"), ComboBox at least 150, otherwise as wide as the longest value. With `prefix` the label is left out, and the name stands in front of every value in the box and in the list ("HW AGC Off", "Resolution coarse"). Receive (HW AGC, DSP AGC, Filter, NR), Transmit (TBW, High-pass) and Bandscope are built this way, requested by the author on 4 Dec 2026. DSP AGC („DSP AGC Auto“, „DSP AGC Off“; a button until 2 Jan 2027, both requested by the author) stands below „HF-Verstärkung“ and is disabled in FM, WFM, RADE and RADE V2; below it the CtlSlider „DSP-Verstärkung“, -20 to 60 dB, disabled and following the gain while Auto. In Bandscope they stand in three columns with a heading like „Instrumente“ (bold, `dim`, spacing 6 like the rows): **Bandscope** (Window, applies to spectrum and waterfall; below it Colors with the built-in and own schemes, applies to all band scope displays, always selectable because it only affects the screen), **Wasserfall** (waterfall: Speed, below it Levels, see 5.3), **Spektrum** (spectrum) in three columns side by side, spacing 28 as between the groups, the heading above all three (Resolution, Smoothing | Peak, Peak label, Unit | Max hold with the check box „Max Hold geglättet“), requested by the author on 5 Dec 2026 (RigControls.qml:559-719). `options = [[value, text], …]`; without a match the box shows the value or "–". With `uniform` the row is 24 high (`controlRow`), 6 apart from each other. Long values are shortened so that the box does not get wider than 150: "Window Black.-Harris".

```qml
CtlChoice { label: qsTr("Einheit"); options: [["s", "S"], ["dbm", "dBm"]]
            value: store.unit; onChosen: v => store.unit = v }
```

### K8 Slider (CtlSlider / SgSlider)

A row with spacing 6: label `dim` 128, slider 112, value `text` 64 (left- or right-aligned, unit appended). With `stretch` the slider takes the free space and shrinks down to 36. Mouse wheel: one step per notch, with Shift ten. Compact version in the sidebar: 56 / 100 / value width of "+2500 Hz". PWR in the sidebar (group Transmit, since 11 Dec 2026, before in the Transmit section) has the same 56 / 100, its value as wide as "-40.0 dBm" (at least that of "+2500 Hz"); no note below it, since at 100 % the value already shows the maximum power (Main.qml, `rfPowerSlider`).

Fusion slider: 13 high; groove 5 high, radius 2, gradient `groove_top` → `groove_bottom`; filled part on the left up to the handle `groove_fill_top` → `groove_fill_bottom`, border `groove_fill_border`. Handle 13 × 13, radius 2, gradient `handle_top` → `handle_bottom`, border `outline`; hovered `handle_hover_top`; dragged `handle_pressed_*`; focus `handle_focus_*` with border `highlightedOutline`. Not available (`available: false`): value "–", slider disabled.

```qml
CtlSlider { label: "MIC"; from: -20; to: 30; stepSize: 1; unit: " dB"
            stretch: true; valueAlign: Text.AlignRight
            value: radio.transmit.micGainDb; onMoved: v => radio.transmit.micGainDb = Math.round(v) }
```

### K9 Offset RIT/XIT

Button 56 wide (`checkable`, highlighted when on; a long press sets 0 Hz), slider −2500 to +2500 in steps of 10 Hz, value right-aligned in the width of "+2500 Hz" + 2. The fill starts **at the zero point** (middle) and runs to the handle, to the left as to the right (VfoBlock.qml:224-230).

### K10 Check box (CtlCheck / SgCheck) and Fusion box

CtlCheck: label on the left `dim` 128, then a box of its own **18 × 18, radius 3**, background `field`, border 1 px `dim` (disabled `border`), check mark "✓" 13 px `text` (disabled `dim`). A box of its own because the Fusion box was hard to see in the dark theme (CtlCheck.qml:41). No hover state.

Fusion CheckBox, RadioButton, Switch (settings, FreeDV mark, QTOC-Decode): box 14, colors `check_*`, `radio_*`, text to the right of the box.

### K11 Instruments (Meter / SgMeter)

A row with spacing 6: name `dim` 44 wide, bar (stretching, preferred 80, height 10), number right-aligned `text` (width of "−120.0"), unit `text` (width of "dBFS", 2 px closer to the number).

The bar is MeterBar.qml, shared with the VU meter in Audio (vertical, filling from the bottom, 14 × 134). Settings > Darstellung, „Pegelanzeigen“: „Segmente“ (default; until 13 Dec 2026 „Segmente fein“) draws boxes of 4 px with a 1 px gap (pitch 5, no radius) in every bar alike, `n = floor((W + 1) / 5)`, the rest under one pitch empty at the end; the colour of box `i` is that of step `floor(i · steps / n)` (since 11 Dec 2026: one division for all bars; before the pitch followed the steps, 12, 15 and 20 steps gave 6, 5 and 4 px). „Durchgehend“ draws the steps as contiguous zones dimmed (0.25) as background without any division; on them a single 2 px line at `round(share · W)` in the colour of its zone runs with the reading; peak hold a 1 px line at 0.6 opacity (since 11 Dec 2026, requested by the author; before a bright fill with 1 px marks in `window` at the step edges). „Band“ (`band`, since 13 Dec 2026, requested by the author): the same dimmed background, over it each zone at full opacity from its start up to `round(share · W)` (`meterFill`), contiguous without gaps, no 2 px line; peak hold as with „Durchgehend“. „Trägheit der Pegelanzeigen“: „Ohne“ (default), „Mittel“ (rises at once, falls with τ = 0.1 s), „Stark“ (rises τ = 0.033 s, falls τ = 0.5 s); peak hold follows the raw reading; PTT, RF and FPGA have no inertia (requested by the author, 11 Dec 2026).

Drawing rule for a bar with `n` boxes and width `W`:

```
x(i) = round(i · (W + 1) / n)
w(i) = round((i + 1) · (W + 1) / n) − x(i) − 1      // 1 px gap, whole pixels
radius 1, color colorAt(i) or meter
lit = i < floor(share · n + 1e-9)  or  i == peak − 1
opacity: lit 1, otherwise 0.25;  whole row 0.5 if there is no value (text "–")
```

Peak hold: the highest box that was last lit stays bright for 20 s (PeakHold.qml). Not for the PTT bar (`peakHold: false`).

Groups (Instruments.qml, 11 Dec 2026): RX = AF, Pegel, S, S/N; TX = ALC, MIC, PO, PTT; Status = Bake, FPGA, RF. Settings > Darstellung, „Instrumente“: two CheckBoxes below the label (since 12 Dec 2026, requested by the author; before one ComboBox „Gruppenname aus/an“, „Gruppenwechsel RX/TX“, where switching hid the names), both off by default (`ui/instrumentNames`, `ui/instrumentSwitch`): „Gruppenname“ (RX, TX, Status as headings, `dim` bold, left, 4 px above), „Gruppenwechsel RX/TX“ (RX while receiving, TX while transmitting, Status always; RX and TX share one place as high as the taller group, hidden by opacity, so nothing below jumps). Both together: the shown group keeps its heading. The heading „Instrumente“ (`dim` bold) stands above the instruments in the side bar, on the level of the lowest row of the spot strip (memory markers); the instruments start at the top edge of the spectrum.

Scales (Instruments.qml): S-meter 15 boxes, from index 9 `bad`; S/N 0 to 40 dB; PO from minimum to maximum power (default −40 to 0 dBm); ALC 0 to 10 dB; RF and FPGA 0 to 100 °C; level −120 to 0 dBFS (12 boxes). VU (MIC, AF): 15 boxes of 3 dB from −27 to +18 dB (0 dB = −18 dBFS); upper edge ≤ 0 `good`, ≤ +12 `warn`, above that `bad` (9 green, 4 yellow, 2 red).

PTT timer (after ALC, only when the timer is above 0): 20 boxes, share = time left / timer, full while receiving; box 0 `bad` (last 5 %), 1 to 9 `warn` (below 50 %), from 10 `good`; number "4:59" (minutes:seconds), unit "min".

Beacon row: name 44, status dot 10 × 10 round (`good` locked, `warn` searching, `border` unknown), text.

```qml
Meter { label: "S"; segments: 15; fraction: s / 15; valueText: "S9+10"
        colorAt: i => i >= 9 ? Theme.bad : Theme.meter }
```

### K11a Group header in the right column (GroupToggle)

Since 18 Dec 2026 the columns are always in groups (requested by the author): the choice „Aufteilung“ under Settings > Darstellung > „Bedienspalte“ (until 11 Dec 2026 „Rechte Spalte“; „Klassisch“ without headers, the default, or „Gruppen“, `ui/sidebarStyle`) is gone, and with it the plain heading „Instrumente“ and the half-gap rules of „Klassisch“. A header stands before each group: „Instrumente“ (replaces the plain heading, same place), „Band/Mode“, „Empfang“ (Filter, NR, Auto notch, HW AGC, SQL), „VFO“ (VfoBlock), „Audio“ (AF-Set to Mic Mute), „Transmit“ (PWR, VOX, Roger beep, PTT). The section buttons below have none and stay. Header: flat ToolButton without padding, text „▾  “/„▸  “ + name, 12 px bold `dim`, full width, as high as a button of the column (`buttonHeight` = rxTxButton, since 11 Dec 2026; „Instrumente“ too since the same evening: it grows upwards by the difference, so the instruments still start at the top edge of the spectrum, Main.qml `rightColumn` topMargin), 6 px to its open group (Layout.bottomMargin −4 against the column spacing 10). Above every header except „Instrumente“ 6 px to the area before it, the gap between two button rows (since 12 Dec 2026 the block's Layout.topMargin `groupTop`, before `groupGap` = 6 − 10 on the header), open or closed alike. „Instrumente“ keeps its place (since 11 Dec 2026, requested by the author; before half gap + 10, in b36 the gaps were 22, 6, 18, 18, 6 px). A click folds the group; the state per group is remembered in `ui/sidebarGroups`. „Band/Mode“, „VFO“, „Audio“ and „Transmit“ are the same in all languages, „Instrumente“ and „Empfang“ are translated (requested by the author, 11 Dec 2026; GroupToggle.qml, Main.qml). For this, Filter to AGC (`receiveRow`) and VOX/Roger beep (`voxRow`) became grids of their own. **Order** (since 12 Dec 2026, requested by the author): each group is a block of its own (`sidebarGroup_<key>`) in the one-column grid `sidebarGroupGrid`, its row from `Theme.sidebarOrder` (stored as `ui/sidebarOrder`, comma-separated keys, empty = default instruments, bandMode, receive, vfo, audio, transmit; Transmit includes the PTT button). The gap above a block (`groupTop`): none for the first, 6 px for every other. The first header stands where „Instrumente“ does; „Instrumente“ further down 6 px below its header. The panel rows stay below the grid.

### K11b Clock (ClockDisplay)

Group „Clock“ of the right column (since 13 Dec 2026, requested by the author; since 17 Dec 2026 a choice of the places like every group, without the tick, see K11e). Settings > Darstellung > Hauptfenster (since 17 Dec 2026 > Bedienspalte, between „Panel-Reihe 2“ and „Reihenfolge rechte Spalte“), row „Datum und Uhrzeit“ between „Layout“ and „Reihenfolge“: tick „In der Bedienspalte zeigen“ (`ui/clockShown1`, `ui/clockShown2`, each layout its own, default off) and a combo box UTC / „Lokale Zeit“ (`ui/clockZone` = `utc` | `local`, both layouts, 200 px, disabled without the tick). Switched on, `clock` is one more key of `Theme.sidebarGroupKeys` (layout 1 nine places, layout 2 seven), by default the last; the stored order keeps the place of a hidden clock (`Theme.sidebarFullOrder`), a clock in last place is not stored. Block `sidebarGroup_clock`, header GroupToggle „Clock“ (the same in all languages); gaps from `groupTop` as for any group. Display: two Labels one above the other (`clockDate`, `clockTime`) in the font of the button labels (not mono, since 13 Dec 2026), `text`, each centred over the width of the column: the date at **12 px**, the base size, the time at **24 px**, twice the base size, so the date is half as high as the time (requested by the author, 13 Dec 2026; before both at 24 px; one line at 24 px is about 255 px wide, the column 250); HH:MM without seconds: UTC as `yyyy-MM-dd` over `HH:mm  UTC`, local time as the short date format of the language with a four-digit year over `HH:mm` and the offset `UTC±h[:mm]`. The timer wakes right after each full minute and sleeps while the clock is hidden. No click action (requested by the author).

Since 18 Dec 2026 (requested by the author, Settings > Darstellung, #6) **two groups instead of one**: „Clock Local“ (`clockLocal`, always local time) and „Clock UTC“ (`clockUtc`, always UTC), each a choice of the places (K11e), both at once allowed. The row „Datum und Uhrzeit“ with UTC / „Lokale Zeit“ is gone; `ui/clockZone` is only read to turn a stored key `clock` into the clock of the zone set then (`Theme.renameOldClock`, in the places and the User-Btn columns). Blocks `sidebarGroup_clockLocal` / `sidebarGroup_clockUtc`, header GroupToggle „Clock Local“ / „Clock UTC“ (the same in all languages, `groupClockLocal`, `groupClockUtc`), displays `clockDisplayLocal` / `clockDisplayUtc`, fold state `ui/sidebarGroups/clockLocal` and `clockUtc`. Display, fonts and sizes as above.

### K11c Fold button of the right column (sidebarToggle)

Since 13 Dec 2026 (requested by the author): a normal Button (K1, Fusion, base font, `buttonText`) at the right above the band scope, anchored to the bottom right of the spot strip, 8 px above the band scope with any number of spot rows (anchors.bottomMargin 8, requested by the author, 14 Dec 2026; before anchored to the top, which left 4 px with two rows), 31 px wide (1/8 of the column, chosen by the author from 31, 16, 120 and 60 px; before a flat ToolButton 20 × 15) and always as high as a button: the strip is at least 8 + button height + 8 high (`minimumHeight`), so with one row of spots it grows and the button stands whole (since 13 Dec 2026, requested by the author; before cut to the strip); the rows stay at the bottom above the waterfall, the extra room lies above them; at least 8 px below the top edge of the window (exactly 8 with one or two spot rows; until 14 Dec 2026 anchors.topMargin 8, before that flush with it); folded and shown, its right edge on the right edge of the band scope, which is the right end of the strip (both fill the same column; until 13 Dec 2026 folded 8 px from the right edge of the window, over the room kept for the scroll bar); text „<“ while the column is shown and „>“ while it is folded away, padding 0, no focus (arrow keys keep tuning), tooltip „Bedienspalte einklappen“ / „ausklappen“. Folded (`ui/sections/sidebar = false`) the right column, its 1 px slot and the vertical line are hidden and the page takes the width; remembered across restarts, the same for both layouts. The spot strip keeps `rightReserve` (button width + 4) free at the right end of every row the button covers (`rightReserveHeight` = bottom margin + button height, counted from the bottom of the strip), so no label lies under the button. While the column is folded, the instruments (K11, `Instruments` with `overlay`, object names prefixed `scope_`) stand in the top right corner of the spectrum (`scopeInstrumentsBox`, child of the waterfall item, its right edge 8 px from the right edge of the band scope, y 18 below the frequency numbers; requested by the author, 15 Dec 2026, because users expect the instruments on the right, where the column has them; until then x 34 at the left), 240 wide (requested by the author, 15 Dec 2026, widened inwards, the 8 px to the edge stay; until then 220), padding 6, surface `pane` at alpha 0.75 (`opacity.scopeInstruments`; only the fill, the rows, labels and the border stay opaque), border 1 px `border`, radius 2; fill, border, labels and bars always take the dark values of their roles (`Theme.onScope`, checked against `color.theme` by check_tokens.py), in the light theme too, because the band scope under the box stays dark): always switching, the RX group while receiving and the TX group while transmitting, without the Status group; group names as set under Darstellung, there without their extra 4 px on top, so the name sits 6 px below the edge like the rows from the other edges. The bars follow „Pegelanzeigen“ and the inertia like every MeterBar (before 13 Dec 2026 only the S-meter row).

### K11e Places of the two columns (left and right)

Since 17 Dec 2026 (requested by the author): the left column (before the memory column, K24) and the right column (the Bedienspalte) each have **seven places**, in both layouts, each layout its own (`ui/sidebarLeft1`, `ui/sidebarLeft2`, `ui/sidebarRight1`, `ui/sidebarRight2`: seven comma-separated keys, an empty key an empty place; empty string = the default). Settings > Darstellung > Bedienspalte, below „Panel-Reihe 2“ (until 18 Dec 2026 below „Datum und Uhrzeit“): „Reihenfolge linke Spalte“ above „Reihenfolge rechte Spalte“, each a HintRow with seven rows built like the order before (number in `text`, right-aligned, as wide as „8“, then at 8 px a ComboBox 200 wide). Every box offers „–“ (empty place) first, then Instrumente, Instrumente RX, Instrumente TX, Instrumente Status, Band/Mode, Empfang, VFO, Audio, Transmit, GPO (K28, since 26 Dec 2026), Panel-Reihe 1 and Panel-Reihe 2 (layout 1 only), Clock Local, Clock UTC (since 18 Dec 2026; before one „Clock“), Rufzeichen and Memory-Receiver. Within one column every group stands once: choosing one that is already there swaps the two places. Across the columns a group may stand twice and then shows the same thing twice; the fold state (Gruppen) is shared. **Memory-Receiver only once**: chosen in one column, it leaves the other (requested by the author, 17 Dec 2026, because both would fight over the auxiliary receivers of the rig). Empty places are skipped, the groups close up. The gaps between groups, the first group of a column at the top edge of the spectrum and the rest stay as in K11a, for both columns alike (`window.groupTop(order, key)`, `window.columnTop(order)`).

Default (and the move from the order before): the right column takes the first seven groups of the old order (layout 1: Instrumente, Band/Mode, Empfang, VFO, Audio, Transmit, Panel-Reihe 1; layout 2: the six and one empty place), the left column Memory-Receiver and what did not fit (layout 1: Panel-Reihe 2; a clock that was on comes after it). The tick „In der Bedienspalte zeigen“ of the clock is gone: Clock is a choice like the others; since 18 Dec 2026 as Clock Local and Clock UTC, without „Datum und Uhrzeit“ (K11b).

The left column is 280 wide as before, with the line on its right and the fold button „<“/„>“ at the left above the band scope (now „Linke Spalte einklappen“ / „ausklappen“, `ui/leftColumn/shown`); with no group in it, column, line and button are hidden. Each group is a Component in Main.qml, loaded per place (`Loader`), so a group can stand in both columns. The memory receivers are one MemoryRxColumn that moves into the place that holds it, so their state stays. Storing a receiver unfolds the column that holds it. The instruments as parts (Instruments `part`: `all`, `rx`, `tx`, `status`): Instrumente RX only the RX rows (AF, Pegel, S, S/N), Instrumente TX only the TX rows (ALC, MIC, PO, PTT), both always visible, without switching, Instrumente Status only Bake, FPGA and RF; heading or header „Instrumente RX“, „Instrumente TX“, „Instrumente Status“.

### K11f Callsign (CallsignDisplay)

Group „Rufzeichen“ (since 17 Dec 2026, requested by the author): the callsign of the station, as transmitted (`Radio.txCallsign`: the one entered under Radio, otherwise the one of the registration), upper case, centred over the width of the column, one line in `text` at 24 px in the font of the button labels, like the time of the clock (K11b). Without a callsign „–“. Block `sidebarGroup_callsign`, header GroupToggle „Rufzeichen“ with groups, no heading in Klassisch, like Clock.

### K11d Fine tuning view in the band scope (FineTuneView)

Can be switched off (since 19 Dec 2026, requested by the author): Settings > Darstellung, above „Hauptfenster“, since 20 Dec 2026 under a bold heading „Feinansicht“ like „Bandscope“ (`fineTuneHeading`), the CheckBox „Beim Abstimmen einblenden“ (`fineTuneShownBox`, `ui/fineTuneShown`, on by default). Below it, each under a `dim` Label, three CtlSliders 200 wide: „Ref.-Pegel“ −40 … +40 dB step 1 (`ui/fineTuneRef`, default 0), „Umfang“ 20 … 120 dB step 5 (`ui/fineTuneRange`, default 60), „Aufteilung Spektrum | Wasserfall“ 15 … 85 % step 1, shown as „50 | 50 %“ (`ui/fineTuneSplit`, default 0.5); before fixed at 0 dB, 60 dB and 0.5. Not part of a layout and never locked, like language and colour design (requested by the author, 19 Dec 2026, right after a first version that belonged to the layout). Off: `FineTuneView.allowed` false, the view hides at once and asks for no detail data. Moving one of the three sliders (`onMoved`, not a change from elsewhere) emits `Theme.fineTunePreview()`; the view then shows on the band scope as after a tuning step, also with the tick off (`FineTuneView.previewing`), and hides 10 s after the last change; not without a connection (requested by the author, 20 Dec 2026).

Since 15 Dec 2026 (requested by the author): tuned with a step of 100 Hz or less, whatever tunes (wheel on the band scope, large frequency display, arrow keys, MIDI, console; `Radio::noteTuningStep` → `fineTuning`; at first only the wheel on the band scope below 100 Hz), a view of the IF around the VFO appears in the top left corner of the band scope (`fineTuneView`, child of the waterfall item, z 2): x 34 right of the level scale field, y 18 below the frequency numbers, 240 wide like the instruments box (until 15 Dec 2026 220; widened inwards, x stays 34) and as high as it (K11c), its mirror image on the left (requested by the author, 15 Dec 2026; the first version that day sat on the divider, a quarter of the spectrum up and a quarter of the waterfall down); inside, spectrum and waterfall half and half (`split` 0.5), whatever the band scope's split (requested by the author, 15 Dec 2026; before that it followed `spectrumFraction`). Fill `pane`, border 1 px `border`, radius 2, in the dark values (`Theme.onScope`) as on the band scope, opaque, without animation. Inside a `Trace` like the IF half of the detail view (K19): spectrum above, waterfall below, VFO line `#ff503c`, the filter dashed with a light area; fixed ref. level 0 and range 60 dB, the defaults of the detail view (requested by the author, 18 Dec 2026; before as set in the detail view, `ui/detail`). **Section** since 18 Dec 2026 (requested by the author): from the VFO over the filter set (FIL0 … FIL3) to its far edge, `[min(0, filter_low), max(0, filter_high)]` from the rig, so in USB 0 … upper edge, in LSB lower edge … 0, a filter on both sides from edge to edge; without filter edges the sections per mode from before. Top left 4 px from the edges the section, 10 px `dim`: „±1,50 kHz“ around the carrier, „0 … +2,80 kHz“ or „−0,25 … +1,75 kHz“ when it is off centre (`fineTuneSpan`). Section by mode, in Hz from the carrier: USB and USB-D −250 … +1750, LSB and LSB-D −1750 … +250, so the carrier sits near the edge and the passband fills the rest (requested by the author, 17 Dec 2026; before ±1.5 kHz, the same day −500 … +1500); CW ±0.25 kHz, AM and FM ±3.25 kHz (half the width of the mode), all others (RADE) ±1.5 kHz (requested by the author, 15 Dec 2026; until then CW ±0.5, AM and FM ±6.5, others ±3 kHz). The service delivers the wider side as half width (`wantedHz`); the trace shows `lowHz` … `highHz` through `viewFrom`/`viewTo`, VFO line and filter stay in data coordinates (at most what arrives: an open detail view keeps its own span). A click tunes to the point under the pointer within that section. A click tunes to 10 Hz precision, the wheel over it tunes by the step; both keep it open. It goes away 10 s after the last tuning step, not while the pointer rests on it. Not in WFM, not without a connection. While it is open the service delivers the detail data even with the detail view closed (`Radio::setFineView`).

**Guide lines of the digital modes** (requested by the author, 30 Dec 2026): the view shows where the signal has to lie so that its decoder catches it, only of what is in use (31 Dec 2026, before chosen with four ticks and in four colors): in RADE and RADE2 the lines of that mode; in USB-D and LSB-D (mirrored) those of HamDRM and ALT-Modem while their panel is open, with both open those of both; otherwise none. The two edges of a signal that is exactly on frequency, 1 px dashed over the full height in `guideLine`, each in the middle of a strip (`guideStrip`) as wide as the signal may be off to either side (`Radio::digitalGuides`, values in dsp/catch_range.h, held against the decoders by tests). Beneath the filter and the VFO line. RADE V2 has the wider strips while „AFC“ is on. Lines beyond the filter lie outside the section. No setting.

### K12 Frequency display (FrequencyDisplay / SgFrequencyDisplay)

Digits mono bold 40 px in `frequency` (at 0 Hz `frequencyZero`), without letter spacing. In kHz (since 21 Dec 2026, requested by the author; until then Hz with dots): after every third digit from the right a separator, the same color, opacity 0.6, 32 px, on the baseline. After the kHz digit the decimal sign of the language (`Theme.locale.decimalPoint`), between the groups before it a space. After the digits the unit „kHz“, 16 px normal `dim` in `Fonts.mono`, 8 px away, on the baseline (objectName `frequencyDisplayUnit`), before the role label. The active tuning digit is underlined: width of the digit, height `max(2, round(px / 16))` = 3, pulled up under the digit by `round(px · 0.12)` = 5. A click on the upper half of a digit = +1 step of that digit, the lower half = −1; the mouse wheel over a digit turns that digit.

**VFO and role** (since 18 Dec 2026, requested by the author): before the digits „VFO A“ or „VFO B“, the active VFO (`radio.vfo.vfo`); in split after them „RX“ (the VFO shown receives, the other transmits, PlutoRig::txFrequencyHz). Both 16 px normal `dim` in `Fonts.mono` (since 19 Dec 2026, so „VFO A“ and „VFO B“ are equally wide and the label does not move), on the baseline of the digits, 8 px from them (`vfoLabel`, `roleLabel`, objectNames `frequencyVfoLabel`, `frequencyRoleLabel`); hidden while empty, before the first VFO status. Since 18 Dec 2026 both places are as wide as the wider of „VFO A“ and „VFO B“ plus the 8 px, the label before the digits right-aligned, and the place after them stays reserved without split, so the digits do not move when A, B or split change. While on air in split the display shows the transmitting VFO: its frequency (`freq_a_hz`/`freq_b_hz`), its name and „TX“; the digits do not tune then. Main.qml `frequencyView`.

**Ten-key pad** (since 21 Dec 2026, requested by the author): a long press (TapHandler `keypadPress`, Qt's long-press threshold) anywhere on the display opens `FrequencyKeypad`, a modal Popup built like K21: background `popup`, frame 2 px `highlight`, radius 6, title bar 28 `shadow` with „Frequenz eingeben“ 12 px bold. Content margin 12, rows 10 apart: the entry in a field-coloured box (`field`, frame 1 px `border`, radius 4, 40 high) with the digits right-aligned in mono 24 px `text` (empty: the example of the unit chosen in `dim`). Since 22 Dec 2026 (requested by the author) the pad opens with the frequency of the VFO in the unit last used (without grouping, down to the hertz, trailing zeros left out), selected (Fusion selection: `highlight`, text `highlightText`), so the first digit or separator replaces it. The entry is a TextInput with a cursor (since 22 Dec 2026, reported by the author: the frequency could not be edited): a click or the arrow keys, Home and End place the cursor, Shift or the mouse select; digits and the separator of the pad and the keyboard go in at the cursor in place of the selection, ⌫ removes the selection or the character before the cursor, Del the one after it; other characters are dropped; at most 14 characters, one separator. Below it the keys 7-8-9 / 4-5-6 / 1-2-3 / separator-0-⌫ (K1, 56 × 32, spacing 6) and to their right MHz, kHz, Hz and C (72 × 32). No keys for the clipboard (the keys „Kopieren“ and „Einfügen“ below the pad, added on 22 Dec 2026, went again the same day, requested by the author: Ctrl+C, Ctrl+V and the menu of the right mouse button are enough). Ctrl+C puts the selection into the clipboard, or the whole entry when nothing is selected. Ctrl+V puts the clipboard in at the cursor: spaces go (also those of the frequency display), „.“ and „,“ become the separator, a unit at the end (Hz, kHz, MHz) is chosen and the text then replaces the entry; anything else, or a second separator, is no frequency: the entry stays and a line in `warn` says „In der Zwischenablage steht keine Frequenz.“ The right mouse button on the entry opens a Fusion Menu at the pointer with „Ausschneiden“, „Kopieren“, „Einfügen“ and „Alles auswählen“, as in the key field (KeyField; a MouseArea for the right button only, so the selection stays; since 22 Dec 2026, reported by the author: copy and paste did not go with the mouse). A unit key chooses the unit (`highlighted`), also before the first digit, and rewrites the entry in it so that the frequency stays (since 22 Dec 2026; before, it applied the entry); Enter applies it in that unit and remembers it, shared with the unit choice beside the entry field of the VFO group (`ui/frequencyEntry/unit`). The pad opens in the middle of the window; dragging its title bar moves it, within the window (DragHandler `frequencyKeypadDrag`, since 22 Dec 2026, requested by the author). Out of reach (VfoBlock.reachableHz): a line in `warn` under the keys, the pad stays open. At the bottom „Abbrechen“ at the left edge of the content and „Enter (MHz)“ at its right edge, empty between (K1, `highlighted`, the unit last used in brackets, for a touch screen; requested by the author, 21 Dec 2026), Enter applying like the key Enter; Esc and a click outside close it. The entry tunes through `digitTuned`, so it obeys the same rules as the digits (not while transmitting in split).

### K13 Section (Section / SgSection)

- **With header**: 1 px line `border`, below it a ToolButton "▾  Title" or "▸  Title" (two spaces) 13 px bold.
- **Title only** (layout 1, all sections in the main window): 1 px line `border`, 6 px below it the title 13 px bold `text`, 8 left, 4 above, one title height of space below.
- Content: 8 left and right, 6 below, spacing 4.
- The title can carry a state: "Audio (AF-Set 1)" (Main.qml:489, 499).

```qml
Section { title: qsTr("Memory"); showHeader: false; showTitle: true
          MemoryKeys { … } }
```

The section Memory is one row: Clr, + and − (spacing 6), 10, then the keys M1 … Mn (spacing 6), which wrap below M1. A long press on a key stores, there is no button „Set“ (requested by the author, 22 Dec 2026; before Set | + over Clr | −).

### K14 Status bar, On Air, hint row, ToolTip

**Status bar**: 26 high, background `shadow`, margin 10 left and right, spacing 18, everything 12 px. Order: the radio in use (ToolButton `statusRadio`, its name, at most 200 wide, elided, full name as tooltip, a click opens Settings > Radio; requested by the author, 31 Dec 2026), "Connect"/"Disconnect" (ToolButton), "Settings", status dot 10 × 10, connection (ToolButton „synth:  ·  offen“), frequency "10 489,800000 MHz  USB" `text` (MHz with six decimals, `Theme.freq`, since 21 Dec 2026), "On Air", stream „0,768 MS/s  ·  verloren: …“ `dim`, rate warnings `warnStrong`, beacon `good` or `dim`, filler, error `warnStrong` (at most 520 wide; without an error, for 8 s „Audiogerät abgezogen: …“ or „Audiogerät angesteckt: …“ after a sound card was plugged out or in (since 16 Dec 2026), otherwise why the last transmission was refused), „Neue Version“, "Exit" (requested by the author, 14 Dec 2026; until then "Settings" stood right after „Neue Version“). "Connect" opens the radio chosen in Settings > Radio, "Disconnect" closes it (the PTT drops with it); disabled while opening. The button „Verbinden“ on that page works the same way: while connected it reads „Trennen“ and closes the connection, also as wide as the wider word, 12 px below the fields above it instead of the column's 6 (requested by the author, 17 Dec 2026; ConnectionPanel.qml `connectButton`). Separator "  ·  " (two spaces, middle dot, two spaces).

**On Air**: white, bold, 12 px, padding 2, background `bad`, radius 3, steady (3.11). Shown, like the red PTT button, while the rig is on the air (`transmit.onAir`): with the own PTT and also while something else keys it, such as QTOC or a test signal of Tune (since 13 Dec 2026).

**Hint row** (HintRow, settings): controls on the left (at least 380, spacing 8), 24 gap, hint on the right 12 px `dim` wrapping (at least 240), below it a warning 12 px `warn`.

**Subheadings in the settings dialog**: 12 px bold `text`, 6 or 8 space above (SettingsDialog.qml:388-390, 613).

**ToolTip**: Fusion default, padding 6, no colors of its own (3.3, 11.1). Multi-line with `\n`.

**Pointer frequency** over the large band scope: a plain ToolTip as above (no delay, no colors of its own), text the frequency a click tunes to, "10.489.750,000 kHz" (kHz with three decimals in the language's number format). It sits 14 px right of the pointer and 6 px above it, below it (20 px) at the top edge, never under the pointer. Set under Settings > Darstellung, „Frequenz am Mauszeiger“, a ComboBox (200 px) with „Aus“ and „Ein, 1 Hz genau“ up to „Ein, 100 kHz genau“ in decades; default „Ein, 1 Hz genau“. The step also snaps the click: it tunes to the nearest multiple, the ToolTip shows that value. „Aus“ hides the ToolTip, the click tunes to the whole Hz (requested by the author, 10 Dec 2026; step list 11 Dec 2026).

Status bar: the radio in use far left, then "Connect"/"Disconnect" and "Settings", then the readings in a clipped area that takes only the room left over (the error text fills it, right-aligned, elided with „…“, full text as tooltip); „Neue Version“ and „Exit“ right, always in view. **Exit** in the status bar, only in full screen (the window has no close button there): a ToolButton like „Settings“ (12 px, height 22), right of it. Exit and Ctrl+Q open a modal Popup (padding 16, `popup` with `border`, radius 4): „StyXmtr beenden?“ bold `text`, while transmitting „StyXmtr sendet gerade. Die PTT fällt zuerst ab.“ in `warn`, buttons „Abbrechen“ and „Beenden“ right-aligned, spacing 8. F11 switches full screen (requested by the author, 11 Dec 2026). Leaving full screen (F11, Esc, the check box) always leads to the normal window at its remembered size, also when it was maximized before (requested by the author, 14 Dec 2026; until then back to maximized, which on Windows passed through the normal window for a moment).

### K15 Spot strip (SpotStrip / SgSpotStrip)

Above the spectrum, `rows × 15 + 6` high (default 2 rows = 36). Four kinds of entries:

| Kind | Text | Click |
|---|---|---|
| Spot | callsign 11 px `text` | tunes |
| Memory | "M1" … 11 px bold `accent` | tunes |
| Frequency label | its flag, for example "FreeDV" 11 px bold `good`, tooltip with frequency, mode, filter, NR and description | tunes there and sets mode, filter and NR of its row |
| StyXmtr-Reporter (since 1 Jan 2027, off by default) | callsign, with several stations „DL1EGL +3“, 11 px bold `good` like a frequency label; the tooltip names all with „hört auf“, frequency, mode and age, at most 12, then „und %1 weitere“ | takes frequency and mode of the named station, not while transmitting |

Hand cursor on all entries. Distribution see 5.6.

### K16 Band plan strip

At the bottom edge of the waterfall, 14 high. One rectangle per segment in the color of its kind (3.4), edge 0.5 px `border`, text 9 px `textSoft` centered, only if the width is larger than the text + 4. The single frequencies Broadcast and Emergency are not drawn in the strip; they are tags in the spot strip (5.6, "BC" and "EC").

**Mode Follow Bandplan** (since 2 Jan 2027, requested by the author): a CheckBox in a HintRow on page „Darstellung“ right below „Betriebsarten im Menü Mode“, its explanation on the right (in the sidebar below Band and Mode until the same day, moved on request of the author). Label in English in every language, off by default (`radio/follow_bandplan`), not part of a layout and never locked. When the VFO has rested for 0.3 s in another piece of the band plan, the mode becomes the one that belongs there (`core/bandplan.cpp`, the same table as the strip); pieces that allow several leave it alone, and so does a mode that suits as well. A mode chosen by hand stands until the next piece; memories, frequency labels and data programs bring their own. Nothing changes during PTT.

### K17 Splitter (SplitHandle / SgSplitHandle)

An 8 px grip area on the dividing line, in it a 2 px line `accent`, visible with opacity 0.8 only on hover, while dragging or with focus. Cursor: vertical double arrow. Tab focus, arrow keys ±0.02, double click = default. Band scope and detail view alike: 0.15 to 0.85, default 0.38.

### K18 EQ strip and low cut line (AudioPanel)

The four groups microphone, equalizer, VOX and RX-Mute with Roger-Peep and CW-ID stand 28 apart, like the groups in the Bandscope section (requested by the author, 22 Dec 2026; before 40). The button "VOX" is as wide as threshold, delay and anti-VOX below it together, so that they are seen to belong together (requested by the author, 22 Dec 2026).

Vertical sliders per band, 30 wide, 134 high, value 10 px above (AudioPanel.qml:36, 60, 67). Between Low Cut (high-pass) and the EQ bands a vertical line 1 px `border` over the full height, with 2 px margin on each side (AudioPanel.qml:316-323). EQ off: band sliders at opacity 0.55.

Below the VU meter and the gain, in the microphone column, left-aligned with "+20 dB", the button "Mic NR" (AudioPanel.qml, row 4): a `Button` with `checkable` and `highlighted` like "+20 dB", "EQ" and "VOX" in the same section, text fixed in English. If Mic NR does not work (ONNX Runtime missing), the button jumps back to off, and the tooltip names the reason.

**CW ID** (since 19 Dec 2026, requested by the author; called CW peep in b9): to the right of „Roger-Peep“ a third column built like it, heading „CW-ID“ (bold `dim`, as wide as its button), the button "CW ID" (text fixed in English, `checkable`, `highlighted`, `cwIdButton`) and below it a Strip „ID-Pegel“ −60 … 0 dB, default −10 (`cwIdLevel`, rig key `cw_id_level`, per AF-Set like the Roger level). The kind is the rig's `roger_peep`: „Roger beep“ is on for `quindar`, „CW ID“ for `cw_id`, only one at a time; the sidebar button „Roger beep“ switches the kind chosen last and names it: "Roger beep" for `quindar`, "CW ID" for `cw_id`, also while off (since 19 Dec 2026, requested by the author); VOX and it share the row in two equal columns (`Layout.preferredWidth: 1` on both), so the changing text does not move VOX. With `cw_id` it is also disabled without a callsign, with the tooltips of „CW ID“. „CW ID“ is disabled with VOX and without a callsign (`cw_id_text` empty); its tooltip says why. The rig sends the callsign (Radio.txCallsign) in Morse at 650 Hz and the WPM of the CW key (dsp::RogerTone, `cw_id_text`, `cw_id_wpm`), holding the PTT until it is out.

To the right of the preset combo box, in the same row as "EQ" (spacing 6), the button "Monitor" (AudioPanel.qml, row 2): built like "EQ" (`checkable`, `highlighted`), text fixed in English. The row "EQ – Preset – Monitor" and the row "Name – Save – Delete" below the sliders are as wide as the sliders: "Monitor" and "Delete" end on the right with the 3.15k band, the preset combo box and the name field fill the space in between (requested by the author, 5 Dec 2026). It puts the microphone after Mic NR, EQ and gain on the audio output, without transmitting. After the start it is off (not remembered, because of feedback through the loudspeaker).

### K19 Spectrum and waterfall, detail view, time plot

Custom drawing, see 5.1 to 5.7. As a building block: `SgScope` (C++, `styleguide/theme/StyleGuide/sg_scope.cpp`), `SgLinePlot`.

### K20 Logo and icons

See 3.10 and 8.

---

### K21 Confirmation (popup in the settings window)

In the code: `Popup` `settingsCloseQuestion` (SettingsDialog.qml:228-312). Only in the program, not yet in the toolkit (11.14). Built like a small window inside the window (requested by the author, 8 Dec 2026, so that it cannot be missed): 520 wide, centered in the overlay of the settings window, modal, background `popup`, frame **2 px `highlight`**, radius 6. At the top a title bar 28 high inside the frame, background `shadow`, upper corners radius 4, title „Einstellungen schließen?“ (close settings?) 12 px bold `text`, 10 from the left. Below it the content with a margin of 12, rows 10 apart. Not a window of its own: it would take the focus from the field and so already apply the input (see below). At the top of the content the question in `text`: the open input in „…“, the changed check boxes and combo boxes with their label or their new value in „…“, separated by commas, then one sentence on what the buttons do; below that, right-aligned, three K1 buttons 6 apart: „Übernehmen“ (apply, `highlighted`), „Verwerfen“ (discard), „Abbrechen“ (cancel).

- The confirmation does not take the focus away from the field (`focus: false`), and neither do its buttons (`focusPolicy: Qt.NoFocus`): a change of focus would already apply the input. It is operated with the mouse; Esc means cancel, Enter in the field means apply.
- „Übernehmen“ acts like Enter in the field (`accepted`, then `editingFinished`), keeps changed check boxes and combo boxes and closes the window. „Verwerfen“ restores the text from before the input and the state of the check boxes and combo boxes from the opening, and closes. The restoring works like a click: a `Binding` (RestoreBinding) holds the old value, `toggled` or `activated` applies it, after that the element's own binding applies again. „Abbrechen“ only closes the confirmation; the focus stays in the field.

### K22 Color swatch (ColorSwatch)

In the code: `ColorSwatch.qml`. Only in the program, not in the toolkit (11.15). A square 24 × 24 (as high as `controlRow`), filled with the color it stands for, radius 2, frame 1 px `border`; chosen (`selected`): frame 2 px `highlight`. Hover: the pointer becomes a hand. A click sends `clicked`; the page chooses the swatch and opens the system color dialog. ToolTip: the color as `#RRGGBB`. Disabled: opacity 0.5 like a meter row without a value. The fill is user data (a color of the scheme), not a design color.

### K24 Memory column: memory receivers MR1 … MR8 (MemoryRxColumn)

Since 17 Dec 2026 a group of the places (K11e), by default place 1 of the left column; it may stand in the right column as well, only once. Where this section says „column“, the column that holds it is meant.

Since 18 Dec 2026 one receiver is a component of its own, `MemoryRxWindow.qml` (`column`, `index`, `traceHeight`); storage, audio and the link to the rig stay with the one MemoryRxColumn. The column always builds all eight windows and hides those beyond „Anzahl der Memory-Receiver“ (`visible`); until then the count was the Repeater's model, and after a change the windows could stand on top of each other because the layout kept its old height. A single receiver may also stand in a column of the area User-Btn (K25): it fetches the views even with the group folded or left out (`extraViews`).

In the code: `MemoryRxColumn.qml`, placed by Main.qml (4.1). Only in the program, not in the toolkit (11.17). Requested by the author, 16 Dec 2026; concept KONZEPT_StyXmtr_Memory_RX.md, stage M3. Since 16 Dec 2026 late the memory receivers have their own storage and no link to the memory keys (requested by the author): no right click on a memory key or a memory tag, no part „Memory“ in the column (before: memory receive windows „M1“ … opened by a right click, and the memory keys below them).

On top the group header of the right column (GroupToggle, K11a: „▾  Memory-Receiver“ / „▸  …“, 12 px bold `dim`, as high as a button, no focus). It folds the receivers and is remembered (`ui/memoryRx/receiversOpen`); folded, their views stop and the speaker goes back to the main receiver, like folding the whole column. Storing a receiver unfolds both the column and the header.

Below it, 6 down, the receivers MR1 … MRn one below the other, n from Settings > Darstellung, „Anzahl der Memory-Receiver“ (1 to 8, default 8; requested by the author, 17 Dec 2026; before always all eight). Below the box, under the same heading „Memory-Receiver“ at the bottom of the page (bold like „Hauptfenster“, since 20 Dec 2026, requested by the author), one HintRow („Die drei Einsteller gelten für alle Memory-Receiver.“) with three CtlSliders 200 wide, each below its Label: „Ref.-Pegel“ −40 … +40 dB step 1 (`ui/memoryRxRef`, default 0), „Umfang“ 20 … 120 dB step 5 (`ui/memoryRxRange`, default 60) and „Aufteilung Spektrum | Wasserfall“ 15 … 85 % step 1, shown as „38 | 62 %“ (`ui/memoryRxSplit`, default 0.38), the ranges and defaults of the detail view. They apply to every receiver at once, are not part of a layout and never locked; before they were fixed at 0 dB, 60 dB and 0.38. The hidden ones are closed on the rig (`aux_close`), keep what they hold and open again as soon as they are shown; the pointer and the speaker button let go of a hidden one. The receivers scroll with the page (no Flickable and no scroll bar of their own since 16 Dec 2026 late). One receiver from top to bottom, spacing 4, in the layout „MR oben“ (default):

- (In the row of buttons, see below:) a Button „MR1“, checkable, highlighted while the receiver is on, no focus. Filled, it shows its frequency in MHz like the memory keys (4.4): „MR1  10.489,750“; empty only „MR1“. A click switches the receiver on and off (empty: nothing happens); a long press (800 ms, 6.3) stores the VFO in it (frequency, mode, filter, NR, squelch; the receiver applies the squelch to its own audio), over what it held, and switches it on, only while connected. Disabled only while empty and not connected. ToolTip: filled first „10.489,750 MHz  USB  FIL 2 2700 Hz  NR …  SQL Level 20 %“ (NR and SQL only while on), below it „Klick: Empfänger an/aus. Lang: VFO speichern (Frequenz, Modus, Filter, NR, SQL)“. Since 22 Dec 2026, requested by the author; before, a long press emptied the receiver, a button „VFO > MR“ stored the VFO and a line above the band scope showed frequency, mode, filter and S value. A receiver cannot be emptied any more, only stored anew or switched off.
- Only while on: a `Trace` like the IF half of the detail view (K19, 5.7): spectrum above, waterfall below, split 0.38, VFO line `#ff503c` in the middle (11.13), the filter dashed with a light area (`filter_low`/`filter_high` from `aux_status`), ±3 kHz around the receiver's frequency, the same colors and color tracking. **Ref. level and range** are fixed at 0 and 60 dB, the defaults of the detail view (requested by the author, 18 Dec 2026: following the large band scope's `scope_ref` and `scope_range`, built the same day, was taken back), applied on the receiver's own scale as in the detail view (noise floor at level 16 of 160, ref. level raises it); colors, smoothing and Levels come from the Bandscope settings as before. **Height**: fixed 85 px (MemoryRxColumn `traceHeight`), in the column and in the area User-Btn (requested by the author, 18 Dec 2026; earlier the same day a share of the visible page with at least 40 px, before that a fixed 90); when the receivers do not fit, the column scrolls with the page. A state that is not receiving stands centered over it, 12 px `dim`, wrapping: „Wartet auf den Empfang …“, „VFO-Offset zu groß“ (outside LO ± 0.4 · rate), „Ruht beim Senden“, „WFM gibt es im Memory-Receiver nicht“, „Nicht verbunden“, „Der Dienst kennt keine Memory-Receiver“ (a service without `aux_open`).
- The row of buttons, spacing 6, after „MR1“ from left to right (order requested by the author, 16 Dec 2026 late; before MR > VFO, VFO > MR, speaker): the speaker button: only the audio icon (3.10) 16 × 16, no text (`display: IconOnly`, requested by the author, 16 Dec 2026 late; before „AF“ beside it), in the button text color, in `good` while the speaker plays this receiver; checkable, highlighted while held, holds the audio of this receiver (see Audio), ToolTip „Ton dieses Empfängers halten“ / „Ton wieder freigeben“; only while the receiver is on; „MR > VFO“ takes the receiver over into the VFO (frequency, mode, then filter, NR and squelch outside the data modes), ToolTip „Empfänger auf den VFO übernehmen“. „MR > VFO“ only while connected and filled. No focus, so the arrow keys keep tuning.
- A line 1 px `border`, 2 above and 6 below, like the line of a section.
- **One row of buttons** (the only layout since 18 Dec 2026, requested by the author; from 17 Dec 2026 a choice „Aufbau der Memory-Receiver“ with „MR oben“, where „MR1“ stood over the whole width on top, `ui/memoryRxLayout`): the row is three Buttons, spacing 6: „MR1 with its frequency | speaker | MR > VFO“ (since 22 Dec 2026, requested by the author; before four, with „VFO > MR“ after „MR1“). One share = (row width − 3 × 6) / 13: „MR1“ has 7 shares and 6, as wide as „MR1“ and „VFO > MR“ together before, the speaker 2, „MR > VFO“ fills the rest, 4 (at 280 wide about 147, 40, 81 px; set explicitly because Fusion gives a Button 80 px implicit width). The band scope stands above the row.

- **Audio** (stage M4, since 16 Dec 2026): while the pointer rests on a receiver that is on, the speaker plays it instead of the main receiver (the exception in 6.3). The speaker button holds it until it is pressed again or the one of another receiver takes over; the pointer on another receiver wins meanwhile. Only receivers that receive with audio (not RADE, not out of range); otherwise the main receiver stays audible. Never in the data modes: the sound card belongs to the data program there. Recording and transcription keep the main receiver. AF gain and AF Mute apply as to the main receiver. The rig's backlog is dropped on switching over; until one and a half audio blocks have arrived it stays silent briefly (Radio `setAuxListen`, `auxListening`; aux_feed.h). Switching a receiver off lets its audio go. „MR > VFO“ gives the speaker back to the main receiver as well (requested by the author, 16 Dec 2026): it lets the held receiver go and ignores the pointer that still rests on the receiver until it leaves and comes back. While the speaker button holds a receiver and that receiver is heard, „Memory-Receiver MR1 aktiv!“ (with its name; English „… active!“) stands in the middle of the spectrum of the band scope: 48 px normal (`heldNotePx`; until 19 Dec 2026 24 px), `onScope.text` (the scope is dark in both themes), opacity 0.25 (`scopeHeldNote`, 75 % transparent), centred horizontally and in the height of the spectrum above the waterfall, over the trace, not while the waterfall is empty (Main.qml `memoryRxHeldNote`). The pointer resting on a receiver alone does not show it, nor does a held receiver while the pointer plays another one (requested by the author, 17 Dec 2026: the user sees that the audio does not come from VFO A or B). It shows wherever the receiver is on screen (`viewsWanted`): in its column or, with the column folded, as a single window in the area User-Btn (since 18 Dec 2026, reported by the author; before only with the column unfolded).
- **Audio cable** (requested by the author, 30 Dec 2026): a receiver with a sound card of its own (Settings > Darstellung, 4.6) plays there as long as it is on, besides and independent of the speaker: speaker button, pointer, AF gain, AF Mute and the data modes of the main receiver do not touch it (aux_cables.h). A missing card never falls back to the system default. Nothing in the column shows it.
- **TCI port** (requested by the author, 30 Dec 2026): a receiver shown can have a TCI server of its own (memory_rx_port.cpp). It never transmits. The program may set frequency, mode, filter width, NR and squelch; that overwrites what the receiver holds, and the button shows it at once. The column does not unfold for it and marks nothing.
- Each receiver listens through the auxiliary receiver of the same number (slot = MR number − 1). What the receivers hold and which are on is kept in `ui/memoryRx` (6.7) and opened again on the next start and after every new connection.
- Polled every 200 ms while one is on (`aux_status`, `aux_detail` per receiving slot; Radio `auxSlots`).
- **Fold button** (`memoryRxToggle`, requested by the author, 16 Dec 2026): the mirror image of K11c at the left above the band scope, since 17 Dec 2026 the button of the whole left column (K11e), there while that column holds a group. A normal Button 31 wide, as high as a button, 8 px above the band scope with any number of spot rows, its left edge on the left edge of the band scope (it moves with the band scope when the column folds, as the right one does); text „<“ while the column is shown and „>“ while it is folded away, padding 0, no focus, tooltip „Linke Spalte einklappen“ / „ausklappen“ (until 17 Dec 2026 „Memory-Spalte …“). The spot strip keeps `leftReserve` (button width + 4) free at the left end of the rows the button covers (`leftReserveHeight`). Folded (`ui/leftColumn/shown = false`, until 17 Dec 2026 `ui/memoryRx/shown`), the column and its line are hidden and the page takes the width; the auxiliary receivers keep running, only `aux_status` is polled (Radio `setAuxViewsWanted`), and the main receiver is heard (pointer and held receiver let go). Storing a receiver unfolds the column. Remembered across restarts.

### K25 Area „User-Btn“ (UserColumns)

Requested by the author, 18 Dec 2026. In the code: `component UserColumns` in Main.qml, only in the program, not in the toolkit. The button „User-Btn“ in Panel-Reihe 2 (K5; icon `user`, 3.10), sorted between Tune and Voice-Keyer, opens and closes it like the other areas of row 2 (`ui/sections/userPanel`, also through „Nur ein Panel zugleich“, MIDI and console „next2“). Layout 1: a section with the title „User-Btn“ (until the evening of 18 Dec 2026 „User“) below Voice-Keyer; layout 2: an area of area 2 with the same title.

Content: a RowLayout of one to five columns side by side (`Theme.userColumnCount`, Settings > User-Btn „Anzahl der Spalten“, `ui/userColumnCount1`, `ui/userColumnCount2`, default 3 in both layouts (since 19 Dec 2026; for a while 4, then 5); since 18 Dec 2026, before always four), spacing 12 (as the main column to the sidebar), each an equal share of the width less the spacings (all with `fillWidth`, preferred width 1, no minimum, so an empty column keeps its share and the columns follow the window both ways; until 22 Dec 2026 the share was set as minimum width from the current width, and the columns did not shrink again, reported by the author), top-aligned. With „Bedienelemente behalten ihre Standardbreite“ (Settings > User-Btn, `ui/userFixedWidth1`, `ui/userFixedWidth2`, default off; since 21 Dec 2026, requested by the author) each column instead has the standard width of the groups: 250 like the sidebar, 280 when it holds a memory receiver, like the left column (Main.qml `userStandardWidth`, `userMemoryRxWidth`); the columns stand in the middle of the area, the columns in a RowLayout of their own (`userColumnsInner`, spacing 12) between two fillers (`userColumnsLeft`, `userColumnsRight`, no spacing) that share the rest equally, so the outer columns are as far from the left edge as from the right one; when they do not fit, they start at the left edge as before (since 22 Dec 2026, requested by the author: starting on the left did not look good). Each column is a ColumnLayout of up to three places (since 21 Dec 2026, requested by the author; before one group per column; `Theme.userColumnPlaces`), one Loader per place used, with the group chosen under Settings > User-Btn (4.6), the same Components as the places of the left and right column (K11e), `first` true for the topmost; empty places are skipped and the groups close up, 6 px above every group but the first (`window.groupTop`), as in the columns; „–“ in all three leaves the column empty. Object names `userColumn_<n>` for the column, `userPlace_<n>_<p>` for a place. The groups look and behave as in the columns, their headers (with Gruppen) share the open/closed state with the same group in a column. Loaded only while the area is open, so that closed it costs nothing and holds no second copy. The group of the memory receivers is not offered, there is only one of it (K24); since 18 Dec 2026 each receiver shown is offered on its own instead („Memory-Receiver MR1“ …, key `memoryRx1` … as many as „Anzahl der Memory-Receiver“): a MemoryRxWindow of the one column with its band scope 85 high like in the column, object name `userGroup_memoryRx1` …. A column that holds a receiver no longer shown stays empty.

### K26 Status area (StatusStrip)

Since 21 Dec 2026 (requested by the author): two rows between the band scope (the line with the band edges and „Downlink …“) and the large frequency display (K12; since 22 Dec 2026, requested by the author, before below it) that show the state of 26 functions; the tiles take clicks (since 22 Dec 2026, below), the list only shows. Settings > Darstellung > „Statusbereich“ (until 22 Dec 2026 „Statuszeile“): „Aus“ (default: in two rows the area takes about 60 px with its margins, and in layout 2 the lower area then no longer fits a 1000 px window), „Status“ (the list) or „Interaktiv“ (the tiles; the names since 22 Dec 2026, requested by the author, before „Als Liste“ and „Als Kacheln“) (`Theme.store.statusLine` „off“, „list“, „tiles“; part of the layout since 21 Dec 2026, `layoutKeysCommon`, „off“ in the three standard layouts). Main.qml `statusRows()` builds two rows of whole groups, each item reading its state where its button reads it. Since 22 Dec 2026 (requested by the author; before, five groups in one flow) the groups stand in alphabetical order of their names, which are not shown; the names are those of the operating column and its areas, the order is the same in every language:

Row 1:

1. Audio: „AF-Set 1“, „AF-Set 2“, „AF Mute“, „RX Mute“, „Mic Mute“, „Mic NR“, „EQ“
2. Band/Mode: band („QO-100“, band key, „---“ outside the amateur bands; the band selection reads „Band ---“ there, both since 31 Dec 2026, requested by the author), mode
3. Empfang: „FIL n“, „NR“, „Auto notch“, „HW AGC Off/Slow/Fast“, „SQL“
4. Memory-Receiver (the memory buttons M1 … Mx are not shown since 22 Dec 2026, requested by the author: they only hand their value to the active VFO and have no state): „MR1“ … „MRn“ (only as many as set under Darstellung > Memory-Receiver, `shownCount`; on only while switched on, filled or not; `good` while it holds the audio, „Ton dieses Empfängers halten“, `memoryRxColumn.held`)

Row 2:

1. Recording: „Record“ (while recording „Record 3:12“, without the dot of the button: it would push the name aside), „IQ Record“
2. Transmit: „PTT“ (`tx` while transmitting), „VOX“, „Roger beep“, „CW ID“
3. Tune: „QTOC“
4. VFO: „VFO A“ and „VFO B“ (on = active), „Split“, „RIT“ and „XIT“ (with the offset while on, „RIT +120“), „Auto-VFO“, „Auto-RIT“

Everything 11 px normal; each row a `Flow` (`statusRow1`, `statusRow2`), 4 apart, that wraps in a narrow window instead of cutting off, spacing 10 (list) or 4 (tiles). Twice the usual gap above and below (requested by the author, 22 Dec 2026): 16 px to the band edges above and to the frequency row below (margin 12 + spacing 4 each; below the frequency display until 22 Dec 2026, then 24 px to the line below). Between groups „·“ in `dim`. Colors by state: on `text`, off `dim` (list) or `placeholder` (tiles), muted (AF Mute, RX Mute, Mic Mute) `warn`, recording `bad`, PTT while transmitting `tx`, QTOC decoding and a memory receiver holding the audio `good`. Tiles: each name in a frame 1 px, radius 3, padding 6 left and right, height 18, frame `accent` while on, `border` while off, otherwise the state color. Tooltip with the full name after 600 ms. Every item is as wide as the longest text it may show, in both looks (requested by the author, 22 Dec 2026): band, mode, filter, AGC, RIT and XIT with ±2500, Record with „00:00“, digits counted as wide as the widest one; the text stands on the left of its place, so a new value moves neither the neighbours nor the name (`widest`, StatusStrip `textWidth()`).

**Clicks** (tiles only, requested by the author, 22 Dec 2026; Main.qml `statusClick()`): a tile does what the button or list of its function does, by the same rule that enables it (`can`); a tile that cannot be clicked now looks the same but keeps the arrow pointer. Pointing hand over a clickable tile (as K22), no hover effect (R11). Functions with more than two values step to the next in the order of their list and start over: band, mode (only those offered under Darstellung), filter FIL 0 … 3, HW AGC Off/Slow/Fast, SQL Off/Level/Level&Voice. A filled memory receiver goes off, on, on with its audio held (`good`), off; the held step is left out while the receivers are folded. An empty one takes no click. „PTT“ is a toggle like the PTT button. The tiles stay the same items when a state changes, so a click or tooltip is not lost.

objectNames `statusStrip`, `status_<key>` (band, mode, filter, agc, nr, sql, notch, afset1, afset2, afmute, rxmute, rit, xit, autovfo, autorit, micmute, micnr, eq, vox, peep, cwid, mr1…, record, iqrecord, qtoc), settings `statusLineBox`.

### K27 Received picture with segments (FileModemPicture, SegmentStrip)

In the code: `FileModemPicture` (picture, strip, line of text, 6 apart: the large window; in the panel with `bare` only the picture, with `sideRoom` kept free in the frame for the texts and the strip, 4.8), `SegmentStrip`, `PictureView`. The picture stands in a frame 1 px `border`, radius 4, inner margin 4, as large as fits with its proportions, at most four times enlarged. Without a picture a sentence in its middle, `dim`, in `warn` when the picture cannot be shown. A JPEG 2000 or JPEG without Reed-Solomon shows while it arrives, first blurred, then sharper. An own picture of the ALT-Modem shows its enlarged preview first and then turns sharp strip by strip, from top to bottom; a strip without anything yet is transparent, so the ground of the panel shows, never a color of its own.

The strip is 12 high and has one box per segment from left to right, in the panel 12 wide and from the bottom up (`vertical`): `good` = received, `border` = still missing. 1 px apart, without a gap below 4 px per box; with more segments than half its length in pixels a box stands for several and is `good` once all are there. It grows with the segments heard until their number is known. It belongs to the file on the air: with an older picture from the list it is empty and keeps its room. The line below in 12 px `dim` (in the panel the lines beside it): callsign, name from the air, „4 von 19 Segmenten“; where the room is short the name gives way, never the count; for a picture from the list its file name. Once the file is complete (since 23 Dec 2026) the count gives way to „vollständig“ and all boxes are `good`, even if segments are missing that RS has made up for. This stays with the file just received until the next one begins; an older picture chosen from the list shows its file name. Texts from the air are always `PlainText`.

### K28 Group „GPO“ (GpoButtons)

Requested by the author, 26 Dec 2026. A group for the places of the left and right column (K11e) and of the area User-Btn (K25), key `gpo`; none of the standard layouts shows it. Below its header (GroupToggle, „GPO“ in every language) eight Buttons (K1) in two equal columns, 6 apart both ways, like the button rows of the other groups. Text: the operator's own name or „GPO 1“ to „GPO 8“, elided at the end.

| State | Look |
|---|---|
| off | K1 normal |
| on, also while the delay runs | K1 "selected" (blue frame), as every switched-on button |
| no relay set to it | K1 disabled |

Tooltip after 600 ms: „GPO 1“ or „GPO 1: <name>“; without a relay a second line „Kein Relais zugeordnet (Einstellungen > IO-Steuerung)“, also over the disabled button (HoverHandler). If a relay does not switch, the button goes off again and the status bar shows the reason in `bad`.

Names: Settings > User-Btn, below the columns the bold subheading „Tasten der Gruppe GPO“ and one HintRow with eight rows, number right-aligned like the places above, then 8 px further a TextField 200 wide, placeholder „GPO 1“ to „GPO 8“, at most 30 characters, applied with Enter or on leaving the field. For all layouts, so not locked with a standard layout. GpoButtons.qml; no new color, size or token.

### K23 Gradient bar (GradientBar)

In the code: `GradientBar.qml`. Only in the program, not in the toolkit (11.15). A bar 24 high, as wide as its place, radius 2, frame 1 px `border`, that shows the colors of a scheme mixed from left (weak signal) to right (strong signal): one segment per pair of neighboring colors, each a horizontal two-stop gradient, all segments equally wide, exactly as the displays mix the colors (linear in RGB, 3.4). Its colors are user data, not design colors.

### 5.1 Custom widget spectrum + waterfall: structure

One item (`WaterfallItem`, QQuickPaintedItem), spectrum at the top, waterfall below (waterfall_item.cpp:283-296). Drawing order:

1. The whole area `scopeBackground`.
2. Spectrum in the upper area, height `round(height · share)` (share default 0.2, splitter K17).
3. Waterfall in the lower area.
4. Passband and VFO lines over the full height.
5. Frequency scale, level scale, peak marks in the spectrum area.

Input: per pass (sweep) one row of levels as steps 0 to 160 per column, plus the lower and upper frequency of the span. The x axis is linear in Hz: `x = left + (hz − lowHz) / (highHz − lowHz) · width`; `hzAt(x)` is the inverse (a click tunes).

### 5.2 Spectrum

```
Grid:   stepDb = 6 (one S unit); while height · stepDb / rangeDb < 6 px: stepDb ×= 2
        for db = stepDb, 2·stepDb, … < rangeDb:
            y = round(top + height · db / rangeDb) + 0.5
            line over the full width, 1 px, scopeGrid

Trace:  for every pixel px of the width:
            columns from = floor(px · n / width) to to = max(from+1, floor((px+1) · n / width))
            level = maximum of the (smoothed) values in it   // narrow carriers stay visible
            x = left + px + 0.5
            y = bottom − height · min(level, 160) / 160

Fill:   floorY = median of all y − 6, clamped into the area
        per pixel one vertical 1 px line from y to the bottom
        line color: linear gradient from floorY (scopeFillTop) to the bottom (scopeFillBottom)
        without antialiasing
Line:   polyline through all (x, y), 1 px, scopeCurve, without antialiasing
```

Smoothing (spectrum_smoothing.h, combo box "Smoothing" in the Bandscope section, Spectrum column, below Resolution; until 5 Dec 2026 under Settings > Darstellung): `alpha` = 1 Off, 0.5 low, 0.3 medium (default), 0.15 high. Per point `trace += (new > trace ? min(1, 2·alpha) : alpha) · (new − trace)`. Rises run twice as fast as falls. Only for the trace, not for the waterfall. In the large band scope per time, not per pass (since 20 Dec 2026, requested by the author: at 1.344 MS/s the curve was more restless): each sweep carries `frame_s` (hop × averages / rate), and `alpha` becomes `1 − (1 − alpha)^(frame_s / (65536 / 768000 s))`, at most four reference passes; 0.768 MS/s as before, 1.344 MS/s about 0.33 / 0.18 / 0.09. The traces (detail, fine tuning, memory receivers) run at 48 kHz and keep `alpha` per frame. Since the same day the rig also sends a fixed number of passes per second (`applyClock`: the samples of a pass as at 0.768 MS/s, scaled with the rate, more FFTs averaged per pass), so `frame_s` is about 85 ms at every rate and the conversion only steps in when that changes; the waterfall rows (one per pass) and the colour tracking run at the same speed at every rate.

**Max Hold** (Bandscope section, combo box "Max Hold": Off, 3 s, 10 s, 30 s, permanent; default Off, remembered in uiState): per column of the raw data (not of the smoothed trace) the highest level stays. With 3, 10 or 30 s a column jumps to the current level when the time is up, without slow decay; with permanent it stays until it is cleared. It is cleared when the span, the ref. level or the range changes and when it is chosen again in the combo box. Drawn like the line of the trace (maximum per pixel, polyline 1 px), but in `scopeHold` and without fill, above the trace (waterfall_item.cpp:672-727). Below it the check box „Max Hold geglättet“ (Max Hold smoothed; CtlCheck, K10; default off, remembered in uiState, disabled with Max Hold Off, requested by the author on 5 Dec 2026): with the check box, Max Hold takes the smoothed trace instead of the raw data (`holdSmoothed`); switching clears the line.

### 5.3 Waterfall

```
Levels Auto, color tracking per pass (perDb = 160 / rangeDb):
    quiet = 10 % quantile of the levels − 2 · perDb,  loud = 99 % quantile
    floor += (quiet − floor) · 0.12
    ceiling += (max(loud, floor + 25 · perDb) − ceiling) · 0.12
Levels Ref/Range:
    floor = 0, ceiling = 160 (the colors span ref. level and range like the spectrum)
Row:    step(i) = round(clamp((level(i) − floor) / max(ceiling − floor, 1), 0, 1) · 160)
        newest row at the top, ring of 2160 rows
Image:  per pixel the rounded mean of the steps below it, color = waterfallLut161[step]
        one row per device pixel of the height, no smoothing when scaling
```

**Levels** (combo box "Levels" in the Bandscope section, Waterfall column, below Speed; Auto or Ref/Range, default Auto, stored as `ui/waterfallLevels`; applies to the large waterfall and to the waterfalls of the detail view, IF and AF including the spectrogram, requested by the author on 8 Dec 2026): Auto keeps the floor 2 dB below the noise and the ceiling at least 25 dB above the floor, so the noise lies in the lower part of the color map with its gradations and signals become bright. Until 8 Dec 2026 the minimum distance was 12 of 160 steps (3 dB at 40 dB range): noise alone then spread over the whole map in coarse jumps. Ref/Range maps the steps of the spectrum straight to the colors, as SDR# does; ref. level and range then also set the waterfall. In the detail view Auto works the same way on its own dB scale (rate 0.06 per frame, 5.7), and Ref/Range spans its own ref. level and range. Rows already drawn keep their colors (waterfall_item.cpp and trace_item.cpp, `autoLevels`; RigControls.qml, `waterfallLevelsChoice`; DetailView.qml).

Rows per pass (setting speed): 2 fast, 1 medium, 0.5 slow; with several passes per row they are averaged (waterfall_item.cpp:164-195).

Tuning in CENT (same span, new view): the history moves along with the frequency jump, in whole columns; fractions are accumulated. Columns that become free are step 0, that is the darkest color. A jump across the whole width clears the history. A new span or width starts the history anew (waterfall_item.cpp:152-156, 207-240).

Empty state: as long as there is no row, a hint 16 px `dim` stands in the middle: „Rig wird geöffnet …“, „Warte auf das erste Spektrum des Transceivers …“ or „Keine Verbindung zum Transceiver.“ (opening the rig, waiting for the first spectrum, no connection; Main.qml:977-984). Picture: [screenshots/offline_dark.png](screenshots/offline_dark.png).

### 5.4 Scales and marks

**Frequency scale**: step = a "nice" number 1, 2, 5 × 10ⁿ for about width/110 divisions. Per step one vertical line `scaleLine` 1 px over the spectrum height, text 11 px `scaleText` at x + 3, top + 12. Shown are the kHz without the MHz (`fmod(hz, 1e6) / 1000`); decimals 0 from a step of 1000 Hz, 1 from 100 Hz, otherwise 2.

**Level scale** (unit S, dBm or dBµV): S9 = −93 dBm (IARU R1 above 30 MHz), 6 dB per S unit, dBµV = dBm + 107. Lines S1 to S9 and +10 to +60 (or every 10 dB), from left + 30 to the right, 1 px: S9 `anchorLine`, otherwise `levelLine`. Text 10 px at left + 2 in a 28 × 14 field: S9 `anchor`, otherwise `levelText`. S9 first; others only with 11 px distance to those already labeled and not in the top 16 px (frequency scale). Absolute units only with an S9 reference (locked beacon or a direct band from 144 MHz, Main.qml:834-837). The S9 line of the large band scope can be dragged (6.3).

**Peaks**: a triangle pointing down, corners (x, y − 2), (x − 4, y − 9), (x + 4, y − 9), color `anchor`. Text 10 px `peakText` centered above it (box 12 high, 23 px above the level, not beyond the top edge); content selectable: frequency in MHz with 3 decimals (default), S unit, dBm or dBµV. If a text overlaps one already drawn, it is left out; the mark stays.

**Filter**: at FIX 1x the main waterfall shows only the VFO line, no passband (requested by the author, 4 Dec 2026); the detail view shows the filter (5.7). In zoom (FIX x2 to x16, except WFM) the filter is drawn as in the detail view: area `passband` over spectrum and waterfall, both edges 1 px dashed in `vfoMarker`, beneath the VFO line (`passLowHz`/`passHighHz` from `filter_low`/`filter_high`, waterfall_item.cpp paintMarkers; Main.qml), requested by the author on 9 Dec 2026. The same in CENT at every span (requested on 9 Dec 2026).

**VFO line**: 1 px `vfoMarker` over the full height. Tag with the VFO letter: 10 px bold, box text width + 4 × 12, 14 px below the top edge, 1 px to the right of the line (in the rightmost tenth to the left of the line), background `markerLabelBg`, text `vfoMarker`. In split: the transmit VFO dashed in the same color, tag "B TX".

**VFO outside the view** (zoom, 5.10, or FIX with a pair of edges that does not contain the VFO): no line, instead at the left or right edge a tag as above (10 px bold, 14 px below the top edge, 1 px from the edge, background `markerLabelBg`) with a filled triangle in `vfoMarker` pointing outward (6 wide, 8 high, 2 from the edge of the tag), next to it the VFO letter. The tag is 10 px wider for this. A click on it does nothing of its own (waterfall_item.cpp, `paintMarkerLabel` with `arrow`).

**Marker lines** (QML above the waterfall): for every label in the spot strip, that is memories, frequency labels and DX spots, a line from the bottom edge of the label down to the top edge of the band plan strip. 1 px, dashed with 3 px dashes on a 6 px grid, colors see 3.4 (memories `accent`, special frequencies `good`, spots `scaleText`, each with halved RGB channels).

### 5.5 Time plot (LinePlot, S-Plot)

```
Background: window
Plot area: labels outside: left 46, right width − 6, top 6; labels inside: 0.5 / width − 0.5 / 0.5; bottom height − 18
Scope style: area plotScopeArea, frame plotScopeFrame 1 px; otherwise frame border
Time axis: 11 px sans-serif dim, UTC HH:MM left, middle − 14, right − 32, y = height − 4
Value range: 8 % air; with a scale rounded to snapDb, at least minSpan
Scale: 10 px; line from left + 30; anchor plotAnchorLine, otherwise plotTickLine; text at left + 2, y + 3.5
Warning line: warn, dash 4 / 4
Area under the trace (scope style): plotArea
Trace: scope style plotCurve 1 px, otherwise meter 1.5 px
Spectrum style (scope style plus spectrumStyle, S-Plot and Baken-Sync. offset): area
  scopeBackground; trace the spectrum trace of the chosen scheme (scopeCurveDef,
  scopeCurveSpectravue or the own scheme's curve) 1 px; below it the scheme's fill as in the
  spectrum (paintCurveFill): gradient scopeFillTop (alpha 0.70) at the noise floor (median of the
  trace, 6 px above it) to scopeFillBottom (alpha 0.22) at the bottom edge, solid (alpha 0.45),
  or none (line); ScopeSchemes.fill()
```

S-Plot: 146 high (128 area + 18 axis), scope style with spectrumStyle (looks like the band scope's spectrum in the chosen color scheme, requested by the author, 9 Dec 2026; the fill line/solid/gradient of the scheme as well since 17 Dec 2026, until then always the gradient). The offset plot of Baken-Sync. likewise in spectrum style since 17 Dec 2026 (requested by the author; until then plotScopeArea and the scheme's plotCurve/plotArea), snapDb 6, minSpan 24. In the unit Beacon S/N snapDb 3, minSpan 12, scale lines every 5 dB without an anchor (plotTickLine). Updated every second (SMeterPlot.qml, Timer). Units (CtlChoice „Einheit“, 100 wide): S, dBm, dBµV, S/N, Beacon S/N; „S/N“ (`snr`, since 19 Dec 2026, requested by the author) is the S/N at the VFO as the S/N meter (`radio.snrDb`), scale and steps as Beacon S/N, title „S/N, letzte %1 min“. Each second one sample with all three values (`level`, `snr`, `beacon`), so switching the unit keeps the hour (before, switching between level and Beacon S/N started over). Below the unit a CtlCheck „Glätten“ (`smeterSmooth`, labelWidth 70 like the combo boxes, `ui/smeter/smooth`, default off; since 19 Dec 2026, requested by the author): the plot shows a trailing moving average, the mean of the values of the last 5 s (period 1 min), 10 s (5 min), 30 s (15 min) or 60 s (60 min) up to each sample; seconds without a value are left out, a window without any value stays a gap. Only the display is smoothed; Aktuell, Höchstwert, Mittelwert and Tiefstwert stay unsmoothed.

### 5.6 Spot strip: distribution

```
sort the entries (spots in range, memories, fixed tags) by frequency, x = share · width
for every entry with text width w:
    left = x − w/2
    row = first row whose last text end + 6 ≤ left
    none free and rows left over → new row
    none free and all taken → row with the smallest end, text right next to it (end + 6 + w/2)
row 0 is at the bottom; text 11 px, clamped into the width at the edges
```

The stations of the StyXmtr-Reporter come after that, in the gaps (requested by the author, 1 Jan 2027; SpotStrip.qml `stationEntries`), so no other label ever moves for them:

```
group the stations within 200 Hz; the newest names the label, the own callsign has none
for every group by frequency:
    lowest row with room for it at x, 6 to its neighbours, clear of the fold buttons
    no room → join the nearest station label it would cover ("+N" grows to the right)
    no such label, or no room to grow → no label (the window lists the station)
```

### 5.7 Detail view and oscilloscope

Below each half one row of controls: the view combo box, Span, Ref.-Pegel, Umfang, in the same order as Ref.-Pegel and Umfang above the large band scope (requested by the author, 18 Dec 2026; before Umfang came first; DetailView.qml).

A small spectrum above a waterfall (`TraceItem`, trace_item.cpp), 150 high, background `scopeBackground`, fill color `traceBackground`, the same colormap. Grid: three horizontal lines at ¼, ½, ¾ in `traceGrid`. Divider spectrum/waterfall `traceDivider` 1 px. Markers 1 px: in the detail view the 0 line in `vfoMarker` (DetailView.qml:109), in the beacon waterfall dashed in `anchor` (the beacon), below it the center frequency solid in `vfoMarker` like the VFO line in the main waterfall, in all three layouts (`centerColor`, trace_item.cpp:292-298; RigControls.qml:774). In the IF part, the filter (FIL 0 to FIL 3, in every mode except WFM) from start to end: area `passband` (90 % transparent) over the full height, both edges 1 px dashed (Qt::DashLine) in the marker color, that is `vfoMarker`; the VFO line in the middle solid. The rig reports start and end as `filter_low`/`filter_high` in Hz around the VFO, for example USB FIL 2 +200/+2600, LSB −2600/−200, CW ±125, AM ±3000 (trace_item.cpp:271-291; DetailView.qml:105-115). In the AF half, only in the view „Spectrum“, a 1 px dashed line (Qt::DashLine) in `good` (green; until the evening of 11 Dec 2026 `scaleLine`, before that `vfoMarker`) at 1 kHz as a reference for the pitch (requested by the author, 11 Dec 2026; DetailView.qml, `marker`/`markerDashed`). Color tracking 0.06 per frame, floor 2 dB below the 10 % quantile, ceiling at least 25 dB above the floor (until 8 Dec 2026: minimum range 12 of 160); off with Levels Ref/Range (5.3). The beacon waterfall has no color tracking.

**Beacon waterfall** (Baken-Sync., „Mittlere Bake“): 132 high, below it without spacing a band 18 high like the time axis of the offset plot next to it (5.5): the lower edge in kHz on the left, the hint „Ein Klick auf die Bake legt sie fest, wenn die Suche danebenliegt.“ in the middle (shortened with "…" if the edges need the room), the upper edge on the right; 11 px `dim` on `window`, baseline 4 above the bottom edge, as in LinePlot. Together 150 high like the plot, so both displays start and end at the same height (requested by the author, 8 Dec 2026; until then white edge tags `edgeTagBg`/`edgeTagText` inside the waterfall, removed with them; RigControls.qml, `beaconEdges`).

Spectrogram (AF, combo box "Spectrogram", requested by the author, 5 Dec 2026): the same ring as the waterfall, drawn turned by a quarter. Frequency vertical (0 Hz at the bottom, the span at the top), time horizontal, the newest column on the left, moving to the right (requested by the author, 5 Dec 2026, previously right to left); one column per query (100 ms) and per device pixel of the width, at most 1200. Background `scopeBackground`, the same colormap and color tracking. Scale on the left inside as in the time plot (5.5): line from left + 30 in `plotTickLine`, value "1k", "0,5k" 10 px `plotTickText` at left + 2; step 100 Hz to 10 kHz, values at least 24 apart. The axis below shows seconds ("0" on the left, "−5 s" … to the right, at least 44 apart). The AF combo box is 104 wide for this (trace_item.cpp, `paintSpectrogram`; DetailView.qml).

Oscilloscope (`WaveItem`): background `traceBackground`, grid of 10 × 8 divisions `waveGrid`, zero line `waveZero`, per column a line from minimum to maximum, `waveCurve` or, when triggered, `waveTriggered`. Mirrored like the spectrogram: the newest on the left, time runs to the right; the axis below "0" on the left, then "−2 ms" … every second division (requested by the author, 5 Dec 2026; trace_item.cpp, `WaveItem::paint`; DetailView.qml).

### 5.8 Console key image (MX Creative Console)

118 × 118 RGB, background by state (3.5), no rounding, no frame. Text white bold, margin 6. Without a title: label from the top to the middle + 4, value below; the largest font that fits (label up to 30 or 24 px, value up to 26, at least 10). With a title (memory keys, memory receivers „Memory RX“ and „Audio“): title and value small (14 to 9 px, 18 high each), middle large up to 44. Page number 12 px normal `#c8c8c8` at the bottom right. Output JPEG, quality 90 → 75 → 60 → 45, until at most 4075 bytes.

### 5.9 Update rates

| Display | Rate | Source |
|---|---|---|
| Measured values (instruments, status bar) | 200 ms | radio.cpp:846 (`meterTimer_`) |
| Detail view, oscilloscope | 100 ms | radio.cpp:854 (`viewTimer_`) |
| S-Plot | 1 s | SMeterPlot.qml:118 |
| Spectrum (trace) | every pass = 8 × 8192 = 65,536 IQ samples; at 1.344 MS/s (default) about 20.5 frames/s (≈ 49 ms), at 0.768 MS/s about 11.7/s | src/rig/pluto_rig.cpp:56, 73, 1407-1418; radio.cpp:2068 (rig always "mid") |
| Waterfall (rows) | passes × `rowsPerSweep` (fast 2, medium 1, slow 0.5): at 1.344 MS/s about 41 / 20.5 / 10.25 rows/s | Main.qml:823; waterfall_item.cpp:164-195 |
| Queue | at most 16 passes, the oldest is dropped (counter „verloren“, lost) | radio.cpp:42 |

### 5.10 Zoom in the large band scope

Requested by the author on 7 Dec 2026, after the model of SDR Console. The first zoom (layout 3, 5 Dec) only divided the span and has been removed; this one does not depend on the VFO.

- **Mode combo box** (Bandscope, "Modus") carries the zoom steps as well: "CENT (centre)", "FIX (fixed edges)" (= FIX with 1x), then "FIX x2" to "FIX x16", only the steps at which the view stays at least 5 kHz wide (service: `scope_zooms`). A choice sets `scope_mode` and `scope_zoom`; CENT leaves the remembered zoom alone (requested by the author, 8 Dec 2026; Main.qml, `scopeModeChoice`, box 136 wide). This is the only place to choose the zoom: the combo box "Zoom" under Colors in the Bandscope section has been removed (requested by the author, 8 Dec 2026).
- **Bar**: a horizontal Fusion ScrollBar in the image of the band scope, at the bottom directly above the band plan strip (without a band plan, at the bottom edge), as wide as the band scope, **20 high** (R15 turned sideways), with its own background `window` and a 1 px frame `border`, so that it can be seen in front of a waterfall that is still black (requested by the author, 7 Dec 2026, dark mode). It lies over the waterfall and takes no space of its own; the dashed lines of the spots end at its top edge (requested by the author, 7 Dec 2026, previously above the spot strip). Visible only in FIX with a zoom above 1x. A double click on the bar centers the view on the VFO, as far as the pair of edges allows. Handle width = 1 / zoom; the position of the handle is the position of the view within the pair of edges (`scope_zoom_pos`, center 0 to 1). Dragging, a click next to the handle and the mouse wheel over the bar (one notch = a quarter of the view) move it; the position goes to the service at most every 80 ms (Main.qml, `zoomBar`). While the handle is dragged, the service computes with the resolution "coarse" (`scope_moving`, not remembered, the combo box keeps the chosen value), so that the image follows faster; on release the chosen resolution applies again (requested by the author, 8 Dec 2026). A click next to the handle and the mouse wheel do not switch.
- **Mouse wheel over the band scope** stays with the VFO. The VFO may run out of the view; the view does not follow it; tuning is done by clicking into the image. At the edge an arrow tag shows the side of the VFO (5.4).
- **VFO buttons** (VFO A, VFO B, A = B, B = A, A ⇄ B) are a jump, not tuning: if the new frequency lies outside the view, the view centers on it, as far as the pair of edges allows; inside, the view stays (requested by the author, 8 Dec 2026; `PlutoRig::followZoomAfterVfoJump`). The memory keys behave the same, in the window, through MIDI and rigctld (`memory_recall`): they call `set_frequency` with `jump` = true; plain `set_frequency` stays tuning (requested by the author, 8 Dec 2026).
- **Resolution**: from 2x the service computes the image with a zoom FFT; the bins get finer with the zoom (1/16 at 16x). The waterfall starts anew at a new step. When the view is moved through the bar (dragging, a click next to the handle, the mouse wheel over the bar), the waterfall is empty and takes no rows while that goes on; 300 ms after the last move, and not before the handle is released, it starts anew. The spectrum keeps running (requested by the author, 8 Dec 2026, it looks calmer than the shifted history; WaterfallItem `paused`, Main.qml `zoomBar`). A jump of the view (VFO buttons, memory keys, double click on the bar) still moves the history along (5.3).
- **Brightness**: with the zoom FFT the noise per bin lies 10·log10(division) dB lower. The service lowers the reference level of the image by the same amount (`Spectrum::zoomLiftDb`); the ref. level slider stays where it is. That way the noise floor stays at the same height with and without zoom; the S scale moves along, a tone keeps its S value and thus stands higher above the noise by this amount.

---

## 6. Interaction and behavior

### 6.1 Keyboard

| Key | Effect | Condition | Source |
|---|---|---|---|
| ← / → | tuning digit of the frequency display one place to the left (step × 10) or right (÷ 10), between 1 Hz and 1 GHz | no field, combo box, slider or splitter has the focus; a button with focus does not interfere | Main.qml:1126-1145, 377-383 |
| ↑ / ↓ | tune one step up or down | as above | Main.qml:1136-1145 |
| Enter in the frequency field | apply the frequency, clear the field, give up the focus | value valid | VfoBlock.qml:103-110 |
| Esc in the frequency field | clear the field, give up the focus | | VfoBlock.qml:111-114 |
| ↑ / ↓ on the splitter | division ±0.02 | splitter has the focus | SplitHandle.qml:25-26 |
| Esc | close the start window (if not locked), close popups | | Main.qml:150 |
| Esc in the settings window | close the window; with an open input or changed check boxes and combo boxes first the confirmation (K21), in the confirmation cancel | | SettingsDialog.qml:96-100, 275-279 |
| The key left of the 1 (DE `^`, US `` ` ``, AZERTY `²`) | toggle PTT: transmit, the next press receive. Recognized by its position, not by its character; the dead-key accent does not end up in the next field | everywhere in the app | ptt_key.h:1-9; main.cpp:263-271 |

There are no other shortcuts. The tooltip of the PTT names the key („PTT (^)“, Main.qml:2702). External control runs through rigctld, MIDI and the MX Creative Console, not through the keyboard.

### 6.2 Focus

Order = order in the QML tree (Qt default, Tab and Shift+Tab). The splitter is reachable with Tab on purpose (`activeFocusOnTab`). Fusion shows the focus through `highlightedOutline` and `focus_inner`. After a frequency input the field gives up the focus, so that the arrow keys tune again. Likewise every combo box in the main window gives up the focus as soon as its list closes: CtlChoice, ANT RX, ANT TX, Band, Mode, Filter, NR, HW AGC and squelch in the sidebar, the EQ preset and the unit at the frequency field (`popup.onClosed`). After a choice the arrow keys tune again instead of changing the value of the combo box. The open list is still operated with the arrow keys, Enter and Esc. Fields in the settings window apply with Enter or on a change of focus; closing the window does neither, which is why it asks when an input is open (4.6, K21).

### 6.3 Mouse

- **Waterfall/spectrum**: cross cursor; a click tunes to the frequency under the pointer; the mouse wheel tunes in steps.
- **S9 line in the large band scope** (requested by the author, 18 Dec 2026): a grip of 4 px above and below the line, 8 px like the splitter; over it the cursor is the vertical double arrow and the pointer tooltip names the gesture. Dragging spreads the scale: the bottom edge stays, ref. level and range follow so that S9 sits under the pointer (range in 1 dB, ref. level in 0.5 dB, both within the limits of their controls, which follow; ref. level −20 to +40 dB since 18 Dec 2026 (before ±20, then +30 the same day), at the top as far as the detail view, so that S9 reaches the top edge). With Shift only the ref. level moves. Double click on the line: 0 dB and 60 dB. A press on the line never tunes. While dragging the tooltip shows ref. level and range, the Max Hold line is cleared once after letting go. To the rig at most every 80 ms. The Umfang control steps in 1 dB (was 5). Only where the S9 line is drawn (level scale, 5.4). Main.qml (`s9Grab`), WaterfallItem::s9Drag.
- **VFO line in the large band scope and in the IF half of the detail view** (VfoDrag.qml; suggested by a user, requested by the author, 27 Dec 2026): a grip of 4 px on either side of the line, over it and while dragging the cursor is the horizontal double arrow. From 4 px of movement on the press is a drag, below that it stays a click. The line stays under the pointer and the VFO follows until the button is released, on the grid of the step of the large frequency display (`Radio::stepHz`; „Frequenz am Mauszeiger“ applies to the click only), to the rig at most every 80 ms, with the last value on release. The scale of the moment of grabbing applies to the whole drag, because on a direct band the LO, and with it the image, may jump. In the band scope the pointer tooltip shows the frequency tuned to, also when it is switched off otherwise; where the S9 line crosses, the S9 line goes first. Not in CENT (there the image moves with the VFO), not on the air, not in RADE (leaving the DIGI segment switches the mode) and not with the VFO lock: then there is no grip, and a drag under way ends where the VFO is. In the detail view the image stands still at the frequency it was grabbed at while line and filter move through it (`TraceItem` `anchorHz`, each waterfall row at its own frequency); an edge without data stays empty, and on release the VFO is in the middle again. The fine tuning view keeps click and wheel only.
- **Mouse wheel in general** (StepWheel.qml): mouse and touchpad, in whole notches of 120 units; partial steps are accumulated, momentum after letting go (Magic Mouse, trackpad) does not count. On sliders: one step per notch, with Shift ten.
- **Frequency digits**: upper half +1, lower half −1, the mouse wheel turns the digit.
- **Long press** (800 ms): RIT/XIT to 0, Clr, memory keys.
- **Double click** on the splitter: default.
- **Spot strip**: hand cursor, a click tunes or carries out the action of the tag.
- Only Fusion itself draws hover feedback (3.3). No hover effects of our own. One exception (requested by the author, 16 Dec 2026): a memory receiver (K24) is heard while the pointer rests on it, and the audio icon on its speaker button turns `good` meanwhile.
- **Memory receiver**: the speaker button under it (a click or a tap with the finger) holds its audio, a second one lets go; a long press on „MR1“ stores the VFO in it. The same for mouse and finger, so no touch variant (6.8).

### 6.4 Drag and drop

None. Only sliders, splitters, the scroll bar and the S9 and VFO lines (6.3) are dragged.

### 6.5 Tooltips

Almost every control has a tooltip that says in a few words what happens: a short phrase rather than a whole sentence, details in brackets, e.g. „PTT (^)“ or „Peak Hold (erneut wählen = löschen)“; the manual explains the rest (shortened by the author, 16 Dec 2026). Longer only where a warning has to name a cause and a remedy (connection warning, Main.qml `linkHint`). Delays in 3.11. Fields with content show no tooltip (`hovered && text === ""`, VfoBlock.qml:100).

### 6.6 Feedback, errors, empty and loading states

- **Errors** appear in the status bar in `warnStrong`, at most 520 wide, shortened; plus the status dot (`good` connected, `warn` in between, `bad`/`border` disconnected). No error popups during operation. Without a connection error the field shows why the last transmission was refused (`transmit.note`, e.g. „… liegt auf der Mittlere Bake“), also with the Transmit section closed; it goes as soon as transmitting works again (requested by the author, 14 Dec 2026).
- **Warnings** in the settings dialog as the second line of the hint row in `warn`.
- **Loading**: no spinner. Text in the waterfall „Rig wird geöffnet …“ (5.3), measured values show "–" and the meter row opacity 0.5.
- **Empty**: measured values "–", memory keys „M1 · leer“, waterfall hint.
- **Without effect in the data modes** (USB-D, LSB-D, CW-D, CW-R-D; requested by the author, 23 Dec 2026): disabled and additionally at opacity 0.55, because the frame alone is hard to see. In the Audio area everything but the VU meter, in Transmit everything but CW WPM, the Voice-Keyer, in the columns MIC, AF Mute, Mic Mute, VOX and Roger beep/CW ID. The opacity sits on the outermost element only, so it never adds up. The tooltip „Datenmodi: ohne Wirkung, der Ton geht unbearbeitet hinaus“ over the Audio and Transmit area names the reason; the voice keyer says it in its note. The settings stay; the tiles of the status area show "off" and cannot be operated. PWR, ALC and the PTT timer keep working and stay normal.
- **Disabled** otherwise: only the frame changes (3.2); in the start window with an expired registration the window cannot be closed.
- **Confirmation**: „Kopiert“ (copied) for 2 s in the error report. Otherwise the display itself confirms (a button changes its color as soon as the device reports it).

### 6.7 Persistence

Everything the user sets survives a restart (`QtCore.Settings`, on Windows in `~/StyXmtr/StyXmtr.ini`):

| Group | Content | Source |
|---|---|---|
| `ui` | theme, spot rows, height of spectrum/waterfall, smoothing, hidden modes, layout 1/2, full screen, language | Theme.qml:21-44; translations.cpp:63 |
| `ui/window` | width, height, x, y, maximized. If the position is no longer on a screen, the system decides | Main.qml:23-48 |
| `ui/sections` | open sections, division spectrum/waterfall | Main.qml:293 |
| `ui/memoryRx` | the memory receivers MR1 … MR8 (K24), JSON `receivers` (frequency, mode, filter, NR, squelch, on); column shown, receivers unfolded (`shown`, `receiversOpen`). How many are shown is in `ui` (`memoryReceivers`) | MemoryRxColumn.qml, Theme.qml |
| `ui/memories`, `ui/detail`, `ui/smeter`, `ui/mmplot`, `ui/beaconplot`, `ui/frequencyEntry` | state of the respective sections, unit of the frequency field | see `category:` in qml/ |
| `hamdrm`, `ui/hamdrmWindow` | how to send (`tx`: mode, QAM, width, RS, size, quality), pictures to send with their ticks, Repeat and interval; size and place of the window; `receive`: whether Receive is on | file_modem.cpp, hamdrm.cpp, FileModemWindow.qml |
| `altmodem`, `ui/altWindow` | the same for the ALT-Modem (`tx`: stage, size, quality), and `receive`: whether Receive is on | file_modem.cpp, alt_modem.cpp, FileModemWindow.qml |
| `ui/transcription`, `ui/transcriptionWindow` | model, language, Save text, Own TX; size and place of the window. Whether the transcription ran is not remembered: after a start it is off, so that no large model loads unasked | TranscriptionWindow.qml |

### 6.8 Touch

No touch variant: no layout of its own, no finger sizes. The mouse wheel handling takes mouse and touchpad, not the touch screen. Whoever builds a touch version has to design anew; this document gives no values for it.

---

## 7. Content and language

### 7.1 Tone

- German is the source language in the code (`qsTr("…")`), translated into English, Spanish, French, Italian and Portuguese (`src/app/i18n/styxmtr_*.ts`). Chosen under Settings > Darstellung; "system" follows the operating system (translations.cpp:13-14, 75-77). Switching takes effect at once, without a restart (`retranslate`).
- In German the informal **du**, short sentences, active voice: „Erscheint die Bake 500 Hz zu tief, trägst du +500 ein.“ ("If the beacon appears 500 Hz too low, you enter +500.")
- Hints say what happens, not what it is called internally. Numbers and limits are in the text („Erlaubt sind −100000 bis +100000 Hz“, "−100000 to +100000 Hz are allowed").
- Radio terms are not explained (the audience is radio amateurs): RIT, XIT, VOX, AGC, squelch, split, S9.

### 7.2 Labels

- Buttons: a noun or a technical abbreviation, not a verb in the infinitive ("Auto notch", "Roger beep", "AF Mute", "Clr").
- **Buttons and combo box values in the main window are the same in all languages, English, and have no `qsTr`** (requested by the author, 4 Dec 2026): sidebar, section buttons, tabs of the device control, values of the combo boxes ("Off", "coarse", "FIX (fixed edges)"), buttons in Audio, Memory, voice keyer ("M1 · empty"), Recording, Transcription (also `Copy` and `Clear` in its window), Tune, MM beacon, CW Decoder, Detail, status bar ("Connect", "Disconnect", "Settings"). Titles, labels to the left of sliders and combo boxes, hints, tooltips, dialogs and the whole settings dialog stay translated. The texts are the earlier English translations ("Roger beep", "Auto notch", "Mic Mute"); "AF-Set 1" stays written like that.
- Technical abbreviations and device terms are the same in all languages: "MIC", "AF", "PTT", "VFO A", "S/N", "PO", "ALC".
- A state in the title in parentheses: "Audio (AF-Set 1)".
- Hyphenated compounds: "AF-Set", "Voice-Keyer", "S-Plot", "Baken-Sync.".
- Ellipsis with the character "…" (U+2026), with a space before it: „Rig wird geöffnet …“.
- A missing value: "–" (en dash U+2013), for example "S –", "– dBm".
- A list in one row: "  ·  " (two spaces, middle dot U+00B7, two spaces). Empty memories: „M1 · leer“.
- Minus sign in hints and values: "−" (U+2212); input fields accept "-" and "−".

### 7.3 Numbers and units

**Rule: numbers follow the language chosen in StyXmtr**, not the system setting, and do so the same way everywhere: German "10.489.800,000 kHz", "0,0 dB"; English "10,489,800.000 kHz", "0.0 dB". Decimal and thousands separators come from the locale of the language.

- QML formats every displayed number with `Theme.num(value, decimals)` (Theme.qml:59-62). Dates, times, sorting and the decimal sign in fields use `Theme.locale`. When the language changes, all displays recompute at once.
- C++ sets `QLocale::setDefault` when the language changes (translations.cpp:40); drawn texts (frequency scale, peaks, file sizes) use `QLocale()`.
- Frequencies in the large frequency display (K12), the downlink/uplink line below the band scope („Downlink 10 489,800 000 MHz, Uplink 2 400,300 000 MHz“, MHz with six decimals, in this line since 23 Dec 2026 in groups of three as well: third argument of `Theme.freq`) and the status bar group with a no-break space instead of the language's thousands separator; the decimal sign follows the language (`Theme.freq(value, decimals)`, requested by the author, 21 Dec 2026). Input fields accept the spaces.
- Exceptions, on purpose: file names, network protocols (HSModem spots) and the error report keep the point; internal keys.
- Input fields accept point and comma; the placeholder shows the format of the language.
- Unit with a space after the number ("0 dB", "0,768 MS/s"). Exception: percent directly at the number ("100%", CtlSlider.qml:15).
- Decimals: status bar and downlink/uplink MHz with 6, pointer frequency kHz with 3, band edges and peaks MHz with 3, sample rate MS/s with 3, levels and dB values with 1.
- Time in the time plot: UTC, HH:MM.

---

## 8. Assets

### 8.1 Icons

See 3.10. Source `src/app/icons/*.svg`, drawn within the project, no third-party license. Format SVG (source) and PNG 1×/2×/3× (built in). Copy in `styleguide/assets/icons/`.

### 8.2 Logo and program icon

| File (`styleguide/assets/logo/`) | Pixels | Use |
|---|---|---|
| logo_dark.png | 640 × 560, without alpha, dark blue background | „Über“ in the dark theme |
| logo_light.png | 640 × 560, background `#ffffff` | „Über“ in the light theme |
| icon_256.png | 256 × 256 | window icon (main.cpp:138) |
| styxmtr.ico | 16 to 256 | Windows program and installer |
| styxmtr.icns | 16 to 512@2x | macOS |

No vector source. Colors as pixel samples (`color.logo`): background `#14214d` (corner) / `#1a2a5f` (surface), planet `#e08a2c`, planet light `#f3b36b`, shadow `#885327`, cap `#d5bea6`, orbit rings `#929cbf` / `#97a2b6`, moon `#bfc7d7` / `#99a4b7`, "Sty" `#dbe2ff` / `#5f6d86`, "Xmtr" `#f3b36b` / `#e08a2c` (dark / light). Logo orange and logo blue are at the same time the console colors "on" and "off". In the program 128 × 112, `PreserveAspectFit`, `smooth`, `mipmap`. The logo belongs to the project and must **not** be taken over into other apps (see APPLY.md).

### 8.3 Fonts

Segoe UI and Consolas belong to Microsoft, come with every Windows and must not be passed on. They are therefore not in the repository. On macOS and Linux StyXmtr takes the system font and, as mono, the fixed system font.

### 8.4 Pictures

Manual pictures: `docs/images/` (made with `tst_app manualShots`). Reference photos of the app: [screenshots/](screenshots/) (made with `styleguide/tools/refshots.sh`).

| File | Content |
|---|---|
| main_dark.png, main_light.png | main window 1280 × 800, simulator connected |
| main_dark_tx.png, main_light_tx.png | 1280 × 1000, PTT on (On Air, red PTT) |
| all_dark.png, all_light.png | 1280 × 1400, all sections open |
| layout2_dark.png, layout2_light.png | layout 2 |
| offline_dark.png, offline_light.png | without a connection (empty state, error in the status bar) |

The StyleGallery shows the states of single building blocks (normal, hovered, pressed, selected, disabled): `styleguide/screenshots/gallery/components_*.png`.

---

## 9. Consistency rules

Every rule can be checked against the code. The `R` numbers serve as references in reviews.

| # | Rule | Check |
|---|---|---|
| R1 | Every color in QML comes from `Theme` or is a token in `tokens.json`. New literals only with a new token. | `python -I design/check_tokens.py` |
| R2 | The values in `qml/Theme.qml` equal `color.theme` in `tokens.json`. | `check_tokens.py` |
| R3 | No style sheet and no `background:` of our own on buttons, fields, sliders. States only through `palette`, `checked`, `highlighted`. | review; exception: the PTT underlay (K4) |
| R4 | "On" (device state) = `checked: on; highlighted: on`, not `checkable` (the blue frame, since 18 Dec 2026). "Selected" = `highlighted: checked`, the same look. A solid colored face only for the PTT while transmitting. | review |
| R5 | Labels in `dim`, values in `text`. | review, gallery |
| R6 | Red (`tx`, `bad`, `warnStrong`) only for transmitting, overload, errors. Green only for "connected, locked, good". | review |
| R7 | Spectrum, waterfall, detail view and time plots in scope style use the fixed display colors (3.4), the same in both themes. | `check_tokens.py` |
| R8 | Spacing only from the series in 3.7, sizes from 3.8; control rows 24 high, 6 apart. Rows of buttons and combo boxes are 6 apart everywhere, in the sidebar as in the sections. | review |
| R9 | Number columns have a fixed width from the text width of the longest value (`TextMetrics`). | review |
| R10 | Font sizes only from 3.6; set no font family except `Fonts.mono`. | review |
| R11 | No animations, transitions or hover effects. | `grep -n "Behavior\|Transition\|NumberAnimation" src/app/qml` returns nothing |
| R12 | Fill spectrum and waterfall without antialiasing (31 ms per frame on the Pi, waterfall_item.cpp:471-475). | review |
| R13 | Every visible text in `qsTr()`; technical abbreviations stay untranslated. Exception: buttons and combo box values in the main window, fixed in English without `qsTr` (7.2). | `tools/translations.py` |
| R14 | Every setting is remembered (6.7). | review |
| R15 | Scrollable areas: ScrollBar 20 wide, always visible on overflow. | review |
| R16 | Displayed numbers only through `Theme.num` (QML) or `QLocale()` (C++), never `toFixed` or a fixed locale. | `check_tokens.py` (step 6) |

---

## 10. Implementation patterns

### 10.1 In the program

| Layer | File | Role |
|---|---|---|
| Style | main.cpp:162 | `QQuickStyle::setStyle("Fusion")` before loading |
| Color roles, numbers | qml/Theme.qml | singleton, `dark`, 29 roles, settings `ui`, `num()` and `locale` (7.3) |
| Palette | Main.qml:83-95 | `palette` of the `ApplicationWindow` from `Theme` |
| Fonts | ui_fonts.h | `Fonts.mono` (Consolas or the fixed system font) |
| Building blocks | qml/Ctl*.qml, Meter.qml, Section.qml, FrequencyDisplay.qml, SplitHandle.qml, SpotStrip.qml, HintRow.qml, LinePlot.qml, StepWheel.qml, VfoDrag.qml, PeakHold.qml | recurring elements (chapter 5) |
| Custom drawing | waterfall_item.cpp/.h, trace_item.cpp/.h | QQuickPaintedItem with QPainter |
| Icons | icons/*.svg → PNG at build time | CMakeLists.txt:248-249, tools/render_icons.qml |
| Texts | i18n/*.ts, translations.cpp | languages, switching at run time |

### 10.2 For taking over (style guide toolkit)

`styleguide/` contains everything needed to use the look without the app code:

| Path | Content |
|---|---|
| `styleguide/theme/StyleGuide/` | QML module `StyleGuide`: theme singleton, 20 building blocks `Sg…`, `SgScope` (C++), `SgFonts`, CMake |
| `styleguide/theme/StyleHelper.h` | Fusion + palette for Qt Widgets |
| `styleguide/theme/styxmtr-{dark,light}.qss` | small QSS for our own roles in Qt Widgets |
| `styleguide/tokens.css`, `tokens.h`, `tokens.qss` | tokens for the web, C++, QSS |
| `styleguide/assets/` | icons, logo |
| `styleguide/preview/` | StyleGallery (CMake project), built with `build_windows.cmd` |

### 10.3 One source for all token files

`styleguide/tools/gen_tokens.py` is the **only** source of all tokens. It writes `design/tokens.json`, `styleguide/tokens.css`, `tokens.h`, `tokens.qss`, `theme/styxmtr-*.qss` and `theme/StyleGuide/Theme.qml`. It reads the Fusion state colors from `styleguide/tools/fusion_derived.json` (measured by Qt with `fusion_derive.qml`).

```
python -I styleguide/tools/gen_tokens.py     # all token files anew
python -I design/check_tokens.py             # code against tokens.json
```

### 10.4 What a rebuild needs

- Qt Quick: the folder `styleguide/theme/StyleGuide`, set Fusion, `SgWindow` as the window. Details in APPLY.md.
- Qt Widgets: `StyleHelper.h` + `tokens.h` + QSS.
- Without Qt: `tokens.css` or `tokens.json`, plus chapters 3, 5 and the drawing rules 5.1 to 5.7.

---

## 11. Known inconsistencies

| # | Place | State |
|---|---|---|
| 11.1 | **ToolTip colors** `#3c3c3c` / `#d4d4d4` come from the Windows system palette, not from StyXmtr, and are the same in both themes. On macOS, Linux or with another Windows theme they can differ. | ⚠ unclear |
| 11.2 | **Comment against picture**: Theme.qml:53 called the ComboBox 30 px high, rendered 24. Since 4 Dec 2026 `controlRow` is 24 and the comment is right. | done |
| 11.3 | **Decimal separators** were mixed until 3 Dec 2026 (`toFixed`, fixed `de_DE`, system language). Since then uniform according to the chosen language (7.3, R16). Remaining: "100%" without a space (intended, CtlSlider.qml:15). | fixed 3 Dec 2026 |
| 11.4 | **Scroll bars in the settings dialog** faded out until 5 Dec 2026 (Fusion default). Since the settings window (4.6) they stay on overflow as in the main window (Main.qml:713, 1395; SettingsDialog.qml:143). | fixed 5 Dec 2026 |
| 11.5 | **Comment against code**: Main.qml:719 "8 → 16 px", code `x: 8`; the 16 come about with the section margin of 8. | noted |
| 11.6 | **Frame rate of spectrum and waterfall** depends on the sample rate, not on a timer (5.9). The setting „Geschwindigkeit“ (speed) only changes the waterfall rows, not the frame rate of the trace. Not measured again over the network (bridge). | partly ⚠ unclear |
| 11.7 | **Fusion sizes and base font** only measured on Windows 11 at 100 %. On macOS and Linux/Pi heights that depend on the text change. | ⚠ unclear outside Windows |
| 11.8 | **PTT underlay** (K4) is the only background of our own under a Fusion button. In Qt Widgets (StyleHelper) it is missing; the button looks lighter there while transmitting. | on purpose, deviation in the toolkit |
| 11.9 | **Unused roles** paneAlt, power, txIdle, txPane are in the theme but used nowhere. | reserve |
| 11.10 | **SgScope** in the toolkit makes one waterfall row per pass; the speed steps are missing there. | simplification in the toolkit |
| 11.11 | **Pixel comparison** of toolkit against original only for the sidebar and the status bar (as of 2 Dec); the AF-Set row and the MIC slider (since the evening of 2 Dec) are missing in the StyleGallery. | gap in the toolkit |
| 11.12 | **Logo colors** are pixel samples from PNG (no vector source). | measured |
| 11.13 | **Detail marker**: DetailView, the beacon waterfall and the memory receivers (K24, since 16 Dec 2026) set the color `#ff503c` as a literal instead of through a token name (DetailView.qml:109; RigControls.qml:774; MemoryRxColumn.qml); the value is `vfoMarker`. | deviation from R1 (literal), value correct |
| 11.14 | **Confirmation in the settings window** (K21, 7 Dec 2026) exists only in the program; it is missing in the toolkit (`Sg…`, StyleGallery). | gap in the toolkit |
| 11.15 | **Color swatch and gradient bar** (K22, K23, 8 Dec 2026) exist only in the program, on the page „Farbschemata“; they are missing in the toolkit (`Sg…`, StyleGallery). | gap in the toolkit |
| 11.17 | **Memory column** with the memory receivers (K24, 16 Dec 2026) exists only in the program; it is missing in the toolkit (`Sg…`, StyleGallery). | gap in the toolkit |
| 11.16 | **Windows of the MM beacon** (DX spots, history, viewer, QO-100 Info) were plain `Window`s without the palette of the program until 13 Dec 2026; their buttons came out light in the dark theme. Since then all windows of their own are `SideWindow`s (4.3). | fixed 13 Dec 2026 |

---

## 12. Design maintenance

The binding rules are in [CONTRIBUTING.md](../CONTRIBUTING.md) in the project root, section "Design rules". In short:

- Before every change to the user interface, layout, texts, colors or behavior, read this document and `tokens.json`.
- Enter new values in `styleguide/tools/gen_tokens.py` first, run `gen_tokens.py`, then use them in the code.
- Record every design change in the same step here, in `tokens.json`, if needed in `screenshots/`, and in [CHANGELOG.md](CHANGELOG.md).
- At the end `python -I design/check_tokens.py` and one sentence on the consistency check.
- Update `APPLY.md` after design changes as well.
