"""Static proportion study for Silk 03. Input is the revised head and forelimb study."""

from pathlib import Path
from itertools import combinations
from mathutils.bvhtree import BVHTree
import sys, json
import bpy
import numpy as np
from mathutils import Vector as V, Matrix as M

here = Path(__file__).resolve().parent
sys.path[:0] = [
    str(here),
    str(here.parents[1] / "lib"),
    str(here.parents[1] / "soldiers/helmet01"),
]
import sculpt as sc, blkit as bk, surface

out = Path(sys.argv[sys.argv.index("--") + 1])
quick = "quick" in sys.argv
bpy.ops.wm.open_mainfile(filepath=str(out / "Silk03.blend"))
scene = bpy.context.scene
scene.frame_set(0)
mats = [bpy.data.materials["M_Silk_" + row[0]] for row in surface.stocks]
# Keep the animated head in its own file. This composition uses the neutral bind pose.
head = bpy.data.objects["SK_Silk_Head"]
blade = bpy.data.objects["SK_Silk_Claw"]
for ob in [head, blade]:
    ob.parent = None
    ob.modifiers.clear()
    ob.vertex_groups.clear()
bpy.data.objects.remove(bpy.data.objects["Armature"], do_unlink=True)
head.name = "Face"
blade.name = "Scythe_L"
head.data.transform(M.Translation((144, 0, 0)))
shoulder = V((-49, 115, 454))
other = blade.copy()
other.data = blade.data.copy()
scene.collection.objects.link(other)
other.name = "Scythe_R"
# The nearer claw is folded down, the opposite claw beginning to rise.
for arm, yaw, lift in [(blade, -0.75, -0.11), (other, -0.67, 0.21)]:
    arm.data.transform(
        M.Translation(shoulder + V((88, 0, 0)))
        @ M.Rotation(yaw, 4, "Z")
        @ M.Rotation(lift, 4, "X")
        @ M.Translation(-shoulder)
    )
other.data.transform(M.Diagonal((1, -1, 1, 1)))
other.data.flip_normals()
sc.module = "Study"
shell, cuticle, flex, light, resin = sc.ivory, sc.horn, sc.skin, sc.amber, sc.resin


def oval(key, mat, c, r):
    sc.oval(key, mat, c, r, 0.027)


def band(key, mat, rows, axis=(0, 0, 1), n=18, m=20):
    sc.sweep(
        key, mat, rows, normal=axis, n=n, m=m, flute=0.057 if mat == shell else 0.023
    )


# The teardrop is deliberately lower at the rear. Its dimensions determine the
# arcs of the ribs, egg pockets and sling rather than scaling a finished shell.
center = np.array([-914, 0, 362])
radii = np.array([694, 378, 314])


def sack(t, a, offset=0):
    unit = np.array([np.sin(t), np.cos(t) * np.sin(a), np.cos(t) * np.cos(a)])
    p = center + unit * (radii + offset)
    p[2] += 21 * np.sin(t) ** 2
    return p


# Longitudinal centres of the three rear pairs of legs.
sockets = [-370, -849, -1378]


def egg_mass():
    leg_points = np.concatenate(
        [p.reshape(-1, 3) for _, key, _, p, _ in sc.panels if key.startswith("Leg_")]
    )
    leg_points[:, 2] = 38 + (leg_points[:, 2] - 38) / 0.78
    band(
        "Thorax",
        cuticle,
        [
            (-636, 0, 339, 110, 93),
            (-434, 0, 333, 109, 91),
            (-282, 0, 352, 102, 93),
            (-137, 0, 404, 112, 90),
            (-22, 0, 439, 138, 86),
            (51, 0, 448, 125, 72),
            (121, 0, 439, 45, 36),
        ],
        n=34,
        m=32,
    )
    for i in range(5):
        x = 49 - i * 86
        z = 542 - 26 * i
        band(
            "Thorax",
            shell,
            [
                (x + 42, 0, z - 82, 64, 28),
                (x - 22, 0, z - 46, 141, 56),
                (x - 90, 0, z - 32, 121, 41),
                (x - 168, 0, z - 36, 53, 24),
                (x - 215, 0, z - 21, 1, 0.4),
            ],
        )
    band(
        "Abdomen",
        cuticle,
        [
            (
                *sack(t, 0) * [1, 0, 0] + [0, 0, 362 + 21 * np.sin(t) ** 2],
                378 * np.cos(t),
                314 * np.cos(t),
            )
            for t in np.linspace(-1.569, 1.569, 33)
        ],
        n=50,
        m=64,
    )
    band(
        "Tail",
        shell,
        [
            (-1481, 0, 400, 130, 101),
            (-1570, 0, 386, 102, 77),
            (-1646, 0, 361, 65, 56),
            (-1721, 0, 327, 0.2, 0.3),
        ],
    )
    rng = np.random.default_rng(108)
    for sign in (-1, 1):
        for j in range(4):
            for i, t in enumerate(np.linspace(-0.97, 0.94, 10 - j % 2)):
                a = sign * (0.915 + j * 0.46 + 0.095 * np.sin(i * 3 + j))
                t += rng.uniform(-0.041, 0.041)
                p = sack(t, a, -13)
                r = rng.uniform(43, 69) * (1 - 0.23 * abs(t))
                radii_egg = np.array([1.14 * r, r, 1.18 * r])
                if np.any(
                    np.sum(((leg_points - p) / (radii_egg + 9)) ** 2, axis=1) < 1
                ):
                    continue
                oval("Eggs", resin, p, radii_egg)
        for j, t in enumerate(np.linspace(-1.26, 1.18, 9)):
            rows = []
            for u in np.linspace(0, 1, 13):
                a = sign * (0.14 + 2.55 * u)
                q = t + 0.106 * np.sin(6 * u + j * 0.4)
                p = sack(q, a, -14 + 44 * np.sin(np.pi * u) ** 0.6)
                # Recess the bands under the raised joints instead of passing over a leg.
                for root in sockets:
                    factor = np.exp(
                        -(((p[0] - root) / 116) ** 4) - ((p[2] - 372) / 170) ** 4
                    )
                    p[1] -= sign * 94 * factor
                rows.append(
                    (*p, 3 + 19 * np.sin(np.pi * u) ** 0.7, 4 + 12 * np.sin(np.pi * u))
                )
            band("Ribs", cuticle, rows, (1, 0, 0), 24, 14)
            # Pale chitin spines grow down over the top of each rib.
            tip = 0.87 + 0.24 * np.cos(j * 2.35)
            rows = []
            for u in np.linspace(0, 1, 11):
                p = sack(
                    t + 0.16 - 0.33 * u,
                    sign * (0.001 + tip * u),
                    12 + 30 * np.sin(np.pi * u),
                )
                rows.append((*p, 0.2 + 27 * (1 - u**1.7), 0.4 + 118 * (1 - u**2)))
            band("Ribs", shell, rows, (1, 0, 0))
        for i in range(13):
            rows = []
            for t in np.linspace(-1.31, 1.27, 61):
                a = sign * (0.57 + i * 0.138 + 0.23 * np.cos(t * 7 + i * 0.87))
                # Webbing fans out above and below each leg root.
                x = sack(t, a, 51)[0]
                for sx in sockets:
                    weight = np.exp(-(((x - sx) / (157 + 27 * np.cos(i * 6.79))) ** 4))
                    edge = (1.0 if i < 7 else 2.19) + 0.09 * np.sin(i * 9.31 + t * 7)
                    a = sign * (
                        (1 - weight) * abs(a) + weight * (edge + (i - 6) * 0.064)
                    )
                rows.append((*sack(t, a, 51 + 3 * np.cos(t * 16)), 0.95, 1.05))
            band("Silk", shell, rows, (0, 0, 1), 82, 6)
    for t in np.linspace(-1.27, 1.15, 10):
        band(
            "Crown",
            shell,
            [
                (*sack(t + 0.18, 0, 4), 45, 14),
                (*sack(t, 0, 48), 82, 36),
                (*sack(t - 0.12, 0, 56), 61, 21),
                (*sack(t - 0.25, 0, 75), 0.2, 0.1),
            ],
        )


def tube(key, mat, a, b, width, bend=0, axis=(1, 0, 0)):
    a, b = np.array(a), np.array(b)
    rows = []
    for f, k in [(0, 0.72), (0.15, 1.11), (0.45, 0.87), (0.83, 0.57), (1, 0.81)]:
        c = a * (1 - f) + f * b + np.array([bend, 0, 5]) * np.sin(np.pi * f)
        rows.append((*c, width * k, width * k * 0.82))
    band(key, mat, rows, axis, 15, 16)


def legs():
    # One row per pair. Offset the far set slightly to read all eight feet.
    mounts = [
        ((-84, 80, 407), (-8, 262, 231), (108, 346, 45)),
        ((-371, 98, 333), (-400, 391, 222), (-321, 489, 45)),
        ((-825, 349, 322), (-950, 486, 208), (-1060, 543, 45)),
        ((-1350, 234, 326), (-1488, 372, 200), (-1604, 390, 45)),
    ]
    for s, side in [(1, "L"), (-1, "R")]:
        for i, (base, knee, ankle) in enumerate(mounts):
            key = f"Leg_{i + 1}_{side}"
            a, b, c = [np.array(p) * [1, s, 1] for p in (base, knee, ankle)]
            sign = 1 if i < 2 else -1
            if s < 0:
                b[0] -= 32 * sign
                c[0] -= 94 * sign
            oval(key, flex, a, (56, 47, 51))
            oval(key, cuticle, b, (38, 37, 35))
            tube(key, cuticle, a, b, 40, 9 * sign)
            tube(key, cuticle, b, c, 31, 20 * sign)
            for start, end, rad in [(a, b, 41), (b, c, 32)]:
                d = end - start
                rows = []
                for t, r in [
                    (0, 0.44),
                    (0.19, 1.17),
                    (0.57, 0.84),
                    (0.89, 0.38),
                    (1.05, 0.02),
                ]:
                    pos = (
                        start
                        + t * d
                        + [sign * 14 * np.sin(np.pi * t), s * rad * 0.55, 6]
                    )
                    rows.append((*pos, r * rad, r * rad * 0.71))
                band(key, shell, rows, (0, s, 0.3))
            oval(key, cuticle, c, (28, 29, 25))
            for j in (-1, 1):
                band(
                    key,
                    shell,
                    [
                        (*c, 15, 16),
                        (*(c + [sign * 24, j * 12, 6]), 16, 17),
                        (*(c + [sign * 49, j * 18, -8]), 12, 14),
                        (*(c + [sign * 65, j * 21, -30]), 6, 5),
                        (*(c + [sign * 69, j * 23, -45]), 0.1, 0.1),
                    ],
                    (0, 0, 1),
                    16,
                    12,
                )
        a, b, c = (12, 64 * s, 395), (98, 128 * s, 264), (229, 57 * s, 229)
        key = "Tending_" + side
        tube(key, cuticle, a, b, 21, -4)
        tube(key, shell, b, c, 16, 6)
        oval(key, flex, b, (19, 17, 19))
        for j in (-1, 1):
            band(
                key,
                cuticle,
                [
                    (*c, 11, 11),
                    (256, s * 53, 212 + j * 10, 8, 7),
                    (279, s * 38, 208 + j * 16, 6, 6),
                    (292, s * 23, 211 + j * 8, 0.08, 0.08),
                ],
            )
    oval("Held_egg", resin, (274, 0, 233), (35, 35, 38))


legs()
egg_mass()
# Keep the glow concentrated inside the egg. This changes only the study file.
egg_material = mats[resin].node_tree
strength = (
    egg_material.nodes.get("Principled BSDF")
    .inputs["Emission Strength"]
    .links[0]
    .from_node
)
strength.inputs[1].default_value = 1.6
strength.inputs[2].default_value = 0.24
objects = {}
for name in sorted({p[1] for p in sc.panels}):
    vs, fs, ms, uv, colors = [], [], [], [], []
    for index, (_, key, mat, p, mask) in enumerate(sc.panels):
        if key != name:
            continue
        if key in ("Abdomen", "Crown", "Silk", "Ribs", "Tail", "Eggs"):
            p[..., 2] = 38 + (p[..., 2] - 38) * 0.78
        if key in ("Eggs", "Held_egg"):
            mask[..., 3] = 0.025 + 0.56 * np.linspace(1, 0, len(p))[:, None] ** 2
        n, m = p.shape[:2]
        ids = np.arange(n * (m - 1)).reshape(n, -1) + len(vs)
        ids = np.c_[ids, ids[:, 0]]
        vs.extend(p[:, :-1].reshape(-1, 3))
        colors.extend(mask[:, :-1].reshape(-1, 4))
        grid = np.stack(np.meshgrid(np.linspace(0, 1, m), np.linspace(0, 1, n)), 2)
        grid += np.mod([0.3381 * index, 0.613 * index], 1)
        for data, dest in [(ids, fs), (grid, uv)]:
            q = np.stack(
                [data[:-1, :-1], data[1:, :-1], data[1:, 1:], data[:-1, 1:]], 2
            )
            dest.extend(q.reshape(-1, 4 if dest is fs else 2).tolist())
        ms.extend([mat] * ((n - 1) * (m - 1)))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vs, [], fs)
    for material in mats:
        mesh.materials.append(material)
    mesh.polygons.foreach_set("material_index", np.array(ms, "i"))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(fs), bool))
    mesh.uv_layers.new(name="Stock").data.foreach_set("uv", np.array(uv, "f").ravel())
    mesh.color_attributes.new(
        name="Wear", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set("color", np.array(colors, "f").ravel())
    assert not mesh.validate(), name
    mesh.update()
    ob = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(ob)
    objects[name] = ob

# Quantify the eight supports separately from both forelimbs and the egg arms.
feet = {}
for name, ob in objects.items():
    if name.startswith("Leg_"):
        z = min(v.co.z for v in ob.data.vertices)
        for v in ob.data.vertices:
            if v.co.z < 35:
                v.co.z -= z * (1 - v.co.z / 35)
        feet[name] = round(min(v.co.z for v in ob.data.vertices), 3)
assert len(feet) == 8 and max(abs(z) for z in feet.values()) < 0.05
clearance = {
    key: round(min(v.co.z for v in objects[key].data.vertices), 2)
    for key in ("Abdomen", "Crown", "Silk", "Ribs", "Tail", "Eggs")
}
assert min(clearance.values()) > 0
# Only compare separate limbs and the web and egg clusters in this pose.
# Sockets and the egg gripped in the two small hands intentionally share surfaces.
graph = bpy.context.evaluated_depsgraph_get()
free_parts = [
    ob
    for ob in scene.objects
    if ob.name.startswith(("Leg_", "Scythe_", "Tending_", "Face"))
]
assert len(free_parts) == 13
trees = {
    ob.name: BVHTree.FromObject(ob, graph)
    for ob in free_parts + [objects["Silk"], objects["Eggs"]]
}
checked = 0
for a, b in combinations(trees, 2):
    if {a, b} == {"Silk", "Eggs"}:
        continue
    assert not trees[a].overlap(trees[b]), (a, b)
    checked += 1
summary = {
    "static_surface_pairs_clear": checked,
    "lower_edges_cm": clearance,
    "clearance_cm": min(clearance.values()),
    "static_study": True,
    "support_cm": feet,
    "abdomen_min_cm": round(min(v.co.z for v in objects["Abdomen"].data.vertices), 2),
    "triangles": {o.name: bk.tris(o) for o in scene.objects if o.type == "MESH"},
}
pts = np.array(
    [v.co[:] for o in scene.objects if o.type == "MESH" for v in o.data.vertices]
)
assert np.isfinite(pts).all()
summary["dimensions_cm"] = np.ptp(pts, axis=0).round(2).tolist()
summary["total_triangles"] = sum(summary["triangles"].values())
print(summary, flush=True)
(out / "SilkBody.json").write_text(json.dumps(summary, indent=2) + "\n")
scene.render.filepath = "//"
for screen in bpy.data.screens:
    for area in screen.areas:
        space = area.spaces.active
        if area.type == "FILE_BROWSER" and space.params:
            space.params.directory = b"/" * 1023
            space.params.directory = b"//"
        if area.type == "VIEW_3D":
            space.overlay.show_overlays = False
            space.region_3d.view_distance = 2250
            space.region_3d.view_location = (-508, 0, 367)
            space.region_3d.view_rotation = V((-0.48, -1, -0.28)).to_track_quat(
                "-Z", "Y"
            )
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.object.select_all(action="DESELECT")
bpy.ops.wm.save_as_mainfile(
    filepath=str(out / "SilkBody.blend"), copy=True, compress=True, relative_remap=False
)
bk.studio(
    (1120, 648) if quick else (2080, 1200),
    7 if quick else 24,
    (0.69, 0.62, 0.56),
    floor=True,
    sun=1.5,
    strength=0.56,
)
for pos, target, power, width, height, color in [
    ((900, 550, 1270), (-320, 30, 290), 18700000, 660, 700, (1, 0.89, 0.76)),
    ((-1130, -560, 1140), (-780, 0, 302), 24600000, 880, 385, (1, 0.75, 0.49)),
    ((-810, 1018, 685), (-583, 124, 310), 8540000, 810, 270, (1, 0.84, 0.72)),
    ((424, -640, 350), (40, -121, 261), 6610000, 210, 421, (0.7, 0.78, 1)),
]:
    data = bpy.data.lights.new("Box", "AREA")
    data.shape = "RECTANGLE"
    data.energy = power
    data.size = width
    data.size_y = height
    data.color = color
    obj = bpy.data.objects.new("Box", data)
    scene.collection.objects.link(obj)
    obj.location = pos
    obj.rotation_euler = (V(target) - V(pos)).to_track_quat("-Z", "Y").to_euler()
for view, pos, focus, scale in [
    ("profile", (-550, 2900, 395), (-550, 0, 307), 2480),
    ("whole", (2340, -2110, 1510), (-535, 0, 312), 2370),
    ("overhead", (-591, 0, 2850), (-591, 0, 331), 2560),
    ("frontal", (2110, 0, 432), (0, 0, 275), 1510),
]:
    if view == "profile":
        scene.render.resolution_y = 430 if quick else 800
    else:
        scene.render.resolution_y = 648 if quick else 1200
    cam = bk.camera(pos, focus, ortho=scale)
    if view == "overhead":
        cam.rotation_euler = (0, 0, np.pi)
    bk.shot(out / (view + ".png"))
