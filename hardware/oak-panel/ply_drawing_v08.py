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
    return f"{v:.1f}".rstrip("0").rstrip(".")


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
    "Ecken: Ø 8 an den Kreisen im Fenster vorbohren, dann aussägen.",
    "",
    "## Seiten",
    "S. 2  Einkaufsliste Bauhaus",
    "S. 3  Arbeitsablauf und Kachelübersicht",
    "S. 4  Bohrtabelle und Fenstermaße",
    "A3 separat: A1 + B1 (1:1), im Paket S. 5-6" if a3 else "S. 5-10  Schablonen A1 bis C2 (1:1)",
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
    "[x] WAGO 7 x 221-413 + 3 x 221-415 (gebraucht 6 + 2)",
    "[x] 4 Sicherungshalter (2 gebraucht), Sicherung 7,5 A",
    "[ ] Flachsicherung 3 A (da sind nur 5 / 7,5 / 15 A)",
    "[x] 1000 µF 35 V, Widerstände 730 + 330 Ohm, Schrumpfschlauch",
    "[x] Litze 1,5 mm², Panel-Stromkabel, kurze Flachbandkabel",
    "[?] Litze 0,75 mm² rot + schwarz (Buchse, Wandler-Eingänge, Halo)",
    "[?] Dünne Litze 0,14-0,25 mm² (Signale)",
    "[ ] 2 x HUB75-Flachbandkabel 16-polig, 30 cm (Pi -> linke Panels)",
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
header("Arbeitsablauf", "Die Schablonen zeigen die Wandseite. Die Innenseite der Rückwand liegt beim Anzeichnen unten.")
lines(12, 181, [
    "## Rückwand vorbereiten",
    f"1  Schablonen in {paper_name} quer bei 100 % drucken; beide 100-mm-Balken je Seite",
    "   müssen 100 ± 0,3 mm messen. Nach Kachelplan kleben (10-mm-Streifen deckungsgleich),",
    "   dann Außenmaß 383 ± 0,5 in beiden Richtungen, Diagonalen gleich (± 1 mm).",
    "   LEDs auf Tuch, Panels fugenlos umgurten. Schablone auflegen. Jedes P-Kreuz",
    "   muss die Hülse treffen. HAT am Papierfenster prüfen. Zentriert übertragen. Halter:",
    "   je 2 x Ø4 beidseitig prüfen. Alles abnehmen. Holz: Ø2 vorbohren, aufbohren. G vor Sägen (nur",
    "   2 mm Holz zum Fenster), Fenster innen an der Linie aussägen.",
    "",
    "## Zusammenbau",
    "2  Innenseite nach oben: Halo-Teile nach Prägung unten (TA/TB oben und unten,",
    "   SA/SB links und rechts), Puffer und Pi-Gehäuse mit M3 x 12 anschrauben. Von der",
    "   Innenseite prüfen: jedes P-Loch unter einer Halo-Bohrung ist frei.",
    "   Schienen mit M3 x 20 und großer Scheibe locker anschrauben. Den zu Hause über",
    "   beide Wandschrauben gedrückten Papierstreifen auflegen, Schienen schieben bis die",
    "   Marken mittig über den Schlitzen liegen, mit Klebeband fixieren, festziehen.",
    "   Probehängen: zwei Schrauben im Papierabstand in ein Brett, 10 mm Luft zwischen",
    "   Brett und Kopfunterseite (ca. 15 mm Überstand), wie an der Wand.",
    "3  Pi kopfüber mit 4 x M2,5 x 10 ans Gehäusedach, erst dann den HAT aufstecken;",
    "   Pro Micro mit Klebeband daneben. DC-Buchse ins Gehäuse. Halo-Kabel durch das",
    "   Loch oben links im Gehäuse, zwischen Halo und linker Schiene zur Ecke oben",
    "   links (dort beginnt der Streifen, 1000 µF an seinem Anfang).",
    "4  Wandler, beide Sicherungshalter und WAGOs mit Schaumband auf die Innenseite, Wandler",
    "   zusätzlich mit je 2 Bindern (mittlere K geteilt), je Halter 1 Binder. Alle Hebel",
    "   schließen, an jeder Ader ziehen. HAT sichern, Kabel entlasten. Stufenweise prüfen,",
    "   solange das Holz frei liegt (WAGO-Hebel brauchen Platz).",
    "5  Offen testen: 24 V, Wandler einzeln ohne Last, Grenzwerte und Schutz prüfen, dann Pi,",
    "   Panels, HUB75, Halo. Vor jedem Umstecken stromlos! Siehe v08-workshop-A4.pdf.",
    "6  16 x M3 x 30 mit Scheibe von hinten durchs Holz stecken (8 durch die Halo-",
    "   Bohrungen), auf jede innen ein Röhrchen mit Ø2,8 zum Holz, bis die Spitze 1-2 mm vorsteht",
    "   aufschrauben. Holz absenken, Schrauben in die Hülsen; erst alle locker,",
    "   Fugen prüfen, dann über Kreuz festziehen. Gurt abnehmen.",
    "7  LED-Streifen je Kante von einer Ecke durch den Schlitz in der Kappe in den",
    "   Halo-Kanal schieben (über die 8 Schrauben), Drähte durch die Schlitze.",
    "8  Geschlossen: WLAN, Helligkeit und Temperatur bis stabil prüfen (mind. 30 min).",
    "9  Front (alle 8 in der Werkstatt einmal probieren): 10 Stahlplättchen 10 x 7 aus Flachstahl",
    "   10 x 2, M3 mittig (5 mm), 2,6 vom inneren Ende. Rahmen Sichtseite auf ein Tuch, Diffusor rein",
    "   (matt unten), Display drauf. Jeden Schuh einzeln prüfen (Hinweise rechts).",
    "   Erst trocken anpassen. Nur passende Plättchen unter den Absatz kleben, Öffnung nach außen.",
    "   Je Kante 2 Schuhe mittig am Panel, 1-mm-Filz unter den Fuß. Stahlplättchen (inneres Ende",
    "   zum Panel) auf M3 x 16, bis die Spitze bündig ist; Schuh flach unters Holz, absenken, Schraube",
    "   im Schlitz nach außen (Kopf fällt in die Mulde), anziehen bis der Filz leicht drückt (4-8 Umdr.).",
    "   Lösen: ca. 4 Umdr. auf, Schraube leicht anheben, nach innen schieben, Schuh heraus.",
    "10 Aufhängen: DC-Stecker rein, Kabel zur Ecke unten links. Display 13-14 mm zu",
    "   hoch halten, Köpfe durch die runden Löcher, absenken. Abnehmen: 13-14 mm",
    "   anheben, nach vorn ziehen. Öffnen später: Streifen an 8 Stellen anheben,",
    "   16 Schrauben raus (Inbus 2 mm, bei DIN 912 2,5 mm).",
], 8.0, 3.75)
tile_map(221, 112, 23)
lines(199, 98, [
    "A1 oben (A3 Blatt 1)." if a3 else "A1 beginnt oben links (S. 5).",
    "B1 unten (A3 Blatt 2)." if a3 else "C2 liegt unten rechts (S. 10).",
    "Graue Streifen überlappen 10 mm.",
    "Nur Lochmarken mit Kennung bohren.",
    "",
    "## Schritt 9 · Klemmen (8 + 2 Reserve)",
    "Überstand d des Panelrands über die",
    "Rahmenrückseite je Position messen.",
    "Startwert für den Stapel: d + 0,2 mm.",
    "Bei d = 1 mm je Schuh 3 x 0,4 mm.",
    "Für 8 Schuhe also 24 dünne Plättchen.",
    "Bei Zwischenmaßen harte Folie zuschneiden.",
    "Kopf muss flach in der Mulde sitzen.",
    "Lasche muss frei gleiten und sicher greifen.",
    "Filz leicht andrücken. Klemmt oder kippt",
    "die Lasche, Stärke anpassen. Nicht erzwingen.",
    "Einmal lösen und wieder einsetzen.",
], 8.5, 4.8)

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
        txt(x, y + 5.5, "Nr  Zweck            Ø     links   unten", 7.5, True)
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
            txt(MX, MY - 5, "Hier abschneiden, Grau bleibt an A1", 8, True)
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
            txt(MX, 15, f"Maße in mm ab links unten. Dieses Blatt zeigt Y = {fmt(ty0)} bis {fmt(ty0 + TH)}. Nur beschriftete Bohrungen und Fensterecken bohren.", 9)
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
