"""Static shapes from the two Blender cloth solves. Coordinates are local metres."""

import json
from functools import cache
from math import cos, sin, tau
from pathlib import Path

from mathutils import Vector


@cache
def grid(name):
    return [
        [Vector(v) for v in row]
        for row in json.loads((Path(__file__).parent / "folds" / (name + ".json")).read_text())
    ]


def sample(name, u, v):
    rows = grid(name)
    x, y = u * (len(rows[0]) - 1), v * (len(rows) - 1)
    i, j = min(int(x), len(rows[0]) - 2), min(int(y), len(rows) - 2)
    a, b = rows[j : j + 2]
    return a[i].lerp(a[i + 1], x - i).lerp(b[i].lerp(b[i + 1], x - i), y - j)


def hang(u, v):
    return sample("curtain", u, v).x


def shell(p, point, nu, nv, thick, colour):
    # Offset along each local normal, including the returned edge at the head of the bed.
    rows = []
    for j in range(nv + 1):
        v = j / nv
        rows.append([point(i / nu, v) for i in range(nu + 1)])
    front, back = [], []
    for j, row in enumerate(rows):
        for i, pos in enumerate(row):
            a = row[min(i + 1, nu)] - row[max(i - 1, 0)]
            b = rows[min(j + 1, nv)][i] - rows[max(j - 1, 0)][i]
            off = a.cross(b).normalized() * (thick * 0.5)
            front.append(pos + off)
            back.append(pos - off)
    base = len(p.v)
    n = len(front)
    p.v.extend(front + back)
    w = nu + 1
    for j in range(nv):
        for i in range(nu):
            a = base + j * w + i
            f = (a, a + 1, a + w + 1, a + w)
            p.f.extend((f, tuple(v + n for v in reversed(f))))
            p.slots.extend([colour((i + 0.5) / nu, (j + 0.5) / nv)] * 2)
    edge = [
        *range(nu),
        *(j * w + nu for j in range(nv)),
        *(n - 1 - i for i in range(nu)),
        *((nv - j) * w for j in range(nv)),
    ]
    for a, b in zip(edge, edge[1:] + edge[:1], strict=True):
        p.f.append(tuple(base + k for k in (a, b, b + n, a + n)))
        p.slots.append(colour(a % w / nu, (a // w) / nv))


def blanket(p, base, on_bed, stretcher=False):
    p.smooth_angle = 68

    def point(u, v):
        x, y, z = sample("bed", u, v)
        dz = z - 0.527
        if stretcher:
            return Vector((y * 1.1, -0.35 - x * 0.667, base + (dz if dz > 0 else dz * 0.79)))
        return Vector((x, y, base + (dz if on_bed or dz > 0 else dz * 0.49)))

    def colour(u, v):
        if 0.049 < u < 0.082 or 0.108 < u < 0.142:
            return "Rotstoff" if on_bed else "Leinen"
        return "Flicken" if on_bed else "Rotstoff"

    shell(p, point, (36, 18, 9)[p.lod], (24, 12, 6)[p.lod], 0.025, colour)


def curtain(p):
    from metal import pipe

    p.smooth_angle = 72
    pipe(p, "Panzerstahl", [(0, y, 2.58) for y in (-2.45, 2.45)], 0.031, 12)
    for sign in (-1, 1):

        def point(u, v, sign=sign):
            x, y, z = sample("curtain", u, v)
            return Vector((x * sign, y * sign, z))

        shell(
            p,
            point,
            (48, 24, 16)[p.lod],
            (20, 10, 5)[p.lod],
            0.009,
            lambda u, v: "Rotstoff" if 0.73 < v < 0.81 else "Leinen",
        )
        if p.lod < 2:
            for i in range(9):
                x, y, z = point(i / 8, 0)
                count = 14 if not p.lod else 7
                pipe(
                    p,
                    "Blank",
                    [
                        (0.056 * sin(tau * k / count), y, 2.577 + 0.068 * cos(tau * k / count))
                        for k in range(count + 1)
                    ],
                    0.006,
                    5,
                )
                pipe(p, "Leinen", [(x, y, z - 0.03), (0, y, 2.517)], 0.012, 5)
    from cult import hull

    hull(p, (-0.04, -2.45, 2.53), (0.04, 2.45, 2.62))
