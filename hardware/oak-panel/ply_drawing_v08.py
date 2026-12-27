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
import json
from collections import Counter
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
    "S. 3  Bohrtabelle und Fenstermaße",
    "S. 4  Innenseite: wo die Teile liegen",
    "Bauanleitung: v08-workshop.html (Browser)",
    "Bohrschablone A1 + B1, Innenschablone I1 + I2 (A3)" if a3 else "S. 5-10  Schablonen A1 bis C2 (1:1)",
    "",
    "Die Übersicht ist verkleinert.",
    "Zum Übertragen die Schablonen verwenden.",
], 8.5, 4.3)
tile_map(lx + 2, 21, 15)

# --- Page 2: shopping list ------------------------------------------------------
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
    "[ ] Doppelseitiges Schaumklebeband ca. 2 mm",
    "[?] Spanngurt mind. 1,6 m (hält die Panels beim Verschrauben)",
    "",
    "## Schrauben",
    "[ ] 16 x M3 x 30 ISO 7380 / DIN 912 (oder M3 x 40 von v0.7 auf 30 kürzen)",
    "[ ] 8 x Scheibe DIN 9021 3,2 x 9 (8 weitere vorhanden, 16 gebraucht)",
    f"[x] {n_m3_12} x M3 x 12 Linsenkopf (Halo, Gehäuse, Puffer)",
    f"[x] {n_m3_20} x M3 x 20 (Schienen)",
    f"[ ] {n_m3_20} x Scheibe DIN 9021 M4 (4,3 x 12) unter die Schienenschrauben",
    "[x] 4 x M2,5 x 10 (Pi ans Gehäusedach)",
    "[ ] 10 x M3 x 16 Linsenkopf DIN 7985, Kopf max. Ø 6 (Klemmen)",
    "[ ] 2 x M3 x 20 Linsenkopf + 2 x Mutter M3 (Buchse, durchgeschraubt)",
    "",
    "## Elektrik",
    "[x] Netzteil GST160A24, Kycon-Buchse, C13-Kabel",
    "[x] 5 x Wandler HW-688, Pi 3B, MPC1119, Pro Micro, LED-Streifen",
    "[x] WAGO 221-413 + 221-415 (7 + 3 da)",
    "[x] 4 Sicherungshalter (2 gebraucht), Sicherung 7,5 A, Halo 5 A (oder 3 A)",
    "[x] 1000 µF 35 V, Widerstände 730 + 330 Ohm, Schrumpfschlauch",
    "[x] Litze 1,5 mm², Panel-Stromkabel, kurze Flachbandkabel",
    "[?] Litze 0,75 mm² rot + schwarz (Buchse, Wandler-Eingänge, Halo)",
    "[?] Dünne Litze 0,14-0,25 mm² (Signale)",
    "[?] Lötkolben + Lötzinn, Tuch als Unterlage, Testbrett",
    "[?] Gewebeband (HAT sichern)",
    "[x] 2 x HUB75-Flachbandkabel 16-polig, 30 cm (Pi → linke Panels)",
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
    f"Bohrtabelle S. 3, Schablonen {paper_name}.",
    "Bauanleitung: v08-workshop.html (Browser)",
], 9, 4.55)

# --- Page 3: drill table ----------------------------------------------------------------------------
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

# --- Page 4: inside layout --------------------------------------------------------------------------
# Seen from the inside (panel side): X mirrors, Y stays. Converters and the 7.5 A holder sit between
# their drilled K holes; WAGOs and the 3 A holder are placed by their centre from the edges.
BOARD_NO = {"panel top-left": 1, "panel top-right": 2, "panel bottom-left": 3, "panel bottom-right": 4, "pi + halo": 5}
WAGO_DE = {"+24 V": "Panel +", "24 V return": "Panel −", "+24 V feed": "Haupt +", "24 V return feed": "Haupt −",
           "5 V Pi/halo": "5 V", "GND Pi/halo": "GND", "+24 V socket": "Buchse +", "24 V return socket": "Buchse −"}


def inner(x0, x1, y0, y1):
    return FULL - (x1 + E), FULL - (x0 + E), y0 + E, y1 + E


inside_parts = [("Wandler", str(BOARD_NO[n]), *inner(*r)) for n, r in v08.board_rects().items()]
inside_parts += [("Halter", "7,5 A" if "7.5" in n else "3 A", *inner(*v08.fuse_rect(n))) for n in v08.FUSES]
inside_parts += [("WAGO", WAGO_DE[n], *inner(*v08.wago_rect(*w))) for n, w in v08.WAGOS.items()]
(args.output.parent / "inside-layout.json").write_text(json.dumps({  # drawn by the browser guide
    "full": FULL, "window": [FULL - wx1, FULL - wx0, wy0, wy1],
    "holes": [[round(FULL - hx, 1), hy, what, d] for hx, hy, what, d in holes],
    "parts": [[k, lab, round(x0, 1), round(x1, 1), round(y0, 1), round(y1, 1)] for k, lab, x0, x1, y0, y1 in inside_parts]}))
WNO = {lab: f"W{i + 1}" for i, (_, lab, *_) in enumerate(p for p in inside_parts if p[0] == "WAGO")}
c.showPage()
guide_page()
header("Innenseite: wo die Teile liegen", "Maßstäblich (1:2,3), aus dem CAD. Innenseite oben, OBEN oben. Maße in mm ab Holzkante links und unten.")
K = 0.43
OX, OY = 14, 20


def P(x, y):
    return OX + x * K, OY + y * K


c.setStrokeColorRGB(*INK)
c.setFillColorRGB(0.98, 0.93, 0.84)
c.setLineWidth(0.6)
c.rect(OX * mm, OY * mm, FULL * K * mm, FULL * K * mm, stroke=1, fill=1)
txt(OX + FULL * K / 2, OY + FULL * K + 2, "OBEN", 8, True, anchor="centre")
iw0, iw1 = FULL - wx1, FULL - wx0
c.setFillColorRGB(1, 1, 1)
c.setDash(2, 1)
c.rect(P(iw0, wy0)[0] * mm, P(iw0, wy0)[1] * mm, (iw1 - iw0) * K * mm, (wy1 - wy0) * K * mm, stroke=1, fill=1)
c.setDash()
txt(*P((iw0 + iw1) / 2, (wy0 + wy1) / 2 - 2), "Fenster", 6.5, anchor="centre", colour=GREY)
for hx, hy, what, d in holes:
    x, y = P(FULL - hx, hy)
    c.setLineWidth(0.2)
    if what == "cable tie":
        c.setStrokeColorRGB(0.8, 0.15, 0.15)
        c.setFillColorRGB(0.8, 0.15, 0.15)
        c.circle(x * mm, y * mm, 0.9 * mm, stroke=0, fill=1)
    else:
        c.setStrokeColorRGB(0.6, 0.6, 0.6)
        c.circle(x * mm, y * mm, d / 2 * K * mm, stroke=1, fill=0)
FILL = {"Wandler": (0.75, 0.85, 0.97), "Halter": (0.97, 0.84, 0.7), "WAGO": (0.95, 0.95, 0.95)}
for kind, label, x0, x1, y0, y1 in inside_parts:
    a, b = P(x0, y0)
    c.setFillColorRGB(*FILL[kind])
    c.setStrokeColorRGB(*INK)
    c.setLineWidth(0.4)
    c.rect(a * mm, b * mm, (x1 - x0) * K * mm, (y1 - y0) * K * mm, stroke=1, fill=1)
    txt(*P((x0 + x1) / 2, (y0 + y1) / 2 - 2.2), WNO.get(label, label) if kind == "WAGO" else label, 7 if kind == "Wandler" else 6,
        kind != "Halter", anchor="centre")
c.setFillColorRGB(0.8, 0.15, 0.15)
c.circle((OX + 2) * mm, 13 * mm, 0.9 * mm, stroke=0, fill=1)
txt(OX + 4, 12.2, "K-Löcher (gebohrt): Wandler und 7,5-A-Halter liegen genau zwischen ihren zwei K-Löchern.", 7.5)
tx = 190
txt(tx, 186, "Einfacher: Innenschablone I1 + I2 (A3)", 9, True)
txt(tx, 182, "Ohne Löcher: Mitte anzeichnen", 10, True)
txt(tx, 176, "Lineal ab Holzkante links und unten,", 8)
txt(tx, 172, "Innenseite oben. ± 5 mm reicht.", 8)
txt(tx, 164, "Teil", 8, True)
txt(tx + 52, 164, "X links", 8, True, anchor="right")
txt(tx + 72, 164, "Y unten", 8, True, anchor="right")
txt(tx + 92, 164, "Größe", 8, True, anchor="right")
rows_in = [p for p in inside_parts if p[0] != "Wandler" and p[1] != "7,5 A"]
for i, (kind, label, x0, x1, y0, y1) in enumerate(rows_in):
    y = 158 - i * 5.2
    txt(tx, y, f"{WNO[label]}  WAGO {label}" if kind == "WAGO" else f"Halter {label}", 8)
    txt(tx + 52, y, fmt((x0 + x1) / 2), 8, anchor="right")
    txt(tx + 72, y, fmt((y0 + y1) / 2), 8, anchor="right")
    txt(tx + 92, y, f"{round(x1 - x0)} × {round(y1 - y0)}", 7, anchor="right", colour=GREY)
y = 158 - len(rows_in) * 5.2 - 6
lines(tx, y, [
    "Zum Prüfen (gebohrt):",
] + [f"Wandler {label}: Mitte {fmt((x0 + x1) / 2)} / {fmt((y0 + y1) / 2)}" for kind, label, x0, x1, y0, y1 in sorted(inside_parts)
     if kind == "Wandler"] + [
    "",
    "Wandler: Bauteile oben, DC-Buchse rechts.",
], 8, 4.4)

# --- Pages 5-10: templates at 1:1 ------------------------------------------------------------------
LABEL = {"panel screw": "P6", "M3 halo": "H3,5", "M3 pod": "G3,5", "M3 bumper": "U3,5", "M3 rail": "S6",
         "cable tie": "K4", "vent": "L10"}

WAGO_ENTRY_IN = {WAGO_DE[n]: (-w[3][0], w[3][1]) for n, w in v08.WAGOS.items()}  # mirrored for the inside view


def outside_outlines(T, th):
    """Drill sheets (wall side): dashed outlines of the parts screwed on this side."""
    c.saveState()
    clip = c.beginPath()
    clip.rect(MX * mm, MY * mm, TW * mm, th * mm)
    c.clipPath(clip, stroke=0)
    c.setDash(4, 2)
    c.setLineWidth(0.4)
    c.setStrokeColorRGB(*GREY)
    shapes = [("Gehäuse (Pi, Buchse)", (v08.POD["x0"], v08.POD["x1"], v08.POD["y0"], v08.POD["y1"]))]
    for sx in (-1, 1):
        cx, cy = v08.quadrant_centre(sx, 1)
        b = v08.build_rail(sx).val().BoundingBox()
        shapes.append(("Schiene", (cx + b.xmin, cx + b.xmax, cy + b.ymin, cy + b.ymax)))
    for name, (x0, x1, y0, y1) in shapes:
        a, b = T(x0 + E, y0 + E)
        c.rect(a * mm, b * mm, (x1 - x0) * mm, (y1 - y0) * mm, stroke=1, fill=0)
        txt(*T((x0 + x1) / 2 + E, y1 + E - (14 if name.startswith("Geh") else 5)), name, 8, anchor="centre", colour=GREY)
    for bx, by in v08.BUMPERS:
        x, y = T(bx + E, by + E)
        c.circle(x * mm, y * mm, v08.BUMPER_D / 2 * mm, stroke=1, fill=0)
        txt(x, y - v08.BUMPER_D / 2 - 3.5, "Puffer", 8, anchor="centre", colour=GREY)
    c.restoreState()


def inside_outlines(T, ty0, th):
    """Inside sheets: each part's true-size outline, clipped to this sheet."""
    c.saveState()
    clip = c.beginPath()
    clip.rect(MX * mm, MY * mm, TW * mm, th * mm)
    c.clipPath(clip, stroke=0)
    fills = {"Wandler": (0.74, 0.84, 0.97), "Halter": (0.98, 0.82, 0.64), "WAGO": (0.88, 0.89, 0.9)}
    for kind, label, x0, x1, y0, y1 in inside_parts:
        a, b = T(x0, y0)
        c.setFillColorRGB(*fills[kind])
        c.setStrokeColorRGB(*INK)
        c.setLineWidth(0.8)
        c.rect(a * mm, b * mm, (x1 - x0) * mm, (y1 - y0) * mm, stroke=1, fill=1)
        xm, ym = (x0 + x1) / 2, (y0 + y1) / 2
        if kind == "Wandler":
            txt(*T(xm, ym - 2), f"Wandler {label}", 11, True, anchor="centre")
            txt(*T(x1 - 2, ym - 1.5), "DC", 8, True, anchor="right")
            txt(*T(x0 + 2, ym - 1.5), "USB", 8, True)
        elif kind == "Halter":
            txt(*T(xm, ym - 1.5), f"{label} Sicherung", 9, True, anchor="centre")
            txt(*T(xm, y0 + 2), "Kabel links + rechts", 6.5, anchor="centre")
        else:
            no = WNO[label]
            txt(*T(xm, ym + 1), no, 9, True, anchor="centre")
            txt(*T(xm, ym - 3.5), label, 6, anchor="centre")
            dx, dy = WAGO_ENTRY_IN[label]
            ex, ey = (x1 + 6, ym) if dx > 0 else (x0 - 6, ym) if dx < 0 else (xm, y1 + 6) if dy > 0 else (xm, y0 - 6)
            px, py = T(ex, ey)
            qx, qy = T(xm + (ex - xm) * 0.55, ym + (ey - ym) * 0.55)
            mline(px, py, qx, qy, 0.6)
            mline(qx, qy, qx + (px - qx) * 0.3 + (py - qy) * 0.3, qy + (py - qy) * 0.3 - (px - qx) * 0.3, 0.6)
            mline(qx, qy, qx + (px - qx) * 0.3 - (py - qy) * 0.3, qy + (py - qy) * 0.3 + (px - qx) * 0.3, 0.6)
    c.restoreState()


for inner in ((False, True) if a3 else (False,)):
    for row in range(ROWS - 1, -1, -1):
        for col in range(COLS):
            c.showPage()
            c.setPageSize(landscape(A3 if a3 else A4))
            tx0 = col * (TW - OVER)
            ty0 = row * (TH - OVER)
            name = f"{'ABC'[ROWS - 1 - row]}{col + 1}"
            if inner:
                name = f"I{2 - row}"
            if a3:
                # The centre seam would pass through the cable tie marks at Y=195.5.
                # Put the overlap at Y=181..191, between the P and K rows.
                ty0, TH = (181.0, FULL - 181.0) if row else (0.0, 181.0 + OVER)
                assert all(y + d / 2 < 181 or y - d / 2 > 181 + OVER for _, y, _, d in holes)
                assert wy0 > 181 + OVER
                position = "OBEN" if row else "UNTEN"
                side = "INNENSEITE (zu den Panels)" if inner else "Rückwand 383 x 383 mm"
                txt(MX, 276, f"{name}   /   {position}     {side}    ·    A3 quer    ·    1:1", 16, True)
                txt(MX + TW, 276, f"v0.8    |    {'Innen-' if inner else ''}Blatt {2 - row} von 2", 11, anchor="right")
                if inner:
                    txt(MX, 266, "Erst nach dem Bohren. Innenseite nach oben, OBEN oben. Holzkante auf die Brettkante: die Kreise liegen über den gebohrten Löchern.", 11)
                    txt(MX, 257, "I1: Grau behalten, unten am Grau schneiden, Grau auf Grau über I2 kleben. Dann jeden farbigen Umriss ausschneiden, auflegen, innen mit Bleistift nachfahren.", 10)
                else:
                    txt(MX, 266, "Wandseite nach oben. Bei 100 % drucken, ohne Seitenanpassung. Beide Prüflängen je Blatt müssen 100 ± 0,3 mm messen.", 11)
                    txt(MX, 257, "A1: Grau behalten! Am unteren Rand des grauen Streifens schneiden. Grau auf Grau über B1 legen. Beide Passkreuze ausrichten und kleben.", 10)
            else:
                header(f"Schablone {name} (1:1)  -  links {fmt(tx0)} bis {fmt(tx0 + TW)}, unten {fmt(ty0)} bis {fmt(ty0 + TH)}",
                       "Mit 100 % drucken (nicht 'an Seite anpassen'), beide 100-mm-Balken nachmessen. Grau: 10 mm Überlappung "
                       "mit der Nachbarschablone. A oben, C unten; 1 links, 2 rechts.")
                tile_map(237, 113, 17, name)

            def T(x, y):
                return MX + x - tx0, MY + y - ty0

            def F(x):  # wall-view X to the view of this sheet (the inside sheets are mirrored)
                return FULL - x if inner else x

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
                txt(MX, MY - 9, f"Hier abschneiden, Grau bleibt an {'I1' if inner else 'A1'}", 8, True)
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
            x0, y0 = T(min(F(wx0), F(wx1)), wy0)
            c.rect(x0 * mm, y0 * mm, (wx1 - wx0) * mm, (wy1 - wy0) * mm, stroke=1, fill=0)
            c.restoreState()
            if inside((wx0 + wx1) / 2, (wy0 + wy1) / 2):
                txt(*T(F((wx0 + wx1) / 2), (wy0 + wy1) / 2), "Fenster" if inner else "Fenster aussägen (Ecken Ø 8)", 8, anchor="centre")
            for ex, ey in ((wx0 + 4, wy0 + 4), (wx1 - 4, wy0 + 4), (wx0 + 4, wy1 - 4), (wx1 - 4, wy1 - 4)):
                if inside(ex, ey) and not inner:  # starter holes just inside the cut lines, clear of the pod screws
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
                x, y = T(F(hx), hy)
                if inner:  # drilled already: thin circles to line the sheet up
                    c.setLineWidth(0.3)
                    c.setStrokeColorRGB(*GREY)
                    c.circle(x * mm, y * mm, d / 2 * mm, stroke=1, fill=0)
                    continue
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
                if inner:
                    inside_outlines(T, ty0, TH)
                    txt(MX, 22, "Blau: Wandler (DC-Buchse rechts)   ·   Orange: Sicherungshalter   ·   Grau: WAGO, Pfeil = Seite, von der die Drähte kommen", 10)
                    txt(MX, 15, "Graue Kreise = schon gebohrte Löcher, nur zum Ausrichten. Bunte Umrisse = Teile. Maße in mm ab links unten (Innenansicht).", 9)
                else:
                    outside_outlines(T, TH)
                    txt(MX, 22, "P6 Panel Ø6   ·   S6 Schiene Ø6   ·   H / G / U Ø3,5   ·   K4 Kabelbinder Ø4   ·   L10 Lüftung Ø10", 10)
                    txt(MX, 15, f"Maße in mm ab links unten. Dieses Blatt zeigt Y = {fmt(ty0)} bis {fmt(ty0 + TH)}. Nur Beschriftetes bohren.", 9)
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
