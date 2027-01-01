"""Pack the paired specimens with local crowns and removable growths."""

from pathlib import Path
import bpy, sys, json
from math import radians
from mathutils import Euler

src = Path(__file__).resolve().parents[1]
folder = src.parent / "export/plants"
cache = Path(sys.argv[-1]).resolve()
bpy.ops.wm.open_mainfile(filepath=str(cache / "Schirm.blend"), load_ui=False)
sc = bpy.context.scene
with bpy.data.libraries.load("shore/Ufer.blend", link=False) as (a, b):
    b.objects = [next(n for n in a.objects if n.startswith("SM_Nah_Hohlstamm_"))]
    b.worlds = ["Sky"]
sc.world = b.worlds[0]
material = b.objects[0].data.materials[0]
bpy.data.objects.remove(b.objects[0], do_unlink=True)
exec((src / "schirm/bark.py").read_text())
for ob in sc.objects:
    if ob.type == "MESH" and ob.name.startswith("SM_Schirm_"):
        ob.data.materials[0] = material
        ob.hide_set(not ob.name.endswith("LOD0"))
    if ob.name.startswith("UCX_"):
        ob.hide_set(True)
with bpy.data.libraries.load("Baumgarten.blend", link=False) as (a, b):
    b.meshes = [
        m for m in a.meshes if m.startswith(("SM_Auf_", "SM_Dach_Faecher", "SM_P_Harz"))
    ]
    b.materials = ["M_Baumdach_Honig", "M_Aufsitzer", "M_Wetland"]
pool = {m.name: m for m in b.meshes}
for name, m in pool.items():
    m.materials[0] = b.materials[0 if "Faecher" in name else 1 if "Auf_" in name else 2]
parts = json.loads((folder / "plants.json").read_text())["SM_Schirmbaum_1200"]["parts"]
growth = json.loads((folder / "schirm/Auflage.json").read_text())
for j, stem in enumerate(("Stamm", "Bogen")):
    parent = sc.objects["SM_Schirm_" + stem]
    parent.location.x = j * 1310
    sc.objects[("SM_Schirm_Wurzel", "SM_Schirm_Flut")[j]].location.x = j * 1310
    for i, r in enumerate(parts[8:] + growth[parent.name]):
        name = r["mesh"]
        if name == "SM_P_Faecher":
            name = "SM_Dach_Faecher_" + str((i // 4 + j) % 2)
        ob = bpy.data.objects.new(name, pool[name])
        sc.collection.objects.link(ob)
        ob.parent = parent
        x, y, z = r["cm"]
        ob.location = x, -y, z
        ob.scale = r["scale"]
        ob.rotation_euler = Euler(
            tuple(map(radians, (r["roll"], -r["pitch"], -r["yaw"])))
        )
sc.view_settings.exposure = -3.11
sc.render.engine = "CYCLES"
sc.render.filepath = "//"
bpy.ops.outliner.orphans_purge(do_recursive=True)
for image in bpy.data.images:
    if image.type != "IMAGE":
        continue
    assert image.packed_file
    image.filepath_raw = "//maps/" + Path(image.filepath).name
    for pack in image.packed_files:
        pack.filepath = image.filepath
for screen in bpy.data.screens:
    for area in screen.areas:
        for space in area.spaces:
            if space.type == "VIEW_3D":
                space.clip_end = 22000
                space.region_3d.view_distance = 2150
                space.region_3d.view_location = (655, 0, 490)
                space.shading.color_type = "TEXTURE"
            if space.type == "FILE_BROWSER" and space.params:
                space.params.directory = b"/" * 512
                space.params.directory = b"//"
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(
    filepath=str(src / "Schirmbaum.blend"), compress=False, relative_remap=False
)
bpy.ops.wm.open_mainfile(filepath=str(src / "Schirmbaum.blend"), load_ui=False)
assert not bpy.data.libraries
assert all(im.packed_file for im in bpy.data.images if im.type == "IMAGE")
print("Packed", len(bpy.context.scene.objects), len(bpy.data.images))
