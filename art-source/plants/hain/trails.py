"""Conform road sections and their verges to the same height query as the player."""

from math import ceil, exp
from bisect import bisect_right

exec((src / "hain/trackside.py").read_text())


@lru_cache(None)
def track_material(water):
    m = shader("Weglache" if water else "Wegboden", rough=0.186 if water else 0.83)
    col = node("VertexColor")
    col.layer_name = "Earth"
    n = turbulence(4 if water else 29)
    setin(
        bs,
        0,
        mix(remap(n, 0.28, 0.72), tint(col.outputs[0], (0.52,) * 3), col.outputs[0]),
    )
    setin(bs, "Normal", relief(turbulence(3), 0.073 if water else 0.42))
    if water:
        setin(bs, "Coat Weight", 0.19)
        setin(bs, "Coat Roughness", 0.155)
    if not water:
        cells = node("TexVoronoi", tile(23))
        cells.feature = "DISTANCE_TO_EDGE"
        setin(cells, "Scale", 1)
        cracks = remap(cells.outputs["Distance"], 0.002, 0.024)
        ground = tex("forest_floor", "diff", tile(135))
        grain = node("MixRGB", 1, col.outputs[0], tint(ground, (4.1, 4.6, 5.3)))
        grain.blend_type = "MULTIPLY"
        setin(bs, 0, mix(0.68, col.outputs[0], grain.outputs[0]))
        setin(bs, "Specular IOR Level", 0.13)
        setin(
            bs,
            "Normal",
            relief(
                tex("forest_floor", "disp", tile(135)),
                1.07,
                relief(cracks, 0.075, relief(turbulence(4), 0.52)),
            ),
        )
    return m


@lru_cache(None)
def game_trail():
    m = shader("Wildspur")
    c = node("VertexColor")
    c.layer_name = "Earth"
    grain = node("MixRGB", 1, c.outputs[0], tint(coat("T_Wildspur"), (2.7,) * 3))
    grain.blend_type = "MULTIPLY"
    setin(bs, 0, grain.outputs[0])
    return m


@lru_cache(None)
def fallen():
    m = shader("Streulaub")
    c = node("VertexColor")
    c.layer_name = "Earth"
    grain = node("MixRGB", 1, c.outputs[0], tint(coat("T_Organe"), (2.35,) * 3))
    grain.blend_type = "MULTIPLY"
    setin(bs, 0, grain.outputs[0])
    return m


@lru_cache(None)
def board_material():
    m = shader("Wegbohle", rough=0.71)
    col = node("VertexColor")
    col.layer_name = "Earth"
    bark = node("TexImage")
    bark.image = bpy.data.images.load(
        str(base / "detail/T_Rinde_Farbe.png"), check_existing=True
    )
    grain = node("MixRGB", 1, col.outputs[0], tint(bark.outputs[0], (11,) * 3))
    grain.blend_type = "MULTIPLY"
    setin(bs, 0, mix(0.8, col.outputs[0], grain.outputs[0]))
    setin(bs, "Normal", relief(bark.outputs[0], 0.73, relief(turbulence(4), 0.15)))
    return m


@lru_cache(None)
def flagstone():
    m = shader("Wegstein", rough=0.8)
    col = node("VertexColor")
    col.layer_name = "Earth"
    texel = node("TexImage")
    texel.image = bpy.data.images.load(
        str(dest / "T_Wegstein.png"), check_existing=True
    )
    grain = node("MixRGB", 1, col.outputs[0], tint(texel.outputs[0], (3.55,) * 3))
    grain.blend_type = "MULTIPLY"
    setin(bs, 0, grain.outputs[0])
    setin(bs, "Normal", relief(texel.outputs[0], 0.57))
    return m


def route_frame(route):
    points = [V((a, b, 0)) for a, b in route]
    lengths = [0.0]
    axes = []
    for a, b in zip(points, points[1:]):
        lengths.append(lengths[-1] + (b - a).length)
        axes.append((b - a).normalized())

    def frame(s):
        i = max(0, min(len(axes) - 1, bisect_right(lengths, s) - 1))
        p = points[i] + axes[i] * (s - lengths[i])
        for j in (i, i + 1):
            if 0 < j < len(axes) and abs(s - lengths[j]) < 6:
                t = (s - lengths[j] + 6) / 12
                a, b = axes[j - 1], axes[j]
                return points[j] + 6 * (b * t * t - a * (1 - t) ** 2), (
                    a * (1 - t) + b * t
                ).normalized()
        return p, axes[i]

    return lengths[-1], frame


def track_sections():
    # Surface changes follow the approach to the fort, fork and wetland.
    styles = [
        [(0, "Platten")],
        [(0, "Lehm"), (0.54, "Wild")],
        [(0, "Wild"), (0.65, "Platten")],
        [
            (0, "Platten"),
            (0.094, "Lehm"),
            (0.265, "Bohlen"),
            (0.39, "Wurzeln"),
            (0.56, "Lehm"),
            (0.73, "Bohlen"),
            (0.83, "Wurzeln"),
        ],
        [(0, "Platten"), (0.38, "Lehm")],
    ]
    for route_id, (route, margin) in enumerate(read(dest / "Wege.json")):
        # landing.py already supplies the 17 collision-bearing ramp segments,
        # their drainage grates and the landing deck. Keep the four pads clear.
        if route_id in (0, 4):
            continue
        length, frame = route_frame(route)
        stops = styles[route_id] + [(1, "")]
        for (f, kind), (end, _) in zip(stops, stops[1:]):
            start = f * length
            finish = end * length
            # Distance along the route to the outside of its foundation, plus
            # room for the lateral projection of the shoulder at oblique exits.
            start = max(start, {1: 42, 2: 67, 3: 21, 4: 18}[route_id])
            if route_id == 2:
                finish = min(finish, length - 6)
            parts = ceil((finish - start) / 42)
            for part in range(parts):
                lo = start + (finish - start) * part / parts
                hi = start + (finish - start) * (part + 1) / parts
                key = f"SM_Weg_{kind}_{route_id}_{round(lo)}"
                p, _ = frame((lo + hi) / 2)
                center = V((p.x, p.y, terrain.height(p.x, p.y)))
                yield (
                    key,
                    center,
                    section(key, kind, frame, center, lo, hi, start, finish, margin),
                )


def section(key, kind, frame, center, lo, hi, start, finish, margin):
    rng = Random(key)
    rand = rng.uniform
    vs, fs, colors, slots = [], [], [], []
    grain_uv = {}
    litter_uv = {}
    base_width = {
        "Platten": 2.27,
        "Lehm": 2.05,
        "Bohlen": 1.58,
        "Wurzeln": 1.18,
        "Wild": 0.41,
    }[kind]
    earth = (0.18, 0.096, 0.054)
    moss = (0.097, 0.143, 0.041)
    stone = (0.275, 0.237, 0.194)
    wood = (0.31, 0.153, 0.066)
    dark = (0.042, 0.024, 0.021)

    def tone(col, k):
        return tuple(v * k for v in col)

    def stray(s):
        return (
            min(1, max(0, min(s - start, finish - s) / 4))
            * (0.78 * sin(s * 0.42) + 0.4 * sin(0.68 * s))
            if kind == "Wild"
            else 0
        )

    def width(s):
        if kind == "Wild":
            return (
                0.396
                + 0.066 * sin(s * 0.88)
                + 0.047 * cos(s * 2.35)
                + 1.55 * max(0, 1 - min(s - start, finish - s) / 3.3) ** 2
            )
        fade = min(1.0, max(0.0, min(s - start, finish - s) / 5))
        return (
            1.94
            + (base_width - 1.94) * fade
            + 0.11 * sin(0.63 * s)
            + 0.14 * sin(0.23 * s)
        )

    def pos(s, x, h):
        p, d = frame(s)
        offset = x + stray(s) + 0.18 * sin(s * 0.41) + 0.21 * sin(s * 0.19)
        u, v = p.x - d.y * offset, p.y + d.x * offset
        return V((u, v, terrain.height(u, v) + h))

    def vertex(p, col):
        vs.append((p - center) * 100)
        colors.append((*col, 1))
        return len(vs) - 1

    def face(indices, material=0):
        fs.append(indices)
        slots.append(int(material))

    smooth = []

    def lump(s, x, z, a, b, h, col, n=6, shard=False, angle=0):
        k = len(vs)
        first = len(fs)
        is_moss = col == moss
        n = 10 if is_moss else 5 if shard else n
        if shard:
            angle = rand(-1.2, 1.2)
            a *= 1.35
            b *= 0.68
        form = []
        for j in range(n):
            t = 2 * pi * (j + rand(-0.16, 0.16)) / n
            radius = rand(0.68, 1.24)
            u, v = a * cos(t) * radius, b * sin(t) * radius
            form.append(
                (u * cos(angle) - v * sin(angle), v * cos(angle) + u * sin(angle))
            )
        # Asymmetric facets for fallen stones. The upper ring is off centre.
        dx, dy = rand(-0.26, 0.26) * a, rand(-0.25, 0.25) * b
        rings = (
            [(1.13, -0.06), (0.96, h * 0.29), (0.56, h * 0.86), (0.23, h)]
            if is_moss
            else [(1, -0.059), (0.8, h * 0.26), (0.41, h)]
        )
        if shard:
            rings = [(1, -0.04), (0.79, h)]
        for ring, (size, dz) in enumerate(rings):
            for j, (u, v) in enumerate(form):
                f = ring / (len(rings) - 1)
                point = pos(
                    s + u * size + dx * f,
                    x + v * size + dy * f,
                    z + dz + rand(-0.13, 0.14) * h,
                )
                vertex(point, tone(col, rand(0.65, 1.21) * (0.47 + 0.65 * f)))
            if ring:
                for j in range(n):
                    l = (j + 1) % n
                    face(
                        (k + j, k + l, k + n + l, k + n + j),
                        0 if is_moss or col == earth else 2,
                    )
                k += n
        face(tuple(range(k, k + n)), 0 if is_moss or col == earth else 2)
        if is_moss:
            smooth.extend(range(first, len(fs)))

    def leaf(s, x, z, size):
        angle = rand(0, 2 * pi)
        tip = V((cos(angle), sin(angle), rand(-0.035, 0.035))) * size
        across = V((-tip.y, tip.x, 0)) * rng.choice([0.136, 0.247, 0.39])
        origin = pos(s, x, z)
        tint = rng.choice(
            [
                (0.39, 0.15, 0.035),
                (0.24, 0.26, 0.046),
                (0.46, 0.29, 0.072),
                (0.22, 0.047, 0.021),
            ]
        )
        k = len(vs)
        for t, w in ((0, 0.013), (0.27, 0.73), (0.54, 1), (0.78, 0.54), (1, 0.008)):
            c = (
                origin
                + tip * t
                + V((0, 0, size * 0.14 * sin(pi * t)))
                + across * t * t * 0.42
            )
            for u in (0, 0.5, 1):
                litter_uv[len(vs) + int(2 * u)] = organ_uv("Streulaub", (u, t))
            vertex(c - across * w, tone(tint, 0.71))
            vertex(c + V((0, 0, size * 0.043 * w)), tone(tint, 1.35))
            vertex(c + across * w, tone(tint, 0.93))
            if kind == "Wild":
                for i in range(len(vs) - 3, len(vs)):
                    pt = vs[i]
                    hit = bed.ray_cast(pt + V((0, 0, 45)), V((0, 0, -1)), 90)[0]
                    floor = (
                        terrain.height(center.x + pt.x / 100, center.y + pt.y / 100)
                        * 100
                        - center.z * 100
                    )
                    pt.z = (
                        max(floor, hit.z if hit else floor)
                        + 0.18
                        + size * (6 + 4 * (i == len(vs) - 2)) * sin(pi * t)
                    )
            if t:
                face((k, k + 3, k + 4, k + 1), 3)
                face((k + 1, k + 4, k + 5, k + 2), 3)
                k += 3

    def block(s, x, a, b, h, col, broken=False):
        # Three rings give the plate a dark edge, worn bevel and irregular top.
        c = min(0.085, a * 0.36, b * 0.27)
        outline = [
            (-a + c, -b),
            (a - c, -b),
            (a, -b + c),
            (a, b - c),
            (a - c, b),
            (-a + c, b),
            (-a, b - c),
            (-a, -b + c),
        ]
        if broken:
            outline[2] = (a * 0.28, -b * 0.51)
            outline[3] = (a * 0.61, b * 0.68)
        k = len(vs)
        begin = len(fs)
        tilt = (
            rand(-0.096, 0.096)
            if kind == "Platten" and rng.random() < 0.32
            else rand(-0.023, 0.023)
        )
        lean = rand(-0.052, 0.052) if kind == "Platten" else 0
        for ring, (z, r) in enumerate(((-0.055, 1), (h - 0.022, 1), (h, 0.94))):
            for u, v in outline:
                if kind == "Bohlen":
                    grain_uv[len(vs)] = (
                        s * 0.79 + u * 1.35 + z * 0.52,
                        v * 0.39 + sin(s),
                    )
                vertex(
                    pos(s + u * r, x + v * r, z + tilt * v + lean * u),
                    tone(col, (0.39, 0.68, rand(0.76, 1.14))[ring]),
                )
            if ring:
                for j in range(8):
                    l = (j + 1) % 8
                    face((k + j, k + l, k + 8 + l, k + 8 + j))
                k += 8
        face(tuple(range(k, k + 8)))
        if kind == "Platten":
            slots[begin:] = [2] * (len(fs) - begin)
            if broken:
                for q in range(3):
                    sz = rand(0.05, 0.155)
                    lump(
                        s + a * 0.8,
                        x + rand(-0.68, 0.56) * b,
                        0.047,
                        sz,
                        sz * 0.71,
                        sz * 0.43,
                        tone(col, rand(0.53, 1.1)),
                        4,
                        True,
                    )
            if rng.random() < 0.39:
                lump(
                    s + a * 0.94,
                    x + rand(-0.5, 0.5) * b,
                    max(0.024, h + lean * a - 0.029),
                    rand(0.061, 0.154),
                    rand(0.106, 0.29),
                    rand(0.031, 0.076),
                    moss,
                    6,
                )
            if rng.random() < 0.51:
                leaf(
                    s + a * 0.89,
                    x + rand(-0.56, 0.52) * b,
                    h + 0.021 + lean * a,
                    rand(0.089, 0.21),
                )
        if kind == "Bohlen":
            slots[begin:] = [1] * (len(fs) - begin)
            for sign in (-1, 1):
                # Hammered pins pierce the two supports near the board ends.
                at = x + sign * b * 0.78
                peg = len(vs)
                for q in range(6):
                    angle = q * pi / 3
                    vertex(
                        pos(
                            s + 0.028 * cos(angle),
                            at + 0.028 * sin(angle),
                            h + tilt * (at - x) + 0.007,
                        ),
                        dark,
                    )
                face(tuple(range(peg, peg + 6)))

    def branch(points, r, col, n=5):
        for j, (s, x, z) in enumerate(points):
            p = pos(s, x, z)
            d = (
                pos(*points[min(j + 1, len(points) - 1)]) - pos(*points[max(j - 1, 0)])
            ).normalized()
            a = d.orthogonal().normalized()
            b = d.cross(a)
            k = len(vs)
            for q in range(n):
                t = q * 2 * pi / n
                vertex(
                    p + (a * cos(t) + b * sin(t)) * r * (1 - 0.46 * j / len(points)),
                    tone(col, rand(0.56, 1.14)),
                )
            if j:
                for q in range(n):
                    l = (q + 1) % n
                    face((k - n + q, k - n + l, k + l, k + q))
        face(tuple(range(k, k + n)))

    count = ceil((hi - lo) / (0.125 if kind == "Lehm" else 0.42))
    fine = Random(key + "relief")
    if kind == "Wild":
        count *= 3
    cross = [
        -1.43,
        -1.23,
        -1.09,
        -0.96,
        -0.84,
        -0.75,
        -0.684,
        -0.56,
        -0.425,
        -0.36,
        -0.31,
        0,
        0.33,
        0.36,
        0.425,
        0.57,
        0.684,
        0.75,
        0.84,
        0.97,
        1.11,
        1.24,
        1.43,
    ]
    if kind == "Wild":
        cross = [-1.6, -1.23, -1, -0.83, -0.6, -0.28, 0, 0.28, 0.6, 0.83, 1, 1.23, 1.6]
    pools = []
    if kind == "Lehm":
        # A horizontal water plane intersects the raised lip inside each depression.
        for j in range(int((hi - lo) / 4.5)):
            u = lo + 2.25 + j * 4.5 + rand(-0.74, 0.74)
            side = rng.choice((-1, 1))
            x = side * width(u) * 0.55
            slope = abs(pos(u + 0.5, x, 0).z - pos(u - 0.5, x, 0).z)
            if slope < 0.077:
                pools.append(
                    (
                        u,
                        side,
                        pos(u, x, 0.039).z,
                        rand(0.84, 1.48) / (1 + 6 * slope),
                        rand(0.148, 0.236),
                    )
                )
    if kind == "Lehm":
        extra = [
            0.13,
            0.235,
            0.39,
            0.47,
            0.51,
            0.61,
            0.644,
            0.714,
            0.795,
            0.91,
            1.04,
            1.16,
        ]
        cross = sorted(cross + extra + [-v for v in extra])

    def median(s, v):
        cover = (
            0.46 + 0.33 * sin(1.33 * s) + 0.26 * cos(0.61 * s) + 0.14 * sin(3.71 * s)
        )
        return (
            max(0, min(1, cover))
            * exp(-(((v - 0.045 * sin(s)) / 0.18) ** 2))
            * min(1, (s - start) / 2, (finish - s) / 2)
        )

    for j in range(count + 1):
        s = lo + (hi - lo) * j / count
        w = width(s)
        for i, v in enumerate(cross):
            edge = abs(v)
            rut = exp(-(((edge - 0.55) / 0.155) ** 2)) if kind == "Lehm" else 0
            bank = exp(-(((edge - 1.1) / 0.104) ** 2))
            draw = fine.uniform if kind == "Wild" and j % 3 else rand
            noise = draw(-1, 1) if j not in (0, count) else 0
            h = (
                0.036
                + (
                    (
                        0.093 * (1 - rut)
                        + 0.049 * exp(-(((abs(edge - 0.55) - 0.20) / 0.086) ** 2))
                        - 0.024 * rut
                    )
                    * min(1, (s - start) / 2, (finish - s) / 2)
                    if kind == "Lehm"
                    else 0
                )
                + noise * (0.002 if kind == "Lehm" else 0.009)
            )
            h += bank * (0.129 + 0.072 * sin(s * 1.35 + v) + noise * 0.018)
            if edge > 1.2:
                h = -0.035
            elif edge > 0.9:
                h -= 0.043
            col = moss if edge > 1 and noise > -0.36 else earth
            col = tone(
                col,
                (0.84 + 0.13 * noise - 0.69 * rut) * (1 if kind == "Lehm" else 0.62),
            )
            if kind == "Wild":
                # Rain cuts a dark intermittent channel through compacted soil.
                channel = exp(-(((v - 0.22 * sin(s * 2.7)) / 0.33) ** 2)) * (
                    0.54 + 0.46 * sin(s * 3.1)
                )
                lip = exp(-(((edge - 0.87 - 0.14 * sin(s * 4 + v)) / 0.21) ** 2))
                h = (
                    0.018 + 0.009 * noise + 0.027 * edge + 0.022 * lip - 0.013 * channel
                    if edge < 1.28
                    else -0.035
                )
                if edge > 1:
                    h -= max(0, edge - 1) * (
                        0.19 + 0.17 * sin(5 * s + v * 2) + noise * 0.18
                    )
                cover = max(
                    0,
                    min(1, (edge - 0.91 + 0.23 * noise + 0.13 * sin(s * 4.6 + v)) * 3),
                )
                col = tone(
                    tuple(a + (b - a) * cover for a, b in zip(earth, moss)),
                    0.83 + 0.29 * noise - 0.33 * channel - 0.13 * lip,
                )
            along = s
            if kind == "Lehm":
                cover = median(s, v)
                h += cover * (0.068 + noise * 0.016)
                col = tuple(c * (1 - cover) + m * cover for c, m in zip(col, moss))
                # Stagger the samples across the tread so the grooves form chevrons.
                along += (
                    min(1, (s - lo) * 2, (hi - s) * 2) * rut * abs(edge - 0.55) * 1.58
                )
                tread = (j % 3 == 0) * rut**2 * min(1, (s - lo) * 2, (hi - s) * 2)
                h -= 0.013 * tread
                col = tone(col, 1 - 0.57 * tread)
            p = pos(along, v * width(along) + noise * 0.009 * edge, h)
            for u, side, z, a, b in pools:
                # Worn edges meander around the wheel line.
                offset = (v - side * 0.55) * w + 0.033 * sin(along * 6.7)
                d = ((along - u) / a) ** 2 + (
                    offset / (b * (0.91 + 0.19 * sin(11 * along)))
                ) ** 2
                if d < 3:
                    blend = min(1, (3 - d) * 0.83)
                    p.z += (
                        z
                        + max(-0.024, min(0.034, (d - 0.74) * 0.054))
                        + noise * 0.009
                        - p.z
                    ) * blend
                    col = tone(col, 1 - 0.68 * blend)
            k = vertex(p, col)
            if i and j:
                face((k - len(cross) - 1, k - 1, k, k - len(cross)))
    if kind == "Wild":
        from mathutils.bvhtree import BVHTree

        bed = BVHTree.FromPolygons(vs, fs)
    smooth.extend(range(len(fs)))
    n = ceil((hi - lo) / (0.88 if kind == "Platten" else 0.34))
    step = (hi - lo) / n
    for j in range(n):
        s = lo + (j + 0.5) * step
        w = width(s)
        blend = min(1, (s - start) / 3, (finish - s) / 3)
        if kind == "Platten":
            cells = rng.choice([4, 5, 5, 6])
            edges = (
                [-w]
                + [
                    w * (2 * (q + rand(-0.18, 0.18)) / cells - 1)
                    for q in range(1, cells)
                ]
                + [w]
            )
            for a, b in zip(edges, edges[1:]):
                if rng.random() < 0.94 * blend:
                    block(
                        s,
                        (a + b) / 2,
                        step * rand(0.41, 0.488),
                        (b - a) * rand(0.417, 0.49),
                        rand(0.034, 0.12),
                        tone(stone, rand(0.52, 1.05)),
                        rng.random() < 0.28,
                    )
                else:
                    for q in range(rng.randint(6, 11)):
                        sz = rand(0.035, 0.23)
                        lump(
                            s + rand(-0.32, 0.32),
                            rand(a, b),
                            0.046,
                            sz,
                            sz * rand(0.52, 1.12),
                            sz * 0.37,
                            tone(stone, rand(0.47, 1.2)),
                            5,
                            True,
                        )
        elif kind == "Bohlen":
            if rng.random() < 0.78 + 0.22 * blend:
                block(
                    s,
                    rand(-0.08, 0.08),
                    step * 0.466,
                    w * rand(0.86, 1.01),
                    0.11 + rand(-0.009, 0.009),
                    tone(wood, rand(0.42, 1.15)),
                    rng.random() < 0.07,
                )
            if j % 5 == 1:
                for side in (-1, 1):
                    branch([(s, w * side, -0.17), (s, w * side, 0.21)], 0.092, dark)
        elif kind == "Wurzeln" and rng.random() < 0.4:
            side = rng.choice([-1, 1])
            reach = rand(0.55, 1.65)
            branch(
                [
                    (s + t * 0.47 + rand(-0.12, 0.12), side * w * (1.17 - t * reach), z)
                    for t, z in [
                        (0, -0.04),
                        (0.24, 0.09),
                        (0.54, 0.054),
                        (0.8, 0.041),
                        (1, -0.046),
                    ]
                ],
                rand(0.042, 0.091),
                tone(wood, 0.48),
            )
        elif kind == "Wild":
            # The track is only one boot wide in places. Leaves overhang the tread.
            for side in (-1, 1):
                for _ in range(rng.randint(1, 4)):
                    leaf(
                        s + rand(-0.15, 0.15),
                        side * w * rand(0.24, 1.42),
                        rand(0.038, 0.067),
                        rand(0.07, 0.24),
                    )
                if rng.random() < 0.13:
                    branch(
                        [
                            (s + 0.56, side * w * 1.72, -0.06),
                            (s + 0.19, side * w, 0.041),
                            (s, side * w * 0.52, 0.024),
                            (s - 0.18, side * w * 0.24, -0.04),
                        ],
                        0.033,
                        dark,
                    )
            if j % 5 in (0, 2):
                for toe in (-1, 1):
                    lump(
                        s + toe * 0.014,
                        (-1 if j % 5 else 1) * 0.092 + toe * 0.033,
                        0.018,
                        0.078,
                        0.032,
                        0.008,
                        earth,
                        6,
                    )
    for u, side, z, a, b in pools:
        k = len(vs)
        for q in range(24):
            angle = 2 * pi * q / 24
            s = u + 1.23 * a * cos(angle)
            p = pos(s, side * width(s) * 0.55 + 1.23 * b * sin(angle), 0)
            p.z = z
            vertex(p, (0.028, 0.034, 0.039))
        face(tuple(range(k, k + 24)), True)
    for j in range(round((hi - lo) * 1.55)):
        s = rand(lo, hi)
        side = rng.choice([-1, 1])
        x = side * width(s) * rand(0.79, 1.48)
        size = rand(0.04, 0.235) * (0.55 if kind == "Wild" else 1)
        lump(
            s,
            x,
            0.028,
            size * 1.39,
            size,
            size * 0.71,
            tone(stone if j % 3 else moss, rand(0.24, 0.89)),
            5,
        )
        for q in range(rng.randrange(2, 7)):
            a = rand(-0.22, 0.22)
            k = len(vs)
            root = pos(s + a, x + rand(-0.15, 0.15), 0.005)
            tip = root + V((rand(-0.21, 0.21), rand(-0.18, 0.18), rand(0.12, 0.46)))
            for p in (root, root + V((0.057, 0.043, 0)), tip):
                vertex(p, tone(moss, rand(0.54, 1.85)))
            face((k, k + 1, k + 2))
    if kind == "Platten":
        for j in range(round(1.07 * (hi - lo))):
            s = rand(lo, hi)
            x = rng.choice((-1, 1)) * width(s) * rand(0.84, 1.12)
            for _ in range(rng.randint(3, 8)):
                leaf(
                    s + rand(-0.2, 0.2),
                    x + rand(-0.18, 0.18),
                    rand(0.068, 0.128),
                    rand(0.085, 0.245),
                )
    # Broken fans of low leaves extend into the reserved verge, below knee height.
    for j in range(0 if kind == "Wild" else round((hi - lo) * 0.54)):
        s = rand(lo, hi)
        side = rng.choice((-1, 1))
        x = side * rand(width(s) * 0.93, max(width(s) * 1.13, margin + 0.91))
        size = rand(0.23, 0.66)
        root = pos(s, x, -0.035)
        for q in range(rng.randint(6, 13)):
            angle = q * 2.39
            d = V((cos(angle), sin(angle), 0)) * size
            v = V((-d.y, d.x, 0)) * rand(0.05, 0.21)
            tip = root + d * rand(0.55, 1.1) + V((0, 0, size * rand(0.14, 0.66)))
            bend = root + d * 0.4 + V((0, 0, size * rand(0.44, 0.84)))
            k = len(vs)
            for point, val in (
                (root, 0.31),
                (bend - v, 0.6),
                (bend + v, 1.19),
                (tip, 1.47),
            ):
                vertex(point, tone(moss, val * rand(0.6, 1.34)))
            face((k, k + 1, k + 3, k + 2))
    for j in range(round((hi - lo) * 1.56)):
        s = rand(lo, hi)
        x = rand(-1, 1) * width(s)
        a = rand(0.025, 0.109)
        lump(
            s,
            x,
            0.012
            if kind == "Lehm" and 0.38 < abs(x) / width(s) < 0.72
            else 0.093
            if kind == "Lehm"
            else 0.044,
            a,
            a * 0.65,
            a * 0.43,
            tone(stone, rand(0.26, 0.83)),
            4,
        )
    # Pockets of exposed soil, roots and grasses interrupt the smooth shoulders.
    for j in range(round((hi - lo) * 0.62)):
        s = rand(lo + 1, hi - 1)
        side = rng.choice((-1, 1))
        x = side * rand(width(s) + 0.31, margin + 1.55)
        a = rand(0.46, 1.25)
        lump(s, x, -0.034, a, a * 0.59, rand(0.09, 0.24), tone(earth, rand(0.43, 1)), 7)
        if j % 3 == 0:
            branch(
                [
                    (s - 0.6, x, -0.09),
                    (s - 0.22, x - 0.18, 0.14),
                    (s + 0.22, x, 0.13),
                    (s + 0.44, x + 0.34, -0.06),
                ],
                0.081,
                tone(wood, 0.48),
            )
        for q in range(3):
            sz = rand(0.11, 0.37)
            lump(
                s + rand(-0.74, 0.74),
                x + rand(-0.53, 0.53),
                0.011,
                sz,
                sz * 0.74,
                sz * 0.83,
                tone(stone, rand(0.36, 0.88)),
                5,
            )
        for q in range(24):
            u, v = s + rand(-1.22, 1.22), x + rand(-0.7, 0.7)
            k = len(vs)
            foot = pos(u, v, -0.015)
            tip = foot + V((rand(-0.16, 0.16), rand(-0.19, 0.19), rand(0.19, 0.62)))
            vertex(foot, tone(moss, 0.45))
            vertex(foot + V((0.057, rand(-0.05, 0.05), 0)), moss)
            vertex(tip, tone(moss, rand(1.05, 2.1)))
            face((k, k + 1, k + 2))
    if hi - lo > 12 and kind != "Wild":
        s = rand(lo + 3, hi - 4)
        side = rng.choice([-1, 1])
        x = side * (width(s) + 0.54)
        for q in range(3):
            u = s + q * 1.64
            h = rand(0.52, 1.14)
            branch(
                [(u, x, -0.18), (u + 0.09, x + 0.12 * side, h)], 0.089, tone(wood, 0.52)
            )
            if not q:
                branch(
                    [
                        (u + 0.07, x + 0.08 * side, h - 0.18),
                        (u + 0.08, x + 0.11 * side, h - 0.062),
                    ],
                    0.1,
                    (0.82, 0.38, 0.064),
                )
        branch(
            [(s, x, 0.43), (s + 1.66, x + 0.09, 0.48), (s + 2.55, x, 0.14)], 0.058, wood
        )
        if kind == "Lehm":
            branch(
                [
                    (
                        s + 3 + 0.39 * cos(a * 0.38),
                        x + 0.32 * sin(a * 0.38),
                        0.087 + 0.09 * sin(a * 0.38),
                    )
                    for a in range(13)
                ],
                0.105,
                dark,
                7,
            )
    if kind == "Lehm":
        # Discontinuous grass clumps above the crown, clear of the wheel tracks.
        for _ in range(round((hi - lo) * 5)):
            u = rand(lo, hi)
            v = rand(-0.19, 0.19)
            cover = median(u, v)
            if cover < rand(0.18, 0.89):
                continue
            for _ in range(rng.randrange(9, 24)):
                s = u + rand(-0.13, 0.13)
                x = v * width(s) + rand(-0.091, 0.091)
                root = pos(s, x, 0.102 + 0.052 * cover)
                angle = rand(0, 2 * pi)
                d = V((cos(angle), sin(angle), 0))
                across = V((-d.y, d.x, 0)) * rand(0.006, 0.019)
                k = vertex(root - across, tone(moss, 0.31))
                vertex(root + across, tone(moss, 0.39))
                vertex(
                    root
                    + d * rand(0.03, 0.122)
                    + V((0, 0, rand(0.072, 0.194) * cover + 0.044)),
                    tone(moss, rand(1.1, 2.4)),
                )
                face((k, k + 1, k + 2))
    if kind == "Wild":
        undergrowth(lo, hi, width, pos, rng)
        # Separate seed keeps the approved plant transforms stable.
        rng = Random(key + "wash")
        rand = rng.uniform
        for _ in range(round((hi - lo) * 1.6)):
            s = rand(lo + 0.2, hi - 0.2)
            x = rng.choice((-1, 1)) * width(s) * rand(0.27, 1.12)
            for _ in range(rng.randrange(3, 8)):
                a = rand(0.009, 0.042)
                lump(
                    s + rand(-0.14, 0.14),
                    x + rand(-0.062, 0.062),
                    0.017 + 0.03 * abs(x / width(s)),
                    a,
                    a * 0.83,
                    a * 0.57,
                    tone(stone, rand(0.25, 0.87)),
                    shard=True,
                )
    m = surface_mesh(
        key, vs, fs, game_trail() if kind == "Wild" else track_material(False)
    )
    if 1 in slots:
        m.materials.append(
            board_material() if kind == "Bohlen" else track_material(True)
        )
    if 2 in slots:
        if len(m.materials) == 1:
            slots = [1 if k == 2 else k for k in slots]
        m.materials.append(flagstone())
    if 3 in slots:
        slots = [len(m.materials) if i == 3 else i for i in slots]
        m.materials.append(fallen())
    m.polygons.foreach_set("material_index", np.array(slots, "i"))
    soft = np.zeros(len(fs), bool)
    soft[smooth] = True
    m.polygons.foreach_set("use_smooth", soft)
    uv = m.uv_layers.new()
    xy = np.array([(p.x + center.x * 100, p.y + center.y * 100) for p in vs], "f") / 135
    for idx, uv_coord in grain_uv.items():
        xy[idx] = uv_coord
    ids = np.empty(len(m.loops), "i")
    m.loops.foreach_get("vertex_index", ids)
    uv_data = xy[ids]
    # Project steep sides in their own plane instead of stretching top pixels.
    normals = np.empty((len(fs), 3), "f")
    m.polygons.foreach_get("normal", normals.ravel())
    axes = np.repeat(abs(normals).argmax(axis=1), [len(f) for f in fs])
    for axis in (0, 1):
        mask = axes == axis
        uv_data[mask, axis] = np.asarray(vs, "f")[ids[mask], 2] / 103
    if litter_uv:
        for i, coord in litter_uv.items():
            xy[i] = coord
        fallen_loops = np.isin(ids, list(litter_uv))
        uv_data[fallen_loops] = xy[ids[fallen_loops]]
    uv.data.foreach_set("uv", uv_data.ravel())
    attr = m.color_attributes.new(name="Earth", type="BYTE_COLOR", domain="POINT")
    attr.data.foreach_set("color", np.asarray(colors, "f").ravel())
    return m
