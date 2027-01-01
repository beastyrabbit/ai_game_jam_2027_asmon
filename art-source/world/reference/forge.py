"""Local Z up. The deck crew faces -Y, so reading direction on the wall is -X."""

from math import cos, exp, sin, tau

import bpy
import common
import measure
from forms import Part, chamfer, steps
from mathutils import Matrix, Vector
from metal import pipe

I, R, U, Z, W, Y, B, T = "Iron", "Primer", "Rubber", "Zinc", "Enamel", "Ochre", "Oxide", "Plate"


def finish(obj, width=0.002, segments=2, bevel=True):
    mesh = obj.data
    if mesh.attributes.get("sharp_edge"):
        mesh.attributes.remove(mesh.attributes["sharp_edge"])
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    if bevel:
        mod = obj.modifiers.new("Fold", "BEVEL")
        mod.width = width
        mod.segments = segments
        mod.angle_limit = 0.61
        mod.use_clamp_overlap = False
        mod.harden_normals = True
    mod = obj.modifiers.new("Faces", "WEIGHTED_NORMAL")
    mod.weight = 65
    bpy.context.view_layer.objects.active = obj
    for m in list(obj.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)
    return obj


def project(mesh):
    uv = mesh.uv_layers.active or mesh.uv_layers.new(name="UVMap")
    coords = []
    for f in mesh.polygons:
        i = max(range(3), key=lambda j: abs(f.normal[j]))
        s, t = ((1, 2), (0, 2), (0, 1))[i]
        key = mesh.materials[f.material_index].name.removeprefix("Ref_")
        for j in f.vertices:
            p = mesh.vertices[j].co
            if key == "Lever" and i == 1:
                coords.extend((0.5 - (p.x - f.center.x) / 0.075, 0.5 + (p.z - f.center.z) / 0.227))
            elif key == "Hatch" and i == 1:
                coords.extend((0.5 - (p.x + 0.91) / 1.326, 0.5 + (p.z - 1.551) / 0.968))
            elif key in ("Tread", "Flat") and i == 2:
                cx, cy = (0.99 if q > 0 else -0.99 for q in (p.x, p.y))
                flip = 1 if cx > 0 else -1
                coords.extend((0.5 + flip * (p.x - cx) / 1.806, 0.5 + flip * (p.y - cy) / 1.805))
            elif key in ("Cage", "Collar"):
                coords.extend((0.5 + p[s] / 0.15, p[t] / 0.20 if t == 2 else 0.5 + p[t] / 0.15))
            elif key.startswith("Rail"):
                coords.extend((0.5 + p.x / 0.86, p.z / 0.66))
            else:
                repeat = {
                    "Iron": 0.69,
                    "Plate": 0.82,
                    "Zinc": 0.22,
                    "Rubber": 0.24,
                    "Oxide": 0.47,
                    "Stone": 0.43,
                }.get(key, 1.62)
                coords.extend((p[s] / repeat, p[t] / repeat))
    uv.data.foreach_set("uv", coords)


def join(objects, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    obj = objects[0]
    bpy.context.view_layer.objects.active = obj
    if len(objects) > 1:
        bpy.ops.object.join()
    obj.name = name + "_reference"
    obj.hide_render = True
    obj.select_set(False)
    return obj


class Stock(Part):
    def __init__(self, mats):
        super().__init__(0)
        self.mats = mats
        self.extra = []

    def rod(self, mat, a, b, r, n=12):
        pipe(self, mat, [a, b], r, n)

    def plate(self, m, c, w, h, d, clip=0.035, angle=0):
        rot = Matrix.Rotation(angle, 3, "Y")
        self.solid(
            [
                [Vector(c) + rot @ Vector((x, v, z)) for x, z in chamfer(w * 0.5, h * 0.5, clip)]
                for v in (-d * 0.5, d * 0.5)
            ],
            m,
        )

    def bolt(self, x, y, z, r=0.024, kind=0):
        for low, high, rad, m, n in (
            (-0.09, 0.21, 1.47, U, 16),
            (0.18, 0.37, 1.28, B if kind == 1 else Z, 16),
            (0.35, 0.98, 1, Z if kind == 2 else I, 6),
            (0.95, 1.14, 0.56, Z, 10),
        ):
            self.rod(m, (x, y + r * low, z), (x, y + r * high, z), r * rad, n)
        if kind == 2:
            self.box(U, (x, y + r * 1.14, z), (0.78 * r, 0.002, 0.18 * r))

    def complete(self, name, width=0.0014):
        obj = self.object(name, self.mats)
        project(obj.data)
        finish(obj, width)
        if name.startswith("Screen"):
            obj.hide_render = True
            obj = measure.reduce(obj, 0.30)
        return join([obj, *self.extra], name)

    def skin(self, c, number, second):
        # The left panel is re-pressed. The other carries the service access hatch.
        verts, faces, coords = [], [], []
        nx, nz = 32, 44
        dx = [0.26, -0.37, 0.095][number - 7] * (-1 if second else 1)
        dz = [1.57, 1.12, 1.46][number - 7] - (0.53 if second else 0)
        for j, t in enumerate(steps(nz)):
            for i, s in enumerate(steps(nx)):
                x = (s - 0.5) * 1.70
                z = t * 2.42
                a, b = x - dx, z - dz
                dent = 0.038 * exp(-a * a / 0.069 - (b + 0.52 * a) ** 2 / 0.013) + 0.017 * exp(
                    -a * a / 0.17 - (b - 0.32 * a) ** 2 / 0.084
                )
                y = 0.183 + sin(t * tau * 2 + number) * sin(s * tau * 1.5) * 0.004 - dent
                verts.append((c - x, y, 0.245 + z))
                if i * j:
                    k = len(verts) - 1
                    face = (k - nx - 2, k - nx - 1, k, k - 1)
                    faces.append(face)
                    for q in face:
                        coords.extend((q % (nx + 1) / nx, q // (nx + 1) / nz))
        o = common.mesh_object("Drawn steel", verts, faces, [self.mats["Scar" if second else "Panel"]])
        o.data.uv_layers.new(name="UVMap").data.foreach_set("uv", coords)
        o.data.polygons.foreach_set("use_smooth", [True] * len(faces))
        thickness = o.modifiers.new("Gauge", "SOLIDIFY")
        thickness.thickness = 0.012
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.modifier_apply(modifier=thickness.name)
        self.extra.append(finish(o, 0.003))

    def mark(self, c, y, z, w, num):
        o = common.mesh_object(
            "Stamp",
            [(c - x * w, y, z + h * w) for x, h in ((-0.5, -0.5), (0.5, -0.5), (0.5, 0.5), (-0.5, 0.5))],
            [(0, 1, 2, 3)],
            [self.mats["Mark" + str(num)]],
        )
        o.data.uv_layers.new(name="UVMap").data.foreach_set("uv", [0, 0, 1, 0, 1, 1, 0, 1])
        self.extra.append(o)


def hinge(p, x, z):
    for s in (-1, 1):
        p.plate(I, (x + 0.083 * s, 0.201, z), 0.155, 0.187, 0.05, 0.022)
        for t in (-1, 1):
            p.bolt(x + s * 0.115, 0.225, z + t * 0.047, 0.015, 2)
    for i in range(3):
        h = z - 0.128 + i * 0.086
        p.rod(Z if i == 1 else B, (x, 0.242, h), (x, 0.242, h + 0.08), 0.035, 16)
    p.rod(I, (x, 0.242, z - 0.146), (x, 0.242, z + 0.146), 0.021, 12)
    p.rod(Z, (x, 0.242, z + 0.136), (x, 0.242, z + 0.152), 0.038)


def latch(p, x, z):
    p.plate(U, (x, 0.205, z), 0.186, 0.437, 0.041, 0.045)
    p.plate(I, (x, 0.23, z), 0.161, 0.412, 0.021, 0.036)
    for s in (-1, 1):
        p.bolt(x, 0.242, z + s * 0.161, 0.017, 2)
        p.box(Z, (x + s * 0.052, 0.253, z + 0.053), (0.018, 0.056, 0.117))
    p.rod(B, (x - 0.081, 0.272, z + 0.087), (x + 0.081, 0.272, z + 0.087), 0.019)
    p.plate("Lever", (x, 0.28, z - 0.033), 0.075, 0.227, 0.03, 0.021)
    pipe(
        p,
        Z,
        [
            (x + dx, 0.303, z + dz)
            for dx, dz in (
                (-0.053, -0.067),
                (-0.05, 0.139),
                (-0.036, 0.152),
                (0.036, 0.152),
                (0.05, 0.139),
                (0.053, -0.067),
            )
        ],
        0.009,
        8,
    )
    p.rod(U, (x - 0.043, 0.301, z - 0.104), (x + 0.043, 0.301, z - 0.104), 0.016)


def wall(mats, num, beacon, socket):
    p = Stock(mats)
    p.box(I, (0, -0.055, 1.43), (3.86, 0.224, 2.86))
    for k, c in enumerate((0.91, -0.91)):
        p.plate(U, (c, 0.077, 1.455), 1.804, 2.536, 0.041, 0.094)
        p.plate(B, (c, 0.095, 1.455), 1.755, 2.487, 0.022, 0.056)
        p.skin(c, num, k)
        for s in (-1, 1):
            p.box(I, (c + 0.86 * s, 0.178, 1.455), (0.03, 0.052, 2.44))
            for j, h in enumerate((0.204, 0.861, 1.55, 2.216)):
                p.bolt(c + s * 0.754, 0.183, h + 0.245, 0.035, (j + k + num) % 3)
            p.box(T, (c, 0.174, 1.455 + s * 1.22), (1.72, 0.05, 0.031))
            p.beam(T, (c - 0.78, -0.20, 1.45), (c + 0.78, -0.20, 1.45 + s * 1.18), 0.093)
        # Second, pinned field-repair plate and a gasket over the original skin.
        if k:
            p.plate(U, (c, 0.205, 1.551), 1.365, 1.006, 0.052, 0.11)
            p.plate("Hatch", (c, 0.236, 1.551), 1.326, 0.968, 0.022, 0.09)
            p.mark(c, 0.248, 1.548, 0.856, num)
            for s in (-1, 1):
                for t in (-1, 1):
                    p.bolt(c + s * 0.561, 0.247, 1.551 + t * 0.38, 0.026)
                for j in range(4):
                    p.plate(Z, (c + s * 0.537, 0.249, 1.407 + j * 0.058), 0.122, 0.017, 0.007, 0.005)
        else:
            x = c + [0.42, -0.33, 0.25][num - 7]
            z = [0.81, 2.25, 0.618][num - 7]
            a = [0.17, -0.095, -0.215][num - 7]
            w = [0.61, 0.71, 0.83][num - 7]
            p.plate(B, (x, 0.201, z), w + 0.036, 0.347, 0.035, 0.038, a)
            p.plate(T if num != 8 else W, (x, 0.223, z), w, 0.307, 0.021, 0.035, a)

            def on(dx, dz, y=0.234, x=x, a=a, z=z):
                return (x + dx * cos(a) + dz * sin(a), y, z + dz * cos(a) - dx * sin(a))

            for s in (-1, 1):
                for t in (-1, 1):
                    p.bolt(*on(s * (w / 2 - 0.055), t * 0.096), 0.018, 1)
                # Interrupted welds, with a succession of scalloped beads.
                for j in range(3):
                    path = [on(w * ((j + f * 0.79) / 3 - 0.45), s * 0.153, 0.224) for f in steps(39)]
                    pipe(p, Z if j == 1 else B, path, [0.008 + 0.0019 * cos(i * 2.14) for i in range(40)], 6)
            for j in range(3):
                p.plate(Y, on(0.061 * (j - 1), 0, 0.237), 0.033, 0.152, 0.007, 0.005, a + 0.42)
    for x in (-1.895, 1.895, 0):
        if x:
            p.plate(I, (x, 0, 1.5), 0.19, 3, 0.46, 0.035)
            p.box(U, (x, 0.235, 1.51), (0.155, 0.022, 2.793))
            p.plate(R, (x, 0.249, 1.51), 0.111, 2.724, 0.018, 0.02)
            for z in (0.12, 0.334, 2.47, 2.8):
                p.box(T, (x, 0.254, z), (0.194, 0.032, 0.118))
                p.bolt(x, 0.27, z, 0.025)
            for z in (2.55, 2.61, 2.67):
                p.plate(Y, (x, 0.263, z), 0.112, 0.034, 0.01, 0.006, -0.28)
            for z in (0.88, 1.98):
                hinge(p, x * 0.947, z)
            latch(p, x * 0.947, 1.418)
        else:
            p.box(I, (0, 0.158, 1.45), (0.107, 0.126, 2.66))
            for z in (0.53, 1.47, 2.424):
                latch(p, x, z)
    for side in (-1, 1):
        for h in (0.386, 1.486, 2.52):
            p.box(T, (1.971 * side, 0, h), (0.039, 0.349, 0.489))
            p.box(U, (1.992 * side, 0, h), (0.007, 0.27, 0.39))
            for j in range(5):
                p.box(R if j == 4 else I, (1.997 * side, 0, h + (j - 2) * 0.066), (0.006, 0.21, 0.03))
    for z in (0.115, 2.786):
        p.plate(T, (0, 0.013, z), 3.626, 0.178, 0.42, 0.033)
        p.box(U, (0, 0.225, z), (3.518, 0.012, 0.097))
        p.box(Z, (0, 0.236, z - 0.029), (3.47, 0.012, 0.014))
        for i in range(7):
            x = (i - 3) * 0.52
            p.plate(I, (x, 0.24, z), 0.226, 0.114, 0.026, 0.022)
            for s in (-1, 1):
                p.bolt(x + s * 0.072, 0.252, z, 0.018)
    p.box(Z, (0, -0.021, 2.888), (3.734, 0.404, 0.03))
    for x in (-1.89, 1.89):
        p.box(T, (x, 0, 2.949), (0.211, 0.503, 0.072))
        p.box(I, (x, 0, 0.071), (0.21, 0.52, 0.142))
    # Keep the lamp on the inside of the post, below the original height limit.
    if num == 7:
        x = -1.889
        p.box(I, (x, 0.34, 2.4), (0.205, 0.27, 0.078))
        p.extra.append(copy_mesh(beacon, (x, 0.403, 2.439), 1.46))
        p.extra.append(copy_mesh(socket, (x, 0.256, 2.323), 1.55, tau / 4))
        for s in (-1, 1):
            pipe(
                p,
                U if s == 1 else Y,
                [
                    (x + s * 0.027 + 0.045 * sin(t * 9), 0.306 + 0.064 * sin(t * 3) ** 2, 2.073 - 1.855 * t)
                    for t in steps(46)
                ],
                0.016,
                10,
            )
        for z in (0.331, 1.034, 1.76):
            p.box(T, (x, 0.32, z), (0.155, 0.124, 0.036))
    return p.complete("Screen" + str(num))


def copy_mesh(obj, offset, scale, angle=0):
    mesh = obj.data.copy()
    mesh.transform(Matrix.Translation(offset) @ Matrix.Rotation(angle, 4, "Z") @ Matrix.Scale(scale, 4))
    o = bpy.data.objects.new("Fitting", mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


def leg(mats):
    p = Stock(mats)
    p.box(I, (-0.43, 0, 0.048), (1.5, 0.28, 0.096))
    p.box(T, (-0.43, 0, 0.102), (1.46, 0.236, 0.025))
    for x, z in ((-1, 0.157), (-0.16, 0.924)):
        for s in (-1, 1):
            p.box(I, (x, 0.113 * s, z), (0.202, 0.041, 0.19))
            p.rod(B, (x, 0.129 * s, z), (x, 0.146 * s, z), 0.084, 20)
            p.rod(Z, (x, 0.144 * s, z), (x, 0.163 * s, z), 0.066, 20)
            p.rod(I, (x, 0.162 * s, z), (x, 0.172 * s, z), 0.049, 6)
            p.rod(Y, (x, 0.172 * s, z), (x, 0.176 * s, z), 0.023)
        p.rod(U, (x, -0.11, z), (x, 0.11, z), 0.105, 18)
    # The upper pivot reaches the frame even on the recessed lamp panel.
    p.box(T, (0.027, 0, 0.925), (0.365, 0.214, 0.19))
    p.box(I, (0.183, 0, 0.925), (0.056, 0.291, 0.287))
    for side in (-1, 1):
        p.rod(B, (0.127, 0.106 * side, 0.925), (0.127, 0.131 * side, 0.925), 0.042)
        p.rod(Z, (0.127, 0.13 * side, 0.925), (0.127, 0.143 * side, 0.925), 0.029, 6)
    a, b = Vector((-1, 0, 0.157)), Vector((-0.16, 0, 0.924))

    def ram(m, l, h, r, n=16):
        p.rod(m, a.lerp(b, l), a.lerp(b, h), r, n)

    ram(Z, 0.04, 0.96, 0.058, 20)
    ram(R, 0.088, 0.57, 0.093, 20)
    for t in (0.11, 0.18, 0.49, 0.557, 0.846, 0.905):
        ram(I, t - 0.024, t + 0.024, 0.103)
    for t in (0.155, 0.515, 0.589):
        ram(Y, t - 0.009, t + 0.009, 0.098)
    for i in range(8):
        ram(U, 0.71 + i * 0.017, 0.721 + i * 0.017, 0.071)
    for s in (-1, 1):
        p.box(T, (-0.48, 0.126 * s, 0.122), (0.715, 0.019, 0.053))
        for x in (-0.735, -0.282, -0.085):
            p.rod(B, (x, s * 0.076, 0.11), (x, s * 0.076, 0.125), 0.034)
            p.rod(Z, (x, s * 0.076, 0.12), (x, s * 0.076, 0.143), 0.024, 6)
    return p.complete("Leg", 0.0022)


def deck(mats):
    p = Stock(mats)
    p.box(U, (0, 0, -0.214), (4, 4, 0.272))
    for x in (-0.99, 0.99):
        for y in (-0.99, 0.99):
            p.box(I, (x, y, -0.047), (1.956, 1.956, 0.084))
            p.box("Tread" if x * y < 0 else "Flat", (x, y, -0.013), (1.806, 1.805, 0.026))
            for s in (-1, 1):
                p.box(B, (x + s * 0.936, y, -0.005), (0.015, 1.686, 0.009))
                for t in (-1, 1):
                    a, b = x + s * 0.852, y + t * 0.855
                    p.rod(U, (a, b, -0.002), (a, b, 0.003), 0.049, 12)
                    p.rod(Z, (a, b, 0.001), (a, b, 0.007), 0.032, 6)
                    p.rod(I, (a, b, 0.006), (a, b, 0.009), 0.014, 6)
                p.box(I, (x, y + s * 0.845, -0.001), (0.49, 0.067, 0.007))
                for j in range(8):
                    p.box(U, (x + (j - 3.5) * 0.056, y + s * 0.845, 0.003), (0.031, 0.053, 0.005), 17)
            if x * y < 0:
                for s in (-1, 1):
                    p.box(Y, (x, y + s * 0.933, -0.002), (0.63, 0.021, 0.006))
    return p.complete("Deck", 0.0014)


def cable(mats):
    p = Stock(mats)
    for s in (-1, 1):
        pipe(
            p,
            U if s == 1 else I,
            [(4 * t, 0.075 * s + 0.38 * sin(t * tau), 0.046) for t in steps(64)],
            0.043,
            12,
        )
        for x in (0, 4):
            for m, dx, w, r in (
                (R, 0.0, 0.077, 0.069),
                (Z, 0.042, 0.016, 0.063),
                (U, 0.072, 0.054, 0.052),
                (Y, 0.105, 0.017, 0.05),
                (I, 0.147, 0.059, 0.046),
            ):
                a = x + dx * (1 if x == 0 else -1)
                p.rod(
                    m,
                    (a - w / 2, s * 0.075 + (a - x) * 0.575, 0.066),
                    (a + w / 2, s * 0.075 + (a - x) * 0.575, 0.066),
                    r,
                )
    for x in (0, 4):
        p.box(I, (x, 0, 0.063), (0.139, 0.336, 0.12))
        p.box(R, (x, 0, 0.12), (0.121, 0.313, 0.021))
        for s in (-1, 1):
            p.rod(Z, (x, s * 0.129, 0.126), (x, s * 0.129, 0.136), 0.019, 6)
    return p.complete("Cable")


def case(mats):
    p = Stock(mats)
    p.box(I, (0, 0, 0.432), (0.865, 1.166, 0.717))
    for side in (-1, 1):
        p.box(U, (0, side * 0.493, 0.047), (0.956, 0.197, 0.094))
        p.plate(U, (0, side * 0.586, 0.396), 0.80, 0.578, 0.058, 0.068)
        p.plate(W, (0, side * 0.615, 0.393), 0.757, 0.537, 0.021, 0.059)
        p.plate(I, (0, side * 0.631, 0.437), 0.513, 0.242, 0.029, 0.037)
        for j in range(3):
            p.plate(T, (0, side * 0.63, 0.192 + j * 0.037), 0.531, 0.024, 0.021, 0.008)
        pipe(
            p,
            Z,
            [
                (x, side * y, z)
                for x, y, z in (
                    (-0.188, 0.643, 0.478),
                    (-0.188, 0.703, 0.447),
                    (-0.168, 0.713, 0.4),
                    (0.168, 0.713, 0.4),
                    (0.188, 0.703, 0.447),
                    (0.188, 0.643, 0.478),
                )
            ],
            0.018,
        )
        p.rod(U, (-0.116, side * 0.713, 0.4), (0.116, side * 0.713, 0.4), 0.024)
        for t in (-1, 1):
            p.box(B, (side * 0.403, t * 0.551, 0.408), (0.134, 0.146, 0.752))
            p.box(R, (side * 0.453, t * 0.567, 0.401), (0.058, 0.136, 0.627))
            p.box(T, (side * 0.411, t * 0.553, 0.111), (0.155, 0.171, 0.096))
            p.box(T, (side * 0.411, t * 0.553, 0.747), (0.155, 0.171, 0.122))
            p.box(T, (side * 0.432, t * 0.285, 0.421), (0.077, 0.109, 0.683))
            p.box(U, (side * 0.478, t * 0.285, 0.621), (0.061, 0.144, 0.251))
            p.box(Z, (side * 0.509, t * 0.285, 0.62), (0.036, 0.103, 0.188))
            p.box(Y, (side * 0.533, t * 0.285, 0.587), (0.017, 0.086, 0.079))
            p.rod(
                I, (side * 0.536, t * 0.285 - 0.063, 0.671), (side * 0.536, t * 0.285 + 0.063, 0.671), 0.019
            )
            for z in (0.168, 0.605, 0.765):
                p.bolt(t * 0.421, 0.629, z, 0.015, 2)
        p.box(W, (side * 0.437, 0, 0.388), (0.024, 1.048, 0.479))
        for j in range(4):
            p.box(I, (side * 0.46, 0, 0.23 + j * 0.096), (0.027, 0.334, 0.051))
        p.box(U, (0, side * 0.28, 0.818), (0.947, 0.111, 0.063))
        p.box(R, (0, side * 0.28, 0.85), (0.683, 0.086, 0.016))
    p.box(U, (0, 0, 0.677), (0.934, 1.235, 0.035))
    p.box(T, (0, 0, 0.747), (0.941, 1.234, 0.105))
    p.box(R, (0, 0, 0.8), (0.725, 1.135, 0.018))
    p.box(I, (0, 0, 0.813), (0.507, 0.303, 0.022))
    for i in range(19):
        p.box(W, (i * 0.021 - 0.184, 0, 0.827), (0.015 if i % 3 else 0.007, 0.133 if i % 4 else 0.159, 0.006))
    return p.complete("Case", 0.0028)


def lamp(mats):
    p = Stock(mats)
    p.box(I, (0, 0, 0.047), (0.49, 0.31, 0.094))
    p.box(U, (0, 0, 0.101), (0.433, 0.273, 0.037))
    p.box("Sodium", (0, 0, 0.144), (0.37, 0.213, 0.081))
    for i in range(-3, 4):
        x = i * 0.064
        pipe(
            p,
            T,
            [
                (x, y, z)
                for y, z in (
                    (-0.132, 0.089),
                    (-0.132, 0.17),
                    (-0.106, 0.198),
                    (0.106, 0.198),
                    (0.132, 0.17),
                    (0.132, 0.089),
                )
            ],
            0.009,
            8,
        )
    for x in (-0.215, 0.215):
        p.box(R, (x, 0, 0.132), (0.051, 0.259, 0.102))
        for y in (-0.087, 0.087):
            p.rod(Z, (x, y, 0.176), (x, y, 0.191), 0.017, 6)
    return p.complete("Lamp", 0.003)


def pedestal(mats):
    p = Stock(mats)
    p.box(I, (0, 0, 0.165), (0.856, 0.174, 0.33))
    p.box(T, (0, 0, 0.029), (0.856, 0.199, 0.058))
    p.box(B, (0, 0, 0.316), (0.856, 0.195, 0.033))
    p.plate(U, (0, 0.088, 0.178), 0.797, 0.2, 0.012, 0.037)
    p.plate(T, (0, 0.096, 0.178), 0.732, 0.16, 0.008, 0.035)
    for x in (-0.312, 0.312):
        p.bolt(x, 0.098, 0.178, 0.018)
    for i in range(-2, 3):
        p.plate(I, (i * 0.089, 0.101, 0.181), 0.042, 0.092, 0.008, 0.012, 0.48)
    return p.complete("Base")
