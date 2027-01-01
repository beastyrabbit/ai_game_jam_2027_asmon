"""Second Shepherd study, volumes only. Run in Blender, no external textures."""

import sys
from pathlib import Path
import bpy, bmesh
from mathutils import Vector
import numpy as np
from math import sin, cos, pi

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
import workshop as w, folk, blkit as bk
from workshop import X, Y, Z, unit, parts

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[0]).resolve()
out.mkdir(parents=True, exist_ok=True)
scene = bk.reset()
fast = "quick" in args


def clay(name, color, rough=0.64):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    shader = m.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*color, 1)
    shader.inputs["Roughness"].default_value = rough
    m.diffuse_color = (*color, 1)
    return m


stone = clay("Study", (0.388, 0.351, 0.322))
gear = clay("Equipment", (0.249, 0.238, 0.222))
glass = clay("Eyes", (0.049, 0.041, 0.039), 0.29)


def cast(name, mat=stone, voxel=None, smooth=4):
    verts = []
    faces = []
    for _, _, p, fs, *_ in parts:
        b = len(verts)
        verts.extend(p.tolist())
        faces.extend([[b + j for j in f] for f in fs])
    parts.clear()
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(me)
    bm.free()
    me.update()
    ob = bpy.data.objects.new(name, me)
    scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    if voxel:
        me.remesh_voxel_size = voxel * (1.27 if fast else 1)
        bpy.ops.object.voxel_remesh()
        m = ob.modifiers.new("Blend", "SMOOTH")
        m.factor = 0.81
        m.iterations = smooth
        bpy.ops.object.modifier_apply(modifier=m.name)
    ob.data.materials.clear()
    ob.data.materials.append(mat)
    ob.data.polygons.foreach_set("use_smooth", np.ones(len(ob.data.polygons), bool))
    return ob


def mass(center, radii, power=1):
    w.oval("clay", "Skin", np.array(center), radii, 28, 18, power=power)


def arc(rows, guide=Y):
    w.sweep("clay", "Skin", rows, 24, 4 * len(rows), guide)


def muscle(a, b, thickness, width=None, guide=Y):
    # Tapered insertions and off-centre bellies, not cylinders.
    arc(
        [
            (
                *(np.array(a) * (1 - u) + np.array(b) * u),
                thickness * r,
                (width or thickness) * r,
            )
            for u, r in [
                (0, 0.14),
                (0.21, 0.76),
                (0.44, 1),
                (0.67, 0.89),
                (0.86, 0.61),
                (1, 0.1),
            ]
        ],
        guide,
    )


def foot(s, ankle):
    turn = s * 0.31
    forward = np.array([cos(turn), sin(turn), 0])
    lateral = np.array([-sin(turn), cos(turn), 0])
    start = len(parts)
    # Splayed, broad foot and an extended heel under the folded knee.
    mass([2, 0, 6.6], [17.7, 13.1, 6.85], 0.68)
    mass([-0.4, 0, 12.7], [10.78, 10.22, 10.99])
    for j in [-1, 0, 1]:
        arc(
            [
                (7, j * 5, 7, 5.9, 5),
                (16, j * 8.6, 6.2, 5.8, 4.14),
                (22 - j * j * 2, j * 9.15, 4.3, 4.7, 4.1),
                (26 - j * j * 2, j * 9.53, 3.8, 3.24, 2.88),
                (27 - j * j * 2, j * 9.53, 3.8, 0.4, 0.7),
            ]
        )
    for _, _, p, *_ in parts[start:]:
        p[:] = p @ np.stack([forward, lateral, Z]) + [ankle[0], ankle[1], 0]
        p[:, 2] = np.maximum(0.05, p[:, 2])


def leg(s, boots=False):
    hip = np.array([-10, 14 * s, 63])
    knee = np.array([15 if s < 0 else 5, s * 26, 41])
    ankle = np.array([-4 if s < 0 else -17, s * 33, 13])
    arc(
        [
            (*(hip - X * 4), 10, 10),
            (*hip, 13, 12),
            (*(hip * 0.44 + knee * 0.56 + Z * 3), 12.6, 12.2),
            (*knee, 10.1, 10.3),
            (*(knee - Z * 6), 6, 7),
        ]
    )
    muscle(hip + Z * 7, knee + Z * 1.1 + X * 6, 9.3, 9.3)
    muscle(hip + s * Y * 6, knee + s * Y * 7, 8.2, 7.44)
    mass(knee + [5, 0, -0.8], [8.46, 9.7, 9.61], 0.84)
    mass(knee + [1, s * 5, 1.3], [8, 6, 7.9])
    arc(
        [
            (*(knee + Z * 3), 7.1, 8.2),
            (*(knee - Z * 5), 9.2, 9.32),
            (*((ankle + knee) * 0.5), 9.4, 9.16),
            (*ankle, 8.6, 9.44),
            (*(ankle - Z * 5), 7.5, 8.7),
        ]
    )
    muscle(knee - X * 6, ankle - X * 4, 7, 8)
    if not boots:
        foot(s, ankle)


def arm(s, girth=1):
    # Near arm reaches towards the fallen. Opposite elbow bends out to balance it.
    if s > 0:
        shoulder = np.array([13, 30, 109])
        elbow = np.array([33, 37, 93])
        wrist = np.array([58, 43, 69])
    else:
        shoulder = np.array([4, -29, 117])
        elbow = np.array([5, -44, 99])
        wrist = np.array([34, -41, 84])
    mass(shoulder, [13.7, 13.2, 13.3])
    muscle(shoulder - X * 10 + Z * 7, elbow - X * 4, 10.4, 11.4)
    muscle(shoulder + [3, 0, 4], elbow + [7, -s * 2, 0], 10.6, 9.35)
    muscle(shoulder + [0, s * 7, 4], elbow + [3, s * 4, -1], 8.3, 7.3)
    mass(elbow, [9.8, 10.43, 9.6], 0.94)
    mass(elbow + [-3, s * 4, -2], [7.2, 7.2, 6.4], 0.88)
    d = unit(wrist - elbow)
    arc(
        [
            (*(elbow - d * 5), 7.9, 8.3),
            (*(elbow + d * 4), 10.02 * girth, 10.8 * girth),
            (*(elbow + d * 12), 10.73 * girth, 10.4 * girth),
            (*(wrist - 7 * d), 8.56 * girth, 8.5 * girth),
            (*wrist, 7.26 * girth, 7.72 * girth),
            (*(wrist + 5 * d), 6.2, 7.08),
        ]
    )
    muscle(elbow + [3, s * 4, 4], wrist + [3, s * 2, 2], 6.1, 6.32)
    muscle(elbow + [4, -s * 3, -1], wrist + [-1, -s * 4, -1], 6.4, 5.76)
    return wrist, d


def fist(wrist, d):
    palm = wrist + d * 9.1
    mass(palm, [7.7, 9.36, 7.96], 0.85)
    for i in range(4):
        t = (i - 1.5) * 1.13
        a = palm + [2.1 - 0.62 * t * t, 3.65 * t, 2 - 0.48 * t * t]
        mass(a + X * 2, [4.22, 2.46, 3.66])
        arc(
            [
                (*a, 2.54),
                (*(a + [4, 0, -1]), 2.38),
                (*(a + [5.1, 0.18, -4.3]), 2.12),
                (*(a + [4, 0.26, -7]), 1.92),
                (*(a + [1, 0.4, -8]), 1.86),
                (*(a + [-0.6, 0.38, -7]), 0.66),
            ]
        )
    arc(
        [
            (*(palm + [0, 4, 0]), 4.1),
            (*(palm + [3, 6, -1]), 3.23),
            (*(palm + [7, 5, -4]), 2.34),
            (*(palm + [7, 2, -5]), 1.24),
        ],
        Z,
    )


def reach(wrist, d):
    # Broad webbed palm turned up. Three leading digits plus an opposed thumb.
    palm = wrist + d * 8.7
    mass(palm, [10.3, 11.3, 6.1], 0.82)
    mass(palm + [-1, 5, 1], [6.71, 6.55, 5.2])
    for j in [-1, 0, 1]:
        a = palm + [4.38 - 1.4 * abs(j), j * 6.28, -1.2]
        b = a + [6 - j * j * 1.53, j * 3.67, -3.91]
        c = b + [5.82 - j * j * 2, j * 4.31, -3.6]
        end = c + [3.74 - j * j * 1.03, j * 1.36, -0.84]
        arc([(*a, 3.38), (*b, 2.81), (*c, 2.26), (*end, 2.62)], Z)
        mass(b, [3.34, 3.02, 2.89])
        mass(end, [3.32, 2.78, 2.55])
        if j:
            muscle(palm + [4, 0, -0.3], b + [0.3, -4 * j, -0.45], 1.46, 5.73)
    arc(
        [
            (*(palm + [-2, 5, 2]), 4.1),
            (*(palm + [1, 9, 3]), 3.35),
            (*(palm + [4, 13, 6]), 2.92),
            (*(palm + [7, 15, 8.22]), 2.54),
        ],
        X,
    )
    mass(palm + [7, 15, 8.22], [2.98, 2.85, 2.47])


def torso(hands=None):
    # Pelvis sits behind the knees. Continuous curve through the scapulae to the skull.
    arc(
        [
            (-13, 0, 52, 10, 14),
            (-11, 0, 63, 17.35, 22.5),
            (-9, 0, 75, 17.15, 20.5),
            (-5, 0, 89, 20, 23),
            (1, 0, 100, 24.9, 28.6),
            (5, 0, 112, 25.8, 29.8),
            (6, 0, 122, 20, 25.7),
            (6, 0, 130, 13, 17.4),
            (8, 0, 133.7, 3, 7),
        ]
    )
    mass([6, 0, 98], [15.4, 22, 18.6], 0.92)
    for s in (-1, 1):
        mass([-10, 12 * s, 64], [14.5, 13.4, 14.9])
        muscle([-15, s * 13, 82], [-2, 25 * s, 119], 10.1, 9.4)
        muscle([-6, 6 * s, 125], [12, 32 * s, 112], 12.2, 11.48, X)
        muscle([18, 0, 100], [13, s * 29, 111], 12.9, 11.9, Z)
        mass([14, 10 * s, 106], [12, 17.1, 13.5], 0.96)
        leg(s, boots=bool(hands))
        wrist, d = arm(s, 1.22 if hands else 1)
        if hands:
            hands(wrist, d, s)
        else:
            (reach if s > 0 else fist)(wrist, d)
    mass([19, 0, 110], [16, 20, 15])
    mass([-9, 0, 105], [15.4, 23.5, 23.86])
    if hands:
        mass([4, 0, 92], [18.6, 22.94, 15.2], 0.85)
        for i in range(3):
            arc(
                [
                    (14 - 9 * t * t, 23 * t, 81 + i * 3.6 + 3 * t * t, 2.38)
                    for t in np.linspace(-1, 1, 7)
                ],
                Z,
            )
    return cast("Crouch", voxel=0.39 if hands else 0.49, smooth=6)


def skull():
    folk.face()
    skin = []
    eyes = []
    for part in parts:
        k, m, p, *_ = part
        if k == "throat" or (m == "Skin" and len(p) == 24):
            continue
        p[:] = (p - [20.5, 0, 124]) * [1.07, 1.005, 0.982] + [31, 1, 117]
        # Draw the corners of the broad upper lip down into the cheek.
        p[:, 2] -= (
            1.69
            * np.exp(
                -(((p[:, 2] - 112) / 3.62) ** 2) - ((abs(p[:, 1] - 1) - 10) / 5) ** 2
            )
            * np.clip((p[:, 0] - 34) / 9, 0, 1)
        )
        if m == "Skin":
            skin.append(part)
        if m == "Eye" and len(p) > 160:
            eyes.append(part)
    parts[:] = skin
    cast("Brow", voxel=0.245, smooth=5)
    parts[:] = eyes
    cast("Sight", glass)


def landmarks():
    # Plain masses mark the future edge of armour. No plates or trim yet.
    def horizontal(name, profile):
        angle = np.linspace(0, 2 * pi, 57)
        rows = [
            np.stack(
                [x + rx * np.cos(angle), ry * np.sin(angle), z + np.zeros_like(angle)],
                -1,
            )
            for x, z, rx, ry in profile
        ]
        w.grid(name, "Hide", np.array(rows))
        cast(name, gear, voxel=0.43, smooth=3)

    horizontal(
        "Belt",
        [
            (-9, 71, 21.5, 26.8),
            (-9, 72, 22.26, 27),
            (-8, 77, 22, 25.89),
            (-7, 80, 21.69, 25.01),
        ],
    )
    horizontal(
        "Hem",
        [
            (-10, 52, 16, 24),
            (-10, 57, 20.78, 26),
            (-10, 69, 21.5, 27.28),
            (-10, 74, 20.5, 26.62),
        ],
    )
    sweep = []
    for z, r, x in [
        (73, 10, 8),
        (71, 10, 10),
        (65, 10.1, 13),
        (56, 10.4, 16),
        (48, 10.5, 19),
        (44, 9, 20),
    ]:
        sweep.append((x, 0, z, 2.6, r))
    arc(sweep)
    cast("Apron", gear, voxel=0.46)
    # The bulk of the haunch guards and the two shoulder mantles is part of the silhouette.
    for s in (-1, 1):
        a = np.array([13, 30, 109]) if s > 0 else np.array([4, -29, 117])
        rows = []
        for t in np.linspace(0.035, 1.39, 14):
            angle = np.linspace(0, 2 * pi, 41)
            row = np.stack(
                [
                    15.7 * sin(t) * np.cos(angle),
                    15.82 * sin(t) * np.sin(angle),
                    14.84 * cos(t) + 2 * np.cos(angle) * sin(t),
                ],
                axis=-1,
            )
            row[:, 2] -= s * row[:, 1] * 0.16
            rows.append(row + a)
        rows.extend([(row - a) * 0.913 + a for row in rows[::-1]])
        w.grid("shoulder", "Plate", np.array(rows))
        cast("Mantle", gear, voxel=0.4, smooth=2)
        hip = np.array([-10, 14 * s, 63])
        knee = np.array([15 if s < 0 else 5, s * 26, 41])
        d = unit(knee - hip)
        arc(
            [
                (*(hip + d * t + [0.9, 0, 1.3]), r, r * 0.98)
                for t, r in [(-3, 14.6), (1, 16.9), (8, 17.6), (15, 17.31), (17, 16.75)]
            ]
        )
        cast("Haunch", gear, voxel=0.52, smooth=3)


if __name__ == "__main__":
    torso()
    skull()
    landmarks()
    scene.render.filepath = "//"
    for screen in bpy.data.screens:
        for area in screen.areas:
            s = area.spaces.active
            if area.type == "FILE_BROWSER" and s.params:
                s.params.directory = b"/" * 1023
                s.params.directory = b"//"
            if area.type == "VIEW_3D":
                s.overlay.show_overlays = False
                s.region_3d.view_distance = 238
                s.region_3d.view_location = (14, 0, 68)
                s.region_3d.view_rotation = Vector((-1, 0.19, -0.08)).to_track_quat(
                    "-Z", "Y"
                )
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.object.select_all(action="DESELECT")
    bpy.ops.wm.save_as_mainfile(
        filepath=str(out / "ShepherdForm.blend"),
        compress=True,
        copy=True,
        relative_remap=False,
    )
    bk.studio(
        (650, 730) if fast else (1040, 1150),
        5 if fast else 14,
        (0.77, 0.724, 0.677),
        True,
        sun=0,
        strength=0.5,
    )
    scene.cycles.device = "CPU"
    scene.cycles.max_bounces = 3
    for pos, power, width, height in [
        ((128, -128, 230), 561000, 125, 94),
        ((-104, 130, 178), 351000, 101, 93),
        ((109, 140, 126), 115000, 56, 110),
    ]:
        area = bpy.data.lights.new("Softbox", "AREA")
        area.shape = "RECTANGLE"
        area.energy = power
        area.size = width
        area.size_y = height
        ob = bpy.data.objects.new("Box", area)
        scene.collection.objects.link(ob)
        ob.location = pos
        ob.rotation_euler = (
            (Vector((14, 0, 74)) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
        )
    for label, center, dir in [
        ("front", [6, 1, 68], [1, 0, 0.077]),
        ("side", [27, 0, 68], [0, 1, 0.035]),
        ("oblique", [12, 6, 68], [1, -0.19, 0.13]),
    ]:
        bk.camera(np.array(center) + np.array(dir) * 400, center, 50, 162)
        bk.shot(out / (label + ".png"))
