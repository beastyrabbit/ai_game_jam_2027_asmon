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


galloon = bpy.data.images.load(str(root / "Galloon.png"))
galloon.colorspace_settings.name = "Non-Color"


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
    if fabric or name.endswith("Braid"):
        is_trim = name.endswith("Braid")
        img = node("TexImage", -1560, 160, image=galloon if is_trim else tex)
        sep = node("SeparateColor", -1160, 60)
        wire(img.outputs[0], sep, 0)
        motif, thread, wear = sep.outputs
        if is_trim:
            f = mix(0.13, motif, f, -860, 230)
            height = motif
        else:
            # Distort the weave slightly in object space so motifs follow the drape.
            uv = node("TexCoord", -2270, 380)
            wobble = node("TexNoise", -2250, 20)
            wobble.inputs["Scale"].default_value = 0.062
            wobble.inputs["Detail"].default_value = 1.5
            wire(uv.outputs["Object"], wobble, "Vector")
            scale = node("VectorMath", -1980, 390, operation="SCALE")
            wire(uv.outputs["UV"], scale, 0)
            wire(0.695, scale, "Scale")
            warp = node("VectorMath", -1980, 120, operation="SCALE")
            wire(wobble.outputs["Color"], warp, 0)
            wire(0.28, warp, "Scale")
            coords = node("VectorMath", -1770, 380, operation="ADD")
            wire(scale.outputs[0], coords, 0)
            wire(warp.outputs[0], coords, 1)
            wire(coords.outputs[0], img, "Vector")
            height = mix(0.37, motif, thread, -840, -50)
            f = mix(0.39, motif, thread, -850, 200)
            wire(
                mix(motif, (0.065,) * 3 + (1,), (0.38,) * 3 + (1,), -520, -700),
                bs,
                "Sheen Weight",
            )
            bs.inputs["Sheen Roughness"].default_value = 0.52
            wire(
                mix(motif, (0.22,) * 3 + (1,), (0.51,) * 3 + (1,), -740, -590),
                bs,
                "Specular IOR Level",
            )
    color = mix(f, (*dark, 1), (*light, 1), -570, 320)
    if fabric or name.endswith("Braid"):

        def math(op, a, b, x, y):
            n = node("Math", x, y, operation=op)
            wire(a, n, 0)
            wire(b, n, 1)
            return n.outputs[0]

        mask = node("Attribute", -1530, 800, attribute_name="Workshop")
        stains = node("TexNoise", -1540, 1170)
        stains.inputs["Scale"].default_value = 0.87
        stains.inputs["Detail"].default_value = 5
        stains.inputs["Roughness"].default_value = 0.7
        wire(noise.inputs["Vector"].links[0].from_socket, stains, "Vector")
        soot = math(
            "MULTIPLY",
            mask.outputs["Fac"],
            math("POWER", stains.outputs[0], 2.65, -1120, 1130),
            -915,
            1010,
        )
        soot = math("MULTIPLY", soot, 3.8, -690, 950)
        if fabric:
            soot = math("ADD", soot, math("POWER", wear, 3.5, -875, 690), -470, 950)
        color = mix(soot, color, (0.039, 0.019, 0.008, 1), -268, 740)
    wire(color, bs, "Base Color")
    if fabric:
        wire(
            mix(motif, (0.85,) * 3 + (1,), (0.44,) * 3 + (1,), -525, -150),
            bs,
            "Roughness",
        )
    else:
        wire(
            mix(f, (rough + 0.13,) * 3 + (1,), (rough - 0.09,) * 3 + (1,), -520, -170),
            bs,
            "Roughness",
        )
    bump = node("Bump", -290, -380)
    wire(0.85 if fabric else 0.52, bump, "Strength")
    wire(
        0.238 if fabric else (0.092 if name.endswith("Braid") else 0.024),
        bump,
        "Distance",
    )
    wire(height, bump, "Height")
    wire(bump.outputs[0], bs, "Normal")
    return m


ivory = material(
    "Ovid • Pearl", (0.55, 0.468, 0.376), (0.98, 0.931, 0.821), 0.78, fabric=True
)
ink = material(
    "Ovid • Ink", (0.004, 0.012, 0.014), (0.029, 0.049, 0.043), 0.76, fabric=True
)
gold = material("Ovid • Gilt", (0.22, 0.072, 0.014), (0.95, 0.55, 0.185), 0.44, 0.81)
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


# Keep Spare's bind matrices. Tailor in a relaxed pose, then invert the same
# weighted transforms as the armature modifier for the FBX rest coordinates.
def relax():
    from math import radians

    from mathutils import Matrix

    for s, side in ((1, "l"), (-1, "r")):
        for name, angle, forward in (
            ("upperarm_", -26 * s, 0),
            ("lowerarm_", -4 * s, -23),
        ):
            bone = arm.pose.bones[name + side]
            m = bone.matrix.copy()
            centre = Matrix.Translation(m.translation)
            bone.matrix = (
                centre
                @ Matrix.Rotation(radians(forward), 4, "Y")
                @ Matrix.Rotation(radians(angle), 4, "X")
                @ centre.inverted()
                @ m
            )
            bpy.context.view_layer.update()
    return {b.name: b.matrix @ b.bone.matrix_local.inverted() for b in arm.pose.bones}


posed = relax()


def unpose(p, w):
    keys = ((k, v) for k, v in w.items() if v > 0)
    name, weight = next(keys)
    m = posed[name] * weight
    for name, weight in keys:
        m += posed[name] * weight
    return m.inverted() @ p


def spline(path, sub=3):
    path = list(map(V, path))
    result = []
    for i, (b, c) in enumerate(itertools.pairwise(path)):
        a = path[max(i - 1, 0)]
        d = path[min(i + 2, len(path) - 1)]
        for t in seq(0, 1, sub)[:-1]:
            result.append(
                b
                + (c - a) * (0.5 * t)
                + (2 * a - 5 * b + 4 * c - d) * (0.5 * t * t)
                + (-a + 3 * b - 3 * c + d) * (0.5 * t**3)
            )
    return result + [path[-1]]


def trim(p, outer, inner, normal, thick=0.135):
    """Turned selvedge with rounded edges, UV in the direction of sewing."""
    length = 0
    prev = None
    rows = []
    distances = []
    for a, b, n in zip(outer, inner, normal):
        if prev is not None:
            length += (a - prev).length
        distances.append(length)
        prev = a
        rows.append(
            [
                a.lerp(b, u) + n * (thick * h)
                for u, h in (
                    (0, -0.55),
                    (0, 0.64),
                    (0.08, 1),
                    (0.92, 1),
                    (1, 0.64),
                    (1, -0.55),
                )
            ]
        )
    flip = (rows[0][3] - rows[0][2]).cross(rows[1][2] - rows[0][2]).dot(normal[0]) < 0
    p.grid(
        braid,
        rows,
        lambda i, j: (distances[j] / 3, (0, 0.02, 0.08, 0.92, 0.98, 1)[i]),
        flip,
    )


braid = material("Ovid • Braid", (0.132, 0.043, 0.005), (1.24, 0.79, 0.27), 0.54, 0.56)
leather = material("Ovid • Hide", (0.023, 0.007, 0.003), (0.14, 0.052, 0.026), 0.68)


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
        weights = [
            self.weights(p) if callable(self.weights) else {self.weights: 1}
            for p in self.v
        ]
        mesh.from_pydata(
            [unpose(p, w) for p, w in zip(self.v, weights)], [], self.faces
        )
        mesh.update()
        wear = mesh.color_attributes.new(
            name="Workshop", type="BYTE_COLOR", domain="POINT"
        )
        for i, p in enumerate(self.v):
            w = 0.014
            if "Collar" in self.name:
                w = (
                    0.54
                    * exp(-(((p.z - 161.4) / 1.7) ** 2))
                    * (0.62 + 0.38 * sin(p.y * 0.93 + p.x))
                )
            if "Sleeve" in self.name:
                w = (
                    0.15
                    + 0.68 * exp(-(((p.z - 108) / 3.2) ** 2))
                    + 0.55 * exp(-(((p.z - 116) / 2.9) ** 2))
                ) * (0.62 + 0.36 * sin(p.x * 1.03 + p.y * 0.41))
            if "Mantle" in self.name or "Epaulette" in self.name:
                w = (
                    0.52
                    * exp(-max(0, self.uv[i][1]) * 5)
                    * (0.71 + 0.29 * sin(0.75 * p.y + p.x * 0.2))
                )
            if "Belt" in self.name:
                w = 0.29
            wear.data[i].color = (w, w, w, 1)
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
            w = weights[i]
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
        for z, y, w in spline(design, 4):
            rows.append(
                [
                    surface((y + w * t) * k, z * k)
                    + X * (k * w * (1 - t * t) * 0.38 + 0.04)
                    for t in seq(-1, 1, 7)
                ]
            )
        part.grid(red, rows)
        for edge in (0, -1):
            part.tube(gold, [row[edge] for row in rows], 0.052 * k, 5)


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
    trim(
        p,
        rim,
        [crown(a, 0.942, 0.08) for a in angles],
        [V((cos(a), sin(a), 0)) for a in angles],
        0.23,
    )
    p.tube(gold, rim, 0.245, 6)
    for t, r in ((0.93, 0.105),):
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

    angles = seq(-pi, pi, 64)
    p.grid(
        ink,
        [[band(a, t) for a in angles] for t in seq(0, 1, 4)],
        lambda i, j: (i / 8, j / 8),
    )
    for t1, t2 in [(0, 0.209), (0.79, 1)]:
        trim(
            p,
            [band(a, t1) for a in angles],
            [band(a, t2) for a in angles],
            [V((cos(a), sin(a), 0)) for a in angles],
        )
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

    angles = seq(0, 2 * pi, 60)
    p.grid(
        ivory,
        [[collar_pt(a, t) for a in angles] for t in seq(0, 1, 6)],
        lambda i, j: (i / 9, j / 9),
    )
    for t1, t2 in [(0.02, 0.19), (0.806, 1)]:
        trim(
            p,
            [collar_pt(a, t1) for a in angles],
            [collar_pt(a, t2) for a in angles],
            [V((cos(a), sin(a), 0)) for a in angles],
        )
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
    p.disk(black, c, 7.15, 0.85, 72)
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
            [c + X * h + Y * r * cos(t) + Z * r * sin(t) for t in seq(0, 2 * pi, 80)],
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
            p.tube(cord, spline([plane(s * y, z) for y, z in pts], 4), 0.178, 6)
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
    zs = seq(102, 150, 17) + [151, 152.5, 154, 155.7, 157.3]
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

        rows = seq(102, 150, 24) + [151, 152.5, 154, 155.7, 156.5]
        p.grid(
            ink,
            [[stole(u, z) for u in seq(0, 1, 10)] for z in rows],
            lambda i, j, rows=rows: (i / 9, rows[j] / 12),
            s < 0,
        )
        for u1, u2 in [(0, 0.091), (0.91, 1)]:
            trim(
                p,
                [stole(u1, z, 0.84) for z in rows],
                [stole(u2, z, 0.84) for z in rows],
                [V((0.86, s * 0.48, 0)) for z in rows],
            )
        for design in [
            [
                (0.24, 102),
                (0.24, 119),
                (0.53, 122.4),
                (0.53, 126),
                (0.22, 128.6),
                (0.22, 141),
                (0.5, 144),
                (0.5, 153),
            ],
            [
                (0.42, 102),
                (0.42, 119),
                (0.71, 122.4),
                (0.71, 130),
                (0.42, 133),
                (0.42, 140),
                (0.66, 143),
                (0.66, 156),
            ],
            [(0.79, 102), (0.79, 114), (0.61, 116), (0.61, 119)],
            [(0.83, 137), (0.83, 150), (0.82, 151.6), (0.82, 156)],
        ]:
            trace(p, lambda u, z: stole(u, z, 0.96), design, 0.144, cord, 5, 0.82)
            for u, z in design[1::3] + [design[-1], design[0]]:
                if z < 112:
                    continue
                q = stole(u, z, 0.94)
                p.disk(gold, q, 0.53, 0.27, 8)
                p.disk(black, q + X * 0.24, 0.215, 0.1, 6)
        p.tube(cord, [stole(u, 156.5) for u in seq(0, 1, 10)], 0.235)
        p.finish()


def settle(pattern):
    """Damped, position-based cloth relaxation. Centimetres, 120 Hz.
    Warp, weft, bias and bending springs. Sewn collar and front seam pinned.
    The tailored surface acts as a padded dress form on the inside."""
    import numpy as np

    ref = np.array(pattern, dtype=float)
    pos = ref.copy()
    last = pos.copy()
    pin = np.zeros(pos.shape[:2], dtype=bool)
    pin[:2, :] = True
    pin[:, :2] = True
    pin[:, -1] = True
    springs = []
    for j, i, k in (
        (1, 0, 0.92),
        (0, 1, 0.85),
        (1, 1, 0.35),
        (1, -1, 0.35),
        (2, 0, 0.24),
        (0, 2, 0.19),
    ):
        a = (slice(j, None), slice(max(i, 0), i if i < 0 else None))
        b = (slice(None, -j or None), slice(max(-i, 0), -i if i > 0 else None))
        rest = np.linalg.norm(ref[a] - ref[b], axis=-1, keepdims=True)
        springs.append((a, b, k, rest))
    for _ in range(42):
        pos, last = pos + 0.89 * (pos - last), pos
        pos[:, :, 2] -= 981 / 120**2
        for _ in range(3):
            for a, b, k, rest in springs:
                delta = pos[a] - pos[b]
                corr = (
                    delta
                    * (0.46 * k)
                    * (
                        1
                        - rest
                        / np.maximum(
                            np.linalg.norm(delta, axis=-1, keepdims=True), 0.001
                        )
                    )
                )
                pos[a] -= corr
                pos[b] += corr
            shift = pos - ref
            length = np.linalg.norm(shift, axis=-1, keepdims=True)
            pos = ref + shift * np.minimum(1, 1.42 / np.maximum(0.001, length))
            pos[pin] = ref[pin]
    return [[V(q) for q in row] for row in pos]


def cape(layer):
    p = Piece(["Ovid_Mantle", "Ovid_Epaulette"][layer], drape)
    # The long layer hangs from a gathered shoulder. The short top layer
    # follows the same armhole with a wider opening over the pleats.
    us = seq(0, 0.58, 56 if not layer else 42)[:-1] + seq(0.58, 1, 23)
    ts = seq(0, 1, 19 if not layer else 14)
    for s in (-1, 1):

        def cut(u, t, s=s):
            h = sin(pi * u)
            start = 156.2 + layer * 0.69
            end = (
                125.4
                + 3.85 * (1 - layer) * exp(-(((u - 0.39) / 0.166) ** 2))
                - 10.7 * smooth((u - 0.04) / 0.41)
                - 2.5 * u
                + layer * (14.2 + 3.4 * h)
            )
            z = blend(start, end, t)
            drop = start - z
            shoulder = smooth(drop / 7)
            side = smooth(u / 0.15)
            # Round the shoulder crown before the cloth falls almost vertically.
            sx = blend(9.8, 18.75, 1 - exp(-drop / 3.3))
            sy = 17.4 + 19.7 * (1 - exp(-drop / 4.9)) + 2.4 * t
            angle = pi * u
            ca = cos(angle)
            x = (sx + layer * 3.8) * ca * (ca * ca + 0.025) ** (-0.145)
            y = (sy + layer * 3.48) * sin(pi * (u**0.925)) ** 0.685
            angle0 = (
                0.797
                + 0.43 * smooth((z - 146) / 10)
                - layer * 0.14 * smooth((z - 149) / 6)
            )
            edge = chest(angle0, z) + V(
                (
                    1.06 + layer * (2.62 + 1.6 * exp(-drop / 5)),
                    1.08 - 1.55 * layer,
                    0.22,
                )
            )
            y = blend(edge.y + 43 * u, y, smooth((u - 0.11) / 0.155))
            x = blend(edge.x, x, smooth(u / 0.18))
            f = (
                sin(44 * u + 0.31 * s + 1.39 * sin(7 * u) + 0.83 * t)
                + 0.15 * sin(81 * u + 0.47 * t)
                + 0.18 * cos(22 * u + 3 * t)
            )
            pleat = (
                (0.16 + 4.4 * t**1.25)
                * shoulder
                * (1 - 0.69 * layer)
                * smooth(u / 0.09)
            )
            x += f * pleat * ca + side * shoulder * (1.5 + 1.4 * layer) * ca
            y += (
                f * pleat * 0.58
                + 1.72 * t
                + 1.6 * smooth((t - 0.72) / 0.2) * (1 - layer)
            ) * sin(angle)
            # Gather the front surplus into two rounded flutes under the short cape.
            bell = (
                exp(-(((u - 0.207) / 0.12) ** 2))
                * smooth((t - 0.7) / 0.29)
                * (1 - layer)
            )
            x += bell * (1.76 * sin(76 * u + 1.4 * t) + 0.47)
            y += bell * 0.43 * cos(76 * u + 1.4 * t)
            z += bell * 0.8 * sin(75 * u + 0.5 * t)
            y -= (
                (1.34 - layer * 0.55)
                * sin(pi * u) ** 4
                * smooth(drop / 6)
                * (1 - 0.96 * smooth((drop - 16) / 8))
            )
            z += 0.92 * t**2 * f + (0.6 * cos(u * 18) + 0.9 * s * sin(u * 7)) * t
            if layer:
                z += 0.85 - 0.87 * exp(-drop / 3)
            return V((x, s * y, z))

        panel = settle([[cut(u, t) for u in us] for t in ts])

        def at(u, t, rows=panel):
            i = next((k for k in range(len(us) - 1) if us[k + 1] >= u), len(us) - 2)
            j = min(len(ts) - 2, int(t * (len(ts) - 1)))
            a = (u - us[i]) / (us[i + 1] - us[i])
            b = t * (len(ts) - 1) - j
            return (
                rows[j][i]
                .lerp(rows[j][i + 1], a)
                .lerp(rows[j + 1][i].lerp(rows[j + 1][i + 1], a), b)
            )

        def normal(u, t, at=at, s=s):
            dx = at(min(1, u + 0.006), t) - at(max(0, u - 0.006), t)
            dy = at(u, min(1, t + 0.012)) - at(u, max(0, t - 0.012))
            return dy.cross(dx).normalized() * s

        edge = 2
        p.grid(
            ivory,
            [r[edge:] for r in panel[:-1]],
            lambda i, j, edge=edge: (
                us[i + edge] * (4.5 + 3.4 * ts[j]),
                (1 - ts[j]) * (3.25 - 1.42 * layer),
            ),
            s > 0,
        )
        trim(p, panel[-1], panel[-2], [normal(u, 1) for u in us], 0.17)
        trim(
            p,
            [row[0] for row in panel[:-1]],
            [row[edge] for row in panel[:-1]],
            [normal(0.008, t) for t in ts[:-1]],
            0.157,
        )
        # Loose couching threads caught at the edge, with one end tucked under.
        for u in (0.097, 0.142, 0.286, 0.315, 0.49):
            q = at(u, 1)
            n = normal(u, 1)
            tangent = (at(u + 0.003, 1) - at(u - 0.003, 1)).normalized()
            p.tube(
                cord,
                spline(
                    [
                        q + n * 0.14,
                        q + n * 0.27 - Z * 0.43,
                        q + n * 0.38 - Z * (0.51 + 0.45 * sin(u * 46)) + tangent * 0.31,
                        q + n * 0.08 + tangent * 0.55,
                    ],
                    3,
                ),
                0.038,
                4,
            )
        if layer:
            p.grid(
                ivory,
                [
                    panel[0],
                    [
                        V(
                            (
                                8.4 * cos(1.195 + (pi - 1.195) * u),
                                s * 9.3 * sin(1.195 + (pi - 1.195) * u),
                                157.54,
                            )
                        )
                        for u in us
                    ],
                ],
                lambda i, j: (us[i] * 3, j * 0.41),
                s < 0,
            )

            def route(u, t, at=at, normal=normal):
                return at(u / 48, t / 20) + normal(u / 48, t / 20) * 0.12

            for path in [
                [(3, 0.25), (3, 4), (7, 7), (7, 12), (11, 15), (15, 15)],
                [(6, 0.25), (6, 3), (10, 6), (10, 10), (14, 13), (18, 13)],
                [(9, 0.25), (9, 2), (13, 5), (13, 8), (17, 11)],
            ]:
                trace(p, route, path, 0.165, cord, 5, 0.82)
                for u, v in path[2::3] + [path[-1]]:
                    p.disk(gold, route(u, v), 0.47, 0.24, 8)
    p.finish()


def sleeves():
    for s, side in ((1, "l"), (-1, "r")):

        def weights(p, side=side):
            t = smooth((p.z - 120) / 9)
            return {"upperarm_" + side: t, "lowerarm_" + side: 1 - t}

        p = Piece("Ovid_Sleeve_" + side, weights)
        angles = seq(-pi, pi, 32)
        elbow = arm.pose.bones["lowerarm_" + side].head
        wrist = arm.pose.bones["hand_" + side].head
        print("arm", elbow, wrist, flush=True)

        def sleeve(a, t, s=s, elbow=elbow, wrist=wrist):
            q = wrist.lerp(elbow, min(1, t * 1.65))
            if t > 0.606:
                q = elbow.lerp(V((0, s * 31.1, 145)), (t - 0.606) / 0.394)
            f = (
                sin(34 * t + 1.6 * sin(a * 2 + 2 * t))
                + 0.4 * sin(61 * t - a * 3)
                + 0.45 * cos(9 * a + 3 * t)
            )
            r = blend(
                5.43,
                5.22
                + 1.28 * sin(t * pi)
                + 0.68 * f * smooth(t * 6)
                - 2.17 * smooth((t - 0.39) / 0.22),
                smooth((t - 0.251) / 0.09),
            )
            return q + V((r * cos(a), s * r * sin(a), 0.44 * cos(a * 3 + 13 * t)))

        sections = seq(0.235, 0.753, 22)
        p.grid(
            ivory,
            [[sleeve(a, t) for a in angles] for t in sections],
            lambda i, j: (i / 8, j / 8),
            s < 0,
        )

        def cuff(a, t, s=s, wrist=wrist, elbow=elbow):
            r = 5.84 + 0.57 * t + 0.24 * cos(2 * pi * t) + 0.21 * cos(3 * a)
            return wrist.lerp(elbow, t * 0.42) + V(
                (r * cos(a), s * r * sin(a), 0.42 * sin(a) + 0.9 * t * cos(2 * a))
            )

        p.grid(
            ivory,
            [[cuff(a, t) for a in angles] for t in seq(0, 1, 5)],
            lambda i, j: (i / 11, j / 7),
            s < 0,
        )
        for t1, t2 in [(0, 0.18), (0.81, 1)]:
            trim(
                p,
                [cuff(a, t1) for a in angles],
                [cuff(a, t2) for a in angles],
                [V((cos(a), s * sin(a), 0)) for a in angles],
            )
        for a in (-1.1, -0.28, 0.29):
            q = cuff(a, 0.012)
            p.tube(
                cord,
                spline(
                    [q, q - Z * 0.5 + X * 0.16, q + Y * 0.24 - Z * 0.7, q + Y * 0.32], 3
                ),
                0.041,
                4,
            )
        for h in (0.33, 0.49):
            p.tube(
                cord, [cuff(a, h + 0.22 * abs(cos(2 * a))) for a in angles], 0.129, 5
            )
        p.finish()


def belt():
    p = Piece("Ovid_Belt", "spine_01")
    angles = seq(-pi, pi, 64)

    def strap(a, h, off=0):
        return V(
            (
                (16.85 + off) * cos(a),
                (22.05 + off) * sin(a),
                111.5 + h + 0.52 * sin(a + 0.45) + 0.39 * sin(a * 3),
            )
        )

    p.grid(
        leather,
        [
            [strap(a, h, o) for a in angles]
            for h, o in [
                (-2.85, -0.68),
                (-2.85, 0),
                (-2.67, 0.24),
                (2.67, 0.24),
                (2.85, 0),
                (2.85, -0.68),
            ]
        ],
    )
    for h in (-2.32, 2.32):
        p.tube(leather, [strap(a, h, 0.27) for a in angles], 0.115, 4)
    for a in (-1.05, -0.65, -0.326, 0.41, 0.76, 1.14):
        path = seq(a - 0.048, a + 0.048, 4)
        p.grid(
            leather,
            [
                [strap(u, h, off) for u in path]
                for h, off in [
                    (-3, -0.48),
                    (-3.13, 0.53),
                    (-2.72, 0.87),
                    (2.72, 0.87),
                    (3.13, 0.53),
                    (3, -0.48),
                ]
            ],
        )
        for h in (-1.75, 1.75):
            p.disk(gold, strap(a, h, 0.86), 0.32, 0.19, 7)
    for a in (-0.87, -0.52, 0.245, 0.585, 0.965):
        p.disk(black, strap(a, 0, 0.39), 0.325, 0.12, 8)

    def buckle(x, y, z):
        return V((18.21 + x, y - 0.23, 111.69 + z + 0.071 * y))

    frame = []
    for y, z, a in [
        (3.54, 2.23, 0),
        (-3.54, 2.23, pi / 2),
        (-3.54, -2.23, pi),
        (3.54, -2.23, 3 * pi / 2),
    ]:
        frame.extend(
            [
                buckle(0, y + 0.61 * cos(t), z + 0.61 * sin(t))
                for t in seq(a, a + pi / 2, 5)
            ]
        )
    p.tube(gold, [*frame, frame[0]], 0.5, 8)
    p.tube(gold, [buckle(0, -2.81, z) for z in (-2.84, 2.84)], 0.26, 8)
    p.tube(
        gold,
        spline(
            [
                buckle(0, y, z)
                for y, z in [
                    (-2.81, 0.06),
                    (-1, 0.11),
                    (1.6, 0.01),
                    (3.86, 0.16),
                    (4.31, -0.02),
                ]
            ],
            3,
        ),
        0.207,
        7,
    )
    p.finish()


belt()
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
        ("Collar", "Mantle"): (155, 157),
        ("Stole_L", "Mantle"): (154, 157),
        ("Stole_R", "Mantle"): (154, 157),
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
                assert all(low <= z <= high for z in zs), (angle, key, min(zs), max(zs))
                pairs[a + " / " + b] = len(contacts)
                if angle == 0 or "Sleeve" in a:
                    m = mesh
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
if mode in ("final", "export"):
    assert sum(v for k, v in counts.items() if not k.startswith("Dummy")) < 80000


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
        snap("waist", 119, 115, -0.63, 56, 1040, 686, 6)
        snap("near", 141, 117, -0.37, 36, 950, 612, 9)
        snap("test", 160, 125, -0.55, 148, 765, 990, -5)
    elif mode == "final":
        snap("waist", 119, 115, -0.63, 56, 1600, 970, 6)
        snap("hands", 140, 117, -0.37, 43, 1600, 970, 9)
        snap("fan", 201, 113, -0.23, 50, 1600, 970, 2)
        snap("portrait", 160, 125, -0.55, 148, 1236, 1600, -5)


studio()


def deliver():
    import json

    export = root.parents[1] / "export" / "characters" / "ovid"
    export.mkdir(exist_ok=True, parents=True)
    costume = [o for o in parts if o.name.startswith("Ovid_")]

    def bounds(ob):
        return [
            v
            for x in zip(*(ob.matrix_world @ q.co for q in ob.data.vertices))
            for v in (min(x), max(x))
        ]

    box = {o.name: bounds(o) for o in costume}
    fbx = export / "SK_Ovid_Probe.fbx"
    bpy.ops.object.select_all(action="DESELECT")
    for o in [arm, *costume]:
        o.select_set(True)
    images = [
        (n, n.image)
        for m in bpy.data.materials
        if m.node_tree
        for n in m.node_tree.nodes
        if n.type == "TEX_IMAGE"
    ]
    for node, _ in images:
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
    for node, image in images:
        node.image = image
    galloon.filepath_raw = "/" * 512
    galloon.filepath_raw = "//Galloon.png"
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
        "sizes": {
            p.name: p.stat().st_size
            for p in (fbx, path, root / "Jacquard.png", root / "Galloon.png")
        },
    }
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False)
    assert bpy.data.images["Jacquard.png"].size[0] == 1024
    assert bpy.data.images["Galloon.png"].size[0] == 512
    assert all(
        im.filepath.startswith("//")
        for im in bpy.data.images
        if im.source == "FILE" and im.filepath
    )
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.import_scene.fbx(filepath=str(fbx), use_anim=False)
    restored = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    assert {
        ob.name: sum(len(f.vertices) - 2 for f in ob.data.polygons) for ob in restored
    } == expected
    rig = next(o for o in bpy.context.scene.objects if o.type == "ARMATURE")
    assert len(rig.data.bones) == report["bones"]
    assert all(len(o.data.color_attributes) > 0 for o in restored)
    report["materials"] = sorted({m.name for o in restored for m in o.data.materials})
    report["pose"] = "Relaxed arms in Blender only. FBX uses Spare bind pose."
    report["verified"] = (
        "Blender FBX import, scale, bones, triangle counts, vertex colours and weights"
    )

    assert all(
        0 < len(v.groups) <= 4 and abs(sum(g.weight for g in v.groups) - 1) < 0.0001
        for obj in restored
        for v in obj.data.vertices
    )
    for ob in restored:
        actual = bounds(ob)
        assert all(abs(a - b) < 0.01 for a, b in zip(actual, box[ob.name])), (
            ob.name,
            actual,
            box[ob.name],
        )
    assert 221 < box["Ovid_Fan"][-1] < 222
    report["height_cm"] = round(box["Ovid_Fan"][-1], 2)
    (export / "probe.json").write_text(json.dumps(report, indent=2) + "\n")


if mode in ("final", "export"):
    deliver()
