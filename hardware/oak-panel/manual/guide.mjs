// The workshop guide: one linear list of steps in five chapters, one action and one picture per step.
// Wiring is a single step that holds the interactive wire-by-wire stepper (plates.mjs).
import {
  ink,
  green,
  red,
  gold,
  blue,
  violet,
  white,
  silver,
  black,
  wood,
  teal,
  rep,
  r,
  dot,
  t,
  g,
  line,
  tag,
  screw,
  panel,
  buck,
  hat,
  micro,
  fuse,
  pic,
  parts,
  tick,
  strip,
  partsGrid,
  layout,
  resistor,
  cornerJoint,
  meter,
  probes,
  wires,
  wireCount,
} from './plates.mjs'
import { readFileSync } from 'node:fs'

const REL = 'https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/'
const PDF = {
  a3: REL + 'v08-bohrschablone-A3.pdf',
  in3: REL + 'v08-innenschablone-A3.pdf',
  a4: REL + 'v08-anleitung-A4.pdf',
  book: REL + 'v08-workshop-A4.pdf',
}

// ---------- page structure ----------
const chapters = []
let n = 0
function chapter(id, letter, title, who, where, intro, short) {
  chapters.push({ id, letter, title, who, where, intro, short, steps: [], from: n + 1 })
}
// One step: a short action as the title, optional parts strip, one picture, one line of
// "done when", and optional details (folded in the browser, printed small).
function step(title, svg, o = {}) {
  n++
  const c = chapters.at(-1)
  c.steps.push(
    `<div class="step${o.helper ? ' helper' : ''}" id="${o.id || 's' + n}"><div class="shead"><span class="snum">${n}</span><h3>${title}</h3>${o.helper ? '<span class="who2">Helfer</span>' : ''}</div>` +
      (o.parts ? parts(o.parts) : '') +
      (svg ? pic(title.replace(/<[^>]+>/g, ''), svg, o.h || 300) : '') +
      (o.html || '') +
      (o.ok ? `<p class="ok">${o.ok}</p>` : '') +
      (o.warn ? `<p class="check">⚠ ${o.warn}</p>` : '') +
      (o.d ? `<details><summary>Details</summary><p>${o.d}</p></details>` : '') +
      '</div>',
  )
  return n
}
const ref = (k) => `<a href="#s${k}">Schritt ${k}</a>`

// ---------- small drawings ----------
const scissors = (x, y, k = 1) =>
  g(
    x,
    y,
    k,
    dot(-12, 14, 8, 'none', ink) + dot(12, 14, 8, 'none', ink) + line('-7 7L14 -22M7 7L-14 -22', ink, 4),
  )
const cross = (x, y, c = ink, s = 14) =>
  line(`${x - s} ${y}h${2 * s}M${x} ${y - s}v${2 * s}`, c, 2.5) + dot(x, y, s * 0.55, 'none', c)
const tape = (x, y, rot = 0) =>
  `<rect x="${x - 20}" y="${y - 8}" width="40" height="16" rx="2" fill="#9ad0e8" opacity=".85" transform="rotate(${rot} ${x} ${y})"/>`
const drillBit = (x, y, len = 120, w = 10) =>
  r(x - 14, y - 70, 28, 50, '#3b4a57', 5) +
  r(x - w / 2, y - 20, w, len, silver, 1, ink) +
  rep(Math.floor(len / 16), (i) => line(`${x - w / 2} ${y - 12 + 16 * i}l${w} 8`, ink, 1.5))
const sheet = (x, y, w, h, label) =>
  r(x, y, w, h, white, 3, '#9aa9ad') + t(x + 14, y + 26, label, 20, ink, 'start')
const board = (x, y, s, c = wood) => r(x, y, s, s, c, 3, '#c7a46d')
const pencil = (x, y, rot = 30) =>
  `<g transform="rotate(${rot} ${x} ${y})">` +
  r(x - 6, y - 90, 12, 76, '#f2b134', 2, ink) +
  `<path d="M${x - 6} ${y - 14}L${x} ${y}L${x + 6} ${y - 14}Z" fill="${wood}" stroke="${ink}" stroke-width="2"/>` +
  '</g>'
const tie = (x, y, w, h) => r(x, y, w, h, 'none', 8, ink) + r(x + w - 6, y - 8, 14, 14, ink, 2)
const foam = (x, y, w) => r(x, y, w, 8, '#9ad0e8', 2, ink)

// Side cut: a printed part on the wall side, the screw comes from the inside face.
const fromInside = (label, screwLabel = 'Schraube') =>
  r(380, 150, 270, 22, wood, 2, '#c7a46d') +
  r(450, 98, 130, 52, '#e8711a', 6) +
  t(515, 86, label, 17, '#c25a0c') +
  r(507, 110, 16, 72, silver, 1, ink) +
  r(497, 172, 36, 10, silver, 3, ink) +
  t(515, 215, `↑ ${screwLabel} von der Innenseite`, 16) +
  t(660, 165, 'Holz', 14, ink, 'end') +
  t(390, 60, '↑ zur Wand', 14, '#46606d', 'start')
// The wall side of the back, with the outside parts; `on` marks which group this step adds.
function wallSide(on, done = []) {
  const col = (k) => (k === on ? '#e8711a' : done.includes(k) ? ink : '#c8d0d3')
  return (
    board(20, 10, 290) +
    (on === 'halo'
      ? haloMounts(col('halo'))
      : rep(2, (i) => r(40, 18 + 260 * i, 250, 15, col('halo')) + r(26 + 262 * i, 36, 14, 237, col('halo')))) +
    r(42, 79, 111, 74, col('pod')) +
    rep(2, (i) => r(60 + i * 162, 42, 49, 32, col('rail')) + dot(85 + i * 162, 61, 8, white)) +
    rep(2, (i) => dot(85 + i * 162, 249, 14, col('bump'))) +
    t(165, 318, 'Wandseite, OBEN oben', 14, '#46606d')
  )
}

function haloMounts(color) {
  const center = 165
  const low = 31
  const high = 299
  const offset = (mm) => (mm * 290) / 383
  const half = (label, x, y, dx, dy) => {
    const tipX = x + dx * offset(169.5)
    const tipY = y + dy * offset(169.5)
    const horizontal = dy === 0
    const end = horizontal ? x + dx * 2 : y + dy * 2
    return (
      (horizontal
        ? r(Math.min(tipX, end), y - 10, Math.abs(tipX - end), 20, color, 3)
        : r(x - 10, Math.min(tipY, end), 20, Math.abs(tipY - end), color, 3)) +
      t(x + dx * offset(95), y + dy * offset(95) + 5, label, 15, ink) +
      [50, 140].map((mm) => dot(x + dx * offset(mm), y + dy * offset(mm), 3.5, ink)).join('')
    )
  }
  // Looking at the wall face with the board upright, as in the drilling template.
  return (
    half('TB', center, low - 10, -1, 0) +
    half('TA', center, low - 10, 1, 0) +
    half('TA', center, high - 10, -1, 0) +
    half('TB', center, high - 10, 1, 0) +
    half('SA', low, 155, 0, -1) +
    half('SB', low, 155, 0, 1) +
    half('SB', high, 155, 0, -1) +
    half('SA', high, 155, 0, 1)
  )
}

// ---------- the guide ----------
chapter(
  'home1',
  'A',
  'Zu Hause vorbereiten',
  'allein',
  '🏠',
  'Alles, was einen Lötkolben, Drucker oder das Netzteil braucht.',
  'Vorbereiten',
)

step(
  'Abstand der Wandschrauben abnehmen',
  r(50, 34, 580, 59, white, 2, silver) +
    rep(2, (i) => screw(108 + 464 * i, 64)) +
    rep(2, (i) => t(108 + 464 * i, 125, '↑ Abdruck', 16, teal)) +
    t(340, 160, 'Papierstreifen fest über beide Schraubköpfe drücken', 18) +
    t(340, 190, 'Streifen beschriften: OBEN · LINKS · RECHTS', 18, green),
  {
    h: 210,
    parts: [['1×', 'Papierstreifen', 'paper']],
    ok: 'Beide Abdrücke sind deutlich sichtbar. Der Streifen kommt mit in die Werkstatt.',
  },
)
step(
  'Beide Schablonen drucken und nachmessen',
  sheet(30, 40, 210, 150, 'A1') +
    sheet(260, 40, 210, 150, 'B1') +
    rep(2, (i) => r(140 + 230 * i, 170, 84, 7, ink, 1)) +
    tag(30, 220, 200, 'Druck: 100 %', green) +
    tag(260, 220, 210, 'nicht „Anpassen“', red) +
    r(500, 120, 160, 36, '#f6d860', 3, ink) +
    rep(11, (i) => line(`${510 + 14 * i} 120v${i % 5 ? 10 : 18}`, ink, 2)) +
    r(510, 98, 140, 9, ink, 1) +
    t(580, 86, 'Balken', 15) +
    t(580, 190, 'genau 100 mm', 18, green) +
    tick(620, 240, true, 1.2),
  {
    h: 280,
    parts: [['4', 'A3-Blätter', 'paper']],
    html: `<p class="pdfs inline"><a href="${PDF.a3}">Bohrschablone A1 + B1 (Wandseite)</a><a href="${PDF.in3}">Innenschablone I1 + I2</a></p>`,
    ok: 'A3 quer, 100 %. Auf allen vier Blättern misst der schwarze Balken unten rechts genau 100 mm.',
    d: 'Weicht ein Balken mehr als 0,3 mm ab: Druckereinstellung prüfen und neu drucken. Ein Copyshop kann A3 genau drucken.',
  },
)
step(
  'Jeden Wandler einzeln am Netzteil messen',
  r(20, 110, 100, 70, '#2c3e50', 6) +
    t(70, 152, '24 V', 20, white) +
    line('120 130H186V60', red, 4) +
    line('120 160H196V87', ink, 4) +
    g(170, 50, 0.8, buck()) +
    probes([441, 63], [441, 87], [520, 50]) +
    meter(520, 50, '5,20') +
    t(330, 270, 'ohne Last: 5,0 – 5,35 V = gut', 20, green),
  {
    h: 290,
    parts: [['5×', 'Wandler HW-688', 'wire']],
    ok: 'Alle fünf zeigen 5,0–5,35 V. Wert mit Edding auf jeden Wandler schreiben, Nummer 1–5 dazu.',
    d: 'Netzteil-Plus an VIN+, Minus an VIN− (blaue Klemme neben der Hohlbuchse). Gemessen wird an den Klemmen neben dem USB-Ausgang. Zeigt einer mehr oder weniger: nicht verwenden.',
  },
)
step(
  'Buchse: welcher Stift gehört zu welchem Kelch?',
  t(117, 28, 'Netzteil-Stecker') +
    r(23, 47, 104, 188, ink, 1) +
    dot(117, 141, 92, white, ink) +
    dot(117, 141, 81, white, ink) +
    rep(3, (i) => dot([40, 117, 117][i], [141, 64, 218][i], 4, ink)) +
    ['2−', '3−', '1+', '4+']
      .map(
        (l, i) =>
          dot(90 + 54 * (i % 2), 114 + 54 * (i >> 1), 21, i < 2 ? ink : red) +
          t(90 + 54 * (i % 2), 121 + 54 * (i >> 1), l, 18, white),
      )
      .join('') +
    t(340, 132, 'Durchgang', 19) +
    t(340, 164, '↔', 31, teal) +
    t(340, 200, 'Netzteil aus', 17, red) +
    t(555, 28, 'Kycon, Rückseite') +
    g(
      444,
      36,
      0.99,
      r(61, 0, 100, 243, ink, 43) +
        rep(2, (i) => dot(111, 19 + 204 * i, 11, white)) +
        dot(111, 122, 91, black) +
        rep(
          4,
          (i) =>
            dot(81 + 60 * (i % 2), 92 + 60 * (i >> 1), 18, ink, wood) +
            t(81 + 60 * (i % 2), 99 + 60 * (i >> 1), '?', 20, white),
        ),
    ),
  {
    h: 286,
    ok: 'Stecker in die Buchse, Netzteil aus der Steckdose. Per Durchgang finden, welcher Kelch zu welchem Stift gehört. Mit Edding markieren: +A +B −A −B.',
    d: 'Pin-Nummern aus dem Datenblatt nie einfach übertragen. Die flachen Laschen bleiben frei.',
  },
)
step(
  'Vier Adern an die Buchse löten',
  g(
    20,
    20,
    0.99,
    r(61, 0, 100, 243, ink, 43) +
      dot(111, 122, 91, black) +
      rep(
        4,
        (i) =>
          dot(81 + 60 * (i % 2), 92 + 60 * (i >> 1), 18, i < 2 ? red : '#555', wood) +
          t(81 + 60 * (i % 2), 98 + 60 * (i >> 1), ['+A', '+B', '−A', '−B'][i], 13, white),
      ),
  ) +
    rep(4, (i) => {
      const x = 20 + 0.99 * (81 + 60 * (i % 2)),
        y = 20 + 0.99 * (92 + 60 * (i >> 1))
      return (
        line(`${x} ${y}C${x + 120} ${y} 380 ${70 + 50 * i} 600 ${70 + 50 * i}`, i < 2 ? red : ink, 6) +
        line(`${x} ${y}h34`, '#333', 16) +
        t(640, 76 + 50 * i, ['+A', '+B', '−A', '−B'][i], 16, ink, 'end')
      )
    }) +
    t(450, 290, '0,75 mm², je 20 cm · Schrumpfschlauch über jeden Kelch', 17),
  {
    h: 310,
    parts: [
      ['2×', '0,75 mm² rot', 'wire'],
      ['2×', '0,75 mm² schwarz', 'wire'],
    ],
    ok: 'Danach Netzteil rein und messen: jedes Plus/Minus-Paar zeigt +24 V. Netzteil wieder raus.',
    d: 'Vier Paare messen: +A/−A, +A/−B, +B/−A, +B/−B. Zeigt eins 0 V oder −24 V: Markierung und Lötung prüfen. Die freien Enden mit Kreppband beschriften.',
  },
)
step(
  'Widerstände in zwei dünne Drähte löten',
  g(
    0,
    0,
    1,
    line('40 90H640', violet, 6) + resistor(340, 90, '730 Ω', violet) + r(286, 74, 108, 32, '#33333340', 6),
  ) +
    t(40, 60, 'HAT IO14', 18, violet, 'start') +
    t(640, 60, 'Pro Micro RXI', 18, violet, 'end') +
    g(
      0,
      0,
      1,
      line('40 200H640', teal, 6) + resistor(340, 200, '330 Ω', teal) + r(286, 184, 108, 32, '#33333340', 6),
    ) +
    t(40, 170, 'Pro Micro 6', 18, teal, 'start') +
    t(640, 170, 'Streifen DIN', 18, teal, 'end') +
    t(340, 268, 'Schrumpfschlauch über jeden Widerstand · Enden beschriften', 17),
  {
    h: 285,
    parts: [
      ['1×', '730 Ω', 'wire'],
      ['1×', '330 Ω', 'wire'],
      ['2×', '0,25 mm², 30 cm', 'wire'],
    ],
    ok: 'Zwei Drähte mit je einem Widerstand in der Mitte, beide Enden beschriftet.',
  },
)
step(
  'Pro Micro flashen und den ganzen Streifen testen',
  r(20, 60, 170, 110, '#2c3e50', 6) +
    r(30, 70, 150, 86, '#7fb2d9', 3) +
    r(5, 170, 200, 12, '#2c3e50', 3) +
    line('190 120C240 120 230 80 270 80', ink, 5) +
    g(262, 40, 0.38, micro()) +
    line('330 120H380', teal, 4) +
    g(
      380,
      108,
      1,
      rep(12, (i) => r(22 * i, 0, 22, 22, white, 2, silver) + dot(11 + 22 * i, 11, 6, '#ffe08a')),
    ) +
    t(520, 160, '… alle 40 LEDs leuchten', 16) +
    scissors(520, 230, 1.2) +
    tick(560, 220, false, 1.1) +
    t(520, 290, 'noch nicht schneiden', 17, red),
  {
    h: 305,
    ok: 'Alle 40 LEDs leuchten in der richtigen Reihenfolge. Streifen bleibt ganz.',
    d: 'Über USB nur mit kleiner Helligkeit testen: 40 LEDs voll weiß ziehen mehr Strom, als USB liefert. Daten an DIN über den 330-Ω-Draht.',
  },
)
step('Alles einpacken', partsGrid, {
  h: 320,
  ok: 'Dazu: Schaumband 2 mm, Kabelbinder, Schrumpfschlauch, Gewebeband, Kreppband, Multimeter, Netzteil, Litze auf der Rolle.',
  d: 'Litze nicht zu Hause ablängen: die Wege hängen vom gebohrten Holz ab. Drucke: Schienen, Puffer, Schuhe, Gehäuse, Röhrchen, Halo-Teile und 16 Extra-Plättchen. Lötkolben bleibt zu Hause.',
})

chapter(
  'wood',
  'B',
  'Holz bohren',
  'zu zweit',
  '👥',
  'In der Werkstatt. Die Panels bleiben dabei weg vom Bohrer.',
  'Holz',
)

const s9 = step(
  'Schablone zusammenkleben',
  sheet(20, 20, 260, 170, 'A1') +
    r(21, 160, 258, 30, '#d6dde0', 0) +
    line('10 190H290', red, 3) +
    scissors(300, 190) +
    t(150, 220, 'A1: an der Unterkante', 16, red) +
    t(150, 240, 'des grauen Streifens schneiden', 16, red) +
    sheet(380, 130, 260, 160, 'B1') +
    r(381, 131, 258, 30, '#d6dde0', 0) +
    r(380, 0, 260, 160, '#ffffffd9', 3, '#9aa9ad') +
    t(394, 26, 'A1', 20, ink, 'start') +
    r(381, 131, 258, 29, '#d6dde099', 0) +
    rep(2, (i) => cross(410 + 200 * i, 145, red, 12)) +
    rep(3, (i) => tape(430 + 80 * i, 160, 90)) +
    t(394, 280, 'B1', 20, ink, 'start') +
    t(510, 315, 'Grau auf Grau · beide Kreuze decken sich', 16),
  {
    h: 330,
    parts: [['4', 'Streifen Klebeband', 'tape']],
    ok: 'Gegen das Fenster halten: beide roten Passkreuze liegen genau übereinander. Dann kleben.',
    d: 'Danach von Kante zu Kante messen: 383 mm in beide Richtungen (± 0,5 mm).',
  },
)
step(
  'Schablone auf die Panels legen: passt sie?',
  rep(4, (i) => g(20 + 145 * (i % 2), 14 + 145 * (i >> 1), 0.447, panel())) +
    r(14, 8, 302, 302, '#ffffff66', 4, teal) +
    line('6 160H323', gold, 9) +
    t(165, 330, 'LEDs nach unten aufs Tuch · Fugen zu · Gurt', 15) +
    rep(4, (p) =>
      rep(4, (k) =>
        cross(
          20 + 145 * (p % 2) + 0.447 * [15, 305, 15, 305][k],
          14 + 145 * (p >> 1) + 0.447 * [28, 28, 292, 292][k],
          teal,
          8,
        ),
      ),
    ) +
    dot(470, 110, 70, '#f1f5f5', ink) +
    dot(470, 110, 16, black, '#ffcb5c') +
    cross(470, 110, teal, 34) +
    tick(580, 100) +
    t(470, 210, 'P-Kreuz mitten auf dem Gewinde', 16),
  {
    h: 345,
    parts: [
      ['4', 'Panels', 'paper'],
      ['1', 'Spanngurt', 'tie'],
    ],
    ok: 'Alle 16 P-Kreuze sitzen auf einem Gewinde der Panels. Dann Schablone wieder abnehmen.',
    d: 'Ein Tuch unterlegen, damit die LEDs nicht verkratzen. Liegt ein Kreuz daneben: Fugen schließen, Gurt nachziehen. Bleibt es daneben, nicht bohren und die Maße prüfen.',
  },
)
step(
  'Schablone aufs Holz kleben',
  board(30, 20, 270) +
    r(30, 20, 270, 270, '#ffffffd0', 3) +
    `<rect x="30" y="20" width="270" height="270" fill="none" stroke="${teal}" stroke-width="3" stroke-dasharray="9 6"/>` +
    rep(4, (i) => tape([30, 300, 30, 300][i], [20, 20, 290, 290][i], 45)) +
    rep(4, (i) => tape([165, 165, 30, 300][i], [20, 290, 155, 155][i], i < 2 ? 0 : 90)) +
    t(165, 60, 'OBEN', 18, green) +
    rep(8, (i) => cross(70 + 30 * (i % 4) * 2, 110 + 80 * (i >> 2), ink, 7)) +
    t(165, 320, 'Holzkante = Brettkante, rundum', 15, teal) +
    dot(510, 130, 90, '#f1f5f5', ink) +
    `<clipPath id="cz"><circle cx="510" cy="130" r="88"/></clipPath><g clip-path="url(#cz)">` +
    r(430, 60, 300, 300, wood) +
    r(430, 60, 300, 300, '#ffffffd0') +
    line('430 60V360', teal, 4) +
    t(470, 100, 'Holzkante', 14, teal, 'start') +
    '</g>' +
    tick(640, 70) +
    t(510, 250, 'Linie genau auf der Kante', 16),
  {
    h: 335,
    parts: [['8', 'Streifen Klebeband', 'tape']],
    ok: 'Die Seite, die später zur Wand zeigt, liegt oben. OBEN der Schablone an der Oberkante. Die Linien „Holzkante“ liegen rundum genau auf der Brettkante.',
    d: 'Die schönere Holzseite kommt nach innen zu den Panels, sie ist später nicht sichtbar – die Wahl ist also egal, nur einmal festlegen und mit Bleistift „WAND“ auf die obere Seite schreiben.',
  },
)
step(
  'Alle beschrifteten Kreuze Ø2 vorbohren',
  g(
    0,
    0,
    1,
    r(40, 200, 260, 22, wood, 2, '#c7a46d') +
      r(40, 196, 260, 5, white, 0) +
      r(20, 222, 300, 34, '#a98a64', 3) +
      t(170, 246, 'Restholz unterlegen', 14, white) +
      drillBit(170, 110, 112, 7) +
      t(240, 100, 'Ø2', 22, ink, 'start'),
  ) +
    tick(300, 60) +
    r(380, 40, 260, 90, '#f1f5f5', 8) +
    cross(430, 85, ink, 18) +
    t(460, 92, 'P6', 22, ink, 'start') +
    tick(600, 85) +
    r(380, 150, 260, 90, '#f1f5f5', 8) +
    cross(430, 195, red, 18) +
    t(460, 190, 'ohne Buchstabe', 16, ink, 'start') +
    t(460, 212, '(Passkreuz)', 16, ink, 'start') +
    tick(610, 195, false),
  {
    h: 270,
    parts: [['Ø2', 'Bohrer', 'drill']],
    ok: 'Durchs Papier, gerade, an jedem Kreuz mit Buchstabe: 92 Löcher. Papier bleibt noch drauf.',
    warn: 'Nie auf den Panels bohren. Immer Restholz unterlegen.',
  },
)
step(
  'Auf Maß aufbohren: der Buchstabe sagt den Bohrer',
  [
    ['P  S', 6, '22×'],
    ['H  G  U', 3.5, '24×'],
    ['K', 4, '18×'],
    ['L', 10, '28×'],
  ]
    .map(([l, d, c], i) => {
      const x = 20 + 165 * i
      return (
        r(x, 20, 150, 250, '#f1f5f5', 10) +
        t(x + 75, 66, l, 26, ink) +
        t(x + 75, 110, '↓', 28, teal) +
        dot(x + 75, 165, d * 4, white, ink) +
        t(x + 75, 236, 'Ø' + String(d).replace('.', ','), 26, green) +
        t(x + 75, 262, c, 16, '#46606d')
      )
    })
    .join(''),
  {
    h: 285,
    parts: [
      ['Ø3,5', '', 'drill'],
      ['Ø4', '', 'drill'],
      ['Ø6', '', 'drill'],
      ['Ø10', '', 'drill'],
    ],
    ok: 'Jedes Loch hat die Größe, die neben seinem Kreuz steht. Zusammen 92 Löcher.',
    d: 'Mit dem kleinsten Bohrer anfangen und durch alle Löcher seiner Buchstaben gehen, dann den nächsten. P = Panelschrauben, S = Schienen, H = Halo-Teile, G = Gehäuse, U = Puffer, K = Kabelbinder, L = Lüftung. Die Kreise am Fenster kommen im nächsten Schritt.',
  },
)
step(
  'Fenster aussägen',
  r(40, 40, 300, 160, wood, 3) +
    `<rect x="70" y="70" width="240" height="100" fill="#fff9" stroke="${ink}" stroke-width="3" stroke-dasharray="10 6"/>` +
    rep(4, (i) => dot(70 + 240 * (i % 2), 70 + 100 * (i >> 1), 12, white, ink)) +
    t(190, 128, '135,5 × 76,5', 18) +
    t(190, 230, '1  Ecken Ø8   2  innen an der Linie sägen', 16) +
    r(400, 30, 250, 156, '#f1f5f5', 8) +
    `<rect x="415" y="50" width="220" height="124" fill="none" stroke="${teal}" stroke-width="3" stroke-dasharray="8 6"/>` +
    rep(2, (i) => r(456 + 46 * i, 150, 38, 20, '#9aa9b0', 3)) +
    g(454, 55, 0.397, hat()) +
    t(525, 205, 'Vorher: Pi + HAT samt', 15) +
    t(525, 225, 'Kabeln passen ins Papierfenster', 15) +
    tick(640, 20),
  {
    h: 260,
    parts: [['Ø8', 'Ecken', 'drill']],
    ok: 'Erst Pi + HAT mit eingesteckten Flachbändern aufs Papierfenster halten: Die Stecker stehen seitlich über die HAT-Kante hinaus und müssen frei bleiben. Passt es nicht, Fenster größer anzeichnen. Dann Ecken Ø8 bohren und dazwischen sägen. Kanten entgraten.',
  },
)
chapter(
  'build',
  'C',
  'Bestücken und verkabeln',
  'allein',
  '🔧',
  'Der Helfer baut parallel die Laschen und das Testbrett.',
  'Verkabeln',
)

step(
  'Halo-Teile anschrauben',
  wallSide('halo') +
    fromInside('Halo-Teil', 'M3×12') +
    dot(406, 259, 3.5, ink) +
    t(418, 264, 'H-Loch · 2 pro Teil', 16, ink, 'start'),
  {
    h: 330,
    parts: [['16×', 'M3×12', 'screw']],
    ok: 'Teile wie gezeigt auf die Wandseite legen. Schrift aufs Holz, Eckschlitze zu den vier Ecken. Pro Teil zwei M3×12 von der Panelseite durch die H-Löcher einschrauben.',
    warn: 'Vor dem Festziehen prüfen, ob die große Öffnung jedes Halo-Teils über dem zugehörigen P-Loch sitzt.',
    d: 'Fehlen die Halo-Teile noch: überspringen. Sie können später kommen, dann müssen aber die 16 Panelschrauben wieder raus (Kapitel E).',
  },
)
step(
  'Pi kopfüber ins Gehäuse, HAT drauf',
  r(28, 30, 34, 166, wood) +
    r(62, 101, 110, 24, silver) +
    line('168 112l44 -37v74Z', ink, 9) +
    line('62 68V52H168V68', teal) +
    t(115, 40, '10 mm', 19, green) +
    t(128, 229, 'Bis Kegelfuß') +
    g(330, 26, 0.76, hat()) +
    t(466, 230, '1 Pi  →  2 HAT  →  3 Gewebeband') +
    g(299, 185, 0.3, `<g transform="rotate(180)">${micro()}</g>`) +
    t(275, 80, 'Pro Micro', 13),
  {
    h: 255,
    parts: [
      ['4×', 'M2,5×10', 'screw'],
      ['2', 'Streifen Gewebeband', 'tape'],
    ],
    ok: 'Pi ans Dach geschraubt, HAT gerade aufgesteckt und mit 2 Streifen Gewebeband gesichert. Pro Micro daneben festkleben, USB nach unten.',
    warn: 'Die HUB75-Buchsen zeigen seitlich zur unteren Gehäusewand. Flachbänder jetzt probeweise einstecken: Sie dürfen weder Gehäuse noch Holz berühren.',
  },
)
step(
  'Buchse ins Gehäuse',
  r(80, 40, 300, 180, ink, 10) +
    r(100, 60, 260, 140, '#2b4256', 6) +
    dot(230, 220, 30, black, silver) +
    rep(2, (i) => screw(170 + 120 * i, 220)) +
    t(230, 270, 'Buchse in der Unterseite, zeigt nach unten', 16) +
    line('230 190V120', red, 4) +
    line('240 190V120', ink, 4) +
    t(110, 90, '4 Adern ↑ durchs Fenster', 15, white, 'start') +
    r(480, 70, 160, 120, '#f1f5f5', 8) +
    dot(560, 130, 30, black) +
    rep(2, (i) => dot(510 + 100 * i, 130, 9, white, ink)) +
    t(560, 215, 'Flanschlöcher Ø3,5', 15) +
    t(560, 240, 'Mutter innen in die Tasche', 15),
  {
    h: 290,
    parts: [
      ['2×', 'M3×20 + Mutter', 'screw'],
      ['Ø3,5', 'aufbohren', 'drill'],
    ],
    ok: 'Flanschlöcher auf Ø3,5 aufbohren (außerhalb, ohne Elektronik daneben). Je eine M3-Mutter innen in die Sechskant-Tasche legen. Buchse von unten einsetzen, sie muss ringsum flach aufliegen. Mit 2 × M3×20 durchschrauben.',
    warn: 'Nicht nur in den Kunststoff schrauben: Beim ersten Aufbau ist die Buchse so ausgebrochen.',
  },
)
step('Gehäuse aufs Fenster schrauben', wallSide('pod', ['halo']) + fromInside('Gehäuse'), {
  h: 330,
  parts: [['6×', 'M3×12', 'screw']],
  ok: 'Die vier Buchsen-Adern hängen durchs Fenster auf die Innenseite. Schrauben von der Innenseite.',
})
step('Puffer unten anschrauben', wallSide('bump', ['halo', 'pod']) + fromInside('Puffer'), {
  h: 330,
  parts: [['2×', 'M3×12', 'screw']],
  ok: 'Beide Puffer liegen plan auf.',
})
step(
  'Schienen mit dem Papierstreifen ausrichten',
  wallSide('rail', ['halo', 'pod', 'bump']) +
    r(350, 40, 300, 36, white, 3, silver) +
    rep(2, (i) => line(`${410 + 180 * i} 40v36`, red, 4)) +
    rep(2, (i) => r(398 + 180 * i, 110, 24, 150, ink, 6) + dot(410 + 180 * i, 140, 9, white)) +
    rep(2, (i) => t(410 + 180 * i, 100, '↓', 26, red)) +
    t(500, 30, 'Papierstreifen', 16, '#46606d') +
    t(500, 290, 'Marke über dem Schlitz', 18),
  {
    h: 330,
    parts: [
      ['6×', 'M3×20', 'screw'],
      ['6×', 'Scheibe M4', 'washer'],
    ],
    ok: 'Schienen locker anschrauben, Papierstreifen auflegen, Marken über die Schlitze schieben, dann festziehen.',
  },
)
// To-scale inside plan from the CAD (written by ply_drawing_v08.py next to the PDFs).
const IN = JSON.parse(readFileSync(new URL('../exports/v08/inside-layout.json', import.meta.url), 'utf8'))
const WNO = Object.fromEntries(IN.parts.filter((p) => p[0] === 'WAGO').map((p, i) => [p[1], 'W' + (i + 1)]))
const insidePlan = (() => {
  const k = 400 / IN.full,
    X = (x) => 20 + x * k,
    Y = (y) => 30 + (IN.full - y) * k
  const fill = { Wandler: '#bcd6f5', Halter: '#f6d5b3', WAGO: '#eef1f2' }
  const [w0, w1, wy0, wy1] = IN.window
  return (
    r(20, 30, 400, 400, wood, 3, '#c7a46d') +
    t(220, 22, '↑ OBEN · Innenseite', 15) +
    `<rect x="${X(w0)}" y="${Y(wy1)}" width="${(w1 - w0) * k}" height="${(wy1 - wy0) * k}" fill="#fff" stroke="${ink}" stroke-dasharray="5 4"/>` +
    t(X((w0 + w1) / 2), Y((wy0 + wy1) / 2) + 5, 'Fenster', 13, '#46606d') +
    IN.holes
      .map(([x, y, what, d]) =>
        what === 'cable tie'
          ? dot(X(x), Y(y), 4, '#d02a2a')
          : `<circle cx="${X(x)}" cy="${Y(y)}" r="${(d / 2) * k}" fill="none" stroke="#a89878" stroke-width="1"/>`,
      )
      .join('') +
    IN.parts
      .map(
        ([kind, lab, x0, x1, y0, y1]) =>
          `<rect x="${X(x0)}" y="${Y(y1)}" width="${(x1 - x0) * k}" height="${(y1 - y0) * k}" rx="2" fill="${fill[kind]}" stroke="${ink}" stroke-width="1.5"/>` +
          t(
            X((x0 + x1) / 2),
            Y((y0 + y1) / 2) + (kind === 'Wandler' ? 7 : 5),
            kind === 'WAGO' ? WNO[lab] : lab,
            kind === 'Wandler' ? 20 : 13,
          ),
      )
      .join('') +
    dot(450, 60, 6, '#d02a2a') +
    t(465, 66, 'K-Loch (gebohrt)', 15, ink, 'start') +
    r(442, 90, 22, 14, fill.Wandler, 2, ink) +
    t(475, 102, 'Wandler: zwischen', 15, ink, 'start') +
    t(475, 120, 'seine 2 K-Löcher', 15, ink, 'start') +
    r(442, 140, 22, 14, fill.Halter, 2, ink) +
    t(475, 152, '7,5 A: zwischen K-Löcher', 15, ink, 'start') +
    t(475, 170, '3 A: Innenschablone', 15, ink, 'start') +
    r(442, 190, 22, 14, fill.WAGO, 2, ink) +
    t(475, 202, 'WAGO: Innenschablone', 15, ink, 'start') +
    t(442, 260, 'Maßstäblich, aus dem CAD', 13, '#46606d', 'start')
  )
})()
const sMap = step('Brett wenden, Innenschablone auflegen, Umrisse anzeichnen', insidePlan, {
  h: 450,
  parts: [
    ['2', 'Innenschablone I1 + I2', 'paper'],
    ['1', 'Bleistift', 'paper'],
  ],
  ok: 'I1 auf I2 kleben wie die Bohrschablone. Innenseite oben, OBEN oben, Holzkante auf die Brettkante: die grauen Kreise liegen genau über den gebohrten Löchern. Ankleben. Jeden bunten Umriss mit dem Cutter ausschneiden und innen mit Bleistift nachfahren. Schablone ab.',
  d: 'Wandler 1–4 versorgen Panel P1–P4, Wandler 5 Pi und Halo. Jeden Wandler mit seiner Nummer beschriften. Bauteile oben, DC-Buchse rechts. Auf der Schablone: blau = Wandler (DC rechts), orange = Sicherungshalter, grau = WAGO (Pfeil = Seite, von der die Drähte kommen). Derselbe Plan mit Maßen steht auf Seite 4 der A4-Bohranleitung.',
})
step(
  'Wandler festmachen',
  rep(3, (i) => g(162, 69 + 64 * i, 1, '<g transform="rotate(180)">' + g(0, 0, 0.36, buck()) + '</g>')) +
    rep(
      2,
      (i) =>
        line(64 + i * 65 + ' 9v192', ink, 5) + rep(4, (j) => dot(64 + i * 65, 9 + j * 64, 6, white, ink)),
    ) +
    r(250, 120, 400, 18, '#9ad0e8', 3, ink) +
    g(330, 50, 0.6, buck()) +
    rep(2, (i) => line(`${360 + 156 * i} 36v116`, ink, 8)) +
    t(546, 70, '2×', 30, ink, 'start') +
    t(450, 180, 'Schaumband drunter, 2 Binder', 16),
  {
    h: 215,
    parts: [
      ['5×', 'Schaumband 2 mm', 'tape'],
      ['10×', 'Kabelbinder', 'tie'],
    ],
    ok: 'Jeder Wandler zwischen seinen K-Löchern, mit Schaumband und 2 Bindern durch die K-Löcher. An beiden Enden 20 mm frei für die Drähte.',
  },
)
step(
  'Sicherungshalter und WAGOs festmachen',
  g(40, 60, 1.4, fuse(0, 0, '7,5 A')) +
    tie(30, 50, 150, 80) +
    t(110, 190, '7,5 A: Binder · 3 A: Schaumband', 16) +
    rep(4, (i) =>
      g(
        300 + 90 * (i % 2),
        50 + 90 * (i >> 1),
        1,
        r(0, 0, 60, 30, '#dde4e3', 3, '#6a7d84') + r(0, 0, 60, 7, i % 2 ? ink : red, 2) + foam(0, 32, 60),
      ),
    ) +
    t(390, 240, 'WAGOs: Schaumband', 16) +
    t(560, 130, '8 Stück, Plätze wie im Plan', 14, ink, 'middle'),
  {
    h: 260,
    parts: [
      ['1×', 'Kabelbinder', 'tie'],
      ['6+2', 'WAGO', 'tape'],
    ],
    ok: `7,5-A-Halter mit einem Binder durch seine zwei K-Löcher. 3-A-Halter und WAGOs mit Schaumband, auf ihren Bleistift-Umrissen aus ${ref(sMap)}. Die Sicherungskappen lassen sich drehen.`,
    d: 'Zwei 5er (Panel-Verteiler) und sechs 3er. Die zwei Reserve-WAGOs bleiben lose in der Kiste.',
  },
)
const circuit = readFileSync(new URL('./circuit.svg', import.meta.url), 'utf8')
const sWire = step('Verkabeln, Draht für Draht', '', {
  id: 'wire',
  html: `<details class="circuit" id="schaltbild"><summary>Schaltbild ohne Klemmenbelegung</summary>
    <p>Rot steht für Plus, Dunkel für Minus/GND und Blau für Halo-Daten. Punkte markieren elektrische Verbindungen, Bögen zeigen Kreuzungen ohne Verbindung. Die violetten Querschnitte gelten je Ader, bei einem Leitungspaar für Plus und Minus.</p>
    <div class="circuit-scroll" tabindex="0" role="region" aria-label="Schaltbild, seitlich scrollbar">${circuit}</div>
    <p><b>HUB75</b> · HAT P0 → P1 IN, dann P1 OUT → P2 IN. HAT P1 → P3 IN, dann P3 OUT → P4 IN.</p>
    <p>Kycon-Kontakte vor dem Verbinden ausmessen. Vor dem Löten und Umklemmen das Netzteil vom Strom trennen. Wandlerausgänge vor Anschluss der Verbraucher messen. Die eingezeichnete Versorgung über Pro Micro RAW liegt unter der angegebenen Mindestspannung und wurde nur am Prüfaufbau erprobt. RAW vor USB trennen.</p>
    </details>` + wires,
  ok: `${wireCount} Drähte und 5 Tests, in dieser Reihenfolge. Das Netzteil steckt nur während eines Tests.`,
})
step(
  'Laschen bauen',
  r(73, 57, 250, 175, silver, 2, ink) +
    line('73 57H323', red, 6) +
    t(198, 46, 'Innenende · 10 mm', 18, red) +
    dot(198, 122, 31.25, white, ink) +
    line('73 250V266H198V160', teal, 2) +
    t(136, 290, '5', 20, green) +
    line('340 57H356V122H230', teal, 2) +
    t(374, 96, '2,6', 20, green, 'start') +
    line('20 57H64M20 232H64M30 57V232', ink, 2) +
    t(22, 152, '7', 20, ink, 'start') +
    t(198, 210, 'Ø2,5 → M3', 17) +
    r(440, 120, 200, 16, silver, 2, ink) +
    t(540, 100, 'flach, 2 mm Stahl', 18) +
    t(540, 170, 'nicht biegen', 16, red),
  {
    h: 300,
    helper: true,
    parts: [
      ['10×', 'Lasche 10×7', 'tab'],
      ['Ø2,5', 'dann M3', 'drill'],
    ],
    ok: 'Loch mittig auf der 10-mm-Seite, 2,6 mm vom Innenende. Gewinde M3 schneiden, entgraten.',
    d: 'Dazu ein Testbrett: zwei Schrauben im Abstand vom Papierstreifen, Köpfe 10 mm vom Brett bis zum Kegelfuß.',
  },
)

chapter('close', 'D', 'Schließen und Rahmen', 'zu zweit', '👥', 'Einer hält, einer schraubt.', 'Schließen')

step(
  'Panels aufs Tuch, Röhrchen auf die Gewinde',
  rep(4, (i) => g(20 + 145 * (i % 2), 14 + 145 * (i >> 1), 0.447, panel())) +
    line('6 160H323', gold, 9) +
    rep(4, (p) =>
      rep(4, (k) =>
        dot(
          20 + 145 * (p % 2) + 0.447 * [15, 305, 15, 305][k],
          14 + 145 * (p >> 1) + 0.447 * [28, 28, 292, 292][k],
          6,
          white,
          teal,
        ),
      ),
    ) +
    r(400, 60, 40, 110, white, 4, ink) +
    t(470, 70, 'enges Ende', 15, ink, 'start') +
    t(470, 90, 'nach oben', 15, ink, 'start') +
    line('420 40V18', teal, 3) +
    t(420, 210, '16×', 26),
  {
    h: 330,
    parts: [
      ['16×', 'Röhrchen', 'tube'],
      ['1', 'Spanngurt', 'tie'],
    ],
    ok: 'LEDs nach unten aufs Tuch, Fugen zu, Gurt drum. Auf jedes der 16 Gewinde ein Röhrchen.',
  },
)
step(
  'Rückwand absenken und verschrauben',
  r(24, 66, 265, 54, wood) +
    r(103, 46, 99, 20, silver, 3, ink) +
    r(122, 20, 61, 26, ink) +
    r(105, 120, 95, 111, ink) +
    r(137, 120, 31, 20, teal) +
    r(143, 43, 19, 205, silver, 1) +
    r(45, 268, 217, 27, ink) +
    r(130, 266, 45, 29, wood) +
    t(52, 287, 'Panel', 15, white, 'start') +
    t(320, 136, 'Röhrchen', 18, ink, 'start') +
    line('193 130H309', teal, 3) +
    rep(
      4,
      (i) =>
        dot(500 + 70 * (i % 2), 70 + 70 * (i >> 1), 24, white, ink) +
        t(500 + 70 * (i % 2), 78 + 70 * (i >> 1), [1, 3, 4, 2][i], 22),
    ) +
    t(535, 250, 'über Kreuz anziehen', 17),
  {
    h: 300,
    parts: [
      ['16×', 'M3×30', 'screw'],
      ['16×', 'Scheibe 3,2×9', 'washer'],
    ],
    ok: 'Rückwand gerade absenken, keine Kabel einklemmen. Alle 16 Schrauben erst locker, dann über Kreuz fest. Gurt ab.',
  },
)
step(
  '30 Minuten laufen lassen',
  rep(4, (i) =>
    g(
      30 + 92 * (i % 2),
      30 + 92 * (i >> 1),
      1,
      r(0, 0, 88, 88, '#292931', 4) +
        rep(8, (k) => r(6, 6 + 10 * k, 76, 6, ['#ff6b6b', '#ffd166', '#06d6a0', '#118ab2'][k % 4], 1)),
    ),
  ) +
    dot(400, 120, 70, white, ink) +
    `<path d="M400 120V62A58 58 0 0 1 400 178Z" fill="#9ad0e8"/>` +
    line('400 120V70M400 120l30 20', ink, 5) +
    t(400, 228, '30 min', 24) +
    t(560, 80, 'dunkel + hell', 17) +
    t(560, 120, 'WLAN da', 17) +
    t(560, 160, 'nichts wird heiß', 17) +
    tick(560, 215),
  {
    h: 260,
    ok: 'Läuft 30 Minuten ohne Bildfehler, WLAN bleibt, nichts wird mehr als handwarm. Sonst: Netzstecker raus, Rückwand wieder ab.',
  },
)
step(
  'Rahmen, Diffusor, Display einlegen und Überstand messen',
  r(30, 200, 330, 26, black, 2) +
    r(330, 140, 30, 62, black, 2) +
    r(50, 186, 278, 10, '#e8eef0', 1, silver) +
    r(60, 120, 268, 66, '#292931', 3) +
    t(195, 160, 'Display (Panels)', 15, white) +
    t(195, 250, 'Rahmen, Front nach unten', 14) +
    t(60, 214, 'Diffusor', 12, white, 'start') +
    line('300 120H410M362 140H410', teal, 2) +
    line('400 120V140', teal, 2) +
    t(418, 137, 'd', 22, green, 'start') +
    t(470, 60, 'd an 8 Stellen messen', 17) +
    t(470, 90, 'Plättchen = d + 0,2 mm', 17, green),
  {
    h: 270,
    parts: [['16+', 'Plättchen', 'shim']],
    d: 'Reihenfolge: Rahmen mit der Front nach unten, Diffusor matt nach unten hinein, dann das Display. Bei d = 0 ein 0,2-mm-Blech nehmen.',
    ok: 'd = wie weit der Panelrand über die Rahmen-Rückseite ragt. An den acht Klemmstellen messen. Stapel aus Plättchen = d + 0,2 mm (bei d = 1: 3 × 0,4) unter die Schuhe kleben.',
  },
)
step(
  'Rahmen festklemmen',
  rep(2, (i) =>
    g(
      10 + i * 334,
      0,
      1,
      r(6, 164, 154, 77, ink) +
        r(181, 183, 117, 60, '#566379') +
        r(253, 118, 45, 67, '#566379') +
        r(225, 118, 73, 18, '#566379') +
        r(75, 81, 173, 29, ink) +
        r(75, 106, 54, 48, ink) +
        r(75, 154, 54, 10, wood) +
        r(137, 111, 29, 13, teal) +
        r(137 + 31 * i, 144, 82, 17, silver, 2, ink) +
        r(161 + i * 31, 68, 12, 93, silver, 1) +
        r(148 + i * 31, 55, 38, 17, silver, 4, ink) +
        t(160, 35, i ? '2  absenken, anziehen' : '1  Lasche flach einschieben') +
        t(105, 101, 'Schuh', 15, white) +
        t(80, 215, 'Panel', 17, white) +
        t(237, 215, 'Rahmen', 17, white),
    ),
  ),
  {
    h: 260,
    parts: [
      ['8×', 'M3×16', 'screw'],
      ['8×', 'Filz 1 mm', 'felt'],
      ['8×', 'Lasche', 'tab'],
    ],
    ok: 'Zwei Klemmen je Kante, mittig am Panel. Anziehen, bis der Filz leicht nachgibt.',
    warn: 'Verkantete Lasche nie erzwingen.',
  },
)
const sTest = step(
  'Probehängen am Testbrett',
  rep(3, (i) =>
    g(
      22 + 220 * i,
      35,
      1,
      r(0, 0, 180, 167, ink) +
        r(73, 28, 34, 85, white, 17) +
        dot(90, 112, 37, white) +
        dot(i ? 90 : 28, i === 2 ? 50 : 112, 23, silver, green) +
        t(90, 209, ['1  13–14 mm anheben', '2  ins runde Loch', '3  absenken'][i], 17),
    ),
  ),
  {
    h: 270,
    ok: 'Beide Köpfe sitzen in den schmalen Schlitzen, beide Puffer liegen an. Wieder abnehmen und einpacken.',
  },
)

chapter('home2', 'E', 'Zu Hause fertig machen', 'allein', '🏠', 'Mit Lötkolben. Danach an die Wand.', 'Halo')

step(
  'Streifen in 4 Stücke schneiden',
  g(
    30,
    60,
    1,
    rep(20, (i) => r(30 * i, 0, 30, 30, white, 2, silver) + dot(15 + 30 * i, 15, 8, '#89ead0')),
  ) +
    rep(1, () => scissors(330, 120, 1.3)) +
    line('330 40V110', red, 3) +
    t(180, 140, '10 LEDs', 18) +
    t(480, 140, '10 LEDs', 18) +
    t(340, 200, 'An den Schnittmarken: 4 × 10 LEDs', 18) +
    t(340, 235, 'Pfeil auf dem Streifen merken: Daten laufen in Pfeilrichtung', 15, '#46606d'),
  {
    h: 260,
    ok: 'Vier Stücke mit je 10 LEDs, mitten durch die Kupferfelder geschnitten.',
  },
)
step(
  'Stücke in die Kanäle schieben',
  r(28, 20, 266, 266, ink) +
    rep(
      4,
      (j) =>
        `<g transform="rotate(${90 * j} 161 153)">` +
        rep(10, (i) => dot(50 + i * 25, 33, 6, '#89ead0')) +
        '</g>',
    ) +
    t(160, 78, '→', 36, white) +
    t(249, 164, '↓', 36, white) +
    t(160, 245, '←', 36, white) +
    t(72, 164, '↑', 36, white) +
    dot(50, 33, 11, gold, white) +
    t(50, 14, 'Start', 14, gold) +
    t(160, 160, 'von der Wand', 18, white) +
    t(160, 182, 'gesehen', 18, white) +
    t(480, 90, 'Start oben links', 18, gold) +
    t(480, 130, 'oben → rechts → unten → links', 17) +
    t(480, 170, 'Pfeile auf dem Streifen', 17) +
    t(480, 195, 'zeigen in diese Richtung', 17),
  {
    h: 300,
    ok: 'Jedes Stück von seiner Ecke durch den Schlitz in den Kanal, LEDs nach außen, Pfeile wie im Bild.',
    d: 'Fehlten die Halo-Teile in der Werkstatt: 16 Panelschrauben raus, Rückwand abheben, Halo-Teile mit 16 × M3×12 von innen, Rückwand wieder drauf (Kapitel D).',
  },
)
step('Die drei Ecken löten', g(-300, 0, 1, cornerJoint), {
  h: 345,
  parts: [['9×', 'Draht 6 cm', 'wire']],
  ok: 'An jeder Ecke 3 kurze Drähte: +5V → +5V, DO → DI, GND → GND. Das allerletzte DO bleibt frei.',
})
step(
  'Einspeisung oben links löten',
  r(417, 38, 235, 192, white, 8, silver) +
    r(523, 96, 60, 62, silver) +
    dot(553, 127, 23, '#ffe7a7') +
    t(614, 137, '→', 30) +
    ['+5 V', 'DIN', 'GND']
      .map(
        (l, i) =>
          line('151 ' + (69 + 65 * i) + 'H434', [gold, blue, ink][i], 7) +
          r(422, 56 + 65 * i, 30, 26, wood) +
          t(485, 76 + 65 * i, l, 18) +
          t(80, 76 + 65 * i, ['Halo-Kabel rot', '330-Ω-Draht', 'Halo-Kabel schw.'][i], 16),
      )
      .join('') +
    line('199 69V27H158', gold, 5) +
    dot(199, 69, 6, gold) +
    t(150, 33, 'Pro Micro RAW', 17, gold, 'end') +
    line('303 69V125', white, 16) +
    `<path d="M303 69V125a9 9 0 0 1 0 18V150M303 186V199" stroke="${ink}" stroke-width="4" fill="none"/>` +
    dot(303, 69, 6, gold) +
    dot(303, 199, 6, ink) +
    r(283, 150, 40, 36, ink, 4) +
    r(283, 176, 40, 10, silver) +
    t(336, 168, '+', 20, ink, 'start') +
    t(336, 190, '−', 20, ink, 'start') +
    t(333, 261, '1000 µF: + an +5 V, Minus-Streifen an GND'),
  {
    h: 285,
    parts: [['1×', '1000 µF', 'wire']],
    ok: 'Vier Drähte und der Kondensator am Anfang des Streifens. Pad-Namen auf dem Streifen lesen.',
  },
)
step(
  'Test 6: Halo',
  r(28, 20, 266, 266, ink) +
    rep(
      4,
      (j) =>
        `<g transform="rotate(${90 * j} 161 153)">` +
        rep(10, (i) => dot(50 + i * 25, 33, 7, '#ffe08a')) +
        '</g>',
    ) +
    probes([360, 80], [360, 100], [480, 60]) +
    meter(480, 60, '∞ Ω') +
    t(535, 245, 'erst: +5 V gegen GND', 15) +
    t(535, 265, 'kein Kurzschluss', 15),
  {
    h: 300,
    ok: 'Stromlos: +5 V gegen GND kein Kurzschluss. Dann einschalten: alle 40 LEDs leuchten, Lauf im Uhrzeigersinn. In der Web-UI den ersten Pixel zuordnen.',
  },
)
step(
  'Aufhängen',
  r(31, 12, 280, 280, wood) +
    r(64, 90, 109, 56, ink) +
    r(140, 145, 20, 34, black) +
    line('150 178V212Q150 260 40 280', ink, 8) +
    t(40, 306, '↙', 26) +
    rep(
      2,
      (i) =>
        r(54 + 181 * i, 34, 55, 28, ink) + dot(81 + 181 * i, 50, 8, white) + dot(81 + 181 * i, 242, 14, ink),
    ) +
    tag(360, 60, 280, 'Rückansicht · oben ist oben', green) +
    tick(380, 160) +
    t(510, 166, 'Display stützen', 19) +
    tick(380, 230, false) +
    t(510, 236, 'am Kabel tragen', 19),
  {
    h: 320,
    ok: `Stecker rein, Kabel unten links raus. Einhängen wie beim Probehängen (${ref(sTest)}).`,
    d: 'Abnehmen: Strom trennen, 13–14 mm anheben, nach vorn ziehen.',
  },
)

// ---------- overview + chapters ----------
const total = n
const overview = `<article id="top" class="intro"><div class="folio">MATRIX 128　 /　 V0.8　 ·　 BAUANLEITUNG<b>${total} SCHRITTE</b></div>
<h2>So baust du die Matrix</h2>
<p class="lead">Eine Anleitung, von oben nach unten. Jeder Schritt: ein Bild, eine Sache. Häkchen gibt es im Kapitel C beim Verkabeln.</p>
<div class="chaps">${chapters
  .map(
    (c) =>
      `<a class="chap ${c.id}" href="#${c.id}"><span class="cl">${c.letter}</span><b>${c.title}</b><small>${c.where} ${c.who} · Schritt ${c.from}–${c.from + c.steps.length - 1}</small></a>`,
  )
  .join('')}</div>
<p class="pdfs"><b>Zum Drucken:</b><a href="${PDF.a3}">Bohrschablone A3 (Schritt 2)</a><a href="${PDF.in3}">Innenschablone A3 (Schritt 2)</a><a href="${PDF.a4}">Einkaufsliste + Bohrtabelle A4</a><a href="${PDF.book}">Diese Anleitung als A4-Heft</a></p></article>`
export const guide =
  overview +
  chapters
    .map(
      (c) =>
        `<article id="${c.id}" class="chapter ${c.id}"><div class="folio">MATRIX 128　 /　 V0.8　 ·　 KAPITEL ${c.letter}<b>${c.where} ${c.who.toUpperCase()}</b></div><h2><span class="cl">${c.letter}</span> ${c.title}</h2><p class="lead">${c.intro}</p>${c.steps.join('')}</article>`,
    )
    .join('')
export const nav = chapters.map((c) => `<a href="#${c.id}">${c.letter} ${c.short}</a>`).join('')
void [violet, wood, strip, sWire, s9]
