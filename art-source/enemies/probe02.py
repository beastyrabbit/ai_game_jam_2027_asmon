"""Upper body of the single-shot marksman. Use the same skull, scales and skin stock."""

import sys
from pathlib import Path
import numpy as np, bpy

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
import stance as st, workshop as w, anatomy02 as frog, hide02 as hide, armour02 as shell, rifle02, blkit as bk
from workshop import A, X, Y, Z, parts, unit
from mathutils import Vector

out = st.out
hide.prepare()


def palm(s):
    if s > 0:
        c = A([68, -22, 85])
        st.mass(c, [9.36, 6.11, 4.52], 0.86)
        for i in [-1, 0, 1]:
            x = c[0] + 4.89 * i
            st.arc(
                [
                    (x, -20, 85, 2.52),
                    (x, -25, 85, 2.73),
                    (x, -29.22, 87, 2.56),
                    (x, -30, 91, 2.12),
                    (x, -29.51, 94.25, 2.15),
                ],
                X,
            )
            st.mass([x, -29.69, 90], [2.5, 2.35, 2.86])
            st.mass([x, -29.21, 94.23], [2.27, 2.54, 2.85])
        st.arc(
            [
                (60, -19, 84, 3.54),
                (61, -16, 88, 2.83),
                (64, -17.4, 92.6, 2.51),
                (68, -18.54, 93, 2.13),
            ],
            Y,
        )
    else:
        c = A([40, -30, 82])
        st.mass(c, [6.14, 4.67, 7.53], 0.76)
        for i in range(3):
            z = 75.97 + i * 5.35
            x = 47.78 if i != 2 else 50.96
            st.arc(
                [
                    (41, -30, z, 2.79),
                    (47, -30, z, 2.63),
                    (x, -28, z, 2.36),
                    (x + 0.76, -24, z, 2.26),
                    (x, -21, z + 0.52, 2.41),
                ],
                Z,
            )
            st.mass([47, -30, z], [3.56, 3.09, 2.37])
            st.mass([x, -21, z], [2.49, 2.91, 2.67])
        st.arc(
            [
                (37, -30, 86, 3.2),
                (38, -23, 84, 3.08),
                (39, -19, 85.34, 2.67),
                (43, -19, 84, 2.41),
            ],
            Z,
        )


def arm(s):
    a, b, c = A(
        [[11, 26, 106], [40, 20, 78], [64, -14, 83]]
        if s > 0
        else [[5, -25, 112], [17, -43, 84], [36, -32, 82]]
    )
    d = unit(c - b)
    st.mass(a, [11.3, 11.67, 12.15])
    st.mass(b, [8.41, 9.33, 9.42])
    st.muscle(a - Z, b, 10.22, 9.52, X)
    st.muscle(a + s * Y * 4, b + s * Y * 4, 7.41, 7.97, X)
    st.arc(
        [
            (*b, 8.64),
            (*(b + 6 * d), 10.18),
            (*(c - 6 * d), 7.55),
            (*c, 6.62),
            (*(c + 6 * d), 5.41),
        ],
        Z,
    )
    palm(s)
    return b, c


def shoulder(s):
    start = len(parts)
    shell.pauldron(s)
    c = A([13, 30, 109]) if s > 0 else A([4, -29, 117])
    for k, m, p, f, uv, col in parts[start:]:
        p[:] = (p - c) * [0.82, 0.79, 0.64] + c + [0, -s * 4, -3]
        if m == "Plate":
            col[:] *= [0.59, 0.67, 0.68]
        if m == "Copper":
            col[:] *= [0.49, 0.62, 0.56]


def torso(full=False):
    if full:
        st.mass([-7, 0, 66], [17.71, 21.5, 13.3])
        st.mass([0, 0, 84], [18.6, 20.13, 18.3])
        for s in (-1, 1):
            st.leg(s, boots=True)

    st.mass([4, 0, 101], [22, 25, 24])
    st.mass([14, 0, 111], [19.63, 22, 13.3])
    joints = {s: arm(s) for s in (-1, 1)}
    body = st.cast("Scout", voxel=0.34, smooth=5)
    frog.finish_skin(body, out, 11250 if full else 12800, False, seat=False)
    head = frog.face()
    frog.finish_skin(head, out, 5900 if full else 7250, True)
    frog.features(head)
    for s, tag in [(1, "r"), (-1, "l")]:
        shoulder(s)
        a, b = joints[s]
        d = unit(b - a)
        if s > 0:
            shell.sleeve("wrist_" + tag, a + d * 8, b - d * 2.85, 10.75, 8.79, 4)
        else:
            shell.sleeve("wrist_" + tag, a + d * 4.25, b - d * 2.51, 10.71, 8.4, 3)
    start = len(parts)
    shell.jacket()
    parts[start:] = [
        p for p in parts[start:] if p[0] == "chest" and p[2][:, 2].max() > 79
    ]
    for k, m, p, f, uv, col in parts[start:]:
        p[:] *= [0.88, 0.88, 1]
        p[:, 2] -= np.maximum(0, p[:, 2] - 100) * 0.18
        if m == "Plate":
            col[:] *= [0.61, 0.71, 0.67]
    for k, m, p, f, uv, col in parts:
        if k == "head" or k.startswith("lid"):
            p[:] = (p - [31, 1, 117]) * [0.91, 0.956, 0.935] + [27, 0, 115]
    for v in head.data.vertices:
        v.co = (A(v.co) - [31, 1, 117]) * [0.91, 0.956, 0.935] + [27, 0, 115]
    head.data.update()
    if full:
        old = parts.copy()
        parts.clear()
        shell.build()
        parts[:] = old + [
            p for p in parts if p[0].startswith(("thigh_", "foot_", "shin_", "apron"))
        ]
        for k, m, p, f, uv, col in parts:
            if k.startswith(("thigh_", "foot_", "shin_", "apron")):
                if m == "Plate":
                    col[:] *= [0.62, 0.75, 0.73]
                if k == "apron":
                    p[:, 2] = 71 + (p[:, 2] - 71) * 0.81
                    p[:, 1] *= 0.83
        for sign in (-1, 1):
            shell.strap(
                "chest",
                "Hide",
                [(11, sign * 17, 72), (10, sign * 17, 76), (8, sign * 18, 81)],
                4.6,
                1.3,
                Y,
            )
        for i in range(5):
            q = A([13.5 - 0.59 * i, -9 - i * 2.7, 74.1])
            shell.rim(
                "chest",
                "Brass",
                q,
                Z,
                [(-2.87, 0.95), (1.6, 1.12), (2.6, 0.72), (3.36, 0.1)],
                8,
            )
    rifle02.rifle(full)
    ob = w.mesh("Gun", out, hide.finish)
    detail = ob.vertex_groups.new(name="barrel")
    for v in ob.data.vertices:
        detail.add(
            [v.index], 0 if v.co.x > 95 or v.co.x > 41 and v.co.z > 99 else 1, "REPLACE"
        )
    mod = ob.modifiers.new("Lighten", "DECIMATE")
    mod.ratio = (27700 if full else 24350) / bk.tris(ob)
    mod.vertex_group = detail.name
    mod.vertex_group_factor = 7
    mod.use_collapse_triangulate = True
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=mod.name)
    ob.vertex_groups.remove(ob.vertex_groups["barrel"])
    for v in ob.data.vertices:
        if v.co.z < 0.3:
            v.co.z = 0
    return body, head, ob


if __name__ == "__main__":
    objects = torso("full" in st.args)
    if "full" in st.args:
        import contact

        survey = contact.Survey(objects[2])
        survey.test(survey.raw, "Rest", 0)
        survey.report()
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(
            filepath=str(out / "Shooter02.blend"),
            compress=True,
            copy=True,
            relative_remap=False,
        )
        if "mesh-only" in st.args:
            sys.exit(0)
    print("TRIS", sum(bk.tris(o) for o in objects), flush=True)
    bk.studio(
        (1320, 640),
        6 if st.fast else 17,
        (0.77, 0.707, 0.65),
        False,
        sun=0,
        strength=0.62,
    )
    scene = st.scene
    scene.cycles.device = "CPU"
    for pos, power, size in [
        ((128, -140, 195), 556000, 74),
        ((-78, 57, 195), 398000, 89),
        ((148, 118, 101), 163000, 75),
    ]:
        area = bpy.data.lights.new("Box", "AREA")
        area.energy = power
        area.size = size
        obj = bpy.data.objects.new("Box", area)
        scene.collection.objects.link(obj)
        obj.location = pos
        obj.rotation_euler = (
            (Vector((35, 0, 99)) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
        )
    bk.camera((300, -455, 138), (54, -8, 95), 50, 174)
    bk.shot(out / "probe.png")
