// Workshop pictures. Local coordinates follow the component side, with the ports visible.
const ink = '#192f42',
  green = '#006855',
  red = '#c13b31',
  gold = '#b25505',
  blue = '#105899',
  violet = '#7046bc',
  white = '#fff',
  silver = '#c4d2d6',
  black = '#131c27',
  wood = '#efcc93',
  teal = '#008d76'
const rep = (n, f) => Array.from({ length: n }, (_, i) => f(i)).join('')
const r = (x, y, w, h, c, b = 4, s = 'none') =>
  `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${b}" fill="${c}" stroke="${s}" stroke-width="2"/>`
const dot = (x, y, a, c, s = 'none') =>
  `<circle cx="${x}" cy="${y}" r="${a}" fill="${c}" stroke="${s}" stroke-width="2"/>`
const t = (x, y, str, size = 19, c = ink, anchor = 'middle') =>
  `<text x="${x}" y="${y}" font-size="${size}" fill="${c}" text-anchor="${anchor}" font-weight="bold">${str}</text>`
const g = (x, y, k, body) => `<g transform="translate(${x} ${y}) scale(${k})">${body}</g>`
const line = (d, c = ink, w = 4) =>
  `<path d="M${d}" stroke="${c}" stroke-width="${w}" stroke-linecap="round" stroke-linejoin="round" fill="none"/>`
const tag = (x, y, w, label, c = green) => r(x, y, w, 32, c, 8) + t(x + w / 2, y + 23, label, 19, white)
const screw = (x, y) => dot(x, y, 10, silver, ink) + line(`${x - 5} ${y + 5}l10 -10`, ink, 3)
function idc(x, y) {
  return (
    r(x, y, 34, 88, black, 2, '#90a4ae') +
    r(x - 2, y + 36, 6, 16, '#647589') +
    rep(16, (i) => dot(x + 11 + 12 * (i % 2), y + 9 + 10 * (i >> 1), 2.6, wood))
  )
}
function panel() {
  return (
    r(0, 0, 320, 320, '#292931', 6, ink) +
    line('6 110H314M6 209H314M109 5V110M210 5V110M109 210V314M210 210V314', '#54545a', 8) +
    rep(8, (i) =>
      dot(
        [15, 160, 305, 15, 305, 15, 160, 305][i],
        [28, 14, 28, 160, 160, 292, 306, 292][i],
        7,
        black,
        '#ffcb5c',
      ),
    ) +
    rep(6, (i) => r(24 + i * 47, 140, 26, 10, black, 1) + r(24 + i * 47, 178, 26, 10, black, 1)) +
    idc(47, 15) +
    idc(239, 15) +
    t(94, 71, '→', 22, white) +
    t(222, 71, '→', 22, white) +
    t(146, 35, '↑', 22, white) +
    r(171, 27, 30, 62, black, 1, silver) +
    rep(4, (i) => r(178, 33 + i * 14, 16, 7, wood, 1)) +
    rep(3, (i) => rep(8, (j) => r(51 + i * 96, 232 + j * 8, 21, 4, wood, 1))) +
    t(160, 167, 'P3   64 × 64   32S', 17, white)
  )
}
function buck() {
  return (
    r(0, 0, 360, 158, '#095186', 7, ink) +
    rep(2, (i) => g(319 * i, 5, 1, r(0, 0, 41, 62, '#2898d0', 3, ink) + screw(20, 16) + screw(20, 46))) +
    r(-4, 85, 79, 64, black) +
    r(3, 81, 12, 72, '#3b434f') +
    r(284, 75, 81, 79, silver, 3, ink) +
    rep(2, (i) => r(303, 88 + i * 38, 36, 13, '#6e8292', 1)) +
    r(182, 76, 82, 76, '#949396', 8, ink) +
    r(96, 80, 54, 50, black, 2, silver) +
    r(190, 14, 42, 38, black, 2, silver) +
    rep(2, (i) => dot(77 + i * 197, 36, 27, silver, ink) + t(77 + i * 197, 41, i ? '470' : '100', 15)) +
    rep(5, (i) => r(122 + i * 10, 19, 6, 18, wood, 1)) +
    t(63, 72, 'IN', 14, white) +
    t(295, 72, 'OUT', 14, white) +
    t(326, 120, 'USB', 16) +
    t(35, 123, 'DC', 18, white)
  )
}
function hat() {
  return (
    r(0, 0, 360, 230, '#126555', 6, ink) +
    rep(4, (i) => dot(112 + (i % 2) * 232, 15 + 200 * (i >> 1), 9, ink, silver)) +
    rep(40, (i) => dot(132 + 10 * (i % 20), 11 + 10 * (i >> 1), 3, black, wood)) +
    r(5, 5, 46, 133, '#267ea8') +
    ['GND', 'VIN', 'VIN', 'GND']
      .map((l, i) => screw(26, 23 + 32 * i) + t(56, 29 + 32 * i, l, 15, white, 'start'))
      .join('') +
    t(165, 76, 'MPC1119', 19, white) +
    t(280, 50, 'EXTRA', 14, white) +
    rep(6, (i) =>
      dot(265 + 15 * (i % 3), 65 + 16 * Math.floor(i / 3), 5, black, i === 1 ? '#ffe381' : silver),
    ) +
    rep(3, (i) =>
      g(
        12 + i * 115,
        0,
        1,
        r(70, 109, 30, 38, black) +
          r(0, 163, 105, 38, black, 3, silver) +
          rep(16, (j) => dot(11 + 12 * (j % 8), 175 + 13 * (j >> 3), 3, wood)) +
          t(52, 220, 'P' + i, 16, white),
      ),
    )
  )
}
function micro() {
  return (
    r(0, 0, 164, 309, '#12619a', 7, ink) +
    r(51, -7, 62, 35, silver, 3, ink) +
    t(82, 17, 'USB', 15) +
    r(59, 127, 46, 52, black, 3, silver) +
    r(64, 213, 36, 17, silver) +
    r(63, 65, 38, 24, ink) +
    [
      ['TXO', 'RXI', 'GND', 'GND', '2', '3', '4', '5', '6', '7', '8', '9'],
      ['RAW', 'GND', 'RST', 'VCC', 'A3', 'A2', 'A1', 'A0', '15', '14', '16', '10'],
    ]
      .map((a, j) =>
        a
          .map(
            (l, i) =>
              dot(j ? 152 : 12, 28 + i * 24, 7, black, wood) +
              t(j ? 140 : 24, 33 + i * 24, l, 15, white, j ? 'end' : 'start'),
          )
          .join(''),
      )
      .join('')
  )
}
function fuse(x, y, l) {
  return (
    r(x, y, 91, 42, ink, 8) +
    r(x + 9, y + 6, 73, 30, l === '3 A' ? violet : '#994b25') +
    t(x + 45, y + 28, l, 19, white)
  )
}
// Each illustrated connector is one common net. Lines terminate at individual ports.
function wago(x, y, labels, c, name) {
  return g(
    x,
    y,
    1,
    tag(0, 0, 294, name, c) +
      r(202, 48, 90, labels.length * 39 + 6, '#dde4e3', 7, '#6a7d84') +
      labels
        .map((l, i) =>
          g(
            0,
            70 + i * 39,
            1,
            t(0, 6, l, 18, ink, 'start') +
              line('151 0H212', c, 7) +
              r(210, -14, 73, 28, '#ff8935', 4, '#a74e12') +
              r(226, -8, 48, 16, '#ec6618') +
              t(249, 6, i + 1, 17, white),
          ),
        )
        .join(''),
  )
}
const pair = (a, b, c, d, e = red) => wago(20, 15, a, e, b) + wago(365, 15, c, ink, d)
const row = (x, y, items) => items.map((s, i) => t(x, y + 30 * i, s, 19, ink, 'start')).join('')
const pic = (name, body, h = 310) =>
  `<svg role="img" aria-label="${name}" viewBox="0 0 680 ${h}" xmlns="http://www.w3.org/2000/svg"><title>${name}</title>${body}</svg>`
// IKEA-style parts strip: a small drawing, the count and a short name.
const ICON = {
  screw:
    r(9, 4, 22, 7, silver, 2, ink) + line('20 11V36', ink, 5) + line('15 17h10M15 23h10M15 29h10', ink, 1.5),
  washer: dot(20, 20, 14, silver, ink) + dot(20, 20, 5, white, ink),
  tube: r(13, 3, 14, 34, white, 3, ink) + line('20 3V37', silver, 3),
  tie:
    `<path d="M8 30C8 6 32 6 32 22" stroke="${ink}" stroke-width="4" fill="none"/>` +
    r(4, 26, 12, 10, ink, 2),
  tape: r(4, 10, 32, 20, '#9ad0e8', 3, ink) + line('10 10v20M18 10v20M26 10v20', white, 2),
  drill:
    line('20 3V30', silver, 6) +
    line('17 10l6 4M17 18l6 4M17 26l6 4', ink, 1.5) +
    `<path d="M17 30h6l-3 7z" fill="${ink}"/>`,
  tab: r(4, 8, 32, 24, silver, 2, ink) + dot(20, 16, 5, white, ink),
  felt: dot(20, 20, 15, '#8d7d6b', ink),
  shim: r(3, 16, 34, 4, '#2f9e6e', 1) + r(3, 22, 34, 4, '#2f9e6e', 1),
  wire: line('4 28C14 4 26 36 36 12', red, 4) + line('4 34C14 10 26 42 36 18', ink, 4),
  paper: r(5, 8, 30, 24, white, 2, ink) + line('11 20h18', teal, 3),
}
const parts = (list) =>
  `<div class="parts">${list
    .map(
      ([n, name, k]) =>
        `<span class="part"><svg viewBox="0 0 40 40">${ICON[k] || ''}</svg><b>${n}</b><small>${name}</small></span>`,
    )
    .join('')}</div>`
const pages = []
function page(id, title, step, blocks, warn) {
  const num = String(pages.length + 1).padStart(2, '0')
  pages.push(
    `<article id="${id}" class="ikea"><div class="folio">MATRIX 128　 /　 V0.8　 ·　 ${step}<b>${num}</b></div><h2>${title}</h2>` +
      blocks
        .map(
          (b, i) =>
            `<figure><h3><span>${i + 1}</span> ${b.l}</h3>${b.parts ? parts(b.parts) : ''}${pic(b.l, b.svg, b.h)}` +
            (b.ok ? `<p class="ok">${b.ok}</p>` : '') +
            (b.d ? `<details><summary>Details</summary><p>${b.d}</p></details>` : '') +
            '</figure>',
        )
        .join('') +
      (warn ? `<div class="check">⚠ ${warn}</div>` : '') +
      '</article>',
  )
}
const tick = (x, y, ok = true, k = 1) =>
  ok
    ? line(`${x - 14 * k} ${y}l${10 * k} ${10 * k}l${20 * k} -${24 * k}`, '#1f8a4c', 7 * k)
    : line(
        `${x - 13 * k} ${y - 13 * k}l${26 * k} ${26 * k}M${x + 13 * k} ${y - 13 * k}l-${26 * k} ${26 * k}`,
        red,
        7 * k,
      )
const tiles = rep(4, (i) =>
  g(20 + 145 * (i % 2), 14 + 145 * (i >> 1), 0.447, panel() + tag(135, 184, 50, 'P' + (i + 1), blue)),
)
const strip = (x, y, n, c = '#89ead0') =>
  r(x, y, n * 22, 22, white, 4, silver) + rep(n, (i) => dot(x + 11 + 22 * i, y + 11, 6, c))
const cell = (i, body, n, name) => {
  const x = 10 + 167 * (i % 4),
    y = 8 + 104 * (i >> 2)
  return (
    r(x, y, 160, 96, white, 8, '#dbe3e2') +
    `<svg x="${x + 4}" y="${y + 6}" width="78" height="84" viewBox="0 0 100 100" overflow="hidden">${body}</svg>` +
    t(x + 152, y + 42, n, 26, ink, 'end') +
    t(x + 154, y + 64, name.split(' + ')[0], 12, '#46606d', 'end') +
    (name.includes(' + ') ? t(x + 154, y + 80, '+ ' + name.split(' + ')[1], 12, '#46606d', 'end') : '')
  )
}
const partsGrid =
  cell(0, g(0, 0, 0.24, panel()), '4×', 'Panel + Kabel') +
  cell(1, g(0, 14, 0.2, buck()), '5×', 'Wandler HW-688') +
  cell(2, g(0, 4, 0.22, hat()), '1×', 'Pi 3B + HAT') +
  cell(3, g(14, 0, 0.25, micro()), '1×', 'Pro Micro') +
  cell(4, g(0, 8, 0.6, fuse(0, 0, '7,5 A')) + g(0, 42, 0.6, fuse(0, 0, '3 A')), '2×', 'Sicherungshalter') +
  cell(
    5,
    rep(
      2,
      (k) =>
        r(4, 6 + 34 * k, 50 - 12 * k, 24, '#dde4e3', 3, '#6a7d84') +
        rep(5 - 2 * k, (j) => r(9 + 9 * j, 12 + 34 * k, 6, 14, '#ff8935', 1)),
    ),
    '6+2',
    'WAGO 3er + 5er',
  ) +
  cell(
    6,
    dot(36, 38, 34, black) +
      rep(4, (j) => dot(24 + 24 * (j % 2), 26 + 24 * (j >> 1), 7, j < 2 ? red : silver)),
    '1×',
    'Kycon-Buchse',
  ) +
  cell(
    7,
    r(2, 20, 76, 28, silver, 3) + line('2 22H78', red, 4) + r(80, 16, 18, 36, ink, 2),
    '2+2',
    'Flachband 30 cm + kurz',
  ) +
  cell(8, g(0, 30, 0.5, strip(0, 0, 8)), '40', 'LEDs WS2812B') +
  cell(
    9,
    r(16, 8, 34, 52, ink, 6) + r(16, 40, 34, 10, silver) + line('24 60v18M42 60v18', silver, 3),
    '1×',
    '1000 µF',
  ) +
  cell(
    10,
    g(42, 26, 0.8, line('-48 0H48', ink, 4) + r(-30, -10, 60, 20, wood, 8, ink)) +
      g(42, 60, 0.8, line('-48 0H48', ink, 4) + r(-30, -10, 60, 20, wood, 8, ink)),
    '2×',
    '730 Ω + 330 Ω',
  ) +
  cell(
    11,
    rep(3, (k) => dot(16 + 30 * k, 38, 13 - 3 * k, [red, ink, violet][k], ink)),
    '3',
    'Litze 1,5 / 0,75 / 0,25',
  )
page(
  'start',
  'Alles einpacken',
  'VORHER · ZU HAUSE',
  [
    {
      l: 'Papier an beide Wandschrauben drücken',
      parts: [['1×', 'Papierstreifen', 'paper']],
      svg:
        r(50, 34, 580, 59, white, 2, silver) +
        rep(2, (i) => screw(108 + 464 * i, 64)) +
        line('108 106v14H572v-14', teal, 3) +
        t(340, 152, 'Zu Hause: Papier über beide Köpfe drücken', 21, green),
      h: 175,
      ok: 'Den Streifen mitnehmen. Damit werden die Schienen in der Werkstatt ausgerichtet.',
    },
    {
      l: 'Alle Teile zählen',
      svg: partsGrid,
      h: 320,
      ok: 'Dazu: Schaumband 2 mm, Kabelbinder, Schrumpfschlauch, Gewebeband, Multimeter, Lötkolben + Zinn.',
      d: 'Litze auf der Rolle mitnehmen und vor Ort ablängen: die Wege hängen vom gebohrten Holz ab. 3-A-Sicherung und die zwei 30-cm-Flachbandkabel extra kaufen, sie waren nicht bestellt.',
    },
  ],
  'Drucke: 1 Schienen, Puffer, Schuhe · 2 Gehäuse + Röhrchen · 3 Halo-Teile · dazu 16 dünne Extra-Plättchen.',
)
page(
  'drill',
  'Trocken anpassen, dann bohren',
  'SCHRITT 1–2 · WANDSEITE',
  [
    {
      l: 'Panels mit LEDs aufs Tuch, umgurten, Schablone prüfen',
      parts: [
        ['2', 'A3-Blätter', 'paper'],
        ['1', 'Spanngurt', 'tie'],
      ],
      svg:
        tiles +
        r(15, 9, 299, 299, 'none', 9, teal) +
        line('6 160H323', gold, 9) +
        r(146, 148, 36, 24, ink, 3) +
        r(368, 24, 270, 92, white, 3, ink) +
        r(368, 108, 270, 92, white, 3, ink) +
        r(369, 108, 268, 10, '#d6dde0', 0) +
        t(392, 60, 'A1', 22) +
        t(392, 176, 'B1', 22) +
        rep(4, (i) => line(`${450 + 50 * i} 64h16m-8 -8v16M${450 + 50 * i} 158h16m-8 -8v16`, teal, 3)) +
        r(390, 236, 200, 14, ink, 2) +
        t(490, 280, '100 mm', 20) +
        tick(620, 246),
      ok: 'Jedes P-Kreuz trifft eine Hülse. Beide 100-mm-Balken messen genau 100 mm.',
      d: 'A1 über B1, die grauen 10-mm-Streifen decken sich. Außenmaß 383 ± 0,5 mm in beide Richtungen, Diagonalen gleich (± 1 mm). Kreuze gegen das Licht ausrichten. Danach die Schablone wieder abnehmen.',
    },
    {
      l: 'Schablone aufs Holz • Elektronik trocken auflegen',
      svg:
        r(20, 15, 254, 254, wood) +
        r(48, 88, 88, 41, white) +
        g(47, 51, 0.74, fuse(0, 0, '3 A')) +
        g(48, 225, 0.74, fuse(0, 0, '7,5 A')) +
        rep(5, (i) => g(i === 2 ? 60 : 177, [80, 103, 194, 194, 57][i], 0.12, buck())) +
        r(330, 40, 300, 190, white, 8, silver) +
        r(380, 90, 200, 90, 'none', 2, ink) +
        `<path d="M380 90h200v90H380z" fill="none" stroke="${teal}" stroke-dasharray="8 6" stroke-width="3"/>` +
        g(400, 100, 0.42, hat()) +
        t(480, 70, 'Fenster der Schablone', 18, teal) +
        line('136 88L380 90M136 129L380 180', teal, 2) +
        tick(600, 210),
      h: 282,
      ok: 'Pi + HAT samt Kabeln passen ins Papierfenster. Je Sicherungshalter 2 Löcher Ø4 markieren.',
      d: 'Erst sägen, wenn der verdrahtete Stapel ins Papierfenster passt. USB-Überstand und Flachbandkabel in der Tiefe prüfen. Alle Teile wieder abnehmen.',
    },
    {
      l: 'Ohne Panels bohren',
      parts: [
        ['Ø2', 'überall vor', 'drill'],
        ['Ø3,5', 'H G U', 'drill'],
        ['Ø4', 'K', 'drill'],
        ['Ø6', 'P S', 'drill'],
        ['Ø8', 'Fensterecken', 'drill'],
        ['Ø10', 'L', 'drill'],
      ],
      svg:
        rep(2, (k) =>
          g(
            20 + 340 * k,
            0,
            1,
            (k
              ? r(20, 196, 260, 40, '#292931', 4) + rep(10, (i) => dot(36 + 25 * i, 216, 5, black, '#ffcb5c'))
              : r(20, 214, 260, 16, ink, 2) + r(40, 230, 14, 34, ink) + r(246, 230, 14, 34, ink)) +
              r(40, 166, 220, 30, wood, 3) +
              r(112, 34, 80, 46, '#5a6670', 8) +
              r(188, 44, 40, 70, '#5a6670', 8) +
              r(140, 80, 24, 24, ink, 3) +
              line('152 104V162', silver, 6),
          ),
        ) +
        tick(300, 120) +
        tick(640, 120, false),
      h: 270,
      ok: 'Nie über den Panels bohren: Späne und Bohrer treffen sonst die LEDs.',
      d: 'Ø2 an jeder Marke vorbohren, dann auf Maß aufbohren. Fenster: Ecken Ø8, innen an der Linie sägen, entgraten. Die 4 Halterlöcher sind auf keiner Schablone, sie kommen vom Auflegen.',
    },
  ],
  'Nur die A3-Schablonen sind 1:1. Diese Bilder zeigen nur, wie.<span class="pdfs inline"><a href="https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-bohrschablone-A3.pdf">Bohrschablonen A3</a><a href="https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-anleitung-A4.pdf">Bohrtabelle A4</a></span>',
)
// WAGO positions on the inside face (layout coordinates = 211 - x, 212 - y of v08.py); n = levers.
const WAGOS = [
  { id: 'v5', x: 189, y: 112, n: 3, c: gold, label: '5 V' },
  { id: 'g5', x: 189, y: 157, n: 3, c: ink, label: 'GND' },
  { id: 'hp', x: 150, y: 297, n: 3, c: red, label: '24V+' },
  { id: 'hm', x: 107, y: 297, n: 3, c: ink, label: '24V−' },
  { id: 'pp', x: 150, y: 366, n: 5, c: red, label: '24V+' },
  { id: 'pm', x: 104, y: 366, n: 5, c: ink, label: '24V−' },
  { id: 'jp', x: 276, y: 232, n: 3, c: red, label: '+', below: true },
  { id: 'jm', x: 216, y: 232, n: 3, c: ink, label: '−', below: true },
]
const wagoSlot = (w, k) => [w.x - (w.n - 1) * 5 + 10 * k, w.y + 3]
function wagoIcon(w) {
  const wd = w.n * 10 + 6
  return (
    `<g data-comp="w-${w.id}">` +
    r(w.x - wd / 2, w.y - 13, wd, 25, '#dde4e3', 3, '#6a7d84') +
    r(w.x - wd / 2, w.y - 13, wd, 6, w.c, 2) +
    rep(w.n, (k) => r(wagoSlot(w, k)[0] - 3.5, w.y - 4, 7, 14, '#ff8935', 1.5)) +
    t(w.x, !w.below && w.y < 330 && w.y > 200 ? w.y - 17 : w.y + 25, w.label, 10, w.c === gold ? gold : w.c) +
    '</g>'
  )
}
// DC socket: in the pod's bottom wall at v08 x = -45; its wires come through the window.
const SOCKET = [256, 196]
const socketIcon = () =>
  `<g data-comp="socket"><circle cx="${SOCKET[0]}" cy="${SOCKET[1]}" r="11" fill="#131c27" stroke="#c4d2d6" stroke-width="2"/>` +
  ['+A', '+B', '−A', '−B']
    .map((k, i) =>
      dot(SOCKET[0] - 4 + 8 * (i % 2), SOCKET[1] - 4 + 8 * (i >> 1), 2.6, k[0] === '+' ? red : '#8a9ba4'),
    )
    .join('') +
  t(SOCKET[0] + 30, SOCKET[1] + 4, 'Buchse', 9) +
  '</g>'
const centers = [
  [96, 57],
  [96, 22],
  [-96, -116],
  [96, -116],
  [96, 92],
]
function layout(legend = true) {
  const X = (x) => 211 - x,
    Y = (y) => 212 - y
  return (
    r(19.5, 20.5, 383, 383, wood, 3, '#c7a46d') +
    t(211, 15, '↑ OBEN', 16) +
    r(235, 117, 133, 62, white) +
    g(256, 120, 0.24, hat()) +
    g(238, 127, 0.135, micro()) +
    centers
      .map(([x, y], i) =>
        g(
          X(x),
          Y(y),
          1,
          '<g transform="rotate(180)">' +
            g(-32, -14, 0.177, buck()) +
            '</g>' +
            tag(-69, -15, 34, i + 1, blue),
        ),
      )
      .join('') +
    g(273, 85, 0.6, fuse(0, 0, '3 A')) +
    g(272, 357, 0.6, fuse(0, 0, '7,5 A')) +
    WAGOS.map((w) => wagoIcon(w)).join('') +
    socketIcon() +
    (legend
      ? tag(430, 40, 230, 'Innenseite', ink) +
        rep(
          4,
          (i) =>
            tag(430, 96 + 40 * i, 34, i + 1, blue) +
            t(476, 119 + 40 * i, '→ Panel P' + (i + 1), 18, ink, 'start'),
        ) +
        tag(430, 256, 34, 5, blue) +
        t(476, 279, '→ Pi + Halo', 18, ink, 'start') +
        t(430, 330, '⚡ = Buchse (im Gehäuse)', 16, ink, 'start')
      : '')
  )
}
page(
  'map',
  'Innenseite: wo kommt was hin',
  'SCHRITT 5 · INNENSEITE',
  [
    {
      l: 'Holz wenden: Innenseite oben, OBEN bleibt oben',
      svg: layout(),
      h: 420,
      ok: 'Wandler 1–4 versorgen Panel P1–P4. Beide Enden jeder Leitung beschriften.',
      d: 'P1–P4 zählen immer mit den LEDs nach unten (Rückansicht). Das P1-Stromkabel am 3-A-Halter vorbei führen. Die Positionen sind nicht maßstäblich: Abstand zu Lüftungslöchern, Schienen und Hebelweg der WAGOs beim Auflegen prüfen.',
    },
    {
      l: 'Wandler: Schaumband + 2 Binder',
      parts: [
        ['10×', 'Binder Wandler', 'tie'],
        ['2×', 'Binder Halter', 'tie'],
        ['5×', 'Schaumband 2 mm', 'tape'],
      ],
      svg:
        rep(3, (i) =>
          g(162, 69 + 64 * i, 1, '<g transform="rotate(180)">' + g(0, 0, 0.36, buck()) + '</g>'),
        ) +
        rep(
          2,
          (i) =>
            line(64 + i * 65 + ' 9v192', ink, 5) + rep(4, (j) => dot(64 + i * 65, 9 + j * 64, 6, white, ink)),
        ) +
        r(250, 120, 400, 18, '#9ad0e8', 3, ink) +
        g(330, 50, 0.6, buck()) +
        rep(2, (i) => line(`${360 + 156 * i} 36v116`, ink, 8)) +
        t(546, 70, '2×', 30, ink, 'start'),
      h: 215,
      ok: 'Mittleres Loch: 2 Binder. An jedem Ende 20 mm frei für die Drähte.',
      d: 'Hebelweg der WAGOs und Sicherungskappen testen. Klemmt ein Binder: anhalten, beide Seiten prüfen, erst dann ein Loch ändern. Erst nach dem Bohren montieren.',
    },
  ],
  'Immer zuerst DC und USB am Wandler suchen – manche Bilder zeigen ihn gedreht.',
)
page(
  'mount',
  'Außenteile anschrauben',
  'SCHRITT 3–4 · WANDSEITE',
  [
    {
      l: 'Halo-Teile, Gehäuse, Puffer, Schienen',
      parts: [
        ['16×', 'M3×12 Halo', 'screw'],
        ['6×', 'M3×12 Gehäuse', 'screw'],
        ['2×', 'M3×12 Puffer', 'screw'],
        ['6×', 'M3×20 Schienen', 'screw'],
        ['6×', 'Scheibe M4', 'washer'],
      ],
      svg:
        r(20, 10, 290, 290, wood) +
        rep(
          2,
          (i) =>
            r(40, 18 + 260 * i, 250, 15, ink) +
            r(26 + 262 * i, 36, 14, 237, ink) +
            r(60 + i * 162, 42, 49, 32, ink) +
            dot(85 + i * 162, 61, 8, white) +
            dot(85 + i * 162, 249, 14, ink),
        ) +
        r(55, 99, 104, 57, ink) +
        rep(2, (i) => rep(4, (j) => dot([34, 94, 236, 295][j], i ? 286 : 26, 6, white, teal))) +
        r(350, 40, 300, 36, white, 3, silver) +
        rep(2, (i) => line(`${410 + 180 * i} 40v36`, red, 4)) +
        rep(2, (i) => r(398 + 180 * i, 110, 24, 150, ink, 6) + dot(410 + 180 * i, 140, 9, white)) +
        rep(2, (i) => t(410 + 180 * i, 100, '↓', 26, red)) +
        t(500, 30, 'Papierstreifen', 16, '#46606d') +
        t(500, 290, 'Schienen: Marke über den Schlitz', 18) +
        t(107, 133, 'Gehäuse', 16, white) +
        t(165, 30, 'Halo-Teil', 13, white),
      ok: 'Schienen locker, Papierstreifen auflegen, Marken über die Schlitze, dann festziehen.',
      d: 'TA/TB oben + unten, SA/SB an den Seiten, Eckschlitze nach außen. Unter jedem Halo-Teil bleibt ein P-Loch frei. Probehängen am Testbrett: zwei Schrauben im Papierabstand, 10 mm Luft unter dem Kopf.',
    },
    {
      l: 'Pi kopfüber ans Dach, dann HAT',
      parts: [
        ['4×', 'M2,5×10', 'screw'],
        ['2', 'Streifen Gewebeband', 'tape'],
      ],
      svg:
        r(28, 30, 34, 166, wood) +
        r(62, 101, 110, 24, silver) +
        line('168 112l44 -37v74Z', ink, 9) +
        line('62 68V52H168V68', teal) +
        t(115, 40, '10 mm', 19, green) +
        t(128, 229, 'Bis Kegelfuß') +
        g(330, 26, 0.76, hat()) +
        t(466, 230, '1 Pi  →  2 HAT'),
      h: 255,
      ok: 'Den HAT mit 2 Streifen Gewebeband am Pi sichern. Pro Micro daneben festkleben.',
      d: 'Beide Stiftleisten genau ausrichten, dann den HAT aufstecken. Zugang für Buchse und Halo-Kabel frei lassen. Das Gehäuse zum Bestücken abnehmen und danach mit denselben 6 Schrauben wieder festschrauben.',
    },
  ],
  'Stopp, wenn der Stapel wackelt oder die Sägekante berührt.',
)
const converter =
  g(160, 77, 1, buck()) +
  [
    ['VIN +', red],
    ['VIN −', ink],
    ['5V +', gold],
    ['GND', ink],
  ]
    .map(([l, c], i) =>
      g(
        i < 2 ? 0 : 520,
        98 + 30 * (i % 2),
        1,
        line(i < 2 ? '97 0H178' : '-18 0H63', c, 7) + t(i < 2 ? 53 : 112, 7, l, 20, c),
      ),
    )
    .join('') +
  t(340, 41, 'HW-688  •  BAUTEILSEITE', 22) +
  t(189, 268, 'Hohlbuchse') +
  t(488, 268, 'USB-A')
page(
  'power',
  'Wandler: die vier Schrauben',
  'SCHRITT 5 · WANDLER',
  [
    {
      l: 'Bauteile oben • DC links, USB rechts',
      svg: converter,
      h: 287,
      ok: 'Oben = Plus. Hohlbuchse und USB bleiben leer.',
      d: 'Beide äußeren Schrauben an der langen Platinenkante sind Plus. Jede Platine einzeln prüfen.',
    },
    {
      l: 'Lötseite: Beschriftung bestätigen',
      svg:
        r(160, 36, 360, 158, '#24466b') +
        r(160, 37, 72, 65, black) +
        r(449, 37, 71, 65, silver) +
        rep(
          4,
          (i) =>
            dot(i < 2 ? 180 : 500, 142 + (i % 2) * 30, 8, wood) +
            t(i < 2 ? 228 : 451, 149 + (i % 2) * 30, ['VIN−', 'VIN+', 'GND', '5V'][i], 19, white),
        ) +
        t(340, 235, 'LÖTSEITE  •  DC links / USB rechts'),
      h: 257,
      ok: 'Stromlos auf Kurzschluss prüfen.',
    },
  ],
  'Jeder Wandler einzeln ohne Last an 24 V: 5,0–5,35 V → gut. Sonst nicht anschließen. Plus-Ausgänge verschiedener Wandler nie verbinden.',
)
page(
  'socket',
  'Buchse: Kelche bestimmen und anlöten',
  'SCHRITT 5 · BUCHSE',
  [
    {
      l: 'Stromlos: jeder Stift → welcher Kelch?',
      svg:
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
        t(340, 200, 'Stromlos', 17, red) +
        t(555, 28, 'Kycon Lötseite') +
        g(
          444,
          36,
          0.99,
          r(61, 0, 100, 243, ink, 43) +
            rep(2, (i) => dot(111, 19 + 204 * i, 11, white)) +
            dot(111, 122, 91, black) +
            rep(2, (i) => r(94, 32 + 171 * i, 34, 8, silver)) +
            rep(
              4,
              (i) =>
                dot(81 + 60 * (i % 2), 92 + 60 * (i >> 1), 18, ink, wood) +
                t(81 + 60 * (i % 2), 99 + 60 * (i >> 1), '?', 20, white),
            ),
        ),
      h: 286,
      ok: 'Kelche markieren: +A +B −A −B.',
      d: 'Mit gestecktem Stecker (Netzteil aus der Steckdose!) per Durchgangsprüfung zuordnen. Auf die Steckercodierung achten. Pin-Nummern aus dem Datenblatt nie einfach übertragen. Flache Laschen frei lassen.',
    },
    {
      l: 'Plus-Paar und Minus-Paar: je ein 3er-WAGO',
      parts: [
        ['4×', '0,75 mm² an die Kelche', 'wire'],
        ['2×', 'M3×16 Buchse', 'screw'],
      ],
      svg:
        pair(
          ['Plus-Kelch A', 'Plus-Kelch B', '→ 7,5-A-Sicherung'],
          'Buchse Plus (3er)',
          ['Minus-Kelch A', 'Minus-Kelch B', '→ Haupt-Vert. −'],
          'Buchse Minus (3er)',
        ) +
        line('65 265H600', red, 7) +
        fuse(262, 244, '7,5 A') +
        t(65, 242, 'Buchse +', 18, red) +
        t(585, 242, 'Haupt +', 18, red),
      h: 310,
      ok: 'Schrumpfschlauch über jeden Kelch. Ab dem WAGO 1,5 mm².',
      d: 'Flanschlöcher der Buchse auf Ø3,5 aufbohren und mit 2 × M3×16 ins Gehäuse. Die beiden Buchsen-WAGOs sitzen auf der Innenseite unter dem Fenster (Bild 03). Die 1,5-mm²-Leitung zur Sicherung gegen Scheuern schützen.',
    },
    {
      l: 'Mit Netzteil messen: 24 V an jedem Paar',
      svg:
        dot(150, 140, 92, black) +
        rep(
          4,
          (j) =>
            dot(115 + 70 * (j % 2), 105 + 70 * (j >> 1), 20, j < 2 ? red : ink, wood) +
            t(115 + 70 * (j % 2), 112 + 70 * (j >> 1), ['+A', '+B', '−A', '−B'][j], 15, white),
        ) +
        r(410, 50, 170, 200, '#f4c430', 18, ink) +
        r(432, 72, 126, 56, '#cfe3c8', 6, ink) +
        t(495, 112, '24,0', 34) +
        t(150, 270, 'Netzteil AN', 18, red) +
        dot(495, 196, 30, '#333', silver) +
        line('115 105C260 20 380 40 440 250', red, 4) +
        line('115 175C240 290 400 300 545 250', ink, 4),
      h: 290,
      ok: 'Alle vier Paare (+A/−A, +A/−B, +B/−A, +B/−B) zeigen +24 V.',
      d: 'Zeigt ein Paar 0 V oder −24 V: Netzteil ausstecken, Markierung und Lötung prüfen. Erst danach weiter verdrahten.',
    },
  ],
  'Vor jeder Änderung das Netzteil ausstecken.',
)
page(
  'distribution',
  '24 V verteilen',
  'SCHRITT 5 · VERTEILUNG',
  [
    {
      l: 'Haupt-Verteiler (3er) • ein Draht je Hebel',
      svg:
        pair(
          ['von 7,5 A', '→ Panel-Vert. +', 'Wandler 5 VIN+'],
          '24 V Plus • Haupt',
          ['von Buchse −', '→ Panel-Vert. −', 'Wandler 5 VIN−'],
          '24 V Minus • Haupt',
        ) + t(340, 247, 'Je 1 Brücke: Haupt → Panel-Verteiler (+ und −)', 22),
      h: 275,
      ok: '11 mm abisolieren, Hebel zu, an jeder Ader ziehen.',
      d: 'Plus und Minus in getrennte Klemmen. Die Portnummern sind nur zur Orientierung.',
    },
    {
      l: 'Panel-Verteiler (5er) • Wandler 1–4',
      svg: pair(
        ['← Haupt +', 'Wandler 1 VIN+', 'Wandler 2 VIN+', 'Wandler 3 VIN+', 'Wandler 4 VIN+'],
        '24 V Plus • Panels',
        ['← Haupt −', 'Wandler 1 VIN−', 'Wandler 2 VIN−', 'Wandler 3 VIN−', 'Wandler 4 VIN−'],
        '24 V Minus • Panels',
      ),
      h: 265,
      ok: 'Je Wandler 0,75 mm² zur blauen Klemme neben der Hohlbuchse.',
      d: 'Kabel weg von Lüftungslöchern und Schraubwegen.',
    },
  ],
  'Test 1 + 2: an beiden Verteilern 24 V mit richtiger Polung, dann jeder Wandler einzeln ohne Last 5,0–5,35 V. Zwischen den Messungen stromlos.',
)
page(
  'panels',
  'Ein Panel pro Wandler',
  'SCHRITT 5 · PANELSTROM',
  [
    {
      l: 'Panel-Rückseite: IN links, Strom Mitte, OUT rechts',
      svg:
        g(18, 12, 0.91, panel()) +
        tag(46, 100, 60, 'IN', blue) +
        tag(157, 100, 60, '⚡', red) +
        tag(221, 100, 60, 'OUT', blue) +
        tag(340, 26, 310, '↑  OBEN     •     Pfeile →', green) +
        t(495, 120, 'Bestückte Stecker nutzen', 18) +
        tick(410, 160) +
        t(495, 220, 'Leere Lötflächen', 18) +
        tick(410, 250, false),
      h: 310,
      ok: 'Alle vier Panels liegen gleich: Pfeile nach oben und rechts.',
      d: 'Rückansicht, LEDs unten. Die Stecker liegen über der Panelmitte. VCC und GND auf jeder Platine lesen.',
    },
    {
      l: 'USB-Seite → Panel-Stromkabel • 4 ×',
      svg:
        g(22, 80, 0.72, buck()) +
        line('267 95H386V71H517M387 95V116H517', red, 7) +
        line('267 117H338V162H517M338 162V207H517', ink, 7) +
        dot(386, 95, 5, red) +
        dot(338, 162, 5, ink) +
        r(513, 48, 55, 182, black) +
        rep(
          4,
          (i) =>
            r(522, 61 + i * 45, 33, 19, wood) +
            t(610, 78 + i * 45, i < 2 ? 'VCC' : 'GND', 20, i < 2 ? red : ink),
        ) +
        t(152, 54, 'Wandler 1 / 2 / 3 / 4') +
        t(340, 276, '1 → P1   •   2 → P2   •   3 → P3   •   4 → P4', 21),
      h: 310,
      ok: 'Das Kabel des Panels direkt in die Schraubklemme: rot = VCC, schwarz = GND.',
      d: 'Erst trocken legen. Reicht ein Kabel nicht (P1 ist am weitesten weg), mit 1,5 mm² und den zwei Reserve-WAGOs verlängern. Beide Adern auf Durchgang prüfen.',
    },
  ],
  'Panel-Stecker erst zu Test 4 einstecken – „Draht für Draht“ sagt wann. Plus-Ausgänge der Wandler nie verbinden.',
)
page(
  'pi',
  'Wandler 5 → Pi und Halo',
  'SCHRITT 5 · PI + HALO',
  [
    {
      l: 'Zwei 3er-WAGOs • 24 V fernhalten',
      svg:
        pair(
          ['Wandler 5 5V', 'HAT VIN', '→ 3-A-Sicherung'],
          '5 V Plus • Pi + Halo',
          ['Wandler 5 GND', 'HAT GND', 'Streifen GND'],
          'GND • Pi + Halo',
          gold,
        ) +
        line('72 255H609', gold, 7) +
        fuse(274, 234, '3 A') +
        t(80, 231, '5-V-Verteiler') +
        t(570, 231, 'Streifen +5 V'),
      h: 294,
      ok: 'Nie zwei Drähte in einen Hebel.',
    },
    {
      l: 'MPC1119 V2 • 40-pol. Leiste oben',
      svg:
        g(207, 34, 1.22, hat()) +
        line('56 62H238', ink, 7) +
        line('56 101H238', gold, 7) +
        t(110, 45, 'GND-Verteiler') +
        t(110, 133, '5-V-Verteiler', 19, gold) +
        line('56 179H238', ink, 5) +
        t(99, 166, 'Pro Micro −', 16),
      h: 332,
      ok: 'Klemmen-Namen auf deiner Platine lesen. Pi-USB-Buchse bleibt leer.',
      d: 'Unteres GND → Pro Micro GND, vorher Durchgang prüfen. Kein Panelstrom über den HAT.',
    },
  ],
  'Test 3: Pi startet, am HAT unter Last mindestens 4,9 V. Sonst stoppen.',
)
const resistor = (x, y, n, c) =>
  g(x, y, 1, line('-48 0H48', c, 5) + r(-37, -12, 74, 24, wood, 9, ink) + t(0, 6, n, 16))
page(
  'signals',
  'Pro Micro verdrahten',
  'SCHRITT 5 · DATEN',
  [
    {
      l: 'GPIO14 am HAT finden • Pin 8 prüfen',
      svg:
        g(14, 32, 0.94, hat()) +
        line('277 93L353 52H408', violet, 4) +
        dot(277, 93, 7, violet, white) +
        r(402, 25, 264, 172, ink) +
        rep(6, (i) =>
          dot(450 + 83 * (i % 3), 93 + 44 * Math.floor(i / 3), 13, i === 1 ? violet : black, wood),
        ) +
        t(534, 62, 'IO2　 IO14　 IO3', 19, white) +
        t(534, 180, 'IO21　 IO26　 IO16', 18, white) +
        t(535, 231, 'EXTRA • oben Mitte', 18, violet),
      h: 268,
      ok: 'Stromlos Durchgang IO14 → Pi-Pin 8 prüfen.',
      d: 'Manche MPC1119 sind fälschlich mit IO12 beschriftet. GPIO15 bleibt für die Panel-Adressierung.',
    },
    {
      l: 'USB oben • 4 Drähte • TXO bleibt frei',
      parts: [
        ['1×', '730 Ω', 'wire'],
        ['1×', '330 Ω', 'wire'],
      ],
      svg:
        g(264, 18, 1, micro()) +
        line('124 70H276', violet, 6) +
        resistor(187, 70, '730 Ω', violet) +
        t(13, 77, 'GPIO14', 20, violet, 'start') +
        line('36 94H276', ink, 5) +
        t(118, 126, 'HAT GND') +
        line('119 238H276', blue, 6) +
        resistor(185, 238, '330 Ω', blue) +
        t(11, 245, 'LED-DIN', 19, blue, 'start') +
        line('416 46H640', gold, 6) +
        t(540, 78, 'RAW → Streifen +5 V', 17, gold),
      h: 345,
      ok: 'RXI ← Daten · GND ↔ HAT · 6 → Streifen · RAW ← +5 V vom Streifen.',
      d: 'RXI ist Pin 0. Pin 6 ist links das neunte Loch von oben. RAW hängt am +5-V-Punkt des Streifens (hinter der 3-A-Sicherung). 5,2 V an RAW liegen unter SparkFuns Angabe (6 V), liefen am Tisch (23.11.) aber mit ca. 4,9 V.',
    },
  ],
  'Vor dem Flashen per USB den RAW-Draht abziehen.',
)
page(
  'ribbons',
  'Die zwei Flachbandketten',
  'SCHRITT 5 · HUB75',
  [
    {
      l: 'Zwei Ketten: HAT → links → rechts',
      parts: [
        ['2×', '30 cm', 'wire'],
        ['2×', 'kurz', 'wire'],
      ],
      svg:
        g(30, 82, 0.61, hat()) +
        rep(2, (i) =>
          g(
            281,
            12 + 171 * i,
            1,
            rep(
              2,
              (j) => g(200 * j, 0, 0.49, panel()) + tag(200 * j + 51, 67, 55, 'P' + (2 * i + 1 + j), blue),
            ) +
              line('126 28H231', i ? violet : blue, 11) +
              t(180, 56, '→', 25),
          ),
        ) +
        line('80 194V232H18V29H312', blue, 9) +
        line('150 194V322H247V211H312', violet, 9) +
        t(155, 57, 'HAT P0 • 30 cm', 18, blue) +
        t(198, 345, 'HAT P1 • 30 cm', 18, violet),
      h: 352,
      ok: 'HAT P0 → P1 IN. HAT P1 → P3 IN. Kurze Kabel: P1 → P2, P3 → P4. HAT P2 bleibt frei.',
    },
    {
      l: 'Rote Ader = Pin 1 an beiden Enden',
      svg:
        r(55, 56, 210, 90, black) +
        r(134, 49, 46, 16, white) +
        rep(16, (i) => dot(75 + (i % 8) * 24, 84 + 36 * (i >> 3), 6, wood)) +
        r(390, 24, 226, 176, silver) +
        rep(15, (i) => line(410 + 13 * i + ' 25V185', '#8e9ba2', 5)) +
        line('396 25V181', red, 8) +
        r(377, 145, 250, 57, ink) +
        r(480, 132, 39, 19, ink) +
        t(325, 110, '↔', 32) +
        t(340, 240, 'Codiernase in die Lücke'),
      h: 263,
      ok: 'Flach legen, nichts einklemmen.',
    },
  ],
  'Flachband erst stecken, wenn alle vier Panels Strom haben (nach Test 4). Nie ein Panel ohne Strom ansteuern. Nur stromlos stecken.',
)
const cornerJoint =
  r(340, 60, 200, 40, white, 4, silver) +
  rep(3, (i) => r(500, 63 + 12 * i, 30, 9, wood, 2)) +
  r(586, 130, 40, 180, white, 4, silver) +
  rep(3, (i) => r(589 + 12 * i, 140, 9, 30, wood, 2)) +
  rep(3, (i) =>
    line(
      `530 ${67 + 12 * i}C${560 + 12 * i} ${67 + 12 * i} ${593 + 12 * i} ${110} ${593 + 12 * i} 140`,
      [gold, blue, ink][i],
      4,
    ),
  ) +
  t(440, 132, '+5V  DO  GND', 15) +
  t(560, 330, '+5V  DI  GND', 15) +
  t(440, 40, 'Jede Ecke: 3 kurze Drähte', 18)
page(
  'halo',
  'Halo-Streifen löten',
  'ZU HAUSE · LÖTKOLBEN',
  [
    {
      l: 'Daten laufen oben → rechts → unten → links (von der Wand)',
      parts: [
        ['4×', '10 LEDs', 'wire'],
        ['9×', 'Draht 6 cm', 'wire'],
      ],
      svg:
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
        rep(
          3,
          (i) =>
            dot([272, 272, 50][i], [33, 273, 273][i], 10, 'none', gold) +
            t([300, 300, 22][i], [33, 298, 298][i], 'E' + (i + 1), 15, gold),
        ) +
        t(160, 160, '40 LEDs', 23, white) +
        t(161, 322, 'von der Wand gesehen', 15) +
        cornerJoint,
      h: 335,
      ok: 'An jeder Ecke E1–E3: DO → DI, +5V → +5V, GND → GND. Das letzte DO bleibt frei.',
      d: 'Reihenfolge: 1. den ganzen Streifen ungeschnitten am Tisch mit dem Pro Micro testen. 2. an den Schnittmarken in 4 × 10 schneiden. 3. nach dem Verschrauben der Rückwand jedes Stück von seiner Ecke durch den Schlitz in den Kanal schieben. 4. an den Ecken löten. Fehlten die Halo-Teile in der Werkstatt: 16 Panelschrauben raus, Rückwand abheben, Halo-Teile mit 16 × M3×12 von innen, wieder zu.',
    },
    {
      l: 'Einspeisung oben links: 4 Drähte + Kondensator',
      parts: [['1×', '1000 µF', 'wire']],
      svg:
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
              t(80, 76 + 65 * i, ['Sich. 3 A', '6 • 330 Ω', 'GND-Vert.'][i], 19),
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
      h: 285,
      ok: 'Pad-Namen am Streifen lesen, die Reihenfolge kann anders sein.',
      d: 'Die Drähte kommen aus dem Loch oben links im Gehäuse, zwischen linker Schiene und Kanal. Alle vier müssen durch das Ø6-Loch passen. Danach Test 6: Halo an, ersten Pixel in der Web-UI zuordnen.',
    },
  ],
  'Jede Ecke vor dem Einschalten auf Kurzschluss prüfen (+5 V gegen GND). Hinten oben links ist vorne oben rechts.',
)
page(
  'close',
  'Testen, dann Rückwand schließen',
  'SCHRITT 6–7 · PRÜFEN',
  [
    {
      l: 'Rückwand abstützen • Stufe für Stufe',
      svg:
        r(30, 203, 278, 28, ink) +
        r(41, 106, 257, 17, wood) +
        rep(2, (i) => r(43 + i * 229, 123, 24, 80, silver)) +
        r(111, 63, 78, 43, ink) +
        line('130 123V157H206V201', blue, 10) +
        t(173, 269, 'Kein Zug auf Kabeln') +
        ['24 V', 'Wandler ohne Last', 'Pi', 'Panel-Strom', 'Flachband', 'Halo (zu Hause)']
          .map((s, i) => tag(330, 18 + 44 * i, 300, `${i + 1}   ${s}`, i === 5 ? '#7d8b93' : green))
          .join(''),
      h: 288,
      ok: 'Zwischen zwei Stufen immer den Netzstecker ziehen.',
      d: 'Die Stopps stehen auch in „Draht für Draht“. Kabel innerhalb 5 cm fixieren, an jedem Draht ziehen, alle WAGO-Hebel zu. Das P1-Kabel am 3-A-Halter vorbei.',
    },
    {
      l: 'Röhrchen auf die Schrauben • absenken',
      parts: [
        ['16×', 'M3×30', 'screw'],
        ['16×', 'Scheibe 3,2×9', 'washer'],
        ['16×', 'Röhrchen', 'tube'],
      ],
      svg:
        r(24, 66, 265, 54, wood) +
        r(103, 46, 99, 20, silver, 3, ink) +
        r(122, 20, 61, 26, ink) +
        r(105, 120, 95, 111, ink) +
        r(137, 120, 31, 20, teal) +
        r(143, 43, 19, 205, silver, 1) +
        r(45, 268, 217, 27, ink) +
        r(130, 266, 45, 29, wood) +
        line('193 130H309', teal, 3) +
        t(320, 136, 'Röhrchen: enges Ende zum Holz', 18, ink, 'start') +
        t(320, 250, 'Spitze 1–2 mm aus dem Röhrchen', 18, ink, 'start') +
        t(52, 287, 'Panel', 15, white, 'start') +
        rep(
          4,
          (i) =>
            dot(560 + 60 * (i % 2), 30 + 50 * (i >> 1), 20, white, ink) +
            t(560 + 60 * (i % 2), 38 + 50 * (i >> 1), [1, 3, 4, 2][i], 20),
        ),
      h: 300,
      ok: 'Alle 16 erst locker, Fugen prüfen, dann über Kreuz fest. Gurt ab.',
      d: 'Acht Scheiben fallen durch die Ø12-Öffnungen der Halo-Teile. Auf eingeklemmte Kabel prüfen. Der Halo-Streifen kommt erst danach (Seite 12).',
    },
  ],
  '30 min Dauertest mit geschlossener Rückwand, vor dem Rahmen: dunkel, hell, alle Reihen, WLAN, Wärme. Stopp bei Wärme oder Bildfehlern.',
)
page(
  'clamp',
  'Rahmen festklemmen',
  'SCHRITT 9 · RAHMENKLEMMEN',
  [
    {
      l: '10 Stahllaschen bauen (Helfer)',
      parts: [
        ['10×', 'Lasche 10×7', 'tab'],
        ['Ø2,5', 'dann M3', 'drill'],
      ],
      svg:
        r(73, 57, 250, 175, silver, 2, ink) +
        line('73 57H323', red, 6) +
        t(198, 46, 'Innenende • 10 mm', 18, red) +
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
      h: 300,
      ok: 'Loch: 5 mm von der Seite (Mitte), 2,6 mm vom Innenende. Gewinde schneiden, entgraten.',
    },
    {
      l: 'Flach einschieben • absenken • Schraube nach außen',
      parts: [
        ['8×', 'M3×16', 'screw'],
        ['8×', 'Filz 1 mm', 'felt'],
        ['d+0,2', 'Plättchen', 'shim'],
      ],
      svg:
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
        ) + t(340, 278, 'Grün = Plättchen unter der Ferse • Öffnung zum Rahmen'),
      h: 298,
      ok: 'Zwei je Kante, mittig am Panel. Anziehen, bis der Filz leicht nachgibt.',
      d: 'Schwarzer Rahmen mit der Front nach unten, Diffusor matt nach unten, dann das Display. Überstand d an allen acht Stellen messen. Plättchenstapel = d + 0,2 mm (bei d = 1: 3 × 0,4). Lösen testen, bevor geklebt wird: lockern, Kopf anheben, nach innen schieben.',
    },
  ],
  'Verkantete Lasche nie erzwingen.',
)
page(
  'hang',
  'Aufhängen',
  'SCHRITT 10 · WAND',
  [
    {
      l: 'DC-Stecker rein • Kabel unten links raus',
      svg:
        r(31, 12, 280, 280, wood) +
        r(64, 90, 109, 56, ink) +
        r(140, 145, 20, 34, black) +
        line('150 178V212Q150 260 40 280', ink, 8) +
        t(40, 306, '↙', 26) +
        rep(
          2,
          (i) =>
            r(54 + 181 * i, 34, 55, 28, ink) +
            dot(81 + 181 * i, 50, 8, white) +
            dot(81 + 181 * i, 242, 14, ink),
        ) +
        tag(360, 60, 280, 'Rückansicht • oben ist oben', green) +
        tick(380, 160) +
        t(510, 166, 'Display stützen', 19) +
        tick(380, 230, false) +
        t(510, 236, 'am Kabel tragen', 19),
      h: 320,
      ok: 'Kabel weg von Schienen, Lüftung und Streifen.',
      d: 'Wanddübel und Tragkraft separat prüfen. Beide Schrauben sitzen wie am Testbrett.',
    },
    {
      l: '13–14 mm anheben • einführen • absenken',
      svg: rep(3, (i) =>
        g(
          22 + 220 * i,
          35,
          1,
          r(0, 0, 180, 167, ink) +
            r(73, 28, 34, 85, white, 17) +
            dot(90, 112, 37, white) +
            dot(i ? 90 : 28, i === 2 ? 50 : 112, 23, silver, green) +
            t(90, 209, ['↑ 13–14 mm', 'Ins runde Loch', '↓ absenken'][i], 19),
        ),
      ),
      h: 270,
      ok: 'Beide Köpfe sitzen in den schmalen Schlitzen, dann loslassen.',
      d: 'Abnehmen: Strom trennen, 13–14 mm anheben, nach vorn ziehen. Öffnen später: Streifen an den acht Zugangslöchern anheben, dann die 16 Rückwandschrauben lösen.',
    },
  ],
  'Erst loslassen, wenn beide Puffer und alle Klemmen sitzen.',
)

// ---- Interactive wire-by-wire mode (browser only) ----
const BOARD = { 1: [115, 155], 2: [115, 190], 3: [307, 328], 4: [115, 328], 5: [115, 120] }
const BTERM = { 'VIN+': [28.5, 10.3], 'VIN−': [28.5, 5], '5V': [-28, 10.3], GND: [-28, 5] }
const BLOC = { 'VIN+': [20, 21], 'VIN−': [20, 51], '5V': [339, 21], GND: [339, 51] }
const QUAD = { 1: [307, 116], 2: [115, 116], 3: [307, 308], 4: [115, 308] }
const W = Object.fromEntries(WAGOS.map((w) => [w.id, w]))
const WNAME = {
  v5: '5-V-Verteiler Pi + Halo',
  g5: 'GND-Verteiler Pi + Halo',
  hp: 'Haupt-Verteiler 24 V Plus',
  hm: 'Haupt-Verteiler 24 V Minus',
  pp: 'Panel-Verteiler 24 V Plus',
  pm: 'Panel-Verteiler 24 V Minus',
  jp: 'Buchsen-Klemme Plus',
  jm: 'Buchsen-Klemme Minus',
}
const ring = (x, y, rr = 16) =>
  `<circle class="hit" cx="${x}" cy="${y}" r="${rr}" fill="none" stroke="#ff2d55" stroke-width="5"/>`
const VB = (body) => `<svg viewBox="0 0 400 270" xmlns="http://www.w3.org/2000/svg">${body}</svg>`
const slotUse = {}
function end(kind, id, term) {
  if (kind === 'b') {
    const [cx, cy] = BOARD[id],
      [dx, dy] = BTERM[term],
      [lx, ly] = BLOC[term]
    return {
      x: cx + dx,
      y: cy + dy,
      n: `Wandler ${id} · Klemme ${term}`,
      svg: () =>
        VB(
          g(62, 62, 0.8, buck()) +
            t(200, 28, `Wandler ${id}`, 18) +
            t(200, 50, 'Bild: Bauteile oben, DC links. Auf dem Holz liegt DC rechts.', 12) +
            ['VIN+', 'VIN−', '5V', 'GND']
              .map((k) => {
                const right = k === '5V' || k === 'GND'
                return t(
                  right ? 358 : 56,
                  62 + BLOC[k][1] * 0.8 + 6,
                  k,
                  16,
                  k === term ? '#ff2d55' : ink,
                  right ? 'start' : 'end',
                )
              })
              .join('') +
            t(
              200,
              225,
              term.startsWith('VIN') ? 'Eingang = Seite mit der Hohlbuchse' : 'Ausgang = Seite mit USB',
              15,
              green,
            ) +
            ring(62 + lx * 0.8, 62 + ly * 0.8, 14),
        ),
    }
  }
  if (kind === 'w') {
    const w = W[id],
      [x, y] = wagoSlot(w, term - 1)
    return {
      x,
      y,
      n: `${WNAME[id]} · Hebel ${term}`,
      svg: () => {
        const wd = w.n * 62 + 20,
          x0 = 200 - wd / 2
        return VB(
          t(200, 30, WNAME[id] + ` (WAGO 221-41${w.n})`, 17) +
            r(x0, 60, wd, 150, '#dde4e3', 10, '#6a7d84') +
            r(x0, 60, wd, 18, w.c, 6) +
            rep(w.n, (k) => {
              const sx = x0 + 10 + k * 62,
                on = k === term - 1,
                used = (slotUse[id] || []).includes(k + 1)
              return (
                r(sx + 6, 90, 50, 84, on ? '#ff8935' : '#f5b483', 6, on ? '#ff2d55' : '#a74e12') +
                t(sx + 31, 145, k + 1, 26, white) +
                (used && !on ? line(`${sx + 31} 210V236`, '#9aa8ad', 6) : '') +
                (on ? line(`${sx + 31} 210V240`, '#ff2d55', 8) : '')
              )
            }) +
            t(200, 262, 'Hebel hoch · 11 mm abisoliert rein · Hebel zu · ziehen', 13),
        )
      },
    }
  }
  if (kind === 'f') {
    const big = id === '3'
    const [fx, fy] = big ? [273, 97] : [272, 369]
    const x = term === 'a' ? fx : fx + 55
    return {
      x,
      y: fy,
      n: `${big ? '3' : '7,5'}-A-Sicherungshalter · ${term === 'a' ? 'linkes' : 'rechtes'} Kabel`,
      svg: () =>
        VB(
          t(200, 30, `Sicherungshalter ${big ? '3 A' : '7,5 A'}`, 17) +
            line('30 140H370', ink, 10) +
            g(110, 95, 2, fuse(0, 0, big ? '3 A' : '7,5 A')) +
            ring(term === 'a' ? 60 : 340, 140, 22) +
            t(200, 230, 'Egal welche Seite – nur nicht beide an dieselbe Stelle', 14),
        ),
    }
  }
  if (kind === 's') {
    const cups = Object.fromEntries(
      ['+A', '+B', '−A', '−B'].map((k, i) => [
        k,
        [SOCKET[0] - 4 + 8 * (i % 2), SOCKET[1] - 4 + 8 * (i >> 1)],
      ]),
    )
    const loc = { '+A': [0, 0], '+B': [1, 0], '−A': [0, 1], '−B': [1, 1] }
    return {
      x: cups[id][0],
      y: cups[id][1],
      n: `DC-Buchse · ${id[0] === '+' ? 'Plus' : 'Minus'}-Kelch ${id[1]}`,
      svg: () =>
        VB(
          t(200, 26, 'Kycon-Buchse, Lötseite', 17) +
            dot(200, 140, 100, black) +
            Object.entries(loc)
              .map(([k, [i, j]]) => {
                const x = 150 + 100 * i,
                  y = 95 + 90 * j
                return (
                  dot(x, y, 26, k[0] === '+' ? red : ink, wood) +
                  t(x, y + 7, k, 18, white) +
                  (k === id ? ring(x, y, 34) : '')
                )
              })
              .join('') +
            t(200, 262, '+A/+B/−A/−B = deine Markierung nach dem Messen', 13),
        ),
    }
  }
  if (kind === 'h') {
    const L = {
      VIN: [26, 55],
      GND: [26, 23],
      'GND unten': [26, 119],
      IO14: [280, 65],
      P0: [64, 182],
      P1: [179, 182],
    }
    const [lx, ly] = L[id]
    return {
      x: 256 + lx * 0.24,
      y: 120 + ly * 0.24,
      n: `HAT (MPC1119) · ${id}`,
      svg: () =>
        VB(
          t(200, 22, 'MPC1119-HAT', 17) +
            g(20, 32, 1, hat()) +
            ring(20 + lx, 32 + ly, id.startsWith('P') ? 30 : 16),
        ),
    }
  }
  if (kind === 'm') {
    const L = { RXI: [12, 52], GND: [12, 76], 6: [12, 220], RAW: [152, 28] }
    const [lx, ly] = L[id]
    return {
      x: 238 + lx * 0.135,
      y: 127 + ly * 0.135,
      n: `Pro Micro · Pin ${id}`,
      svg: () =>
        VB(
          t(200, 22, 'Pro Micro (USB oben)', 17) +
            g(140, 36, 0.74, micro()) +
            ring(140 + lx * 0.74, 36 + ly * 0.74, 12),
        ),
    }
  }
  if (kind === 'p') {
    const [qx, qy] = QUAD[id]
    const L = { VCC: [186, 43, -3], GND: [186, 72, 3], IN: [64, 59, 50], OUT: [256, 59, -50] }
    const [lx, ly, dx] = L[term]
    return {
      x: qx + dx,
      y: qy - 55,
      n: `Panel P${id} · ${term === 'VCC' || term === 'GND' ? 'Strombuchse ' + term : 'Flachband ' + term}`,
      svg: () =>
        VB(
          t(200, 18, `Panel P${id} – Rückseite (unter dem Holz)`, 16) +
            g(72, 26, 0.76, panel()) +
            ring(72 + lx * 0.76, 26 + ly * 0.76, term.length > 3 ? 34 : 18),
        ),
    }
  }
  if (kind === 'c') {
    // Halo corner joints, wall side; map positions mirrored like the inner face (E1 = top right from the wall).
    const C = { 1: [30, 30], 2: [30, 394], 3: [392, 394] }
    const NAME = { 1: 'E1 oben rechts', 2: 'E2 unten rechts', 3: 'E3 unten links' }
    const k = ['+5V', 'DO', 'GND', '+5V ', 'DI', 'GND '].indexOf(term)
    return {
      x: C[id][0],
      y: C[id][1],
      n: `Halo-Ecke ${NAME[id]} (von der Wand) · ${k < 3 ? 'Ende Stück ' + id : 'Anfang Stück ' + (id + 1)} ${term.trim()}`,
      svg: () =>
        VB(
          t(200, 24, `Halo-Ecke ${NAME[id]}, von der Wand gesehen`, 15) +
            g(-220, 20, 0.75, cornerJoint) +
            ring(k < 3 ? 166 : 225 + 9 * (k - 3), k < 3 ? 70.6 + 9 * k : 136, 9),
        ),
    }
  }
  if (kind === 'l') {
    const L = { '+5V': [372, 33], DIN: [383, 33], GND: [394, 33] }
    const P = { '+5V': 0, DIN: 1, GND: 2 }
    return {
      x: L[id][0],
      y: L[id][1],
      n: `LED-Streifen Anfang · ${id}`,
      svg: () =>
        VB(
          t(200, 26, 'Anfang LED-Streifen (Ecke oben rechts auf der Innenseite)', 15) +
            r(40, 70, 320, 150, '#f4f4ef', 8, silver) +
            rep(
              3,
              (i) =>
                r(60, 90 + 42 * i, 60, 30, wood, 4) +
                t(140, 112 + 42 * i, ['+5V', 'DIN', 'GND'][i], 20, ink, 'start'),
            ) +
            r(240, 110, 70, 70, '#ffe9a0', 6, silver) +
            t(330, 152, '→', 28) +
            ring(90, 105 + 42 * P[id], 26) +
            t(200, 250, 'Namen auf dem Streifen lesen – Reihenfolge kann anders sein', 13),
        ),
    }
  }
}
const RED = '#d02a2a',
  BLK = '#20262e'
const S = (grp, c, mm, a, b, note = '') => ({ grp, c, mm, a, b, note })
const steps = [
  S(
    'Buchse',
    RED,
    '0,75 mm² rot',
    end('s', '+A'),
    end('w', 'jp', 1),
    'Vorher alle vier Kelche gemessen und markiert (Seite 06)? Schrumpfschlauch über den Kelch.',
  ),
  S('Buchse', RED, '0,75 mm² rot', end('s', '+B'), end('w', 'jp', 2)),
  S('Buchse', BLK, '0,75 mm² schwarz', end('s', '−A'), end('w', 'jm', 1)),
  S('Buchse', BLK, '0,75 mm² schwarz', end('s', '−B'), end('w', 'jm', 2)),
  S(
    'Buchse',
    RED,
    '1,5 mm² rot',
    end('w', 'jp', 3),
    end('f', '7', 'b'),
    'Diese Strecke gegen Scheuern schützen.',
  ),
  S('Buchse', BLK, '1,5 mm² schwarz', end('w', 'jm', 3), end('w', 'hm', 1)),
  S('24 V verteilen', RED, '1,5 mm² rot', end('f', '7', 'a'), end('w', 'hp', 1)),
  S('24 V verteilen', RED, '1,5 mm² rot · Brücke', end('w', 'hp', 2), end('w', 'pp', 1)),
  S('24 V verteilen', BLK, '1,5 mm² schwarz · Brücke', end('w', 'hm', 2), end('w', 'pm', 1)),
  S('24 V verteilen', RED, '0,75 mm² rot', end('w', 'hp', 3), end('b', 5, 'VIN+')),
  S('24 V verteilen', BLK, '0,75 mm² schwarz', end('w', 'hm', 3), end('b', 5, 'VIN−')),
  ...[1, 2, 3, 4].flatMap((n) => [
    S('Wandler 1–4', RED, '0,75 mm² rot', end('w', 'pp', n + 1), end('b', n, 'VIN+')),
    S('Wandler 1–4', BLK, '0,75 mm² schwarz', end('w', 'pm', n + 1), end('b', n, 'VIN−')),
  ]),
  S(
    'Pi',
    '#c76a00',
    '1,5 mm² rot',
    end('b', 5, '5V'),
    end('w', 'v5', 1),
    'STOPP – vorher Test 1 + 2: 24 V an beiden Verteilern (Polung!), dann jeder Wandler einzeln ohne Last 5,0–5,35 V. Danach Netzstecker raus.',
  ),
  S('Pi', BLK, '1,5 mm² schwarz', end('b', 5, 'GND'), end('w', 'g5', 1)),
  S('Pi', '#c76a00', '1,5 mm² rot', end('w', 'v5', 2), end('h', 'VIN')),
  S('Pi', BLK, '1,5 mm² schwarz', end('w', 'g5', 2), end('h', 'GND')),
  ...[1, 2, 3, 4].flatMap((n) => [
    S(
      'Panel-Strom',
      RED,
      '1,5 mm² · rotes Panelkabel',
      end('b', n, '5V'),
      end('p', n, 'VCC'),
      n === 1
        ? 'STOPP – vorher Test 3: Pi startet, am HAT mindestens 4,9 V. Netzstecker raus. Panelkabel: rot = VCC, schwarz = GND, Stecker jetzt ins Panel.'
        : '',
    ),
    S('Panel-Strom', BLK, '1,5 mm² · schwarzes Panelkabel', end('b', n, 'GND'), end('p', n, 'GND')),
  ]),
  S(
    'Flachband',
    '#105899',
    '30-cm-Flachband',
    end('h', 'P0'),
    end('p', 1, 'IN'),
    'STOPP – vorher Test 4: alle vier Panels haben Strom, jede Spannung 4,9–5,35 V. Netzstecker raus. Rote Ader = Pin 1.',
  ),
  S('Flachband', '#105899', 'kurzes Flachband', end('p', 1, 'OUT'), end('p', 2, 'IN')),
  S('Flachband', '#7046bc', '30-cm-Flachband', end('h', 'P1'), end('p', 3, 'IN')),
  S('Flachband', '#7046bc', 'kurzes Flachband', end('p', 3, 'OUT'), end('p', 4, 'IN')),
  S(
    'Halo-Kabel',
    '#c76a00',
    '0,75 mm² rot',
    end('w', 'v5', 3),
    end('f', '3', 'a'),
    'STOPP – vorher Test 5: dunkle Szene, dann hell, alle Reihen richtig. Netzstecker raus.',
  ),
  S(
    'Halo-Kabel',
    '#c76a00',
    '0,75 mm² rot',
    end('f', '3', 'b'),
    end('l', '+5V'),
    'Durchs Loch oben links im Gehäuse zur Ecke. Ende isoliert lassen: gelötet wird zu Hause (Seite 12).',
  ),
  S('Halo-Kabel', BLK, '0,75 mm² schwarz', end('w', 'g5', 3), end('l', 'GND'), 'Ende isoliert lassen.'),
  S(
    'Signale',
    '#7046bc',
    '0,25 mm² · mit 730 Ω dazwischen',
    end('h', 'IO14'),
    end('m', 'RXI'),
    'Erst Durchgang IO14 → Pi-Pin 8 prüfen (manche Platinen sind falsch beschriftet).',
  ),
  S('Signale', BLK, '0,25 mm² schwarz', end('h', 'GND unten'), end('m', 'GND')),
  S(
    'Signale',
    '#008d76',
    '0,25 mm² · mit 330 Ω dazwischen',
    end('m', '6'),
    end('l', 'DIN'),
    'Ende isoliert lassen.',
  ),
  S(
    'Signale',
    '#c76a00',
    '0,25 mm² rot',
    end('m', 'RAW'),
    end('l', '+5V'),
    'An denselben +5-V-Punkt wie die Zuleitung. Vor dem Flashen per USB abziehen. Ende isoliert lassen.',
  ),
  ...[1, 2, 3].flatMap((k) => [
    S(
      'Zu Hause: Halo-Ecken',
      '#c76a00',
      '0,25 mm² · 6 cm',
      end('c', k, '+5V'),
      end('c', k, '+5V '),
      k === 1
        ? 'Zu Hause mit Lötkolben: erst alle vier Stücke in die Kanäle schieben (Seite 12), dann jede Ecke 3 kurze Drähte.'
        : '',
    ),
    S('Zu Hause: Halo-Ecken', '#008d76', '0,25 mm² · 6 cm', end('c', k, 'DO'), end('c', k, 'DI')),
    S(
      'Zu Hause: Halo-Ecken',
      BLK,
      '0,25 mm² · 6 cm',
      end('c', k, 'GND'),
      end('c', k, 'GND '),
      k === 3
        ? 'Danach: Feed-Drähte und Kondensator oben links anlöten, jede Ecke auf Kurzschluss prüfen, Test 6: Halo.'
        : '',
    ),
  ]),
]
const wireData = steps.map((s, i) => {
  // Mark which WAGO levers are taken so far, so close-ups show earlier wires.
  for (const e of [s.a, s.b]) {
    const m = e.n.match(/^(.*) · Hebel (\d)$/)
    if (m) {
      const id = Object.keys(WNAME).find((k) => WNAME[k] === m[1])
      slotUse[id] = [...(slotUse[id] || []), +m[2]]
    }
  }
  return { grp: s.grp, c: s.c, mm: s.mm, a: s.a.n, b: s.b.n, note: s.note, ca: s.a.svg(), cb: s.b.svg(), i }
})
const route = (a, b) => `M${a.x} ${a.y}L${b.x} ${a.y}L${b.x} ${b.y}`
const wireMap =
  `<svg id="wmap" viewBox="10 8 405 405" xmlns="http://www.w3.org/2000/svg">` +
  layout(false) +
  rep(4, (i) => {
    const [qx, qy] = QUAD[i + 1]
    return (
      `<circle cx="${qx}" cy="${qy - 55}" r="9" fill="none" stroke="${ink}" stroke-dasharray="3 3"/>` +
      t(qx, qy - 68, 'P' + (i + 1) + '-Stecker', 9)
    )
  }) +
  steps
    .map(
      (s, i) =>
        `<path class="wire" data-i="${i}" d="${route(s.a, s.b)}" stroke="${s.c}" stroke-width="2.5" fill="none" stroke-linejoin="round"/>`,
    )
    .join('') +
  `<circle id="ea" r="7"/><circle id="eb" r="7"/></svg>`
export const wires = `<article id="wires" class="live"><div class="folio">MATRIX 128　 /　 V0.8　 ·　 INTERAKTIV<b>⚡</b></div><h2>Draht für Draht</h2>
<p class="lead">Ein Draht pro Schritt. Blauer Kreis = hier anfangen (VON), roter Kreis = hier enden (NACH). Alles stromlos verdrahten.</p>
<div class="wgrid"><div class="wmapbox"><div class="zbar"><button id="zin" aria-label="Hineinzoomen">+</button><button id="zout" aria-label="Herauszoomen">−</button><button id="zwire">Draht zeigen</button><button id="zall">Ganzes Brett</button></div><div class="zwrap">${wireMap}</div><small>Innenseite des Sperrholzes, OBEN ist oben. Kabelwege sind nur grob – Panel-Stecker liegen unter dem Holz.</small></div>
<div class="wcard"><div class="wtop"><b id="wnum"></b><span id="wgrp"></span></div><progress id="wprog"></progress>
<div class="row wbtn"><button id="wprev">← Zurück</button><button id="wnext">✓ Fertig, weiter</button></div>
<div class="wchip"><i id="wcol"></i><span id="wmm"></span></div>
<div class="wend von"><b>VON</b><span id="wa"></span><div id="wca"></div></div>
<div class="wend nach"><b>NACH</b><span id="wb"></span><div id="wcb"></div></div>
<p id="wnote" class="check"></p>
<details><summary>Alle Drähte</summary><ol id="wlist"></ol></details></div></div>
<script>(()=>{const D=${JSON.stringify(wireData)};let i=0,done=[];try{done=JSON.parse(localStorage.getItem('wires-done')||'[]');i=Math.min(+localStorage.getItem('wires-at')||0,D.length-1)}catch(e){}
const $=s=>document.querySelector(s),paths=[...document.querySelectorAll('#wmap .wire')];
const save=()=>{try{localStorage.setItem('wires-done',JSON.stringify(done));localStorage.setItem('wires-at',i)}catch(e){}};
$('#wlist').innerHTML=D.map((d,k)=>'<li data-k="'+k+'"><i style="background:'+d.c+'"></i>'+d.a.replace(/ · .*/,'')+' → '+d.b.replace(/ · .*/,'')+'</li>').join('');
function show(){const d=D[i];$('#wnum').textContent='Draht '+(i+1)+' / '+D.length;$('#wgrp').textContent=d.grp;$('#wprog').max=D.length;$('#wprog').value=done.length;
$('#wcol').style.background=d.c;$('#wmm').textContent=d.mm;$('#wa').textContent=d.a;$('#wb').textContent=d.b;$('#wca').innerHTML=d.ca;$('#wcb').innerHTML=d.cb;
$('#wnote').textContent=d.note;$('#wnote').hidden=!d.note;$('#wprev').disabled=!i;$('#wnext').textContent=i===D.length-1?'✓ Fertig':'✓ Fertig, weiter';
paths.forEach((p,k)=>{p.classList.toggle('now',k===i);p.classList.toggle('done',done.includes(k)&&k!==i)});
const p=paths[i],L=p.getTotalLength(),A=p.getPointAtLength(0),B=p.getPointAtLength(L);for(const[e,q]of[['#ea',A],['#eb',B]]){$(e).setAttribute('cx',q.x);$(e).setAttribute('cy',q.y)}
p.parentNode.insertBefore(p,$('#ea'));if(Z.follow)Z.fit(p);
document.querySelectorAll('#wlist li').forEach((li,k)=>{li.className=(k===i?'now ':'')+(done.includes(k)?'done':'')});save()}
$('#wnext').onclick=()=>{if(!done.includes(i))done.push(i);if(i<D.length-1)i++;show()};$('#wprev').onclick=()=>{if(i)i--;show()};
$('#wlist').onclick=e=>{const li=e.target.closest('li');if(li){i=+li.dataset.k;show();$('#wires').scrollIntoView()}};
const svg=$('#wmap'),FULL=[10,8,405,405];let v=FULL.slice(),moved=false;
const Z={follow:false,set(n){const w=Math.min(FULL[2],Math.max(40,n[2]));const x=Math.min(FULL[0]+FULL[2]-w,Math.max(FULL[0],n[0]+(n[2]-w)/2)),y=Math.min(FULL[1]+FULL[3]-w,Math.max(FULL[1],n[1]+(n[2]-w)/2));v=[x,y,w,w];svg.setAttribute('viewBox',v.join(' '));this.follow=w<FULL[2]-1;svg.classList.toggle('zoomed',this.follow)},
at(f,cx,cy){const w=v[2]*f;this.set([cx-(cx-v[0])*f-(v[2]*f-w)/2,cy-(cy-v[1])*f-(v[2]*f-w)/2,w])},
fit(p){const b=p.getBBox(),w=Math.max(70,b.width+50,b.height+50);this.set([b.x+b.width/2-w/2,b.y+b.height/2-w/2,w])}};
const pt=e=>{const r=svg.getBoundingClientRect();return[v[0]+(e.clientX-r.left)/r.width*v[2],v[1]+(e.clientY-r.top)/r.height*v[3]]};
svg.addEventListener('wheel',e=>{e.preventDefault();const[x,y]=pt(e);Z.at(e.deltaY>0?1.2:1/1.2,x,y)},{passive:false});
const ptrs=new Map();let last=null,pinch=0;
svg.addEventListener('pointerdown',e=>{svg.setPointerCapture(e.pointerId);ptrs.set(e.pointerId,e);moved=false;last=[e.clientX,e.clientY];pinch=0});
svg.addEventListener('pointermove',e=>{if(!ptrs.has(e.pointerId))return;ptrs.set(e.pointerId,e);const r=svg.getBoundingClientRect();
if(ptrs.size===2){const[a,b]=[...ptrs.values()],d=Math.hypot(a.clientX-b.clientX,a.clientY-b.clientY);if(pinch){const m=pt({clientX:(a.clientX+b.clientX)/2,clientY:(a.clientY+b.clientY)/2});Z.at(pinch/d,m[0],m[1])}pinch=d;moved=true;return}
const dx=e.clientX-last[0],dy=e.clientY-last[1];if(Math.abs(dx)+Math.abs(dy)>3||moved){moved=true;Z.set([v[0]-dx/r.width*v[2],v[1]-dy/r.height*v[3],v[2]]);last=[e.clientX,e.clientY]}});
const up=e=>{ptrs.delete(e.pointerId);pinch=0;if(ptrs.size===1){const q=[...ptrs.values()][0];last=[q.clientX,q.clientY]}};svg.addEventListener('pointerup',up);svg.addEventListener('pointercancel',up);
svg.addEventListener('click',e=>{if(moved){e.stopPropagation();e.preventDefault()}},true);
svg.addEventListener('dblclick',e=>{const[x,y]=pt(e);Z.at(0.5,x,y)});
$('#zin').onclick=()=>Z.at(1/1.5,v[0]+v[2]/2,v[1]+v[3]/2);$('#zout').onclick=()=>Z.at(1.5,v[0]+v[2]/2,v[1]+v[3]/2);
$('#zall').onclick=()=>Z.set(FULL);$('#zwire').onclick=()=>Z.fit(paths[i]);
paths.forEach((p,k)=>p.addEventListener('click',()=>{i=k;show()}));show()})()</script></article>`

const job = (cls, who, when, items) =>
  `<div class="job ${cls}"><div class="who">${who}</div><div class="when">${when}</div><ol>${items.map((x) => `<li>${x}</li>`).join('')}</ol></div>`
const plan = `<article id="plan-who"><div class="folio">MATRIX 128　 /　 V0.8　 ·　 ARBEITSTEILUNG<b>00</b></div><h2>Wer macht was?</h2>
<p class="lead">In dieser Reihenfolge, ① bis ⑤. Bohren und Schließen zu zweit, Verdrahten allein, den Halo zu Hause löten.</p>
<div class="pdfs" id="pdfs"><b>Holzarbeiten als PDF:</b><a href="https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-bohrschablone-A3.pdf">Bohrschablonen A3 (1:1, 2 Blätter)</a><a href="https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-anleitung-A4.pdf">Bohrtabelle + Holz-Anleitung A4</a><a href="https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-workshop-A4.pdf">Ganzes Heft A4 (Bilder + Holz)</a></div><div class="jobs">${job(
  'home',
  '① 🏠 Zu Hause, vorher',
  'allein, mit Lötkolben',
  [
    'Papierstreifen an die Wandschrauben drücken (S. 01)',
    'A3-Schablonen drucken, beide 100-mm-Balken messen',
    'Jeden Wandler einzeln an 24 V: 5,0–5,35 V notieren',
    'Buchse: Kelche messen, markieren, 0,75-mm²-Adern anlöten (S. 06)',
    'Widerstände 730 Ω / 330 Ω in die Signaldrähte löten',
    'Pro Micro flashen, ganzen LED-Streifen am Tisch testen – noch nicht schneiden',
    'Alles nach S. 01 einpacken, Litze auf der Rolle',
  ],
)}${job('help', '② 👥 Werkstatt, zu zweit', 'Holz', [
  'Panels aufs Tuch, umgurten, Schablone prüfen (S. 02)',
  'Schablone aufs Holz, Elektronik trocken auflegen, Halterlöcher markieren',
  'Ohne Panels bohren: Ø2 vor, 90 Löcher, Fenster sägen, entgraten',
])}${job('solo', '③ 🔧 Werkstatt, allein', 'Helfer baut parallel 10 Laschen + Testbrett (S. 14)', [
  'Außenteile anschrauben, Schienen ausrichten (S. 04)',
  'Wandler, Halter, WAGOs mit Schaumband + Bindern (S. 03)',
  '„Draht für Draht“ mit den Test-Stopps 1–5',
])}${job('help', '④ 👥 Werkstatt, zu zweit', 'Schließen', [
  'Rückwand absenken, 16 Schrauben über Kreuz (S. 13)',
  '30 min Dauertest bei geschlossener Rückwand',
  'Rahmen: d messen, Plättchen kleben, 8 Klemmen (S. 14)',
  'Probehängen am Testbrett',
])}${job('after', '⑤ 🏠 Zu Hause danach', 'Lötkolben + Schraubendreher', [
  'Falls Halo-Teile fehlten: 16 Panelschrauben raus, Halo-Teile mit 16 × M3×12 von innen, wieder zu',
  'Streifen schneiden, einschieben, Ecken und Einspeisung löten (S. 12)',
  'Test 6: Halo',
  'An die Wand hängen (S. 15)',
])}</div><div class="check">Nichts mitnehmen, was gebohrt werden muss: alle Löcher, Laschen und das Fenster entstehen in der Werkstatt.</div></article>`

export const plates = pages.join('')
export { plan }
