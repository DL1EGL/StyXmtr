"""Typeset the StyXmtr manuals as PDF - in the style of the LogRunner manuals.

    python tools/build_manual_pdf.py [de en es fr it pt]   (no argument: all)

Adapted from LogRunner's tools/build_manual_pdf.py. The PDFs
end up in dist/ (StyXmtr_Handbuch_<version>.pdf etc.) and belong in the
GitHub release, not in the repository. The Inter font comes with LogRunner.

Needs `markdown`, `pypdf` and `pypdfium2`. They do not belong in the venv;
fetch them with `pip install --target <folder> markdown pypdf pypdfium2 pillow` and
include them via PYTHONPATH.

Steps per language as in LogRunner: markdown produces HTML with title page,
table of contents and back cover, headless Chrome prints twice or more (page
numbers in the table of contents from the print before), pypdf adds the bookmarks
afterwards, pypdfium2 counts empty pages.
"""

from __future__ import annotations

import html
import re
import subprocess
import sys
import tempfile
import unicodedata
from datetime import datetime
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
CHROME = Path(r"C:\Program Files\Google\Chrome\Application\chrome.exe")
FONTS = REPO.parent / "LogRunner" / "website" / "wp-theme" / "logrunner" / "assets" / "fonts"
LOGO = REPO / "src" / "app" / "images" / "icon_256.png"

MONATE = {
    "de": "Januar Februar März April Mai Juni Juli August September Oktober November Dezember",
    "en": "January February March April May June July August September October November December",
    "es": "enero febrero marzo abril mayo junio julio agosto septiembre octubre noviembre diciembre",
    "fr": "janvier février mars avril mai juin juillet août septembre octobre novembre décembre",
    "it": "gennaio febbraio marzo aprile maggio giugno luglio agosto settembre ottobre novembre dicembre",
    "pt": "janeiro fevereiro março abril maio junho julho agosto setembro outubro novembro dezembro",
}

TEXTE = {
    "de": {
        "datei": "docs/HANDBUCH.md",
        "ziel": "dist/StyXmtr_Handbuch_{version}.pdf",
        "dach": "Pluto-Transceiver · Windows · macOS",
        "claim": "Transceiver für QO-100 und die direkten Bänder",
        "unter": "Handbuch",
        "inhalt": "Inhalt",
        "kapitel": "Kapitel",
        "abb": "Abb.",
        "fehlt": "Abbildung fehlt:",
        "stand": "Stand {monat} {jahr}",
        "sprachen": "6 Sprachen",
        "download": "Download",
        "download_text": "Aktuelle Beta unter „Releases“.",
        "kontakt": "Kontakt",
        "kontakt_text": "Fragen & Fehlerberichte",
        "support": "Unterstützen",
        "support_text": "Ein virtueller Kaffee hilft der Weiterentwicklung.",
    },
    "en": {
        "datei": "docs/MANUAL.md",
        "ziel": "dist/StyXmtr_Manual_{version}.pdf",
        "dach": "Pluto transceiver · Windows · macOS",
        "claim": "Transceiver for QO-100 and the direct bands",
        "unter": "User manual",
        "inhalt": "Contents",
        "kapitel": "Chapter",
        "abb": "Fig.",
        "fehlt": "Image missing:",
        "stand": "As of {monat} {jahr}",
        "sprachen": "6 languages",
        "download": "Download",
        "download_text": "Current beta under “Releases”.",
        "kontakt": "Contact",
        "kontakt_text": "Questions & bug reports",
        "support": "Support",
        "support_text": "A virtual coffee helps further development.",
    },
    "es": {
        "datei": "docs/MANUAL_ES.md",
        "ziel": "dist/StyXmtr_Manual_ES_{version}.pdf",
        "dach": "Transceptor Pluto · Windows · macOS",
        "claim": "Transceptor para QO-100 y las bandas directas",
        "unter": "Manual de usuario",
        "inhalt": "Contenido",
        "kapitel": "Capítulo",
        "abb": "Fig.",
        "fehlt": "Falta la imagen:",
        "stand": "{monat} de {jahr}",
        "sprachen": "6 idiomas",
        "download": "Descarga",
        "download_text": "Beta actual en «Releases».",
        "kontakt": "Contacto",
        "kontakt_text": "Preguntas y errores",
        "support": "Apoyar",
        "support_text": "Un café virtual apoya el proyecto.",
    },
    "fr": {
        "datei": "docs/MANUAL_FR.md",
        "ziel": "dist/StyXmtr_Manuel_FR_{version}.pdf",
        "dach": "Transceiver Pluto · Windows · macOS",
        "claim": "Transceiver pour QO-100 et les bandes directes",
        "unter": "Manuel d’utilisation",
        "inhalt": "Sommaire",
        "kapitel": "Chapitre",
        "abb": "Fig.",
        "fehlt": "Image manquante :",
        "stand": "{monat} {jahr}",
        "sprachen": "6 langues",
        "download": "Téléchargement",
        "download_text": "Bêta actuelle sous « Releases ».",
        "kontakt": "Contact",
        "kontakt_text": "Questions et bugs",
        "support": "Soutenir",
        "support_text": "Un café virtuel soutient le projet.",
    },
    "it": {
        "datei": "docs/MANUAL_IT.md",
        "ziel": "dist/StyXmtr_Manuale_IT_{version}.pdf",
        "dach": "Ricetrasmettitore Pluto · Windows · macOS",
        "claim": "Ricetrasmettitore per QO-100 e le bande dirette",
        "unter": "Manuale d’uso",
        "inhalt": "Indice",
        "kapitel": "Capitolo",
        "abb": "Fig.",
        "fehlt": "Immagine mancante:",
        "stand": "{monat} {jahr}",
        "sprachen": "6 lingue",
        "download": "Download",
        "download_text": "Beta attuale in “Releases”.",
        "kontakt": "Contatto",
        "kontakt_text": "Domande e segnalazioni",
        "support": "Supporto",
        "support_text": "Un caffè virtuale aiuta lo sviluppo.",
    },
    "pt": {
        "datei": "docs/MANUAL_PT.md",
        "ziel": "dist/StyXmtr_Manual_PT_{version}.pdf",
        "dach": "Transcetor Pluto · Windows · macOS",
        "claim": "Transcetor para o QO-100 e as bandas diretas",
        "unter": "Manual do utilizador",
        "inhalt": "Índice",
        "kapitel": "Capítulo",
        "abb": "Fig.",
        "fehlt": "Imagem em falta:",
        "stand": "{monat} de {jahr}",
        "sprachen": "6 idiomas",
        "download": "Download",
        "download_text": "Beta atual em “Releases”.",
        "kontakt": "Contacto",
        "kontakt_text": "Perguntas e erros",
        "support": "Apoiar",
        "support_text": "Um café virtual apoia o projeto.",
    },
}


CSS = """
@font-face { font-family: "Inter"; font-weight: 100 900; font-style: normal;
  src: url("{FONT1}") format("woff2"); unicode-range: U+0000-00FF, U+0131, U+0152-0153,
  U+02BB-02BC, U+02C6, U+02DA, U+02DC, U+2000-206F, U+20AC, U+2122, U+2190-2199, U+2212, U+25B8-25BE; }
@font-face { font-family: "Inter"; font-weight: 100 900; font-style: normal;
  src: url("{FONT2}") format("woff2");
  unicode-range: U+0100-024F, U+0259, U+1E00-1EFF, U+2020, U+20A0-20AB, U+20AD-20CF, U+2113, U+2C60-2C7F, U+A720-A7FF; }

:root {
  --navy: #14214d; --navy-light: #1f316f; --navy-deep: #0a1233; --on-navy: #c9d1ee;
  --accent: #e08a2c; --accent-dark: #b8651a; --accent-light: #f3b36b;
  --ink: #1c2233; --body: #3d4559; --muted: #8a91a5;
  --surface: #f2f5fa; --box: #f6f8fd; --rule: #dee3ec; --box-rule: #cfd8f0;
}

@page {
  size: A4; margin: 19mm 17mm 18mm 17mm;
  @bottom-left { content: "StyXmtr · {UNTER} · {VERSION}"; font: 7.4pt "Inter", sans-serif;
                 color: #8a91a5; letter-spacing: .02em; }
  @bottom-right { content: counter(page) " / " counter(pages); font: 7.4pt "Inter", sans-serif;
                  color: #8a91a5; }
}
@page cover { margin: 0; @bottom-left { content: none; } @bottom-right { content: none; } }

* { box-sizing: border-box; }
html { -webkit-print-color-adjust: exact; print-color-adjust: exact; }
body { margin: 0; font-family: "Inter", "Segoe UI", sans-serif; font-size: 9.6pt;
       line-height: 1.5; color: var(--body); font-feature-settings: "cv11", "ss01"; }
strong, b { color: var(--ink); font-weight: 650; }
a { color: var(--navy-light); text-decoration: none; }
p { margin: 0 0 2.4mm; orphans: 2; widows: 2; }
ul, ol { margin: 0 0 2.6mm; padding-left: 5mm; }
li { margin-bottom: .9mm; orphans: 2; widows: 2; }
li::marker { color: var(--accent); }
/* Die Trennlinien zwischen den Kapiteln ersetzt der Seitenumbruch; eine Linie
   am Seitenende machte sonst eine leere Seite. */
hr { display: none; }

/* ---------- Titelseite ---------- */
.cover { page: cover; position: relative; width: 210mm; height: 296.6mm; overflow: hidden;
         break-after: page; background: #fff; }
.cover-top { height: 296.6mm; box-sizing: border-box; padding: 22mm 18mm 0; color: #fff; position: relative;
             background: linear-gradient(135deg, #14214d 0%, #1a2a5f 55%, #1f316f 100%); }
/* Das Logo 25 % kleiner (Nutzer, 13.10.2026): 62 -> 46,5 mm, die Mitte bleibt
   an derselben Stelle (rechts 14 + 7,75 mm, oben 12 + 7,75 mm). */
.cover-bird { position: absolute; right: 21.75mm; top: 19.75mm; width: 46.5mm; }
.kicker { font-size: 7.6pt; font-weight: 700; letter-spacing: .17em; text-transform: uppercase;
          color: var(--accent); }
.cover .kicker { color: var(--accent-light); }
.wordmark { font-size: 46pt; font-weight: 800; letter-spacing: -.035em; line-height: 1;
            margin: 6mm 0 3mm; color: #fff; }
.claim { font-size: 14pt; font-weight: 400; color: var(--on-navy); }
.cover-title { margin-top: 14mm; font-size: 25pt; font-weight: 700; letter-spacing: -.02em; color: #fff; }
.cover-title::before { content: ""; display: block; width: 22mm; height: 1.1mm; border-radius: 1mm;
                       background: var(--accent); margin-bottom: 5mm; }
.cover-shot { position: absolute; left: 18mm; right: 18mm; top: 128mm; }
.cover-shot img { width: 100%; display: block; border-radius: 2.2mm; border: .3mm solid #cfd8f0;
                  box-shadow: 0 1mm 2mm rgba(10,18,51,.10), 0 7mm 14mm -4mm rgba(10,18,51,.38); }
.cover-chips { position: absolute; left: 18mm; right: 18mm; bottom: 22mm; display: flex; gap: 2.5mm;
               flex-wrap: wrap; }
.chip { border: .35mm solid var(--box-rule); background: var(--box); border-radius: 8mm;
        padding: 1.3mm 3.6mm; font-size: 8pt; font-weight: 600; color: var(--navy); }
.cover-foot { position: absolute; left: 18mm; right: 18mm; bottom: 10mm; display: flex;
              justify-content: space-between; border-top: .3mm solid var(--rule); padding-top: 2.6mm;
              font-size: 7.8pt; color: var(--muted); }

/* ---------- Inhaltsverzeichnis ---------- */
.toc-page { break-after: page; }
.toc-page h2.toc-head { font-size: 21pt; font-weight: 800; color: var(--navy); letter-spacing: -.02em;
                        margin: 1.5mm 0 0; break-before: auto; }
.toc-page .rule { width: 22mm; height: 1.1mm; border-radius: 1mm; background: var(--accent); margin: 4mm 0 6mm; }
.toc { columns: 2; column-gap: 9mm; font-size: 8.1pt; line-height: 1.27; }
.toc .t2 { break-inside: avoid; break-after: avoid; display: flex; gap: 2.2mm; align-items: baseline;
           margin: 3.2mm 0 1.2mm; font-weight: 700; color: var(--navy); font-size: 9.2pt; }
.toc .t2:first-child { margin-top: 0; }
.toc .t2 .n { color: var(--accent); font-weight: 800; min-width: 6mm; }
.toc .t3 { display: flex; gap: 1.5mm; align-items: baseline; padding-left: 8.2mm; margin: .7mm 0;
           color: var(--body); break-inside: avoid; }
.toc a { color: inherit; display: flex; gap: 1.5mm; flex: 1; align-items: baseline; }
.toc .lbl { flex: 0 1 auto; }
.toc .dots { flex: 1; border-bottom: .25mm dotted #b9c1d6; transform: translateY(-.8mm); min-width: 3mm; }
.toc .pg { color: var(--muted); font-variant-numeric: tabular-nums; font-weight: 500; }
.toc .t2 .pg { color: var(--navy); font-weight: 700; }

/* ---------- Kapitel ---------- */
h1, h2, h3, h4, h5 { color: var(--navy); line-height: 1.25; break-after: avoid; }
h2.chapter { break-before: page; margin: 0 0 1mm; font-size: 22pt; font-weight: 800;
             letter-spacing: -.02em; }
h2.chapter .kicker { display: block; margin-bottom: 2.5mm; font-size: 7.8pt; }
h2.chapter .kicker .num { color: var(--accent); }
h2.chapter::after { content: ""; display: block; width: 22mm; height: 1.1mm; border-radius: 1mm;
                    background: var(--accent); margin: 4mm 0 6mm; }
h3 { font-size: 13pt; font-weight: 750; margin: 8mm 0 2.5mm; padding-bottom: 1.6mm;
     border-bottom: .3mm solid var(--rule); letter-spacing: -.01em; }
h3 .n { color: var(--accent); margin-right: 1.6mm; }
h4 { font-size: 10.4pt; font-weight: 700; margin: 6mm 0 2mm; padding-left: 2.6mm;
     border-left: .9mm solid var(--accent); }
h5 { font-size: 9.6pt; font-weight: 700; margin: 4mm 0 1.5mm; }

code { font-family: "Cascadia Mono", Consolas, monospace; font-size: 8.4pt; color: #1f316f;
       background: var(--surface); padding: 0 .5mm; border-radius: .8mm; }
pre { background: var(--box); border: .3mm solid var(--box-rule); border-left: 1mm solid var(--navy-light);
      border-radius: 0 1.6mm 1.6mm 0; padding: 3mm 3.6mm; font-size: 8.2pt; line-height: 1.45;
      white-space: pre-wrap; overflow-wrap: break-word; break-inside: avoid; margin: 0 0 3mm; }
pre code { background: none; padding: 0; color: #1c2233; }

table { border-collapse: collapse; width: 100%; font-size: 8.5pt; line-height: 1.4; margin: 1mm 0 4mm; }
thead { display: table-header-group; }
tr { break-inside: avoid; }
th { text-align: left; color: var(--navy); font-weight: 700; background: var(--surface);
     border-bottom: .45mm solid var(--navy); padding: 1.6mm 2.2mm; vertical-align: bottom; }
td { border-bottom: .3mm solid var(--rule); padding: 1.5mm 2.2mm; vertical-align: top; }
td:first-child { color: var(--ink); font-weight: 600; }

blockquote { margin: 1mm 0 4mm; padding: 3.2mm 4.2mm; background: var(--box);
             border: .3mm solid var(--box-rule); border-left: 1.2mm solid var(--accent);
             border-radius: 0 1.8mm 1.8mm 0; color: #2b3450; break-inside: avoid; }
blockquote p:last-child { margin-bottom: 0; }

figure { margin: 3mm 0 5mm; break-inside: avoid; }
figure img { display: block; max-width: 100%; margin: 0 auto; border-radius: 1.8mm;
             border: .3mm solid var(--box-rule);
             box-shadow: 0 .6mm 1.2mm rgba(10,18,51,.08), 0 4mm 9mm -3mm rgba(10,18,51,.28); }
figcaption { font-size: 7.9pt; color: var(--muted); margin-top: 2.6mm; line-height: 1.4; }
figcaption b { color: var(--accent-dark); font-weight: 700; margin-right: 1.4mm; }
.fehlt { border: .35mm dashed var(--accent); color: var(--accent-dark); padding: 3mm; font-size: 8.6pt;
         border-radius: 1.6mm; }

/* ---------- Rueckseite ---------- */
.back { page: cover; break-before: page; width: 210mm; height: 296.6mm; position: relative;
        background: linear-gradient(135deg, #14214d 0%, #1a2a5f 55%, #1f316f 100%); color: var(--on-navy); }
/* Ebenfalls 25 % kleiner: 80 -> 60 mm, Unterkante wie vorher bei 142 mm. */
.back-bird { position: absolute; left: 50%; top: 82mm; width: 60mm; transform: translateX(-50%); }
.back-word { position: absolute; left: 0; right: 0; top: 150mm; text-align: center; color: #fff;
             font-size: 30pt; font-weight: 800; letter-spacing: -.03em; }
.back-claim { position: absolute; left: 0; right: 0; top: 166mm; text-align: center; font-size: 11pt; }
.back-cols { position: absolute; left: 18mm; right: 18mm; bottom: 34mm; display: grid;
             grid-template-columns: 1.25fr 1fr 1fr; gap: 8mm; border-top: .3mm solid rgba(255,255,255,.18);
             padding-top: 7mm; font-size: 8.8pt; line-height: 1.45; }
.back-cols .kicker { color: var(--accent-light); margin-bottom: 2.2mm; display: block; }
.back-cols b { color: #fff; font-size: 10.4pt; display: block; margin-bottom: .8mm; }
.back-foot { position: absolute; left: 18mm; right: 18mm; bottom: 12mm; text-align: right;
             font-size: 7.6pt; color: #8f9ac4; }
"""


def version() -> str:
    text = (REPO / "CMakeLists.txt").read_text(encoding="utf-8")
    projekt = re.search(r"project\(\w+\s+VERSION\s+([\d.]+)", text)
    vorab = re.search(r'set\(STYXMTR_PRERELEASE\s+"([^"]*)"', text)
    assert projekt and vorab, "keine Version gefunden"
    return projekt.group(1) + vorab.group(1)


def slug(text: str) -> str:
    """The same anchor that the toc module of `markdown` produces."""
    text = unicodedata.normalize("NFKD", text).encode("ascii", "ignore").decode("ascii")
    text = re.sub(r"[^\w\s-]", "", text).strip().lower()
    return re.sub(r"[-\s]+", "-", text)


def kapitel_teilen(titel: str) -> tuple[str, str, bool]:
    """'4. Funktionen' -> ('04', 'Funktionen', True); 'Anhang: Daten' -> ('Anhang', 'Daten', False)."""
    nummer = re.match(r"^(\d+)\.\s+(.*)$", titel)
    if nummer:
        return f"{int(nummer.group(1)):02d}", nummer.group(2), True
    anhang = re.match(r"^([^:]{2,20}):\s+(.*)$", titel)
    if anhang:
        return anhang.group(1), anhang.group(2), False
    return "", titel, False


def rumpf_setzen(md_text: str, worte: dict) -> tuple[str, list[tuple[int, str, str]], int, int]:
    import markdown

    # The title page takes care of title, date and separator line at the start.
    start = md_text.find("\n## ")
    md_text = md_text[start + 1 :] if start >= 0 else md_text
    # Sub-items in the manuals are indented three spaces (below
    # "1. "); `markdown` wants four, otherwise the list becomes running text.
    md_text = re.sub(r"^ {2,3}(?=(?:[*-]|\d+\.) )", "    ", md_text, flags=re.MULTILINE)

    umwandler = markdown.Markdown(
        extensions=[f"markdown.extensions.{n}" for n in ("tables", "fenced_code", "sane_lists", "toc", "attr_list")],
        extension_configs={"markdown.extensions.toc": {"toc_depth": "2-6"}},
    )
    rumpf = umwandler.convert(md_text)

    gezaehlt = {"n": 0, "fehlt": 0}

    def bild(treffer: re.Match[str]) -> str:
        quelle, alt = treffer.group("src"), treffer.group("alt")
        # Images live next to the manuals (docs/images/<language>), so that they
        # also show on GitHub; a path from the root still works.
        pfad = (REPO / "docs" / quelle.replace("./", "")).resolve()
        if not pfad.exists():
            pfad = (REPO / quelle.replace("./", "")).resolve()
        if not pfad.exists():
            # A missing image does not count in the numbering.
            gezaehlt["fehlt"] += 1
            return f'<p class="fehlt">{worte["fehlt"]} {alt}</p>'
        gezaehlt["n"] += 1
        return (
            f'<figure><img src="{pfad.as_uri()}" alt="{alt}">'
            f"<figcaption><b>{worte['abb']} {gezaehlt['n']}</b>{alt}</figcaption></figure>"
        )

    rumpf = re.sub(r'<p><img alt="(?P<alt>[^"]*)" src="(?P<src>[^"]+)"\s*/?></p>', bild, rumpf)

    # Cross references in the Markdown are written by hand in GitHub style
    # ("audio-zuweisung--das-mischpult", "livenet-über-mehrere-pcs"); `markdown`
    # builds the anchors without umlauts and without double hyphens.
    ids = set(re.findall(r'id="([^"]+)"', rumpf))

    def verweis(treffer: re.Match[str]) -> str:
        ziel = html.unescape(treffer.group(1))
        if ziel not in ids and slug(ziel) in ids:
            ziel = slug(ziel)
        return f'href="#{ziel}"'

    rumpf = re.sub(r'href="#([^"]+)"', verweis, rumpf)

    eintraege: list[tuple[int, str, str]] = []

    def kapitel(treffer: re.Match[str]) -> str:
        anker, inhalt = treffer.group(1), treffer.group(2)
        nummer, titel, gezaehlt_ = kapitel_teilen(html.unescape(re.sub("<[^>]+>", "", inhalt)))
        eintraege.append((2, anker, inhalt))
        if gezaehlt_:
            dach = f'{worte["kapitel"]} <span class="num">{nummer}</span>'
        else:
            dach = html.escape(nummer)
        return (
            f'<h2 class="chapter" id="{anker}"><span class="kicker">{dach}</span>'
            f"{html.escape(titel)}</h2>"
        )

    rumpf = re.sub(r'<h2 id="([^"]+)">(.*?)</h2>', kapitel, rumpf)

    def abschnitt(treffer: re.Match[str]) -> str:
        anker, inhalt = treffer.group(1), treffer.group(2)
        eintraege.append((3, anker, inhalt))
        nummer = re.match(r"^(\d+\.\d+[a-z]?)\s+(.*)$", inhalt)
        if nummer:
            inhalt = f'<span class="n">{nummer.group(1)}</span>{nummer.group(2)}'
        return f'<h3 id="{anker}">{inhalt}</h3>'

    rumpf = re.sub(r'<h3 id="([^"]+)">(.*?)</h3>', abschnitt, rumpf)
    # Order in the document, not by level.
    eintraege.sort(key=lambda e: rumpf.find(f'id="{e[1]}"'))
    return rumpf, eintraege, gezaehlt["n"], gezaehlt["fehlt"]


def verzeichnis(eintraege: list[tuple[int, str, str]], seiten: dict[str, int]) -> str:
    zeilen = []
    for ebene, anker, inhalt in eintraege:
        text = html.unescape(re.sub("<[^>]+>", "", inhalt))
        seite = seiten.get(anker)
        # Placeholder as wide as the later number: the line break stays.
        pg = str(seite) if seite else "000"
        if ebene == 2:
            nummer, titel, gezaehlt = kapitel_teilen(text)
            n = f'<span class="n">{nummer}</span>' if gezaehlt else ""
            if not gezaehlt:
                titel = text
            zeilen.append(
                f'<div class="t2">{n}<a href="#{anker}"><span class="lbl">{html.escape(titel)}</span>'
                f'<span class="dots"></span><span class="pg">{pg}</span></a></div>'
            )
        else:
            zeilen.append(
                f'<div class="t3"><a href="#{anker}"><span class="lbl">{html.escape(text)}</span>'
                f'<span class="dots"></span><span class="pg">{pg}</span></a></div>'
            )
    return "".join(zeilen)


def seite_bauen(sprache: str, rumpf: str, toc: str, fassung: str) -> str:
    worte = TEXTE[sprache]
    heute = datetime.now().astimezone().date()
    monat = MONATE[worte.get("lang", sprache)].split()[heute.month - 1]
    stand = worte["stand"].format(monat=monat, jahr=heute.year)
    # Quick guides: chapters continue instead of starting on a new page, and a
    # tall image is scaled down to one page instead of being split.
    kurz = (
        "h2.chapter { break-before: auto; break-after: avoid; break-inside: avoid; margin-top: 9mm; }\n"
        "figure img { max-height: 228mm; width: auto; }\n"
        if worte.get("kurz")
        else ""
    )
    css = (
        CSS.replace("{FONT1}", (FONTS / "inter-latin-wght-normal.woff2").as_uri())
        .replace("{FONT2}", (FONTS / "inter-latin-ext-wght-normal.woff2").as_uri())
        .replace("{UNTER}", worte["unter"].replace('"', "'"))
        .replace("{VERSION}", fassung)
    ) + kurz
    chips = "".join(
        f'<span class="chip">{c}</span>'
        for c in ("Windows", "macOS", "ADALM-Pluto", "Pluto Plus", "QO-100", worte["sprachen"])
    )
    titel = f"""
<section class="cover">
  <div class="cover-top">
    <img class="cover-bird" src="{LOGO.as_uri()}" alt="">
    <div class="kicker">{html.escape(worte["dach"])}</div>
    <div class="wordmark">StyXmtr</div>
    <div class="claim">{html.escape(worte["claim"])}</div>
    <div class="cover-title">{html.escape(worte["unter"])}</div>
  </div>
  <div class="cover-chips">{chips}</div>
  <div class="cover-foot"><span>StyXmtr {fassung} (Beta)</span><span>{stand}</span></div>
</section>
<section class="toc-page">
  <div class="kicker">StyXmtr {fassung}</div>
  <h2 class="toc-head">{html.escape(worte["inhalt"])}</h2>
  <div class="rule"></div>
  <div class="toc">{toc}</div>
</section>
"""
    rueckseite = f"""
<section class="back">
  <img class="back-bird" src="{LOGO.as_uri()}" alt="">
  <div class="back-word">StyXmtr</div>
  <div class="back-claim">{html.escape(worte["claim"])}</div>
  <div class="back-cols">
    <div><span class="kicker">{worte["download"]}</span><b>github.com/DL1EGL/StyXmtr</b>{html.escape(worte["download_text"])}</div>
    <div><span class="kicker">{worte["kontakt"]}</span><b>Robert Breuer, DL1EGL</b>info@dl1egl.de<br>{html.escape(worte["kontakt_text"])}</div>
    <div><span class="kicker">{worte["support"]}</span><b>ko-fi.com/dl1egl</b>{html.escape(worte["support_text"])}</div>
  </div>
  <div class="back-foot">StyXmtr {fassung} (Beta) · {stand}</div>
</section>
"""
    return (
        f"<!doctype html><html lang='{worte.get('lang', sprache)}'><head><meta charset='utf-8'>"
        f"<title>StyXmtr – {html.escape(worte['unter'])}</title><style>{css}</style></head>"
        f"<body>{titel}<main>{rumpf}</main>{rueckseite}</body></html>"
    )


def drucken(html_datei: Path, pdf: Path) -> None:
    subprocess.run(
        [
            str(CHROME),
            "--headless",
            "--disable-gpu",
            "--no-pdf-header-footer",
            "--allow-file-access-from-files",
            "--run-all-compositor-stages-before-draw",
            "--virtual-time-budget=30000",
            f"--print-to-pdf={pdf}",
            html_datei.as_uri(),
        ],
        check=True,
        capture_output=True,
        timeout=600,
    )


def ankerseiten(pdf: Path) -> dict[str, int]:
    """Page (from 1) of every named anchor that Chrome writes into the PDF."""
    from pypdf import PdfReader

    leser = PdfReader(str(pdf))
    seiten: dict[str, int] = {}
    for name, ziel in leser.named_destinations.items():
        try:
            seiten[name.lstrip("/")] = leser.get_destination_page_number(ziel) + 1
        except (KeyError, ValueError, TypeError, AttributeError):
            # An anchor without a page (e.g. a target outside the tree).
            continue
    return seiten


def lesezeichen(pdf: Path, eintraege: list[tuple[int, str, str]], seiten: dict[str, int]) -> int:
    from pypdf import PdfReader, PdfWriter

    leser = PdfReader(str(pdf))
    schreiber = PdfWriter(clone_from=leser)
    vater = None
    gefunden = 0
    for ebene, anker, inhalt in eintraege:
        seite = seiten.get(anker)
        if not seite:
            continue
        text = html.unescape(re.sub("<[^>]+>", "", inhalt))
        gefunden += 1
        if ebene == 2:
            vater = schreiber.add_outline_item(title=text, page_number=seite - 1)
        else:
            schreiber.add_outline_item(title=text, page_number=seite - 1, parent=vater)
    schreiber.page_mode = "/UseOutlines"
    with open(pdf, "wb") as datei:
        schreiber.write(datei)
    return gefunden


def leere_seiten(pdf: Path) -> tuple[int, int]:
    import pypdfium2 as pdfium

    dokument = pdfium.PdfDocument(str(pdf))
    leer = 0
    for seite in dokument:
        bild = seite.render(scale=0.3).to_pil().convert("L")
        if sum(bild.histogram()[:200]) < 50:
            leer += 1
    seiten = len(dokument)
    dokument.close()
    return seiten, leer


def bauen(sprache: str, arbeit: Path) -> bool:
    worte = TEXTE[sprache]
    fassung = version()
    md_text = (REPO / worte["datei"]).read_text(encoding="utf-8")
    rumpf, eintraege, bilder, fehlend = rumpf_setzen(md_text, worte)

    html_datei = arbeit / f"handbuch-{sprache}.html"
    pdf = REPO / worte["ziel"].format(version=fassung)

    html_datei.write_text(
        seite_bauen(sprache, rumpf, verzeichnis(eintraege, {}), fassung), encoding="utf-8"
    )
    drucken(html_datei, pdf)
    nachher = ankerseiten(pdf)
    # The page numbers can push the table of contents onto one more page, which
    # moves everything behind it: print again until the numbers hold.
    for _ in range(3):
        seiten = nachher
        html_datei.write_text(
            seite_bauen(sprache, rumpf, verzeichnis(eintraege, seiten), fassung), encoding="utf-8"
        )
        drucken(html_datei, pdf)
        nachher = ankerseiten(pdf)
        verschoben = sum(1 for a, s in seiten.items() if nachher.get(a) != s)
        if verschoben == 0:
            break

    gefunden = lesezeichen(pdf, eintraege, nachher)
    anzahl, leer = leere_seiten(pdf)
    print(pdf.name)
    print(f"  {anzahl} Seiten, {pdf.stat().st_size // 1024} kB, leere Seiten: {leer}")
    print(f"  {bilder} Abbildungen" + (f", {fehlend} fehlen" if fehlend else ""))
    print(f"  {gefunden} von {len(eintraege)} Lesezeichen, Seitenzahlen verschoben: {verschoben}")
    return leer == 0 and gefunden == len(eintraege) and verschoben == 0


def main(argv: list[str]) -> int:
    sprachen = argv[1:] or list(TEXTE)
    ok = True
    with tempfile.TemporaryDirectory() as ordner:
        for sprache in sprachen:
            if not (REPO / TEXTE[sprache]["datei"]).exists():
                print(f"{TEXTE[sprache]['datei']} fehlt - {sprache} uebersprungen")
                continue
            ok = bauen(sprache, Path(ordner)) and ok
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
