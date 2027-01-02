"""Small swept solids. Points in metres, angles in degrees, Z up."""

import math
from math import cos, radians, sin

import bmesh
import common
from build_graybox import FACES, corners
from mathutils import Vector


def polar(r, a, z, t=0):
    a = radians(a)
    return (r * cos(a) - t * sin(a), r * sin(a) + t * cos(a), z)


def steps(n):
    return [i / n for i in range(n + 1)]


def rect(x0, x1, y0, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def chamfer(x, y, d):
    return [
        (-x + d, -y),
        (x - d, -y),
        (x, -y + d),
        (x, y - d),
        (x - d, y),
        (-x + d, y),
        (-x, y - d),
        (-x, -y + d),
    ]


class Part:
    def __init__(self, lod):
        self.lod = lod
        self.v, self.f, self.slots, self.hulls = [], [], [], []
        self.N = (12, 6, 3)[lod]

    def solid(self, rows, mat, collision=False):
        """Loft closed cross sections. Optionally label each strip separately."""
        base, w = len(self.v), len(rows[0])
        self.v.extend(p for row in rows for p in row)
        for i in range(len(rows) - 1):
            for j in range(w):
                a, b = base + i * w + j, base + i * w + (j + 1) % w
                self.f.append((a, b, b + w, a + w))
                self.slots.append(mat[j] if isinstance(mat, list) else mat)
        self.f.extend((list(reversed(range(base, base + w))), list(range(len(self.v) - w, len(self.v)))))
        self.slots.extend([mat[0] if isinstance(mat, list) else mat] * 2)
        if collision:
            assert w == 4 and len(rows) == 2
            self.hulls.append((self.v[base:], FACES))

    def box(self, mat, center, size, yaw=0, pitch=0, collision=False):
        pts = corners({"center": center, "size": size, "yaw": yaw, "pitch": pitch})
        # Small folded edges catch grazing light. Keep the original eight hull vertices.
        if (
            self.lod
            or type(self) is not Part
            or min(size) < 0.018
            or max(size) < 0.14
            or mat in ("Wasser", "Erde", "Licht", "Funke", "Schein", "Glut")
        ):
            self.solid([pts[:4], pts[4:]], mat, collision)
            return
        if collision:
            self.hulls.append((pts, FACES))
        r = min(0.012, min(size) * 0.14)
        u, v, w = ((pts[i] - pts[0]).normalized() for i in (1, 3, 4))
        a, b, c = (d / 2 for d in size)
        origin = Vector(center)
        self.solid(
            [
                [origin + x * u + y * v + z * w for x, y in chamfer(a - d, b - d, r - 0.5 * d)]
                for z, d in ((-c, r), (-c + r, 0), (c - r, 0), (c, r))
            ],
            mat,
        )

    def lathe(self, mat, profile, a, b, count=None, dz=0):
        self.solid(
            [[polar(r, a + (b - a) * t, z + t * dz) for r, z in profile] for t in steps(count or self.N)], mat
        )

    def arc(self, mat, r0, r1, z0, z1, a, b, count=None, dz=0):
        self.lathe(mat, rect(r0, r1, z0, z1), a, b, count, dz)

    def wedge(self, r0, r1, z0, z1, a, b, dz=0):
        """Convex sector for collision. Slope across the chord at mid-radius."""
        mid = (a + b) / 2
        span = (r0 + r1) * sin(radians((b - a) / 2))

        def elev(r, angle):
            return dz * (0.5 + r * sin(radians(angle - mid)) / span)

        pts = [
            polar(r, angle, z + elev(r, angle))
            for z in (z0, z1)
            for r, angle in ((r0, a), (r1, a), (r1, b), (r0, b))
        ]
        self.hulls.append((pts, FACES))

    def beam(self, mat, a, b, width, depth=None):
        d = (Vector(b) - Vector(a)).normalized()
        u = d.orthogonal().normalized() * (width / 2)
        v = d.cross(u).normalized() * ((depth or width) / 2)
        self.solid([[Vector(p) + x * u + y * v for x, y in rect(-1, 1, -1, 1)] for p in (a, b)], mat)

    def object(self, name, materials):
        keys = sorted(set(self.slots))
        obj = common.mesh_object(
            name, self.v, self.f, [materials[k] for k in keys], [keys.index(k) for k in self.slots]
        )
        mesh = obj.data
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()
        assert not mesh.validate(), name
        assert all(p.area > 1e-9 for p in mesh.polygons), name
        # Planar mapping at four metres per repeat. Keep the UV scale across every LOD.
        coords = []
        for face in mesh.polygons:
            axis = max(range(3), key=lambda i: abs(face.normal[i]))
            u, v = ((1, 2), (0, 2), (0, 1))[axis]
            chart = getattr(self, "flow_uv", {}).get(face.index)
            for i in face.vertices:
                if chart:
                    coords.extend(chart[i])
                    continue
                p = mesh.vertices[i].co
                coords.extend((p[u] / 4, p[v] / 4))
        mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", coords)
        mesh.set_sharp_from_angle(angle=math.radians(getattr(self, "smooth_angle", 24)))
        mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
        return obj
