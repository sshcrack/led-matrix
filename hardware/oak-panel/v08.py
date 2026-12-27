"""v0.8 rear: one plywood back on 16 printed spacer tubes, five buck boards taped under it, a
printed pod over the Pi. Replaces the v0.7 pine box (95 mm deep) and the printed carriers.

Millimetres, same ASSEMBLY FRAME as v07.py (X right and Y up seen from the wall, Z from the LED
tips toward the wall, quadrant (sx, sy) centred at (sx, sy) * PITCH / 2).

Stack along Z:
  0      LED tips
  15     insert faces / panel frame top; spacer tubes 15-34 on all 16 inserts
  16-34  room under the plywood: buck boards, fuse, WAGOs, ribbons and wires (panel plugs to 23,
         power cable bend to 32)
  34-40  plywood back (one 383 mm square sheet, 6 mm), M3 x 30 through it into the inserts
  40-58  Pi pod; the Pi hangs upside down from its roof through a window in the plywood
  40-52  halo pieces on the plywood edge, strip tilted 30 deg outward
  40-70  hanging rails on the two existing wall screws (#171), bumpers 40-70
  70     wall

Assembly: halo, rails, bumpers and pod are screwed to the plywood from its inner face (M3 x 12 /
M3 x 20 into printed pilots) and the electronics are taped and tied to the inner face, all on the
bench. Then the panels lie face down, pushed together and strapped so the seams close; the tubes
go on the inserts, the plywood on top, and 16 M3 x 30 go in from the back. The 6 mm holes give
+-1.3 mm, so the plywood follows the panels, not the other way round. Eight of the screws pass
through the halo pieces (access bores under the strip), so the strip goes in last.

Front: eight screw clamps (printed shoe, steel tab, M3 screw) hold frame, diffuser and panels together.
Estimates to confirm before printing are listed in ESTIMATES.
"""

import math

import cadquery as cq

import electronics_plates as ep
import v07
from v07 import M3_CLEAR, M3_PILOT, M25_PILOT, PATTERN, PITCH, box, cyl, cyl_y, quadrant_centre

QUADRANTS = [(-1, 1), (1, 1), (-1, -1), (1, -1)]
QNAME = {(-1, 1): "top-left", (1, 1): "top-right", (-1, -1): "bottom-left", (1, -1): "bottom-right"}

# --- Z stack ---------------------------------------------------------------------------------
Z_INSERT = v07.Z_INSERT  # 15
E = 191.5  # plywood half size: 383 mm square, 0.3 mm inside the panel block edges
TUBE = (9.0, 19.0)  # spacer tube outer diameter, length (M3 clearance bore)
Z_CEIL = Z_INSERT + TUBE[1]  # 34: plywood inner face, ceiling for everything under it
PLY_T = 6.0  # poplar plywood
Z_PLY = Z_CEIL + PLY_T  # 40: plywood rear face
WALL_GAP = 30.0  # plywood to wall; set by the rails and bumpers. 30 lets the halo light reach past the frame (#208 renders)
Z_WALL = Z_PLY + WALL_GAP  # 70

ESTIMATES = {
    "buck_board_mm": "Hailege H-1-1543 measured 63.3 x 27.6 x 11.8 with leads clipped to 1.5 (owner 2026-12-08); "
                     "BOARD envelope 67 x 30 x 13",
    "pi_stack_mm": "27 from the Pi underside to the highest wired fold (owner, rough)",
    "hat_mm": "88 x 55.5 board, 23.5 past the Pi's SD card end, HUB75 sockets 4 past its long edge: scaled from the "
              "vendor's V2 photos and layout by the 40-pin header (+-1)",
    "hub75_plug_mm": "17 from the HAT edge to the outside of the ribbon bend: not measured, try your own plugs",
    "dc_plug_mm": "measured 13.6 diameter (owner 2026-12-08, caliper side to side), about 40 long; the 16 x 40 "
                  "envelope is kept, 1.7 mm of the real plug's clearance to the plywood",
    "pro_micro_mm": "33 x 18, 23 tall with the Dupont plugs on top",
    "panel_insert_thread_mm": "4 mm of thread assumed usable in the panel inserts (same as the v0.7 carriers)",
}

# --- Panel screws: M3 x 30 through the plywood and a tube into each insert ---------------------
PLY_HOLE = 6.0  # +-1.3 mm play: the panels set the positions
WASHER = (9.0, 0.8)  # DIN 9021 3.2 x 9
PANEL_SCREW_L = 30.0
M3_BUTTON = (5.7, 1.7)  # ISO 7380 head
M3_PAN = (5.6, 3.0)  # pan / cylinder head of the M3 x 20 the owner has
RAIL_WASHER = (12.0, 1.0)  # DIN 9021 M4 (4.3 x 12) under the rail screws: Ø6 holes let each rail slide +-1.5 mm


def inserts():
    """[(x, y)] global: the 16 panel inserts (the 174 x 158 corner pattern of each panel)."""
    out = []
    for sx, sy in QUADRANTS:
        cx, cy = quadrant_centre(sx, sy)
        out += [(cx + x, cy + y) for x, y in PATTERN]
    return out


TUBE_PILOT = 3.0  # M3 pilot at one end: the tube threads onto the screw and is carried in blind


def build_tube():
    t = cyl(0, 0, TUBE[0], 0, TUBE[1]).cut(cyl(0, 0, M3_CLEAR, 0, TUBE[1] - TUBE_PILOT))
    t = t.cut(cyl(0, 0, M3_PILOT, TUBE[1] - TUBE_PILOT, TUBE[1]))
    # 45 deg step from the clearance bore to the pilot: no flat ring to bridge (prints pilot up)
    dr = (M3_CLEAR - M3_PILOT) / 2
    cone = cq.Solid.makeCone(M3_CLEAR / 2, M3_PILOT / 2, dr, cq.Vector(0, 0, TUBE[1] - TUBE_PILOT))
    return t.cut(cq.Workplane("XY").add(cone))


def teardrop_y(x, z, d, y0, y1):
    """Hole along Y with a 45 deg tip toward the plywood (-Z): the pod prints roof-down."""
    y0, y1 = sorted((y0, y1))
    r = d / 2
    q = r / math.sqrt(2)
    tip = (cq.Workplane("XZ").polyline([(-q, -q), (0, -r * math.sqrt(2)), (q, -q)]).close()
           .extrude(-(y1 - y0)).translate((x, y0, z)))
    return cyl_y(x, z, d, y0, y1).union(tip)


# --- Electronics on the plywood's inner face (foam tape + cable ties) -------------------------
BOARD = (67.0, 30.0, 13.0)  # measured 63.3 x 27.6 x 11.8, leads clipped to 1.5 (2026-12-08) + room; long axis along X; VIN screw terminal by the DC jack, 5 V by the USB
BOARD_BEND = 20.0  # wire room beyond each short end: straight run + bend toward the corridors
FOAM_T = 2.0  # buries the clipped 1.5 mm board leads
WAGO_5 = v07.WAGO_5  # (30.1 across the 5 levers, 21.1 along the wires, 8.4)
WAGO_ENTRY = 20.0  # wires straight into the clamps
WAGO_LEVER = 12.0  # levers swing toward the panels: wire them with the back off the panels
FUSE_BODY = v07.FUSE_BODY  # measured inline holder on its side (34.8 wide, 46 long, 14 high)
FUSE_LEAD = (12.0 + 30.0, 15.0)  # length beyond each end (12 straight + 30 for the 90 deg bend), width
TIE_HOLE = 4.0
# name: (quadrant, x, y) quadrant-local centre, long axis along X.
BOARDS = {
    "panel top-right": ((1, 1), 0.0, -74.0),
    "panel top-left": ((1, 1), 0.0, -39.0),
    "pi + halo": ((1, 1), 0.0, -4.0),
    "panel bottom-left": ((-1, -1), 0.0, -20.0),
    "panel bottom-right": ((1, -1), 0.0, -20.0),
}
FUSES = {  # name: (quadrant, x, y); inline blade holders on their side, leads along X
    "input fuse 7.5 A": ((-1, -1), 8.0, -62.0),
    "halo fuse 3 A": ((-1, 1), 6.0, 14.5),  # in the halo +5 V lead, above the pod window
}
# name: (quadrant, x, y, entry direction (dx, dy), ways). Each 24 V polarity needs six ports (feed + five
# boards): a 221-413 takes the feed, board 5 and a jumper to a 221-415 for the four panel boards. A second
# pair of 221-413 splits board 5's output to the Pi and the halo (the halo lead carries its own fuse).
# A third pair joins the DC socket's doubled contacts.
WAGOS = {
    "+24 V": ((1, -1), -35.0, -58.0, (-1, 0), 5),
    "24 V return": ((1, -1), 8.0, -58.0, (-1, 0), 5),
    "+24 V feed": ((1, -1), -35.0, 11.0, (-1, 0), 3),
    "24 V return feed": ((1, -1), 8.0, 11.0, (-1, 0), 3),
    "5 V Pi/halo": ((1, 1), -74.0, 4.0, (0, -1), 3),
    "GND Pi/halo": ((1, 1), -74.0, -41.0, (0, -1), 3),
    # The DC socket's two + cups and two - cups each join on their own 221-413 (0.75 mm2 per cup, 1.5 mm2
    # onward), just below the horizontal seam left of centre; the cup wires come down from the pod.
    "+24 V socket": ((-1, -1), 41.5, 76.0, (0, 1), 3),
    "24 V return socket": ((-1, -1), 61.5, 76.0, (0, 1), 3),
}


def _qbox(quad, x0, x1, y0, y1, z0, z1):
    cx, cy = quadrant_centre(*quad)
    return box(cx + x0, cx + x1, cy + y0, cy + y1, z0, z1)


def board_rects():
    """{name: (x0, x1, y0, y1) global} of the board envelopes."""
    w, d, _ = BOARD
    out = {}
    for name, (quad, x, y) in BOARDS.items():
        cx, cy = quadrant_centre(*quad)
        out[name] = (cx + x - w / 2, cx + x + w / 2, cy + y - d / 2, cy + y + d / 2)
    return out


def wago_rect(quad, x, y, entry, ways=5):
    ww, wd, _ = WAGO_5
    ww = ww * ways / 5  # 6 mm per lever
    a, b = (wd, ww) if entry[0] else (ww, wd)  # along X, along Y
    cx, cy = quadrant_centre(*quad)
    return cx + x - a / 2, cx + x + a / 2, cy + y - b / 2, cy + y + b / 2


def fuse_rect(name="input fuse 7.5 A"):
    quad, x, y = FUSES[name]
    fw, fl, _ = FUSE_BODY
    cx, cy = quadrant_centre(*quad)
    return cx + x - fl / 2, cx + x + fl / 2, cy + y - fw / 2, cy + y + fw / 2


def component_envelopes():
    """[(name, kind, shape)] global, assembly Z: parts on the plywood's inner face."""
    out = []
    zf = Z_CEIL - FOAM_T
    for name, (x0, x1, y0, y1) in board_rects().items():
        out.append((f"buck board {name}", "board", box(x0, x1, y0, y1, zf - BOARD[2], zf)))
    for name, (quad, x, y, entry, ways) in WAGOS.items():
        x0, x1, y0, y1 = wago_rect(quad, x, y, entry, ways)
        out.append((f"WAGO {name}", "wago", box(x0, x1, y0, y1, zf - WAGO_5[2], zf)))
    for name in FUSES:
        x0, x1, y0, y1 = fuse_rect(name)
        out.append((name, "fuse", box(x0, x1, y0, y1, zf - FUSE_BODY[2], zf)))
    return out


def cable_zones():
    """[(name, kind, shape)]: room the wires need where they leave a part ('zone'), lever swing
    ('lever', only checked against parts on the plywood) and the paths between quadrants
    ('corridor')."""
    out = []
    zf = Z_CEIL - FOAM_T
    for name, (x0, x1, y0, y1) in board_rects().items():
        z0 = zf - BOARD[2]
        out.append((f"board wires in {name}", "zone", box(x0 - BOARD_BEND, x0, y0, y1, z0, Z_CEIL)))
        out.append((f"board wires out {name}", "zone", box(x1, x1 + BOARD_BEND, y0, y1, z0, Z_CEIL)))
    for name, (quad, x, y, entry, ways) in WAGOS.items():
        x0, x1, y0, y1 = wago_rect(quad, x, y, entry, ways)
        z0 = zf - WAGO_5[2]
        dx, dy = entry
        if dx:
            ex0, ex1 = (x0 - WAGO_ENTRY, x0) if dx < 0 else (x1, x1 + WAGO_ENTRY)
            out.append((f"WAGO wires {name}", "zone", box(ex0, ex1, y0, y1, z0, Z_CEIL)))
        else:
            ey0, ey1 = (y0 - WAGO_ENTRY, y0) if dy < 0 else (y1, y1 + WAGO_ENTRY)
            out.append((f"WAGO wires {name}", "zone", box(x0, x1, ey0, ey1, z0, Z_CEIL)))
        out.append((f"WAGO levers {name}", "lever", box(x0, x1, y0, y1, z0 - WAGO_LEVER, z0)))
    for name in FUSES:
        x0, x1, y0, y1 = fuse_rect(name)
        ym = (y0 + y1) / 2
        ll, lw = FUSE_LEAD
        z0 = zf - FUSE_BODY[2]
        out.append((f"{name} lead in", "zone", box(x0 - ll, x0, ym - lw / 2, ym + lw / 2, z0, Z_CEIL)))
        out.append((f"{name} lead out", "zone", box(x1, x1 + ll, ym - lw / 2, ym + lw / 2, z0, Z_CEIL)))
    # DC socket pigtail inside the pod: solder cups + 25 mm before the wires turn down
    sx, sz = dc_socket_x(), DC_SOCKET_Z
    y = POD["y0"] + DC_SOCKET_PAD[1]
    out.append(("DC socket pigtail", "zone", cyl_y(sx, sz, 12.0, y, y + 25.0)))
    # Paths between quadrants under the plywood (16 mm up from the panel frames)
    zc0 = Z_INSERT + 1.0
    out.append(("corridor horizontal seam", "corridor", box(-E, E, -6.0, 6.0, zc0, Z_CEIL)))
    out.append(("corridor vertical seam", "corridor", box(-4.0, 4.0, -E, E, zc0, Z_CEIL)))
    cin, cout = ep.PANEL_CONNECTORS["hub75_in"], ep.PANEL_CONNECTORS["hub75_out"]
    for sy, n in ((1, "top"), (-1, "bottom")):
        lx, ly = quadrant_centre(-1, sy)
        rx, _ = quadrant_centre(1, sy)
        out.append((f"ribbon {n} left->right", "corridor",
                    box(lx + cout[1], rx + cin[0], ly + cin[2], ly + cin[3], zc0, Z_CEIL)))
    wx0, wx1, wy0, wy1 = pod_window()
    lx, ty = quadrant_centre(-1, 1)
    _, by = quadrant_centre(-1, -1)
    rx0, rx1 = lx + cin[0], lx + cin[0] + 22.0
    out.append(("ribbon Pi->top-left", "corridor", box(rx0, rx1, wy1, ty + cin[2], zc0, Z_CEIL)))
    out.append(("ribbon Pi->bottom-left", "corridor", box(rx0, rx1, by + cin[3], wy0, zc0, Z_CEIL)))
    return out


def tie_holes():
    """[(x, y)] global: pairs of tie holes across each board, then one pair across the 7.5 A holder.
    The 3 A holder sits on foam tape: a hole below it would come out under the pod, and above the pod
    there is no room for a pair (the top-left HUB75 plugs are 30 mm above the pod)."""
    out = []
    for x0, x1, y0, y1 in board_rects().values():
        xm = (x0 + x1) / 2
        for dx in (-(x1 - x0) / 4, (x1 - x0) / 4):
            out += [(xm + dx, y0 - 3.0), (xm + dx, y1 + 3.0)]
    merged = []  # stacked boards share the hole between them
    for x, y in out:
        near = [i for i, (mx, my) in enumerate(merged) if math.hypot(mx - x, my - y) < 8.0]
        if near:
            mx, my = merged[near[0]]
            merged[near[0]] = ((mx + x) / 2, (my + y) / 2)
        else:
            merged.append((x, y))
    for name in ["input fuse 7.5 A"]:
        x0, x1, y0, y1 = fuse_rect(name)
        merged += [((x0 + x1) / 2, y0 - 3.0), ((x0 + x1) / 2, y1 + 3.0)]
    return merged


def panel_connector_envelopes():
    """HUB75 and power plugs of every panel, from the panel frame top up to their measured tops."""
    out = []
    for quad in QUADRANTS:
        cx, cy = quadrant_centre(*quad)
        for name, (x0, x1, y0, y1) in ep.PANEL_CONNECTORS.items():
            out.append((f"{QNAME[quad]} {name}", box(cx + x0, cx + x1, cy + y0, cy + y1, Z_INSERT, ep.PLUG_TOP[name])))
    return out


# --- Pi pod: printed box on the plywood, Pi hangs upside down from its roof ---------------------
PI_STACK_H = 27.0  # Pi underside to the highest wired fold (ESTIMATES)
PI_STANDOFF = (6.0, 6.5)  # M2.5 x 10 through the 1.6 mm board needs 8.4 mm: 6.5 + 2 mm roof
PRO_MICRO = (18.0, 33.0, 23.0)  # turned: USB toward the bottom edge
POD_WALL, POD_LEDGE, POD_ROOF, POD_BOSS_H = 2.5, 8.0, 2.0, 7.0
POD_TOP = 58.0
# Pi board (85 x 56, hole pattern 10 mm toward +X (SD card end) of the board centre... see ep.PI_HOLES),
# HAT and Pro Micro, global rectangles. They reach through the plywood window down to >= 7 mm above the panels.
PI_BOARD = (-158.0, -73.0, 30.0, 86.0)
PI_USB = (2.0, 21.0, 16.0)  # USB / Ethernet jacks: past the -X edge, depth from it, height below the board
# Electrodragon MPC1119 V2: longer than the Pi and with ANGLED HUB75 sockets, so ribbons leave sideways
# through the plywood's own plane (the first build had modelled a Pi-sized HAT with upright sockets and
# neither the HAT nor the plugs fitted, owner 2026-12-22). GPIO header at +Y, HUB75 at -Y, power at +X.
HAT_BOARD = (-137.5, -49.5, 31.0, 86.5)
HAT_GAP = 11.0  # Pi component side to the HAT's near face, on its 8.5 mm header
HAT_SOCKETS = (-140.5, -47.0, 27.0, 40.0)  # the three HUB75 sockets
HAT_PLUG = 17.0  # HAT edge to the outside of the ribbon bend (ESTIMATES)
HAT_TERMINALS = (-59.5, -46.5, 56.0, 86.0)  # two green power terminals at the +X end
HAT_TERMINAL_WIRES = 16.0  # screwdriver and wire room beyond them
PRO_MICRO_RECT = (-45.5, -27.5, 20.0, 53.0)
WINDOW_MARGIN = 3.0
DC_SOCKET_X = -62.0  # above the HAT's overhang, past the Pi's SD card end
DC_SOCKET_Z = Z_PLY + 8.5  # 48.5: plug envelope clears the plywood, body clears the roof
DC_SOCKET_PAD = (34.0, 15.0)  # width along X, thickness from the outer face
DC_SOCKET_WEB = 3.2  # height of the webs between body and screw bosses (Kycon IGES)
DC_SOCKET_BODY = (12.6, 8.8)  # diameter, depth behind the flange (Kycon IGES)
DC_SOCKET_TAIL = (12.4, 9.5)  # narrower bore for cups and shield tabs (11.7 across), from this depth on
# Bolted through the pad: self-cut threads (8 mm deep, 1.1 mm of plastic beside the bore) tore out of the
# first build. Flange 1.6 + pad 15 + nut 2.4 = 19 of the M3 x 20.
DC_SOCKET_NUT = (5.8, 1.0)  # recess on the pad's inner face: across flats, depth
DC_PLUG = (16.0, 40.0)  # envelope: diameter, length outside the socket (real plug 13.6 mm, ESTIMATES)
HALO_EXIT = (-165.0, 6.0)  # x and diameter: halo cable leaves through the pod's +Y wall, up the free lane
# between the left halo piece and rail-left to the top-left corner gap (strip feed and data start)


def pod_window():
    """Global (x0, x1, y0, y1) of the plywood window under the pod: Pi, HAT with plugged ribbons, Pro Micro."""
    m = WINDOW_MARGIN
    return (PI_BOARD[0] - m, PRO_MICRO_RECT[1] + 2.0, HAT_BOARD[2] - HAT_PLUG - 1.0, HAT_BOARD[3] + m)


def pod_outline():
    x0, x1, y0, y1 = pod_window()
    k = POD_WALL + POD_LEDGE
    return x0 - k, x1 + k, y0 - k, y1 + k


POD = dict(zip(("x0", "x1", "y0", "y1"), pod_outline()))


def pod_screws():
    x0, x1, y0, y1 = POD["x0"], POD["x1"], POD["y0"], POD["y1"]
    c = POD_WALL + POD_LEDGE / 2
    xs = (x0 + c, (x0 + x1) / 2 - 20.0, x1 - c)
    return [(x, y) for x in xs for y in (y0 + c, y1 - c)]


def roof_inner():
    return POD_TOP - POD_ROOF


def pi_board_z():
    """(underside facing the roof, z of the stack's lowest point)."""
    z = roof_inner() - PI_STANDOFF[1]
    return z, z - PI_STACK_H


def pi_holes():
    """Global M2.5 holes; the pattern sits 10 mm toward +X of the board centre (SD side +X)."""
    x0, x1, y0, y1 = PI_BOARD
    cx, cy = (x0 + x1) / 2 + 10.0, (y0 + y1) / 2
    return [(cx + hx, cy + hy) for hx, hy in ep.PI_HOLES]


def hat_z():
    """(face toward the Pi, component side)."""
    z = pi_board_z()[0] - 1.6 - HAT_GAP
    return z, z - 1.6


def pod_envelopes():
    zb, zl = pi_board_z()
    x0, x1, y0, y1 = PI_BOARD
    over, depth, high = PI_USB
    hz, hb = hat_z()
    pi = box(x0, x1, y0, y1, hz, zb).union(box(x0 - over, x0 + depth - over, y0 + 1, y1 - 1, zb - 1.6 - high, zb))
    out = [("Pi 3B", "pi", pi)]
    x0, x1, y0, y1 = HAT_BOARD
    sx0, sx1, sy0, sy1 = HAT_SOCKETS
    tx0, tx1, ty0, ty1 = HAT_TERMINALS
    hat = box(x0, x1, y0, y1, zl, hz).union(box(sx0, sx1, sy0, sy1, hb - 9.5, hz))
    out.append(("Pi HAT MPC1119 V2", "hat", hat.union(box(tx0, tx1, ty0, ty1, hb - 11.0, hz))))
    # ribbons may use this room and turn down toward the panels, nothing solid may
    out.append(("HUB75 plugs at the HAT", "zone", box(sx0, sx1, y0 - HAT_PLUG, sy0, hb - 9.5, hz)))
    out.append(("HAT power wires", "zone", box(tx1, tx1 + HAT_TERMINAL_WIRES, ty0, ty1, hb - 11.0, hz)))
    x0, x1, y0, y1 = PRO_MICRO_RECT
    z = roof_inner() - FOAM_T
    out.append(("Pro Micro with Dupont plugs", "pro_micro", box(x0, x1, y0, y1, z - PRO_MICRO[2], z)))
    return out


def dc_socket_envelopes():
    """[(name, kind, shape)]: the Kycon behind the pad's outer face, its two M3 x 20 and their nuts."""
    sx, sz, y0 = DC_SOCKET_X, DC_SOCKET_Z, POD["y0"]
    s = ep.DC_SOCKET["screw_spacing"] / 2
    d, depth = DC_SOCKET_BODY
    w = DC_SOCKET_WEB / 2
    body = cyl_y(sx, sz, d, y0, y0 + depth).union(cyl_y(sx, sz, 11.7, y0 + depth, y0 + 14.0))
    body = body.union(box(sx - s, sx + s, y0, y0 + 5.0, sz - w, sz + w))
    back = y0 + DC_SOCKET_PAD[1] - DC_SOCKET_NUT[1]
    out = []
    for i, dx in enumerate((-s, s)):
        body = body.union(cyl_y(sx + dx, sz, 4.8, y0, y0 + 6.0).cut(cyl_y(sx + dx, sz, 3.0, y0, y0 + 6.0)))
        body = body.cut(cyl_y(sx + dx, sz, 3.0, y0, y0 + 6.0))
        out.append((f"DC socket screw{i} shank", "steel", cyl_y(sx + dx, sz, 3.0, y0, back + 4.4)))
        nut = _hex_y(sx + dx, sz, 5.5, back, back + 2.4)
        out.append((f"DC socket screw{i} nut", "steel", nut.cut(cyl_y(sx + dx, sz, 3.0, back, back + 2.4))))
    return [("DC socket body", "socket", body)] + out


def _hex_y(x, z, flats, y0, y1):
    """Hexagon along Y with corners toward +-Z (prints without support, roof down)."""
    r = flats / math.sqrt(3)
    pts = [(r * math.sin(math.radians(60 * i)), r * math.cos(math.radians(60 * i))) for i in range(6)]
    return cq.Workplane("XZ").polyline(pts).close().extrude(-(y1 - y0)).translate((x, y0, z))


def dc_socket_x():
    return DC_SOCKET_X


def build_pod():
    x0, x1, y0, y1, w = POD["x0"], POD["x1"], POD["y0"], POD["y1"], POD_WALL
    top = POD_TOP
    pod = box(x0, x1, y0, y1, Z_PLY, top)
    pod = pod.cut(box(x0 + w, x1 - w, y0 + w, y1 - w, Z_PLY, top - POD_ROOF))
    wx0, wx1, wy0, wy1 = pod_window()
    ring = box(x0 + w, x1 - w, y0 + w, y1 - w, Z_PLY, Z_PLY + POD_BOSS_H)
    pod = pod.union(ring.cut(box(wx0, wx1, wy0, wy1, Z_PLY, Z_PLY + POD_BOSS_H)))
    # 45 deg slope above the ledge: the pod prints roof-down, so the ledge needs no support
    z = Z_PLY + POD_BOSS_H
    slope = box(x0 + w, x1 - w, y0 + w, y1 - w, z, z + POD_LEDGE)
    funnel = (cq.Workplane("XY", origin=(0, 0, z)).center((wx0 + wx1) / 2, (wy0 + wy1) / 2)
              .rect(wx1 - wx0, wy1 - wy0).workplane(offset=POD_LEDGE).rect(x1 - x0 - 2 * w, y1 - y0 - 2 * w).loft())
    pod = pod.union(slope.cut(funnel))
    for x, y in pod_screws():
        pod = pod.cut(cyl(x, y, M3_PILOT, Z_PLY, Z_PLY + POD_BOSS_H - 0.5))
    # Pi standoffs from the roof
    od, h = PI_STANDOFF
    for x, y in pi_holes():
        pod = pod.union(cyl(x, y, od, roof_inner() - h, roof_inner()))
        pod = pod.cut(cyl(x, y, M25_PILOT, roof_inner() - h, top))
    # DC socket pad (Kycon KPJX-PM-4S-S from outside, as in v0.7)
    sx, sz = DC_SOCKET_X, DC_SOCKET_Z
    pw, pt = DC_SOCKET_PAD
    pod = pod.union(box(sx - pw / 2, sx + pw / 2, y0, y0 + pt, Z_PLY, top - POD_ROOF))
    # teardrops pointing at the plywood: the pod prints roof-down, so every hole top (in print) is a 45 deg roof
    pod = pod.cut(teardrop_y(sx, sz, ep.DC_SOCKET["body_cutout"], y0, y0 + DC_SOCKET_TAIL[1]))
    pod = pod.cut(teardrop_y(sx, sz, DC_SOCKET_TAIL[0], y0, y0 + pt))
    s = ep.DC_SOCKET["screw_spacing"] / 2
    bd, bdepth = v07.DC_SOCKET_BOSS_POCKET
    for dx in (-s, s):
        pod = pod.cut(teardrop_y(sx + dx, sz, bd, y0, y0 + bdepth))
        pod = pod.cut(teardrop_y(sx + dx, sz, M3_CLEAR, y0, y0 + pt))  # M3 x 20 through the opened flange hole and boss
        pod = pod.cut(_hex_y(sx + dx, sz, DC_SOCKET_NUT[0], y0 + pt - DC_SOCKET_NUT[1], y0 + pt))
    # The boss pockets overlap the bore's edge; the slivers between them would start in mid-air (print
    # review 2026-12-09). Clear the band between the pocket centres down to the plywood face instead.
    # It also has to pass the roof side of the Kycon's 3.2 mm webs between body and bosses: the corners left
    # there up to 2026-12-22 kept the owner's socket from seating.
    pod = pod.cut(box(sx - s, sx + s, y0, y0 + bdepth, Z_PLY - 1.0, sz + DC_SOCKET_WEB / 2 + 0.6))
    # roof vents over the Pi, halo cable exit
    px0, px1, py0, py1 = PI_BOARD
    for i in range(7):
        x = px0 + 8 + i * 11
        pod = pod.cut(box(x, x + 5, py0 + 8, py1 - 8, top - POD_ROOF, top))
    # halo cable exit through wall and ledge slope, teardrop pointing at the plywood (prints roof-down)
    hx, hz, hr = HALO_EXIT[0], Z_PLY + POD_BOSS_H + 4.0, HALO_EXIT[1] / 2
    hl = w + POD_LEDGE + 1.0
    tip = (cq.Workplane("XZ").polyline([(-hr / math.sqrt(2), -hr / math.sqrt(2)), (0, -hr * math.sqrt(2)),
                                         (hr / math.sqrt(2), -hr / math.sqrt(2))]).close().extrude(hl)
           .translate((hx, y1, hz)))
    pod = pod.cut(cyl_y(hx, hz, 2 * hr, y1 - hl, y1).union(tip))
    return pod


# --- Halo pieces (printed): channel tilted 30 deg outward with a shield above the outer wall --
HALO_TILT = 30.0  # renders (#208): 30 is as bright at the frame as 35/40, with a shallower channel
HALO_LIP_ANGLE = 45.0 + HALO_TILT  # lip underside from the channel floor: the inner one stays at 45 deg from horizontal in print
HALO_STRIP_ROOM = 2.95  # full-width height above the floor: the measured 10.0 x 2.63 sleeve + 0.3
_lip = 1.0  # lip overhang (and thickness): the 8.7 opening still holds the 10 mm strip 0.65 per side
# Coupon profile (#170: 10.7 wide, flat 1.2 lips) with the walls kept full width up to the strip's top and
# the support-free chamfer above it, so the chamfer never narrows the room the strip needs.
HALO = dict(v07.HALO, lip=_lip, inner_h=HALO_STRIP_ROOM + _lip * math.tan(math.radians(HALO_LIP_ANGLE)))
HALO_W = HALO["inner_w"] + 2 * HALO["wall"]  # 15.5
HALO_D = HALO["floor"] + HALO["inner_h"] + HALO["lip"]  # 9.3
HALO_SHIELD = 2.5  # outer wall extended past the opening: hides the LEDs from the side, lets the glow spread
HALO_SHIFT = 0.51  # whole profile outward: keeps the inner edge at 172.7 (vents, halo feed lane)
HALO_LIFT = 2.0  # outer floor corner above the plywood
HALO_SPAN = (0.25, 169.5)  # from the edge centre; the corner washers stay clear
# Corner end cap + fin (#208 renders): the open channel ends threw light streaks along the edge lines
# past the corners. The cap closes the channel end; the fin carries on toward the wall and stops the
# light running along the gap. A slot at strip height lets the strip slide in from the corner end
# after the panel screws are in (pressing it past the lips is not proven) and passes its wires.
HALO_CAP = 1.6  # cap thickness along the channel
HALO_FIN_N = 19.9  # fin top along the channel normal: 3 mm short of the wall at WALL_GAP 30
HALO_SLOT = 3.5  # height above the floor, full channel width: strip 2.63 + room for a sagging roof
# The panel screw under each piece gets the same 9 mm washer as the others, straight on the plywood:
# the halo keeps no seat (a printed ring over the 6 mm plywood hole would carry the clamp load unsupported).
HALO_BORE = 12.0  # washer 9 + head pass through; +-1.5 mm covers the plywood holes' +-1.3 mm play
HALO_FIX = (50.0, 140.0)  # along the edge: M3 x 12 from the plywood's inner face
HALO_FIX_U = 176.5  # outward position of those pilots: thickest part under the channel


def _halo_map(s, n):
    """Channel coordinates (s across, + outward; n along the channel normal) -> (u outward, z)."""
    t = math.radians(HALO_TILT)
    uc = E - (HALO_W / 2 * math.cos(t) + (HALO_D + HALO_SHIELD) * math.sin(t))
    zc = Z_PLY + HALO_LIFT + HALO_W / 2 * math.sin(t)
    return uc + HALO_SHIFT + s * math.cos(t) + n * math.sin(t), zc - s * math.sin(t) + n * math.cos(t)


def _uz_prism(pts, x0, x1):
    """Prism along X from x0 to x1 with an outline in (u = y, z)."""
    return cq.Workplane("YZ").polyline(pts).close().extrude(x1 - x0).translate((x0, 0, 0))


def halo_profile_pts():
    W, D, f, ih, lip, wall = HALO_W, HALO_D, HALO["floor"], HALO["inner_h"], HALO["lip"], HALO["wall"]
    m = _halo_map
    outer = [m(-W / 2, 0), m(W / 2, 0), m(W / 2, D + HALO_SHIELD), m(W / 2 - wall, D + HALO_SHIELD),
             m(W / 2 - wall, D), m(-W / 2, D)]
    ulo, zlo = m(W / 2, 0)
    uil, zil = m(-W / 2, 0)
    utop, ztop = m(W / 2, D + HALO_SHIELD)
    filler = [(uil, Z_PLY), (E, Z_PLY), (E, ztop), (ulo, zlo), (uil, zil)]
    iw, ow = HALO["inner_w"], HALO["inner_w"] - 2 * lip
    c = lip * math.tan(math.radians(HALO_LIP_ANGLE))  # chamfer under each lip: prints without support
    cavity = [m(-iw / 2, f), m(iw / 2, f), m(iw / 2, f + ih - c), m(ow / 2, f + ih), m(-ow / 2, f + ih),
              m(-iw / 2, f + ih - c)]
    opening = [m(-ow / 2, f + ih - 0.01), m(ow / 2, f + ih - 0.01), m(ow / 2, D + 0.01), m(-ow / 2, D + 0.01)]
    return outer, filler, cavity, opening


def build_halo_piece(bore):
    """Top-edge piece from x = HALO_SPAN[0] to HALO_SPAN[1], assembly position. `bore` is the
    (along, u) of the panel screw that passes through it."""
    x0, x1 = HALO_SPAN
    outer, filler, cavity, opening = halo_profile_pts()
    p = _uz_prism(outer, x0, x1).union(_uz_prism(filler, x0, x1))
    p = p.cut(_uz_prism(cavity, x0, x1)).cut(_uz_prism(opening, x0, x1))
    W, f, m = HALO_W, HALO["floor"], _halo_map
    p = p.union(_uz_prism([m(-W / 2, 0), m(W / 2, 0), m(W / 2, HALO_FIN_N), m(-W / 2, HALO_FIN_N)], x1 - HALO_CAP, x1))
    sw = HALO["inner_w"] / 2
    # roof at 45 deg in print (bed = plywood face): rises across the slot by tan(45 - tilt) per mm
    rise = 2 * sw * math.tan(math.radians(45.0 - HALO_TILT))
    p = p.cut(_uz_prism([m(-sw, f), m(sw, f), m(sw, f + HALO_SLOT), m(-sw, f + HALO_SLOT + rise)],
                        x1 - HALO_CAP - 0.5, x1 + 0.5))
    a, u = bore
    r = HALO_BORE / 2
    p = p.cut(cyl(a, u, HALO_BORE, Z_PLY, Z_PLY + 20))
    u_in = m(-W / 2, 0)[0]
    if u - r < u_in + 1.0:  # bore breaks the inner face: open it to a U-slot, no knife-edge slivers
        p = p.cut(box(a - r, a + r, u_in - 1.0, u, Z_PLY, Z_PLY + 20))
    for a in HALO_FIX:
        p = p.cut(cyl(a, HALO_FIX_U, M3_PILOT, Z_PLY, Z_PLY + 12.0 - PLY_T + 0.5))
    return p


HALO_LABEL_AT = (95.0, 182.0)  # along, u: on the bed face, clear of bores and pilots


def label_halo(shape, text, sx):
    """Deboss `text` (T/S = top-bottom/side, A/B = hand) 0.6 mm into the bed face, readable from below."""
    a, u = HALO_LABEL_AT
    t = cq.Workplane("XY").text(text, 6.0, 0.6, combine=False, halign="center", valign="center")
    t = t.mirror("YZ").translate((sx * a, u, Z_PLY))
    return shape.cut(t)


def _to_edge(shape, rot, mirror):
    if mirror:
        shape = shape.mirror("YZ")
    return shape.rotate((0, 0, 0), (0, 0, 1), rot)


def _edge_point(a, u, rot, mirror):
    x = -a if mirror else a
    t = math.radians(rot)
    return (round(x * math.cos(t) - u * math.sin(t), 3), round(x * math.sin(t) + u * math.cos(t), 3))


def halo_layout():
    """[(name, bore, rot, mirror)]. The panel screw under each piece: top/bottom pieces cross the
    inner insert column (x = 9, y = 175), left/right pieces the outer column (x = 183, y = 17)."""
    res = []
    ins = inserts()
    for edge, rot in (("top", 0), ("left", 90), ("bottom", 180), ("right", 270)):
        for mirror in (False, True):
            hits = []
            for x, y in ins:  # back to piece coordinates
                for a in range(1, 170):
                    for u in (PITCH / 2 + 79.0, PITCH / 2 + 87.0):
                        if _edge_point(a, u, rot, mirror) == (round(x, 3), round(y, 3)):
                            hits.append((float(a), u))
            assert len(hits) == 1, (edge, mirror, hits)
            res.append((f"{edge}-{'b' if mirror else 'a'}", hits[0], rot, mirror))
    return res


def halo_variants():
    return sorted({bore for _, bore, _, _ in halo_layout()})


def halo_fix_points():
    return [_edge_point(a, HALO_FIX_U, rot, mir) for _, _, rot, mir in halo_layout() for a in HALO_FIX]


def halo_strip_envelope():
    """Strip in the top-right channel: the measured sleeve, a full 10.0 x 2.63 mm rectangle."""
    w, t = 10.0, 2.63
    f = HALO["floor"]
    m = _halo_map
    pts = [m(-w / 2, f), m(w / 2, f), m(w / 2, f + t), m(-w / 2, f + t)]
    return _uz_prism(pts, HALO_SPAN[0] + 2, HALO_SPAN[1] - 2)


def halo_bores():
    return {(round(x, 3), round(y, 3)) for _, (a, u), rot, mir in halo_layout() for x, y in [_edge_point(a, u, rot, mir)]}


# --- Hanging rails on the two existing wall screws (#171) -------------------------------------
# The wall already has two level countersunk screws in plugs, about 260 mm apart. The owner set
# their heads 10 mm off the wall (8.8 mm head, 5.2 mm thick, 4.37 mm shank, measured; #170). Each
# printed rail has a keyhole plate between head and wall: push the heads through the round entry
# holes, let the display drop, and the shanks ride up the slots until the slot tops rest on them.
# Taking it off needs a deliberate lift of about 10 mm. Two bumpers at the bottom hold the display
# parallel to the wall. Rails: M3 x 20 from the plywood's inner face; bumpers M3 x 12.
WS = v07.WALL_SCREW
RAIL_X = v07.RAIL_X_IN, v07.RAIL_X_OUT  # quadrant-local along +sx: -88..60
RAIL_WEB_Y = v07.RAIL_WEB_Y  # quadrant-local, 40..48
RAIL_LIP_Y0 = v07.RAIL_LIP_Y0  # 26: slot top, rests on the shank
RAIL_LIP_T = v07.RAIL_LIP_T
RAIL_SCREWS_X = (-55.0, -30.0, 42.0)  # rail-local; heads clear the ribbon corridor and power plugs
RAIL_SCREW_L = 20.0
KH_SLOT = 6.5  # shank 4.37: +-1 mm for the screw spacing, head 8.8 still bears 1.1 mm each side
KH_ENTRY = 11.0  # head 8.8 passes with +-1.1 mm
KH_DROP = 12.0  # entry centre below the slot's top circle
KH_PAD = 4.5  # material beside the keyhole; the entry is open at the bottom (clears the pod)
BUMPERS = [(-160.0, -150.0), (160.0, -150.0)]
BUMPER_D = v07.BUMPER["d"]


def rail_z():
    lip_front = Z_WALL - WS["head_gap"]  # bears on the head's underside
    return lip_front, lip_front + RAIL_LIP_T


def keyhole_x(sx):
    """Quadrant-local x of the keyhole in the top quadrant sx."""
    return sx * (WS["spacing"] / 2 - PITCH / 2)


def keyhole_y():
    """(slot top circle centre, entry centre), quadrant-local."""
    top = RAIL_LIP_Y0 - KH_SLOT / 2
    return top, top - KH_DROP


def build_rail(sx):
    """Rail for the top quadrant sx, quadrant-local XY, assembly Z."""
    lip_front, back = rail_z()
    x0, x1 = sx * RAIL_X[0], sx * RAIL_X[1]
    rail = box(x0, x1, RAIL_WEB_Y[0], RAIL_WEB_Y[1], Z_PLY, back)
    rail = rail.union(box(x0, x1, RAIL_LIP_Y0, RAIL_WEB_Y[1], lip_front, back))
    ym = sum(RAIL_WEB_Y) / 2
    for x in RAIL_SCREWS_X:
        rail = rail.cut(cyl(sx * x, ym, M3_PILOT, Z_PLY, Z_PLY + RAIL_SCREW_L - PLY_T + 0.5))
    kx = keyhole_x(sx)
    top, entry = keyhole_y()
    hw = KH_ENTRY / 2 + KH_PAD
    rail = rail.union(box(kx - hw, kx + hw, entry, RAIL_LIP_Y0 + 1.0, lip_front, back))
    hole = cyl(kx, top, KH_SLOT, lip_front, back).union(cyl(kx, entry, KH_ENTRY, lip_front, back))
    hole = hole.union(box(kx - KH_SLOT / 2, kx + KH_SLOT / 2, entry, top, lip_front, back))
    return rail.cut(hole)


def rail_screws():
    y = PITCH / 2 + sum(RAIL_WEB_Y) / 2
    return [(sx * (PITCH / 2 + x), y) for sx in (-1, 1) for x in RAIL_SCREWS_X]


def wall_screw_y():
    return PITCH / 2 + RAIL_LIP_Y0 - WS["shank_d"] / 2  # shank top touches the slot top


def wall_screws(shift=0.0, lift=0.0):
    """[(name, shape)] measured countersunk wall screws at their set 10 mm gap; shift and lift move
    the screws relative to the display (lift > 0: display raised, screws lower in its frame)."""
    out = []
    y = wall_screw_y() - lift
    for s in (-1, 1):
        x = s * WS["spacing"] / 2 + shift
        out.append((f"wall screw shank {s}", cyl(x, y, WS["shank_d"], Z_WALL - WS["head_gap"], Z_WALL)))
        out.append((f"wall screw head {s}", cq.Workplane(obj=cq.Solid.makeCone(
            WS["head_d"] / 2, WS["shank_d"] / 2, WS["head_t"],
            cq.Vector(x, y, Z_WALL - WS["head_gap"] - WS["head_t"])))))
    return out


def build_bumper(x, y):
    b = cyl(x, y, BUMPER_D, Z_PLY, Z_WALL).edges(">Z").chamfer(1.0)
    return b.cut(cyl(x, y, M3_PILOT, Z_PLY, Z_PLY + 12.0 - PLY_T + 0.5))


# --- Screws -----------------------------------------------------------------------------------
def inside_screws():
    """[(name, x, y, length, head)] M3 from the plywood's inner face into printed pilots."""
    out = [(f"halo fix {x:.0f},{y:.0f}", x, y, 12.0, M3_BUTTON) for x, y in halo_fix_points()]
    out += [(f"pod {x:.0f},{y:.0f}", x, y, 12.0, M3_BUTTON) for x, y in pod_screws()]
    out += [(f"bumper {x:.0f},{y:.0f}", x, y, 12.0, M3_BUTTON) for x, y in BUMPERS]
    rail_head = (RAIL_WASHER[0], M3_PAN[1] + RAIL_WASHER[1])
    out += [(f"rail {x:.0f},{y:.0f}", x, y, RAIL_SCREW_L, rail_head) for x, y in rail_screws()]
    return out


def panel_screws():
    """[(name, x, y, head seat z, washer?)]: M3 x 30, ISO 7380 head."""
    bores = halo_bores()
    out = []
    for x, y in inserts():
        tag = " (through halo)" if (round(x, 3), round(y, 3)) in bores else ""
        out.append((f"panel screw {x:.0f},{y:.0f}{tag}", x, y, Z_PLY + WASHER[1], True))
    return out


def screw_shapes():
    """[(name, shape)]: everything of the screws outside the printed pilots and the inserts."""
    out = []
    for name, x, y, seat, washer in panel_screws():
        out.append((name + " shank", cyl(x, y, 2.9, Z_INSERT, seat)))
        out.append((name + " head", cyl(x, y, M3_BUTTON[0], seat, seat + M3_BUTTON[1])))
        if washer:
            out.append((name + " washer", cyl(x, y, WASHER[0], Z_PLY, seat)))
    for name, x, y, length, (hd, ht) in inside_screws():
        out.append((f"inside screw {name} head", cyl(x, y, hd, Z_CEIL - ht, Z_CEIL)))
        out.append((f"inside screw {name} shank", cyl(x, y, 2.9, Z_CEIL, Z_PLY)))
    return out


def screw_checks():
    """{what: (tip z, thread engagement mm)}."""
    out = {}
    tip = Z_PLY + WASHER[1] - PANEL_SCREW_L
    out["panel M3 x 30 (washer)"] = (tip, Z_INSERT - tip)
    out["inside M3 x 12 (halo, pod, bumpers)"] = (Z_PLY + 12.0 - PLY_T, 12.0 - PLY_T)
    grip = RAIL_SCREW_L - PLY_T - RAIL_WASHER[1]
    out["inside M3 x 20 (rails)"] = (Z_PLY + grip, grip)
    return out


# --- Front: aluminium frame, diffuser and the screw clamps -----------------------------------
# boesner Pears PE124040 measured by the owner (2026-12-09, calipers and a depth rod): 18.8 deep,
# lip edge 9.8 and hanging edge 4.7 in from the outside, hanging edge 4.4 long, back pocket ~3
# wide, front ridge ~4 tall on the same line as the hanging edge, depth rod 17 from the back face
# to the lip's inner face. The 3 mm diffuser lies on the lip and on the LED tips (z -3..0); the
# delivered 399 mm sheet drops in between the ridges.
FRAME = dict(out=205.2, ridge=200.4, edge_t=0.8, lip_edge=195.4, z_front=-4.8, z_lip=-3.0, z_back=14.0,
             flange_t=0.9, z_hang=9.6, ridge_h=4.0, wall_t=0.9)
DIFFUSER = (399.0, 3.0)
# Screw clamps in the ~8.6 mm gap between the panel edges (191.8) and the hanging edge (200.4),
# two per edge (design picked by the gpt-6.2-sol comparison, 2026-12-09): a printed shoe presses the
# panel rim through a soft pad; an M3 screw through a slot in the shoe pulls a tapped steel tab up
# against the underside of the hanging edge. The screw takes up any depth error, nothing on the
# frame is drilled, and the head drops into a recess at the outer end of the slot, so a tightened
# tab cannot slide back in. The frame's own spring clips are unused (rivet ~45 mm in, over the panels).
CLAMP_AT = 96.0  # along the edge from the centre: the middle of each panel edge, clear of the tubes
CLAMP_LEN = 18.0  # shoe along the edge
CLAMP_TAB = (10.0, 7.0, 2.0)  # steel tab cut from 10 x 2 flat bar: along the edge, outward, thick
CLAMP_TAB_HOLE = 2.6  # M3 thread centre from the tab's inner end: 1.1 mm of steel past the thread
CLAMP_SCREW_U = (194.8, 197.8)  # screw axis: retracted (tab 1.2 inside the hanging edge), engaged (tab 1.0 past it)
CLAMP_SCREW = (16.0, 6.0, 2.4)  # M3 x 16 pan head (DIN 7985): length, largest head diameter, head height
CLAMP_SLOT_W = 3.6
CLAMP_RECESS = (6.6, 1.2, 0.4)  # head pocket at the engaged end: diameter, depth, chamfer at its mouth
CLAMP_IN = 192.2  # cheeks' inner face, 0.4 off the panel edges: locates the shoe
CLAMP_FOOT_IN = 188.3  # foot over the panel rim
CLAMP_LOW_OUT = 199.2  # everything below the frame back stays 1.2 inside the hanging edge
CLAMP_PLATE_OUT = 202.6  # the plate is behind the frame back (3 mm clear), so it may reach further out
CLAMP_PAD = 1.0  # felt or rubber pad (or a layer of foam tape) under the foot
CLAMP_HEEL = 1.4  # bare heel underside this far behind the measured hanging edge's bottom; printed shims
CLAMP_SHIMS = (0.4, 1.0)  # plate 1 has 16 each; a separate top-up supplies 16 more thin shims
# Starting stack before pad compression. Measure the actual gap at each shoe before bonding.
CLAMP_HEEL_GAP = 0.2
CLAMP_SHIM_NOMINAL = round(CLAMP_HEEL - CLAMP_HEEL_GAP, 2)
CLAMP_HEEL_END = 196.7  # heel reach outward (the slot keeps it clear of the engaged shank)
CLAMP_Z = dict(cheek=5.5, plate=17.0, seat=20.5, top=21.7)  # cheek bottoms, plate front, head seat, plate back


def clamp_tab_u(engaged=True):
    u = CLAMP_SCREW_U[1 if engaged else 0] - CLAMP_TAB_HOLE
    return u, u + CLAMP_TAB[1]


def build_clamp_shoe():
    """Top-edge shoe centred at x = 0, assembly position. The screw pulls the tab's outer end up
    against the hanging edge; the heel over its inner end keeps it from tilting more than a few
    degrees once shimmed to the real frame, and the cheeks keep it from turning."""
    L, z, cw = CLAMP_LEN / 2, CLAMP_Z, CLAMP_TAB[0] / 2 + 0.3
    pad_top = Z_INSERT + CLAMP_PAD
    s = box(-L, L, CLAMP_FOOT_IN, CLAMP_PLATE_OUT, z["plate"], z["top"])
    s = s.union(box(-L, L, CLAMP_FOOT_IN, CLAMP_IN, pad_top, z["plate"]))
    for a, b in ((-L, -cw), (cw, L)):
        s = s.union(box(a, b, CLAMP_IN, CLAMP_LOW_OUT, z["cheek"], z["plate"]))
    u0, u1 = CLAMP_SCREW_U
    s = s.union(box(-cw - 0.01, cw + 0.01, CLAMP_IN, CLAMP_HEEL_END, FRAME["z_hang"] + CLAMP_HEEL, z["plate"]))
    slot = box(-CLAMP_SLOT_W / 2, CLAMP_SLOT_W / 2, u0, u1, z["cheek"] - 1, z["top"] + 1)
    for u in (u0, u1):
        slot = slot.union(cyl(0, u, CLAMP_SLOT_W, z["cheek"] - 1, z["top"] + 1))
    s = s.cut(slot)
    d, depth, ch = CLAMP_RECESS
    s = s.cut(cyl(0, u1, d, z["seat"], z["top"] + 1))
    cone = cq.Solid.makeCone(d / 2, d / 2 + ch + 0.5, ch + 0.5, cq.Vector(0, u1, z["top"] - ch))
    return s.cut(cq.Workplane().add(cone))


def clamp_hardware(engaged=True, tab_top=None):
    """[(part, shape)] top edge at x = 0: tab, screw shank and head, heel shim (nominal), pad.
    Engaged: tab on the hanging edge, head in its recess. Loose: head on the plate, tab screwed on
    flush with the tip."""
    u0, u1 = clamp_tab_u(engaged)
    seat = CLAMP_Z["seat"] if engaged else CLAMP_Z["top"]
    tip = seat - CLAMP_SCREW[0]
    top = (FRAME["z_hang"] if engaged else tip + CLAMP_TAB[2]) if tab_top is None else tab_top
    w = CLAMP_TAB[0] / 2
    su = CLAMP_SCREW_U[1 if engaged else 0]
    L = CLAMP_LEN / 2
    return [("tab", box(-w, w, u0, u1, top - CLAMP_TAB[2], top)),
            ("shank", cyl(0, su, 2.9, tip, seat)),
            ("head", cyl(0, su, CLAMP_SCREW[1], seat, seat + CLAMP_SCREW[2])),
            ("heel shim", clamp_shim(CLAMP_SHIM_NOMINAL)),
            ("pad", box(-L, L, CLAMP_FOOT_IN, CLAMP_IN, Z_INSERT, Z_INSERT + CLAMP_PAD))]


def clamp_shim(t):
    """U-shaped shim under the heel (top edge at x = 0), open toward the slot's outer end."""
    cw, z1 = CLAMP_TAB[0] / 2 + 0.3, FRAME["z_hang"] + CLAMP_HEEL
    a = CLAMP_SLOT_W / 2 + 0.2
    u_end = CLAMP_HEEL_END - 0.2
    sh = box(-cw + 0.2, cw - 0.2, CLAMP_IN + 0.2, u_end, z1 - t, z1)
    return sh.cut(box(-a, a, CLAMP_SCREW_U[0] - 1.7, u_end + 1, z1 - t - 1, z1 + 1))  # clears the retracted shank


def clamp_layout():
    """[(name, angle about Z, x along the edge)]: two per edge."""
    return [(f"{side} {'a' if x < 0 else 'b'}", ang, x) for side, ang in (("top", 0), ("left", 90), ("bottom", 180),
                                                                          ("right", 270)) for x in (-CLAMP_AT, CLAMP_AT)]


def place_clamp(shape, ang, x, dz=0.0):
    return shape.translate((x, 0, dz)).rotate((0, 0, 0), (0, 0, 1), ang)


def _ring(r0, r1, z0, z1):
    return box(-r1, r1, -r1, r1, z0, z1).cut(box(-r0, r0, -r0, r0, z0, z1))


def build_frame():
    f = FRAME
    shape = _ring(f["lip_edge"], f["out"], f["z_front"], f["z_lip"])
    shape = shape.union(_ring(f["out"] - f["wall_t"], f["out"], f["z_lip"], f["z_back"]))
    shape = shape.union(_ring(f["ridge"], f["out"], f["z_back"] - f["flange_t"], f["z_back"]))
    shape = shape.union(_ring(f["ridge"], f["ridge"] + f["edge_t"], f["z_hang"], f["z_back"]))
    return shape.union(_ring(f["ridge"], f["ridge"] + f["edge_t"], f["z_lip"], f["z_lip"] + f["ridge_h"]))


def build_diffuser():
    h = DIFFUSER[0] / 2
    return box(-h, h, -h, h, FRAME["z_lip"], FRAME["z_lip"] + DIFFUSER[1])


# --- Plywood back -----------------------------------------------------------------------------
# --- Vents: a chimney through the gap under the plywood ---------------------------------------
# The boards' PCBs lie flat on the plywood, so holes over them would not move air. Instead a row
# near the bottom edge lets cool air in and a row near the top lets the warm air out into the gap
# behind the display; it rises past the boards on the way. Holes go wherever nothing sits on
# either face of the plywood (VENT_CLEAR around each).
VENT_D = 10.0
VENT_ROWS = (-165.0, 160.0)
VENT_STEP = 20.0  # leaves >= 10 mm of wood between holes
VENT_CLEAR = 2.0
HALO_INNER = 173.6  # inner edge of the halo pieces, from the centre


def _rect_dist(x, y, r):
    x0, x1, y0, y1 = r
    return math.hypot(max(x0 - x, 0, x - x1), max(y0 - y, 0, y - y1))


def vent_obstacles():
    """(rects, circles) global: everything on either face of the plywood a vent must clear."""
    rects = list(board_rects().values()) + [fuse_rect(n) for n in FUSES]
    rects += [wago_rect(*w) for w in WAGOS.values()]
    rects.append((POD["x0"], POD["x1"], POD["y0"], POD["y1"]))
    for sx in (-1, 1):
        cx, cy = quadrant_centre(sx, 1)
        b = build_rail(sx).val().BoundingBox()
        rects.append((cx + b.xmin, cx + b.xmax, cy + b.ymin, cy + b.ymax))
    circles = [(x, y, WASHER[0] / 2) for x, y in inserts()]
    circles += [(x, y, head[0] / 2) for _, x, y, _, head in inside_screws()]
    circles += [(x, y, TIE_HOLE / 2) for x, y in tie_holes()]
    circles += [(x, y, BUMPER_D / 2) for x, y in BUMPERS]
    return rects, circles


def vent_holes():
    rects, circles = vent_obstacles()
    r = VENT_D / 2 + VENT_CLEAR
    out = []
    n = int((HALO_INNER - r) // VENT_STEP)
    for y in VENT_ROWS:
        for i in range(-n, n + 1):
            x = i * VENT_STEP
            if abs(x) > HALO_INNER - r or abs(y) > HALO_INNER - r:
                continue
            if any(_rect_dist(x, y, q) < r for q in rects) or any(math.hypot(x - cx, y - cy) < r + cr for cx, cy, cr in circles):
                continue
            out.append((x, y))
    return out


def ply_holes():
    """[(x, y, what, d)] global."""
    holes = [(x, y, "panel screw", PLY_HOLE) for x, y in inserts()]
    holes += [(x, y, f"M3 {name.split()[0]}", PLY_HOLE if name.startswith("rail") else M3_CLEAR)
              for name, x, y, _, _ in inside_screws()]
    holes += [(x, y, "cable tie", TIE_HOLE) for x, y in tie_holes()]
    holes += [(x, y, "vent", VENT_D) for x, y in vent_holes()]
    return holes


def build_ply():
    ply = box(-E, E, -E, E, Z_CEIL, Z_PLY)
    x0, x1, y0, y1 = pod_window()
    ply = ply.cut(box(x0, x1, y0, y1, Z_CEIL, Z_PLY))
    for x, y, _, d in ply_holes():
        ply = ply.cut(cyl(x, y, d, Z_CEIL, Z_PLY))
    return ply
