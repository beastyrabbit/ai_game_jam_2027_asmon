"""Build only the isolated A01 helmet study, outside the released wardrobe."""

import sys, json
from pathlib import Path
import bpy

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent), str(HERE.parents[1] / "lib")]
import forms, bake, coating
import blkit as bk, rigkit, delivery, spare, kit, check_kit

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[0]).resolve()
out.mkdir(parents=True, exist_ok=True)
rays = int(args[1]) if len(args) > 1 else 24
scene = bk.reset()
patches = forms.shell()
grids = {p.key: bake.sculpt(p) for p in patches}
high = bake.source(patches, grids)
print("HIGH", bk.tris(high), flush=True)
low, n, m = bake.build(patches, high, grids, rays)
del grids
print("LOW", bk.tris(low), flush=True)
mat = coating.material(out, n, m)
low.data.materials.append(mat)
high.hide_render = high.hide_viewport = True
# Retain the exact 20-point junction with the other pieces, outside the sculpt.
seals = kit.Seals().build()
seal = next(o for o in seals if o.name == "Helmet")
for o in seals:
    if o != seal:
        bpy.data.objects.remove(o, do_unlink=True)
seal.data.materials.clear()
seal.data.materials.append(mat)
for key in ("Bake", "Surface"):
    layer = seal.data.uv_layers.new(name=key)
    for pt in layer.data:
        pt.uv = (0.76, 0.625) if key == "Bake" else (0.63, 0.125)
bpy.ops.object.select_all(action="DESELECT")
for o in (low, seal):
    o.select_set(True)
bpy.context.view_layer.objects.active = low
bpy.ops.object.join()
arm = rigkit.armature(spare.skeleton())
rigkit.bind(low, arm)
path = out / "SK_Spare_A01_Helmet.fbx"
delivery.fbx(str(path), [arm, low], {"ARMATURE", "MESH"})
scene.render.filepath = "//"
for screen in bpy.data.screens:
    for area in screen.areas:
        space = area.spaces.active
        if area.type == "FILE_BROWSER" and space.params:
            space.params.directory = b"/" * 1023
            space.params.directory = b"//"
        if area.type == "VIEW_3D":
            space.overlay.show_overlays = False
            space.region_3d.view_distance = 55
            space.region_3d.view_location = (2, 0, 179)
            space.region_3d.view_rotation = (kit.V((-4, 2, -1))).to_track_quat("-Z", "Y")
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(
    filepath=str(out / "Helmet01.blend"), copy=True, compress=True, relative_remap=False
)
stats = dict(high=bk.tris(high), low=bk.tris(low), ao_rays=rays)
stats["files"] = {p.name: p.stat().st_size for p in (path, out / "T_H01_N.png", out / "T_H01_ACW.png")}
stats["helmet_bytes"] = sum(stats["files"].values())
export = HERE.parents[1] / "export/spare"
parts = json.loads((export / "modules/sizes.json").read_text())["parts"]
others = {
    key: value
    for part in parts.values()
    for key, value in part["files"].items()
    if key.startswith("SK_Spare_A01_") and key != path.name
}
assert len(others) == 4
for key, value in others.items():
    assert (export / "modules" / key).stat().st_size == value["bytes"]
stats["other_parts"] = others
stats["combined_bytes"] = stats["helmet_bytes"] + sum(p["bytes"] for p in others.values())
stats["combined_triangles"] = stats["low"] + sum(p["triangles"] for p in others.values())
stats["local_images_bytes"] = stats["helmet_bytes"] - path.stat().st_size
stats["shared_images_bytes"] = sum((export / f"T_Spare_{k}.png").stat().st_size for k in ("D", "N", "ORM"))
stats["including_shared_bytes"] = stats["combined_bytes"] + stats["shared_images_bytes"]
print(stats, flush=True)
(out / "study.json").write_text(json.dumps(stats, indent=2) + "\n")
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length = 0.01
master, _ = check_kit.import_fbx(HERE.parents[1] / "export/spare/modules" / path.name)
rig, (imported,) = check_kit.import_fbx(path)
assert check_kit.reference(master) == check_kit.reference(rig)
assert bk.tris(imported) == stats["low"] and stats["combined_triangles"] <= 30000
assert list(imported.data.uv_layers.keys()) == ["Bake", "Surface"]
check_kit.check_bounds("A01_Helmet", check_kit.Part(imported, "Helmet"))
print("PASS rest pose, helmet bounds, seam, weights and UV sets")
