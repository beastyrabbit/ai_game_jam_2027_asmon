"""Reproducible whole animal with articulated arms and eight two-link legs."""

from pathlib import Path
import bpy, sys, json
import numpy as np
from mathutils import Vector as V

here = Path(__file__).resolve().parent
sys.path[:0] = [
    str(here),
    str(here.parents[1] / "lib"),
    str(here.parents[1] / "soldiers/helmet01"),
]
import chamber
import anatomy as a, sculpt as sc, blkit as bk, glaze, act, rigkit, delivery

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[0]).resolve()
out.mkdir(parents=True, exist_ok=True)
quick = "quick" in args
scene = bk.reset()
a.assemble()
print(len(sc.panels), "panels", len(a.eggs), "eggs", flush=True)
mats = glaze.materials(out)
arm = rigkit.armature(
    {k: (V(p), V(p) + V((0, 0, 9)), (1, 0, 0), par) for k, (p, par) in a.joints.items()}
)


def mesh(lod):
    vs, fs, ms, uv, colors = [], [], [], [], []
    binding = {}
    count = 0
    for i, (category, key, mat, p, mask) in enumerate(sc.panels):
        closed = np.max(abs(p[:, 0] - p[:, -1])) < 1e-4
        size = np.ptp(p.reshape(-1, 3), axis=0).max()
        if lod >= 2 and "_lid_" in key:
            continue
        if (
            lod
            and size < [0, 3, 10, 19][lod]
            and mat != sc.amber
            and "_lid_" not in key
        ):
            continue
        if lod >= 2 and mat in (glaze.silk, glaze.larva):
            continue
        if lod >= 3 and mat == glaze.core and key != "offering":
            continue
        if category in ("Head", "Claw"):
            factor = [0.50, 0.32, 0.19, 0.12][lod]
        elif mat in (glaze.capsule, glaze.core, glaze.larva):
            factor = [0.72, 0.47, 0.35, 0.27][lod]
        else:
            factor = [0.85, 0.56, 0.37, 0.25][lod]
        if mat == glaze.veil:
            factor = [1, 0.75, 0.50, 0.35][lod]
        if mat == glaze.silk:
            factor = [0.79, 0.52, 0.33, 0.2][lod]
        if "_lid_" in key or (
            key == "skull"
            and any(
                np.min(np.linalg.norm(p - sc.eye_fit(s)[0] - a.shift, axis=2)) < 13
                for s in [-1, 1]
            )
        ):
            factor = [1, 1, 0.29, 0.21][lod]

        def samples(n, m):
            return np.rint(
                np.linspace(0, n - 1, min(n, max(m, int(round((n - 1) * factor)) + 1)))
            ).astype(int)

        idx = np.ix_(samples(len(p), 4), samples(p.shape[1], 5 if closed else 3))
        p, mask = p[idx], mask[idx]
        h, w = p.shape[:2]
        ids = np.arange(h * w).reshape(h, w)
        if closed:
            ids[:, -1] = ids[:, 0]
        used, inv = np.unique(ids, return_inverse=True)
        binding.setdefault(key, []).extend(range(count, count + len(used)))
        inv = inv.reshape(h, w) + count
        count += len(used)
        vs.append(p.reshape(-1, 3)[used])
        colors.append(mask.reshape(-1, 4)[used])

        def quads(g):
            faces = np.stack([g[:-1, :-1], g[1:, :-1], g[1:, 1:], g[:-1, 1:]], 2)
            return faces if closed else faces[:, :, ::-1]

        fs.append(quads(inv).reshape(-1, 4))
        ms.extend([mat] * ((h - 1) * (w - 1)))
        u, v = np.meshgrid(np.linspace(0, 1, w), np.linspace(0, 1, h))
        if mat == glaze.veil:
            u *= 2
            v *= 2
        if mat == sc.ivory:
            u += 0.08 * np.sin(4 * v + i) + 0.058 * np.sin(2 * np.pi * u + 5 * v + i)
            v = v * (0.67 + 0.26 * np.cos(i)) + 0.116 * np.sin(2 * np.pi * u + v + i)
        grid = np.stack((u, v), 2) + np.mod([0.3381 * i, 0.613 * i], 1)
        uv.append(quads(grid).reshape(-1, 2))
    mesh = bpy.data.meshes.new("Mater")
    mesh.from_pydata(np.concatenate(vs).tolist(), [], np.concatenate(fs).tolist())
    for material in mats:
        mesh.materials.append(material)
    mesh.polygons.foreach_set("material_index", np.array(ms, "i"))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(ms), bool))
    mesh.uv_layers.new(name="Stock").data.foreach_set(
        "uv", np.concatenate(uv).astype("f").ravel()
    )
    mesh.color_attributes.new(
        name="Wear", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set("color", np.concatenate(colors).astype("f").ravel())
    assert not mesh.validate()
    mesh.update()
    ob = bpy.data.objects.new("SK_Mater_LOD" + str(lod), mesh)
    scene.collection.objects.link(ob)
    for k, ids in binding.items():
        ob.vertex_groups.new(name=k).add(ids, 1, "REPLACE")
    rigkit.bind(ob, arm)
    return ob


location = json.loads((here / "roots.json").read_text())
G = chamber.matrix(location["offset"], location["height"], location["pitch"])
anchors = location["anchors"]
ob = mesh(0)
print("tris", bk.tris(ob), flush=True)


def pose(hanging):
    transforms = act.frame(0, hanging, anchors)
    for b in arm.pose.bones:
        from mathutils import Matrix

        b.matrix = Matrix(transforms[b.name].tolist()) @ b.bone.matrix_local
        bpy.context.view_layer.update()
    bpy.context.view_layer.update()


def show():
    bk.studio(
        (1120, 648) if quick else (2080, 1200),
        8 if quick else 32,
        (0.50, 0.546, 0.612),
        floor=True,
        sun=1.12,
        strength=0.44,
    )
    scene.cycles.transparent_max_bounces = 12
    scene.cycles.max_bounces = 3
    for pos, target, power, width, height, color in [
        ((900, 550, 1270), (-320, 30, 290), 15800000, 660, 700, (1, 0.95, 0.87)),
        ((-1130, -560, 1140), (-780, 0, 302), 21200000, 880, 385, (1, 0.90, 0.70)),
        ((-810, 1018, 685), (-583, 124, 310), 6340000, 810, 270, (0.65, 0.78, 1)),
        ((424, -640, 350), (40, -121, 261), 4910000, 210, 421, (0.7, 0.78, 1)),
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
        ("profile", (-381, 2900, 378), (-381, 0, 311), 2640),
        ("whole", (2340, -2110, 1510), (-407, 0, 310), 2570),
        ("overhead", (-390, 0, 2850), (-390, 0, 331), 2720),
        ("frontal", (2110, 0, 432), (0, 0, 294), 1740),
        ("hanging", (2900, 0, -580), (-250, 0, 336), 2310),
    ]:
        if view == "hanging":
            bpy.data.objects["floor"].hide_render = True
            pose(True)
            arm.matrix_world = G
            focus = (350, 0, 1370)
            pos = (3020, 0, 1190)
            scale = 2110
            for lamp in scene.objects:
                if lamp.type == "LIGHT" and lamp.data.type == "AREA":
                    lamp.matrix_world = G @ lamp.matrix_world
        scene.render.resolution_y = (
            (430 if quick else 800) if view == "profile" else (648 if quick else 1200)
        )
        cam = bk.camera(pos, focus, ortho=scale)
        if view == "overhead":
            cam.rotation_euler = (0, 0, np.pi)
        bk.shot(out / (view + ".png"))


def snapshot():
    scene.render.filepath = "//"
    for screen in bpy.data.screens:
        for area in screen.areas:
            space = area.spaces.active
            if area.type == "FILE_BROWSER" and space.params:
                space.params.directory = b"/" * 1023
                space.params.directory = b"//"
            if area.type == "VIEW_3D":
                space.overlay.show_overlays = False
                space.region_3d.view_distance = 2310
                space.region_3d.view_location = (-421, 0, 341)
                space.region_3d.view_rotation = V((-0.9, 0.7, -0.32)).to_track_quat(
                    "-Z", "Y"
                )
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.object.select_all(action="DESELECT")
    bpy.ops.wm.save_as_mainfile(
        filepath=str(out / "Mater.blend"),
        copy=True,
        compress=True,
        relative_remap=False,
    )


def export():
    meta = dict(
        placement=location,
        fps=30,
        eggs=len(a.eggs),
        bones=len(a.joints),
        lods={},
        clips={},
    )
    meta["placement"]["origin_cm_ue"] = [-2200, 1800, -2600]
    meta["placement"]["local_to_room"] = (
        "Unreal cm relative to cave centre. Reverse X, retain Y and Z after applying the placement matrix."
    )
    meta["placement"]["hang_matrix"] = np.array(G).tolist()
    meta["drop"] = {
        "event": "h8_brood_release",
        "release_frame": 12,
        "release_seconds": 0.4,
        "impact_frame": 58,
        "impact_seconds": 58 / 30,
        "remove": "SM_Brut_Ringbruch x4",
        "retain": "SM_Brut_Deckungsfels x3",
        "room_matrices": [
            np.array(act.placement(i / 72, location)).tolist() for i in range(73)
        ],
    }
    for lod in range(4):
        model = mesh(lod) if lod else ob
        path = out / (model.name + ".fbx")
        delivery.fbx(str(path), [arm, model], {"ARMATURE", "MESH"})
        meta["lods"][str(lod)] = {
            "triangles": bk.tris(model),
            "bytes": path.stat().st_size,
            "file": path.name,
        }
        if lod:
            bpy.data.objects.remove(model, do_unlink=True)
    for name, (n, loop, hung, cue) in act.clips.items():
        transforms = [act.sample(name, i, location) for i in range(n + 1)]
        action = rigkit.action(arm, name, transforms, loop)
        path = out / ("AS_Mater_" + name + ".fbx")
        rigkit.export_action(arm, action, str(path))
        meta["clips"][name] = dict(
            last_frame=n,
            loop=loop,
            hanging=hung,
            cue_frame=cue,
            bytes=path.stat().st_size,
            speed_cm_s={"Pursue": 74, "Charge": 92}.get(name, 0),
        )
        print("saved", name, path.stat().st_size, flush=True)
    rigkit.play(arm, bpy.data.actions["Hang"])
    scene.frame_start, scene.frame_end = 0, 72
    scene.frame_set(0)
    snapshot()
    meta["texture_bytes"] = sum(f.stat().st_size for f in out.glob("T_*.png"))
    meta["game_bytes"] = meta["texture_bytes"] + sum(
        f.stat().st_size for f in out.glob("*.fbx")
    )
    (out / "Mater.json").write_text(json.dumps(meta, indent=2) + "\n")
    print(meta["game_bytes"], meta["lods"], flush=True)


if "export" in args:
    export()
elif "probe" in args:
    import contacts

    tree, labels = chamber.read(out.parent / "room.npz")
    contacts.probe(ob, location, tree, labels, 2)
else:
    pose(True)
    snapshot()
    pose(False)
    show()
