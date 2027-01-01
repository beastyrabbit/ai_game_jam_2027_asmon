"""Drifting fan seed. Seven bones shared by three levels."""

folder = out / "Luft"
from math import exp


def canopy(l):
    s = Shape(l)
    for i in range(9):
        a = tau * i / 9
        d = ray(a)
        side = Z.cross(d)
        length = (1.68, 1.42, 1.05, 1.29, 1.57, 1.72, 1.28, 1.07, 1.39)[i]

        def surface(t, u):
            w = 0.392 * t * (1 - 0.64 * t**7)
            h = (
                0.53 * sin(t * 2.7)
                + 0.19 * t * cos(2 * a + 0.4)
                - 0.19 * t * u * u
                + 0.09 * t * u
            )
            return (
                d * (t - 0.055 * t * u * u) + side * (u * w + 0.105 * t * t)
            ) * length + Z * (h + 0.16 * t**8)

        ts = grid((10, 6, 3)[l])
        rows = [
            [
                s.point(surface(t, u), 1, u * 0.48 + 0.5, t, t)
                for u in [2 * x - 1 for x in grid((6, 4, 2)[l])]
            ]
            for t in [0.008 + 0.992 * t for t in ts]
        ]
        s.strip(rows)
        if l != 2:
            s.tube(
                [surface(t, 0) + Z * 0.004 for t in ts],
                [0.039 * (1 - 0.95 * t) for t in ts],
                (5, 3)[l],
                1,
            )
        if l == 0:
            for j in (-1, 1):
                for b in (0.23, 0.49, 0.69):
                    s.tube(
                        [surface(b + t * 0.22, t * j) for t in grid(3)],
                        [0.009, 0.008, 0.006, 0.003],
                        3,
                        1,
                    )
    for i in range(5):
        d = ray(tau * i / 5)
        s.tube(
            [
                Z * 0.13,
                d * 0.19 + Z * 0.46,
                d * 0.12 + Z * 0.69,
                d * 0.034 + Z * (0.79 + 0.1 * sin(i)),
            ],
            [0.046, 0.029, 0.015, 0.007],
            (5, 4, 3)[l],
            4,
        )
    s.tube(
        [Z * z for z in (-0.33, -0.18, 0.05, 0.22, 0.52)],
        [0.036, 0.15, 0.23, 0.105, 0.018],
        (12, 7, 5)[l],
        1,
    )
    for i in range((13, 9, 6)[l]):
        a = tau * i / 13
        length = 1.28 + 1.12 * (0.5 + 0.5 * cos(i * 2.53))

        def point(t, u):
            c = ray(a + t * 1.35) * (
                0.14 + 0.24 * sin(t * 4.4 + i * 0.75) * sin(t * pi) + 0.31 * t
            )
            width = (0.033 + 0.069 * sin(pi * t) ** 0.66) * (1 - t**4) + 0.003
            return (
                c
                + V(
                    (
                        -0.37 * t * t + 0.13 * sin(t * 5 + i) * t,
                        0.15 * t * sin(i),
                        -0.11 - length * t,
                    )
                )
                + ray(a + t * 4) * width * u
            )

        s.strip(
            [
                [
                    s.point(point(t, u), 1 if i % 3 else 4, (u + 1) * 0.5, t, t)
                    for u in ((-1, 0, 1) if l == 0 else (-1, 1))
                ]
                for t in grid((18, 10, 5)[l])
            ]
        )
    s.wind = [
        (w, g, 0.25 if p.z > 0 else 0.11, a)
        for p, (w, g, _, a) in zip(s.points, s.wind)
    ]
    return s


arm = bpy.data.armatures.new("Seed")
rig = link("Drift", arm)
bpy.context.view_layer.objects.active = rig
rig.select_set(True)
bpy.ops.object.mode_set(mode="EDIT")


def bone(name, start, end, parent=None):
    b = arm.edit_bones.new(name)
    b.head = start
    b.tail = end
    if parent:
        b.parent = arm.edit_bones[parent]


bone("Root", (0, 0, 0), (0, 0, 22))
for sign, name in [(-1, "Left"), (1, "Right")]:
    bone(name, (0, 0, 0), (sign * 132, 0, 0), "Root")
for j in range(4):
    bone(
        "Tail" + str(j),
        (0, 0, -12 - 60 * j),
        (0, 0, -72 - 60 * j),
        "Tail" + str(j - 1) if j else "Root",
    )
bpy.ops.object.mode_set(mode="OBJECT")
stats = {}
levels = []
for l in range(3):
    s = canopy(l)
    name = "SK_Schwebesaat_LOD" + str(l)
    ob = s.mesh(name, 100)
    levels.append(ob)
    ob.parent = rig
    ob.modifiers.new("Drift", "ARMATURE").object = rig
    groups = {b.name: ob.vertex_groups.new(name=b.name) for b in arm.bones}
    for i, p in enumerate(s.points):
        if p.z < -0.12:
            f = min(4, (-p.z - 0.12) / 0.6 + 0.5)
            j = int(f)
            a = "Root" if not j else "Tail" + str(j - 1)
            b = "Tail" + str(min(3, j))
            w = f - j
        else:
            a = "Root"
            b = "Left" if p.x < 0 else "Right"
            w = min(1, abs(p.x) * 1.69)
        for key, v in [(a, 1 - w), (b, w)]:
            if v:
                groups[key].add([i], v, "REPLACE")
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    rig.select_set(True)
    dest = folder / (name + ".fbx")
    bpy.ops.export_scene.fbx(
        filepath=str(dest),
        use_selection=True,
        object_types={"MESH", "ARMATURE"},
        axis_forward="Y",
        axis_up="Z",
        apply_scale_options="FBX_SCALE_UNITS",
        add_leaf_bones=False,
        bake_anim=False,
        use_metadata=False,
        use_triangles=True,
        colors_type="LINEAR",
        path_mode="STRIP",
    )
    stats[name] = dict(
        bytes=dest.stat().st_size,
        triangles=tris(s),
        bones=7,
        height_cm=round(ob.dimensions.z, 2),
    )
    if l:
        ob.hide_render = True
        ob.hide_set(True)
write(docs / "Saat.json", stats)
material()
scene.render.fps = 24
scene.frame_start = 1
scene.frame_end = 240
for i in range(3):
    root = rig if not i else link("Swarm", arm)
    if i:
        copy = levels[0].copy()
        scene.collection.objects.link(copy)
        copy.parent = root
        copy.modifiers[0].object = root
        root.scale = (0.78, 0.78, 0.78)
        bpy.context.view_layer.update()
    for frame in [*range(1, 241, 3), 240]:
        t = (frame - 1) / 24
        near = exp(-(((t - 5 - 0.3 * i) / 1.07) ** 2))
        pulse = t * 2.68 + i * 2.1
        root.location = (
            -287 + 57 * t + (-375 if i == 1 else 390 if i else 0) + near * 118,
            (580, 1190, 1580)[i] + 65 * sin(0.73 * t + i) + near * 145,
            (76, 158, 238)[i] + 23 * sin(1.13 * t + i) + near * 62,
        )
        root.rotation_euler = (
            0.11 * sin(pulse * 0.47),
            0.12 * cos(t + i) - 0.31 * near,
            0.3 * sin(0.82 * t + i) + 0.61 * near,
        )
        for prop in ("location", "rotation_euler"):
            root.keyframe_insert(prop, frame=frame)
        for pb in root.pose.bones:
            pb.rotation_mode = "XYZ"
            if pb.name in ("Left", "Right"):
                pb.rotation_euler.x = 0.21 * sin(pulse) - 0.07 + 0.12 * near
            elif pb.name.startswith("Tail"):
                j = int(pb.name[-1])
                pb.rotation_euler.z = (
                    0.19 * sin(pulse * 0.71 - j * 0.84)
                    + 0.29 * exp(-(((t - 5 - 0.25 * j) / 0.69) ** 2))
                    + (0.21 if j == 0 else 0.018)
                )
                pb.rotation_euler.x = 0.11 * cos(pulse * 0.59 - j * 0.64)
            else:
                continue
            pb.keyframe_insert("rotation_euler", frame=frame)
scene.frame_set(100)
save_scene("Schwebesaat.blend", (0, 800, 0), 1650)
