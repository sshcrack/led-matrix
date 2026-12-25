"""Recognisable display models of the bought electronics, fitted inside the v0.8 clearance envelopes.

Only for the coloured assembly (STEP/GLB, workshop guide). All checks use the envelope boxes in v08.py.
Assembly Z grows toward the wall; parts on the plywood's inner face hang toward the panels (-Z), the Pi
hangs upside down from the pod roof. Board VIN terminals face -X (see v08.BOARDS); the Pi's USB and
Ethernet end faces -X (SD card toward +X). Small details are illustrative, sizes are measured or datasheet.
"""

import cadquery as cq

import v08

COLOURS = {
    "pcb_blue": (0.04, 0.32, 0.55),
    "pcb_green": (0.05, 0.4, 0.3),
    "pcb_red": (0.72, 0.08, 0.07),
    "terminal": (0.15, 0.55, 0.82),
    "terminal_green": (0.1, 0.55, 0.3),
    "metal": (0.78, 0.8, 0.82),
    "dark": (0.08, 0.09, 0.1),
    "inductor": (0.45, 0.45, 0.47),
    "wago_body": (0.86, 0.88, 0.88),
    "lever": (0.98, 0.5, 0.12),
    "fuse_red": (0.75, 0.12, 0.1),
    "fuse_blade": (0.55, 0.3, 0.75),
    "gold": (0.85, 0.7, 0.3),
}


def _box(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def _cbox(cx, cy, z1, sx, sy, sz):
    """Box centred on (cx, cy) hanging down from z1."""
    return _box(cx - sx / 2, cx + sx / 2, cy - sy / 2, cy + sy / 2, z1 - sz, z1)


def _cyl_down(cx, cy, z1, d, h):
    return cq.Workplane("XY").circle(d / 2).extrude(h).translate((cx, cy, z1 - h))


def _bounds(shape):
    b = shape.val().BoundingBox()
    return b.xmin, b.xmax, b.ymin, b.ymax, b.zmin, b.zmax


def buck_board(name, env):
    """HW-688 24 V -> 5 V board, PCB against the foam (top), parts toward the panels."""
    x0, x1, y0, y1, z0, z1 = _bounds(env)
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    L, W = 63.3, 27.6
    pcb_top = z1
    zb = pcb_top - 1.6
    out = [(f"{name} PCB", "pcb_blue", _cbox(cx, cy, pcb_top, L, W, 1.6))]
    for side, label in ((-1, "VIN"), (1, "5V")):  # screw terminal at each short end, +Y half
        tx = cx + side * (L / 2 - 4.2)
        out.append((f"{name} {label} terminal", "terminal", _cbox(tx, cy + 6.5, zb, 7.5, 10.5, 9.5)))
        for k in (-2.5, 2.5):
            out.append((f"{name} {label} terminal screw", "metal", _cyl_down(tx, cy + 6.5 + k, zb - 9.5 + 0.6, 3.2, 0.8)))
    out.append((f"{name} DC jack", "dark", _cbox(cx - L / 2 + 6.5, cy - 6.5, zb, 13, 9, 10.5)))
    out.append((f"{name} USB-A", "metal", _cbox(cx + L / 2 - 7, cy - 6.5, zb, 14, 13.2, 6.5)))
    for dx, d in ((-14, 8), (12, 8)):
        out.append((f"{name} capacitor", "metal", _cyl_down(cx + dx, cy + 5, zb, d, 10)))
    out.append((f"{name} inductor", "inductor", _cbox(cx + 1, cy - 5, zb, 12, 12, 7)))
    out.append((f"{name} regulator", "dark", _cbox(cx - 9, cy - 7, zb, 7, 7, 2.5)))
    return out


def wago(name, env, ways, along_x):
    """WAGO 221-41x, levers toward the panels, wire openings on one long side."""
    x0, x1, y0, y1, z0, z1 = _bounds(env)
    out = [(f"{name} body", "wago_body", _box(x0, x1, y0, y1, z0 + 2.2, z1))]
    span = (y1 - y0) if along_x else (x1 - x0)
    pitch = span / ways
    for k in range(ways):
        c = (y0 if along_x else x0) + pitch * (k + 0.5)
        if along_x:  # wires run along X, levers spread along Y
            lever = _box(x0 + 3, x1 - 2, c - pitch * 0.35, c + pitch * 0.35, z0, z0 + 2.2)
            hole = _box(x0 - 0.01, x0 + 1.5, c - 1.4, c + 1.4, z0 + 3.8, z0 + 6.6)
        else:
            lever = _box(c - pitch * 0.35, c + pitch * 0.35, y0 + 3, y1 - 2, z0, z0 + 2.2)
            hole = _box(c - 1.4, c + 1.4, y0 - 0.01, y0 + 1.5, z0 + 3.8, z0 + 6.6)
        out += [(f"{name} lever {k + 1}", "lever", lever), (f"{name} entry {k + 1}", "dark", hole)]
    return out


def fuse(name, env):
    """Inline blade fuse holder lying on its side, leads along X."""
    x0, x1, y0, y1, z0, z1 = _bounds(env)
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    out = [(f"{name} holder", "dark", _box(x0 + 6, x1 - 6, cy - 9, cy + 9, z0, z1))]
    out.append((f"{name} cap", "fuse_red", _box(cx - 4, x1 - 8, cy - 9.5, cy + 9.5, z0 + 1, z1 - 1)))
    out.append((f"{name} blade", "fuse_blade", _box(cx - 10, cx - 4, cy - 8, cy + 8, z0 + 2, z1 - 2)))
    zc = (z0 + z1) / 2
    for a, b in ((x0, x0 + 6), (x1 - 6, x1)):
        out.append((f"{name} lead", "fuse_red", cq.Workplane("YZ").circle(1.6).extrude(b - a).translate((a, cy, zc))))
    return out


def pi_board(name, env):
    """Raspberry Pi 3B upside down under the roof, components toward the panels."""
    z1 = _bounds(env)[5]
    x0, x1, y0, y1 = v08.PI_BOARD
    cx, cy, zb = (x0 + x1) / 2, (y0 + y1) / 2, z1 - 1.6
    out = [("Pi 3B PCB", "pcb_green", _box(x0, x1, y0, y1, zb, z1))]
    out.append(("Pi Ethernet", "metal", _box(x0 - 2, x0 + 19, cy - 25, cy - 9, zb - 13.5, zb)))
    for k in range(2):
        out.append((f"Pi USB {k + 1}", "metal", _box(x0 - 2, x0 + 15, cy - 6 + 15 * k, cy + 7 + 15 * k, zb - 15.5, zb)))
    out.append(("Pi SoC", "dark", _cbox(cx + 7, cy - 2, zb, 14, 14, 1.2)))
    hy = y1 - 3.5  # 40-pin header along the +Y long edge
    out.append(("Pi 40-pin header", "dark", _box(cx - 15.5, cx + 35.5, hy - 2.5, hy + 2.5, v08.hat_z()[0], zb)))
    return out


def hat(name, env):
    """Electrodragon MPC1119 V2: past the Pi's SD card end, angled HUB75 sockets opening toward -Y."""
    x0, x1, y0, y1 = v08.HAT_BOARD
    z1, zb = v08.hat_z()
    sx0, sx1, sy0, _ = v08.HAT_SOCKETS
    tx0, tx1, ty0, ty1 = v08.HAT_TERMINALS
    out = [("Pi HAT MPC1119 PCB", "pcb_red", _box(x0, x1, y0, y1, zb, z1))]
    w = (sx1 - sx0 - 2.0) / 3
    for k in range(3):  # P0 is next to the power terminals
        a = sx1 - (k + 1) * w - k
        shell = _box(a, a + w, sy0, sy0 + 9, zb - 9, zb).cut(_box(a + 1.2, a + w - 1.2, sy0, sy0 + 7.5, zb - 7.8, zb - 1.2))
        out.append((f"Pi HAT P{k} HUB75 socket", "dark", shell))
        for i in range(8):
            for r in (0, 1):
                px = a + w / 2 + (i - 3.5) * 2.54
                out.append((f"Pi HAT P{k} pin", "gold", _cbox(px, sy0 + 4.5, zb - 2.9 - 2.54 * r, 0.6, 7, 0.6)))
    for k in range(2):
        y = ty0 + 15.0 * k
        out.append((f"Pi HAT power terminal {k + 1}", "terminal_green", _box(tx0, tx1, y + 0.5, y + 14.5, zb - 10, zb)))
        for j in (0, 1):
            out.append(("Pi HAT terminal screw", "metal", _cyl_down((tx0 + tx1) / 2, y + 4 + 7 * j, zb - 10, 5, 0.8)))
    return out


def pro_micro(name, env):
    """Pro Micro along Y with two rows of Dupont housings hanging down."""
    x0, x1, y0, y1, z0, z1 = _bounds(env)
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    zb = z1 - 1.6
    out = [("Pro Micro PCB", "pcb_blue", _cbox(cx, cy, z1, 18, 33, 1.6))]
    out.append(("Pro Micro USB", "metal", _cbox(cx, cy - 13.5, zb, 8, 6, 3)))
    out.append(("Pro Micro chip", "dark", _cbox(cx, cy + 2, zb, 7, 7, 1.2)))
    for s in (-1, 1):
        out.append(("Pro Micro pin row", "dark", _cbox(cx + s * 7.6, cy + 1.5, zb, 2.6, 30, z1 - z0 - 1.6)))
    return out


def detailed(name, kind, shape, wagos=None):
    """Replace one envelope with its display model, or return None to keep the envelope."""
    if kind == "board":
        return buck_board(name, shape)
    if kind == "fuse":
        return fuse(name, shape)
    if kind == "pi":
        return pi_board(name, shape)
    if kind == "hat":
        return hat(name, shape)
    if kind == "pro_micro":
        return pro_micro(name, shape)
    if kind == "wago" and wagos:
        ways, along_x = wagos[name]
        return wago(name, shape, ways, along_x)
    return None
