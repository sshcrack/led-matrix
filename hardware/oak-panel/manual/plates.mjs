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
        r(36, 109, 33, 38, black) +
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
const pages = []
function page(id, title, ref, blocks, note) {
  const num = String(pages.length + 1).padStart(2, '0')
  pages.push(
    `<article id="${id}"><div class="folio">MATRIX 128　 /　 V0.8　 ·　 ${ref}<b>${num}</b></div><h2>${title}</h2>${blocks.map(([label, body, caption, h], i) => `<figure><h3><span>${i + 1}</span> ${label}</h3>${pic(label, body, h)}<figcaption>${caption}</figcaption></figure>`).join('')}<div class="check">${note}</div></article>`,
  )
}
const tiles = rep(4, (i) =>
  g(20 + 145 * (i % 2), 14 + 145 * (i >> 1), 0.447, panel() + tag(135, 184, 50, 'P' + (i + 1), blue)),
)
page(
  'start',
  'Alles einpacken',
  'VORBEREITUNG · VOR DER ABREISE',
  [
    [
      'Zu Hause Papier über beide Wandschrauben drücken',
      r(50, 34, 580, 59, white, 2, silver) +
        rep(2, (i) => screw(108 + 464 * i, 64)) +
        line('108 106v14H572v-14', teal, 3) +
        t(340, 148, 'Echten Abstand übernehmen', 21, green) +
        g(30, 170, 0.62, buck()) +
        g(306, 164, 0.52, hat()) +
        g(570, 168, 0.38, micro()),
      'Mitnehmen: Papierstreifen, A3-Blätter A1 + B1, A4-Bohrtabelle, Spanngurt, Multimeter und Handwerkzeug. Nur die v0.8-Teile verwenden.',
      298,
    ],
    [
      'Elektronik vor dem Verdrahten zählen',
      row(18, 38, [
        '4 × neues P3-Panel + Stromkabel',
        '1 × Pi 3B + MPC1119 V2',
        '1 × Pro Micro 5 V / 16 MHz',
        '5 × HW-688 • 24 V → 5 V',
        '1 × GST160A24-R7B + C13',
        '1 × Kycon KPJX-PM-4S-S',
        '2 × Sicherungshalter • 7,5 A + 3 A',
        '6 × 221-413 + 2 × 221-415',
      ]) +
        row(362, 38, [
          '2 × 30 cm + 2 × kurz IDC16',
          '40 × WS2812B • 30/m',
          '1 × 1000 µF • 35 V',
          '730 Ω + 330 Ω • je einer',
          'Litze • mm²',
          '1,5 Zuleitung / Panel / Pi',
          '0,75 Buchse / Wandler-Eing. / Halo',
          '0,14–0,25 Signale',
        ]),
      'Dazu Isolierung, 2-mm-Schaumband, Kabelbinder und Zugentlastung. 3-A-Sicherung, zusätzliche Kabelhalter und lange Flachbandkabel extra prüfen – sie stehen nicht in der ursprünglichen Bestellung.',
      280,
    ],
  ],
  'Drucke • 1 Schienen + Schuhe　2 Gehäuse + Röhrchen　3 Kanäle　+ 16 dünne Extra-Plättchen. Erst sägen, wenn der verdrahtete Stapel ins Papierfenster passt.',
)
page(
  'drill',
  'Vor dem Bohren trocken anpassen',
  'A4 §1 + §5 · WANDSEITE',
  [
    [
      'LEDs aufs Tuch • Pfeile nach oben und rechts',
      tiles +
        r(15, 9, 299, 299, 'none', 9, teal) +
        row(346, 54, [
          '↑  OBEN • Rückansicht',
          '← Gurt um alle vier →',
          'Beide Fugen schließen.',
          'A1 über B1 • 100 %',
          '10 mm graue Überlappung.',
          'Beide Maßbalken je Blatt prüfen.',
          '100 mm ± 0,3 mm',
          'Alle 16 P-Marken prüfen.',
        ]),
      'Kreuze gegen das Licht ausrichten. 383 ± 0,5 mm in beide Richtungen, Diagonalen gleich (± 1 mm). Schablone wieder von den Panels nehmen.',
    ],
    [
      'Beide Seiten auflegen • Binderlöcher markieren',
      r(20, 15, 254, 254, wood) +
        r(48, 88, 88, 41, white) +
        g(47, 51, 0.74, fuse(0, 0, '3 A')) +
        g(48, 225, 0.74, fuse(0, 0, '7,5 A')) +
        rep(5, (i) => g(i === 2 ? 60 : 177, [80, 103, 194, 194, 57][i], 0.12, buck())) +
        row(302, 31, [
          '↑ WANDSEITE • Fenster links',
          'G vor dem Sägen • Ø3,5',
          'H / U  Ø3.5    K  Ø4',
          'P / S   Ø6       L  Ø10',
          'Fensterecken • 4 × Ø8',
          'Innen an 133 × 62 sägen.',
          '2 × Ø4 extra je Halter',
          'Erst beide Seiten prüfen.',
        ]),
      'A3-Marken aufs blanke Holz übertragen. Vor dem Sägen verdrahteten Pi + HAT, USB-Überstand und Flachbandkabel am Papierfenster und in der Tiefe prüfen. Nächsten Plan trocken auflegen. Alle Teile abnehmen. Ø2 vorbohren, die 90 markierten Stellen und vier Halterlöcher bohren, sägen, entgraten.',
      282,
    ],
  ],
  'Späne von den Panels fernhalten. Nur die A3-Schablonen sind 1:1. Diese Bilder dienen nur zur Orientierung.<span class="pdfs inline"><a href="https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-bohrschablone-A3.pdf">Bohrschablonen A3</a><a href="https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-anleitung-A4.pdf">Bohrtabelle A4</a></span>',
)
// WAGO positions on the inside face (layout coordinates); n = levers.
const WAGOS = [
  { id: 'v5', x: 189, y: 112, n: 3, c: gold, label: '5 V' },
  { id: 'g5', x: 189, y: 157, n: 3, c: ink, label: 'GND' },
  { id: 'hp', x: 150, y: 297, n: 3, c: red, label: '24V+' },
  { id: 'hm', x: 107, y: 297, n: 3, c: ink, label: '24V−' },
  { id: 'pp', x: 150, y: 366, n: 5, c: red, label: '24V+' },
  { id: 'pm', x: 104, y: 366, n: 5, c: ink, label: '24V−' },
  { id: 'jp', x: 330, y: 212, n: 3, c: red, label: 'Buchse +' },
  { id: 'jm', x: 378, y: 212, n: 3, c: ink, label: 'Buchse −' },
]
const wagoSlot = (w, k) => [w.x - (w.n - 1) * 5 + 10 * k, w.y + 3]
function wagoIcon(w) {
  const wd = w.n * 10 + 6
  return (
    `<g data-comp="w-${w.id}">` +
    r(w.x - wd / 2, w.y - 13, wd, 25, '#dde4e3', 3, '#6a7d84') +
    r(w.x - wd / 2, w.y - 13, wd, 6, w.c, 2) +
    rep(w.n, (k) => r(wagoSlot(w, k)[0] - 3.5, w.y - 4, 7, 14, '#ff8935', 1.5)) +
    t(w.x, w.y < 330 && w.y > 200 ? w.y - 17 : w.y + 25, w.label, 10, w.c === gold ? gold : w.c) +
    '</g>'
  )
}
const centers = [
  [96, 57],
  [96, 22],
  [-96, -116],
  [96, -116],
  [96, 92],
]
function layout() {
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
    row(423, 56, [
      'INNENSEITE ↑',
      'Fenster rechts',
      'USB ←     → DC',
      '',
      '5   Pi + Halo',
      '1   P1 • oben links',
      '2   P2 • oben rechts',
      '3   P3 • unten links',
      '4   P4 • unten rechts',
      '',
      '3er  Haupt-Verteiler',
      '5er  Panel-Verteiler',
    ])
  )
}
page(
  'map',
  'Innenseite anzeichnen',
  'A4 §4 · INNENSEITE',
  [
    [
      'Holz links-rechts wenden • OBEN bleibt oben',
      layout(),
      'P1–P4 beziehen sich immer auf die Panels mit LEDs nach unten. Jetzt beide Enden jeder Leitung beschriften. Platz für beide Buchsen-Verbinder lassen. Prüfen, dass das P1-Stromkabel am 3-A-Halter vorbeigeht.',
      420,
    ],
    [
      'Zwei Binder je Wandler • 10 insgesamt',
      rep(3, (i) => g(162, 69 + 64 * i, 1, '<g transform="rotate(180)">' + g(0, 0, 0.36, buck()) + '</g>')) +
        rep(
          2,
          (i) =>
            line(64 + i * 65 + ' 9v192', ink, 5) + rep(4, (j) => dot(64 + i * 65, 9 + j * 64, 6, white, ink)),
        ) +
        row(205, 38, [
          '16 K-Löcher • mittlere geteilt',
          'Zwei Binder pro geteiltem Loch?',
          '2 mm Schaumband unter Lötseite',
          '20 mm frei an jedem Ende',
          '1 Binder je Halter • 2 Reserve',
        ]),
      'Hebelweg und Sicherungskappen testen. Klemmen die Binder: anhalten und beide Seiten prüfen, bevor ein Loch geändert wird. Erst nach dem Bohren montieren.',
      215,
    ],
  ],
  'Die Verdrahtungsbilder zeigen einzelne Platinen gedreht. Immer zuerst DC und USB suchen, dann die Schraubenreihenfolge lesen.',
)
page(
  'mount',
  'Außenteile montieren',
  'A4 §2 · WANDSEITE',
  [
    [
      'Von innen schrauben • leere Rückwand testen',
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
        row(340, 31, [
          'TA / TB • oben + unten',
          'SA / SB • Seiten',
          '8 P-Löcher frei unter Halo',
          '16 × M3 × 12 Kanäle',
          '6 × M3 × 12 Gehäuse',
          '2 × M3 × 12 Puffer',
          '6 × M3 × 20 Schienen',
          '+ breite M4-Scheiben',
          'Schlitze nach Papiermarken.',
        ]),
      'Eckschlitze zeigen nach außen. Schienen erst nach dem Ausrichten festziehen. Beide Köpfe über Polsterung an einem Testbrett prüfen. Gehäuse zum Bestücken wieder abnehmen.',
    ],
    [
      'Kopfabstand prüfen • Pi vor HAT montieren',
      r(28, 30, 34, 166, wood) +
        r(62, 101, 110, 24, silver) +
        line('168 112l44 -37v74Z', ink, 9) +
        line('62 68V52H168V68', teal) +
        t(115, 40, '10 mm', 19, green) +
        t(128, 229, 'Bis Kegelfuß') +
        g(330, 26, 0.76, hat()) +
        t(466, 230, '4 × M2,5 × 10 ins Dach'),
      'Pi kopfüber, beide Stiftleisten ausrichten, dann HAT aufstecken. Pro Micro daneben festkleben. Zugang für Buchse und Halo-Kabel freilassen.',
      255,
    ],
  ],
  'Den kopfüber hängenden HAT sichern und beide Flachbandkabel entlasten. Stopp, wenn der Stapel wackelt oder die Sägekante berührt.',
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
  'Die vier Schrauben finden',
  'A4 §4 · WANDLER',
  [
    [
      'Bauteile oben • DC links, USB rechts',
      converter,
      'Beide äußeren Schrauben an der langen Platinenkante sind Plus. Hohlbuchse und USB bleiben leer. Jede Platine einzeln prüfen.',
      287,
    ],
    [
      'Über die lange Kante drehen, Rückseite prüfen',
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
      'Stromlos auf Kurzschluss prüfen. Polung und Leerlaufspannung prüfen, bevor eine Last angeschlossen wird. „5V“ ist nur der Nennwert.',
      257,
    ],
  ],
  'STOPP • 5,27 V ohne Last gemessen. Erst Spannungsgrenzen und Absicherung prüfen. Plus-Ausgänge verschiedener Wandler nie verbinden.',
)
page(
  'socket',
  'Jeden Buchsenkontakt bestimmen',
  'A4 §3 · BUCHSE',
  [
    [
      'Kycon • Lötseite • nur vier Kelche',
      t(117, 28, 'R7B-Stecker vorne') +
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
        t(117, 270, 'Mean Well • S. 3', 16) +
        t(340, 132, 'Jeden Kelch messen', 19) +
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
      'Kontakte der ausgesteckten Buchse per Durchgangsprüfung den Kelchen zuordnen. Auf die Steckercodierung achten. Polung jedes Paars prüfen. Pin-Nummern nie einfach übertragen. Flache Laschen frei lassen.',
      286,
    ],
    [
      'Geprüfte Paare • eigene 221-413',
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
      'Jede 0,75-mm²-Ader am Kelch mit Schrumpfschlauch. Zuleitung 1,5 mm². Flanschlöcher außerhalb des Gehäuses auf Ø3,5 aufbohren. Buchse mit 2 × M3 × 16. Beide Verbinder sichern.',
    ],
  ],
  'Netzteil vor jeder Änderung ausstecken. Absicherung und isolierten Kabelbaum prüfen. Laut CAD ~200 mm bis zur Sicherung: diese Strecke gegen Scheuern schützen, Absicherung zuerst prüfen.',
)
page(
  'distribution',
  '24-V-Eingänge verdrahten',
  'A4 §4 · VERTEILUNG',
  [
    [
      'Haupt-Verteiler (3er) • ein Draht je Hebel',
      pair(
        ['von 7,5 A', '→ Panel-Vert. +', 'Wandler 5 VIN+'],
        '24 V Plus • Haupt',
        ['von Buchse −', '→ Panel-Vert. −', 'Wandler 5 VIN−'],
        '24 V Minus • Haupt',
      ) + t(340, 247, 'Je 1 Brücke: Haupt → Panel-Verteiler (+ und −)', 22),
      'Plus und Minus in getrennte Klemmen. Für WAGO 221 11 mm abisolieren. Hebel schließen, an jeder Ader ziehen. Die Portnummern sind nur zur Orientierung.',
      275,
    ],
    [
      'Panel-Verteiler (5er) • Wandler 1–4',
      pair(
        ['← Haupt +', 'Wandler 1 VIN+', 'Wandler 2 VIN+', 'Wandler 3 VIN+', 'Wandler 4 VIN+'],
        '24 V Plus • Panels',
        ['← Haupt −', 'Wandler 1 VIN−', 'Wandler 2 VIN−', 'Wandler 3 VIN−', 'Wandler 4 VIN−'],
        '24 V Minus • Panels',
      ),
      'Jedes Paar zur blauen Klemme neben der Hohlbuchse. ≥0,75 mm² je Wandlereingang. Kabel weg von Lüftungslöchern und Schraubwegen.',
      265,
    ],
  ],
  'STOPP • 24-V-Polung an beiden Verteilern prüfen. Wandler einzeln ohne Last zuschalten, dazwischen stromlos. Alle fünf Ausgänge messen.',
)
page(
  'panels',
  'Ein Panel pro Wandler',
  'A4 §5 · PANELSTROM',
  [
    [
      'Panel wie auf dem Foto, um 180° gedreht',
      g(18, 12, 0.91, panel()) +
        tag(330, 26, 317, '↑  OBEN     •     Pfeile →') +
        row(335, 96, [
          'Linke Leiste   IN',
          'Mitte   STROM',
          'Rechte Leiste   OUT',
          '',
          'Die bestückten Stecker nutzen.',
          'Leere Lötflächen frei lassen.',
        ]),
      'Rückansicht, LEDs unten. Bei allen vier Panels liegen die Stecker über der Panelmitte. VCC und GND auf jeder Platine prüfen.',
    ],
    [
      'USB-Seite → Panel-Stromkabel • 4 ×',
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
      'Bis zum Test abgesteckt lassen. Codiertes Kabel verwenden. Beide Paare auf Durchgang prüfen. Abzweige nur mit passendem Verbinder. Plus-Ausgänge der vier Wandler nie verbinden.',
    ],
  ],
  'Stecker abgezogen lassen, bis Spannung und Stromabsicherung für die neuen Panels und das dünnste Kabel geprüft sind.',
)
page(
  'pi',
  'Wandler 5 an der USB-Seite aufteilen',
  'A4 §3–4 · PI + HALO',
  [
    [
      'Zwei weitere 221-413 • 24 V fernhalten',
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
      'Für den Pro Micro einen eigenen GND-Punkt am HAT nutzen (vorher Durchgang prüfen). Nie zwei Drähte in einen Port zwingen.',
      294,
    ],
    [
      'MPC1119 V2 • 40-pol. Leiste oben',
      g(207, 34, 1.22, hat()) +
        line('56 62H238', ink, 7) +
        line('56 101H238', gold, 7) +
        t(110, 45, 'GND-Verteiler') +
        t(110, 133, '5-V-Verteiler', 19, gold) +
        line('56 179H238', ink, 5) +
        t(99, 166, 'Pro Micro −', 16) +
        row(20, 219, ['GND / VIN auf', 'deiner Platine lesen.', 'Pi-USB-Strom', 'frei lassen.']),
      'Klemmenbeschriftung deiner Version abgleichen. Unteres GND → Pro Micro GND nach Durchgangsprüfung. Kein Panelstrom über den HAT.',
      332,
    ],
  ],
  'STOPP • VIN speist die 5-V-Schiene des Pi direkt. Dass der HAT bis 5,5 V geht, heißt nicht, dass 5,27 V für den Pi passen. Erst eine geeignete, geregelte Versorgung bestätigen.',
)
const resistor = (x, y, n, c) =>
  g(x, y, 1, line('-48 0H48', c, 5) + r(-37, -12, 74, 24, wood, 9, ink) + t(0, 6, n, 16))
page(
  'signals',
  'Pro Micro verdrahten',
  'A4 §3 · DATEN',
  [
    [
      'GPIO14 am HAT finden • Pin 8 prüfen',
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
      'Manche MPC1119 sind fälschlich mit IO12 beschriftet. Stromlos Durchgang zu Pi-Pin 8 (GPIO14 TX) prüfen. GPIO15 bleibt für die Panel-Adressierung.',
      268,
    ],
    [
      'USB oben • Bauteilseite • TXO bleibt frei',
      g(264, 18, 1, micro()) +
        line('124 70H276', violet, 6) +
        resistor(187, 70, '730 Ω', violet) +
        t(13, 77, 'GPIO14', 20, violet, 'start') +
        line('36 94H276', ink, 5) +
        t(118, 126, 'HAT GND') +
        line('119 238H276', blue, 6) +
        resistor(185, 238, '330 Ω', blue) +
        t(11, 245, 'LED-DIN', 19, blue, 'start') +
        line('416 46H500M544 46H633', gold, 6) +
        t(521, 53, '×', 24, red) +
        t(540, 78, 'RAW • WARTEN', 19, gold) +
        row(451, 151, ['RAW • warten', 'RXI ← Daten rein', '6 → Streifen-Daten', 'GND ↔ HAT']),
      'RXI ist Pin 0. Das Loch „6“ verwenden, links das neunte von oben. RAW vor dem Flashen per USB isolieren. Beschriftung deines Nachbaus prüfen.',
      345,
    ],
  ],
  'WARTEN • RAW am Tisch liegt unter SparkFuns Bereich (&gt;6 V). Erst Versorgung und UART-Pegel prüfen, dann diesen Weg nutzen.',
)
page(
  'ribbons',
  'Die zwei Flachbandketten legen',
  'A4 §5 · HUB75',
  [
    [
      'Beide Reihen getrennt halten',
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
        line('69 194V232H18V29H312', blue, 9) +
        line('139 194V322H247V211H312', violet, 9) +
        t(155, 57, 'P0 • 30 cm', 18, blue) +
        t(183, 304, 'P1 • 30 cm', 18, violet),
      'HAT P0 → oben links IN. HAT P1 → unten links IN. Beide linken OUT → rechte IN mit kurzen Kabeln. P2 am HAT bleibt frei.',
      352,
    ],
    [
      'Codiernase und Pin 1 an beiden Enden',
      r(55, 56, 210, 90, black) +
        r(134, 49, 46, 16, white) +
        rep(16, (i) => dot(75 + (i % 8) * 24, 84 + 36 * (i >> 3), 6, wood)) +
        r(390, 24, 226, 176, silver) +
        rep(15, (i) => line(410 + 13 * i + ' 25V185', '#8e9ba2', 5)) +
        line('396 25V181', red, 8) +
        r(377, 145, 250, 57, ink) +
        r(480, 132, 39, 19, ink) +
        t(325, 110, '↔', 32) +
        t(340, 240, 'Rote Ader → Pin 1 • beide Enden prüfen'),
      'Flachbandkabel flach legen. Steckerhöhe unter der Rückwand prüfen, keine Kabel einklemmen. Nie ein Panel ohne Strom ansteuern.',
      263,
    ],
  ],
  'Vor dem Schließen alle vier Panel-Versorgungen ohne HUB75 prüfen. Flachbandkabel nur stromlos stecken. Stopp bei rotem Rauschen oder fehlenden Bereichen.',
)
page(
  'halo',
  'Den ersten Pixel vorbereiten',
  'A4 §3 + §7 · HALO',
  [
    [
      'Einspeisung oben links • von der Wand gesehen',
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
        t(160, 160, '40 LEDs', 23, white) +
        row(324, 48, [
          '0 → 9      oben',
          '10 → 19   rechts',
          '20 → 29   unten',
          '30 → 39   links',
          '',
          '4 × 10 LEDs • 30/m',
          'Vor dem Löten einschieben.',
          'DOUT → nächstes DIN',
        ]),
      'Beispielrichtung. Vom Ausgang oben links am Gehäuse zwischen linker Schiene und Kanal führen. Prüfen, dass alle vier Adern durch Ø6 passen. Nach dem Verschrauben durch den 10,7 × 3,5-mm-Schlitz schieben.',
    ],
    [
      'Pad-Namen am Streifen lesen • Reihenfolge variiert',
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
        line('199 69V27H110', gold, 5) +
        dot(199, 69, 6, gold) +
        t(61, 34, 'RAW', 19, gold) +
        line('303 69V199', white, 16) +
        line('303 69V100M303 168V199', ink, 4) +
        dot(303, 69, 6, gold) +
        dot(303, 199, 6, ink) +
        r(270, 91, 66, 85, ink) +
        r(270, 150, 66, 20, silver) +
        t(303, 121, '+', 25, white) +
        t(303, 167, '−', 22) +
        t(333, 261, '1000 µF • Streifen zu GND • am Eingang'),
      'Der Kondensator verbindet nur + und GND. Den RAW-Abzweig isoliert lassen, bis die Versorgung geklärt ist. Ersten Pixel in der Web-UI von vorne zuordnen.',
      285,
    ],
  ],
  'Jede Ecke auf Kurzschluss prüfen. Ende der Datenkette offen lassen. Erst lose testen. Hinten oben links wird vorne oben rechts.',
)
page(
  'close',
  'Mit offener Rückwand testen',
  'A4 §5–8 · PRÜFEN',
  [
    [
      'Sperrholz separat abstützen',
      r(30, 203, 278, 28, ink) +
        r(41, 106, 257, 17, wood) +
        rep(2, (i) => r(43 + i * 229, 123, 24, 80, silver)) +
        r(111, 63, 78, 43, ink) +
        line('130 123V157H206V201', blue, 10) +
        t(173, 269, 'Kein Zug auf Kabeln') +
        row(325, 37, [
          '1    nur 24-V-Verteilung',
          '2    jeder Wandler ohne Last',
          '3    Pi + gesicherter HAT',
          '4    Panels • alle Spannungen',
          '5    HUB75 + dunkle Szene',
          '6    Halo zuletzt • WLAN',
          '',
          'Zwischen Schritten STROMLOS.',
        ]),
      'HAT-Sicherung, Kabelspiel und Polung prüfen. P1 um den 3-A-Halter führen. Innerhalb 5 cm fixieren. An jedem Draht ziehen, alle WAGO-Hebel schließen.',
      288,
    ],
    [
      'Stromlos • Röhrchen auf den Schrauben mitnehmen',
      r(24, 66, 265, 54, wood) +
        r(103, 46, 99, 20, silver, 3, ink) +
        r(122, 20, 61, 26, ink) +
        r(105, 120, 95, 111, ink) +
        r(137, 120, 31, 20, teal) +
        r(143, 43, 19, 205, silver, 1) +
        r(45, 268, 217, 27, ink) +
        r(130, 266, 45, 29, wood) +
        line('193 130H309', teal, 3) +
        row(316, 40, [
          '16 × M3 × 30',
          'Ø9-Scheibe aufs Holz',
          '6 mm Sperrholz',
          'Ø2,8-Loch zum Holz',
          '19-mm-Röhrchen',
          '4 Reserveröhrchen',
          'Spitze 1–2 mm vor',
          '↓ Panel-Einsatz',
        ]),
      'Acht Scheiben fallen durch die Ø12-Kanalöffnungen. Alle Schrauben erst locker ansetzen. Auf eingeklemmte Kabel prüfen, über Kreuz festziehen, Gurt abnehmen. Jetzt die Streifen einlegen.',
    ],
  ],
  'Vor dem Rahmen • erst dunkel, dann hell, alle Reihen und WLAN prüfen. Spannung und Wärme im Wandspalt ≥30 min beobachten, bis stabil. Stopp bei auffälliger Wärme oder Bildfehlern.',
)
page(
  'clamp',
  'Rahmenkante greifen',
  'A4 §9 · RAHMENKLEMMEN',
  [
    [
      '10 Stahllaschen • 8 + 2 Reserve',
      r(73, 57, 250, 175, silver, 2, ink) +
        dot(138, 144.5, 31.25, white, ink) +
        line('73 46V30H323V46M335 57H351V232H335', ink, 2) +
        t(198, 23, '10 mm') +
        t(373, 151, '7') +
        line('73 242V261H138V176', teal, 2) +
        t(104, 284, '2.6', 20, green) +
        t(106, 111, '5', 17) +
        line('138 59V112', teal, 2) +
        row(404, 59, [
          '2 mm Stahl',
          '← Innenende links',
          '5 mm quer (Mitte)',
          '2,6 vom Innenende',
          'Ø2,5 → M3 schneiden',
          'Beidseitig entgraten.',
        ]),
      'Schwarzen Rahmen mit der Front nach unten. Diffusor mit der matten Seite nach unten, dann das Display. Randhöhe d über der Rahmenrückseite an allen acht Stellen messen.',
    ],
    [
      'Flach einschieben • absenken • Schraube nach außen',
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
            t(160, 35, i ? '3 mm → Kopf setzen' : 'Filz ↓       Lasche ↓') +
            t(80, 215, 'Panel', 17, white) +
            t(237, 215, 'Rahmen', 17, white),
        ),
      ) + t(340, 278, 'Grün = Plättchen unter der Ferse • Öffnung zum Rahmen'),
      '1 mm Filz. Unter der Ferse d + 0,2 mm Plättchen. Bei d = 1: 3 × 0,4. M3 × 16 bündig in der Lasche. Anziehen, bis der Filz leicht nachgibt.',
      298,
    ],
  ],
  'Zwei je Kante, mittig auf jedem Panel. Lösen testen, bevor Plättchen geklebt werden: lockern, Kopf anheben, nach innen schieben. Verkantete Lasche nie erzwingen.',
)
page(
  'hang',
  'Beide Schienen einhängen',
  'A4 §10 · AUFHÄNGEN',
  [
    [
      'Netzstecker raus • DC vor dem Anheben einstecken',
      r(31, 12, 280, 280, wood) +
        r(64, 90, 109, 56, ink) +
        r(140, 145, 20, 34, black) +
        line('150 178V212Q150 260 40 280', ink, 8) +
        rep(
          2,
          (i) =>
            r(54 + 181 * i, 34, 55, 28, ink) +
            dot(81 + 181 * i, 50, 8, white) +
            dot(81 + 181 * i, 242, 14, ink),
        ) +
        row(340, 54, [
          'Rückansicht • oben ist oben',
          'Unten links durch die',
          'Lücke zwischen den Rippen.',
          '',
          'Wanddübel und Tragkraft',
          'separat prüfen.',
          'Display immer stützen.',
        ]),
      'Prüfen, dass beide Schrauben wie am Testbrett sitzen. Stecker und Kabel weg von Schienen, Lüftungslöchern und Streifen.',
    ],
    [
      '13–14 mm anheben • einführen • gemeinsam absenken',
      rep(3, (i) =>
        g(
          22 + 220 * i,
          35,
          1,
          r(0, 0, 180, 167, ink) +
            r(73, 28, 34, 85, white, 17) +
            dot(90, 112, 37, white) +
            dot(i ? 90 : 28, i === 2 ? 50 : 112, 23, silver, green) +
            t(90, 209, ['↑ 13–14 mm', 'Ins runde Loch', '↓ Rahmen absenken'][i], 19),
        ),
      ),
      'Fühlen, dass beide Köpfe in den schmalen Schlitzen sitzen. Beide Puffer und alle Klemmen prüfen, dann loslassen. Vor dem Abnehmen Strom trennen.',
      270,
    ],
  ],
  'Abnehmen: 13–14 mm anheben und nach vorne ziehen. Vor dem Lösen der 16 Rückwandschrauben den Streifen an den acht Zugangslöchern anheben.',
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
    const cups = { '+A': [382, 145], '+B': [392, 145], '−A': [382, 155], '−B': [392, 155] }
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
    const L = { RXI: [12, 52], GND: [12, 76], 6: [12, 220] }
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
    'Vorher alle vier Kelche gemessen und markiert? Schrumpfschlauch über den Kelch.',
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
  ...[1, 2, 3, 4].flatMap((n) => [
    S(
      'Panel-Strom',
      RED,
      '1,5 mm² · rotes Panelkabel',
      end('b', n, '5V'),
      end('p', n, 'VCC'),
      n === 1 ? 'Panel-Stromkabel: rot = VCC, schwarz = GND. Stecker erst nach dem Test einstecken.' : '',
    ),
    S('Panel-Strom', BLK, '1,5 mm² · schwarzes Panelkabel', end('b', n, 'GND'), end('p', n, 'GND')),
  ]),
  S('Pi + Halo', '#c76a00', '1,5 mm² rot', end('b', 5, '5V'), end('w', 'v5', 1)),
  S('Pi + Halo', BLK, '1,5 mm² schwarz', end('b', 5, 'GND'), end('w', 'g5', 1)),
  S(
    'Pi + Halo',
    '#c76a00',
    '1,5 mm² rot',
    end('w', 'v5', 2),
    end('h', 'VIN'),
    'STOPP vorher: Spannung von Wandler 5 ohne Last messen.',
  ),
  S('Pi + Halo', BLK, '1,5 mm² schwarz', end('w', 'g5', 2), end('h', 'GND')),
  S('Pi + Halo', '#c76a00', '0,75 mm² rot', end('w', 'v5', 3), end('f', '3', 'a')),
  S(
    'Pi + Halo',
    '#c76a00',
    '0,75 mm² rot',
    end('f', '3', 'b'),
    end('l', '+5V'),
    'Halo-Kabel durchs Loch oben im Gehäuse. 1000 µF zwischen +5V und GND am Streifen, Streifen-Markierung an GND.',
  ),
  S('Pi + Halo', BLK, '0,75 mm² schwarz', end('w', 'g5', 3), end('l', 'GND')),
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
    'RAW am Pro Micro bleibt vorerst frei.',
  ),
  S(
    'Flachband',
    '#105899',
    '30-cm-Flachband',
    end('h', 'P0'),
    end('p', 1, 'IN'),
    'Rote Ader = Pin 1. Nur stromlos stecken.',
  ),
  S('Flachband', '#105899', 'kurzes Flachband', end('p', 1, 'OUT'), end('p', 2, 'IN')),
  S('Flachband', '#7046bc', '30-cm-Flachband', end('h', 'P1'), end('p', 3, 'IN')),
  S('Flachband', '#7046bc', 'kurzes Flachband', end('p', 3, 'OUT'), end('p', 4, 'IN')),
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
  layout() +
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
  `<g data-comp="socket"><circle cx="387" cy="150" r="14" fill="#131c27" stroke="#c4d2d6" stroke-width="2"/>` +
  ['+A', '+B', '−A', '−B']
    .map((k, i) => dot(382 + 10 * (i % 2), 145 + 10 * (i >> 1), 3.2, k[0] === '+' ? red : '#5b6b74'))
    .join('') +
  t(387, 176, 'DC-Buchse', 9) +
  '</g>' +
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
<p class="lead">Bohren, Sägen und Metall machst du mit Helfer. Verdrahten und Testen machst du allein – während der Helfer die Stahllaschen baut.</p>
<div class="pdfs" id="pdfs"><b>Holzarbeiten als PDF:</b><a href="https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-bohrschablone-A3.pdf">Bohrschablonen A3 (1:1, 2 Blätter)</a><a href="https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-anleitung-A4.pdf">Bohrtabelle + Holz-Anleitung A4</a><a href="https://github.com/sshcrack/led-matrix/releases/download/hardware-oak-panel/v08-workshop-A4.pdf">Ganzes Heft A4 (Bilder + Holz)</a></div><div class="jobs">${job(
  'home',
  '🏠 Zu Hause, allein',
  'vor Dienstag',
  [
    'Papierstreifen an die Wandschrauben drücken, Abstand markieren',
    'A3-Schablonen drucken, beide 100-mm-Balken messen',
    'Jeden Wandler einzeln an 24 V: Leerlaufspannung notieren',
    'Buchse: 4 Kelche messen und markieren (+A +B −A −B)',
    'Wenn Lötkolben da: Buchsen-Adern, Widerstände an Signaldrähte, Kondensator an den Streifen löten',
    'Kabel nach „Draht für Draht“ ablängen, abisolieren, beschriften',
    'Pro Micro flashen; LED-Streifen in 4 × 10 schneiden',
    'Alles nach Seite 01 einpacken',
  ],
)}${job('help', '👥 Werkstatt, zu zweit', 'Holz & Metall', [
  'Panels mit LEDs aufs Tuch, umgurten, Schablone ausrichten (S. 02)',
  'Trockenaufbau: HAT im Papierfenster, Halterlöcher markieren',
  'Ø2 vorbohren, 90 Löcher bohren, Fenster sägen, entgraten',
  '<b>Dann parallel:</b> Helfer baut 10 Stahllaschen (Ø2,5 bohren, M3 schneiden) und das Testbrett mit zwei Schrauben',
  'Am Ende zusammen: Rückwand absenken, Probehängen, Rahmen einsetzen',
])}${job('solo', '🔧 Werkstatt, allein', 'während der Helfer Laschen baut', [
  'Kanäle, Gehäuse, Schienen, Puffer festschrauben (S. 04)',
  'Wandler, Sicherungshalter, WAGOs mit Schaumband + Bindern',
  '„Draht für Draht“: alle 41 Drähte',
  'Mit offener Rückwand testen, Schritt für Schritt (S. 13)',
  'Klemmen: d messen, Plättchen kleben, alle 8 anpassen (S. 14)',
  '30 min Dauertest bei geschlossener Rückwand',
])}${job('after', '🏠 Zu Hause danach', 'nur Schraubendreher', [
  'Falls die Halo-Teile noch fehlten: 8 Panelschrauben lösen, Halo einsetzen, Streifen einziehen',
  'An die Wand hängen (S. 15)',
])}</div><div class="check">Nichts mitnehmen, was gebohrt werden muss: alle Löcher, Laschen und das Fenster entstehen in der Werkstatt.</div></article>`

export const plates = pages.join('')
export { plan }
