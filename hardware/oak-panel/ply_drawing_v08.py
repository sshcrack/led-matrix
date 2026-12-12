#!/usr/bin/env python3
"""Drill sheet for the v0.8 plywood back (v08.py), in German like the v0.7 wood sheets.

Writes exports/v08/sperrholz-bohrplan.pdf:
  1  overview and page index
  2  shopping list
  3  order of work
  4  drill table, measured from the bottom-left corner
  5-10 full-size A4 templates, or 5-6 on A3 with --a3, with 10 mm overlap

View: from the wall side. The plywood lies on the table with its inner face (the side the panels
touch) DOWN and the top edge away from you; that is also how it lies on the face-down panels.
"""

import argparse
from collections import Counter
import math
from pathlib import Path

from reportlab.lib.pagesizes import A3, A4, landscape
from reportlab.lib.units import mm
from reportlab.pdfgen import canvas

import v08

ROOT = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
formats = parser.add_mutually_exclusive_group()
formats.add_argument("--mixed", action="store_true", help="Four A4 guide pages followed by two A3 templates")
formats.add_argument("--a3", action="store_true", help="A3 landscape with two full-size templates")
parser.add_argument("--output", type=Path)
args = parser.parse_args()
a3 = args.a3 or args.mixed
if args.output is None:
    suffix = "-v08-A4-A3" if args.mixed else "-v08-A3" if a3 else ""
    args.output = ROOT / "exports" / "v08" / f"sperrholz-bohrplan{suffix}.pdf"
paper = landscape(A3 if args.a3 else A4)
paper_name = "A3" if a3 else "A4"
args.output.parent.mkdir(parents=True, exist_ok=True)

E = v08.E
INK, GREY = (0, 0, 0), (0.45, 0.45, 0.45)
WHAT_DE = {"panel screw": "Panelschraube", "M3 halo": "Halo", "M3 pod": "Pi-Gehäuse", "M3 bumper": "Puffer",
           "M3 rail": "Schiene", "cable tie": "Kabelbinder", "vent": "Lüftung"}
MARK = {"panel screw": "P", "M3 halo": "H", "M3 pod": "G", "M3 bumper": "U", "M3 rail": "S", "cable tie": "K", "vent": "L"}

c = canvas.Canvas(str(args.output), pagesize=paper)
c.setTitle("v0.8 Sperrholz-Rückwand: Bohrplan")


def fmt(v):
    return f"{v:.1f}".rstrip("0").rstrip(".").replace(".", ",")


def txt(x, y, s, size=9, bold=False, anchor="left", colour=INK):
    c.setFillColorRGB(*colour)
    c.setFont("Helvetica-Bold" if bold else "Helvetica", size)
    {"left": c.drawString, "centre": c.drawCentredString, "right": c.drawRightString}[anchor](x * mm, y * mm, s)


def lines(x, y, rows, size=9, lead=4.6):
    """Rows starting with [x] (owned: grey, struck through), [ ] (buy: box) or [?] (check: orange)."""
    for r in rows:
        bold = r.startswith("## ")
        mark = r[:3] if r[:3] in ("[x]", "[ ]", "[?]") else None
        if mark:
            r = r[4:]
            colour = {"[x]": (0.55, 0.55, 0.55), "[ ]": INK, "[?]": (0.75, 0.38, 0.0)}[mark]
            c.setStrokeColorRGB(*colour)
            c.setLineWidth(0.6)
            c.rect(x * mm, (y - 0.4) * mm, 2.8 * mm, 2.8 * mm)
            if mark == "[x]":
                c.line((x + 0.5) * mm, (y + 1.1) * mm, (x + 1.2) * mm, (y + 0.2) * mm)
                c.line((x + 1.2) * mm, (y + 0.2) * mm, (x + 2.5) * mm, (y + 2.2) * mm)
            if mark == "[?]":
                txt(x + 0.75, y + 0.1, "?", size - 2, True, colour=colour)
            txt(x + 4, y, r, size, mark == "[ ]", colour=colour)
            if mark == "[x]":
                w = c.stringWidth(r, "Helvetica", size) / mm
                c.line((x + 4) * mm, (y + 1.1) * mm, (x + 4 + w) * mm, (y + 1.1) * mm)
        else:
            txt(x, y, r[3:] if bold else r, size + (1 if bold else 0), bold)
        y -= lead * (1.25 if bold else 1)
    return y


def header(title, sub):
    txt(285, 198, f"Seite {c.getPageNumber()}", 8, anchor="right", colour=GREY)
    txt(12, 198, title, 14, True)
    txt(12, 192, sub, 8.5, colour=(0.3, 0.3, 0.3))


def guide_page():
    # The first four pages use an A4 drawing grid. Never scale the drilling templates.
    if args.a3:
        scale = min(paper[i] / landscape(A4)[i] for i in (0, 1))
        c.scale(scale, scale)


FULL = 2 * E
OVER = 10.0
COLS, ROWS = (1, 2) if a3 else (2, 3)
TW = (FULL + (COLS - 1) * OVER) / COLS  # 196.5 wide
TH = (FULL + (ROWS - 1) * OVER) / ROWS  # 134.3 high
MX, MY = (18.5, 42.0) if a3 else (14.0, 40.0)  # page position of the tile's bottom-left corner


def mline(x0, y0, x1, y1, w=0.25, col=INK, dash=None):
    c.setLineWidth(w)
    c.setStrokeColorRGB(*col)
    c.setDash(*dash) if dash else c.setDash()
    c.line(x0 * mm, y0 * mm, x1 * mm, y1 * mm)
    c.setDash()



FIRST_TILE_PAGE = 5


def tile_map(x, y, cell, active=None):
    """Wall-side sheet positions, reading from top left."""
    width = 2 * cell if a3 else cell
    txt(x + COLS * width / 2, y + ROWS * cell + 3, "OBEN", 7, True, anchor="centre")
    for row in range(ROWS):
        for col in range(COLS):
            name = f"{'ABC'[row]}{col + 1}"
            page = FIRST_TILE_PAGE + row * COLS + col
            px, py = x + col * width, y + (ROWS - 1 - row) * cell
            c.setFillColorRGB(*((0.82, 0.90, 0.98) if name == active else (1, 1, 1)))
            c.setStrokeColorRGB(*GREY)
            c.setLineWidth(0.35)
            c.rect(px * mm, py * mm, width * mm, cell * mm, stroke=1, fill=1)
            txt(px + width / 2, py + cell * 0.55, name, 7, name == active, anchor="centre")
            txt(px + width / 2, py + cell * 0.18, f"A3 / {row+1}" if a3 else f"S. {page}", 6, anchor="centre")

holes = []  # (from_left, from_bottom, what, d)
for x, y, what, d in v08.ply_holes():
    holes.append((round(x + E, 1), round(y + E, 1), what, d))
wx0, wx1, wy0, wy1 = (v + E for v in v08.pod_window())

# --- Page 1: overview --------------------------------------------------------------------------
guide_page()
header(f"v0.8 Holzrückseite: Übersicht | Pappelsperrholz {fmt(2 * E)} x {fmt(2 * E)} x {fmt(v08.PLY_T)} mm",
       "Ansicht von der Wandseite: Innenseite (zu den Panels) liegt unten, Oberkante von dir weg. "
       "Maße ab der Ecke unten links, in mm.")
S = 0.43
ox, oy = 20, 18


def P(x, y):
    return ox + x * S, oy + y * S


c.setLineWidth(0.6)
c.setFillColorRGB(0.96, 0.9, 0.8)
c.rect(ox * mm, oy * mm, 2 * E * S * mm, 2 * E * S * mm, stroke=1, fill=1)
x0, y0 = P(wx0, wy0)
c.setFillColorRGB(1, 1, 1)
c.rect(x0 * mm, y0 * mm, (wx1 - wx0) * S * mm, (wy1 - wy0) * S * mm, stroke=1, fill=1)
txt(x0 + (wx1 - wx0) * S / 2, y0 + (wy1 - wy0) * S / 2, "Fenster (Stichsäge)", 6.5, anchor="centre")
for hx, hy, what, d in holes:
    px, py = P(hx, hy)
    c.setLineWidth(0.3)
    c.setStrokeColorRGB(*INK)
    c.setFillColorRGB(*((0.1, 0.1, 0.1) if what == "panel screw" else (1, 1, 1)))
    c.circle(px * mm, py * mm, (d if d >= 6 else 1.6 * max(d, 3)) / 2 * S * mm, stroke=1, fill=1)  # small holes enlarged
    if a3 or what != "cable tie":
        txt(px + 1.6, py + 1.2, MARK[what], 5.5, colour=GREY)
# dimension the window
for v, lbl in ((wx0, "x"), (wx1, "x")):
    px, _ = P(v, 0)
    txt(px, oy - 4, fmt(v), 6.5, anchor="centre")
for v in (wy0, wy1):
    _, py = P(0, v)
    txt(ox - 2, py - 1, fmt(v), 6.5, anchor="right")
txt(ox + E * S, oy + 2 * E * S + 3, "OBEN (zur Decke)", 8, True, anchor="centre")
lx = ox + 2 * E * S + 10
lines(lx, 170, [
    "## Löcher",
    f"P  Panelschraube: 16 x Ø {fmt(v08.PLY_HOLE)} (M3 x 30 mit Spiel ±1,3)",
    f"H  Halo-Teile: {sum(1 for h in holes if h[2] == 'M3 halo')} x Ø 3,5",
    f"G  Pi-Gehäuse: {sum(1 for h in holes if h[2] == 'M3 pod')} x Ø 3,5",
    f"S  Aufhängeschienen: {sum(1 for h in holes if h[2] == 'M3 rail')} x Ø 6 (Spiel zum Ausrichten)",
    f"U  Puffer: {sum(1 for h in holes if h[2] == 'M3 bumper')} x Ø 3,5",
    f"{'K' if a3 else 'o'}  Kabelbinder: {sum(1 for h in holes if h[2] == 'cable tie')} x Ø 4",
    f"L  Lüftung: {sum(1 for h in holes if h[2] == 'vent')} x Ø {fmt(v08.VENT_D)} (unten Luft rein, oben raus)",
    "",
    "## Fenster",
    f"{fmt(wx1 - wx0)} x {fmt(wy1 - wy0)} mm, links {fmt(wx0)}, unten {fmt(wy0)}.",
    "Ecken: Ø 8 an den Kreisen der Schablone vorbohren, dann aussägen.",
    "",
    "## Seiten",
    "S. 2  Einkaufsliste (abgehakt = vorhanden)",
    "S. 3  Zusammenbau in 10 Bildern",
    "S. 4  Bohrtabelle und Fenstermaße",
    "Schablonen: A3-Datei, Blatt 1 (A1) + 2 (B1)" if a3 else "S. 5-10  Schablonen A1 bis C2 (1:1)",
    "",
    "Die Übersicht ist verkleinert.",
    "Zum Übertragen die Schablonen verwenden.",
], 8.5, 4.3)
tile_map(lx + 2, 21, 15)

# --- Pages 2-3: shopping list and order of work ------------------------------------------------------
c.showPage()
guide_page()
n_m3_12 = sum(1 for *_, L, _ in v08.inside_screws() if L == 12.0)
n_m3_20 = sum(1 for *_, L, _ in v08.inside_screws() if L == 20.0)
n_ties = 2 * len(v08.BOARDS) + len(v08.FUSES) + 2  # one per fuse holder, two spare
header("Einkaufsliste", "Abgehakt + durchgestrichen = schon da (laut Bestellung/Inventar). Kästchen = kaufen. ? = nachsehen.")
lines(12, 181, [
    "## Holz & Werkzeug",
    f"[ ] Pappelsperrholz {fmt(v08.PLY_T)} mm, Zuschnitt {fmt(2 * E)} x {fmt(2 * E)} mm (lieber -1 als +1)",
    "[?] Holzbohrer Ø 2 / 3,5 / 4 / 6 / 8 / 10 mm, Stichsäge feines Blatt (Werkstatt?)",
    f"[x] Kabelbinder 2,5 x 200: {n_ties} + Zugentlastung",
    "[?] Doppelseitiges Schaumklebeband ca. 2 mm",
    "[?] Spanngurt mind. 1,6 m (hält die Panels beim Verschrauben)",
    "",
    "## Schrauben",
    "[ ] 16 x M3 x 30 ISO 7380 / DIN 912 (oder M3 x 40 von v0.7 auf 30 kürzen)",
    "[ ] 8 x Scheibe DIN 9021 3,2 x 9 (8 weitere vorhanden, 16 gebraucht)",
    f"[x] {n_m3_12} x M3 x 12 Linsenkopf (Halo, Gehäuse, Puffer)",
    f"[x] {n_m3_20} x M3 x 20 (Schienen)",
    f"[ ] {n_m3_20} x Scheibe DIN 9021 M4 (4,3 x 12) unter die Schienenschrauben",
    "[x] 4 x M2,5 x 10 (Pi ans Gehäusedach)",
    "[ ] 12 x M3 x 16 Linsenkopf DIN 7985, Kopf max. Ø 6 (10 Klemmen + 2 Buchse)",
    "",
    "## Elektrik",
    "[x] Netzteil GST160A24, Kycon-Buchse, C13-Kabel",
    "[x] 5 x Wandler HW-688, Pi 3B, MPC1119, Pro Micro, LED-Streifen",
    "[x] WAGO 221-413 + 221-415 (7 + 3 da)",
    "[x] 4 Sicherungshalter (2 gebraucht), Sicherung 7,5 A",
    "[ ] Flachsicherung 3 A (da sind nur 5 / 7,5 / 15 A)",
    "[x] 1000 µF 35 V, Widerstände 730 + 330 Ohm, Schrumpfschlauch",
    "[x] Litze 1,5 mm², Panel-Stromkabel, kurze Flachbandkabel",
    "[?] Litze 0,75 mm² rot + schwarz (Buchse, Wandler-Eingänge, Halo)",
    "[?] Dünne Litze 0,14-0,25 mm² (Signale)",
    "[?] Lötkolben + Lötzinn, Tuch als Unterlage, Testbrett",
    "[?] Gewebeband (HAT sichern)",
    "[ ] 2 x HUB75-Flachbandkabel 16-polig, 30 cm (Pi → linke Panels)",
], 9, 4.55)
lines(158, 181, [
    "## Druckaufträge (bestellt)",
    "1. Schienen, Puffer, 10 Schuhe, je 16 Plättchen 0,4 und 1,0 mm",
    "2. Pi-Gehäuse + 20 Röhrchen.  3. Acht Halo-Teile.",
    "Zusatz: 16 Plättchen 0,4 mm (insgesamt 32 dünne).",
    "",
    "## Rahmenklemmen (8 + 2 Reserve)",
    "[ ] Flachstahl 10 x 2 mm (ca. 15 cm)",
    "[ ] HSS-Bohrer Ø 2,5",
    "[ ] Gewindebohrer M3 + Windeisen",
    "[ ] Filzgleiter 1 mm",
    "[?] Sekundenkleber",
    "[?] PH1-Schraubendreher, Schaft Ø 4-5, mind. 45 mm",
    "[?] Messschieber, Fühlerlehre",
    "[?] Dünne harte Folie zum Ausgleichen",
    "",
    "## Schon da (nicht kaufen)",
    "[x] Diffusor, Alurahmen, Wandschrauben + Dübel",
    "",
    "## Vor der Fahrt",
    "Beide Wandschrauben auf Papier abdrücken.",
    "LED-Streifen mitnehmen!",
    "",
    "## Unterlagen",
    f"Bohrtabelle S. 4, Schablonen {paper_name}.",
    "Bildfolge + Draht für Draht: v08-workshop.html",
], 9, 4.55)

c.showPage()
guide_page()
header("Zusammenbau in 10 Schritten", "Wie bei IKEA: erst das Bild, dann die Zahl. Maße stehen auf der genannten Heft-Seite (v08-workshop). Geführt wird nach der Browser-Anleitung; dies ist die Übersicht.")

ORANGE, BLUE, GREEN, RED = (0.93, 0.55, 0.15), (0.2, 0.42, 0.85), (0.15, 0.55, 0.3), (0.8, 0.15, 0.15)
WOOD, LIGHT = (0.93, 0.85, 0.7), (0.92, 0.92, 0.92)


def stroke(col=INK, w=0.5):
    c.setStrokeColorRGB(*col)
    c.setLineWidth(w)


def rect(x, y, w, h, fill=None, col=INK, lw=0.5, r=0):
    stroke(col, lw)
    if fill:
        c.setFillColorRGB(*fill)
    if r:
        c.roundRect(x * mm, y * mm, w * mm, h * mm, r * mm, stroke=1, fill=1 if fill else 0)
    else:
        c.rect(x * mm, y * mm, w * mm, h * mm, stroke=1, fill=1 if fill else 0)


def seg(x1, y1, x2, y2, col=INK, lw=0.5, dash=None):
    stroke(col, lw)
    c.setDash(*dash) if dash else c.setDash()
    c.line(x1 * mm, y1 * mm, x2 * mm, y2 * mm)
    c.setDash()


def arrow(x1, y1, x2, y2, col=INK, lw=0.9):
    seg(x1, y1, x2, y2, col, lw)
    a = math.atan2(y2 - y1, x2 - x1)
    p = c.beginPath()
    p.moveTo(x2 * mm, y2 * mm)
    p.lineTo((x2 - 2.2 * math.cos(a - 0.45)) * mm, (y2 - 2.2 * math.sin(a - 0.45)) * mm)
    p.lineTo((x2 - 2.2 * math.cos(a + 0.45)) * mm, (y2 - 2.2 * math.sin(a + 0.45)) * mm)
    p.close()
    c.setFillColorRGB(*col)
    c.drawPath(p, stroke=0, fill=1)


def dot(x, y, r=0.8, fill=INK, col=None):
    stroke(col or fill, 0.4)
    c.setFillColorRGB(*fill)
    c.circle(x * mm, y * mm, r * mm, stroke=1, fill=1)


def screw(x, y, length=8, label=None):
    """Screw seen from the side, head up, with an IKEA-style count."""
    rect(x - 1.6, y, 3.2, 1.2, fill=(0.75, 0.75, 0.75), lw=0.4)
    seg(x, y, x, y - length, lw=1.1)
    for k in range(1, int(length / 1.3)):
        seg(x - 0.7, y - k * 1.3, x + 0.7, y - k * 1.3 - 0.5, lw=0.3)
    if label:
        txt(x + 2.5, y - length / 2 - 1, label, 8, True)


def person(x, y, s=1.0):
    dot(x, y + 5 * s, 1.5 * s, fill=(1, 1, 1), col=INK)
    p = c.beginPath()
    p.moveTo((x - 2.6 * s) * mm, y * mm)
    p.curveTo((x - 2.6 * s) * mm, (y + 3.4 * s) * mm, (x + 2.6 * s) * mm, (y + 3.4 * s) * mm, (x + 2.6 * s) * mm, y * mm)
    stroke(INK, 0.5)
    c.drawPath(p, stroke=1, fill=0)


def warn(x, y, s=4.5):
    p = c.beginPath()
    p.moveTo(x * mm, (y + s) * mm)
    p.lineTo((x - s * 0.58) * mm, y * mm)
    p.lineTo((x + s * 0.58) * mm, y * mm)
    p.close()
    stroke(INK, 0.6)
    c.setFillColorRGB(1, 0.85, 0.2)
    c.drawPath(p, stroke=1, fill=1)
    txt(x, y + 0.7, "!", s * 1.6, True, anchor="centre")


def board(x, y, s, fill=WOOD):
    rect(x, y, s, s, fill=fill, lw=0.6)


def tick(x, y, ok=True):
    col = GREEN if ok else RED
    if ok:
        seg(x - 1.4, y, x - 0.3, y - 1.2, col, 1.0)
        seg(x - 0.3, y - 1.2, x + 1.6, y + 1.5, col, 1.0)
    else:
        seg(x - 1.3, y - 1.3, x + 1.3, y + 1.3, col, 1.0)
        seg(x - 1.3, y + 1.3, x + 1.3, y - 1.3, col, 1.0)


def pic1(x, y):  # two landscape A3 sheets, stacked, grey band overlapping
    rect(x + 6, y + 24, 36, 16, fill=(1, 1, 1))
    rect(x + 6, y + 10, 36, 16, fill=(1, 1, 1))
    rect(x + 6, y + 24, 36, 2, fill=LIGHT, lw=0.2)
    txt(x + 9, y + 34, "A1", 8, True)
    txt(x + 9, y + 14, "B1", 8, True)
    for k in range(4):
        dot(x + 20 + k * 5, y + 33, 0.6)
        dot(x + 20 + k * 5, y + 17, 0.6)
    rect(x + 8, y + 3, 26, 2.4, fill=(0.2, 0.2, 0.2), lw=0.2)
    txt(x + 21, y + 0, "100 mm", 7, True, anchor="centre")
    tick(x + 39, y + 4)
    txt(x + 24, y + 42, "A3 quer, 100 %", 8, True, anchor="centre")


def pic2(x, y):  # mark and drill
    board(x + 6, y + 4, 30)
    for i in range(4):
        for j in range(4):
            dot(x + 10 + i * 7.3, y + 8 + j * 7.3, 0.7)
    rect(x + 30, y + 32, 14, 5, fill=(0.35, 0.35, 0.35), lw=0.3, r=1)
    rect(x + 38, y + 26, 4, 7, fill=(0.35, 0.35, 0.35), lw=0.3)
    seg(x + 31, y + 34.5, x + 22.2, y + 22.2, lw=1.0)
    txt(x + 1, y + 40, "Ø2", 8, True)
    arrow(x + 7, y + 41, x + 12, y + 41)
    txt(x + 13, y + 40, "Ø3,5-10", 8, True)
    person(x + 44, y + 6)
    person(x + 39, y + 6)


def pic3(x, y):  # outer parts on the inner face
    board(x + 12, y + 6, 28)
    for xx, yy, w, h in ((12, 32, 28, 2), (12, 6, 28, 2), (12, 6, 2, 28), (38, 6, 2, 28)):
        rect(x + xx, y + yy, w, h, fill=ORANGE, lw=0.2)
    rect(x + 18, y + 10, 2.6, 20, fill=(0.6, 0.6, 0.6), lw=0.3)
    rect(x + 31.4, y + 10, 2.6, 20, fill=(0.6, 0.6, 0.6), lw=0.3)
    rect(x + 22.5, y + 21, 7, 8, fill=(0.3, 0.3, 0.3), lw=0.3)
    screw(x + 4, y + 38, 5)
    txt(x + 0.5, y + 26, "24x", 8, True)
    txt(x + 0.5, y + 22.5, "M3x12", 6)
    screw(x + 46, y + 38, 8)
    txt(x + 42.5, y + 23, "6x", 8, True)
    txt(x + 41.5, y + 19.5, "M3x20", 6)


def pic4(x, y):  # Pi into the pod
    rect(x + 6, y + 14, 24, 22, fill=(0.3, 0.3, 0.3), lw=0.5)
    rect(x + 9, y + 18, 18, 13, fill=GREEN, lw=0.3)
    for k in range(10):
        dot(x + 10 + k * 1.6, y + 29.5, 0.35, fill=(0.9, 0.8, 0.3))
    txt(x + 18, y + 22, "1 Pi", 7, True, anchor="centre", colour=(1, 1, 1))
    rect(x + 32, y + 26, 14, 9, fill=(0.1, 0.35, 0.65), lw=0.3)
    txt(x + 39, y + 29, "2 HAT", 7, True, anchor="centre", colour=(1, 1, 1))
    arrow(x + 32, y + 30, x + 27, y + 27)
    screw(x + 10, y + 10, 5)
    txt(x + 13, y + 5, "4x M2,5x10", 8, True)


def pic5(x, y):  # electronics on the board
    board(x + 4, y + 4, 36, fill=(0.97, 0.93, 0.85))
    for k in range(5):
        rect(x + 7 + k * 6.6, y + 30, 5, 7, fill=BLUE, lw=0.2)
    for k in range(8):
        rect(x + 7 + (k % 4) * 8, y + 20 - (k // 4) * 6, 6, 4, fill=ORANGE, lw=0.2)
    rect(x + 8, y + 7, 7, 3, fill=(0.85, 0.2, 0.2), lw=0.2)
    rect(x + 18, y + 7, 7, 3, fill=(0.85, 0.2, 0.2), lw=0.2)
    txt(x + 27, y + 7.3, "2x Sich.", 6.5, True)
    txt(x + 42, y + 33, "5x", 8, True)
    txt(x + 42, y + 19, "8x", 8, True)
    txt(x + 42, y + 15.5, "WAGO", 6.5)
    txt(x + 4, y + 40.5, "Draht für Draht", 7.5, True, colour=BLUE)


def pic6(x, y):  # open test, step by step
    names = ("24 V", "Wandler", "Pi", "Panels", "Flachband")
    for k, n in enumerate(names):
        yy = y + 37 - k * 7.5
        rect(x + 6, yy - 2, 20, 6, fill=(1, 1, 1), lw=0.4, r=1)
        txt(x + 16, yy, n, 7.5, True, anchor="centre")
        tick(x + 30, yy + 1)
        if k:
            arrow(x + 16, yy + 5.5, x + 16, yy + 4.2, lw=0.5)
    warn(x + 41, y + 22, 7)
    txt(x + 41, y + 15, "stromlos", 7, True, anchor="centre")
    txt(x + 41, y + 11.5, "umstecken", 7, True, anchor="centre")


def pic7(x, y):  # lower the board onto the panels
    rect(x + 2, y + 4, 46, 6, fill=(0.2, 0.2, 0.2), lw=0.3)
    for k in range(4):
        rect(x + 6 + k * 12, y + 10, 2.4, 2, fill=(0.7, 0.7, 0.7), lw=0.2)
    rect(x + 2, y + 26, 46, 3, fill=WOOD, lw=0.4)
    for k in range(4):
        xx = x + 7.2 + k * 12
        rect(xx - 1.3, y + 20, 2.6, 6, fill=(1, 1, 1), lw=0.3)
        screw(xx, y + 30.5, 13)
    arrow(x + 50, y + 36, x + 50, y + 28)
    txt(x + 2, y + 40, "16x M3x30 + 16x Röhrchen", 7.5, True)


def pic8(x, y):  # closed back, long test
    rect(x + 4, y + 6, 32, 32, fill=WOOD, lw=0.5)
    rect(x + 4, y + 2, 32, 4, fill=(0.2, 0.2, 0.2), lw=0.3)
    for i in range(2):
        for j in range(2):
            dot(x + 8 + 24 * i, y + 10 + 24 * j, 0.8, fill=(0.6, 0.6, 0.6))
    c.setFillColorRGB(1, 1, 1)
    stroke(INK, 0.6)
    c.circle((x + 44) * mm, (y + 14) * mm, 5 * mm, stroke=1, fill=1)
    seg(x + 44, y + 14, x + 44, y + 17.5, lw=0.7)
    seg(x + 44, y + 14, x + 46.5, y + 14, lw=0.7)
    txt(x + 44, y + 5, "30 min", 8, True, anchor="centre")
    txt(x + 20, y + 22, "Testlauf", 8, True, anchor="centre")
    txt(x + 20, y + 17, "Bild · WLAN · Wärme", 6, anchor="centre")


def pic9(x, y):  # frame clamp, side cut
    rect(x + 4, y + 18, 30, 4, fill=(0.75, 0.75, 0.78), lw=0.4)
    rect(x + 4, y + 22, 3, 14, fill=(0.75, 0.75, 0.78), lw=0.4)
    rect(x + 7, y + 22, 24, 3, fill=(0.2, 0.2, 0.2), lw=0.3)
    rect(x + 7, y + 25, 34, 3, fill=WOOD, lw=0.4)
    rect(x + 28, y + 28, 12, 4, fill=(0.95, 0.6, 0.25), lw=0.4)
    rect(x + 26, y + 22, 8, 2, fill=(0.5, 0.5, 0.5), lw=0.3)
    screw(x + 36, y + 39, 16)
    txt(x + 4, y + 11, "8x Klemme + Plättchen", 8, True)
    txt(x + 4, y + 6.5, "Plättchen nach Maß (Heft S. 14)", 7)


def pic10(x, y):  # hang it
    seg(x + 4, y + 2, x + 4, y + 42, lw=1.2)
    for yy in (16, 32):
        rect(x + 4, y + yy - 0.6, 5, 1.2, fill=(0.6, 0.6, 0.6), lw=0.2)
        dot(x + 9, y + yy, 1.4, fill=(0.6, 0.6, 0.6), col=INK)
    rect(x + 14, y + 6, 5, 34, fill=WOOD, lw=0.4)
    arrow(x + 26, y + 22, x + 26, y + 32)
    txt(x + 28, y + 26, "13-14 mm", 8, True)
    arrow(x + 38, y + 32, x + 38, y + 22)
    txt(x + 26, y + 15, "erst hoch, dann ab", 7.5, True)


STEPS = [
    (pic1, "Schablonen", "Balken messen: genau 100 mm,\nsonst neu drucken.", "02"),
    (pic2, "Anzeichnen + bohren", "Auf den Panels nur prüfen, dann aufs\nHolz übertragen. Ø2 vor, aufbohren.", "02-03"),
    (pic3, "Teile anschrauben", "Halo-Teile, Puffer, Gehäuse.\nSchienen nach Papierstreifen.", "04"),
    (pic4, "Pi einbauen", "Erst Pi ans Dach, dann HAT.\nDC-Buchse ins Gehäuse.", "04, 06, 10-11"),
    (pic5, "Elektrik kleben", "Schaumband + 2 Binder je Wandler.\nDann Draht für Draht.", "03, 05-11"),
    (pic6, "Offen testen", "Test 1-5 aus Draht für Draht.\nUmstecken nur ohne Strom.", "13"),
    (pic7, "Holz auf die Panels", "Alle 16 locker, Fugen prüfen,\ndann über Kreuz fest.", "13"),
    (pic8, "30-min-Test", "Rückwand zu, vor dem Rahmen:\nBild, WLAN, Wärme prüfen.", "13"),
    (pic9, "Frontrahmen klemmen", "Trocken anpassen, Kopf flach\nin der Mulde, Filz drückt leicht.", "14"),
    (pic10, "Zu Hause", "Halo löten (Heft S. 12), dann\n13-14 mm hoch, einhängen, ab.", "12, 15"),
]
TW3, TH3 = 54.6, 85.0
for i, (pic, title, note, page) in enumerate(STEPS):
    tx, ty = 12 + (i % 5) * TW3, 186 - (i // 5 + 1) * TH3 - (i // 5) * 2
    rect(tx + 0.8, ty, TW3 - 1.6, TH3, col=(0.78, 0.78, 0.78), lw=0.4, r=2)
    txt(tx + 3, ty + TH3 - 11, str(i + 1), 22, True)
    txt(tx + TW3 - 3.5, ty + TH3 - 5, f"Heft S. {page}", 6.5, anchor="right", colour=GREY)
    txt(tx + TW3 - 3.5, ty + TH3 - 10, title, 8, True, anchor="right")
    pic(tx + 2, ty + 18)
    for k, row in enumerate(note.split("\n")):
        txt(tx + 3.5, ty + 11 - k * 3.8, row, 7)

warn(19, 9.3, 4)
txt(24, 9.8, "Vor jedem Umstecken: Stecker raus.   Nichts erzwingen.   Bohren mit einem Helfer, Verdrahten allein.", 8, True)

# --- Page 4: drill table ----------------------------------------------------------------------------
c.showPage()
guide_page()
header("Rückwand: Bohrtabelle", f"Wandansicht, Maße in mm ab Ecke unten links. Schablonen {paper_name} bei 100 %.")
txt(12, 10, f"Fenster: X {fmt(wx0)} bis {fmt(wx1)}, Y {fmt(wy0)} bis {fmt(wy1)}. Eckbohrungen Ø 8.", 8)
order = ["panel screw", "M3 rail", "M3 pod", "M3 halo", "M3 bumper", "cable tie", "vent"]
rows = sorted(holes, key=lambda h: (order.index(h[2]), h[1], h[0]))
col_w, per_col = 68, 34
for i, (hx, hy, what, d) in enumerate(rows):
    col, row = divmod(i, per_col)
    x = 12 + col * col_w
    y = 180 - row * 4.8
    if row == 0:
        txt(x, y + 5.5, "Nr", 7.5, True)
        txt(x + 7, y + 5.5, "Zweck", 7.5, True)
        txt(x + 33, y + 5.5, "Ø", 7.5, True, anchor="right")
        txt(x + 47, y + 5.5, "X links", 7.5, True, anchor="right")
        txt(x + 60, y + 5.5, "Y unten", 7.5, True, anchor="right")
    txt(x, y, f"{i + 1:>2}", 7.5)
    txt(x + 7, y, WHAT_DE[what], 7.5)
    txt(x + 33, y, fmt(d if d != v08.M3_CLEAR else 3.5), 7.5, anchor="right")
    txt(x + 47, y, fmt(hx), 7.5, anchor="right")
    txt(x + 60, y, fmt(hy), 7.5, anchor="right")

# --- Pages 5-10: templates at 1:1 ------------------------------------------------------------------
LABEL = {"panel screw": "P6", "M3 halo": "H3,5", "M3 pod": "G3,5", "M3 bumper": "U3,5", "M3 rail": "S6",
         "cable tie": "K4", "vent": "L10"}

for row in range(ROWS - 1, -1, -1):
    for col in range(COLS):
        c.showPage()
        c.setPageSize(landscape(A3 if a3 else A4))
        tx0 = col * (TW - OVER)
        ty0 = row * (TH - OVER)
        name = f"{'ABC'[ROWS - 1 - row]}{col + 1}"
        if a3:
            # The centre seam would pass through the cable tie marks at Y=195.5.
            # Put the overlap at Y=181..191, between the P and K rows.
            ty0, TH = (181.0, FULL - 181.0) if row else (0.0, 181.0 + OVER)
            assert all(y + d / 2 < 181 or y - d / 2 > 181 + OVER for _, y, _, d in holes)
            assert wy0 > 181 + OVER
            position = "OBEN" if row else "UNTEN"
            txt(MX, 276, f"{name}   /   {position}     Rückwand 383 x 383 mm    ·    A3 quer    ·    1:1", 16, True)
            txt(MX + TW, 276, f"v0.8    |    Blatt {2 - row} von 2", 11, anchor="right")
            txt(MX, 266, "Wandseite nach oben. Bei 100 % drucken, ohne Seitenanpassung. Beide Prüflängen je Blatt müssen 100 ± 0,3 mm messen.", 11)
            txt(MX, 257, "A1: Grau behalten! Am unteren Rand des grauen Streifens schneiden. Grau auf Grau über B1 legen. Beide Passkreuze ausrichten und kleben.", 10)
        else:
            header(f"Schablone {name} (1:1)  -  links {fmt(tx0)} bis {fmt(tx0 + TW)}, unten {fmt(ty0)} bis {fmt(ty0 + TH)}",
                   "Mit 100 % drucken (nicht 'an Seite anpassen'), beide 100-mm-Balken nachmessen. Grau: 10 mm Überlappung "
                   "mit der Nachbarschablone. A oben, C unten; 1 links, 2 rechts.")
            tile_map(237, 113, 17, name)

        def T(x, y):
            return MX + x - tx0, MY + y - ty0

        def inside(x, y, m=0.0):
            return tx0 - m <= x <= tx0 + TW + m and ty0 - m <= y <= ty0 + TH + m
        # tile frame and overlap bands
        c.setFillColorRGB(0.9, 0.9, 0.9)
        if col > 0:
            c.rect(MX * mm, MY * mm, OVER * mm, TH * mm, stroke=0, fill=1)
        if col < COLS - 1:
            c.rect((MX + TW - OVER) * mm, MY * mm, OVER * mm, TH * mm, stroke=0, fill=1)
        if row > 0:
            c.rect(MX * mm, MY * mm, TW * mm, OVER * mm, stroke=0, fill=1)
        if row < ROWS - 1:
            c.rect(MX * mm, (MY + TH - OVER) * mm, TW * mm, OVER * mm, stroke=0, fill=1)
        c.setStrokeColorRGB(*GREY)
        c.setLineWidth(0.2)
        c.rect(MX * mm, MY * mm, TW * mm, TH * mm, stroke=1, fill=0)
        if a3 and row:
            mline(MX, MY, MX + TW, MY, 0.4, dash=(3, 1))
            txt(MX, MY - 9, "Hier abschneiden, Grau bleibt an A1", 8, True)
        # board edges (thick) where they fall on this tile
        for x in (0.0, FULL):
            if tx0 <= x <= tx0 + TW:
                mline(*T(x, ty0), *T(x, ty0 + TH), 0.8)
                txt(T(x, 0)[0] + (2 if x == 0 else -2), MY + TH / 2, "Holzkante", 7, anchor="left" if x == 0 else "right")
        for y in (0.0, FULL):
            if ty0 <= y <= ty0 + TH:
                mline(*T(tx0, y), *T(tx0 + TW, y), 0.8)
                txt(MX + TW / 2, T(0, y)[1] + (2 if y == 0 else -4), "Holzkante", 7, anchor="centre")
        # 10 mm ticks along the bottom and left tile border with board coordinates
        for v in range(0, int(FULL) + 1, 10):
            if tx0 <= v <= tx0 + TW:
                x, _ = T(v, 0)
                mline(x, MY, x, MY - (3 if v % 50 == 0 else 1.5), 0.2)
                if v % 50 == 0:
                    txt(x, MY - 6, str(v), 6, anchor="centre")
            if ty0 <= v <= ty0 + TH:
                _, y = T(0, v)
                mline(MX, y, MX - (3 if v % 50 == 0 else 1.5), y, 0.2)
                if v % 50 == 0:
                    txt(MX - 4, y - 1, str(v), 6, anchor="right")
        # Clip the actual window outline so a tile seam never becomes a cut line.
        c.saveState()
        tile = c.beginPath()
        tile.rect(MX * mm, MY * mm, TW * mm, TH * mm)
        c.clipPath(tile, stroke=0)
        c.setDash(3, 2)
        c.setLineWidth(0.5)
        c.setStrokeColorRGB(*INK)
        x0, y0 = T(wx0, wy0)
        c.rect(x0 * mm, y0 * mm, (wx1 - wx0) * mm, (wy1 - wy0) * mm, stroke=1, fill=0)
        c.restoreState()
        if inside((wx0 + wx1) / 2, (wy0 + wy1) / 2):
            txt(*T((wx0 + wx1) / 2, (wy0 + wy1) / 2), "Fenster aussägen (Ecken Ø 8)", 8, anchor="centre")
        for ex, ey in ((wx0 + 4, wy0 + 4), (wx1 - 4, wy0 + 4), (wx0 + 4, wy1 - 4), (wx1 - 4, wy1 - 4)):
            if inside(ex, ey):  # starter holes just inside the cut lines, clear of the pod screws
                px, py = T(ex, ey)
                c.setDash()
                c.circle(px * mm, py * mm, 4 * mm, stroke=1, fill=0)
                mline(px - 1.5, py, px + 1.5, py, 0.2)
                mline(px, py - 1.5, px, py + 1.5, 0.2)
        # Dashed lines show the inside edge of each grey overlap strip.
        if col > 0:
            mline(MX + OVER, MY, MX + OVER, MY + TH, dash=(2, 2), col=GREY)
        if col < COLS - 1:
            mline(MX + TW - OVER, MY, MX + TW - OVER, MY + TH, dash=(2, 2), col=GREY)
        if row > 0:
            mline(MX, MY + OVER, MX + TW, MY + OVER, dash=(2, 2), col=GREY)
        if row < ROWS - 1:
            mline(MX, MY + TH - OVER, MX + TW, MY + TH - OVER, dash=(2, 2), col=GREY)
        # holes: true-size circle, a cross through the centre, label
        for hx, hy, what, d in holes:
            if not inside(hx, hy):
                continue
            x, y = T(hx, hy)
            c.setLineWidth(0.25)
            rings = {3.5: (0, .39, .31), 4: (.62, .20, .04), 6: (.06, .23, .6), 10: (.43, .16, .55)}
            c.setStrokeColorRGB(*rings.get(d, INK))
            c.circle(x * mm, y * mm, d / 2 * mm, stroke=1, fill=0)
            r = d / 2 + 3
            mline(x - r, y, x + r, y, 0.15)
            mline(x, y - r, x, y + r, 0.15)
            c.setFillColorRGB(*INK)
            c.circle(x * mm, y * mm, 0.35 * mm, stroke=0, fill=1)
            txt(x + d / 2 + 1.2, y + 1.2, LABEL[what], 7 if a3 else 5.5, colour=GREY if not a3 else INK)
        if a3:
            for u in (30, FULL - 30):
                x, y = T(u, 186)
                mline(x - 4, y, x + 4, y, 0.6)
                mline(x, y - 4, x, y + 4, 0.6)
                c.setLineWidth(0.5)
                c.circle(x * mm, y * mm, 2.5 * mm)
            txt(MX + TW / 2, T(0, 186)[1] - 1, "10 mm Überlappung    ·    Passkreuze nicht bohren", 9, True, "centre")
            txt(MX, 22, "P6 Panel Ø6   ·   S6 Schiene Ø6   ·   H / G / U Ø3,5   ·   K4 Kabelbinder Ø4   ·   L10 Lüftung Ø10", 10)
            txt(MX, 15, f"Maße in mm ab links unten. Dieses Blatt zeigt Y = {fmt(ty0)} bis {fmt(ty0 + TH)}. Nur Beschriftetes bohren. 4 Halterlöcher erst beim Anpassen.", 9)
            x, y = 300, 16
            mline(x, y, x + 100, y, 0.7)
            mline(408, 90, 408, 190, 0.7)
            for i in range(11):
                tick = 4 if i % 5 == 0 else 2
                mline(x + 10 * i, y, x + 10 * i, y + tick, 0.5)
                mline(408, 90 + 10 * i, 408 - tick / 2, 90 + 10 * i, 0.5)
            txt(x + 50, 22, "100 mm", 10, True, "centre")
            c.saveState()
            c.translate(404 * mm, 140 * mm)
            c.rotate(90)
            txt(0, 0, "100 mm", 7, True, "centre")
            c.restoreState()
        else:
            # scale bar
            mline(MX + 120, 14, MX + 220, 14, 0.5)
            for i in range(11):
                mline(MX + 120 + 10 * i, 14, MX + 120 + 10 * i, 14 + (3 if i % 5 == 0 else 1.6), 0.3)
            txt(MX + 170, 18.5, "100 mm: nachmessen", 7, anchor="centre")
            mline(222, 35, 222, 135, 0.5)  # vertical bar: printers can scale the two axes differently
            for i in range(11):
                mline(222, 35 + 10 * i, 222 + (3 if i % 5 == 0 else 1.6), 35 + 10 * i, 0.3)
            c.saveState()
            c.translate(219 * mm, 85 * mm)
            c.rotate(90)
            txt(0, 0, "100 mm: nachmessen", 7, anchor="centre")
            c.restoreState()
            txt(MX, 26, "P6 Panelschraube Ø6 · S6 Schiene Ø6 · H/G/U Ø3,5 · K4 Kabelbinder Ø4 · L10 Lüftung Ø10", 7)

c.save()
print(args.output, Counter(h[2] for h in holes))
