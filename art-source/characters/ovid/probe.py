"""Tender Ovid, costume test. Centimetres, X forward. No head asset required."""

import itertools
import sys
from math import asin, cos, exp, pi, sin
from pathlib import Path

import bpy
from mathutils import Vector as V

base, scratch, mode = sys.argv[sys.argv.index("--") + 1 :]
root = Path(__file__).parent
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.unit_settings.scale_length = 0.01
link = sc.collection.objects.link
with bpy.data.libraries.load(base, link=False) as (_, src):
    src.objects = ["Armature", "Suit"]
original, suit = src.objects
arm = original.copy()
arm.data = original.data.copy()
bpy.data.objects.remove(original, do_unlink=True)
arm.name = "Armature"
link(arm)
arm.animation_data_clear()
for bone in arm.pose.bones:
    bone.matrix_basis.identity()
arm.show_in_front = False
arm.data.display_type = "STICK"
# Measure the unarmoured torso rings of Spare by their spine weights.
width = []
for i in range(1, 6):
    k = suit.vertex_groups[f"spine_0{i}"].index
    pts = [
        p.co
        for p in suit.data.vertices
        if any(g.group == k for g in p.groups) and abs(p.co.x) < 6
    ]
    width.append(max(abs(p.y) for p in pts))
print("Spare", width, flush=True)
assert 21 < width[-1] < 24
shoulder = arm.data.bones["upperarm_l"].head_local
bpy.data.objects.remove(suit, do_unlink=True)
bpy.data.orphans_purge(do_recursive=True)


def seq(a, b, n):
    return [a + (b - a) * i / n for i in range(n + 1)]


def clamp(t):
    return min(1, max(0, t))


def smooth(t):
    t = clamp(t)
    return t * t * (3 - 2 * t)


def blend(a, b, t):
    return a + (b - a) * t


def profile(rows, t):
    for a, b in itertools.pairwise(rows):
        if t <= b[0]:
            return [
                blend(x, y, clamp((t - a[0]) / (b[0] - a[0])))
                for x, y in zip(a[1:], b[1:])
            ]
    return rows[-1][1:]


def ribbon(s, t, u=0):
    return V(
        (
            -11.35 - 20 * t - 2.8 * sin(pi * t) + 1.2 * sin(8 * t) + 0.24 * u * u,
            s * (5 + 6 * t + 2.7 * u + 1.4 * sin(5 * t)),
            182 - 42 * t - 0.9 * abs(u) * t,
        )
    )


bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode="EDIT")
bones = arm.data.edit_bones
for s, side in ((1, "l"), (-1, "r")):
    parent = "head"
    for i in range(3):
        bone = bones.new(f"ovid_tie_{side}{i}")
        bone.head = ribbon(s, i / 3)
        bone.tail = ribbon(s, (i + 1) / 3)
        bone.parent = bones[parent]
        parent = bone.name
    bone = bones.new("ovid_drape_" + side)
    bone.head = shoulder.x, s * shoulder.y, shoulder.z
    bone.tail = -1, s * 37, 124
    bone.parent = bones["upperarm_" + side]
bpy.ops.object.mode_set(mode="OBJECT")


def torso(p):
    for i, z in enumerate([116, 126, 137, 147], 1):
        if p.z < z + 4:
            t = smooth((p.z - z + 4) / 8)
            return {f"spine_0{i}": 1 - t, f"spine_0{i + 1}": t}
    return {"spine_05": 1}


def drape(p):
    side = "l" if p.y > 0 else "r"
    w = smooth((abs(p.y) - 15) / 15)
    f = smooth((153 - p.z) / 23) * 0.68
    return {
        **{k: v * (1 - w) for k, v in torso(p).items()},
        "upperarm_" + side: w * (1 - f),
        "ovid_drape_" + side: w * f,
    }


def tie(p):
    side = "l" if p.y > 0 else "r"
    v = clamp((182 - p.z) / 42) * 3
    i = min(2, int(v))
    k = f"ovid_tie_{side}"
    t = smooth((v - i - 0.65) / 0.35) if i < 2 else 0
    return {k + str(i): 1 - t, k + str(i + 1): t}


tex = bpy.data.images.load(str(root / "Jacquard.png"))
tex.colorspace_settings.name = "Non-Color"


def material(name, dark, light, rough, metal=0, fabric=False):
    m = bpy.data.materials.new(name)
    m.diffuse_color = (*light, 1)
    if not m.use_nodes:
        m.use_nodes = True
    nd = m.node_tree.nodes

    def node(typ, x, y, **attrs):
        n = nd.new("ShaderNode" + typ)
        n.location = (x, y)
        for k, v in attrs.items():
            setattr(n, k, v)
        return n

    def wire(value, n, i):
        if isinstance(value, bpy.types.NodeSocket):
            m.node_tree.links.new(value, n.inputs[i])
        else:
            n.inputs[i].default_value = value

    def mix(f, a, b, x, y):
        n = node("MixRGB", x, y)
        for i, v in enumerate((f, a, b)):
            wire(v, n, i)
        return n.outputs[0]

    bs = nd.get("Principled BSDF")
    bs.inputs["Metallic"].default_value = metal
    bs.inputs["Specular IOR Level"].default_value = 0.32
    noise = node("TexNoise", -1150, -460)
    noise.inputs["Scale"].default_value = 5 if metal else 1.5
    noise.inputs["Detail"].default_value = 4
    wire(node("TexCoord", -1420, -420).outputs["Object"], noise, "Vector")
    f = noise.outputs[0]
    height = f
    if fabric:
        img = node("TexImage", -1500, 100, image=tex)
        sep = node("SeparateColor", -1150, 80)
        wire(img.outputs[0], sep, 0)
        motif, thread, wear = sep.outputs
        f = mix(0.28, motif, wear, -850, 200)
        height = mix(0.46, thread, motif, -840, -50)
        spun = node("TexNoise", -1150, -860)
        spun.inputs["Scale"].default_value = 8.5
        spun.inputs["Detail"].default_value = 2.0
        wire(noise.inputs["Vector"].links[0].from_socket, spun, "Vector")
        height = mix(0.42, height, spun.outputs["Fac"], -580, -670)
        bs.inputs["Sheen Weight"].default_value = 0.09
        bs.inputs["Sheen Roughness"].default_value = 0.8
    color = mix(f, (*dark, 1), (*light, 1), -570, 320)
    if fabric:
        dye = mix(thread, (*dark, 1), (*light, 1), -550, 90)
        wear_mask = node("Math", -830, 495, operation="POWER")
        wire(wear, wear_mask, 0)
        wire(2.15, wear_mask, 1)
        color = mix(0.32, color, dye, -320, 300)
        color = mix(
            wear_mask.outputs[0], color, (*(v * 0.24 for v in dark), 1), -212, 545
        )
    wire(color, bs, "Base Color")
    wire(
        mix(f, (rough + 0.13,) * 3 + (1,), (rough - 0.09,) * 3 + (1,), -520, -170),
        bs,
        "Roughness",
    )
    bump = node("Bump", -290, -380)
    wire(0.63 if fabric else 0.27, bump, "Strength")
    wire(0.085 if fabric else 0.025, bump, "Distance")
    wire(height, bump, "Height")
    wire(bump.outputs[0], bs, "Normal")
    return m


ivory = material(
    "Ovid • Pearl", (0.55, 0.468, 0.376), (0.98, 0.931, 0.821), 0.78, fabric=True
)
ink = material(
    "Ovid • Ink", (0.004, 0.012, 0.014), (0.029, 0.049, 0.043), 0.76, fabric=True
)
gold = material("Ovid • Gilt", (0.22, 0.072, 0.014), (0.95, 0.595, 0.185), 0.44, 0.81)
cord = material(
    "Ovid • Couching", (0.31, 0.135, 0.027), (0.99, 0.677, 0.24), 0.56, 0.54
)
red = material(
    "Ovid • Vermilion", (0.22, 0.008, 0.003), (0.72, 0.058, 0.013), 0.43, 0.2
)
black = material(
    "Ovid • Niello", (0.004, 0.006, 0.007), (0.028, 0.039, 0.037), 0.49, 0.47
)
clay = material("Dummy • Clay", (0.147, 0.094, 0.069), (0.239, 0.164, 0.122), 0.82)
X, Y, Z = V((1, 0, 0)), V((0, 1, 0)), V((0, 0, 1))
parts = []


class Piece:
    def __init__(self, name, weights):
        self.name = name
        self.weights = weights
        self.v = []
        self.uv = []
        self.faces = []
        self.ids = []
        self.mats = []

    def grid(self, mat, rows, uv=None, flip=False):
        if mat not in self.mats:
            self.mats.append(mat)
        start = len(self.v)
        n = len(rows[0])
        for j, row in enumerate(rows):
            for i, p in enumerate(row):
                self.v.append(V(p))
                self.uv.append(uv(i, j) if uv else (p[1] / 12, p[2] / 12))
                if i * j:
                    k = start + i + j * n
                    face = (k - n - 1, k - n, k, k - 1)
                    self.faces.append(face[::-1] if flip else face)
                    self.ids.append(self.mats.index(mat))

    def tube(self, mat, path, r=0.12, n=5):
        pts = list(map(V, path))
        rows = []
        u = None
        for i, p in enumerate(pts):
            d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
            u = (
                d.orthogonal().normalized()
                if u is None
                else (u - d * d.dot(u)).normalized()
            )
            v = d.cross(u)
            rows.append([p + (u * cos(a) + v * sin(a)) * r for a in seq(0, 2 * pi, n)])
        self.grid(mat, rows)

    def disk(self, mat, p, r, h=0.16, n=10):
        self.grid(
            mat,
            [
                [
                    p + Y * (a * r * cos(t)) + Z * (a * r * sin(t)) + X * b * h
                    for t in seq(0, 2 * pi, n)
                ]
                for a, b in (
                    [(1, -0.4), (1, 0.52), (0.78, 1), (0.001, 1)]
                    if r > 1
                    else [(1, -0.6), (0.87, 0.86), (0.001, 1)]
                )
            ],
        )

    def finish(self):
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.v, [], self.faces)
        mesh.update()
        for mat in self.mats:
            mesh.materials.append(mat)
        uv = mesh.uv_layers.new()
        for f, i in zip(mesh.polygons, self.ids):
            f.use_smooth = True
            f.material_index = i
        for loop in mesh.loops:
            uv.data[loop.index].uv = self.uv[loop.vertex_index]
        obj = bpy.data.objects.new(self.name, mesh)
        link(obj)
        obj.parent = arm
        obj.modifiers.new("Spare", "ARMATURE").object = arm
        groups = {}
        for i, p in enumerate(self.v):
            w = self.weights(p) if callable(self.weights) else {self.weights: 1}
            assert abs(sum(w.values()) - 1) < 0.0001
            for key, weight in w.items():
                if weight < 0.000001:
                    continue
                if key not in groups:
                    assert key in arm.data.bones
                    groups[key] = obj.vertex_groups.new(name=key)
                groups[key].add([i], weight, "REPLACE")
        parts.append(obj)
        return obj


def trace(piece, fn, points, r=0.14, mat=cord, n=5, step=2):
    path = []
    for a, b in itertools.pairwise(points):
        p, q = V(a), V(b)
        for t in seq(0, 1, max(1, round((q - p).length / step)))[:-1]:
            path.append(fn(*p.lerp(q, t)))
    path.append(fn(*points[-1]))
    piece.tube(mat, path, r, n)


def fire(part, surface, k):
    # Two tongues. Each row is a level, centre and half-width of raised enamel.
    for design in [
        [
            (0, 0, 0.03),
            (0.9, -0.51, 0.27),
            (2, -1, 0.67),
            (3.3, -1.15, 0.88),
            (4.5, -0.88, 0.92),
            (6, -0.19, 0.67),
            (7, 0.02, 0.46),
            (8, -0.25, 0.25),
            (9, -0.96, 0.02),
        ],
        [
            (0.55, 0.28, 0.02),
            (1.6, 0.59, 0.28),
            (2.6, 0.75, 0.66),
            (3.55, 0.91, 0.77),
            (4.55, 1.08, 0.54),
            (5.4, 1.04, 0.26),
            (6.1, 0.85, 0.02),
        ],
    ]:
        rows = []
        for z, y, w in design:
            rows.append(
                [
                    surface((y + w * t) * k, z * k)
                    + X * (k * w * (1 - t * t) * 0.38 + 0.04)
                    for t in seq(-1, 1, 6)
                ]
            )
        part.grid(red, rows)
        for edge in (0, -1):
            part.tube(gold, [row[edge] for row in rows], 0.052 * k, 4)


def hat():
    p = Piece("Ovid_Fan", "head")

    def edge(a):
        u = abs(sin(a))
        return (
            221
            - 3.6 * u * u
            - 2.95 * smooth((u - 0.567) / 0.007)
            - 2.4 * smooth((u - 0.906) / 0.007)
        )

    def crown(a, t, extra=0):
        z = blend(187, edge(a), t)
        w = blend(10.6, 32.2, t)
        return V(
            (
                (11.9 + 2.35 * t + extra + 0.125 * t * sin(18 * a)) * cos(a) - 3.4 * t,
                (w + extra) * sin(a),
                z - 1.6 * (1 - cos(a)) * (1 - t),
            )
        )

    angles = sorted(
        set(
            seq(-pi, pi, 64)
            + [
                s * (pi - asin(v) if rear else asin(v))
                for s in (-1, 1)
                for rear in (True, False)
                for v in (0.567, 0.574, 0.906, 0.913)
            ]
        )
    )
    rows = seq(0, 1, 10)
    p.grid(
        ivory,
        [[crown(a, t) for a in angles] for t in rows],
        lambda i, j: (angles[i] * (11 + 13 * rows[j]) / 11, rows[j] * 3),
    )
    rim = [crown(a, 1) for a in angles]
    p.grid(
        ivory,
        [
            [V((blend(-3.4, q.x, f), q.y * f, blend(218, q.z, f))) for q in rim]
            for f in (1, 0.74, 0.36, 0.001)
        ],
        lambda i, j: (rim[i].x * (1 - j / 3) / 12, rim[i].y * (1 - j / 3) / 12),
    )
    p.tube(gold, rim, 0.61, 8)
    for t, r in ((0.964, 0.24), (0.943, 0.085)):
        p.tube(cord, [crown(a, t, 0.07) for a in angles], r, 5)

    def front(y, h):
        t = h / 34
        return crown(asin(y / (10.6 + 21.6 * t)), t, 0.073)

    for s in (-1, 1):
        for i, coords in enumerate(
            [
                [(2, 0), (2, 4), (7, 8), (8, 25), (10, 32)],
                [(3.5, 0), (3.5, 3.3), (9, 7.6), (10.8, 18), (13.8, 21), (15.5, 32)],
                [(5, 0), (5, 2.4), (11, 6.9), (13.3, 15), (16.6, 16.3), (21.5, 28)],
                [
                    (6.6, 0),
                    (6.6, 1.7),
                    (13.4, 6.6),
                    (15.2, 12.5),
                    (17.2, 13.2),
                    (22.5, 23),
                ],
            ]
        ):
            trace(
                p,
                front,
                [(s * y, z) for y, z in coords],
                0.17 if i % 2 else 0.21,
                cord,
                6,
                1.7,
            )
            y, z = coords[2 + (i % 2)]
            q = front(s * y, z)
            end = front(s * coords[-1][0], coords[-1][1])
            p.disk(gold, end, 0.42, 0.23, 8)
            p.disk(gold, q, 0.57, 0.28)
            p.disk(black, q + X * 0.25, 0.24, 0.14, 8)
    fire(p, lambda y, h: front(y, h + 6.6), 2.52)
    p.finish()
    p = Piece("Ovid_Circlet", "head")

    def band(a, t):
        return V(
            (
                (11.1 + 0.8 * t + 0.22 * sin(t * pi)) * cos(a),
                (9.8 + 0.8 * t + 0.25 * sin(t * pi)) * sin(a),
                181.5 + 5.5 * t - 1.6 * (1 - cos(a)),
            )
        )

    angles = seq(-pi, pi, 48)
    p.grid(
        ink,
        [[band(a, t) for a in angles] for t in seq(0, 1, 4)],
        lambda i, j: (i / 8, j / 8),
    )
    for t, r in [(0, 0.36), (0.13, 0.09), (0.86, 0.11), (1, 0.45)]:
        p.tube(gold if r > 0.2 else cord, [band(a, t) for a in angles], r, 6)
    for a in seq(-1.4, 1.4, 8):
        p.disk(gold, band(a, 0.5), 0.29, 0.19, 7)
    p.finish()
    for s, side in ((1, "L"), (-1, "R")):
        p = Piece("Ovid_Ribbon_" + side, tie)
        rows = seq(0, 1, 18)
        p.grid(
            ivory,
            [[ribbon(s, t, u) for u in seq(-1, 1, 6)] for t in rows],
            lambda i, j: (i / 12, j / 5),
            s < 0,
        )
        for u in (-1, -0.8, 0.8, 1):
            p.tube(
                cord, [ribbon(s, t, u) for t in rows], 0.14 if abs(u) == 1 else 0.055, 4
            )
        p.tube(gold, [ribbon(s, 1, u) for u in seq(-1, 1, 6)], 0.2)
        p.finish()


def dummy():
    p = Piece("Dummy_Head", "head")
    angles = seq(-pi, pi, 48)
    # Blank planes for scale and hat fit only.
    forms = [
        (165, 5, 5.9, 1.5),
        (166, 6.6, 6.5, 2.5),
        (167, 7.3, 7, 2.6),
        (169, 8, 7.75, 1.5),
        (171, 8.85, 8.15, 0.45),
        (173, 9.25, 8.5, -0.1),
        (174, 9.45, 8.6, -0.35),
        (176, 9.45, 8.75, -0.45),
        (178, 9.75, 8.87, -0.46),
        (180, 10, 8.9, -0.4),
        (182.5, 10, 8.75, -0.5),
        (186, 8.7, 7.72, -0.7),
        (189, 5.6, 5, -0.7),
        (190, 0.03, 0.03, -0.7),
    ]

    def face(a, z, w, r, c):
        def hill(u, h, b, d):
            return exp(-(((abs(a) - u) / b) ** 2) - ((z - h) / d) ** 2)

        x = (
            c
            + w * cos(a)
            + 2.5 * hill(0, 173, 0.15, 1.25)
            + 1.55 * hill(0, 175, 0.12, 2.4)
        )
        x += (
            0.71 * hill(0.48, 178, 0.37, 1.27)
            - 0.88 * hill(0.45, 176, 0.25, 1.32)
            + 0.55 * hill(0.61, 173, 0.34, 1.6)
        )
        return V((x, r * sin(a), z))

    p.grid(clay, [[face(a, *row) for a in angles] for row in forms])
    for s in (-1, 1):
        p.grid(
            clay,
            [
                [
                    V(
                        (
                            -0.9 + 1.6 * cos(a) * sin(b),
                            s * (8.1 + 1.55 * sin(a) * sin(b)),
                            173 - 3 * cos(b),
                        )
                    )
                    for a in seq(0, 2 * pi, 12)
                ]
                for b in seq(0.01, pi - 0.01, 7)
            ],
            flip=s < 0,
        )
    p.finish()
    p = Piece("Dummy_Neck", "neck_01")
    p.grid(
        clay,
        [
            [V((r * cos(a) - 1, r * sin(a), z)) for a in seq(-pi, pi, 24)]
            for z, r in ((154, 7.5), (163, 6.2), (171, 6.9))
        ],
    )
    p.finish()


def collar():
    p = Piece("Ovid_Collar", "neck_01")

    def collar_pt(a, t):
        r = 9.9 - 1.15 * sin(2 * t)
        b = a + (0.065 + 0.072 * t) * (1 - a / pi)
        return V((r * cos(b), r * sin(b), 155 + t * (8.8 - 1.25 * cos(a))))

    angles = seq(0, 2 * pi, 44)
    p.grid(
        ivory,
        [[collar_pt(a, t) for a in angles] for t in seq(0, 1, 6)],
        lambda i, j: (i / 9, j / 9),
    )
    for t, r in [(0, 0.26), (0.17, 0.115), (0.83, 0.12), (1, 0.41)]:
        p.tube(cord, [collar_pt(a, t) for a in angles], r, 6)
    for a in (0, 2 * pi):
        p.tube(gold, [collar_pt(a, t) for t in seq(0, 1, 8)], 0.28)
        s = 1 if a == 0 else -1
        for k in range(6):
            p.tube(
                cord,
                [
                    collar_pt(a + s * (0.28 * k + u), 0.56 + 0.165 * cos(u * pi / 0.14))
                    for u in seq(0, 0.28, 6)
                ],
                0.085,
                4,
            )
    p.finish()


def seal():
    p = Piece("Ovid_Hands", "spine_04")
    c = V((18.65, 0, 136))
    # Recessed backing plate bridges the gap to the two bands of the stole.
    p.grid(
        black,
        [
            [c + Y * r * cos(t) + Z * r * sin(t) + X * h for t in seq(0, 2 * pi, 32)]
            for h, r in ((-1.42, 3.8), (-0.21, 6.98))
        ],
    )
    p.disk(black, c, 7.15, 0.85, 48)
    for i in range(32):
        a = i * pi / 16
        b = Y * cos(a) + Z * sin(a)
        d = Z * cos(a) - Y * sin(a)
        length = (10.45, 8.46, 9.65, 8.46)[i % 4]
        p.grid(
            gold,
            [
                [
                    c + b * r + d * k * w + X * h
                    for k, h in [
                        (-1, 0),
                        (-0.83, 0.38),
                        (0, 0.55),
                        (0.83, 0.38),
                        (1, 0),
                    ]
                ]
                for r, w in [(6.95, 0.52), (length - 0.2, 0.65), (length, 0.48)]
            ],
            flip=True,
        )
    for r, w, h in [(6.89, 0.38, 0.55), (6.22, 0.13, 0.86), (5.83, 0.08, 0.91)]:
        p.tube(
            gold,
            [c + X * h + Y * r * cos(t) + Z * r * sin(t) for t in seq(0, 2 * pi, 48)],
            w,
            6,
        )

    def plane(y, z):
        return c + X * 0.92 + Y * y + Z * z

    fire(p, lambda y, h: plane(y, h - 0.58), 0.67)
    for s in (-1, 1):
        for pts in [
            [
                (0.2, -5.7),
                (0.38, -3.3),
                (0.91, -2.16),
                (2.95, -1.52),
                (3.95, 0.15),
                (4.54, 0.21),
                (4.09, -2.04),
                (2.3, -2.86),
                (0.38, -3.36),
            ],
            [(0.94, -2.18), (1.43, -1.37), (2.54, -1.06), (3.07, -1.18), (2.79, -1.55)],
        ]:
            trace(p, plane, [(s * y, z) for y, z in pts], 0.168, cord, 6)
    p.finish()


hat()
dummy()
collar()
seal()


# The shoulder seams continue into the two free bell hems. The stole follows
# the central part of the same pattern so its edges cannot hover over folds.
def chest(a, z):
    depth, span = profile(
        [
            (108, 14.4, width[0] + 1.8),
            (122, 15.2, width[1] + 2.1),
            (137, 16.3, width[3] + 2),
            (147, 15.8, width[-1] + 2.7),
            (151, 15, 24.5),
            (154, 12.5, 23),
            (155.7, 10.8, 18),
            (157.3, 7.9, 8.35),
        ],
        z,
    )
    fold = smooth((abs(a) - 0.4) / 0.6) * (0.11 + 0.58 * smooth((151 - z) / 29))
    ripple = fold * (
        0.9 * sin(a * 16 + 0.032 * z)
        + 0.48 * cos(a * 23 - 0.086 * z)
        + 0.26 * sin(a * 32 + z * 0.13)
    )
    return V(((depth + ripple) * cos(a), (span + ripple) * sin(a), z))


def tunic():
    p = Piece("Ovid_Tunic", torso)
    angles = seq(-pi, pi, 80)
    zs = seq(108, 150, 16) + [151, 152.5, 154, 155.7, 157.3]
    p.grid(
        ivory,
        [[chest(a, z) for a in angles] for z in zs],
        lambda i, j: (angles[i] * 1.64, zs[j] / 11),
    )
    p.tube(cord, [chest(a, 157.3) for a in angles], 0.28)
    p.tube(gold, [chest(a, 154) for a in angles], 0.175)
    for s in (-1, 1):
        for h in (0, 0.12):
            p.tube(
                cord,
                [
                    chest(s * (0.055 + 0.29 * u), 149 + h * 10 + 4 * u) + X * 0.09
                    for u in seq(0, 1, 7)
                ],
                0.103,
            )
        p.disk(gold, chest(s * 0.054, 149) + X * 0.08, 0.31, 0.14, 8)
    p.finish()
    for s, side in ((1, "L"), (-1, "R")):
        p = Piece("Ovid_Stole_" + side, torso)

        def stole(u, z, off=0.78, s=s):
            a = s * blend(
                0.093 + 0.27 * smooth((144 - z) * -1 / 11),
                0.692 + 0.43 * smooth((z - 146) / 10),
                u,
            )
            return chest(a, z) + V((cos(a), sin(a), 0.28 * smooth((z - 150) / 5))) * off

        rows = seq(108, 150, 22) + [151, 152.5, 154, 155.7, 156.5]
        p.grid(
            ink,
            [[stole(u, z) for u in seq(0, 1, 10)] for z in rows],
            lambda i, j, rows=rows: (i / 9, rows[j] / 12),
            s < 0,
        )
        for u, r in [(0, 0.255), (0.062, 0.075), (0.94, 0.086), (1, 0.255)]:
            p.tube(cord, [stole(u, z, 0.87) for z in rows], r)
        for design in [
            [
                (0.24, 108),
                (0.24, 119),
                (0.53, 122.4),
                (0.53, 126),
                (0.22, 128.6),
                (0.22, 141),
                (0.5, 144),
                (0.5, 153),
            ],
            [
                (0.42, 108),
                (0.42, 119),
                (0.71, 122.4),
                (0.71, 130),
                (0.42, 133),
                (0.42, 140),
                (0.66, 143),
                (0.66, 156),
            ],
            [(0.79, 108), (0.79, 114), (0.61, 116), (0.61, 119)],
            [(0.83, 137), (0.83, 150), (0.82, 151.6), (0.82, 156)],
        ]:
            trace(p, lambda u, z: stole(u, z, 0.96), design, 0.144, cord, 5, 0.82)
            for u, z in design[1::3] + [design[-1], design[0]]:
                q = stole(u, z, 0.94)
                p.disk(gold, q, 0.53, 0.27, 8)
                p.disk(black, q + X * 0.24, 0.215, 0.1, 6)
        p.tube(cord, [stole(u, 156.5) for u in seq(0, 1, 10)], 0.235)
        p.finish()


def cape(layer):
    p = Piece(["Ovid_Mantle", "Ovid_Epaulette"][layer], drape)

    # u follows the sleeve around from the chest to the back, t drops from shoulder.
    def fall(u, t):
        side = sin(pi * u)

        z0 = 155.85 + layer * 0.61
        z1 = 121 + 5 * cos(pi * u) - 7 * side + layer * (13.4 + 1.6 * side)
        z = blend(z0, z1, t)
        start = 0.765 + 0.43 * smooth((z - 146) / 10)
        a = start + (pi - start) * u
        q = chest(a, z)
        lift = smooth((t + 0.03) * (2.65 if layer else 3.25))
        spread = sin(pi * u**0.675) ** 0.91
        folds = (
            (0.4 + 3.26 * t)
            * lift
            * (
                sin(39 * u + 0.87 * t)
                + 0.56 * cos(65 * u - 2.8 * t)
                + 0.24 * sin(88 * u + 0.78 * t)
            )
        )
        if layer:
            folds *= 0.40
        # The inner hanging folds turn towards the placket, away from the arm.
        f = smooth(u * 6)
        pleat = exp(-(((u - 0.118) / 0.108) ** 2)) * smooth(u * 25) * smooth(t * 1.8)
        phase = 109 * u + 0.62 * sin(t * 4) + 0.44 * sin(u * 57)
        folds += (
            pleat
            * (1.15 if layer else 2.8)
            * (sin(phase) + 0.29 * sin(phase * 2 + 0.44))
        )
        extra = (
            (0.9 + layer * 0.99)
            + f * (folds + 4 * t + layer * 2.7 * lift)
            + pleat * (1.45 if not layer else 2.85)
        )
        along = spread * (
            (25 - 11 * layer) * t**0.95 + lift * (6.4 - layer * 0.55) + layer * 0.65
        )
        return q + V(
            (cos(a) * extra, sin(a) * extra + along, folds * 0.58 * t + layer * 0.54)
        )

    us = seq(0, 0.23, 22 if not layer else 16)[:-1] + seq(
        0.23, 1, 38 if not layer else 32
    )
    ts = seq(0, 1, 15 if not layer else 10)
    for s in (-1, 1):

        def panel(u, t, s=s):
            q = fall(u, t)
            q.y *= s
            return q

        p.grid(
            ivory,
            [[panel(u, t) for u in us] for t in ts],
            lambda i, j: (
                (us[i] + 0.101 * sin(2 * pi * us[i])) * (5.2 + ts[j] * (6 - layer * 2)),
                (1 - ts[j]) * (2.9 - layer * 1.3),
            ),
            s > 0,
        )
        for t, r in [(1, 0.335), (0.969, 0.116)]:
            p.tube(cord, [panel(u, t) for u in us], r, 6)
        p.tube(gold, [panel(0, t) for t in ts], 0.24)
        p.tube(cord, [panel(u, 0) for u in us], 0.29)
        if layer:
            p.grid(
                ivory,
                [
                    [
                        panel(u, 0).lerp(
                            V(
                                (
                                    8.6 * cos(1.195 + (pi - 1.195) * u),
                                    s * 9.3 * sin(1.195 + (pi - 1.195) * u),
                                    157.58,
                                )
                            ),
                            v,
                        )
                        for u in us
                    ]
                    for v in (0, 1)
                ],
                lambda i, j: (us[i] * 3, j * 0.41),
                s < 0,
            )
        if layer:
            # Turn the free edge back on itself. This gives the hem a physical lining.
            p.grid(
                ivory,
                [
                    [
                        panel(u, 1 - t * 0.073)
                        - V(
                            (
                                cos(0.765 + u * (pi - 0.765)),
                                s * sin(0.765 + u * (pi - 0.765)),
                                0,
                            )
                        )
                        * 0.29
                        * t
                        for u in us
                    ]
                    for t in (0, 1)
                ],
                lambda i, j: (us[i] * 8, j * 0.13),
                s > 0,
            )
        if layer:

            def route(u, t, s=s):
                return panel(u / 62, t / 19) + V((0.145, 0.046 * s, 0.056))

            for path in [
                [(1, 0.25), (3, 4), (7, 7), (7, 12), (11, 15), (15, 15)],
                [(3, 0.25), (6, 3), (10, 6), (10, 10), (14, 13), (18, 13)],
                [(5, 0.25), (9, 2), (13, 5), (13, 8), (17, 11)],
            ]:
                trace(p, route, path, 0.156, cord, 5, 0.95)
                for u, v in path[2::3] + [path[-1]]:
                    p.disk(gold, route(u, v), 0.52, 0.23, 8)
    p.finish()


def sleeves():
    for s, side in ((1, "l"), (-1, "r")):
        p = Piece("Ovid_Sleeve_" + side, "upperarm_" + side)
        sections = seq(0, 1, 15)
        angles = seq(-pi, pi, 32)

        def sleeve(a, t, s=s):
            z = 119 + 25 * t
            r = 5.92 + (
                0.7 * sin(22 * t + 2 * sin(a))
                + 0.46 * cos(32 * t + 3 * a)
                + 0.52 * cos(7 * a + t * 3)
            )
            return V(
                (
                    0.05 + r * cos(a),
                    s
                    * (
                        41.35
                        - 10.35 * t
                        - 1.95 * exp(-(((t - 0.27) / 0.24) ** 2))
                        + r * sin(a)
                    ),
                    z + cos(a * 3 + 13 * t) * 0.46,
                )
            )

        p.grid(
            ivory,
            [[sleeve(a, t) for a in angles] for t in sections],
            lambda i, j: (i / 8, j / 6),
            s < 0,
        )
        p.finish()


sleeves()
tunic()
cape(0)
cape(1)
counts = {ob.name: sum(len(f.vertices) - 2 for f in ob.data.polygons) for ob in parts}
print(
    "TRIS",
    counts,
    sum(v for k, v in counts.items() if not k.startswith("Dummy")),
    flush=True,
)


def inspect():
    from itertools import combinations
    from math import radians

    from mathutils.bvhtree import BVHTree

    seams = {
        ("Fan", "Circlet"): (185, 189),
        ("Circlet", "Ribbon_L"): (180, 183),
        ("Circlet", "Ribbon_R"): (180, 183),
        ("Collar", "Tunic"): (155, 158),
        ("Collar", "Epaulette"): (157, 158),
        ("Tunic", "Mantle"): (153, 157),
        ("Tunic", "Stole_L"): (156, 157),
        ("Tunic", "Stole_R"): (156, 157),
    }
    report = {}
    for angle in (0, -4, -2, 2, 4):
        for bone in arm.pose.bones:
            if bone.name.startswith("ovid_"):
                bone.rotation_mode = "XYZ"
                bone.rotation_euler.x = radians(angle)
        bpy.context.view_layer.update()
        dg = bpy.context.evaluated_depsgraph_get()
        trees = {}
        for obj in parts:
            mesh = obj.evaluated_get(dg).data
            trees[obj.name] = BVHTree.FromPolygons(
                [v.co.copy() for v in mesh.vertices],
                [tuple(p.vertices) for p in mesh.polygons],
            )
        pairs = {}
        for a, b in combinations(trees, 2):
            contacts = trees[a].overlap(trees[b])
            if contacts:
                if "Dummy" in (a[:5], b[:5]):
                    continue
                key = (a.removeprefix("Ovid_"), b.removeprefix("Ovid_"))
                assert key in seams, (angle, key)
                low, high = seams[key]
                mesh = bpy.data.objects[a].evaluated_get(dg).data
                zs = [mesh.polygons[i].center.z for i, j in contacts]
                assert all(low <= z <= high for z in zs), (key, min(zs), max(zs))
                pairs[a + " / " + b] = len(contacts)
                if angle == 0:
                    m = next(o.data for o in parts if o.name == a)
                    pts = [m.polygons[i].center for i, j in contacts]
                    print(
                        a,
                        b,
                        len(pts),
                        [(round(min(x), 1), round(max(x), 1)) for x in zip(*pts)],
                    )
        report[angle] = pairs
    for bone in arm.pose.bones:
        if bone.name.startswith("ovid_"):
            bone.matrix_basis.identity()
    bpy.context.view_layer.update()
    print("Free panels clear", flush=True)
    return report


contacts = inspect()


def studio():
    sc.world = bpy.data.worlds.new("Studio")
    sc.world.color = (0.24, 0.23, 0.218)

    def light(name, pos, power, size, color):
        data = bpy.data.lights.new(name, "AREA")
        data.energy = power * 10000
        data.shape = "DISK"
        data.size = size
        data.color = color
        obj = bpy.data.objects.new(name, data)
        link(obj)
        obj.location = pos
        obj.rotation_euler = (
            (V((0, 0, 166)) - obj.location).to_track_quat("-Z", "Y").to_euler()
        )

    light("Window", (85, -112, 254), 245, 93, (1, 0.86, 0.72))
    light("Bounce", (88, 98, 148), 110, 125, (0.72, 0.83, 1))
    light("Card", (107, -8, 113), 39, 96, (1, 0.86, 0.75))
    light("Edge", (-109, 28, 234), 475, 75, (1, 0.83, 0.57))
    data = bpy.data.cameras.new("Portrait")
    camera = bpy.data.objects.new("Portrait", data)
    link(camera)
    sc.camera = camera
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 6 if mode == "test" else 28
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 4
    sc.view_settings.exposure = -3.18
    sc.view_settings.look = "AgX - Medium High Contrast"
    sc.render.film_transparent = True
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.render.resolution_percentage = 100

    def snap(name, z, dist, angle, high, w, h, dz):
        camera.location = V((dist * cos(angle), dist * sin(angle), z + dz))
        camera.rotation_euler = (
            (V((0, 0, z)) - camera.location).to_track_quat("-Z", "Y").to_euler()
        )
        data.lens = dist * 36 / high * min(1, h / w)
        sc.render.resolution_x = w
        sc.render.resolution_y = h
        sc.render.filepath = str(Path(scratch) / (name + ".png"))
        bpy.ops.render.render(write_still=True)

    if mode == "test":
        snap("near", 141, 117, -0.37, 36, 950, 612, 9)
        snap("test", 169, 114, -0.375, 128, 760, 920, 2)
    elif mode == "final":
        snap("hands", 140, 117, -0.37, 43, 1600, 970, 9)
        snap("fan", 201, 113, -0.23, 50, 1600, 970, 2)
        snap("portrait", 169, 114, -0.375, 128, 1320, 1600, 2)


studio()


def deliver():
    import json

    export = root.parents[1] / "export" / "characters" / "ovid"
    export.mkdir(exist_ok=True, parents=True)
    costume = [o for o in parts if o.name.startswith("Ovid_")]
    fbx = export / "SK_Ovid_Probe.fbx"
    bpy.ops.object.select_all(action="DESELECT")
    for o in [arm, *costume]:
        o.select_set(True)
    images = [
        n
        for m in bpy.data.materials
        if m.node_tree
        for n in m.node_tree.nodes
        if n.type == "TEX_IMAGE"
    ]
    for node in images:
        node.image = None
    bpy.ops.export_scene.fbx(
        filepath=str(fbx),
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        mesh_smooth_type="FACE",
        apply_unit_scale=True,
        use_mesh_modifiers=False,
        add_leaf_bones=False,
        axis_forward="-Z",
        axis_up="Y",
        primary_bone_axis="Y",
        secondary_bone_axis="X",
        bake_anim=False,
        path_mode="STRIP",
        embed_textures=False,
    )
    for node in images:
        node.image = tex
    tex.filepath_raw = "/" * 512
    tex.filepath_raw = "//Jacquard.png"
    sc.render.filepath = "/" * 512
    sc.render.filepath = "//"
    for screen in bpy.data.screens:
        for area in screen.areas:
            for space in area.spaces:
                if space.type == "FILE_BROWSER" and space.params:
                    space.params.directory = b"/" * 512
                    space.params.directory = b"//"
                if space.type == "VIEW_3D":
                    space.region_3d.view_perspective = "CAMERA"
                    space.overlay.show_overlays = False
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.object.select_all(action="DESELECT")
    bpy.data.orphans_purge(do_recursive=True)
    path = root / "Ovid_Probe.blend"
    bpy.ops.wm.save_as_mainfile(
        filepath=str(path), compress=False, relative_remap=False
    )
    expected = {o.name: counts[o.name] for o in costume}
    report = {
        "triangles": expected,
        "total": sum(expected.values()),
        "bones": len(arm.data.bones),
        "swing_degrees": sorted(contacts),
        "sizes": {p.name: p.stat().st_size for p in (fbx, path, root / "Jacquard.png")},
    }
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False)
    assert bpy.data.images["Jacquard.png"].size[0] == 1024
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.import_scene.fbx(filepath=str(fbx), use_anim=False)
    restored = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    assert {
        ob.name: sum(len(f.vertices) - 2 for f in ob.data.polygons) for ob in restored
    } == expected
    rig = next(o for o in bpy.context.scene.objects if o.type == "ARMATURE")
    assert len(rig.data.bones) == report["bones"]
    assert all(
        0 < len(v.groups) <= 4 and abs(sum(g.weight for g in v.groups) - 1) < 0.0001
        for obj in restored
        for v in obj.data.vertices
    )
    assert (
        abs(
            max((o.matrix_world @ v.co).z for o in restored for v in o.data.vertices)
            - 221.61
        )
        < 0.25
    )
    (export / "probe.json").write_text(json.dumps(report, indent=2) + "\n")


if mode in ("final", "export"):
    deliver()
