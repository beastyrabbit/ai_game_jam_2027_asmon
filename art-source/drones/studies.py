"""Orthographic shape studies, in centimetres. Run in Blender, see the board notes."""

import json
import sys
from math import cos, pi, radians, sin
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix
from mathutils import Vector as V

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE.parent / "drone"))
import forms_drone as geo
from forms_drone import B, C, L, P, R, S, block, link, loft, pin, rod, turn

OUT = Path(sys.argv[sys.argv.index("--") + 1])
OUT.mkdir(parents=True, exist_ok=True)
quick = "quick" in sys.argv
sides = (-1, 1)
fans = []
# ID, name, maximum extent, number of lift fans, view azimuth and elevation
models = [
    (1, "Mote", 24, 4, 36, 34),
    (2, "Telltale", 76, 3, 54, 43),
    (14, "Gleaner", 108, 4, 36, 22),
    (7, "Sextant", 134, 6, 40, 42),
    (9, "Longhand", 240, 4, 65, 33),
    (12, "Watchbill", 176, 8, 58, 25),
    (25, "Broadside", 430, 8, 29, 33),
    (23, "Loom", 308, 12, 59, 47),
    (15, "Towline", 360, 6, 53, 19),
    (10, "Skim", 320, 0, 29, 42),
]


def fan(x, y, z, r, tip=0.71):
    c = V((x, y, z))
    for other, radius in fans:
        assert (other - c).length > r + radius
    fans.append((c, r))

    def ring(mat, profile, a, b, steps):
        turn(
            mat,
            c,
            [(u * r, v * r) for u, v in profile],
            n=steps,
            arc=(a + 0.004, b - 0.004),
        )

    ring(S, [(0.79, -0.245), (0.94, -0.245), (0.95, 0.12), (0.79, 0.18)], 0, 2 * pi, 32)
    for h in (0, pi):
        for a, b, mat, n in [(-0.14, 0.14, P, 2), (0.14, pi - 0.14, C, 16)]:
            ring(
                mat,
                [
                    (0.79, 0.16),
                    (0.82, 0.22),
                    (0.94, 0.21),
                    (1, 0.12),
                    (1, -0.11),
                    (0.95, -0.2),
                    (0.93, -0.2),
                    (0.93, 0.13),
                ],
                a + h,
                b + h,
                n,
            )
    for a in range(3):
        t = a * 2 * pi / 3
        start = c - V((0, 0, 0.2 * r))
        rod(
            S,
            start,
            start + V((0.81 * r * cos(t), 0.81 * r * sin(t), 0)),
            0.09 * r,
            0.07 * r,
        )
    pin(S, c - V((0, 0, 0.19 * r)), 0.195 * r, 0.2 * r)
    link(f"fan_{len(fans):02d}", tuple(c))
    pin(R, c, 0.205 * r, 0.23 * r)
    pin(B, c + V((0, 0, 0.135 * r)), 0.16 * r, 0.05 * r)
    pin(S, c + V((0, 0, 0.17 * r)), 0.1 * r, 0.04 * r)
    for j in range(4):
        t = j * pi / 2 + len(fans) * 0.55
        rot = Matrix.Rotation(t, 3, "Z")
        loft(
            S,
            [
                [
                    c + rot @ V((r * u, r * (v + sign * w), r * (sign * 0.035 + dh)))
                    for sign, dh in [(-1, -0.018), (1, -0.018), (1, 0.018), (-1, 0.018)]
                ]
                for u, v, w in [
                    (0.18, 0, 0.065),
                    (0.46, 0.02, 0.133),
                    (tip, -0.07, 0.08),
                ]
            ],
        )
    link("chassis", None)


def pod(x, z, length, width, height, mat=C):
    # Tapered hull, narrow red paint stripes baked into the upper shell.
    profile = [
        (-0.5, 0.57, -0.09),
        (-0.38, 0.9, 0),
        (-0.15, 1, 0.04),
        (0.24, 0.96, 0.04),
        (0.45, 0.76, 0),
        (0.5, 0.57, -0.065),
    ]
    cross = [
        (-0.5, -0.17),
        (-0.5, 0.19),
        (-0.4, 0.4),
        (-0.26, 0.47),
        (-0.14, 0.5),
        (0.14, 0.5),
        (0.26, 0.47),
        (0.4, 0.4),
        (0.5, 0.19),
        (0.5, -0.17),
        (0.35, -0.43),
        (-0.35, -0.43),
    ]
    loft(
        mat,
        [
            [
                (x + length * t, width * w * u, z + height * (v * w + dz))
                for u, v in cross
            ]
            for t, w, dz in profile
        ],
    )
    for side in sides:
        loft(
            P,
            [
                [
                    (
                        x + length * t,
                        side * u * width * w,
                        z + height * (v * w + dz) + h,
                    )
                    for u, v, h in [
                        (0.14, 0.5, 0),
                        (0.26, 0.47, 0),
                        (0.26, 0.47, 0.23),
                        (0.14, 0.5, 0.23),
                    ]
                ]
                for t, w, dz in profile
            ],
        )
    nose = x + length * 0.5
    block(
        R,
        (nose, 0, z - height * 0.065),
        (width * 0.12, width * 0.56, height * 0.44),
        width * 0.05,
    )
    for side in sides:
        ctr = V((nose + width * 0.067, side * width * 0.134, z - height * 0.065))
        rad = min(height * 0.145, width * 0.093)
        pin(B, ctr, rad, 1.3, "X")
        pin(L, ctr + V((0.76, 0, 0)), rad * 0.71, 0.26, "X")


def row(xs, y, z, r, root, tip=0.71):
    for x in xs:
        for sign in sides:
            fan(x, sign * y, z, r, tip)
            rod(
                S,
                (x, sign * root, z - 0.7),
                (x, sign * (y - r * 0.92), z - 0.7),
                r * 0.44,
                r * 0.24,
                0.44,
            )


def skids(dx, y, z, h):
    for side in sides:
        rod(S, (-dx, side * y, z - h), (dx, side * y, z - h), 1.85, 1.6, 0.35)
        for end in sides:
            rod(
                S,
                (end * 0.56 * dx, side * 0.66 * y, z),
                (end * 0.8 * dx, side * y, z - h),
                1.65,
                1.5,
                0.23,
            )


def crate(x, z, l, w, h):
    block(S, (x, 0, z), (l, w, h), 1.6)
    for i in (-1, 0, 1):
        block("Ochre", (x + i * l * 0.311, 0, z), (l * 0.294, w + 1, h - 2), 0.9)
    for end in sides:
        block(C, (x + end * l * 0.51, 0, z), (l * 0.065, w * 0.93, h * 0.72), 0.7)
        for side in sides:
            block(
                B,
                (x + end * l * 0.4, side * w * 0.5, z),
                (l * 0.063, 1.8, h + 0.3),
                0.2,
            )


def weapon(x, y, z, length, r):
    block(S, (x - 4, y, z), (14, 6 * r, 5 * r), 1.1)
    block(C, (x - 3, y, z + 0.9 * r), (12, 6.35 * r, 2.4 * r), 0.7)
    pin(R, (x + length * 0.5, y, z), r, length, "X")
    for u in (0.29, 0.4, 0.51):
        pin(B, (x + u * length, y, z), r * 1.29, length * 0.04, "X")
    pin(S, (x + length, y, z), 1.45 * r, length * 0.23, "X")
    pin(R, (x + length * 1.115, y, z), 1.1 * r, 0.24, "X")


def shape(name):
    if name == "Mote":
        row([-10, 10], 16, 3, 9, 5, tip=0.64)
        pod(0, 3, 24, 17, 17)
        skids(8, 7, -1, 6)
        for s in sides:
            rod(S, (-4, 4 * s, 10), (-9, 6 * s, 16), 0.7, 0.7)
            pin(L, (-9, 6 * s, 16), 0.9, 1.5)
    elif name == "Telltale":
        for x, y in [(10, 24), (10, -24), (-29, 0)]:
            fan(x, y, 0, 13)
            d = V((x, y, 0)).normalized()
            rod(S, (0, 0, -1), V((x, y, -1)) - 12 * d, 6, 3, 0.6)
        pod(3, 0, 29, 15, 12)
        for s in sides:
            rod(B, (10, 4 * s, -4), (32, 5 * s, -9), 1.5, 1.5)
            pin(S, (32, 5 * s, -9), 1.4, 4)
        skids(9, 8, -2, 6)
    elif name == "Gleaner":
        row([-14, 14], 26, 5, 12, 8)
        pod(0, 5, 40, 25, 15)
        crate(-4, -7, 26, 21, 14)
        for s in sides:
            for a, b, mat in [
                ((13, 8 * s, 0), (23, 14 * s, -10), C),
                ((23, 14 * s, -10), (21, 11 * s, -22), S),
                ((21, 11 * s, -22), (18, 4 * s, -24), B),
            ]:
                rod(mat, a, b, 4, 3.8, 0.55)
            pin(B, (23, 14 * s, -10), 3.1, 5, "Y")
        skids(15, 15, -9, 17)
    elif name == "Sextant":
        for i in range(6):
            t = (i + 0.5) * pi / 3
            d = V((cos(t), sin(t), 0))
            fan(*(d * 29), 11)
            rod(S, d * 8, d * 19, 5, 3, 0.45)
        pin(S, (0, 0, -1), 14, 9, n=24)
        pin(C, (0, 0, 2), 15, 5, n=24, lip=1.2)
        pin(P, (0, 0, 0), 15.08, 1.5, n=24)
        pin(B, (0, 0, 6), 4, 4)
        turn(C, (0, 0, 7), [(3, 0), (12, 4), (13, 6), (11, 6), (2, 2)], n=32)
        pin(S, (0, 0, 12), 0.9, 7)
        pin(L, (0, 0, 16), 1.5, 2)
        for s in sides:
            pin(L, (14, 3 * s, 1), 1.25, 2, "X")
        skids(11, 10, -4, 6)
    elif name == "Longhand":
        block(S, (0, 0, 0), (100, 7, 5), 0.8)
        row([-47, 47], 16, 1, 9, 3)
        for i in range(4):
            block(C, (-36 + 18 * i, 0, 2), (17.3, 8, 4), 0.6)
        for s in sides:
            block(B, (-10, 3.65 * s, 0), (68, 0.7, 0.9))
        pod(40, 1, 32, 12, 10)
        skids(41, 5, -1, 5)
    elif name == "Watchbill":
        block(S, (0, 0, -1), (65, 16, 6), 1)
        for x, y in [(-30, 32), (-10, 26), (10, 22), (30, 17)]:
            row([x], y, 0, 9, 7)
        pod(10, 2, 44, 19, 15)
        for side in sides:
            block(S, (-19, side * 7, 3), (30, 13, 12), 2)
            block(C, (-18, side * 8, 6), (26, 11, 8), 1.5)
            block(P, (-24, side * 8, 10), (4, 10, 0.35))
            pin(B, (-34, side * 7, 3), 4, 2, "X")
        block(B, (-17, 0, 7), (23, 3, 2), 0.4)
        block(R, (5, 0, -8), (36, 12, 9), 1.5)
        weapon(22, 0, -12, 28, 1.6)
        skids(23, 9, -3, 16)
    elif name == "Broadside":
        for s in sides:
            block(S, (0, s * 21, -1), (46, 27, 6), 1)
            for x in (-12, 12):
                for y in (30, 53):
                    fan(x, y * s, 5, 10.5)
                    rod(S, (x, 14 * s, -1), (x, y * s, 1), 5, 3, 0.4)
            block(C, (0, s * 16, 4), (49, 6, 10), 1)
            block(S, (-4, s * 16, 10), (35, 5, 4), 0.6)
            block(P, (6, s * 16, 12), (5, 5, 0.3))
            block(C, (0, s * 16, -6), (46, 6, 9), 1.3)
            weapon(22, s * 8, -11, 28, 2.35)
        pod(0, 6, 53, 31, 21)
        block(S, (0, 0, -5), (44, 27, 12), 2)
        skids(22, 19, -7, 13)
    elif name == "Loom":
        for side in sides:
            block(S, (0, side * 14, 0), (91, 6, 5), 0.8)
            for j in range(3):
                block(C, (-30 + 30 * j, side * 14, 2), (29, 6, 4), 0.7)
        row([-40, -24, -8, 8, 24, 40], 25, 0, 7.3, 15)
        for x in [-40, 40]:
            block(S, (x, 0, -1), (8, 29, 4), 0.7)
            pin(B, (x, 0, -4), 3.6, 26, "Y")
        pod(39, 2, 21, 17, 11)
        skids(39, 20, -2, 7)
    elif name == "Towline":
        row([-29, 0, 29], 31, 12, 13, 7)
        pod(0, 13, 69, 24, 16)
        for x in (-22, 22):
            block(S, (x, 0, 7), (8, 34, 6), 1)
            for s in sides:
                rod(B, (x, s * 14, 5), (x * 0.8, s * 10, -13), 1.5, 1.5)
                rod(S, (x, s * 16, 6), (x * 1.23, s * 21, -38), 2.6, 2.6)
                block(C, (x * 1.23, s * 21, -38), (13, 5, 4), 0.7)
        crate(0, -24, 44, 24, 24)
    elif name == "Skim":
        pod(4, 0, 83, 15, 13)
        for s in sides:

            def airfoil(x, y, z, w, s=s):
                return [
                    (x + u * w, s * y, z + v * w)
                    for u, v in [
                        (-0.55, 0),
                        (0.1, -0.05),
                        (0.48, -0.03),
                        (0.5, 0.03),
                        (0.29, 0.089),
                        (-0.1, 0.07),
                    ]
                ]

            for a, b, mat in [(6, 44, C), (44, 50, P), (50, 66, C)]:
                loft(
                    mat,
                    [
                        airfoil(18 - y * 0.59, y, y * 0.055, 40 - y * 0.41)
                        for y in (a, b)
                    ],
                )
            block(S, (-17, s * 15, 1), (57, 4, 4), 0.8)
            loft(
                C,
                [
                    [
                        (-42 + u * w, s * 15 + v, z)
                        for u, v in [(-0.5, -1), (0.5, -1), (0.5, 1), (-0.5, 1)]
                    ]
                    for z, w in [(2, 14), (16, 6)]
                ],
            )
            pin(S, (-16, s * 15, 1), 4.8, 14, "X")
            pin(B, (-23, s * 15, 1), 3.5, 1, "X")
        block(C, (-42, 0, 3), (8, 34, 2), 0.55)


def material(name, color, metallic):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    shader = m.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*color, 1)
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Roughness"].default_value = 0.47
    if name == L:
        shader.inputs["Emission Color"].default_value = (1, 0.38, 0.034, 1)
        shader.inputs["Emission Strength"].default_value = 4
    return m


def studio():
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 3 if quick else 10
    scene.cycles.max_bounces = 3
    scene.cycles.use_denoising = True
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 4
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.resolution_percentage = 100
    scene.world = bpy.data.worlds.new("Sky")
    scene.world.color = (0.42, 0.47, 0.56)
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    for pos, power, tint in [
        ((3, 1, 6), 4.3, (1, 0.85, 0.66)),
        ((-2, -4, 3), 5, (0.63, 0.8, 1)),
        ((1, 5, 0), 1.25, (1, 0.81, 0.65)),
    ]:
        light = bpy.data.lights.new("Soft sun", "SUN")
        light.energy = power
        light.angle = 0.44
        light.color = tint
        ob = bpy.data.objects.new("Light", light)
        scene.collection.objects.link(ob)
        ob.rotation_euler = V(pos).to_track_quat("Z", "Y").to_euler()
    data = bpy.data.cameras.new("Study")
    data.type = "ORTHO"
    data.clip_end = 5000
    camera = bpy.data.objects.new("Camera", data)
    scene.collection.objects.link(camera)
    scene.camera = camera
    return scene


def shot(scene, points, az, el, name, width, height, samples):
    cam = scene.camera
    a, e = radians(az), radians(el)
    direction = V((cos(a) * cos(e), sin(a) * cos(e), sin(e)))
    q = direction.to_track_quat("Z", "Y")
    cam.rotation_euler = q.to_euler()
    projected = points @ np.array(q.to_matrix())
    bounds = np.ptp(projected, axis=0)
    cam.location = (
        q @ V((projected.min(axis=0) + projected.max(axis=0)) * 0.5) + direction * 1200
    )
    cam.data.ortho_scale = (
        max(bounds[0] / width, bounds[1] / height) * max(width, height) * 1.055
    )
    scene.render.resolution_x = width
    scene.render.resolution_y = height
    scene.cycles.samples = samples
    scene.render.filepath = str(OUT / (name + ".png"))
    bpy.ops.render.render(write_still=True)
    return cam.data.ortho_scale / max(width, height)


def assemble(name, extent):
    raw = np.array([v for _, _, vs, _ in geo.pieces for v in vs])
    factor = extent / max(np.ptp(raw, axis=0))
    for i, (center, r) in enumerate(fans, 1):
        # The shroud has 32 straight inside edges. Measure the full blade sweep.
        radius = max(
            (V(v) - center).xy.length
            for owner, _, vs, _ in geo.pieces
            if owner == f"fan_{i:02d}"
            for v in vs
        )
        assert (0.79 * r * cos(pi / 32) - radius) * factor >= max(
            0.5, 0.03 * radius * factor
        ), name
    floor = raw[:, 2].min()
    points = (raw - [0, 0, floor]) * factor
    for part in dict.fromkeys(p[0] for p in geo.pieces):
        origin = V(geo.hinges[part][0] if part != "chassis" else (0, 0, floor))
        vertices, faces, indices = [], [], []
        for owner, mat, vs, fs in geo.pieces:
            if owner != part:
                continue
            faces.extend([[len(vertices) + i for i in f] for f in fs])
            vertices.extend([(V(v) - origin) * factor for v in vs])
            indices.extend([list(mats).index(mat)] * len(fs))
        mesh = bpy.data.meshes.new(part)
        mesh.from_pydata(vertices, [], faces)
        assert not mesh.validate()
        for mat in mats.values():
            mesh.materials.append(mat)
        mesh.polygons.foreach_set("material_index", indices)
        ob = bpy.data.objects.new(name + "_" + part, mesh)
        ob.location = (origin - V((0, 0, floor))) * factor
        scene.collection.objects.link(ob)
    return points


if __name__ == "__main__":
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = studio()
    mats = {
        key: material(key, col, m)
        for key, col, m in [
            (C, (0.65, 0.5, 0.31), 0.16),
            (P, (0.5, 0.052, 0.022), 0.25),
            (S, (0.095, 0.11, 0.13), 0.71),
            (R, (0.023, 0.024, 0.027), 0.15),
            (B, (0.61, 0.3, 0.065), 0.74),
            (L, (1, 0.53, 0.14), 0.25),
            ("Ochre", (0.47, 0.185, 0.045), 0.23),
        ]
    }
    records = {}
    for number, name, extent, count, az, el in models:
        geo.pieces.clear()
        fans.clear()
        shape(name)
        assert len(fans) == count
        points = assemble(name, extent)
        shot(
            scene,
            points,
            az,
            el,
            name,
            480 if quick else 1080,
            250 if quick else 560,
            3 if quick else 12,
        )
        scale = shot(
            scene,
            points,
            90 if np.ptp(points[:, 0]) > np.ptp(points[:, 1]) else 0,
            0,
            name + "_scale",
            max(96, round(extent * 1.6)),
            max(68, round(np.ptp(points[:, 2]) * 1.6)),
            4,
        )
        records[name] = {
            "id": number,
            "cm": np.ptp(points, axis=0).round(2).tolist(),
            "rotors": count,
            "cm_per_pixel": scale,
        }
        for o in list(scene.objects):
            if o.type == "MESH":
                bpy.data.objects.remove(o, do_unlink=True)

    bpy.ops.wm.open_mainfile(filepath=str(HERE.parent / "soldiers" / "spare.blend"))
    scene = studio()
    scene.frame_set(0)
    deps = bpy.context.evaluated_depsgraph_get()
    points = np.array(
        [
            tuple(o.matrix_world @ v.co)
            for obj in scene.objects
            if obj.type == "MESH" and not obj.hide_render
            for o in [obj.evaluated_get(deps)]
            for v in o.data.vertices
        ]
    )
    scale = shot(scene, points, 24, 0, "Spare_scale", 310, 480, 5)
    records["Spare"] = {
        "cm": np.ptp(points, axis=0).round(2).tolist(),
        "cm_per_pixel": scale,
    }
    (OUT / "sizes.json").write_text(json.dumps(records, indent=2) + "\n")
