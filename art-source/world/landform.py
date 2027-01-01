"""Conforming tile topology, wet triangles and the outer skyline in metres."""

from collections import Counter, defaultdict
from itertools import pairwise
from math import cos, hypot, pi, sin
from random import Random

from ground_map import POOLS, ROUTES
from terrain import EAST, NORTH, PADS, SOUTH, WEST, height


def route_cells():
    # Keep road bedding exactly on the collision mesh, even in distant tiles.
    cells = set()
    for width, path in ROUTES.values():
        for (x, y), (a, b) in pairwise(path):
            n = int(hypot(a - x, b - y)) + 1
            r = int(width / 2) + 3
            for i in range(n + 1):
                u = round(x + (a - x) * i / n)
                v = round(y + (b - y) * i / n)
                cells.update(
                    (p, q)
                    for p in range(u - r, u + r + 1)
                    for q in range(v - r, v + r + 1)
                )
    return cells


TRACKS = route_cells()


def tiles():
    for j, y in enumerate(range(SOUTH, NORTH, 120)):
        for i, x in enumerate(range(WEST, EAST, 110)):
            yield f"Ground{i}{j}", (x, y, x + 110, y + 120)


def reserved(x, y):
    return any(a < x < b and c < y < d for a, b, c, d in PADS)


def breaks(a, b, step, pins):
    return sorted({*range(a, b, step), b, *[v for v in pins if a < v < b]})


def tile(bounds, lod):
    x0, y0, x1, y1 = bounds
    step = 2 << lod
    xs = breaks(x0, x1, step, [v for r in PADS for v in r[:2]] + [80, 82])
    ys = breaks(y0, y1, step, [v for r in PADS for v in r[2:]] + [190])
    cells = []
    horizontal = defaultdict(set)
    vertical = defaultdict(set)

    def add(a, b, c, d):
        cells.append((a, b, c, d))
        for x in (a, b):
            vertical[x].update((c, d))
        for y in (c, d):
            horizontal[y].update((a, b))

    # Keep both the steep crest and the waterline in all three LODs.
    for a, b in pairwise(xs):
        for c, d in pairwise(ys):
            x, y = (a + b) / 2, (c + d) / 2
            if reserved(x, y):
                continue
            if lod and (
                min(a - WEST, EAST - b, c - SOUTH, NORTH - d) < 14
                or any(
                    (u, v) in TRACKS
                    for u in range(a, b + 1, 2)
                    for v in range(c, d + 1, 2)
                )
                or any(
                    abs(
                        hypot((x - u - wave * sin((y - v) * 0.22)) / rx, (y - v) / ry)
                        - 1
                    )
                    * min(rx, ry)
                    < 14
                    for u, v, rx, ry, _, _, wave in POOLS
                )
            ):
                for p in range(a, b, 2):
                    for q in range(c, d, 2):
                        add(p, min(p + 2, b), q, min(q + 2, d))
            else:
                add(a, b, c, d)
    for x in (x0, x1):
        vertical[x].update(range(y0, y1 + 1, 2))
    for y in (y0, y1):
        horizontal[y].update(range(x0, x1 + 1, 2))
    for a, b, c, d in PADS:
        for x in (a, b):
            vertical[x].update(range(c, d + 1, 2))
        for y in (c, d):
            horizontal[y].update(range(a, b + 1, 2))
    ids = {}

    def point(x, y):
        return ids.setdefault((x, y), len(ids))

    faces = []
    for a, b, c, d in cells:
        if lod == 0:
            sw, se, ne, nw = point(a, c), point(b, c), point(b, d), point(a, d)
            faces.extend(((sw, se, nw), (nw, se, ne)))
            continue
        ring = [point(x, c) for x in sorted(horizontal[c]) if a <= x < b]
        ring += [point(b, y) for y in sorted(vertical[b]) if c <= y < d]
        ring += [point(x, d) for x in sorted(horizontal[d], reverse=True) if a < x <= b]
        ring += [point(a, y) for y in sorted(vertical[a], reverse=True) if c < y <= d]
        if len(ring) == 4:
            sw, se, ne, nw = ring
            faces.extend(((sw, se, nw), (nw, se, ne)))
        else:
            mid = point((a + b) / 2, (c + d) / 2)
            faces.extend((mid, p, q) for p, q in pairwise(ring + ring[:1]))
    return [(x, y, height(x, y)) for x, y in ids], faces


def outline(faces):
    edges = Counter()
    for a, b, c in faces:
        edges.update(((a, b), (b, c), (c, a)))
    assert max(edges.values()) == 1
    return {(a, b) for a, b in edges if (b, a) not in edges}


def water(pool):
    """Clip the very same ground triangles to the horizontal water plane."""
    x, y, rx, ry, z, _, wave = pool
    ids = {}
    faces = []

    def vertex(p):
        return ids.setdefault(tuple(round(t, 6) for t in p[:2]), len(ids))

    def clip(pts):
        loop = []
        for a, b in pairwise(pts + pts[:1]):
            if a[2] < z:
                loop.append(vertex(a))
            if (a[2] < z) != (b[2] < z):
                t = (z - a[2]) / (b[2] - a[2])
                loop.append(
                    vertex((a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])))
                )
        loop = list(dict.fromkeys(loop))
        for b, c in pairwise(loop[1:]):
            faces.append((loop[0], b, c))

    for i in range(2 * int((x - rx - wave - 7) / 2), int(x + rx + wave + 6), 2):
        for j in range(2 * int((y - ry - 7) / 2), int(y + ry + 6), 2):
            if (
                hypot(
                    (i + 1 - x - wave * sin((j + 1 - y) * 0.22)) / rx, (j + 1 - y) / ry
                )
                - 1
            ) * min(rx, ry) > 3.5:
                continue
            a, b, c, d = [
                (u, v, height(u, v))
                for u, v in ((i, j), (i + 2, j), (i + 2, j + 2), (i, j + 2))
            ]
            clip([a, b, d])
            clip([d, b, c])
    verts = [(a, b, z) for a, b in ids]
    edges = outline(faces)
    nxt = dict(edges)
    assert len(edges) == len(nxt)
    rings = []
    while nxt:
        first = min(nxt)
        p = first
        loop = []
        while True:
            loop.append([round(verts[p][0] * 100, 3), round(-verts[p][1] * 100, 3)])
            assert abs(height(*verts[p][:2]) - z) < 0.00001
            p = nxt.pop(p)
            if p == first:
                break
        rings.append(loop)
    return verts, faces, {"levelCm": round(z * 100), "ringsCm": rings}


def mountains(lod):
    """Folded foothills taper south towards the existing three H9 ridges."""
    n = 256 >> lod
    verts = []
    faces = []
    rng = Random(137)
    profiles = [[rng.uniform(-1, 1) for _ in range(k)] for k in (11, 23, 57, 91)]

    def fold(index, phase):
        band = profiles[index]
        sample = (phase % 1) * len(band)
        k = int(sample)
        f = sample - k
        return band[k] + (band[(k + 1) % len(band)] - band[k]) * f * f * (3 - 2 * f)

    for j in range(5):
        for i in range(n):
            t = 2 * pi * i / n
            phase = i / n + 0.013 * j
            r = (240, 480, 745, 895, 1120)[j] * (
                1 + 0.068 * fold(0, phase) + 0.04 * fold(2, phase)
            )
            peaks = (
                1
                + 0.47 * fold(0, phase)
                + 0.31 * fold(1, phase)
                + 0.12 * fold(2, phase)
                + 0.05 * fold(3, phase)
            )
            z = (-45, 18, 82, 173, 35)[j] * peaks
            # Keep the southern chain below the three H9 windows, using
            # the bearing from the terrace after stretching the oval.
            north = 1.85 * r * cos(t) - 76.7
            bearing = north / hypot(r * sin(t), north)
            z *= 0.048 + 0.952 * max(0, min(1, (bearing + 0.54) * 2.4))
            if j == 0:
                z = -55
            verts.append((r * sin(t), -98 + 1.85 * r * cos(t), z))
            if j:
                a = (j - 1) * n + i
                b = (j - 1) * n + (i + 1) % n
                faces.extend(((a, b, a + n), (a + n, b, b + n)))
    return verts, faces


def fork(lod):
    # The graybox ramp already carries the player. Replace only the visual shoulder.
    step = 2 << lod
    xs = breaks(-74, -43, step, [])
    ys = breaks(130, 190, step, [])
    v = [(x, y, height(x, y)) for y in ys for x in xs]
    f = []
    w = len(xs)
    for i in range(len(v) - w):
        if i % w != w - 1:
            f.extend(((i, i + 1, i + w), (i + w, i + 1, i + w + 1)))
    # Close the 28 mm step where the older mud panels end.
    j = len(v)
    v.extend([(x, 130, height(x, 130) - 0.028) for x in xs])
    for i in range(w - 1):
        f.extend(((j + i, j + i + 1, i), (i, j + i + 1, i + 1)))
    # Original side panels sit below the walking datum. Seal their exposed
    # vertical edges without extending any ground triangle across the ramp.
    for x, end, reverse in [(-74, 130, False), (-2, 190, True)]:
        start = len(v)
        for y in range(88, end + 1, 2):
            z = height(x, y)
            v.extend(((x, y, z), (x, y, z - 0.0281)))
            n = len(v) - 2
            if n > start:
                strip = ((n - 2, n - 1, n), (n, n - 1, n + 1))
                f.extend(strip if not reverse else [t[::-1] for t in strip])
    return v, f
