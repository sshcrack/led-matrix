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
          // Angled sockets (V2): they open sideways over the board edge.
          r(0, 196, 105, 48, black, 3, silver) +
          rep(8, (j) => r(8 + 12 * j, 184, 4, 12, wood)) +
          r(40, 238, 25, 6, silver) +
          t(52, 226, 'P' + i, 16, white),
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
// WAGO positions on the inside face (layout coordinates = 211 - x, 212 - y of v08.py); n = levers.
const WAGOS = [
  { id: 'v5', x: 189, y: 112, n: 3, c: gold, label: '5 V' },
  { id: 'g5', x: 189, y: 157, n: 3, c: ink, label: 'GND' },
  { id: 'hp', x: 150, y: 297, n: 3, c: red, label: '24V+' },
  { id: 'hm', x: 107, y: 297, n: 3, c: ink, label: '24V−' },
  { id: 'pp', x: 150, y: 366, n: 5, c: red, label: '24V+' },
  { id: 'pm', x: 104, y: 366, n: 5, c: ink, label: '24V−' },
  { id: 'jp', x: 276, y: 236, n: 3, c: red, label: '+', below: true },
  { id: 'jm', x: 236, y: 236, n: 3, c: ink, label: '−', below: true },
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
// DC socket: in the pod's bottom wall at v08 x = -62; its wires come through the window.
const SOCKET = [273, 201]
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
// HAT and Pro Micro in the window: v08.HAT_BOARD and PRO_MICRO_RECT, [x, y, scale]. The Pro
// Micro is turned, its USB points down.
const HAT = [260.5, 125.5, 0.244]
const MICRO = [256.5, 192, 0.107]
function layout(legend = true) {
  const X = (x) => 211 - x,
    Y = (y) => 212 - y
  return (
    r(19.5, 20.5, 383, 383, wood, 3, '#c7a46d') +
    t(211, 15, '↑ OBEN', 16) +
    r(236.5, 122.5, 135.5, 76.5, white) +
    g(HAT[0], HAT[1], HAT[2], hat()) +
    g(MICRO[0], MICRO[1], MICRO[2], `<g transform="rotate(180)">${micro()}</g>`) +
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
const resistor = (x, y, n, c) =>
  g(x, y, 1, line('-48 0H48', c, 5) + r(-37, -12, 74, 24, wood, 9, ink) + t(0, 6, n, 16))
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
      P0: [64, 220],
      P1: [179, 220],
    }
    const [lx, ly] = L[id]
    return {
      x: HAT[0] + lx * HAT[2],
      y: HAT[1] + ly * HAT[2],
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
      x: MICRO[0] - lx * MICRO[2],
      y: MICRO[1] - ly * MICRO[2],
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
// A test stop between wires: no wire, a picture and what to measure.
const T = (title, note, svg) => ({ test: true, grp: 'STOPP · TEST', title, note, svg: VB(svg) })
const meter = (x, y, val, k = 1) =>
  g(
    x,
    y,
    k,
    r(0, 0, 110, 150, '#f4c430', 14, ink) +
      r(12, 12, 86, 44, '#cfe3c8', 6, ink) +
      t(55, 44, val, 24) +
      dot(55, 100, 22, '#333', silver) +
      dot(28, 136, 5, red) +
      dot(82, 136, 5, ink),
  )
const plugIn = (x, y) =>
  r(x, y, 34, 22, ink, 4) +
  line(`${x + 8} ${y}v-10M${x + 26} ${y}v-10`, silver, 4) +
  line(`${x + 17} ${y + 22}v20`, ink, 5)
const miniWago = (x, y, c, n, label) =>
  r(x, y, n * 14 + 8, 30, '#dde4e3', 3, '#6a7d84') +
  r(x, y, n * 14 + 8, 7, c, 2) +
  rep(n, (k) => r(x + 6 + 14 * k, y + 11, 9, 15, '#ff8935', 1.5)) +
  t(x + (n * 14 + 8) / 2, y + 50, label, 13)
const probes = (a, b, m) =>
  line(`${a[0]} ${a[1]}C${a[0]} ${a[1] + 60} ${m[0] + 28} ${m[1] + 190} ${m[0] + 28} ${m[1] + 136}`, red, 3) +
  line(`${b[0]} ${b[1]}C${b[0]} ${b[1] + 80} ${m[0] + 82} ${m[1] + 200} ${m[0] + 82} ${m[1] + 136}`, ink, 3)
const stopBar = (s) => r(0, 0, 400, 30, '#e89522', 0) + t(200, 21, s, 15, white)
const steps = [
  S(
    'Buchse',
    RED,
    '0,75 mm² rot (zu Hause angelötet)',
    end('s', '+A'),
    end('w', 'jp', 1),
    'Die vier Buchsen-Adern sind schon angelötet (Kapitel A). Durchs Fenster zur Innenseite führen.',
  ),
  S('Buchse', RED, '0,75 mm² rot (zu Hause angelötet)', end('s', '+B'), end('w', 'jp', 2)),
  S('Buchse', BLK, '0,75 mm² schwarz (zu Hause angelötet)', end('s', '−A'), end('w', 'jm', 1)),
  S('Buchse', BLK, '0,75 mm² schwarz (zu Hause angelötet)', end('s', '−B'), end('w', 'jm', 2)),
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
  T(
    'Test 1 · 24 V an den Verteilern',
    'Netzstecker rein. An beiden Plus/Minus-Paaren messen: 23,5–24,5 V, kein Minus-Zeichen. Netzstecker raus.',
    stopBar('STOPP · TEST 1') +
      miniWago(20, 60, red, 3, 'Haupt +') +
      miniWago(90, 60, ink, 3, 'Haupt −') +
      miniWago(20, 140, red, 5, 'Panel +') +
      miniWago(110, 140, ink, 5, 'Panel −') +
      probes([40, 90], [110, 90], [250, 60]) +
      meter(250, 60, '24,0') +
      plugIn(190, 230),
  ),
  T(
    'Test 2 · jeder Wandler 5 V',
    'Netzstecker rein. An jedem Wandler 1–5 die Klemmen 5V und GND messen: 5,0–5,35 V. Sonst den Wandler nicht anschließen. Netzstecker raus.',
    stopBar('STOPP · TEST 2') +
      g(14, 70, 0.55, buck()) +
      t(105, 60, 'Wandler 1–5, je einzeln', 13) +
      probes([200, 82], [200, 96], [260, 60]) +
      meter(260, 60, '5,20') +
      t(110, 250, '5,0 – 5,35 V = gut', 18, green),
  ),
  S('Pi', '#c76a00', '1,5 mm² rot', end('b', 5, '5V'), end('w', 'v5', 1)),
  S('Pi', BLK, '1,5 mm² schwarz', end('b', 5, 'GND'), end('w', 'g5', 1)),
  S('Pi', '#c76a00', '1,5 mm² rot', end('w', 'v5', 2), end('h', 'VIN')),
  S('Pi', BLK, '1,5 mm² schwarz', end('w', 'g5', 2), end('h', 'GND')),
  T(
    'Test 3 · Pi startet',
    'Netzstecker rein. Die Pi-LED blinkt. Am HAT zwischen VIN und GND: mindestens 4,9 V. Netzstecker raus.',
    stopBar('STOPP · TEST 3') +
      g(14, 54, 0.6, hat()) +
      dot(40, 210, 9, '#31d06e', ink) +
      t(58, 216, 'LED blinkt', 13, ink, 'start') +
      probes([30, 70], [30, 85], [262, 60]) +
      meter(262, 60, '≥ 4,9'),
  ),
  ...[1, 2, 3, 4].flatMap((n) => [
    S(
      'Panel-Strom',
      RED,
      '1,5 mm² · rotes Panelkabel',
      end('b', n, '5V'),
      end('p', n, 'VCC'),
      n === 1 ? 'Jetzt die vier Stromkabel in die Panels stecken. Rot = VCC, schwarz = GND.' : '',
    ),
    S('Panel-Strom', BLK, '1,5 mm² · schwarzes Panelkabel', end('b', n, 'GND'), end('p', n, 'GND')),
  ]),
  T(
    'Test 4 · Panels haben Strom',
    'Netzstecker rein. An jedem Wandler 1–4 zwischen 5V und GND: 4,9–5,35 V. Die Panels bleiben dunkel, das ist richtig. Netzstecker raus.',
    stopBar('STOPP · TEST 4') +
      rep(
        4,
        (i) =>
          r(20 + 62 * (i % 2), 50 + 62 * (i >> 1), 58, 58, '#292931', 4) +
          t(49 + 62 * (i % 2), 85 + 62 * (i >> 1), 'P' + (i + 1), 14, white),
      ) +
      t(80, 200, 'je Wandler 1–4', 13) +
      probes([150, 70], [150, 90], [262, 60]) +
      meter(262, 60, '5,10'),
  ),
  S(
    'Flachband',
    '#105899',
    '30-cm-Flachband',
    end('h', 'P0'),
    end('p', 1, 'IN'),
    'Nur stromlos stecken. Rote Ader = Pin 1, die Nase sitzt in der Lücke.',
  ),
  S('Flachband', '#105899', 'kurzes Flachband', end('p', 1, 'OUT'), end('p', 2, 'IN')),
  S('Flachband', '#7046bc', '30-cm-Flachband', end('h', 'P1'), end('p', 3, 'IN')),
  S('Flachband', '#7046bc', 'kurzes Flachband', end('p', 3, 'OUT'), end('p', 4, 'IN')),
  T(
    'Test 5 · Bild',
    'Netzstecker rein. In der Web-UI erst eine dunkle, dann eine helle Szene. Alle vier Panels, alle Reihen richtig. Netzstecker raus.',
    stopBar('STOPP · TEST 5') +
      rep(4, (i) =>
        g(
          20 + 66 * (i % 2),
          50 + 66 * (i >> 1),
          1,
          r(0, 0, 62, 62, '#292931', 4) +
            rep(6, (k) =>
              r(
                5,
                5 + 9 * k,
                52,
                5,
                ['#ff6b6b', '#ffd166', '#06d6a0', '#118ab2', '#9b5de5', '#f15bb5'][k],
                1,
              ),
            ),
        ),
      ) +
      t(86, 210, 'keine Lücken, keine Streifen', 13) +
      tick(300, 130, true, 2),
  ),
  S('Halo-Kabel', '#c76a00', '0,75 mm² rot', end('w', 'v5', 3), end('f', '3', 'a')),
  S(
    'Halo-Kabel',
    '#c76a00',
    '0,75 mm² rot',
    end('f', '3', 'b'),
    end('l', '+5V'),
    'Durchs Loch oben links im Gehäuse nach außen. 20 cm Reserve, Ende isolieren: gelötet wird zu Hause.',
  ),
  S('Halo-Kabel', BLK, '0,75 mm² schwarz', end('w', 'g5', 3), end('l', 'GND'), 'Ende isolieren.'),
  S(
    'Signale',
    '#7046bc',
    '0,25 mm² · der Draht mit 730 Ω',
    end('h', 'IO14'),
    end('m', 'RXI'),
    'Erst stromlos Durchgang IO14 → Pi-Pin 8 prüfen (manche Platinen sind falsch beschriftet).',
  ),
  S('Signale', BLK, '0,25 mm² schwarz', end('h', 'GND unten'), end('m', 'GND')),
  S(
    'Signale',
    '#008d76',
    '0,25 mm² · der Draht mit 330 Ω',
    end('m', '6'),
    end('l', 'DIN'),
    'Ende isolieren, es kommt mit den Halo-Drähten nach außen.',
  ),
  S(
    'Signale',
    '#c76a00',
    '0,25 mm² rot',
    end('m', 'RAW'),
    end('l', '+5V'),
    'Kommt zu Hause an denselben +5-V-Punkt wie das Halo-Kabel. Ende isolieren.',
  ),
  T(
    'Fertig verkabelt',
    'Kabel alle 5 cm mit Bindern fixieren. An jedem Draht ziehen, jeden WAGO-Hebel prüfen. Weiter mit Kapitel D.',
    r(0, 0, 400, 30, green, 0) + t(200, 21, 'FERTIG', 15, white) + tick(200, 140, true, 3),
  ),
]
let wireNo = 0
const wireData = steps.map((s, i) => {
  if (s.test) return { test: 1, grp: s.grp, label: s.title, note: s.note, svg: s.svg, i }
  // Mark which WAGO levers are taken so far, so close-ups show earlier wires.
  for (const e of [s.a, s.b]) {
    const m = e.n.match(/^(.*) · Hebel (\d)$/)
    if (m) {
      const id = Object.keys(WNAME).find((k) => WNAME[k] === m[1])
      slotUse[id] = [...(slotUse[id] || []), +m[2]]
    }
  }
  wireNo++
  return {
    grp: s.grp,
    c: s.c,
    mm: s.mm,
    a: s.a.n,
    b: s.b.n,
    note: s.note,
    ca: s.a.svg(),
    cb: s.b.svg(),
    i,
    k: wireNo,
  }
})
wireData.forEach((d) => {
  if (!d.test) d.label = 'Draht ' + d.k + ' / ' + wireNo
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
    .map((s, i) =>
      s.test
        ? ''
        : `<path class="wire" data-i="${i}" d="${route(s.a, s.b)}" stroke="${s.c}" stroke-width="2.5" fill="none" stroke-linejoin="round"/>`,
    )
    .join('') +
  `<circle id="ea" r="7"/><circle id="eb" r="7"/></svg>`
export const wireCount = wireNo
export const wires = `<div id="wires" class="live">
<p class="lead">Ein Draht pro Schritt: <b class="cv">VON</b> blauer Kreis, <b class="cn">NACH</b> roter Kreis. Immer stromlos verdrahten. Bei <b>STOPP</b> messen, bevor es weitergeht.</p>
<div class="wgrid"><div class="wmapbox"><div class="zbar"><button id="zin" aria-label="Hineinzoomen">+</button><button id="zout" aria-label="Herauszoomen">−</button><button id="zwire">Draht zeigen</button><button id="zall">Ganzes Brett</button></div><div class="zwrap">${wireMap}</div><small>Innenseite, OBEN ist oben. Kabelwege nur grob.</small></div>
<div class="wcard"><div class="wtop"><b id="wnum"></b><span id="wgrp"></span></div><progress id="wprog"></progress>
<div class="row wbtn"><button id="wprev">← Zurück</button><button id="wnext">✓ Fertig, weiter</button></div>
<div id="wwire"><div class="wchip"><i id="wcol"></i><span id="wmm"></span></div>
<div class="wend von"><b>VON</b><span id="wa"></span><div id="wca"></div></div>
<div class="wend nach"><b>NACH</b><span id="wb"></span><div id="wcb"></div></div></div>
<div id="wtest" class="wtest"><div id="wtsvg"></div></div>
<p id="wnote" class="check"></p>
<details class="wall"><summary>Alle Drähte und Tests</summary><ol id="wlist"></ol></details></div></div>
<script>(()=>{const D=${JSON.stringify(wireData)};let i=0,done=[];try{done=JSON.parse(localStorage.getItem('wires2-done')||'[]');i=Math.min(+localStorage.getItem('wires2-at')||0,D.length-1)}catch(e){}
const $=s=>document.querySelector(s),P={};document.querySelectorAll('#wmap .wire').forEach(p=>P[p.dataset.i]=p);const paths=Object.values(P);
const save=()=>{try{localStorage.setItem('wires2-done',JSON.stringify(done));localStorage.setItem('wires2-at',i)}catch(e){}};
$('#wlist').innerHTML=D.map((d,k)=>'<li data-k="'+k+'"'+(d.test?' class="t"':'')+'>'+(d.test?'<b>'+d.label+'</b>':'<i style="background:'+d.c+'"></i>'+d.a.replace(/ · .*/,'')+' → '+d.b.replace(/ · .*/,''))+'</li>').join('');
function show(){const d=D[i],p=P[i];$('#wnum').textContent=d.label;$('#wgrp').textContent=d.grp;$('#wprog').max=D.length;$('#wprog').value=done.length;
$('#wwire').hidden=!!d.test;$('#wtest').hidden=!d.test;$('.wcard').classList.toggle('stop',!!d.test);
if(d.test){$('#wtsvg').innerHTML=d.svg}else{$('#wcol').style.background=d.c;$('#wmm').textContent=d.mm;$('#wa').textContent=d.a;$('#wb').textContent=d.b;$('#wca').innerHTML=d.ca;$('#wcb').innerHTML=d.cb}
$('#wnote').textContent=d.note;$('#wnote').hidden=!d.note;$('#wprev').disabled=!i;$('#wnext').textContent=i===D.length-1?'✓ Fertig':d.test?'✓ Gemessen, passt':'✓ Fertig, weiter';
paths.forEach(q=>{const k=+q.dataset.i;q.classList.toggle('now',k===i);q.classList.toggle('done',done.includes(k)&&k!==i)});
for(const e of['#ea','#eb'])$(e).style.display=p?'':'none';
if(p){const L=p.getTotalLength(),A=p.getPointAtLength(0),B=p.getPointAtLength(L);for(const[e,q]of[['#ea',A],['#eb',B]]){$(e).setAttribute('cx',q.x);$(e).setAttribute('cy',q.y)}
p.parentNode.insertBefore(p,$('#ea'));if(Z.follow)Z.fit(p)}
document.querySelectorAll('#wlist li').forEach((li,k)=>{li.classList.toggle('now',k===i);li.classList.toggle('done',done.includes(k))});save()}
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
$('#zall').onclick=()=>Z.set(FULL);$('#zwire').onclick=()=>{if(P[i])Z.fit(P[i])};
paths.forEach(p=>p.addEventListener('click',()=>{i=+p.dataset.i;show()}));show()})()</script>
<div class="wprint">${wireData
  .map((d) =>
    d.test
      ? `<p class="check"><b>${d.label}:</b> ${d.note}</p>`
      : `<p class="wrow"><i style="background:${d.c}"></i><b>${d.k}</b> ${d.a} <b>→</b> ${d.b} <small>${d.mm}${d.note ? ' · ' + d.note : ''}</small></p>`,
  )
  .join('')}</div></div>`
export {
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
  pair,
  pic,
  parts,
  tick,
  tiles,
  strip,
  partsGrid,
  layout,
  converter,
  resistor,
  cornerJoint,
  meter,
  probes,
  WAGOS,
  wagoIcon,
}
