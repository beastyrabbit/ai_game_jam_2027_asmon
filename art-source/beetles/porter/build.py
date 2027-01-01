"""Build the sample or the complete second Porter. The original complete Porter remains untouched."""

import sys, json
from pathlib import Path
import bpy, bmesh
import numpy as np
from mathutils import Vector as V

here = Path(__file__).resolve().parent
art = here.parents[1]
sys.path[:0] = [
    str(here),
    str(here.parent),
    str(art / "lib"),
    str(art / "soldiers/helmet01"),
    str(art / "drone"),
]
import sculpt as sc, finish_porter as finish, blkit as bk, rigkit, delivery, pose

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
out.mkdir(parents=True, exist_ok=True)
scene = bk.reset()
shared = art / "export/spare/helmet01-stock"
whole = "whole" in sys.argv
stem = "Porter_02" if whole else "Porter_Front"
if whole:
    import boss, stride

    sc.compact = True
    boss.build()
    movement = stride.frame
else:
    sc.build()
    movement = pose.frame
materials = [None] * len(finish.names)
for i in sorted(range(len(materials)), key=lambda i: i != sc.moss):
    materials[i] = finish.material(i, out, shared)
arm = rigkit.armature(pose.skeleton)
verts, faces, uv, colors, idx = [], [], [], [], []
binding = {}
iris_ids = set()
for key, mat, p, fs, tex, shade in sc.parts:
    b = len(verts)
    binding.setdefault(key, []).extend(range(b, b + len(p)))
    if key.startswith("lid_") or (
        key == "head" and mat in (sc.shadow, sc.glow, sc.eye) and len(p) == 5 * 11
    ):
        iris_ids.update(range(b, b + len(p)))
    verts.extend(p.tolist())
    faces.extend([[b + j for j in f] for f in fs])
    uv.extend(tex)
    colors.extend(shade.tolist())
    idx.extend([mat] * len(fs))
mesh = bpy.data.meshes.new("Porter02" if whole else "PorterFront")
mesh.from_pydata(verts, [], faces)
for mat in materials:
    mesh.materials.append(mat)
mesh.polygons.foreach_set("material_index", np.array(idx, "i"))
mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
mesh.uv_layers.new(name="Stock").data.foreach_set("uv", np.array(uv, "f").ravel())
mask = np.ones((len(verts), 4), "f")
mask[:, :3] = np.array(colors)[:, None]
offset = 0
for key, mat, p, *_ in sc.parts:
    if mat == sc.stone and (key == "chest" or key.startswith("vane")):
        x, y, z = p.T
        dist = np.abs(
            np.abs(y)
            - (12 + 0.42 * x + 8 * np.sin(x * 0.114) + 5 * np.sin(0.29 * x + y * 0.65))
        )
        bed = np.exp(-((dist / 14) ** 2)) * np.clip((z - 197) / 21, 0, 1)
        if whole:
            rear = np.exp(
                -(((abs(y) - (57 + 19 * np.sin(x * 0.038) + 4 * np.sin(y))) / 17) ** 2)
            )
            seams = (0.5 + 0.5 * np.cos((x - abs(y) * 0.19) * 0.155)) ** 4
            bed = np.maximum.reduce(
                [
                    bed,
                    rear * (x < 0),
                    seams * (0.56 + 0.4 * np.sin(y * 0.057 + x * 0.019)),
                ]
            ) * np.clip((z - 162) / 45, 0, 1)
            mask[offset : offset + len(p), 3] = np.clip(1.28 - bed * 2.45, 0.0, 1.0)
        else:
            mask[offset : offset + len(p), 3] = 1 - np.clip(bed * 1.46, 0, 1)
    if whole and "_toe" in key and mat == sc.stone:
        x, y, z = p.T
        soil = np.clip((8 - z + 2 * np.sin(x * 0.67 + y * 0.37)) / 8, 0, 1)
        wear = np.exp(-(((z - 3.8) / 1.8) ** 2))
        mask[offset : offset + len(p), :3] *= 1 - soil[:, None] * np.array(
            [0.56, 0.74, 0.85]
        )
        mask[offset : offset + len(p), :3] += wear[:, None] * np.array(
            [0.36, 0.27, 0.15]
        )
    offset += len(p)
mesh.color_attributes.new(
    name="Wear", type="FLOAT_COLOR", domain="POINT"
).data.foreach_set("color", mask.ravel())
assert not mesh.validate()
bm = bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
bm.to_mesh(mesh)
bm.free()
mesh.update()
mesh.set_sharp_from_angle(angle=0.94 if whole else 0.59)
obj = bpy.data.objects.new("SK_" + stem, mesh)
scene.collection.objects.link(obj)
for k, vs in binding.items():
    obj.vertex_groups.new(name=k).add(vs, 1, "REPLACE")
rigkit.bind(obj, arm)
if whole:
    print("SOURCE", bk.tris(obj), flush=True)
    assert bk.tris(obj) < 134000
delivery.fbx(str(out / ("SK_" + stem + ".fbx")), [arm, obj], {"MESH", "ARMATURE"})
report = dict(
    sample_only=not whole,
    triangles=bk.tris(obj),
    lods={"LOD0": dict(triangles=bk.tris(obj), vertices=len(obj.data.vertices))},
    shared_steel="../spare/helmet01-stock/T_Stock_Steel_{C,N,ORM}.png",
    bones=len(pose.skeleton),
    moving_groups=list(binding),
    bounds_cm=[np.min(verts, 0).tolist(), np.max(verts, 0).tolist()],
    clips={},
    fps=30,
)
if whole:
    report.pop("shared_steel")
    report["weak_spot_cm_rest"] = [-219, 0, 168]
    report["parts"] = {
        k: dict(pivot_cm=pose.skeleton[k][0].tolist())
        for k in binding
        if k.startswith("vane_") or "_femur_" in k
    }
    source_points = np.asarray(verts)
    for i, limit in enumerate((37000, 14600, 8200), 1):
        low = obj.copy()
        low.data = obj.data.copy()
        scene.collection.objects.link(low)
        low.name = obj.name + "_LOD" + str(i)
        # Keep the separate shutters and their curved lenses intact.
        assert len(iris_ids) == 12 * 5 * 11, len(iris_ids)
        shutters = low.copy()
        shutters.data = low.data.copy()
        scene.collection.objects.link(shutters)
        for part, remove_lids in [(low, True), (shutters, False)]:
            bm = bmesh.new()
            bm.from_mesh(part.data)
            erase = [v for v in bm.verts if (v.index in iris_ids) == remove_lids]
            bmesh.ops.delete(bm, geom=erase, context="VERTS")
            bm.to_mesh(part.data)
            bm.free()
            part.data.update()
        delivery.decimate(low, limit - bk.tris(shutters))
        bpy.ops.object.select_all(action="DESELECT")
        low.select_set(True)
        shutters.select_set(True)
        bpy.context.view_layer.objects.active = low
        bpy.ops.object.join()
        # Edge collapse can move a toe through the ground plane.
        for v in low.data.vertices:
            # The open jaw is closest to the floor at the peak of Stagger.
            if low.vertex_groups[v.groups[0].group].name == "jaw":
                v.co.z += max(0, 32 - v.co.z) * 0.045
            if v.co.z < 6:
                original = source_points[
                    binding[low.vertex_groups[v.groups[0].group].name]
                ]
                nearest = original[
                    np.sum((original - np.array(v.co)) ** 2, axis=1).argmin()
                ]
                # Draw points back into the original convex hull, retaining
                # a small offset to avoid collapsing neighbouring faces.
                v.co = 0.995 * nearest + 0.005 * np.array(v.co)
        low.data.validate()
        low.data.update()
        assert all(len(v.groups) == 1 for v in low.data.vertices)
        report["lods"]["LOD" + str(i)] = dict(
            triangles=bk.tris(low), vertices=len(low.data.vertices)
        )
        delivery.fbx(str(out / (low.name + ".fbx")), [arm, low], {"MESH", "ARMATURE"})
        data = low.data
        bpy.data.objects.remove(low, do_unlink=True)
        bpy.data.meshes.remove(data)
acts = {}
for name, (_, n, loop, *_) in pose.clips.items():
    if (
        not whole
        and "quick" in sys.argv
        and name
        not in (
            "Idle",
            "Blink",
            "Snap",
            "Walk",
            "ChargeWarn",
            "RamStuck",
            "Death",
        )
    ):
        continue
    frames = [movement(name, i) for i in range(n + 1)]
    act = rigkit.action(arm, name, frames, loop, complete=True)
    acts[name] = act
    rigkit.export_action(arm, act, str(out / ("AS_" + stem + "_" + name + ".fbx")))
    report["clips"][name] = dict(frames=n, loop=loop)
rigkit.play(arm, acts["Idle"])
scene.frame_start, scene.frame_end = 0, 144
scene.frame_set(0)
if whole:
    for name in report["clips"]:
        report["clips"][name]["speed_cm_s"] = round(pose.clips[name][3] * 0.64, 2)
scene.render.filepath = "//"
for screen in bpy.data.screens:
    for area in screen.areas:
        s = area.spaces.active
        if area.type == "FILE_BROWSER" and s.params:
            s.params.directory = b"/" * 1023
            s.params.directory = b"//"
        if area.type == "VIEW_3D":
            s.overlay.show_overlays = False
            s.region_3d.view_distance = 710 if whole else 540
            s.region_3d.view_location = (0 if whole else 121, 0, 136)
            s.region_3d.view_rotation = V((-1, 0, -0.08)).to_track_quat("-Z", "Y")
bpy.ops.object.select_all(action="DESELECT")
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(
    filepath=str(out / ("Porter02.blend" if whole else "PorterFront.blend")),
    compress=True,
    copy=True,
    relative_remap=False,
)
report["fbx_bytes"] = {f.name: f.stat().st_size for f in sorted(out.glob("*.fbx"))}
report["textures_bytes"] = sum(f.stat().st_size for f in out.glob("T_P2*.png"))
report["shared_steel_bytes"] = sum(
    f.stat().st_size for f in shared.glob("T_Stock_Steel*.png")
)
if whole:
    report["shared_steel_bytes"] = 0
report["total_bytes"] = (
    sum(report["fbx_bytes"].values())
    + report["textures_bytes"]
    + report["shared_steel_bytes"]
)
(out / (stem + ".json")).write_text(json.dumps(report, indent=2) + "\n")
print(report["triangles"], report["total_bytes"])
