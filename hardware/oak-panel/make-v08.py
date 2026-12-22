#!/usr/bin/env python3
"""Build, check and export the v0.8 plywood rear (v08.py): STL/STEP per printed part, one 3MF per
print job, STEP for the plywood, a coloured assembly STEP and GLB, and a validation manifest.

Checks: every printed part one valid solid and a watertight mesh that fits the Prusa MK3S bed
(250 x 210 mm, 5 mm margin); no two parts, envelopes or cable zones overlap (panels, panel plugs,
boards, Pi, Pro Micro, WAGOs, fuse, DC socket and plug, halo strip, screws, wall, wire bend room,
paths between the quadrants); screw engagement and pilot depth; hanging on the wall screws;
clearances to the panels and the wall; HUB75 ribbon distances from the Pi.
"""

import argparse
import hashlib
import math
import json
from itertools import combinations
from pathlib import Path

import cadquery as cq
import numpy as np
import trimesh
from trimesh.exchange.threemf import export_3MF

import electronics_plates as ep
import v07
import v08
import electronics_models as em

ROOT = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--output", type=Path, default=ROOT / "exports" / "v08")
args = parser.parse_args()
out = args.output.resolve()
out.mkdir(parents=True, exist_ok=True)
for old in out.glob("*"):
    if old.is_file():
        old.unlink()
BED, MARGIN = (250.0, 210.0), 5.0
Q = v08.QUADRANTS


def at(shape, sx, sy, z=0.0):
    cx, cy = v07.quadrant_centre(sx, sy)
    return shape.translate((cx, cy, z))


def flip(shape, z_face):
    return shape.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, z_face))


# --- Printed parts: asm (placed shapes), print (bed orientation), qty -----------------------
parts = {}
tube = v08.build_tube()
N_TUBES = 20  # 16 installed + 4 spares
parts["spacer-tube"] = dict(asm=[tube.translate((x, y, v08.Z_INSERT)) for x, y in v08.inserts()], print=tube, qty=N_TUBES)
pod = v08.build_pod()
parts["pi-pod"] = dict(asm=[pod], print=flip(pod, v08.POD_TOP), qty=1)
for bore in v08.halo_variants():
    shape = v08.build_halo_piece(bore)
    kind = "side" if bore[1] > 180 else "topbottom"
    for mir in (False, True):  # each edge has one piece and its mirror image; a mirror cannot be printed by turning
        piece = v08.label_halo(shape.mirror("YZ") if mir else shape, ("S" if kind == "side" else "T") + ("B" if mir else "A"),
                               -1 if mir else 1)
        placed = [v08._to_edge(piece, rot, False) for _, b, rot, m in v08.halo_layout() if b == bore and m == mir]
        printed = piece
        bb = printed.val().BoundingBox()
        parts[f"halo-{kind}-{'b' if mir else 'a'}"] = dict(asm=placed, print=printed.translate((-bb.xmin, 0, -v08.Z_PLY)),
                                                          qty=len(placed))
for sx, n in ((-1, "rail-left"), (1, "rail-right")):
    r = v08.build_rail(sx)
    # printed wall side down: the lip then grows from the bed instead of overhanging 14 mm
    parts[n] = dict(asm=[at(r, sx, 1)], print=flip(r, v08.rail_z()[1]), qty=1)
bumpers = [v08.build_bumper(x, y) for x, y in v08.BUMPERS]
b0 = bumpers[0].val().BoundingBox()
parts["bumper"] = dict(asm=bumpers, print=bumpers[0].translate((-b0.center.x, -b0.center.y, -v08.Z_PLY)), qty=2)
shoe = v08.build_clamp_shoe()
base_shims = 16
extra_thin = 16
thin, thick = v08.CLAMP_SHIMS
for t in v08.CLAMP_SHIMS:
    qty = base_shims + (extra_thin if t == thin else 0)
    parts[f"clamp-shim-{t}"] = dict(asm=[], print=v08.clamp_shim(t), qty=qty)
# printed back face down: plate on the bed, cheeks and foot grow up; only the head recess roof bridges
parts["frame-clamp-shoe"] = dict(asm=[v08.place_clamp(shoe, a, x) for _, a, x in v08.clamp_layout()],
                                 print=flip(shoe, v08.CLAMP_Z["top"]), qty=10)

# --- Wood ------------------------------------------------------------------------------------
wood = {"plywood-back": v08.build_ply()}

# --- Envelopes, cable room, screws -----------------------------------------------------------
refs = []  # (name, kind, shape)
for q in Q:
    h = v07.HALF
    refs.append((f"panel {v08.QNAME[q]}", "panel", at(v07.box(-h, h, -h, h, 0, v08.Z_INSERT), *q)))
refs += [(n, "plug", s) for n, s in v08.panel_connector_envelopes()]
refs += v08.component_envelopes()
refs += v08.pod_envelopes()
refs += v08.cable_zones()
sx, sz, y0 = v08.DC_SOCKET_X, v08.DC_SOCKET_Z, v08.POD["y0"]
refs += v08.dc_socket_envelopes()
pd, pl = v08.DC_PLUG
refs.append(("DC plug (envelope)", "plug-dc", v07.cyl_y(sx, sz, pd, y0 - pl, y0)))
strip = v08.halo_strip_envelope()
for name, _, rot, mir in v08.halo_layout():
    refs.append((f"halo strip {name}", "strip", v08._to_edge(strip, rot, mir)))
refs += [(n, "steel", s) for n, s in v08.wall_screws()]
refs += [(n, "steel", s) for n, s in v08.screw_shapes()]
refs += [(f"vent {x:.0f},{y:.0f}", "vent", v07.cyl(x, y, v08.VENT_D, v08.Z_CEIL - 1.0, v08.Z_PLY + 1.0))
         for x, y in v08.vent_holes()]
# halo feed: from the pod's +Y exit up between the left halo piece and rail-left to the top-left corner gap
refs.append(("halo feed lane", "corridor", v07.box(v08.HALO_EXIT[0] - 4.0, v08.HALO_EXIT[0] + 6.0, v08.POD["y1"],
                                                  v08.HALO_SPAN[1] + 1.0, v08.Z_PLY, v08.Z_PLY + 6.0)))
refs.append(("aluminium frame", "frame", v08.build_frame()))
refs.append(("diffuser", "diffuser", v08.build_diffuser()))
for name, a, x in v08.clamp_layout():
    for part, shape in v08.clamp_hardware():
        refs.append((f"front clamp {name} {part}", "pad" if part in ("pad", "heel shim") else "steel", v08.place_clamp(shape, a, x)))
refs.append(("wall", "wall", v07.box(-300, 300, -300, 300, v08.Z_WALL, v08.Z_WALL + 5)))

# --- Interference ----------------------------------------------------------------------------
solids = []
for n, p in parts.items():
    solids += [(f"{n}#{i}", "print", s.val()) for i, s in enumerate(p["asm"])]
solids += [(n, "ply", s.val()) for n, s in wood.items()]
solids += [(n, k, s.val()) for n, k, s in refs]

# Kinds that may share space: wires run through each other's room and into the plugs; the WAGO
# levers only open while the plywood is off the panels.
ALLOWED_KINDS = {frozenset(p) for p in [("zone",), ("zone", "corridor"), ("corridor",), ("corridor", "plug"),
                                        ("lever", "panel"), ("lever", "plug"), ("lever", "corridor"), ("lever", "zone"),
                                        ("vent", "zone"), ("vent", "corridor"), ("vent", "plug"), ("vent", "lever")]}
ALLOWED_NAMES = [("spacer-tube", "shank"),  # the tube's end pilot threads onto the panel screw
                 ("Pi 3B", "Pi HAT"),  # plugged together; the sockets reach beside the Ethernet jack
                 ("DC plug", "DC socket"), ("wall screw shank", "wall"), ("wall screw head", "wall screw shank")]


def overlap(a, b):
    ba, bb = a.BoundingBox(), b.BoundingBox()
    if ba.xmax <= bb.xmin or bb.xmax <= ba.xmin or ba.ymax <= bb.ymin or bb.ymax <= ba.ymin \
            or ba.zmax <= bb.zmin or bb.zmax <= ba.zmin:
        return 0.0
    return a.intersect(b).Volume()


clashes = []
for (na, ka, a), (nb, kb, b) in combinations(solids, 2):
    if frozenset((ka, kb)) in ALLOWED_KINDS:
        continue
    if any((x in na and y in nb) or (x in nb and y in na) for x, y in ALLOWED_NAMES):
        continue
    # a screw's own parts touch each other
    if ka == kb == "steel" and na.rsplit(" ", 1)[0] == nb.rsplit(" ", 1)[0]:
        continue
    v = overlap(a, b)
    if v > 1e-2:
        clashes.append((na, nb, round(v, 2)))
assert not clashes, "\n".join(map(str, clashes))

# --- Front clamps: shoe with the tab retracted slid in between the frame back and the plywood,
# lowered, then the screw pushed out along its slot (tab under the hanging edge) and tightened.
# Frame tolerance: the hanging edge may sit FRAME_TOL off its measured place in u and in z.
FRAME_TOL = 1.0
loose = [s for p, s in v08.clamp_hardware(False) if p != "pad"]
low = min(sh.val().BoundingBox().zmin for sh in [shoe] + loose)
hover = v08.FRAME["z_back"] + 0.5 - low
others = [(n, s) for n, k, s in solids if not n.startswith(("frame-clamp-shoe", "front clamp"))]


def clamp_clear(shapes, ang, x, dz, what, du=0.0):
    for sh in shapes:
        moved = v08.place_clamp(sh.translate((0, du, 0)), ang, x, dz).val()
        for n, o in others:
            v = overlap(moved, o)
            assert v < 1e-2, ("clamp path", what, round(float(dz), 1), n, v)


travel = v08.CLAMP_SCREW_U[1] - v08.CLAMP_SCREW_U[0]
for name, ang, x in v08.clamp_layout():
    for du in (6.0, 3.0, 0.0):  # sliding in from outside at hover height
        clamp_clear([shoe] + loose, ang, x, hover, name + " in", du)
    for dz in np.arange(0.0, hover, 1.0):
        clamp_clear([shoe] + loose, ang, x, dz, name)
    for f in (0.25, 0.5, 0.75, 1.0):  # sliding the screw out with the tab still low
        clamp_clear(loose, ang, x, 0.0, name + " slide", f * travel)
# the frame at its tolerance extremes: hanging edge FRAME_TOL inward and lower; shoe and loose tab must pass
inner = v08._ring(v08.FRAME["ridge"] - FRAME_TOL, v08.FRAME["ridge"] + v08.FRAME["edge_t"] - FRAME_TOL,
                  v08.FRAME["z_hang"] - FRAME_TOL, v08.FRAME["z_back"]).val()
for name, ang, x in v08.clamp_layout()[:1]:
    for sh in [shoe] + loose:
        assert overlap(v08.place_clamp(sh, ang, x).val(), inner) < 1e-3, ("frame tolerance", name)
tu0, tu1 = v08.clamp_tab_u(True)
assert tu1 - (v08.FRAME["ridge"] + v08.FRAME["edge_t"]) >= FRAME_TOL - 0.05  # tab still under the edge 1 mm further out
assert v08.CLAMP_SCREW_U[1] + 1.5 <= v08.FRAME["ridge"] - FRAME_TOL + 0.05  # engaged shank clear 1 mm further in
assert v08.clamp_tab_u(False)[1] <= v08.FRAME["ridge"] - FRAME_TOL - 0.2
tip_eng = v08.CLAMP_Z["seat"] - v08.CLAMP_SCREW[0]
assert v08.FRAME["z_hang"] - FRAME_TOL - v08.CLAMP_TAB[2] >= tip_eng and tip_eng >= 1.5  # thread held, tip off the diffuser
assert v08.CLAMP_Z["top"] - v08.CLAMP_SCREW[0] + v08.CLAMP_TAB[2] <= v08.FRAME["z_hang"] - FRAME_TOL - 0.3  # loose tab slides under
assert v08.CLAMP_Z["plate"] - v08.FRAME["z_back"] >= FRAME_TOL + 1.5
assert v08.CLAMP_IN - (v08.PITCH / 2 + v07.HALF) >= 0.3
# Reserve an equal share for every shoe. Never count the same parts eight times.
clamp_count = len(v08.clamp_layout())
available = [parts[f"clamp-shim-{t}"]["qty"] // clamp_count for t in (thin, thick)]
stacks = {round(a * thin + b * thick, 2): (a, b)
          for a in range(available[0] + 1) for b in range(available[1] + 1)}
nominal = v08.CLAMP_SHIM_NOMINAL
assert nominal in stacks, (nominal, stacks)
# Report missing stacks at the three design points. Intermediate measurements
# may need sheet stock. Never round up into the tab's travel.
sheet_required = []
for dz in (-FRAME_TOL, 0.0, FRAME_TOL):
    target = round(nominal + dz, 2)
    if target not in stacks:
        sheet_required.append(target)
    heel_z = v08.FRAME["z_hang"] + v08.CLAMP_HEEL - target
    assert math.isclose(heel_z - (v08.FRAME["z_hang"] - dz), v08.CLAMP_HEEL_GAP)
    assert v08.CLAMP_Z["top"] - v08.CLAMP_SCREW[0] + v08.CLAMP_TAB[2] <= heel_z - 0.3

# --- Inside screws: each lands in a printed pilot deep enough, with material around it ---------
printed = [(n, s) for n, k, s in solids if k == "print"]
pilot_report = {}
for name, x, y, length, _ in v08.inside_screws():
    tip = v08.Z_PLY + length - v08.PLY_T
    hosts = [n for n, s in printed if s.isInside(cq.Vector(x + 2.6, y, v08.Z_PLY + 1.0))]
    assert len(hosts) == 1, (name, hosts)
    host = dict(printed)[hosts[0]]
    assert not host.isInside(cq.Vector(x, y, tip - 0.3)), (name, "pilot too short")
    for ang in range(0, 360, 45):
        a = np.radians(ang)
        assert host.isInside(cq.Vector(x + 2.4 * np.cos(a), y + 2.4 * np.sin(a), tip - 0.3)), (name, ang, "wall")
    pilot_report[name] = hosts[0].split("#")[0]

checks = v08.screw_checks()
for what, (tip, grip) in checks.items():
    if what.startswith("panel"):
        assert 3.5 <= grip <= 5.0, (what, grip)
    else:
        assert grip >= 6.0, (what, grip)

# --- Hanging: keyhole rails on the two wall screws (#171) -----------------------------------
ws = v08.WS
screw_y = v08.wall_screw_y()
head_front = v08.Z_WALL - ws["head_gap"] - ws["head_t"]
assert head_front - v08.Z_PLY >= 3.0, head_front  # head clears the plywood
rail_back = v08.rail_z()[1]
assert v08.Z_WALL - rail_back >= 5.0
top, entry = v08.keyhole_y()
sideways = (-1.0, 1.0)  # screw spacing tolerance
lift_off = v08.KH_DROP - (v08.KH_ENTRY - ws["head_d"]) / 2 - max(sideways)  # least lift that frees a head
assert lift_off >= 8.0, lift_off
for sx, rn in ((-1, "rail-left"), (1, "rail-right")):
    rail = parts[rn]["asm"][0].val()
    for shift in sideways:
        for n, scr in v08.wall_screws(shift, 1.0):  # hanging (off-centre shanks settle up to 1 mm lower)
            if n.split()[-1] == str(sx):
                assert rail.intersect(scr.val()).Volume() < 1e-3, (rn, shift, n)
        heads = [s.val() for n, s in v08.wall_screws(shift) if "head" in n and n.split()[-1] == str(sx)]
        # pulled 2 mm away from the wall at any lift short of lift_off, the plate catches the head
        for lift in np.arange(0.0, lift_off, 1.0):
            moved = rail.translate(cq.Vector(0, lift, -2.0))
            assert moved.intersect(heads[0]).Volume() > 1e-3, (rn, shift, lift)
        # at the entry the whole head passes the plate
        disc = v08.cyl(sx * ws["spacing"] / 2 + shift, v08.PITCH / 2 + entry, ws["head_d"], *v08.rail_z()).val()
        assert rail.intersect(disc).Volume() < 1e-3, (rn, shift, "entry")

# --- Clearances ------------------------------------------------------------------------------
by_kind = {}
for n, k, s in refs:
    by_kind.setdefault(k, []).append((n, s.val().BoundingBox()))
under_ply = {n: [round(b.zmin, 2), round(b.zmax, 2)] for k in ("board", "wago", "fuse") for n, b in by_kind[k]}
for n, (z0, z1) in under_ply.items():
    assert z1 <= v08.Z_CEIL + 1e-6 and z0 >= v08.Z_INSERT + 3.0, (n, z0, z1)
pod_low = {n: round(b.zmin, 2) for k in ("pi", "hat", "pro_micro") for n, b in by_kind[k]}
for n, z in pod_low.items():
    assert z >= v08.Z_INSERT + 5.0, (n, z)
behind = {n: round(s.BoundingBox().zmax, 2) for n, k, s in solids if n.startswith(("pi-pod", "halo-", "DC plug", "rail-"))}
for n, z in behind.items():
    assert v08.Z_WALL - z >= 1.5, (n, z)
corner_gap = 2 * (v08.E - v08.HALO_SPAN[1])
# a 3 mm cylinder head (DIN 912) also fits under the strip, so either M3 x 30 head type works
strip_piece = v08.halo_strip_envelope()
for _, (a, u), _, _ in v08.halo_layout():
    din912 = v08.cyl(a, u, 5.5, v08.Z_PLY + v08.WASHER[1], v08.Z_PLY + v08.WASHER[1] + 3.0 + 0.5)
    assert strip_piece.intersect(din912).val().Volume() < 1e-3, ("DIN 912 head + 0.5 reaches the strip", a, u)
# every halo piece carries exactly one panel screw, on a washer straight on the plywood
assert len(v08.halo_bores()) == 8 and sum(1 for n, *_ in v08.panel_screws() if "through halo" in n) == 8

# HUB75 ribbons: straight-line distance from the HAT's sockets to each chain input, + 30 mm
# for the fold down to the plug. The real path is longer; the owner plans 30 cm ribbons.
px0, px1, py0, _ = v08.HAT_SOCKETS
pc = np.array([(px0 + px1) / 2, py0])
ribbon = {}
for q in [(-1, 1), (-1, -1)]:
    cx, cy = v07.quadrant_centre(*q)
    x0, x1, y0_, y1_ = ep.PANEL_CONNECTORS["hub75_in"]
    ribbon[v08.QNAME[q]] = round(float(np.linalg.norm(np.array([cx + (x0 + x1) / 2, cy + (y0_ + y1_) / 2]) - pc)) + 30.0)

# --- Probes ----------------------------------------------------------------------------------
hp = parts["halo-topbottom-a"]["asm"][0].val()
u, z = v08._halo_map(0, v08.HALO["floor"] + 1.0)
assert not hp.isInside((100.0, u, z))  # cavity
u, z = v08._halo_map(0, v08.HALO_D - 0.3)
assert not hp.isInside((100.0, u, z))  # opening
u, z = v08._halo_map(v08.HALO["inner_w"] / 2 - 0.3, v08.HALO_D - 0.5)
assert hp.isInside((100.0, u, z))  # lip
assert hp.isInside((100.0, v08.E - 0.5, v08.Z_PLY + 5.0))  # vertical outer wall
podv = pod.val()
assert not podv.isInside((v08.DC_SOCKET_X, v08.POD["y0"] + 5.0, v08.DC_SOCKET_Z))  # socket bore
ply = wood["plywood-back"].val()
wx0, wx1, wy0, wy1 = v08.pod_window()
assert not ply.isInside(((wx0 + wx1) / 2, (wy0 + wy1) / 2, v08.Z_CEIL + 3))

# --- Export ----------------------------------------------------------------------------------
E = v08.E
holes = [{"what": w, "d": d, "from_left": round(x + E, 1), "from_bottom": round(y + E, 1)} for x, y, w, d in v08.ply_holes()]
holes.sort(key=lambda h: (h["what"], h["from_bottom"], h["from_left"]))
manifest = {
    "design": "led-matrix v0.8 plywood rear with Pi pod and front frame clamps",
    "basis": "panel inserts 174 x 158 (trial kit v6, #170); Hailege H-1-1543 listing (B07XFMMY1F); #171 wall screws",
    "estimates_to_confirm": v08.ESTIMATES,
    "stack_mm_from_led_tips": {
        "insert_face": v08.Z_INSERT, "plywood_inner": v08.Z_CEIL, "plywood_rear": v08.Z_PLY,
        "pod_back": v08.POD_TOP, "halo_shield_top": round(max(z for n, z in behind.items() if n.startswith("halo-")), 2),
        "wall": v08.Z_WALL,
    },
    "hanging": {"wall_screws": "existing pair, ~260 mm apart, heads set 10 mm off the wall (#171)",
                "keyhole": {"slot_mm": v08.KH_SLOT, "entry_mm": v08.KH_ENTRY, "drop_mm": v08.KH_DROP},
                "lift_to_unhook_mm": round(lift_off, 1),
                "sideways_tolerance_mm": list(sideways), "screw_height_above_centre_mm": round(screw_y, 1)},
    "under_plywood_z": under_ply,
    "pod_lowest_z": pod_low,
    "halo_corner_gap_mm": round(corner_gap, 1),
    "vents": {"rows_y": list(v08.VENT_ROWS), "count": len(v08.vent_holes()), "d": v08.VENT_D},
    "screws": {k: {"tip_z": round(t, 2), "engagement": round(g, 2)} for k, (t, g) in checks.items()},
    "inside_screw_hosts": pilot_report,
    "hub75_ribbon_estimate_mm": ribbon,
    "front_clamps": {"count": clamp_count, "nominal_stack_mm": nominal,
                     "thin_per_clamp": stacks[nominal][0], "thick_per_clamp": stacks[nominal][1],
                     "test_points_requiring_sheet_mm": sheet_required, "along_edge_mm": v08.CLAMP_AT, "hover_lift_mm": round(hover, 1),
                     "steel_tab_mm": list(v08.CLAMP_TAB), "tab_hole_from_inner_end_mm": v08.CLAMP_TAB_HOLE,
                     "screw": "M3 x 16 pan head", "screw_u_mm": list(v08.CLAMP_SCREW_U), "pad_mm": v08.CLAMP_PAD,
                     "frame_tolerance_checked_mm": FRAME_TOL,
                        "frame": v08.FRAME, "diffuser_mm": list(v08.DIFFUSER)},
    "plywood": {"size_mm": [round(2 * E, 1), round(2 * E, 1), v08.PLY_T],
                "window_mm": {"from_left": [round(wx0 + E, 1), round(wx1 + E, 1)],
                              "from_bottom": [round(wy0 + E, 1), round(wy1 + E, 1)]},
                "view": "rear (from the wall): display face down, top edge away from you",
                "holes": holes},
    "parts": {},
    "jobs": {},
}
meshes = {}
for name, p in parts.items():
    shape = p["print"]
    b = shape.val().BoundingBox()
    shape = shape.translate((-b.xmin, -b.ymin, -b.zmin))
    assert len(shape.solids().vals()) == 1 and shape.val().isValid(), name
    stl, step = out / f"{name}.stl", out / f"{name}.step"
    cq.exporters.export(shape, str(stl), tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(shape, str(step))
    mesh = trimesh.load(stl, force="mesh")
    assert mesh.is_watertight and mesh.body_count == 1, name
    meshes[name] = mesh
    bb = mesh.extents
    assert bb[0] + 2 * MARGIN <= BED[0] and bb[1] + 2 * MARGIN <= BED[1] and bb[2] <= 210, (name, bb)
    manifest["parts"][name] = {"quantity": p["qty"], "size_mm": [round(float(v), 1) for v in bb],
                               "volume_cm3": round(shape.val().Volume() / 1000, 1),
                               "stl_sha256": hashlib.sha256(stl.read_bytes()).hexdigest()}


def layout(job, items):
    scene = trimesh.Scene()
    boxes = []
    for i, (name, (x, y), *turn) in enumerate(items):
        m = meshes[name]
        if turn:  # quarter turn about Z, back to the origin
            m = m.copy()
            m.apply_transform(trimesh.transformations.rotation_matrix(math.pi / 2, [0, 0, 1]))
            m.apply_translation(-m.bounds[0])
        scene.add_geometry(m, geom_name=f"{name}@{i}", transform=trimesh.transformations.translation_matrix([x, y, 0]))
        boxes.append((name, x, y, x + m.extents[0], y + m.extents[1]))
    for n, x0, y0, x1, y1 in boxes:
        assert x0 >= MARGIN and y0 >= MARGIN and x1 <= BED[0] - MARGIN and y1 <= BED[1] - MARGIN, (job, n, x1, y1)
    for (na, *a), (nb, *b) in combinations(boxes, 2):
        assert max(b[0] - a[2], a[0] - b[2], b[1] - a[3], a[1] - b[3]) >= 4.0, (job, na, nb)
    (out / f"job-{job}.3mf").write_bytes(export_3MF(scene))
    manifest["jobs"][f"job-{job}.3mf"] = {"objects": [n for n, *_ in items]}


def column(names, x=5.0, y=5.0, gap=5.5):
    res = []
    for n in names:
        res.append((n, (x, y)))
        y += meshes[n].extents[1] + gap
    return res


# Three plates: pod + tubes (independent of the halo and the wall gap), halo pieces, rails + bumpers + frame clamp shoes.
pe = meshes["pi-pod"].extents
x0 = 5 + pe[0] + 8
layout("pod-tubes", [("pi-pod", (5, 5))] + [("spacer-tube", (x0 + (i % 4) * 15, 5 + (i // 4) * 15)) for i in range(N_TUBES)])
halo_names = [n for n in parts if n.startswith("halo-") for _ in range(parts[n]["qty"])]
# The corner fins make the pieces too wide for a column of eight: stand them side by side along X.
hw = meshes[halo_names[0]].extents[1]
halo_items = [(n, (5 + i * (hw + 5), 5), True) for i, n in enumerate(halo_names)]
layout("halo", halo_items)
x0 = 5 + meshes["rail-left"].extents[0] + 6
rails = column(["rail-left", "rail-right"])
se = meshes["frame-clamp-shoe"].extents
y0 = 5 + 2 * (meshes["rail-left"].extents[1] + 5.5) + 2
shoes = [("frame-clamp-shoe", (5 + (i % 5) * (se[0] + 8), y0 + (i // 5) * (se[1] + 8))) for i in range(10)]  # 8 + 2 spares
sy = y0 + 2 * (se[1] + 8)
for k, t in enumerate(v08.CLAMP_SHIMS):  # 16 of each, flat
    ex = meshes[f"clamp-shim-{t}"].extents
    shoes += [(f"clamp-shim-{t}", (5 + (i % 8) * (ex[0] + 5), sy + (2 * k + i // 8) * (ex[1] + 5))) for i in range(base_shims)]
layout("rails-bumpers", rails + [("bumper", (x0, 5)), ("bumper", (x0, 27))] + shoes)
# Preserve the shop's existing plate. These two rows can be added to any 0.20 mm job.
ex = meshes[f"clamp-shim-{thin}"].extents
layout("extra-shims", [(f"clamp-shim-{thin}", (5 + (i % 8) * (ex[0] + 5), 5 + (i // 8) * (ex[1] + 5)))
                       for i in range(extra_thin)])
for name, part in parts.items():
    assert sum(job["objects"].count(name) for job in manifest["jobs"].values()) == part["qty"], name
manifest["total_solid_volume_cm3"] = round(sum(p["volume_cm3"] * p["quantity"] for p in manifest["parts"].values()), 1)

# --- Coloured assembly (STEP for FreeCAD, GLB for the browser) ------------------------------
COL = {"print": (0.12, 0.12, 0.13), "ply": (0.82, 0.68, 0.46), "panel": (0.2, 0.2, 0.22),
       "plug": (0.85, 0.85, 0.8), "board": (0.1, 0.45, 0.2), "pi": (0.1, 0.5, 0.25), "hat": (0.7, 0.1, 0.1), "pro_micro": (0.1, 0.3, 0.6),
       "wago": (0.9, 0.55, 0.1), "fuse": (0.8, 0.1, 0.1), "socket": (0.6, 0.6, 0.62), "plug-dc": (0.15, 0.15, 0.15),
       "strip": (1.0, 0.9, 0.5), "steel": (0.7, 0.7, 0.72), "zone": (0.95, 0.35, 0.6), "lever": (0.95, 0.75, 0.3),
       "corridor": (0.4, 0.7, 0.95), "vent": (0.6, 0.9, 1.0), "frame": (0.1, 0.1, 0.1), "diffuser": (0.9, 0.9, 0.92), "pad": (0.5, 0.35, 0.2), **em.COLOURS}
items = []
for n, p in parts.items():
    items += [(f"{n} {i + 1}", "print", s) for i, s in enumerate(p["asm"])]
items += [(n, "ply", s) for n, s in wood.items()]
wago_info = {f"WAGO {n}": (w[4], w[3][0] != 0) for n, w in v08.WAGOS.items()}
for n, k, s in refs:
    if k == "wall":
        continue
    model = em.detailed(n, k, s, wago_info)  # recognisable parts for the picture; checks used the envelopes
    items += model if model else [(n, k, s)]
asm = cq.Assembly(name="v08_rear")
scene = trimesh.Scene()
for i, (n, k, s) in enumerate(items):
    alpha = 0.35 if k in ("zone", "lever", "corridor", "vent", "diffuser") else 1.0
    asm.add(s, name=f"{i:03d}_{n}".replace(" ", "_").replace(",", "_").replace("#", "_").replace(">", "")
            .replace("(", "").replace(")", "").replace("+", "p"), color=cq.Color(*COL[k], alpha))
    verts, tris = s.val().tessellate(0.3, 0.3)
    m = trimesh.Trimesh(np.array([(p.x, p.y, p.z) for p in verts]), np.array(tris))
    m.visual.face_colors = [int(c * 255) for c in COL[k]] + [int(alpha * 255)]
    scene.add_geometry(m, node_name=n, geom_name=f"g{i}")
asm.export(str(out / "assembly-v08.step"))
(out / "assembly-v08.glb").write_bytes(scene.export(file_type="glb"))
for n, s in wood.items():
    cq.exporters.export(s, str(out / f"wood-{n}.step"))

(out / "v08-validation.json").write_text(json.dumps(manifest, indent=2) + "\n")
print(json.dumps({k: manifest[k] for k in ("stack_mm_from_led_tips", "under_plywood_z", "pod_lowest_z", "screws",
                                            "hub75_ribbon_estimate_mm", "front_clamps", "halo_corner_gap_mm", "total_solid_volume_cm3", "jobs")},
                 indent=1))
for n, p in manifest["parts"].items():
    print(n, p["quantity"], p["size_mm"], p["volume_cm3"])
