"""Assemble the frontal sample only. The original complete Porter remains untouched."""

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
sc.build()
materials = [finish.material(i, out, shared) for i in range(len(finish.names))]
arm = rigkit.armature(pose.skeleton)
verts, faces, uv, colors, idx = [], [], [], [], []
binding = {}
for key, mat, p, fs, tex, shade in sc.parts:
    b = len(verts)
    binding.setdefault(key, []).extend(range(b, b + len(p)))
    verts.extend(p.tolist())
    faces.extend([[b + j for j in f] for f in fs])
    uv.extend(tex)
    colors.extend(shade.tolist())
    idx.extend([mat] * len(fs))
mesh = bpy.data.meshes.new("PorterFront")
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
    if key == "chest" and mat == sc.stone:
        x, y, z = p.T
        dist = np.abs(
            np.abs(y)
            - (12 + 0.42 * x + 8 * np.sin(x * 0.114) + 5 * np.sin(0.29 * x + y * 0.65))
        )
        bed = np.exp(-((dist / 14) ** 2)) * np.clip((z - 197) / 21, 0, 1)
        mask[offset : offset + len(p), 3] = 1 - np.clip(bed * 1.46, 0, 1)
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
mesh.set_sharp_from_angle(angle=0.59)
obj = bpy.data.objects.new("SK_Porter_Front", mesh)
scene.collection.objects.link(obj)
for k, vs in binding.items():
    obj.vertex_groups.new(name=k).add(vs, 1, "REPLACE")
rigkit.bind(obj, arm)
delivery.fbx(str(out / "SK_Porter_Front.fbx"), [arm, obj], {"MESH", "ARMATURE"})
report = dict(
    sample_only=True,
    triangles=bk.tris(obj),
    lods={"LOD0": dict(triangles=bk.tris(obj), vertices=len(verts))},
    shared_steel="../spare/helmet01-stock/T_Stock_Steel_{C,N,ORM}.png",
    bones=len(pose.skeleton),
    moving_groups=list(binding),
    bounds_cm=[np.min(verts, 0).tolist(), np.max(verts, 0).tolist()],
    clips={},
    fps=30,
)
acts = {}
for name, (_, n, loop, *_) in pose.clips.items():
    if "quick" in sys.argv and name not in (
        "Idle",
        "Blink",
        "Snap",
        "Walk",
        "ChargeWarn",
        "RamStuck",
        "Death",
    ):
        continue
    frames = [pose.frame(name, i) for i in range(n + 1)]
    act = rigkit.action(arm, name, frames, loop, complete=True)
    acts[name] = act
    rigkit.export_action(arm, act, str(out / ("AS_Porter_Front_" + name + ".fbx")))
    report["clips"][name] = dict(frames=n, loop=loop)
rigkit.play(arm, acts["Idle"])
scene.frame_start, scene.frame_end = 0, 144
scene.frame_set(0)
scene.render.filepath = "//"
for screen in bpy.data.screens:
    for area in screen.areas:
        s = area.spaces.active
        if area.type == "FILE_BROWSER" and s.params:
            s.params.directory = b"/" * 1023
            s.params.directory = b"//"
        if area.type == "VIEW_3D":
            s.overlay.show_overlays = False
            s.region_3d.view_distance = 540
            s.region_3d.view_location = (121, 0, 136)
            s.region_3d.view_rotation = V((-1, 0, -0.08)).to_track_quat("-Z", "Y")
bpy.ops.object.select_all(action="DESELECT")
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(
    filepath=str(out / "PorterFront.blend"),
    compress=True,
    copy=True,
    relative_remap=False,
)
report["fbx_bytes"] = {f.name: f.stat().st_size for f in sorted(out.glob("*.fbx"))}
report["textures_bytes"] = sum(f.stat().st_size for f in out.glob("T_P2*.png"))
report["shared_steel_bytes"] = sum(
    f.stat().st_size for f in shared.glob("T_Stock_Steel*.png")
)
report["total_bytes"] = (
    sum(report["fbx_bytes"].values())
    + report["textures_bytes"]
    + report["shared_steel_bytes"]
)
(out / "Porter_Front.json").write_text(json.dumps(report, indent=2) + "\n")
print(report["triangles"], report["total_bytes"])
