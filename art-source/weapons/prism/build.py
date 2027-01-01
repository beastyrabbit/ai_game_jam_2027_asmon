"""Create the two isolated props and check both exported meshes."""

import sys, json
from pathlib import Path
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[1] / "lib")]
import blkit as bk, delivery, model, surface, reticle

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
out.mkdir(parents=True, exist_ok=True)
scene = bk.reset()
img = surface.tile(out)
mats = [surface.material("M_Prism", img), surface.material("M_PrismLens", img, True)]
stubs = [bpy.data.materials.new("base" + str(i)) for i in range(len(surface.SWATCH))]
record = {
    "weapon": "01 Linie",
    "design": 1,
    "socket_local_cm": [8.425, 0, 10.8],
    "view_axis_cm": [0, 0, model.AXIS],
    "zoom": 4,
    "surface_bytes": (out / "T_Prism_Surface.png").stat().st_size,
    "variants": {},
}
for near in (False, True):
    o = model.Prism(near).build(stubs)
    surface.paint(o, mats)
    if near:
        reticle.attach(o, model.ORIGIN - model.X * 7.32)
    assert not o.data.validate(verbose=True)
    path = out / (o.name + ".fbx")
    delivery.fbx(str(path), [o], {"MESH"})
    record["variants"][o.name] = {"triangles": bk.tris(o), "bytes": path.stat().st_size}
    o.hide_render = o.hide_viewport = near
    print(o.name, record["variants"][o.name], flush=True)
scene.render.filepath = "//"
for screen in bpy.data.screens:
    for area in screen.areas:
        s = area.spaces.active
        if area.type == "FILE_BROWSER" and s.params:
            s.params.directory = b"/" * 1023
            s.params.directory = b"//"
        if area.type == "VIEW_3D":
            s.overlay.show_overlays = False
            s.region_3d.view_distance = 24
            s.region_3d.view_location = (0, 0, 4)
            s.region_3d.view_rotation = Vector((-1, 1, -0.38)).to_track_quat("-Z", "Y")
bpy.ops.object.select_all(action="DESELECT")
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(
    filepath=str(out / "MarksmanPrism.blend"), copy=True, compress=True, relative_remap=False
)
for name, stats in record["variants"].items():
    bk.reset()
    bpy.ops.import_scene.fbx(filepath=str(out / (name + ".fbx")))
    (o,) = bpy.context.scene.objects
    assert bk.tris(o) == stats["triangles"]
    assert [k.name for k in o.data.color_attributes] == ["Alloy"]
    assert [k.name for k in o.data.uv_layers] == ["Surface", "Response"]
    slots = ["M_Prism", "M_PrismLens"]
    if name == model.AIM:
        slots.extend(["M_PrismField", "Etching", "Chevron"])
    assert [m.name for m in o.data.materials] == slots
    stats["materials"] = slots
    assert {f.material_index for f in o.data.polygons} == set(range(len(slots)))
    if name == model.AIM:
        assert all(
            abs(o.data.vertices[i].co.x + 6.75) < 0.001
            for f in o.data.polygons
            if f.material_index == 2
            for i in f.vertices
        )

    assert abs(min(v.co.z for v in o.data.vertices)) < 0.001
    assert abs(o.scale.x - 1) < 0.001
    print("READ", name, o.dimensions[:], flush=True)
record["aim_camera_cm"] = [-19, 0, model.AXIS]
record["total_bytes"] = record["surface_bytes"] + sum(p["bytes"] for p in record["variants"].values())
(out / "Prism.json").write_text(json.dumps(record, indent=2) + "\n")
