"""Blender 5.3.1. Shape coordinates in metres until final normalization."""

from pathlib import Path
from math import sin, cos, pi, tau
from mathutils import Vector as V
from random import Random
import bpy, sys, json, os

src = Path(__file__).resolve().parent
out = src.parent / "export/plants"
docs = src.parents[1] / "_bmad-output/pflanzen"
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.filepath = "//"
scene.unit_settings.system = "METRIC"
scene.unit_settings.scale_length = 0.01
scene.unit_settings.length_unit = "CENTIMETERS"
bpy.context.preferences.filepaths.save_version = 0
Z = V((0, 0, 1))


def ray(a):
    return V((cos(a), sin(a), 0))


def grid(count):
    return [i / count for i in range(count + 1)]


mat = bpy.data.materials.new("M_Wetland")
mat.diffuse_color = (0.22, 0.11, 0.04, 1)


class Shape:
    def __init__(self, lod):
        self.lod = lod
        self.points = []
        self.faces = []
        self.uv = []
        self.wind = []
        self.hulls = []

    def point(self, p, tile, u, v, w=0):
        self.points.append(p)
        x, y, wid, ht = (
            (0, 0.5, 0.5, 0.5),
            (0.5, 0.5, 0.5, 0.5),
            (0, 0.25, 0.25, 0.25),
            (0.5, 0, 0.5, 0.5),
            (0.25, 0.25, 0.25, 0.25),
            (0, 0, 0.25, 0.25),
            (0.25, 0, 0.125, 0.25),
            (0.375, 0.125, 0.125, 0.125),
            (0.375, 0, 0.125, 0.125),
        )[tile]
        self.uv.append((x + wid * (0.025 + 0.95 * u), y + ht * (0.025 + 0.95 * v)))
        self.wind.append((w, float(tile in (1, 3, 4, 5, 6)), float(tile == 2), 0))
        return len(self.points) - 1

    def strip(self, rows):
        for a, b in zip(rows, rows[1:]):
            for i in range(len(a) - 1):
                self.faces.append((a[i], a[i + 1], b[i + 1], b[i]))

    def tube(self, path, radii, n, tile=0, wind=None, bark=False):
        rows = []
        axis = None
        for i, (p, r) in enumerate(zip(path, radii)):
            d = (path[min(i + 1, len(path) - 1)] - path[max(0, i - 1)]).normalized()
            if axis is None:
                axis = d.orthogonal().normalized()
            across = d.cross(axis).normalized()
            axis = across.cross(d)
            row = []
            for u in grid(n):
                a = tau * u
                q = p + (cos(a) * axis + sin(a) * across) * r * (
                    1 + 0.093 * sin(5 * a + 0.41 * i) + 0.055 * cos(3 * a)
                    if bark
                    else 1
                )
                if bark:
                    q += d * (0.136 * r * sin(3 * a + 0.63 * i))
                row.append(
                    self.point(q, tile, u, i / (len(path) - 1), wind[i] if wind else 0)
                )
            rows.append(row)
        self.strip(rows)
        self.faces.extend([tuple(reversed(rows[0][:-1])), tuple(rows[-1][:-1])])

    def joint(self, p, d, r):
        if self.lod >= 2:
            return
        if self.lod == 1 or r < 0.1:
            self.tube(
                [p + d * r * k for k in (-0.26, -0.07, 0.14, 0.24)],
                [r, r * 1.25, r * 1.19, r * 0.94],
                5 if self.lod else 17,
                bark=True,
            )
            return
        x = d.orthogonal().normalized()
        y = d.cross(x)
        rows = []
        for z, rad in [
            (-0.29, 0.89),
            (-0.17, 1.08),
            (-0.11, 1.17),
            (-0.015, 1.23),
            (0.054, 1.17),
            (0.11, 1.2),
            (0.19, 1.11),
            (0.26, 0.9),
        ]:
            row = []
            for u in grid(40):
                a = tau * u
                bulge = (
                    0.057 * sin(5 * a + 3 * z)
                    + 0.045 * sin(11 * a + z)
                    + 0.042 * cos(3 * a)
                )
                ridge = (
                    z
                    + 0.115 * sin(3 * a + 0.3)
                    + 0.052 * sin(7 * a + 0.49)
                    + 0.019 * sin(18 * a + z)
                )
                q = p + r * ((x * cos(a) + y * sin(a)) * (rad + bulge) + d * ridge)
                row.append(self.point(q, 0, u, 0.63 + 0.45 * z))
            rows.append(row)
        self.strip(rows)
        if r > 0.1:
            for j in range(17):
                a = tau * j / 17
                v = x * cos(a) + y * sin(a)
                q = p + d * r * (0.115 * sin(3 * a + 0.3) + 0.052 * sin(7 * a + 0.49))
                self.tube(
                    [
                        q + v * r * 1.07,
                        q + v * r * 1.214,
                        q + v * r * (1.25 + 0.064 * sin(7 * a)) + d * r * 0.077,
                    ],
                    [r * 0.1, r * 0.057, r * 0.009],
                    5,
                    bark=True,
                )

    def root(self, h, a, stretch, tree):
        l = self.lod
        d = ray(a)
        side = Z.cross(d)
        R = h * (0.151 if tree else 0.221) * stretch
        r = h * (0.021 if tree else 0.015)

        def curve(t):
            return (
                d * R * (1 - (1 - t) ** 1.72)
                + side * (0.08 * R * sin(t * pi))
                + Z * h * (0.183 * (1 - t**1.72) - 0.016 * t**1.72)
            )

        ts = grid((14, 4, 3, 2)[l])
        self.tube(
            [curve(t) for t in ts],
            [r * (1.38 - 0.98 * t) for t in ts],
            (13, 5, 4, 3)[l],
            bark=True,
        )
        if tree:
            # Raised buttress stays above the arch, leaving the passage clear.
            rows = []
            for t in ts:
                ring = []
                lift = 0.12 * (1 - t) ** 2.1
                for j in range((14, 8, 6, 4)[l] + 1):
                    u = j / (14, 8, 6, 4)[l]
                    ang = tau * u
                    top = (1 - cos(ang)) * 0.5
                    pt = curve(t) + Z * (lift * top + 0.008 * top - 0.005)
                    pt += side * (
                        r * (1.4 - t) * sin(ang) * (0.91 + 0.14 * cos(3 * ang + 5 * t))
                    )
                    pt += d * (0.023 * t * (1 - t) * top - 0.012 * cos(ang) * (1 - t))
                    ring.append(self.point(pt, 0, t, 0.08 + 0.82 * u))
                rows.append(ring)
            self.strip(rows)
            if l == 0:
                for k in (-1, 1):
                    path = [
                        curve(t)
                        + Z * (0.105 * (1 - t) ** 2 + 0.005)
                        + side * k * 0.008 * (1 - t)
                        for t in ts
                    ]
                    self.tube(path, [0.007 * (1.13 - t) for t in ts], 6, bark=True)
        for t in (0.23, 0.61) if l == 0 else ():
            self.joint(
                curve(t),
                (curve(t + 0.01) - curve(t - 0.01)).normalized(),
                r * (1.4 - t),
            )
        if l == 0:
            # Fibrous offshoots split near the point where a root enters the mud.
            for j in range(5):
                sign = (-1) ** j
                a = 0.51 + 0.071 * j
                root = curve(a)
                end = (
                    curve(1)
                    + side * sign * r * (1.9 + 0.66 * j)
                    - d * r * (0.4 + j * 0.44)
                )
                path = [
                    root.lerp(end, t)
                    + Z * (0.56 * r * sin(pi * t))
                    + side * (r * 0.23 * sin(t * tau))
                    for t in grid(6)
                ]
                self.tube(path, [r * 0.34 * (1.03 - t) for t in grid(6)], 5, bark=True)
            for k in (-1, 1):
                self.tube(
                    [
                        curve(0.61),
                        curve(0.83) + side * r * k,
                        curve(1) + side * r * 2 * k - d * r,
                    ],
                    [r * 0.58, r * 0.32, r * 0.09],
                    5,
                    bark=True,
                )
            if tree:
                for t, v in zip([0, 0.36, 0.68], [0.36, 0.68, 1]):
                    self.hulls.append((curve(t), curve(v), r * (1.37 - 0.92 * t)))

    def fan(self):
        l = self.lod
        h, o, pos = 1, V(), fan_point
        steps = (13, 5, 3, 2)[l]
        across = (48, 10, 6, 4)[l]
        ts = [0.065 + 0.935 * t for t in grid(steps)]
        self.strip(
            [
                [
                    self.point(pos(t, 2 * u - 1), 1, u, t, t * t)
                    for u in reversed(grid(across))
                ]
                for t in ts
            ]
        )
        for u in (tuple(j / 4 for j in range(-4, 5)), (-1, 0, 1), (0,), (0,))[l]:
            if l == 3 and u == 0:
                self.tube([o, pos(0.47, 0)], [h * 0.018, h * 0.006], 3)
                continue
            tt = grid((12, 5, 3)[l])
            self.tube(
                [pos(t, u) - Z * h * 0.003 for t in tt],
                [h * (0.021 if u == 0 else 0.006) * (0.99 - 0.91 * t) for t in tt],
                (5 if u == 0 else 3),
                wind=[t * t for t in tt],
            )

        if l == 0:
            for j in range(-4, 4):
                for i in range(3):
                    a = 0.32 + i * 0.19 + 0.036 * sin(j * 4)
                    ts = grid(4)
                    span = 0.12 + 0.055 * cos(i * 7 + j * 3)
                    rise = 0.107 + 0.048 * sin(i * 11 + j * 5)
                    path = [
                        pos(a + rise * t**1.32, j / 4 + span * t) - Z * 0.001
                        for t in ts
                    ]
                    self.tube(
                        path,
                        [0.00175 * (1.1 - t) for t in ts],
                        3,
                        wind=[(a + rise * t**1.32) ** 2 for t in ts],
                    )
            for sign in (-1, 1):
                ts = grid(10)
                path = [
                    pos(0.45 * t, sign * 0.53) - Z * 0.032 * sin(pi * t) for t in ts
                ]
                self.tube(
                    path,
                    [0.021 * (1.14 - t) for t in ts],
                    7,
                    wind=[(0.45 * t) ** 2 for t in ts],
                    bark=True,
                )

    def sail(self):
        o = V()
        a = 0
        d = ray(a)
        b = Z.cross(d)
        length = 1
        spread = 0.72

        def pos(t, u):
            width = sin(pi * t**1.27) ** 1.11 * (
                1
                + 0.016 * abs(u) ** 3 * sin(33 * t)
                - 0.067 * abs(u) ** 5 / (1 + ((t - 0.604) * 37) ** 2)
            )
            dx = spread * (0.58 + 0.38 * t - 3.79 * t**6)
            dz = 1.04 + 0.18 * t - 1.65 * t**8
            offset = 0.151 * width * u / (dx**2 + dz**2) ** 0.5
            x = spread * (0.58 * t + 0.19 * t * t - 0.542 * t**7) - dz * offset
            y = 0.084 * t**3 + 0.17 * width * u + 0.043 * width * u * u
            z = (
                1.04 * t
                + 0.09 * t * t
                - 0.183 * t**9
                + dx * offset
                + 0.008 * width * sin(3 * pi * u)
            )
            return o + length * (d * x + b * y + Z * z)

        l = self.lod
        ts = [0.012 + 0.985 * t for t in grid((84, 22, 10, 5)[l])]
        self.strip(
            [
                [
                    self.point(pos(t, 2 * u - 1), 3, u, t, t * t)
                    for u in reversed(grid((18, 6, 4, 2)[l]))
                ]
                for t in ts
            ]
        )
        if l < 3:
            for u in ((-1, 0, 1), (0,), (0,))[l]:
                tt = grid((84, 20, 8)[l])
                self.tube(
                    [pos(t, u) for t in tt],
                    [length * (0.024 if u == 0 else 0.006) * (1.02 - t) for t in tt],
                    (6, 4, 3)[l],
                    wind=[t * t for t in tt],
                )

        if l == 0:
            # Side veins grow out of the curved rib and reconnect to the edge.
            for j in range(1, 10):
                for sign in (-1, 1):
                    a = 0.062 + j * 0.073 + 0.012 * sign
                    ts = grid(10)
                    vals = [a + min(0.21, (1 - a) * 0.91) * t**1.35 for t in ts]
                    path = [pos(v, t * sign) for v, t in zip(vals, ts)]
                    self.tube(
                        path,
                        [0.0065 * (1.09 - t) * (1 - a * 0.47) for t in ts],
                        4,
                        wind=[v * v for v in vals],
                    )
                    for u in (0.38, 0.65):
                        tw = grid(4)
                        tvals = [
                            a
                            + min(0.21, (1 - a) * 0.91) * (u + 0.13 * t) ** 1.35
                            + 0.042 * t
                            for t in tw
                        ]
                        path = [
                            pos(v, sign * (u + 0.19 * t)) for v, t in zip(tvals, tw)
                        ]
                        self.tube(
                            path,
                            [0.0022 * (1.08 - t) for t in tw],
                            3,
                            wind=[v * v for v in tvals],
                        )

    def mesh(self, name, scale):
        m = bpy.data.meshes.new(name)
        m.from_pydata([p * scale for p in self.points], [], self.faces)
        assert not m.validate()
        uv = m.uv_layers.new(name="Surface")
        for loop in m.loops:
            uv.data[loop.index].uv = self.uv[loop.vertex_index]
        colors = m.color_attributes.new(name="Wind", type="BYTE_COLOR", domain="POINT")
        for row, c in zip(colors.data, self.wind):
            row.color = c
        for f in m.polygons:
            f.use_smooth = not ("Stein" in name or "Schiefer" in name)
        if hasattr(self, "grain"):
            bark_layer(self, m)
        m.materials.append(mat)
        return link(name, m)


def link(name, data=None):
    ob = bpy.data.objects.new(name, data)
    scene.collection.objects.link(ob)
    return ob


def export(name, shapes, folder):
    group = link(name)
    group["fbx_type"] = "LodGroup"
    lods = []
    collisions = []
    tris = []
    scale = 100
    hulls = shapes[0].hulls
    for l, shape in enumerate(shapes):
        ob = shape.mesh(name + "_LOD" + str(l), scale)
        ob.parent = group
        lods.append(ob)
        tris.append(len(ob.data.loop_triangles))
    for j, (a, b, r) in enumerate(hulls):
        hull = Shape(0)
        hull.tube([a, b], [r, r * 0.87], 7)
        obj = hull.mesh("UCX_" + lods[0].name + "_%02d" % j, scale)
        obj.data.materials.clear()
        obj.display_type = "WIRE"
        obj.hide_render = True
        collisions.append(obj)
    bpy.ops.object.select_all(action="DESELECT")
    for obj in [group, *lods, *collisions]:
        obj.select_set(True)
    dest = folder / (name + ".fbx")
    bpy.ops.export_scene.fbx(
        filepath=str(dest),
        use_selection=True,
        axis_forward="Y",
        axis_up="Z",
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",
        use_metadata=False,
        bake_anim=False,
        colors_type="LINEAR",
        path_mode="STRIP",
        use_triangles=True,
    )
    for obj in lods[1:] + collisions:
        obj.hide_set(True)
        obj.hide_render = True
    report[name] = dict(
        triangles=tris,
        bytes=dest.stat().st_size,
        collision=len(hulls),
        height_cm=round(
            lods[0].dimensions.z + min(p.co.z for p in lods[0].data.vertices)
        ),
    )
    return group, lods


def material():
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    wire = mat.node_tree.links.new

    def add(kind, x, y):
        node = nodes.new("ShaderNode" + kind)
        node.location = x, y
        return node

    tex = add("TexImage", -840, 310)
    os.chdir(src)
    tex.image = bpy.data.images.load("../export/plants/T_Wetland.png")
    tex.image.alpha_mode = "CHANNEL_PACKED"
    tex.image.filepath = "//../export/plants/T_Wetland.png"
    tex.image.pack()
    col = add("VertexColor", -830, -110)
    col.layer_name = "Wind"
    sep = add("SeparateColor", -580, -140)
    wire(col.outputs[0], sep.inputs[0])
    bump = add("Bump", -300, -10)
    bump.inputs["Strength"].default_value = 0.44
    bump.inputs["Distance"].default_value = 2.7
    wire(tex.outputs[1], bump.inputs["Height"])
    bs = nodes.get("Principled BSDF")
    rough = add("Math", -290, -620)
    rough.operation = "MULTIPLY_ADD"
    rough.inputs[1].default_value = -0.46
    rough.inputs[2].default_value = 0.63
    wire(sep.outputs[2], rough.inputs[0])
    wire(rough.outputs[0], bs.inputs["Roughness"])
    wire(tex.outputs[0], bs.inputs[0])
    wire(bump.outputs[0], bs.inputs["Normal"])
    wire(tex.outputs[0], bs.inputs["Emission Color"])
    glow = add("Math", -300, -460)
    glow.operation = "MULTIPLY"
    glow.inputs[1].default_value = 1.38
    wire(sep.outputs[2], glow.inputs[0])
    wire(glow.outputs[0], bs.inputs["Emission Strength"])
    leaf = add("BsdfTranslucent", 180, -250)
    wire(tex.outputs[0], leaf.inputs[0])
    mix = add("MixShader", 420, 200)
    amount = add("Math", -290, -260)
    amount.operation = "MULTIPLY"
    amount.inputs[1].default_value = 0.32
    wire(sep.outputs[1], amount.inputs[0])
    wire(amount.outputs[0], mix.inputs[0])
    wire(bs.outputs[0], mix.inputs[1])
    wire(leaf.outputs[0], mix.inputs[2])
    output = nodes.get("Material Output")
    output.location = 650, 200
    wire(mix.outputs[0], output.inputs[0])


sys.path.insert(0, str(src))
exec((src / "kit.py").read_text())
