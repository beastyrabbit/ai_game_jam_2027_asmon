"""Section sweeps and metric UVs. Coordinates in metres, Z up, wall behind +Y."""

import random
from math import cos, sin, tau

import bmesh
import bpy
import numpy as np
from mathutils import Vector


def grid(name, mat, f, n, m):
    xyz = np.ascontiguousarray(f, dtype="float32").reshape(-1, 3)
    ix = np.arange(n * m, dtype="int32").reshape(n, m)[:-1, :-1].ravel()
    face = (ix[:, None] + np.array([0, 1, m + 1, m], dtype="int32")).ravel()
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(len(xyz))
    mesh.vertices.foreach_set("co", xyz.ravel())
    mesh.loops.add(len(face))
    mesh.loops.foreach_set("vertex_index", face)
    mesh.polygons.add(len(ix))
    mesh.polygons.foreach_set("loop_start", np.arange(len(ix), dtype="int32") * 4)
    mesh.update()
    mesh.materials.append(bpy.data.materials[mat])
    return mesh


def place(mesh, maps, recipes, master=False):
    obj = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.collection.objects.link(obj)
    if master:
        if "rest" in mesh:
            del mesh["rest"]
        return obj
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.triangulate(bm, faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    xyz = np.empty(len(mesh.vertices) * 3, "f")
    mesh.vertices.foreach_get("co", xyz)
    idx = np.empty(len(mesh.loops), "i")
    mesh.loops.foreach_get("vertex_index", idx)
    xyz = xyz.reshape(-1, 3)[idx].reshape(-1, 3, 3)
    norm = np.cross(xyz[:, 1] - xyz[:, 0], xyz[:, 2] - xyz[:, 0])
    axis = np.abs(norm).argmax(1)
    uv = xyz[:, :, [0, 1]].copy()
    uv[axis == 0] = xyz[axis == 0][:, :, [1, 2]]
    uv[axis == 1] = xyz[axis == 1][:, :, [0, 2]]
    slots = np.empty(len(mesh.polygons), "i")
    mesh.polygons.foreach_get("material_index", slots)
    for i, mat in enumerate(mesh.materials):
        key = recipes[mat.name]["set"]
        if key == "Smoke":
            uv[slots == i] -= [0.821, 0.95]
        if key == "Casting":
            uv[slots == i] += [2.244, -1]
        if key == "Wood":
            uv[slots == i, :, 0] += 2.65
        if key in ["Wall", "Floor"]:
            # Project fractured walls onto the strongest axis on steep exposed faces.
            axis_up = 1 if key == "Wall" else 2
            ids = (slots == i) & (np.abs(norm[:, axis_up]) > 0.42 * np.linalg.norm(norm, axis=1))
            uv[ids] = xyz[ids][:, :, [0, 2 if key == "Wall" else 1]] + [
                3,
                0 if key == "Wall" else 4.5,
            ]
        if key == "Patch":
            uv[slots == i] += [0.4, -1.93]
        uv[slots == i] /= maps[key]["metres"]
    if "rest" in mesh:
        v = np.zeros((len(mesh.vertices), 2))
        flat = np.asarray(mesh["rest"]).reshape(-1, 3)
        v[flat[:, 0].astype(int)] = flat[:, 1:]
        rest = v[idx].reshape(-1, 3, 2)
        a, b = rest[:, 1] - rest[:, 0], rest[:, 2] - rest[:, 0]
        area = abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0])
        ratio = area / np.maximum(np.linalg.norm(norm, axis=1), 1e-14)
        # Keep the oil stain and lettering in place across folds. For compressed
        # cloth triangles limit the footprint about its own centre. Only the thin
        # edge joining front to back has zero area here and uses box projection.
        ids = area > 1e-12
        scale = np.sqrt(np.clip(ratio[ids], 0.30, 1.10) / ratio[ids])
        centre = rest[ids].mean(axis=1, keepdims=True)
        rest[ids] = centre + (rest[ids] - centre) * scale[:, None, None]
        for i, mat in enumerate(mesh.materials):
            key = recipes[mat.name]["set"]
            if key in ("Wipe", "Petition"):
                faces = ids & (slots == i)
                uv[faces] = rest[faces] / maps[key]["metres"]
        del mesh["rest"]
    mesh.uv_layers.new(name="Surface").data.foreach_set("uv", uv.ravel())
    return obj


class Smith:
    def __init__(self, lod):
        self.lod = lod
        self.r = random.Random(75)
        self.v, self.f, self.m = [], [], []
        self.lights = []
        self.coords = {}
        self.heat = {}

    def count(self, n):
        return max(5, round(n * [1, 0.6, 0.36, 2][self.lod]))

    def finish(self, name):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.v, [], self.f)
        mats = list(dict.fromkeys(self.m))
        for mat in mats:
            mesh.materials.append(bpy.data.materials[mat])
        mesh.polygons.foreach_set("material_index", np.array([mats.index(m) for m in self.m], "i"))
        if self.coords:
            mesh["rest"] = [val for k, uv in self.coords.items() for val in (float(k), *uv)]
            self.coords.clear()
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        for e in bm.edges:
            e.smooth = e.is_manifold and e.calc_face_angle(2) < 0.85
        for f in bm.faces:
            f.smooth = True
        bm.to_mesh(mesh)
        bm.free()
        if self.heat:
            # Relative height in the red vertex channel, retained in the FBX.
            values = np.zeros((len(mesh.vertices), 4), dtype="f")
            values[:, 3] = 1
            for index, height in self.heat.items():
                values[index, 0] = height
            channel = mesh.color_attributes.new(name="Heat", type="FLOAT_COLOR", domain="POINT")
            channel.data.foreach_set("color", values.ravel())
            self.heat.clear()
        self.v, self.f, self.m = [], [], []
        return mesh

    def sweep(self, mat, rows, loop=False):
        w = len(rows[0])
        base = len(self.v)
        for row in rows:
            self.v.extend(row)
        for i in range(len(rows) - int(not loop)):
            a = base + i * w
            b = base + (i + 1) % len(rows) * w
            for j in range(w):
                k = (j + 1) % w
                self.f.append((a + j, a + k, b + k, b + j))
                self.m.append(mat)
        if not loop:
            self.f.extend(
                (list(reversed(range(base, base + w))), list(range(len(self.v) - w, len(self.v))))
            )
            self.m.extend([mat, mat])

    def box(self, mat, c, size, r=0.003, yaw=0):
        x, y, z = c
        a, b, h = [v / 2 for v in size]
        r = min(r, a * 0.6, b * 0.6, h * 0.6)
        profiles = (
            [(-h, 0), (h, 0)]
            if self.lod == 2 or not r
            else [(-h, r * 0.65), (-h + r, 0), (h - r, 0), (h, r * 0.65)]
        )
        rows = []
        for t, d in profiles:
            row = []
            for j, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
                for i in range(2 if r else 1):
                    angle = (j + i) * tau / 4
                    u, v = sx * (a - r) + (r - d) * cos(angle), sy * (b - r) + (r - d) * sin(angle)
                    row.append(
                        (x + u * cos(yaw) - v * sin(yaw), y + u * sin(yaw) + v * cos(yaw), z + t)
                    )
            rows.append(row)
        start = len(self.m)
        self.sweep(mat, rows)
        # Exposed steel only along the lips of handled or struck panels.
        if len(rows) == 4 and mat in ("Red", "Paint", "Enamel") and a > 0.045:
            for j in (0, 2):
                for i in (0, 2, 4, 6):
                    if (i + j + round((x + y + z) * 73)) % 5 < 2:
                        self.m[start + j * 8 + i] = "Scuff"

    def pipe(self, mat, pts, r, n=12):
        pts = list(map(Vector, pts))
        u = None
        n = self.count(n) if n != 6 else n
        rows = []
        for i, c in enumerate(pts):
            t = (pts[min(len(pts) - 1, i + 1)] - pts[max(i - 1, 0)]).normalized()
            u = t.orthogonal().normalized() if i == 0 else (u - u.dot(t) * t).normalized()
            v = t.cross(u)
            rad = r[i] if isinstance(r, list) else r
            rows.append([c + rad * (cos(j * tau / n) * u + sin(j * tau / n) * v) for j in range(n)])
        self.sweep(mat, rows)

    def rod(self, mat, start, end, r, n=12):
        self.pipe(mat, [start, end], r, n)

    def ring(self, mat, c, r, w, h, axis="z", n=40):
        x, y, z = c
        rows = []
        for j in range(self.count(n)):
            t = tau * j / self.count(n)
            row = []
            for a, b in ((r - w, -h / 2), (r, -h / 2), (r, h / 2), (r - w, h / 2)):
                u, v = a * cos(t), a * sin(t)
                row.append((x + u, y + v, z + b) if axis == "z" else (x + u, y + b, z + v))
            rows.append(row)
        self.sweep(mat, rows, True)

    def bolt(self, x, y, z, r=0.013):
        self.rod("Rim", (x, y + 0.004, z), (x, y - 0.004, z), r * 1.38)
        self.rod("Tool", (x, y - 0.004, z), (x, y - r, z), r, 6)

    def light(self, name, c, color, power, r):
        self.lights.append(
            {"name": name, "location": c, "colour": color, "watts": power, "radius": r}
        )
