# Carrying the StyXmtr design over to another project

This guide is written for another Claude Code project. It only needs the `design/` folder and, if the target uses Qt, the `styleguide/` folder from StyXmtr. You do not need StyXmtr's source code.

[DESIGN.md](DESIGN.md) (the description) and [tokens.json](tokens.json) (all values) are authoritative. Where this guide and DESIGN.md disagree, DESIGN.md wins.

## 0. Decide first

1. **Which mode?** A = align an existing app, B = a new app in the same style.
2. **Which framework does the target use?** That decides whether you copy building blocks (Qt Quick), adapt through a helper (Qt Widgets) or carry over the meaning (everything else, see section 3).
3. **Which themes?** StyXmtr has dark (the default), light and "system". Take over both, or document why not.

## 1. Mode A: adapting an existing app

### 1.1 Inventory of the target app

Before you change anything, set up a table in the target project:

| Target element | File | Current colors/sizes | Design component (DESIGN.md 5) | Deviation stays? |
|---|---|---|---|---|

Collect for it:
- every color literal (hex, rgb(), named colors) with its location,
- every font size, font family, spacing and radius,
- every recurring control (buttons, fields, combo boxes, sliders, check boxes, tabs, tables, status bar, dialogs),
- every custom drawing surface (charts, displays).

### 1.2 Mapping target component → design component

| The target has … | take from DESIGN.md |
|---|---|
| an ordinary button | K1 |
| a button that shows a device state | K3 (blue frame like a selected button) |
| a button for one of several fixed choices | K2 (highlighted, cannot be deselected) |
| a transmit or danger button | K4 (only for actual transmitting) |
| navigation between sections | K5 section button |
| drop-down, text field, number field | K6 |
| label + combo box in one row | K7 |
| label + slider + value | K8 |
| label + check box | K10 |
| level or fill indicator | K11 meter |
| a large number/frequency | K12 |
| a group with a title | K13 Section |
| status bar, live state, hint | K14 |
| a splitter between two areas | K17 |
| spectrum, waterfall, time plot | K19 and DESIGN.md 5.1 to 5.7 |
| small side views that run alongside the main view | K24 memory receive windows (column at the left edge, a quarter each) |

Whatever has no counterpart (a table, for example; StyXmtr has no data table) you build anew from the tokens: background `field`, row text `text` 12 px, header `dim`, separators 1 px `border`, selection `highlight` with `highlightText`. Record the new component as a deviation in the target project.

### 1.3 Order

1. **Set up the tokens in one place.** A theme layer in the target (file, singleton, CSS variables) with the roles from `color.theme` per theme, plus `font`, `space`, `size`, `radius`, `opacity`. No component touches a color directly.
2. **Base style.** Window background, base font 12 px system font, text colors `text`/`dim`. With Qt: Fusion + palette.
3. **Controls** in the order K1, K6, K8, K10, K3, K2, K4 (the most frequent first). Implement the state tables from DESIGN.md 5 completely: normal, hovered, pressed, focus, selected, disabled.
4. **Layout building blocks**: Section (K13), status bar (K14), sidebar 250 px wide, spacing 4/6/8/10.
5. **Displays**: meter, frequency, then the custom drawing surfaces with the fixed display colors.
6. **Finishing**: texts according to DESIGN.md 7, tooltips, behavior according to 6, only "On Air" animated.

### 1.4 Acceptance

- [ ] No color literal outside the theme layer (a check script after the pattern of `design/check_tokens.py`).
- [ ] Window background `#1a1a20` / `#ffffff`, status bar 26 high in `#121217` / `#d4d4dc`.
- [ ] Button 24 high, radius 2, gradient `#44444f` → `#383841` (dark), border `#131317`.
- [ ] Selected button `#393b49` with border `#6388dd` (dark).
- [ ] Device state "on" = blue frame like a selected button (`#393b49`, border `#6388dd`); PTT while transmitting in solid `tx`.
- [ ] Labels `dim`, values `text`, base font 12 px.
- [ ] Meter with a 1 px gap, off 25 %, peak 20 s.
- [ ] Spectrum `#060a1a`, trace `#78d2eb`, fill 70 % → 22 %; waterfall with 161 steps, newest line at the top.
- [ ] Only one animation.
- [ ] Both themes photographed side by side and compared with `design/screenshots/`; deviations in a list.

## 2. Mode B: creating a new app

### 2.1 Set up first

1. **Theme/tokens**: the roles from `color.theme` (dark/light), the palette mapping `color.palette`, the display colors `color.scope`, `font`, `space`, `size`, `radius`, `opacity`, `motion`. With Qt Quick: simply take over `styleguide/theme/StyleGuide`.
2. **Window frame** according to DESIGN.md 4.1: main column (stretches) | 12 px | sidebar 250 | 16 px | ScrollBar 20, below that the status bar 26. Everything above the status bar scrolls together.
3. **Settings** in Qt as a window of their own, like a small main window (DESIGN.md 4.6): button bar at the top, line and page title, margins as in the main window, no status bar, every page scrolls, hint rows (K14). Closing with an input that has not been applied yet asks (K21: Apply, Discard, Cancel). Where a second window is not possible (web apps such as LogRunner), as a modal popup, at most 700 × 520 (`dialogMaxWidth`, `dialogMaxHeight`), 40 margin to the window.
4. **Persistence** of window, theme, language and every setting (DESIGN.md 6.7).

### 2.2 Adding new components to the system

- First check whether K1 to K19 are enough. Usually a new "component" is just a row of a label (`dim`, 128) and a control, spacing 6, 32 high.
- A truly new component gets: purpose, sizes from `size`/`space`, all states, colors only from tokens. Document first, then build.
- Color only according to the state rule (blue on/selected, red transmitting/too much, green good, yellow-orange in between).

## 3. Framework mapping

Do not port the code; carry over the meaning.

| Reference concept (StyXmtr) | Qt Quick | Qt Widgets | Web (HTML/CSS/JS) | Flutter | Dear ImGui |
|---|---|---|---|---|---|
| Theme singleton + palette | `StyleGuide.Theme` + `SgWindow` | `StyleHelper::apply` (QPalette) | CSS variables from `styleguide/tokens.css`, `[data-theme="light"]` | `ThemeData` + `ColorScheme`, an own `ThemeExtension` for the roles | `ImGuiStyle.Colors[]` from `tokens.json` |
| Fusion states (gradient, frame, light edge) | automatic | automatic | `linear-gradient` top→bottom, `border:1px`, `box-shadow: inset 0 0 0 1px #1effffff` | `BoxDecoration` with `LinearGradient`, `Border`, inner line via `foregroundDecoration` | flat with `color.fusion.*`; gradient ⚠ not possible without custom drawing |
| Layout containers (RowLayout, GridLayout, ColumnLayout) | the same | `QHBoxLayout`, `QGridLayout` | Flexbox / Grid with `gap` | `Row`, `Column`, `Table` | `SameLine`, tables |
| Scroll area, ScrollBar 20 | `ScrollView` + `ScrollBar` | `QScrollArea` | `overflow:auto`, `::-webkit-scrollbar{width:20px}` | `Scrollbar(thickness:20, thumbVisibility:true)` | `ScrollbarSize = 20` |
| Custom drawing (waterfall, spectrum) | `QQuickPaintedItem` / `SgScope` | `QWidget::paintEvent` + QPainter | `<canvas>` 2D, `imageSmoothingEnabled=false`, `ImageData` for the lines | `CustomPainter` | `ImDrawList` + texture |
| Canvas plot (LinePlot) | `Canvas` | QPainter | `<canvas>` | `CustomPainter` | `ImPlot` or DrawList |
| Icons 16 px, tinted | `icon.source` + `icon.color` | `QIcon` from PNG, tinted with `QPainter::CompositionMode_SourceIn` | inline SVG with `stroke="currentColor"` | `ImageIcon` with `color` | texture atlas, tint |
| Font: system font 12 px, mono Consolas | set nothing | set nothing | `font: 12px system-ui, "Segoe UI", sans-serif`; mono `Consolas, ui-monospace, monospace` | `TextTheme` 12, `fontFamily` empty | load the system font as TTF ⚠ (license, DESIGN.md 8.3) |
| Scaling: logical px, Qt HiDPI | automatic | automatic | CSS px, `devicePixelRatio` for the canvas | logical pixels | `FontGlobalScale`, DPI yourself |
| Tooltips with a delay | `ToolTip.delay` | `QToolTip` (global delay) | `title` or an own tooltip with `setTimeout` | `Tooltip(waitDuration:)` | `IsItemHovered(DelayNormal)` |
| Persistence `QtCore.Settings` | `Settings` | `QSettings` | `localStorage` | `shared_preferences` | own INI |
| The only animation, "On Air" | `SequentialAnimation` | `QPropertyAnimation` | `@keyframes` 1.2 s linear alternate | `AnimationController` | time-based alpha |

Record elements that cannot be reproduced as a deviation in the target project, with the reason, for example "Fusion gradient flat in ImGui, because it is not possible without custom drawing".

## 4. What must not be taken over

- **Domain logic**: the Pluto connection, DSP, beacon detection, rigctld, MIDI, the MX Creative Console, registration, band plans as data. Only their appearance is part of the design.
- **App-specific texts**: hints, tooltips, error messages, labels such as "Baken-Sync." or "AF-Set". Take over the rules from DESIGN.md 7, not the sentences.
- **StyXmtr's logo and program icon** (DESIGN.md 8.2), and not the logo colors as a trademark either.
- **The fonts** Segoe UI and Consolas as files (Microsoft license).
- The contents of `design/screenshots/` only for comparison, not as images in the target app.

## 5. Prompt for the target project

```
Take over the design of StyXmtr. The only source is the folder
<path>/design/ (DESIGN.md, tokens.json, screenshots/) and, if the target
uses Qt, <path>/styleguide/. Read DESIGN.md completely first, then APPLY.md.

Mode: <A: align an existing app | B: new app>. Target framework: <…>.

Steps:
1. Set up the inventory of the target app (APPLY.md 1.1) and the mapping
   table (1.2), and show them to me before you change any code.
2. Set up one central theme layer with all tokens from tokens.json, dark
   and light. No color, size or font outside this layer.
3. Components in the order from APPLY.md 1.3, with all states.
4. Custom drawing surfaces according to DESIGN.md 5.1 to 5.7.
5. Carry over framework differences according to APPLY.md 3; document parts
   that cannot be reproduced as deviations.
6. Take over no domain logic, no texts and no logo from StyXmtr (APPLY.md 4).
7. Acceptance according to APPLY.md 1.4, photograph both themes, list the
   deviations.
Never estimate values: if a value is not in tokens.json, ask.
```
