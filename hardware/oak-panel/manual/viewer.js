import * as T from 'three'
import { OrbitControls } from 'three/examples/jsm/controls/OrbitControls.js'
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js'

const $ = (s) => document.querySelector(s)
const steps = [
  [
    'Prepare the bench',
    'Four replacement 64 × 64 P3 panels · 383 mm back · eight clamps',
    [
      'Check the four panel inserts against the 174 × 158 mm pattern. Keep all four modules upright.',
      'Set aside 20 tubes, ten shoes, 32 thin and 16 thick shims including the extra print.',
      'Before leaving home, transfer both wall screw centres to a paper strip. Bring it to the workshop.',
    ],
    'Select any part to identify it. The exploded view separates layers along the depth axis.',
  ],
  [
    'Drill the plywood',
    '383 × 383 × 6 mm poplar · A3 sheets A1 + B1',
    [
      'Print at actual size. Verify both 100 mm gauges within ±0.3 mm. Join the 10 mm overlap against light.',
      'Wall side up, top away. Strap panels face down on cloth, close seams and check template. Match all 16 P marks to the inserts.',
      'Pilot Ø2 mm. Drill the 90 labelled positions to the table sizes. Drill G before cutting the 133 × 62 mm window. Start its corners with Ø8 mm.',
    ],
    'Before drilling, dry-fit the wired HAT in the paper window and mark two holes per fuse holder with both faces clear. Never drill with electronics installed.',
  ],
  [
    'Fit channels & pod',
    '16 + 6 × M3 × 12 · drive from the panel side',
    [
      'Match TA/TB to top and bottom, SA/SB to the sides. Keep the corner slots outside.',
      'Look through all eight washer openings. Each must expose a panel screw hole.',
      'Dry-fit the pod over the window. Keep access for the socket and the Pi. Remove it again to populate if needed.',
    ],
    'Select Fasteners to isolate the screw positions. Front view shows the screw heads.',
  ],
  [
    'Align the wall rails',
    '6 × M3 × 20 with M4 wide washers · 2 × M3 × 12 for bumpers',
    [
      'Fit both keyhole rails loosely. Align the slots to the paper strip, then tighten.',
      'Install both lower bumpers. Check that the rear faces sit flat.',
      'Try the empty back on a test board over padding. Replicate the measured heads and 10 mm gap to the cone base.',
    ],
    'Check both entries and slot engagement before loading. This geometry does not establish wall capacity.',
  ],
  [
    'Populate the pod',
    '4 × M2.5 × 10 for Pi · 2 × M3 × 16 for socket',
    [
      'With the brick disconnected, prepare and insulate the four socket leads individually. Verify the mated contact map before joining pairs.',
      'Open socket flange holes to Ø3.5 mm off the assembly. Insert the socket facing down toward the bottom edge.',
      'Fasten the Pi upside down to the roof. Fit and retain the HAT. Secure the Pro Micro alongside.',
    ],
    'The Pi, HAT, socket and controller are clearance envelopes. Confirm header orientation on the physical boards.',
  ],
  [
    'Position the converters',
    '5 boards · 2 mm foam tape · two ties per board',
    [
      'In rear view the upper-right stack runs from top to bottom as Pi/halo, upper-left panel, upper-right panel. Each lower board feeds its own quadrant.',
      'Orient VIN toward the left in rear view. Leave 20 mm at both ends. Dry-fit both fuse holders and check cap access.',
      'Use the fuse holes marked and drilled at the dry fit. Secure the boards and WAGOs while the back is open.',
    ],
    'Close and tug-test every lever before lowering the plywood. Inside view mirrors the wall view.',
  ],
  [
    'Route power & signals',
    'One harness at a time · disconnect power for all changes',
    [
      'Trace positive and return separately. Fuse the positive input at 7.5 A and the halo positive at 3 A. Keep all five positive outputs separate.',
      'Connect HAT outputs to the two left IN headers. Follow the keyed plugs and pin 1 markings. Each left OUT goes to the adjacent right IN.',
      'GPIO14 TX → 730 Ω → RXI. Pin 6 → 330 Ω → strip DIN. Verify common ground. Hold RAW until its input range is verified. Disconnect before USB.',
      'Check branch protection and voltages unloaded. Secure HAT and cables. Test Pi, all panel rails, ribbons and halo with the back supported open.',
    ],
    'Test progressively with the back supported and open. See Wiring before connecting loads.',
  ],
  [
    'Close the back',
    '16 × M3 × 30 · 16 × Ø9 washers · 16 spacer tubes',
    [
      'Strap panels face down on a clean cloth. Confirm seams are closed and cables are clear.',
      'Pass screws with washers from the rear, eight through the halo openings. Thread each tube pilot bore toward wood until 1–2 mm of screw protrudes.',
      'Lower the back. Start every thread loosely. Check wires, tighten diagonally and remove strap. Test before fitting clamps.',
    ],
    'Each washer bears directly on the wood. Four tubes are spares.',
  ],
  [
    'Feed the halo',
    '4 × 10 pixels · 30 LEDs/m · 1000 µF at input',
    [
      'Test-slide a strip through both halves before soldering. Feed from a corner after the panel screws are in.',
      'Start at the upper left in rear view. Follow DIN → DOUT around the perimeter and insulate each corner.',
      'Check capacitor polarity and secure the leads clear of screw heads. Set LED count, start and direction in Halo setup.',
    ],
    'The CAD shows the strip sleeve. Check the direction arrows on your strip before cutting.',
  ],
  [
    'Fit the frame clamps',
    '8 × M3 × 16 pan head · Ø6 max · PH1 · 1 mm felt',
    [
      'Make ten (8 + 2 spare) 10 × 7 × 2 mm steel tabs. Centre the Ø2.5 mm pilot across the 10 mm width, 2.6 mm from the inner end. Tap M3 and deburr.',
      'Frame face down, satin diffuser face down. Fit display. Measure rim protrusion d at each shoe. Start with d + 0.2 mm under the heel. At d = 1 mm use 3 × 0.4 mm.',
      'Dry-fit with felt. Tab inner end toward panel, screw tip flush. Slide shoe under plywood, lower, move screw outward 3 mm and seat its head.',
      'Snug gently. Verify free release and refit at all eight positions before bonding shims, open ends outward.',
    ],
    'Use the detail view to inspect one clamp. The exploded spacing is illustrative. Use hard sheet stock for intermediate shim sizes.',
  ],
  [
    'Check & hang',
    'Test board first · measured lift 13–14 mm',
    [
      'Verify supplies before driving HUB75. Start dim. Confirm all rows, halo direction and Wi-Fi. Monitor voltage and temperature through closed-back testing.',
      'Check the frame, both rails and the anchorage with the actual load supported. Stop if anything flexes or slips.',
      'With mains disconnected, insert the DC plug and route the lead to the lower-left gap. Lift 13–14 mm, engage both heads and lower. Verify seating before releasing.',
    ],
    'Keep the assembly supported until the physical mount is verified. For service, disconnect power and reverse the lift.',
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
  $('#save').textContent = 'Session only. Storage unavailable.'
}
const count = steps.reduce((n, s) => n + s[2].length, 0)
function progress() {
  const n = Object.values(done).filter(Boolean).length
  $('#progress').textContent = n + ' / ' + count + ' checked'
  $('progress').value = n / count
  try {
    localStorage.setItem(key, JSON.stringify(done))
  } catch {
    $('#save').textContent = 'Session only. Storage unavailable.'
  }
}
steps.forEach(([name], i) => menu.add(new Option(String(i + 1).padStart(2, '0') + '   ' + name, i)))
const hardware = [
  'Drag to orbit · scroll to zoom · select a part',
  'P6 · H3.5 · G3.5 · S6 · U3.5 · K4 · L10  /  dimensions in mm',
  'Orange · 22 × M3 × 12 from the panel side',
  'Orange · M3 × 20 rails and M3 × 12 bumpers',
  'Orange axes · four Pi pilots and two DC flange pilots',
  'Inside up: USB left · DC right',
  'Open Wiring for illustrated terminal maps',
  'Orange · M3 × 30 with Ø9 washers',
  'Feed from a corner after the screws are seated',
  'Orange · M3 × 16 and tapped tab  /  gold · shim and pad',
  'Two keyholes above · two bumpers below',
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
  $('#number').textContent = 'Step ' + (i + 1) + ' / ' + steps.length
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
  if (i === 6) $('#route').innerHTML = '<a href="#power">Open illustrated wiring →</a>'
  if (i === 9)
    ['Clamp detail', 'All clamps'].forEach((text, j) => {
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
  $('#next').textContent = i === steps.length - 1 ? 'Overview ↺' : 'Next step →'
  slider.value = [44, 0, 15, 12, 22, 0, 0, 25, 6, 30, 0][i]
  mode = [5, 6].includes(i) ? 'inside' : i === 1 ? 'back' : 'angle'
  $('#pick').textContent = 'Drag to orbit · scroll to zoom · select a part'
  progress()
  refresh(true)
}
menu.onchange = () => show(+menu.value)
$('#next').onclick = () => show((index + 1) % steps.length)
$('#prev').onclick = () => show(index - 1)
$('#reset').onclick = () => {
  if (confirm('Clear the workshop checklist?')) {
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
  if (/^(buck|WAGO [^wl]|input fuse 7.5 A$|halo fuse 3 A$)/.test(n)) return 5
  if (/hub75_| power$/.test(n)) return 6
  if (/^(spacer|panel )/.test(n)) return 7
  if (/^halo strip/.test(n)) return 8
  if (/^(frame-clamp|front clamp|aluminium|diffuser)/.test(n)) return 9
  if (/^(wall screw|DC plug)/.test(n)) return 10
  return -1
}
function color(n, g) {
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
    const mat = new T.MeshStandardMaterial({ color: color(name, g), roughness: 0.72, side: T.DoubleSide })
    mesh.material = mat
    mesh.name = name
    mesh.userData = { g, bolt: /screw|head|shank|washer| tab$/.test(name) }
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
  for (const x of [-54.5, -35.5]) marker('M3 × 16 · DC flange pilot', x, 16.5, 48.5, true)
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
      const { g, bolt } = mesh.userData,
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
      mat.color.set(selected === mesh ? 0x00d8cd : high ? 0xff721d : color(n, g))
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
    $('#pick').textContent = selected?.name || 'Drag to orbit · scroll to zoom · select a part'
    paint()
  }
  refresh(true)
}
let loaded = false
function view() {
  const cad = location.hash === '#model'
  $('#cadview').hidden = !cad
  $('#book').hidden = cad
  $('#switch').textContent = cad ? 'Pictures' : '3D + checks'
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
