import * as T from 'three'
import { OrbitControls } from 'three/examples/jsm/controls/OrbitControls.js'
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js'

const $ = (s) => document.querySelector(s)
const steps = [
  [
    'Vorbereiten',
    'Vier neue 64 × 64 P3-Panels · 383-mm-Rückwand · acht Klemmen',
    [
      'Die vier Panel-Einsätze am 174 × 158-mm-Raster prüfen. Alle vier Module gleich herum.',
      '20 Röhrchen, zehn Schuhe, 32 dünne und 16 dicke Plättchen (mit Nachdruck) bereitlegen.',
      'Vor der Abreise beide Wandschrauben-Mitten auf einen Papierstreifen übertragen und mitnehmen.',
    ],
    'Ein Teil antippen, um es zu benennen. Die Explosionsansicht zieht die Ebenen in der Tiefe auseinander.',
  ],
  [
    'Sperrholz bohren',
    '383 × 383 × 6 mm Pappel · A3-Blätter A1 + B1',
    [
      'In Originalgröße drucken. Beide 100-mm-Balken auf ±0,3 mm prüfen. 10-mm-Überlappung gegen das Licht kleben.',
      'Wandseite oben, OBEN von dir weg. Panels mit LEDs nach unten aufs Tuch, umgurten, Fugen schließen, Schablone prüfen. Alle 16 P-Marken auf die Einsätze.',
      'Ø2 mm vorbohren. Die 92 markierten Stellen nach Tabelle bohren. G vor dem 135,5 × 76,5-mm-Fenster bohren. Fensterecken mit Ø8 mm anbohren.',
    ],
    'Vor dem Bohren den verdrahteten HAT ins Papierfenster halten und je Sicherungshalter zwei Löcher markieren, beide Seiten frei. Nie mit montierter Elektronik bohren.',
  ],
  [
    'Kanäle & Gehäuse montieren',
    '16 + 6 × M3 × 12 · von der Panelseite schrauben',
    [
      'TA/TB oben und unten, SA/SB an die Seiten. Eckschlitze nach außen.',
      'Durch alle acht Scheibenöffnungen schauen: In jeder muss ein Panel-Schraubloch sichtbar sein.',
      'Gehäuse übers Fenster halten. Zugang für Buchse und Pi frei lassen. Zum Bestücken bei Bedarf wieder abnehmen.',
    ],
    '„Schrauben“ zeigt nur die Schraubpositionen. Die Vorderansicht zeigt die Köpfe.',
  ],
  [
    'Wandschienen ausrichten',
    '6 × M3 × 20 mit breiten M4-Scheiben · 2 × M3 × 12 für Puffer',
    [
      'Beide Schlüssellochschienen locker anschrauben. Schlitze am Papierstreifen ausrichten, dann festziehen.',
      'Beide unteren Puffer montieren. Rückseiten müssen plan aufliegen.',
      'Leere Rückwand an einem Testbrett über Polsterung probieren. Schraubköpfe wie gemessen, 10 mm bis zum Kegelfuß.',
    ],
    'Beide Eingänge und den Sitz in den Schlitzen prüfen, bevor belastet wird. Die Tragkraft der Wand ist damit nicht geprüft.',
  ],
  [
    'Gehäuse bestücken',
    '4 × M2,5 × 10 für Pi · 2 × M3 × 20 + 2 Muttern für Buchse',
    [
      'Netzteil abgesteckt: die vier Buchsenadern einzeln vorbereiten und isolieren. Kontaktbelegung mit Stecker prüfen, bevor Paare verbunden werden.',
      'Flanschlöcher der Buchse außerhalb auf Ø3,5 mm aufbohren. Je eine M3-Mutter innen in die Sechskant-Tasche, Buchse von unten einsetzen und durchschrauben.',
      'Pi kopfüber ans Dach schrauben. HAT aufstecken und sichern. Pro Micro daneben befestigen.',
    ],
    'Pi, HAT, Buchse und Controller sind nur Platzhalter-Boxen. Ausrichtung der Stiftleisten an den echten Platinen prüfen.',
  ],
  [
    'Wandler platzieren',
    '5 Wandler · 2-mm-Schaumband · zwei Binder je Wandler',
    [
      'In der Rückansicht oben rechts von oben nach unten: Pi/Halo, Panel oben links, Panel oben rechts. Jeder untere Wandler versorgt sein eigenes Viertel.',
      'VIN in der Rückansicht nach links. An beiden Enden 20 mm frei. Beide Sicherungshalter auflegen, Kappen müssen erreichbar sein.',
      'Die beim Trockenaufbau gebohrten Halterlöcher nutzen. Wandler und WAGOs bei offener Rückwand befestigen.',
    ],
    'Jeden Hebel schließen und an jeder Ader ziehen, bevor das Sperrholz abgesenkt wird. Die Innenansicht ist die gespiegelte Wandansicht.',
  ],
  [
    'Strom & Signale verlegen',
    'Ein Kabelstrang nach dem anderen · bei jeder Änderung stromlos',
    [
      'Plus und Minus getrennt verfolgen. Plus-Eingang mit 7,5 A, Halo-Plus mit 3 A absichern. Alle fünf Plus-Ausgänge getrennt halten.',
      'HAT-Ausgänge an die beiden linken IN-Leisten. Auf Codierung und Pin-1-Markierung achten. Jedes linke OUT geht zum rechten IN daneben.',
      'GPIO14 TX → 730 Ω → RXI. Pin 6 → 330 Ω → Streifen DIN. Gemeinsame Masse prüfen. RAW frei lassen, bis der Eingangsbereich geklärt ist. Vor USB abstecken.',
      'Absicherung und Spannungen ohne Last prüfen. HAT und Kabel sichern. Pi, alle Panel-Versorgungen, Flachbandkabel und Halo bei offen abgestützter Rückwand testen.',
    ],
    'Schrittweise testen, Rückwand offen und abgestützt. Vor dem Anschließen von Lasten „Verdrahtung“ ansehen.',
  ],
  [
    'Rückwand schließen',
    '16 × M3 × 30 · 16 × Ø9-Scheiben · 16 Abstandsröhrchen',
    [
      'Panels mit LEDs nach unten auf ein sauberes Tuch und umgurten. Fugen geschlossen, Kabel frei?',
      'Schrauben mit Scheiben von hinten durchstecken, acht durch die Halo-Öffnungen. Jedes Röhrchen mit dem engen Ende zum Holz aufdrehen, bis die Spitze 1–2 mm vorsteht.',
      'Rückwand absenken. Alle Schrauben locker ansetzen. Kabel prüfen, über Kreuz festziehen, Gurt ab. Vor den Klemmen testen.',
    ],
    'Jede Scheibe liegt direkt auf dem Holz. Vier Röhrchen sind Reserve.',
  ],
  [
    'Halo einziehen',
    '4 × 10 Pixel · 30 LEDs/m · 1000 µF am Eingang',
    [
      'Vor dem Löten einen Streifen probeweise durch beide Hälften schieben. Nach den Panel-Schrauben von einer Ecke aus einziehen.',
      'In der Rückansicht oben links beginnen. DIN → DOUT rundherum folgen, jede Ecke isolieren.',
      'Polung des Kondensators prüfen, Kabel weg von Schraubköpfen sichern. LED-Anzahl, Start und Richtung im Halo-Setup einstellen.',
    ],
    'Das CAD zeigt die Streifenhülle. Vor dem Schneiden die Richtungspfeile auf dem Streifen prüfen.',
  ],
  [
    'Rahmenklemmen montieren',
    '8 × M3 × 16 Linsenkopf · max. Ø6 · PH1 · 1 mm Filz',
    [
      'Zehn (8 + 2 Reserve) Stahllaschen 10 × 7 × 2 mm. Ø2,5-mm-Loch mittig auf der 10-mm-Breite, 2,6 mm vom Innenende. M3 schneiden, entgraten.',
      'Rahmen mit der Front nach unten, Diffusor matte Seite nach unten, Display einlegen. Randüberstand d an jedem Schuh messen. Unter der Ferse mit d + 0,2 mm beginnen. Bei d = 1 mm: 3 × 0,4 mm.',
      'Mit Filz probieren. Innenende der Lasche zum Panel, Schraubenspitze bündig. Schuh unters Sperrholz schieben, absenken, Schraube 3 mm nach außen, Kopf einsetzen.',
      'Sanft anziehen. An allen acht Stellen Lösen und Wiedereinsetzen prüfen, dann Plättchen kleben, offene Seite nach außen.',
    ],
    'In der Detailansicht eine Klemme ansehen. Abstände in der Explosion sind nur zur Darstellung. Für Zwischenmaße hartes Plattenmaterial nehmen.',
  ],
  [
    'Prüfen & aufhängen',
    'Erst am Testbrett · Hub 13–14 mm',
    [
      'Versorgung prüfen, bevor HUB75 angesteuert wird. Dunkel beginnen. Alle Reihen, Halo-Richtung und WLAN prüfen. Spannung und Temperatur bei geschlossener Rückwand beobachten.',
      'Rahmen, beide Schienen und Befestigung mit dem echten Gewicht (gestützt) prüfen. Stopp, wenn sich etwas biegt oder rutscht.',
      'Netzstecker gezogen: DC-Stecker einstecken, Kabel zur Lücke unten links führen. 13–14 mm anheben, beide Köpfe einführen, absenken. Sitz prüfen, dann loslassen.',
    ],
    'Display stützen, bis die Aufhängung geprüft ist. Zum Abnehmen Strom trennen und umgekehrt anheben.',
  ],
]
const menu = $('#step'),
  slider = $('#spread'),
  stage = $('#stage')
const key = 'matrix-workshop-v08'
let done = {},
  index = 0,
  mode = 'angle',
  whole = false,
  fast = false,
  route = 0,
  render = () => {},
  refresh = () => {}
try {
  done = JSON.parse(localStorage.getItem(key)) || {}
} catch {
  $('#save').textContent = 'Nur für diese Sitzung. Speicher nicht verfügbar.'
}
const count = steps.reduce((n, s) => n + s[2].length, 0)
function progress() {
  const n = Object.values(done).filter(Boolean).length
  $('#progress').textContent = n + ' / ' + count + ' erledigt'
  $('progress').value = n / count
  try {
    localStorage.setItem(key, JSON.stringify(done))
  } catch {
    $('#save').textContent = 'Nur für diese Sitzung. Speicher nicht verfügbar.'
  }
}
steps.forEach(([name], i) => menu.add(new Option(String(i + 1).padStart(2, '0') + '   ' + name, i)))
const hardware = [
  'Ziehen zum Drehen · Scrollen zum Zoomen · Teil antippen',
  'P6 · H3,5 · G3,5 · S6 · U3,5 · K4 · L10  /  Maße in mm',
  'Orange · 22 × M3 × 12 von der Panelseite',
  'Orange · M3 × 20 Schienen und M3 × 12 Puffer',
  'Orange Achsen · vier Pi-Löcher und zwei DC-Flanschlöcher',
  'Innenseite oben: USB links · DC rechts',
  'Unter „Verdrahtung“ gibt es Klemmenbilder',
  'Orange · M3 × 30 mit Ø9-Scheiben',
  'Nach dem Verschrauben von einer Ecke aus einziehen',
  'Orange · M3 × 16 und Gewindelasche  /  Gold · Plättchen und Filz',
  'Zwei Schlüssellöcher oben · zwei Puffer unten',
]
function show(i) {
  index = i
  window.scrollTo(0, 0)
  menu.value = i
  whole = false
  fast = false
  route = 0
  const [title, parts, tasks, note] = steps[i]
  $('h1').textContent = title
  $('#parts').textContent = parts
  $('#note').textContent = note
  $('#number').textContent = 'Schritt ' + (i + 1) + ' / ' + steps.length
  $('#checks').replaceChildren(
    ...tasks.map((text, j) => {
      const label = document.createElement('label'),
        box = document.createElement('input'),
        id = i + '-' + j
      box.type = 'checkbox'
      box.checked = !!done[id]
      box.onchange = () => {
        done[id] = box.checked
        progress()
      }
      label.append(box, text)
      return label
    }),
  )
  $('#route').replaceChildren()
  if (i === 6) $('#route').innerHTML = '<a href="#power">Bebilderte Verdrahtung öffnen →</a>'
  if (i === 9)
    ['Klemmen-Detail', 'Alle Klemmen'].forEach((text, j) => {
      const b = document.createElement('button')
      b.textContent = text
      b.onclick = () => {
        route = j
        fast = false
        refresh(true)
      }
      $('#route').append(b)
    })
  $('#prev').disabled = !i
  $('#next').textContent = i === steps.length - 1 ? 'Übersicht ↺' : 'Nächster Schritt →'
  slider.value = [44, 0, 15, 12, 22, 0, 0, 25, 6, 30, 0][i]
  mode = [5, 6].includes(i) ? 'inside' : i === 1 ? 'back' : 'angle'
  $('#pick').textContent = 'Ziehen zum Drehen · Scrollen zum Zoomen · Teil antippen'
  progress()
  refresh(true)
}
menu.onchange = () => show(+menu.value)
$('#next').onclick = () => show((index + 1) % steps.length)
$('#prev').onclick = () => show(index - 1)
$('#reset').onclick = () => {
  if (confirm('Checkliste zurücksetzen?')) {
    done = {}
    show(0)
  }
}
for (const v of ['angle', 'back', 'front', 'inside'])
  $('#' + v).onclick = () => {
    mode = v
    refresh(true)
  }
$('#zoom').onclick = () => refresh(true)
$('#fix').onclick = () => {
  fast = !fast
  refresh()
}
$('#all').onclick = () => {
  whole = !whole
  refresh(true)
}
slider.oninput = () => refresh()
show(0)
function group(n) {
  if (/^plywood/.test(n)) return 1
  if (/^(halo-|pi-pod|inside screw (halo|pod))/.test(n)) return 2
  if (/^(rail-|bumper|inside screw (rail|bumper))/.test(n)) return 3
  if (/^(Pi |Pro Micro|DC socket body)/.test(n)) return 4
  if (/^(buck|WAGO [^wl]|(input fuse 7.5 A|halo fuse 3 A)( (holder|cap|blade|lead))?$)/.test(n)) return 5
  if (/hub75_| power$/.test(n)) return 6
  if (/^(spacer|panel )/.test(n)) return 7
  if (/^halo strip/.test(n)) return 8
  if (/^(frame-clamp|front clamp|aluminium|diffuser)/.test(n)) return 9
  if (/^(wall screw|DC plug)/.test(n)) return 10
  return -1
}
function color(n, g, base) {
  if (base && (g === 4 || g === 5)) return base
  if (/head|shank|washer| tab$/.test(n)) return 0xb9c6cf
  if (/pad|shim/.test(n)) return 0xd7b15a
  if (/^panel /.test(n)) return 0x254338
  if (/DC |hub75| power$/.test(n)) return 0xe9e9d8
  if (/WAGO|fuse/.test(n)) return 0xf68b32
  return [
    0, 0xdbad72, 0x293337, 0x273238, 0x228463, 0x16a076, 0xb7c4c6, 0x303738, 0xffcb67, 0x202c33, 0x94a2ad,
  ][g]
}
async function init() {
  const renderer = new T.WebGLRenderer({ antialias: true, alpha: true })
  renderer.setPixelRatio(Math.min(2, devicePixelRatio))
  const scene = new T.Scene(),
    camera = new T.OrthographicCamera(-1, 1, 1, -1, 0.1, 3500)
  stage.append(renderer.domElement)
  const controls = new OrbitControls(camera, renderer.domElement)
  controls.minZoom = 0.35
  controls.maxZoom = 35
  const light = new T.DirectionalLight(0xfff9ed, 2.4)
  light.position.set(-4, 6, 7)
  const fill = new T.DirectionalLight(0xd0eeff, 1.8)
  fill.position.set(1, -2, -4)
  scene.add(light, fill, new T.HemisphereLight(0xffffff, 0xdfedf1, 1.7))
  const bytes = Uint8Array.from(atob($('#cad').textContent), (c) => c.charCodeAt(0))
  const glb = await new GLTFLoader().parseAsync(bytes.buffer, '')
  const parts = []
  for (const [i, node] of glb.parser.json.nodes.entries()) {
    const name = node.name,
      g = group(name)
    if (g < 0) continue
    const mesh = await glb.parser.getDependency('node', i)
    const geom = mesh.geometry
    geom.computeVertexNormals()
    const c0 = geom.attributes.color
    const base = c0 ? new T.Color().setRGB(c0.getX(0), c0.getY(0), c0.getZ(0), T.SRGBColorSpace) : null
    const mat = new T.MeshStandardMaterial({
      color: color(name, g, base),
      roughness: 0.72,
      side: T.DoubleSide,
    })
    mesh.material = mat
    mesh.name = name
    mesh.userData = { g, base, bolt: /(?<!terminal )screw|head|shank|washer| tab$/.test(name) }
    geom.computeBoundingBox()

    if (geom.attributes.position.count < 16000) {
      const outline = new T.LineSegments(
        new T.EdgesGeometry(geom, 34),
        new T.LineBasicMaterial({ color: 0x122930, transparent: true, opacity: 0.35 }),
      )
      mesh.add(outline)
    }
    scene.add(mesh)
    parts.push(mesh)
  }
  // CAD pilot coordinates from v08.pi_holes() and the socket flange.
  // These markers indicate axes only, not the fasteners' head profiles.
  for (const x of [-134.5, -76.5])
    for (const y of [33.5, 82.5]) marker('M2.5 × 10 · Pi roof pilot', x, y, 49.5, false)
  for (const x of [-71.5, -52.5]) marker('M3 × 20 + nut · DC flange', x, 16.5, 48.5, true)
  function marker(name, x, y, z, side) {
    const geom = new T.CylinderGeometry(1.7, 1.7, 14, 16)
    if (!side) geom.rotateX(Math.PI / 2)
    geom.translate(x, y, z)
    const mesh = new T.Mesh(geom, new T.MeshStandardMaterial())
    mesh.name = name
    mesh.userData = { g: 4, bolt: true, marker: true }
    parts.push(mesh)
    scene.add(mesh)
  }
  const views = { angle: [0.67, -0.68, 1], back: [0, 0, 1], front: [0, 0, -1], inside: [0, 0, -1] }
  let detail = false,
    selected
  render = () => renderer.render(scene, camera)
  function resize() {
    const w = stage.clientWidth,
      h = stage.clientHeight
    const unit = (detail ? 54 : mode === 'angle' ? 730 : 480) / Math.max(1, Math.min(w, h))
    Object.assign(camera, {
      left: (-w * unit) / 2,
      right: (w * unit) / 2,
      top: (h * unit) / 2,
      bottom: (-h * unit) / 2,
    })
    camera.updateProjectionMatrix()
    renderer.setSize(w, h, false)
    render()
  }
  function paint() {
    const spread = +slider.value / 100
    for (const mesh of parts) {
      const { g, bolt, base } = mesh.userData,
        n = mesh.name
      const inside = mode === 'inside'
      let show = whole || !index || g <= index || (index === 6 && g === 7 && /^panel (top|bottom)/.test(n))
      if (inside) show = [1, 4, 5, 6].includes(g) || (fast && bolt)
      if (detail) show = /^front clamp top a |^frame-clamp-shoe 1$|^aluminium|^panel top-left$/.test(n)
      if (mesh.userData.marker && index !== 4 && !fast) show = false
      if (fast && bolt && index && g !== index && ![5, 6, 8, 10].includes(index)) show = false
      mesh.visible = show
      if (!show) continue
      const active = index === g || !index || whole || index === 10
      const mat = mesh.material
      const high = bolt && (fast || g === index)
      mat.color.set(selected === mesh ? 0x00d8cd : high ? 0xff721d : color(n, g, base))
      mat.emissive.set(high ? 0x743500 : 0x000000)
      mat.opacity =
        inside && g === 1
          ? 0.1
          : n === 'diffuser'
            ? 0.35
            : high || (active && !fast)
              ? 1
              : fast
                ? 0.13
                : inside
                  ? 0.85
                  : g === 1
                    ? 0.43
                    : 0.23
      mat.transparent = mat.opacity < 1
      mat.depthWrite = !mat.transparent
      for (const child of mesh.children) child.visible = mat.opacity > 0.4
      let offset = [0, 0, 60, 78, 23, -34, -82, -120, 105, -166, 148][g]
      if (mesh.userData.marker) offset = 23
      if (n.startsWith('spacer')) offset = -60
      if (n.startsWith('panel screw')) offset = 135
      if (n.startsWith('inside screw')) offset = -78
      if (n.startsWith('front clamp') || n.startsWith('frame-clamp')) offset = -90
      if (detail) offset = n.endsWith('tab') ? -12 : bolt ? 22 : n.includes('shoe') ? 8 : 0
      mesh.position.z = inside || index === 6 ? 0 : offset * spread
    }

    render()
  }
  refresh = (fit = false) => {
    detail = index === 9 && !route && !whole && mode !== 'inside'
    selected = null
    $('#pick').textContent = hardware[index]
    for (const v in views) $('#' + v).classList.toggle('on', mode === v)
    $('#all').classList.toggle('on', whole)
    $('#fix').classList.toggle('on', fast)
    slider.disabled = mode === 'inside' || index === 6
    Array.from($('#route').children).forEach((b, j) => b.classList.toggle('on', j === route))
    if (fit) {
      controls.target.set(...(detail ? [-96, 197, 14] : [0, 0, 20]))
      camera.position
        .copy(controls.target)
        .add(
          new T.Vector3(...(detail && mode === 'angle' ? [0.8, -1, 1.1] : views[mode])).multiplyScalar(750),
        )
      camera.zoom = 1
      controls.update()
    }
    paint()
    resize()
  }
  controls.addEventListener('change', render)
  new ResizeObserver(resize).observe(stage)
  slider.oninput = paint
  const ray = new T.Raycaster()
  let down
  renderer.domElement.onpointerdown = (e) => {
    down = [e.clientX, e.clientY]
  }
  renderer.domElement.onpointerup = (e) => {
    if (!down || Math.hypot(e.clientX - down[0], e.clientY - down[1]) > 5) return
    const r = renderer.domElement.getBoundingClientRect()
    ray.setFromCamera(
      new T.Vector2(((e.clientX - r.left) * 2) / r.width - 1, 1 - ((e.clientY - r.top) * 2) / r.height),
      camera,
    )
    const hits = ray.intersectObjects(
      parts.filter((m) => m.visible),
      false,
    )
    selected = (hits.find((h) => h.object.material.opacity > 0.5) || hits[0])?.object
    $('#pick').textContent = selected?.name || 'Ziehen zum Drehen · Scrollen zum Zoomen · Teil antippen'
    paint()
  }
  refresh(true)
}
let loaded = false
function view() {
  const cad = location.hash === '#model'
  $('#cadview').hidden = !cad
  $('#book').hidden = cad
  $('#switch').textContent = cad ? '← Zur Anleitung' : '3D-Modell'
  if (cad) {
    window.scrollTo(0, 0)
    if (!loaded) {
      loaded = true
      init().catch((e) => {
        console.error(e)
        $('#warning').hidden = false
      })
    } else refresh(true)
  } else document.getElementById(location.hash.slice(1))?.scrollIntoView()
}
$('#switch').onclick = () => {
  location.hash = location.hash === '#model' ? 'start' : 'model'
}
window.addEventListener('hashchange', view)
view()
