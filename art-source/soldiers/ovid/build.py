"""Complete the in-house Ovid costume on Spare's centimetre skeleton."""

import sys
from pathlib import Path
from math import sin, cos, pi, tau, radians, exp
import bpy
import numpy as np
from mathutils import Matrix as M, Vector as V

here = Path(__file__).resolve().parent
src = here.parents[1]
sys.path[:0] = [str(here), str(here.parent), str(src / "lib")]
import blkit as bk, rigkit, kit, spare

folder, *flags = sys.argv[sys.argv.index("--") + 1 :]
out = Path(folder)
# Treat the probe as a temporary startup scene in this background process.
# That leaves Blender's document name empty for ApplicationNativeFile in FBX.
assert bpy.app.background
probe = src / "characters/ovid"
bpy.ops.wm.read_homefile(filepath=str(probe / "Ovid_Probe.blend"), load_ui=False)
assert not bpy.data.filepath
sc = bpy.context.scene
sc.render.fps = 30
arm = bpy.data.objects["Armature"]
for ob in list(sc.objects):
    if ob.type not in ("ARMATURE", "MESH", "LIGHT") or ob.name == "Dummy_Neck":
        bpy.data.objects.remove(ob, do_unlink=True)
sc.camera = None
mats = {}
for m in bpy.data.materials:
    k = m.name.split(" • ")[-1]
    m.name = "M_Ovid_" + k
    mats[k] = m


def finish_material(key, tint, rough=None):
    nodes = mats[key].node_tree.nodes
    links = mats[key].node_tree.links
    bs = nodes.get("Principled BSDF")
    mul = nodes.new("ShaderNodeMixRGB")
    mul.blend_type = "MULTIPLY"
    mul.inputs[0].default_value = 1
    mul.inputs[2].default_value = (*tint, 1)
    mul.location = (-52, 680)
    links.new(bs.inputs["Base Color"].links[0].from_socket, mul.inputs[1])
    links.new(mul.outputs[0], bs.inputs["Base Color"])
    if rough:
        for link in list(bs.inputs["Roughness"].links):
            links.remove(link)
        bs.inputs["Roughness"].default_value = rough


def old_brass():
    m = mats["Gilt"].copy()
    m.name = "M_Ovid_OiledBrass"
    mats["Brass"] = m
    tree = m.node_tree
    nodes = tree.nodes
    bs = nodes.get("Principled BSDF")
    pos = nodes.new("ShaderNodeTexCoord")
    pos.location = (-1300, 1400)
    noise = nodes.new("ShaderNodeTexNoise")
    noise.location = (-1010, 1400)
    noise.inputs["Scale"].default_value = 0.48
    noise.inputs["Detail"].default_value = 5
    noise.inputs["Roughness"].default_value = 0.71
    tree.links.new(pos.outputs["Object"], noise.inputs["Vector"])
    ramp = nodes.new("ShaderNodeValToRGB")
    ramp.location = (-670, 1400)
    dark, light = ramp.color_ramp.elements
    dark.position = 0.28
    dark.color = (0.045, 0.019, 0.009, 1)
    ramp.color_ramp.elements.new(0.44).color = (0.156, 0.069, 0.023, 1)
    ramp.color_ramp.elements.new(0.59).color = (0.49, 0.262, 0.093, 1)
    light.position = 0.76
    light.color = (0.84, 0.48, 0.175, 1)
    tree.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    tree.links.new(ramp.outputs[0], bs.inputs["Base Color"])
    for link in list(bs.inputs["Roughness"].links):
        tree.links.remove(link)
    bs.inputs["Roughness"].default_value = 0.42


old_brass()
mats["Steel"] = mats["Gilt"].copy()
mats["Steel"].name = "M_Ovid_Steel"
finish_material("Steel", (0.47, 0.86, 2.25), 0.57)
finish_material("Pearl", (0.89, 0.73, 0.51))
finish_material("Gilt", (0.59, 0.51, 0.36), 0.61)
finish_material("Couching", (0.63, 0.48, 0.34), 0.65)
finish_material("Braid", (0.71, 0.59, 0.37), 0.68)
finish_material("Clay", (0.88, 0.7, 0.56), 0.73)

# Spread the existing brocade, stitched rims and flame together. Compress the
# back of the crown so the hat has one stepped silhouette even in profile.
fan = bpy.data.objects["Ovid_Fan"]
for v in fan.data.vertices:
    x, y, z = v.co
    t = min(1, max(0, (z - 187) / 27))
    s = t * t * (3 - 2 * t)
    v.co = (x * (1 - 0.78 * s) - 6 * t, y * (1 + 0.52 * t), z + 3 * t)
for f in fan.data.polygons:
    mat = fan.data.materials[f.material_index]
    if mat in (mats["Gilt"], mats["Vermilion"], mats["Niello"], mats["Couching"]):
        for i in f.vertices:
            if fan.data.vertices[i].co.x > -5.7:
                fan.data.vertices[i].co.x += 0.093 / len(f.vertices)
fan.data.update()
for v in bpy.data.objects["Ovid_Circlet"].data.vertices:
    v.co.x *= 0.943
    v.co.y *= 0.947
for v in bpy.data.objects["Dummy_Head"].data.vertices:
    if v.co.z > 176:
        v.co.x *= 1.067
        v.co.y *= 1.064
for k in ("l", "r"):
    sleeve = bpy.data.objects["Ovid_Sleeve_" + k]
    for v in sleeve.data.vertices:
        w = min(1, max(0, (121 - v.co.z) / 10))
        v.co += w * V((0.47, 1.48 if k == "l" else -1.48, -2.36))
for img in bpy.data.images:
    if img.source == "FILE" and img.users:
        target = out / "ovid" if "release" in flags else probe
        img.filepath = str(target / img.name)
        img.reload()

        print(img.name, img.size[:])
        assert img.size[0]
        img.pack()
        img.filepath_raw = "/" * 1023
        img.filepath_raw = "//" + img.name
        for f in img.packed_files:
            f.filepath = "/" * 1023
            f.filepath = img.filepath_raw
base = {b.name: b.matrix @ b.bone.matrix_local.inverted() for b in arm.pose.bones}
assert set(spare.skeleton()) <= set(base)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode="EDIT")


def bone(name, parent, h, t):
    b = arm.data.edit_bones.new(name)
    b.head, b.tail = h, t
    b.parent = arm.data.edit_bones[parent]
    base[name] = base[parent].copy()


for s, k in ((1, "l"), (-1, "r")):
    bone("robe_" + k, "spine_01", (0, 11 * s, 108), (0, 18 * s, 10))
    bone("stole_" + k, "robe_" + k, (15, 7 * s, 105), (24, 9 * s, 29))
bone("fan", "head", (0, 0, 184), (0, 0, 219))
bone("offer", "root", (0, 0, 0), (6, 0, 0))
grip = V((15.4, -28.3, 98.1))
for k, parent, z, length in [("chain", "hand_r", 0, 19), ("censer", "chain", 19, 14)]:
    inv = base["hand_r"].inverted()
    bone(k, parent, inv @ (grip - V((0, 0, z))), inv @ (grip - V((0, 0, z + length))))
bpy.ops.object.mode_set(mode="OBJECT")
bpy.data.objects["Ovid_Fan"].vertex_groups["head"].name = "fan"
for b in arm.pose.bones:
    b.rotation_mode = "QUATERNION"
bpy.context.view_layer.update()
X, Y, Z = [V(v) for v in [(1, 0, 0), (0, 1, 0), (0, 0, 1)]]


class Cloth:
    def __init__(self, name, bind):
        self.name, self.bind = name, bind
        self.v, self.uv, self.faces, self.ids, self.weights = [], [], [], [], []

    def grid(self, mat, rows, scale=(1, 1), rev=False, cap=False):
        a = len(self.v)
        n = len(rows[0])
        for j, row in enumerate(rows):
            for i, p in enumerate(row):
                p = V(p)
                b = self.bind(p) if callable(self.bind) else self.bind
                self.weights.append(b)
                self.v.append(base[b].inverted() @ p)
                self.uv.append((scale[0] * i / (n - 1), scale[1] * j / (len(rows) - 1)))
                h = len(self.v) - 1
                if i * j:
                    face = (h - n - 1, h - n, h, h - 1)
                    self.faces.append(face[::-1] if rev else face)
                    self.ids.append(mat)
        if cap:
            self.faces.extend(
                [
                    tuple(range(a, a + n - 1))[::-1],
                    tuple(range(len(self.v) - n, len(self.v) - 1)),
                ]
            )
            self.ids.extend([mat] * 2)

    def tube(self, mat, path, r, n=7, caps=True):
        path = list(map(V, path))
        tangent = (path[1] - path[0]).normalized()
        cross = tangent.orthogonal().normalized()
        rows = []
        for i, p in enumerate(path):
            d = (path[min(i + 1, len(path) - 1)] - path[max(0, i - 1)]).normalized()
            cross = (cross - cross.project(d)).normalized()
            up = d.cross(cross)
            radius = r[i] if isinstance(r, list) else r
            rows.append(
                [p + radius * (cross * cos(a) + up * sin(a)) for a in angles(n)]
            )
        self.grid(mat, rows, cap=caps)

    def rings(self, mat, rows, n=12):
        self.grid(
            mat,
            [
                [V((x + rx * cos(a), y + ry * sin(a), z)) for a in angles(n)]
                for x, y, z, rx, ry in rows
            ],
            cap=True,
        )

    def finish(self):
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.v, [], self.faces)
        mesh.update()
        keys = list(dict.fromkeys(self.ids))
        for k in keys:
            mesh.materials.append(mats[k])
        for f, k in zip(mesh.polygons, self.ids):
            f.material_index = keys.index(k)
            f.use_smooth = True
        uv = mesh.uv_layers.new(name="UVMap")
        for l in mesh.loops:
            uv.data[l.index].uv = self.uv[l.vertex_index]
        wear = mesh.color_attributes.new(
            name="Workshop", type="BYTE_COLOR", domain="POINT"
        )
        for v in mesh.vertices:
            x, y, z = v.co
            w = 0.08 + 0.89 * exp(-abs(z - 7) / 10) * (0.7 + 0.24 * sin(y * 1.1 + x))
            for u, h, r in [
                (-14, 12, 4),
                (22, 18, 3),
                (-29, 21, 5),
                (12, 6, 6),
                (-25, 33, 1.7),
            ]:
                w += 0.94 * exp(-((y - u) ** 2 + (z - h) ** 2) / r**2)
            w = min(1, w)
            wear.data[v.index].color = (w, w, w, 1)
        ob = bpy.data.objects.new(self.name, mesh)
        sc.collection.objects.link(ob)
        for k in dict.fromkeys(self.weights):
            ob.vertex_groups.new(name=k).add(
                [i for i, g in enumerate(self.weights) if g == k], 1, "REPLACE"
            )
        rigkit.bind(ob, arm)
        return ob


def angles(n):
    return np.linspace(0, tau, n + 1)


def hem(a, z):
    t = (110 - z) / 106
    ripple = (0.52 + 1.67 * t) * (
        0.73 * sin(16 * a + 1.95 * t)
        + 0.36 * cos(23 * a + 3 * t)
        + 0.23 * sin(32 * a - 4 * t)
    )
    x = (14.45 + 13 * t + ripple) * cos(a) - 2.5 * t
    y = (20 + 18 * t + ripple) * sin(a)
    return V((x, y, z + 0.64 * t * t * sin(11 * a)))


def drape(p):
    return "robe_l" if p.y > 0 else "robe_r"


def skirt():
    p = Cloth("Ovid_Robe", drape)
    aa = angles(96)
    p.grid("Pearl", [[hem(a, z) for a in aa] for z in np.linspace(4, 110, 18)], (12, 9))
    for z, b in [(4.25, 1.1), (6.3, 3.8), (10.9, 0.45)]:
        p.grid(
            "Braid",
            [
                [hem(a, z + h) + 0.25 * V((cos(a), sin(a), 0)) for a in aa]
                for h in [0, b]
            ],
            (20, 1),
        )
    for s, k in ((1, "l"), (-1, "r")):
        for a in (s * 0.04, s * 0.75):
            p.tube(
                "Couching",
                [
                    hem(a, z) + 0.24 * V((cos(a), sin(a), 0))
                    for z in np.linspace(5, 108, 18)
                ],
                0.22,
                5,
            )
        for z in (14, 18, 23):
            p.tube(
                "Couching",
                [
                    hem(s * (0.19 + i * 0.045), z + i * 0.73) + X * 0.25
                    for i in range(8)
                ],
                0.12,
                4,
            )
        # Loose, shorter outer panels with asymmetric scalloped hems.
        for layer in range(2):

            def drape_point(a, t):
                z = 109 - (60 + 21 * layer + 12 * sin(a * 1.7 + 0.3)) * t
                return hem(s * a, z) + V((cos(a), s * sin(a), 0)) * (
                    0.56 + (2 - layer) * 1.44 * t
                )

            angles2 = np.linspace(0.78 + 0.14 * layer, pi, 41)
            p.grid(
                "Pearl",
                [[drape_point(a, t) for a in angles2] for t in np.linspace(1, 0, 10)],
                (5, 6),
                rev=s < 0,
            )
            p.tube("Couching", [drape_point(a, 1) for a in angles2], 0.42, 6)
            p.tube(
                "Couching",
                [drape_point(angles2[0], t) for t in np.linspace(0, 1, 16)],
                0.28,
                5,
            )
    for a, z, count in [(-0.62, 13, 9), (0.46, 20, 6), (-0.88, 27, 5)]:

        def stitch(i):
            t = a + i * 0.039
            return hem(t, z + i * 0.92) + 0.47 * V((cos(t), sin(t), 0))

        p.tube("Couching", [stitch(i) for i in range(count)], 0.19, 5)
        for i in range(count):
            q = stitch(i)
            t = a + i * 0.039
            d = V((-sin(t), cos(t), -0.85))
            p.tube("Gilt", [q - d, q + X * 0.21, q + d], 0.19, 5)
    ob = p.finish()
    # Share motion across the middle of the skirt and keep the waist still.
    for v in ob.data.vertices:
        x, y, z = v.co
        a = min(1, max(0, (y + 17) / 34))
        w = min(1, max(0, (110 - z) / 33))
        for k, t in [("robe_l", w * a), ("robe_r", w * (1 - a)), ("spine_01", 1 - w)]:
            g = ob.vertex_groups.get(k) or ob.vertex_groups.new(name=k)
            if t > 0:
                g.add([v.index], t, "REPLACE")
            else:
                g.remove([v.index])

    for s, k in ((1, "l"), (-1, "r")):
        p = Cloth("Ovid_Sash_" + k, "stole_" + k)

        def band(u, z, r=0):
            t = (108 - z) / 79
            z = z + abs(u - 0.5) * 4 * max(0, (35 - z) / 7)
            y = (2 + 10.7 * u + 3.1 * t) * s
            x = 15.48 + 12 * t - 3 * u * u + 0.68 * sin(t * 4) + r
            return V((x, y, z))

        p.grid(
            "Ink",
            [
                [band(u, z) for u in np.linspace(0, 1, 9)]
                for z in np.linspace(28, 110, 17)
            ],
            (1, 7),
            rev=s < 0,
        )
        for u in (0.01, 0.9):
            p.grid(
                "Braid",
                [
                    [band(w, z, 0.11) for w in [u, u + 0.09]]
                    for z in np.linspace(28, 110, 17)
                ],
                (1, 12),
                rev=s < 0,
            )
        p.tube("Gilt", [band(u, 28, 0.15) for u in np.linspace(0, 1, 9)], 0.31)
        for j in range(3):
            start = 0.21 + 0.23 * j
            line = [
                (start, 109),
                (start, 89 - j * 4),
                (start + 0.14, 86 - j * 4),
                (start + 0.14, 75 - j * 4),
                (start - 0.03, 72 - j * 4),
                (start - 0.03, 57 - j * 4),
                (start + 0.09, 54 - j * 4),
                (start + 0.09, 42 - j * 4),
            ]
            path = [band(u, z, 0.23) for u, z in line]
            p.tube("Couching", path, 0.17, 5)
            for q in (path[3], path[-1]):
                p.tube("Gilt", [q, q + X * 0.22], 0.62, 9)
        q = band(0.5, 32, 0.16)
        p.tube("Gilt", [q, q + 0.49 * X], 1.22, 12)
        p.tube("Niello", [q + 0.47 * X, q + 0.55 * X], 0.73, 10)
        p.finish()


skirt()


def hands_and_boots():
    for s, k in ((1, "l"), (-1, "r")):
        p = Cloth("Ovid_Boot_" + k, "foot_" + k)
        p.rings(
            "Hide",
            [
                (x, s * 21, z, r, w)
                for z, x, r, w in [
                    (0, 6, 14, 6.6),
                    (1, 6, 15, 7),
                    (2.6, 6, 15, 7),
                    (3.1, 6, 14.4, 6.7),
                    (5.5, 6, 14, 6.5),
                    (7, 5, 12, 6.4),
                    (10, 2, 9, 5.9),
                    (15, 0, 6.5, 5.6),
                    (31, 0, 7.6, 6),
                ]
            ],
            20,
        )
        p.rings("Niello", [(6, s * 21, z, 15.2, 7.18) for z in (0.6, 2.38)], 20)
        p.finish()
        p = Cloth("Ovid_Hand_" + k, "hand_" + k)
        p.rings(
            "Clay",
            [
                (x, s * y, z, rx, ry)
                for x, y, z, rx, ry in [
                    (13.7, 30, 98.4, 4.24, 2.33),
                    (13.7, 30, 100, 5, 2.75),
                    (12, 30, 104, 4.6, 3.13),
                    (9.9, 30.38, 107, 3.95, 3.36),
                    (8.2, 30.6, 110, 3.7, 3.55),
                ]
            ],
        )
        for i, key in enumerate(("index", "middle", "ring", "pinky")):
            x = 17.7 - 2.37 * i
            path = [
                V((x + xx, s * y, z + i * 0.19))
                for xx, y, z in [
                    (0, 30, 100),
                    (0.54, 29.8, 98),
                    (0.9, 28.7, 95.3),
                    (1, 26.45, 95),
                    (0.84, 25.9, 96.9),
                    (0.6, 26.4, 97.6),
                ]
            ]
            if s == 1:
                if i == 0:
                    path = [
                        V(v)
                        for v in [
                            (17.7, 30, 100),
                            (18.2, 29.8, 97.8),
                            (18.9, 29.4, 95.3),
                            (19.6, 28.7, 93.1),
                            (19.6, 27.7, 91.74),
                            (19.4, 27.35, 91.32),
                        ]
                    ]
                else:
                    path = [q + V((0, 1.16, -1.15 * (1 - i * 0.11))) for q in path]
            p.bind = key + "_01_" + k
            p.tube("Clay", path, [1.15, 1.25, 1.1, 1.04, 0.92, 0.59], 8)
        p.bind = "thumb_01_" + k
        if s == 1:
            p.tube(
                "Clay",
                [
                    (15, 29, 104),
                    (17.65, 26, 101),
                    (18.96, 24.5, 97.51),
                    (18.94, 24.3, 94.48),
                    (19, 24.9, 93.1),
                ],
                [2.25, 1.82, 1.52, 1.27, 0.85],
                9,
            )
        else:
            p.tube(
                "Clay",
                [
                    (15, s * 29, 104),
                    (17.65, s * 27, 101),
                    (18.46, s * 26, 99),
                    (17.51, s * 25.75, 97.44),
                ],
                [2.25, 1.85, 1.38, 1.18],
                9,
            )
        p.finish()


hands_and_boots()


def neck():
    _, bone, ring, _, _ = next(kit.seam_rows())
    for name, e in [("Neck", -1), ("Throat", 1)]:
        p = Cloth("Ovid_" + name, bone)
        p.grid(
            "Clay",
            [
                [V((x * r, y * r, 165 + e * z)) for x, y, _ in ring + [ring[0]]]
                for z, r in [(0, 1), (1, 0.98), (6, 0.91)]
            ],
            rev=e < 0,
        )
        p.finish()


neck()


def oil():
    p = Cloth("Ovid_Oil", "chain")
    for s in (-1, 1):
        for i in range(13):
            c = grip + V((s * (0.92 + i * 0.22), 0, -1.62 * i))
            lateral = X if i % 2 else (0.42 * X + 0.91 * Y)
            p.tube(
                "Gilt",
                [c + 0.71 * lateral * cos(a) + 1.23 * Z * sin(a) for a in angles(10)],
                0.18,
                4,
                False,
            )
    p.bind = "censer"
    x, y, z = grip
    p.rings(
        "Brass",
        [
            (x, y, z + h, r, r)
            for h, r in [
                (-34, 4.3),
                (-33.68, 5.5),
                (-32.8, 5.7),
                (-32.36, 5.27),
                (-25.5, 4.48),
                (-25.3, 5.16),
                (-24.4, 5.22),
                (-24, 4.5),
                (-22, 4),
                (-21.7, 4.37),
                (-21.22, 4.28),
                (-20, 2.26),
                (-19.1, 1.12),
                (-18.65, 0.96),
            ]
        ],
        24,
    )
    p.rings(
        "Brass",
        [
            (x, y, z + h, r, r)
            for h, r in [
                (-32.6, 5.51),
                (-32.1, 5.5),
                (-31.9, 5.27),
                (-26.1, 4.66),
                (-25.62, 4.71),
            ]
        ],
        22,
    )
    for a in angles(14)[:-1]:
        d = X * cos(a) + Y * sin(a)
        q = grip + 4 * d - 22.97 * Z
        p.tube("Niello", [q, q + 0.31 * d], 0.44, 7)
        q = grip + 5.05 * d - 29 * Z
        p.tube("Brass", [q, q + 0.22 * d], 0.48, 7)
    p.tube(
        "Brass",
        [
            grip + X * r - Z * h
            for r, h in [(4, 28), (6, 26.8), (9.3, 22), (11, 20.8), (12.63, 20.5)]
        ],
        [1.68, 1.31, 0.72, 0.72, 1.06],
        10,
    )
    p.tube(
        "Brass",
        [
            grip - X * (4 + 4.9 * sin(a)) - Z * (27.3 - 3.85 * cos(a))
            for a in np.linspace(0, pi, 15)
        ],
        0.54,
    )
    spout = grip + X * 12.63 - Z * 20.5
    p.tube("Brass", [spout - X * 0.34, spout + X * 0.22], 1.22, 12)
    p.tube("Niello", [spout + X * 0.21, spout + X * 0.28], 0.83, 12)
    obj = p.finish()
    group = obj.vertex_groups["censer"].index
    anchor = grip - Z * 19
    for v in obj.data.vertices:
        if v.groups[0].group == group:
            v.co = base["censer"].inverted() @ (
                anchor + 1.23 * ((base["censer"] @ v.co) - anchor)
            )


oil()


def tools():
    p = Cloth("Ovid_Tools", "spine_01")
    p.rings(
        "Hide",
        [
            (14, 15, z, r, w)
            for z, r, w in [
                (89, 2, 5.2),
                (90, 3.1, 7),
                (93, 3.2, 7),
                (109, 2, 6),
                (113, 1.72, 5.8),
            ]
        ],
    )
    for y in (11, 16):
        p.tube("Steel", [(17, y, 91), (17, y, 105)], 0.89, 8)
        p.tube("Steel", [(17, y, 94), (17, y, 101)], 0.57, 8)
        p.tube(
            "Steel",
            [(17, y + 2 * cos(a), 105 + 2 * sin(a)) for a in np.linspace(2.42, 7, 13)],
            0.63,
            6,
        )
    p.tube(
        "Gilt",
        [(16, 21, 92), (16, 21, 99), (16, 21, 101), (16, 21, 107), (16, 21, 108)],
        [1.61, 1.65, 1.1, 1.39, 0.94],
        12,
    )
    p.rings("Hide", [(15.7, 15, z, 3.05, 7.55) for z in [91.55, 94.82]])
    for y in (11, 16, 20):
        p.tube("Gilt", [(18, y, 93.1), (19.06, y, 93.1)], 0.5, 8)
    p.finish()
    p = Cloth("Seal_Source", "hand_l")
    q = V((19.26, 26.26, 92.2))
    p.tube("Gilt", [q + 0.47 * Y, q - 0.41 * Y], 2.32, 22)
    p.tube("Niello", [q - 0.39 * Y, q - 0.48 * Y], 1.81, 20)
    p.tube("Gilt", [q - 0.46 * Y, q - 0.63 * Y], 1.57, 18)
    p.tube("Gilt", [q - 0.62 * Y, q - 0.86 * Y], 0.79, 12)
    p.finish()


tools()


def studio(fast):
    for o in list(sc.objects):
        if o.type == "LIGHT":
            o.data.energy *= 0.13
    bk.studio(
        (540, 1000) if fast else (900, 1668),
        samples=5 if fast else 18,
        bg=(0.81, 0.67, 0.59),
        strength=1.3,
        sun=2.3,
        floor=True,
    )
    sc.view_settings.exposure = -0.54
    sc.render.film_transparent = False
    sc.render.use_compositing = False
    sc.render.use_persistent_data = True
    bk.camera((455, -208, 136), (0, 0, 110), ortho=235)
    bk.shot(out / "front.png")


if "study" in flags:
    import study

    study.create(arm, base, Cloth, angles, mats, out, flags)
elif "release" not in flags:
    for name, axis, angle in [
        ("head", "Y", 5),
        ("head", "Z", 10),
        ("upperarm_l", "Y", -73),
        ("upperarm_l", "Z", -16),
        ("lowerarm_l", "Y", -46),
        ("hand_l", "Y", 2),
        ("hand_l", "Z", 50),
        ("ovid_drape_l", "Y", 32),
    ]:
        b = arm.pose.bones[name]
        pivot = M.Translation(b.head)
        b.matrix = (
            pivot @ M.Rotation(radians(angle), 4, axis) @ pivot.inverted() @ b.matrix
        )
        bpy.context.view_layer.update()
    studio("quick" in flags)

else:
    import game

    game.build(arm, base, grip, out, flags, studio)
