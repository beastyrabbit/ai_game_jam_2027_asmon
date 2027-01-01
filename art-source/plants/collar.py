"""Common buttresses. Distances in metres, circumferential U and longitudinal V."""

from math import atan2
import bmesh

CUT = 2.06
SEATS = [
    (-0.36, 3.18, 5.46, 0.41),
    (0.42, 2.77, 4.4, 0.32),
    (1.19, 2.32, 3.55, 0.29),
    (2.55, 2.92, 4.69, 0.38),
    (3.36, 3.32, 5.33, 0.44),
    (4.08, 2.63, 3.88, 0.27),
    (-1.04, 2.28, 3.79, 0.31),
]
rings = {}


def center(j, z):
    a, d, h, w = SEATS[j]
    t = max(0, min(1, (z - CUT) / (h - CUT)))
    sign = 1 if cos(a) > 0 else -1
    foot = ray(a) * d
    head = V((sign * (0.79 + 0.56 * (h - 3.3)), 0.1, 0))
    return (
        foot.lerp(head, t * (0.68 + 0.32 * t))
        + Z * z
        + Z.cross(foot) * (0.046 * sin(pi * t + j) * t * (1 - t))
    )


def collar(grow):
    for j, (a, d, h, w) in enumerate(SEATS):
        profile = []
        for t, k in [
            (1, 0.95),
            (0.81, 1.39),
            (0.49, 1.21),
            (0.18, 1.06),
            (0, 1),
            (-0.32, 0.93),
        ]:
            p = center(j, CUT + (h - CUT) * t)
            if t < 0:
                p += ray(a) * 0.11
            profile.append((*p, w * k))
        grow(profile, a, True)
    # Old breaks, a healed tear with two raised lips, and uneven branch collars.
    for i, profile in enumerate(
        [
            [
                (-2.51, 0.21, 7.44, 0.52),
                (-3.43, 0.25, 7.64, 0.42),
                (-3.91, 0.37, 8.05, 0.26),
                (-4.11, 0.42, 8.41, 0.2),
            ],
            [
                (2.41, -0.43, 6.14, 0.46),
                (3.28, -0.73, 6.65, 0.43),
                (3.87, -0.99, 7.16, 0.22),
            ],
            [
                (1.74, -0.55, 9.25, 0.48),
                (2.46, -0.44, 9.81, 0.37),
                (2.86, -0.25, 10.64, 0.18),
                (3.09, -0.28, 10.72, 0.1),
            ],
            [
                (-1.51, -0.44, 4.42, 0.34),
                (-1.81, -0.98, 5.08, 0.22),
                (-1.91, -0.97, 5.68, 0.17),
                (-2.25, -0.68, 6.34, 0.24),
            ],
            [
                (-1.48, -0.41, 4.45, 0.31),
                (-1.45, -1, 5.1, 0.19),
                (-1.61, -0.95, 5.76, 0.14),
                (-2.22, -0.63, 6.36, 0.21),
            ],
            [
                (0.92, -0.31, 3.56, 0.54),
                (1.32, -1.01, 4.18, 0.43),
                (1.96, -1.05, 4.63, 0.24),
            ],
        ]
    ):
        grow(profile, i + 0.1)


def trim(bm, level):
    bmesh.ops.bisect_plane(
        bm,
        geom=list(bm.verts) + list(bm.edges) + list(bm.faces),
        plane_co=(0, 0, CUT + 0.17),
        plane_no=(0, 0, 1),
        clear_inner=True,
        dist=1e-6,
    )
    bmesh.ops.triangulate(bm, faces=list(bm.faces))
    boundary = [v for v in bm.verts if v.is_boundary]
    rings[level] = []
    for j, (a, d, h, w) in enumerate(SEATS):
        c = center(j, CUT)
        first = min(boundary, key=lambda v: (v.co - c).length_squared)
        row = [first]
        while True:
            nxt = [
                e.other_vert(row[-1])
                for e in row[-1].link_edges
                if e.is_boundary and e.other_vert(row[-1]) not in row
            ]
            if not nxt:
                break
            row.append(nxt[0])
        assert max((v.co - c).length for v in row) < 1.15, (j, level, len(row))
        if (
            sum((v.co - c).cross(u.co - c).z for v, u in zip(row, row[1:] + row[:1]))
            < 0
        ):
            row.reverse()
        # Join the irregular cut to the same twenty points at every distance.
        # Redistribute nearly coincident cut vertices along the contour.
        for _ in range(3):
            old = [v.co.copy() for v in row]
            for i, v in enumerate(row):
                v.co = old[i] * 0.54 + 0.23 * (old[i - 1] + old[(i + 1) % len(row)])
        count = 20
        points = [
            c + ray(u) * w * (1 + 0.08 * sin(4 * u + j) + 0.046 * sin(7 * u - j))
            for u in [tau * i / count for i in range(count)]
        ]
        rings[level].append(points)
        rim = [bm.verts.new(p) for p in points]
        first = min(
            range(len(row)), key=lambda i: (row[i].co - points[0]).length_squared
        )
        row = row[first:] + row[:first]
        n = len(row)
        top = bottom = 0
        while top < n or bottom < count:
            t = row[top % n]
            b = rim[bottom % count]
            if bottom == count or (
                top < n
                and (row[(top + 1) % n].co - b.co).length
                < (rim[(bottom + 1) % count].co - t.co).length
            ):
                top += 1
                bm.faces.new([b, row[top % n], t])
            else:
                bottom += 1
                bm.faces.new([b, rim[bottom % count], t])
    assert sum(e.is_boundary for e in bm.edges) == 20 * len(SEATS)
    bm.normal_update()


def grain_uv(p, patch):
    x, y, z = p
    j, side = patch
    if j >= 0:
        c = center(j, z)
        return (atan2(y - c.y, x - c.x) / tau + 0.5, (z - CUT) / 2.3)
    if side == 0:
        return (x * 0.52, (z - CUT) / 2.3)
    core = side * max(0, min(0.87 + 0.51 * (z - 3.22), 2.65, 0.56 * (12.5 - z)))
    return (3 * (atan2(y + side * 0.24, x - core) / tau + 0.5), (z - CUT) / 2.3)


def bark_layer(shape, m):
    layer = m.uv_layers.new(name="Grain", do_init=False)
    for f in m.polygons:
        if hasattr(shape, "patches") and f.vertices[0] in shape.patches:
            patch = shape.patches[f.vertices[0]]
            uv = [grain_uv(shape.points[v], patch) for v in f.vertices]
        else:
            uv = [shape.grain.get(v, (0, 0)) for v in f.vertices]
        u0 = uv[0][0]
        for k, (u, v) in zip(f.loop_indices, uv):
            layer.data[k].uv = (u - round(u - u0), v)
    m.uv_layers.active_index = 0
    # Both halves share the same outward normals at the joint.
    normals = [(0, 0, 0)] * len(m.vertices)
    for vertex in m.vertices:
        p = vertex.co * 0.01
        if abs(p.z - CUT) < 1e-5:
            c = min(
                (center(i, CUT) for i in range(len(SEATS))),
                key=lambda c: (c - p).length_squared,
            )
            radial = (p - c).normalized()
            j = min(
                range(len(SEATS)), key=lambda i: (center(i, CUT) - p).length_squared
            )
            outward = (c - center(j, CUT + 0.17)) / 0.17
            normals[vertex.index] = (
                radial + Z * (radial.dot(outward) - 0.1)
            ).normalized()
    m.normals_split_custom_set_from_vertices(normals)
