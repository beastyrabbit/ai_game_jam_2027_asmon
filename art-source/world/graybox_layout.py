"""Layout of the playable core as plain boxes. Pure data, no Blender needed.

Box: centre, size, yaw and pitch in degrees. Pitch lifts the local +X end.
Every walkable measure comes from _bmad-output/spieldetails/raeume.md.
"""
import math

FLOOR, WALL, CEIL, RAMP, COVER, DOOR, RAIL, MACHINE, EGG = (
    "floor", "wall", "ceiling", "ramp", "cover", "door", "rail", "machine", "egg")

GALLERY = 6.0        # top of the gallery, two storeys
DOOR_W, DOOR_H = 5.0, 4.6
YARD_R, GALLERY_R, STAIR_R = 22.0, 17.0, 12.0
PORTER = (-46.0, 0.0)
PORTER_R = 16.0
NEST_TOP, NEST_Z = -6.0, -26.0
SHAFT = (-70.0, -9.0)
CAVE = (-22.0, -18.0)
CAVE_R, CAVE_H = 20.0, 20.0

# Car floor centre. Move without rotation, outside the cave and above its southern rim.
LIFT_PATH = [(8, -18, NEST_Z), (8, -35, -6), (-46, -35, -6), (-46, -20, 0)]
CAR = ("nest_aufzug", "nest_einstieg", "nest_ausstieg")

boxes = []
markers = []


def box(zone, kind, center, size, yaw=0.0, pitch=0.0):
    boxes.append(dict(zone=zone, kind=kind, center=tuple(center), size=tuple(size), yaw=yaw, pitch=pitch))


def span(zone, kind, x0, x1, y0, y1, z0, z1):
    box(zone, kind, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0))


def radial(zone, kind, c, angle, r0, r1, t0, t1, z0, z1):
    """Box in polar axes: r outwards from c, t along the tangent."""
    a = math.radians(angle)
    r, t = (r0 + r1) / 2, (t0 + t1) / 2
    x = c[0] + r * math.cos(a) - t * math.sin(a)
    y = c[1] + r * math.sin(a) + t * math.cos(a)
    box(zone, kind, (x, y, (z0 + z1) / 2), (r1 - r0, t1 - t0, z1 - z0), angle)


def slope(zone, kind, low, high, width, thick=0.5, lift=0.0):
    """Box whose top runs from point low to point high. lift moves it along its normal."""
    dx, dy, dz = (high[i] - low[i] for i in range(3))
    run = math.hypot(dx, dy)
    yaw, pitch = math.atan2(dy, dx), math.atan2(dz, run)
    n = (-math.sin(pitch) * math.cos(yaw), -math.sin(pitch) * math.sin(yaw), math.cos(pitch))
    c = [(low[i] + high[i]) / 2 + n[i] * (lift - thick / 2) for i in range(3)]
    box(zone, kind, c, (math.hypot(run, dz), width, thick), math.degrees(yaw), math.degrees(pitch))


def marker(kind, name, x, y, z, **extra):
    markers.append(dict(kind=kind, name=name, pos=(x, y, z), **extra))


def wall_line(zone, axis, at, out, a0, a1, z0, z1, openings=(), t=1.0):
    """Wall on a room side. openings: (centre, width, bottom, top)."""
    lo, hi = (at, at + t) if out > 0 else (at - t, at)

    def put(b0, b1, c0, c1):
        if b1 - b0 > 0.01 and c1 - c0 > 0.01:
            if axis == "x":
                span(zone, WALL, lo, hi, b0, b1, c0, c1)
            else:
                span(zone, WALL, b0, b1, lo, hi, c0, c1)
    pos = a0
    for centre, width, bottom, top in sorted(openings):
        put(pos, centre - width / 2, z0, z1)
        put(centre - width / 2, centre + width / 2, z0, bottom)
        put(centre - width / 2, centre + width / 2, top, z1)
        pos = centre + width / 2
    put(pos, a1, z0, z1)


def room(zone, x0, x1, y0, y1, z, h, n=(), s=(), e=(), w=(), floor=True, roof=True):
    if floor:
        span(zone, FLOOR, x0 - 1, x1 + 1, y0 - 1, y1 + 1, z - 1, z)
    if roof:
        span(zone, CEIL, x0 - 1, x1 + 1, y0 - 1, y1 + 1, z + h, z + h + 0.5)
    wall_line(zone, "y", y1, 1, x0 - 1, x1 + 1, z, z + h, n)
    wall_line(zone, "y", y0, -1, x0 - 1, x1 + 1, z, z + h, s)
    wall_line(zone, "x", x1, 1, y0, y1, z, z + h, e)
    wall_line(zone, "x", x0, -1, y0, y1, z, z + h, w)


def round_wall(zone, c, r, n, z0, z1, openings=None, t=1.0):
    """Regular polygon with flat inner faces at distance r. openings: angle -> [(width, bottom, top)]."""
    step = 360 / n
    half = (r + t) * math.tan(math.radians(step / 2))
    for k in range(n):
        a = k * step
        holes = (openings or {}).get(a)
        if not holes:
            radial(zone, WALL, c, a, r, r + t, -half, half, z0, z1)
            continue
        z = z0
        for width, bottom, top in sorted(holes, key=lambda o: o[1]):
            if bottom > z:
                radial(zone, WALL, c, a, r, r + t, -half, half, z, bottom)
            radial(zone, WALL, c, a, r, r + t, -half, -width / 2, bottom, top)
            radial(zone, WALL, c, a, r, r + t, width / 2, half, bottom, top)
            z = top
        radial(zone, WALL, c, a, r, r + t, -half, half, z, z1)


def build():
    boxes.clear()
    markers.clear()
    O = (0.0, 0.0)
    door = (DOOR_W, 0, DOOR_H)

    # Forecourt and 1: entrance hall, very high and narrow, hole in the roof.
    span("vorplatz", FLOOR, -58, -18, 63, 88, -1, 0)
    room("raum1_eingangshalle", -43, -33, 32, 62, 0, 18, n=[(-38, 6, 0, 8)],
         e=[(38, DOOR_W, 0, DOOR_H)], w=[(36.5, 7.4, 0, DOOR_H)], roof=False)
    for y0, y1 in ((31, 42), (50, 63)):
        span("raum1_eingangshalle", CEIL, -44, -32, y0, y1, 18, 18.5)
    span("raum1_eingangshalle", COVER, -39, -37, 46, 52, 0, 1.3)     # fallen roof, two lanes of 4 m
    span("raum1_eingangshalle", COVER, -43, -41.6, 54, 57, 0, 2.5)
    span("raum1_eingangshalle", COVER, -34.4, -33, 42, 45, 0, 2.5)
    span("raum1_eingangshalle", FLOOR, -33, -26, 35, 41, -1, 0)
    span("raum1_eingangshalle", WALL, -32, -27, 40.5, 41.5, 0, DOOR_H)
    span("raum1_eingangshalle", WALL, -32, -27, 34.5, 35.5, 0, DOOR_H)
    span("raum1_eingangshalle", CEIL, -32, -27, 34.5, 41.5, DOOR_H, DOOR_H + 0.5)

    # 2: room with the light that needs no cable.
    room("raum2_licht", -26, -10, 30, 46, 0, 7, w=[(38, *door)], e=[(38, *door)])
    span("raum2_licht", COVER, -18.6, -17.4, 32.6, 33.8, 0, 1.0)     # the light stands here
    span("raum2_licht", COVER, -22, -19, 41.5, 42.7, 0, 1.2)
    span("raum2_licht", COVER, -15.5, -14.3, 40.8, 43.8, 0, 1.2)
    span("raum2_licht", COVER, -24.5, -23, 31, 34, 0, 2.5)

    # 3: narrow corridor with pockets in the walls, then the choice: stairs up or passage below.
    up, low = 75, 60
    cy0, cy1 = 35.5, 40.5
    def at_wall(angle, off=0.0, y=cy0):
        a = math.radians(angle)
        return (y - off * math.cos(a)) / math.sin(a)
    def gap(angle):
        a = math.radians(angle)
        return (at_wall(angle) * math.cos(a), DOOR_W / math.sin(a), 0, 4.5)
    pockets = [-4, 4, 16]
    room("raum3_gang", -9, 26, cy0, cy1, 0, 4.5, w=[(38, DOOR_W, 0, 4.5)],
         s=[(-5, 3, 0, 3), gap(up), gap(low)], n=[(x, 3, 0, 3) for x in pockets])
    for x, d in [(x, 1) for x in pockets] + [(-5, -1)]:
        y = cy1 if d > 0 else cy0
        a, b = sorted((y + d, y + d * 3.5))
        span("raum3_gang", FLOOR, x - 1.5, x + 1.5, min(y, b) if d > 0 else a, b if d > 0 else y, -1, 0)
        span("raum3_gang", WALL, x - 2, x + 2, *sorted((y + d * 3.5, y + d * 4)), 0, 3)
        for s in (-1, 1):
            span("raum3_gang", WALL, *sorted((x + s * 1.5, x + s * 2)), a, b, 0, 3)
        span("raum3_gang", CEIL, x - 2, x + 2, a, b, 3, 3.5)
    for angle, zone in ((up, "raum4a_aufgang"), (low, "raum4b_durchgang")):
        top = 11.0 if angle == up else 4.5
        for s in (-1, 1):
            r1 = at_wall(angle, s * (DOOR_W / 2 + 0.5), cy0 - 0.15)
            radial(zone, WALL, O, angle, YARD_R + 0.9, r1, *sorted((s * DOOR_W / 2, s * (DOOR_W / 2 + 1))), -0.1, top)
    near, far = at_wall(low, 2.5), at_wall(low, -2.5)
    radial("raum4b_durchgang", FLOOR, O, low, YARD_R - 0.5, far, -2.5, 2.5, -1, -0.005)
    radial("raum4b_durchgang", CEIL, O, low, YARD_R + 1, far, -3, 3, 4.5, 5)
    u = (math.cos(math.radians(up)), math.sin(math.radians(up)))
    foot, head = at_wall(up, 2.5), 24.5
    p = lambda r, z: (u[0] * r, u[1] * r, z)
    radial("raum4a_aufgang", FLOOR, O, up, foot - 0.2, at_wall(up, -2.5), -2.5, 2.5, -1, -0.005)
    slope("raum4a_aufgang", RAMP, p(foot, 0), p(head, GALLERY), DOOR_W)
    radial("raum4a_aufgang", FLOOR, O, up, YARD_R - 0.1, head + 0.1, -2.5, 2.5, GALLERY - 0.6, GALLERY)
    slope("raum4a_aufgang", CEIL, p(foot + 0.5, 4.5), p(head, GALLERY + 4.6), DOOR_W + 1, 0.4, 0.4)
    radial("raum4a_aufgang", CEIL, O, up, YARD_R + 1, head + 0.3, -3, 3, GALLERY + 4.6, GALLERY + 5)

    # 4: courtyard. Round, gallery at 6 m, one curved stair, floating machine in the middle.
    z4 = "raum4_innenhof"
    span(z4, FLOOR, -23, 23, -23, 23, -1, 0)
    high = (DOOR_W, GALLERY, GALLERY + DOOR_H)
    round_wall(z4, O, YARD_R, 24, 0, 16, {0: [door], low: [door], 180: [door], 270: [door], up: [high], 315: [high],
                                        285: [(3, GALLERY, GALLERY + 3)]})
    half = YARD_R * math.tan(math.radians(7.5))
    for k in range(24):
        a = k * 15
        radial(z4, FLOOR, O, a, GALLERY_R, YARD_R, -half, half, GALLERY - 0.6, GALLERY)
        if a != 180:
            e = GALLERY_R * math.tan(math.radians(7.5))
            radial(z4, RAIL, O, a, GALLERY_R, GALLERY_R + 0.2, -e, e, GALLERY, GALLERY + 1.1)
        if k % 2:       # posts at 15, 45, 75 ... keep every gate free
            radial(z4, COVER, O, a, 17.3, 18.3, -0.5, 0.5, 0, GALLERY - 0.6)
    e = GALLERY_R * math.tan(math.radians(7.5))
    radial(z4, FLOOR, O, 180, STAIR_R, GALLERY_R, -e, e, GALLERY - 0.6, GALLERY)
    i = STAIR_R * math.tan(math.radians(7.5))
    radial(z4, RAIL, O, 180, STAIR_R, STAIR_R + 0.2, -i, i, GALLERY, GALLERY + 1.1)
    radial(z4, RAIL, O, 172.5, STAIR_R, GALLERY_R, -0.1, 0.1, GALLERY, GALLERY + 1.1)
    start, sweep, parts = 187.5, 45.0, 9
    pt = lambda r, a, z: (r * math.cos(math.radians(a)), r * math.sin(math.radians(a)), z)
    h = lambda a: GALLERY * (1 - (a - start) / sweep)
    mid = (STAIR_R + GALLERY_R) / 2
    for k in range(parts):
        a0, a1 = start + k * 5, start + (k + 1) * 5
        slope(z4, RAMP, pt(mid, a1, h(a1)), pt(mid, a0, h(a0)), 5.0, 0.4)
        fill = h(a1) - 0.35
        if fill > 0.1:
            w = GALLERY_R * math.tan(math.radians(2.5))
            radial(z4, COVER, O, (a0 + a1) / 2, STAIR_R + 0.05, GALLERY_R - 0.05, -w, w, 0, fill)
        for r in (STAIR_R + 0.1, GALLERY_R - 0.1):
            slope(z4, RAIL, pt(r, a1, h(a1)), pt(r, a0, h(a0)), 0.2, 1.1, 1.1)
    for z0, z1, w in ((4.6, 7, 1.4), (7, 10, 2.8), (10, 19, 3.8)):
        box(z4, MACHINE, (0, 0, (z0 + z1) / 2), (w, w, z1 - z0), 45)
    for r, z in ((6.5, 9), (9, 12)):
        w = (r + 0.9) * math.tan(math.radians(11.25))
        for k in range(14):
            radial(z4, MACHINE, O, k * 22.5, r, r + 0.9, -w, w, z, z + 0.7)
    for x, y, sx, sy, sz in ((9.5, 6.5, 4, 3, 2.2), (9.5, -1, 3, 4, 1.3), (-1, -6, 4, 2.5, 1.3),
                             (3, -11, 5, 2.5, 2.2), (-5, 3, 2, 2, 1.1)):
        box(z4, COVER, (x, y, sz / 2), (sx, sy, sz))
    for x, y in ((-7, 12.5), (13, 9), (12.5, -9.5), (-4, -15)):
        box(z4, COVER, (x, y, 7), (1.2, 1.2, 14), 45)
    for a, name in ((0, "sperre_osttor"), (270, "sperre_suedtor")):
        radial(name, DOOR, O, a, YARD_R + 0.2, YARD_R + 0.8, -2.5, 2.5, 0, DOOR_H)
        for s in (-1, 1):
            radial(z4, WALL, O, a, YARD_R + 1, YARD_R + 5, *sorted((s * 2.5, s * 3)), 0, DOOR_H)
        radial(z4, FLOOR, O, a, YARD_R + 1, YARD_R + 5, -3, 3, -1, 0)
        radial(z4, CEIL, O, a, YARD_R + 1, YARD_R + 5, -3, 3, DOOR_H, DOOR_H + 0.5)
    # Secret niche behind the gallery.
    radial(z4, FLOOR, O, 285, YARD_R, YARD_R + 4, -2, 2, GALLERY - 0.6, GALLERY)
    radial(z4, WALL, O, 285, YARD_R + 3.5, YARD_R + 4, -2, 2, GALLERY, GALLERY + 3)
    for s in (-1, 1):
        radial(z4, WALL, O, 285, YARD_R + 1, YARD_R + 4, *sorted((s * 1.5, s * 2)), GALLERY, GALLERY + 3)
    radial(z4, CEIL, O, 285, YARD_R + 1, YARD_R + 4, -2, 2, GALLERY + 3, GALLERY + 3.4)

    # 5: hall of The Porter. The floor between the pillars breaks open later.
    z5, (px, py) = "raum5_porter", PORTER
    span(z5, FLOOR, -30, -22, -3, 3, -1, -0.005)
    for s in (-1, 1):
        span(z5, WALL, -29, -23, *sorted((s * 2.5, s * 3)), 0, DOOR_H)
    span(z5, CEIL, -29, -23, -3, 3, DOOR_H, DOOR_H + 0.5)
    round_wall(z5, PORTER, PORTER_R, 16, 0, 9, {0: [door], 180: [door], 270: [door]})
    hx0, hx1, hy = px - 6, px + 6, 2.5
    span(z5, FLOOR, px - 17, px + 17, hy, 17, -1, 0)
    span(z5, FLOOR, px - 17, px + 17, -17, -hy, -1, 0)
    span(z5, FLOOR, px - 17, hx0, -hy, hy, -1, 0)
    span(z5, FLOOR, hx1, px + 17, -hy, hy, -1, 0)
    span(z5, CEIL, px - 17, px + 17, -17, 17, 9, 9.5)
    span("bodenplatte_porter", DOOR, hx0, hx1, -hy, hy, -0.5, 0)
    for sx in (-1, 1):
        for sy in (-1, 1):
            box(z5, COVER, (px + sx * 6.5, py + sy * 6.5, 4.5), (2.5, 2.5, 9), 45)

    # 6: last door, quarters, and the short way back to the entrance hall.
    z6 = "raum6_quartier"
    span(z6, FLOOR, -65, -62, -3, 3, -1, -0.005)
    for s in (-1, 1):
        span(z6, WALL, -64, -63, *sorted((s * 2.5, s * 3.5)), 0, DOOR_H)
    span(z6, CEIL, -64, -63, -3.5, 3.5, DOOR_H, DOOR_H + 0.5)
    span("letzte_tuer", DOOR, -62.8, -62.4, -2.5, 2.5, 0, DOOR_H)
    A, B = (-71.0, 14.0), (-43.0, 36.5)     # door centres of the way back
    yaw = math.atan2(B[1] - A[1], B[0] - A[0])
    wide = DOOR_W / math.sin(yaw)
    room(z6, -79, -65, -8, 14, 0, 5, e=[(0, *door)], n=[(A[0], wide, 0, DOOR_H)])
    zr = "rueckweg"
    ux, uy = math.cos(yaw), math.sin(yaw)
    def along(off, stop_y=None, stop_x=None):
        x, y = A[0] - uy * off, A[1] + ux * off
        return (stop_y - y) / uy if stop_y is not None else (stop_x - x) / ux
    deg = math.degrees(yaw)
    for s in (-1, 1):
        off = s * (DOOR_W / 2 + 0.5)
        radial(zr, WALL, A, deg, along(off, stop_y=14.3), along(off, stop_x=-43.3), *sorted((s * 2.5, s * 3.5)), -0.1, DOOR_H)
    r0, r1 = min(along(2.5, stop_y=14), along(-2.5, stop_y=14)), max(along(2.5, stop_x=-43), along(-2.5, stop_x=-43))
    radial(zr, FLOOR, A, deg, r0, r1, -2.5, 2.5, -1, -0.005)
    c0, c1 = max(along(2.5, stop_y=14), along(-2.5, stop_y=14)), min(along(3, stop_x=-43), along(-3, stop_x=-43))
    radial(zr, CEIL, A, deg, r0, r1, -3, 3, DOOR_H, DOOR_H + 0.5)
    span("tuer_rueckweg", DOOR, -43.6, -43.2, 36.5 - 3.7, 36.5 + 3.7, 0, DOOR_H)

    # Nest 1: broken floor and airlock.
    zs, t = "nest1_schleuse", NEST_TOP
    slope(zs, RAMP, (hx0, 0, t), (hx1, 0, 0), 5.0)
    for s in (-1, 1):
        span(zs, WALL, hx0, hx1 + 1, *sorted((s * 2.5, s * 3.5)), t - 1, -1)
    span(zs, WALL, hx1, hx1 + 1, -2.5, 2.5, t - 1, -1)
    sx = SHAFT[0]
    span(zs, FLOOR, sx, hx0, -4, 4, t - 1, t)
    span(zs, CEIL, sx, hx0, -4, 4, t + 4.6, t + 4.95)
    for s in (-1, 1):
        span(zs, WALL, sx, hx0, *sorted((s * 3, s * 4)), t, t + 4.6)
    for x in (-54, -66):
        for s in (-1, 1):
            span(zs, WALL, x - 0.5, x + 0.5, *sorted((s * 2.25, s * 3)), t, t + 4.6)
    span("schleusentor_oben", DOOR, -54.2, -53.8, -2.25, 2.25, t, t + 4.6)
    span("schleusentor_unten", DOOR, -66.2, -65.8, -2.25, 2.25, t, t + 4.6)

    # Nest 2: root shaft, one and a half turns down, 6 m wide.
    zw, turn, step = "nest2_wurzelschacht", 540, 10
    for k in range(turn // step):
        a0, a1 = 90 + k * step, 90 + (k + 1) * step
        f = lambda a: NEST_TOP + (NEST_Z - NEST_TOP) * (a - 90) / turn
        q = lambda r, a, z: (SHAFT[0] + r * math.cos(math.radians(a)), SHAFT[1] + r * math.sin(math.radians(a)), z)
        ra, rb = math.radians(a0), math.radians(a1)
        # Lengthen so neighbours overlap on the outer side.
        am, over = (a0 + a1) / 2, 1.34
        lo, hi = am + step / 2 * over, am - step / 2 * over
        slope(zw, RAMP, q(9, lo, f(lo)), q(9, hi, f(hi)), 6.0, 0.5)
        slope(zw, CEIL, q(9, lo, f(lo) + 5), q(9, hi, f(hi) + 5), 7.0, 0.4, 0.4)
        zc, w = f(am), 13 * math.tan(math.radians(step / 2))
        radial(zw, WALL, SHAFT, am, 12, 13, -w, w, zc - 0.9, zc + 5.3)
        w = 6 * math.tan(math.radians(step / 2))
        radial(zw, WALL, SHAFT, am, 5, 6, -w, w, zc - 0.9, zc + 5.3)

    # Nest 5: quiet corridor with the mural.
    zg, z = "nest5_wandbild", NEST_Z
    span(zg, FLOOR, -70, -41.5, -22, -14, z - 1, z)
    span(zg, CEIL, -70, -42, -22, -14, z + 6, z + 6.5)
    span(zg, WALL, -70, -42, -15, -14, z, z + 6)
    span(zg, WALL, -70, -42, -22, -21, z, z + 6)
    for y0, y1 in ((-22, -14),):
        span(zg, WALL, -70.5, -70, y0, y1, z + 5, z + 6.5)
    span("wandbild", DOOR, -62, -50, -15.15, -15, z + 0.8, z + 5)

    # Nest 6: cave of the Broodmother, 40 m wide, 20 m high, flat floor.
    zh, (cx, cyy) = "nest6_hoehle", CAVE
    span(zh, FLOOR, cx - 21, cx + 21, cyy - 21, cyy + 21, z - 1, z)
    round_wall(zh, CAVE, CAVE_R, 18, z, z + 12, {0: [(6, z, z + 5)], 180: [(6, z, z + 6)]})
    for k in range(18):
        a = k * 20
        q = lambda r, zz: (cx + r * math.cos(math.radians(a)), cyy + r * math.sin(math.radians(a)), zz)
        slope(zh, CEIL, q(20.6, z + 11.6), q(8, z + 20), 7.4, 0.5, 0.5)
    box(zh, CEIL, (cx, cyy, z + 20.25), (17.5, 17.5, 0.5))
    span(zh, FLOOR, cx + 20, cx + 27, cyy - 4, cyy + 4, z - 1, z - 0.005)
    span(zh, CEIL, cx + 21, cx + 27, cyy - 4, cyy + 4, z + 5, z + 5.5)
    # Fixed landing gates close the world even when the cabin is away.
    span("nest_sperre", DOOR, 4.3, 4.7, -21, -15, z, z + 5)
    span("porter_sperre", DOOR, -48.5, -43.5, -16.8, -16.4, 0, DOOR_H)
    cabin, entry, exit_gate = CAR
    span(cabin, FLOOR, 5, 11, -21, -15, z - 0.4, z)
    span(cabin, WALL, 5, 11, -21, -15, z + 4.6, z + 5)
    span(cabin, WALL, 10.5, 11, -21, -15, z, z + 4.6)
    span(cabin, WALL, 5, 11, -21, -20.5, z, z + 4.6)
    span(cabin, WALL, 5, 5.5, -15.5, -15, z, z + 4.6)
    span(entry, DOOR, 5, 5.5, -20.5, -15.5, z, z + 4.6)
    span(exit_gate, DOOR, 5.5, 10.5, -15.5, -15, z, z + 4.6)
    marker("lift", "Aufzug hinter den Eiern", *LIFT_PATH[0])
    marker("lift", "Ankunft beim Porter", *LIFT_PATH[-1])
    for s in (-1, 1):
        span(zh, WALL, cx + 21, cx + 27, *sorted((cyy + s * 3, cyy + s * 4)), z, z + 5)
    for a in (0, 120, 240):
        radial(zh, COVER, CAVE, a, 8.5, 11, -2, 2, z, z + 3.5)
        marker("safe", "Schutz beim Schrei", cx + 12.5 * math.cos(math.radians(a)), cyy + 12.5 * math.sin(math.radians(a)), z)
    for a in (45, 135, 225, 315):
        radial(zh, EGG, CAVE, a, 15.5, 18, -1.5, 1.5, z, z + 1.4)
    for s in (-1, 0, 1):
        span("nest_letzte_eier", EGG, cx + 23.5, cx + 24.7, cyy + s * 1.8 - 0.6, cyy + s * 1.8 + 0.6, z, z + 1.5)
    marker("boss", "Brutmutter, Phase 1 an der Decke", cx, cyy, z + 18)

    # Gameplay markers.
    marker("player", "Start auf dem Vorplatz", -38, 84, 0, yaw=-90)
    marker("player", "Start im Innenhof", 11, 17, 0, yaw=210)
    marker("player", "Start vor dem Nest", -32, 0, 0, yaw=180)
    groups = {
        "runner": [(-41, 44, 0), (-35, 43, 0), (-41, 36, 0), (-35, 53, 0), (-41, 50, 0), (-36, 34, 0),
                   (-24, 44, 0), (-12, 44, 0), (-12, 32, 0), (-20, 36, 0),
                   (-4, 43, 0), (4, 43, 0), (16, 43, 0), (-5, 33, 0),
                   (-10, 8, 0), (-10, -2, 0), (3, -6, 0), (9, -5, 0), (7, 5, 0), (0, 4, 0),
                   (17, 9, 6), (0, 19.5, 6), (-14, 13, 6), (17, -9, 6)],
        "spitter": [(-18, 44, 0)], "shepherd": [(-9.5, 0, 0)], "porter": [(-58, 0, 0)],
    }
    for kind, spots in groups.items():
        for x, y, zz in spots:
            marker("enemy", kind, x, y, zz)
    shaft_enemies = [("runner", a) for a in range(150, 600, 41)]
    shaft_enemies.extend([("runner", 130), ("spitter", 293), ("shepherd", 457), ("spitter", 601)])
    for kind, a in shaft_enemies:
        zz = NEST_TOP + (NEST_Z - NEST_TOP) * (a - 90) / turn
        marker("enemy", kind, SHAFT[0] + 9 * math.cos(math.radians(a)), SHAFT[1] + 9 * math.sin(math.radians(a)), zz)
    for name, x, y, zz in (("Nordtor", -38, 62, 4), ("Tuer zu Raum 2", -33, 38, 4.2), ("Licht ohne Kabel", -18, 33.2, 1.8),
                           ("Gang", -9, 38, 4), ("Aufgang Galerie", 9.5, 35.5, 4), ("Durchgang unten", 20.5, 35.5, 4),
                           ("Hof zum Porter", -22, 0, 4.2), ("Halle zur letzten Tuer", -62, 0, 4.2),
                           ("Rueckweg", -71, 14, 4.2), ("Schleuse", -54, 0, -1.8), ("Schacht", -66, 0, -1.8),
                           ("Wandbild", -56, -16, -21), ("Hoehle", -42, -18, -20.5), ("Letzte Eier", 2, -18, -22)):
        marker("light", name, x, y, zz)
    import exterior
    exterior.build()
    return boxes, markers


# Route used by the checks. Points lie on the floor.
ROUTE_LOW = [("Vorplatz", (-38, 84, 0)), ("1 Eingangshalle", (-38, 38, 0)), ("2 Licht", (-18, 38, 0)),
             ("3 Gang", (20, 38, 0)), ("4 Innenhof", (11, 19, 0)), ("Ausgang Hof", (-22, 0, 0)),
             ("5 Porter", (-36, 0, 0)), ("6 Quartier", (-70, 0, 0)), ("Rückweg in Halle 1", (-40, 37, 0))]
ROUTE_HIGH = [("3 Gang", (-5, 38, 0)), ("Galerie", (5.05, 18.8, 6)), ("Treppe oben", (-14.5, 0, 6)),
              ("Treppe unten", (-8.0, -13.0, 0)), ("Ausgang Hof", (-22, 0, 0))]
ROUTE_NEST = [("5 Porter", (-36, 0, 0)), ("Schleuse", (-60, 0, -6)), ("Schacht oben", (-71, 0, -6)),
              ("Wandbild", (-60, -18, -26)), ("Höhle", (-40, -18, -26)), ("Letzte Eier", (1, -18, -26))]
