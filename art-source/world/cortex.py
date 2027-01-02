"""Bark follows each swept section. The tops of the load-bearing roots stay in place."""

from itertools import pairwise
from math import cos, pi, sin, tau

from forms import steps
from mathutils import Vector
from metal import pipe


def chart(p, first, face, n, length):
    # Measure distance on the centre line. Wrap at the last edge of each ring.
    centers = [sum(map(Vector, p.v[k : k + n]), Vector()) / n for k in range(first, first + n * length, n)]
    radius = sum((Vector(p.v[first + j]) - centers[0]).length for j in range(n)) / n
    turns = max(1, round(tau * radius / 1.26))
    u0 = (first * 0.1371) % 1
    v = (first * 0.3643) % 1
    if not hasattr(p, "flow_uv"):
        p.flow_uv = {}
    for i in range(length - 1):
        next_v = v + (centers[i + 1] - centers[i]).length / 2.12
        for j in range(n):
            a = first + i * n + j
            b = first + i * n + (j + 1) % n
            u = u0 + turns * j / n
            end = u0 + turns * (j + 1) / n
            p.flow_uv[face + i * n + j] = {
                a: (u, v),
                b: (end, v),
                a + n: (u, next_v),
                b + n: (end, next_v),
            }
        v = next_v


def sweep(p, material, line, radii, sides):
    first, face = len(p.v), len(p.f)
    key = {"Wurzelholz": "Borke", "Rinde": "Bast"}.get(material, material)
    pipe(p, key, line, radii, sides)
    if key in ("Borke", "Bast"):
        chart(p, first, face, sides, len(line))


def runners(p, line, phase):
    # Buttresses start inside the parent. Their tips disappear below the broken plates.
    for j in range((5, 3, 2)[p.lod]):
        a = phase + j * 2.399
        length = 0.66 + 0.46 * abs(sin(a * 7))
        path = []
        widths = []
        for t in steps((10, 6, 4)[p.lod]):
            b = a + 0.49 * sin(t * 4 + a)
            r = length * (0.32 * t + 0.68 * t**3)
            z = (2.12 + 0.62 * cos(a * 3)) * (1 - t) ** 2.8 + 0.15 * sin(t * 4) - 0.086
            # Bury the upper tip in the actual curved stem, even where it leans.
            lo, hi = next((lo, hi) for lo, hi in pairwise(line) if hi.z >= max(0, z))
            base = lo.lerp(hi, (max(0, z) - lo.z) / (hi.z - lo.z))
            path.append(Vector((base.x + cos(b) * r, base.y + sin(b) * r, z)))
            widths.append(0.012 + (0.146 + 0.047 * sin(a)) * sin(t * pi) ** 0.82)
        sweep(p, "Rinde" if j % 2 else "Wurzelholz", path, widths, (10, 7, 5)[p.lod])
        if not p.lod:
            fragment = []
            for t in steps(6):
                q = path[6 + round(t * 3)]
                fragment.append(
                    Vector(
                        (
                            q.x + t * 0.37 * sin(a),
                            q.y - t * 0.53 * cos(a),
                            0.099 * (1 - t) - 0.028,
                        )
                    )
                )
            sweep(p, "Bast", fragment, [0.054 - 0.007 * k for k in range(7)], 6)


def scar(p, line, radii, n, first, index):
    # Raised collars with dark recessed hearts. Local axes follow the grain.
    for i in (2, 4, 7):
        a = (i * 3 + index) % n
        origin = Vector(p.v[first + i * n + a])
        normal = (origin - line[i]).normalized()
        up = (line[i + 1] - line[i - 1]).normalized()
        side = normal.cross(up).normalized()
        up = side.cross(normal).normalized()
        w = radii[i] * (0.17 + 0.095 * abs(sin(i + index)))

        def loop(r, h, origin=origin, normal=normal, side=side, up=up, w=w):
            return [
                origin
                + normal * (w * h)
                + side * (w * r * cos(t))
                + up * (w * r * (1.46 + 0.2 * sin(3 * t)) * sin(t))
                for t in [tau * k / 12 for k in range(12)]
            ]

        p.solid(
            [
                loop(1.48, -0.73),
                loop(1.19, 0.12),
                loop(0.75, 0.47),
                loop(0.53, 0.39),
                loop(0.4, -0.15),
            ],
            "Bast",
        )
        p.solid([loop(0.5, -0.1), loop(0.44, 0.19)], "Einschnitt")
