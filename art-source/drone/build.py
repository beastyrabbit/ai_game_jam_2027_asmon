"""Generate three levels of the rescue drone with independent parts and animations."""

from pathlib import Path
import sys, json
import numpy as np
import bpy
from mathutils import Vector as V

here = Path(__file__).resolve().parent
sys.path[:0] = [
    str(here),
    str(here.parent / "lib"),
    str(here.parent / "soldiers/helmet01"),
]
import blkit as bk, delivery, rigkit, stock, model, flight, finish, forms_drone as geo

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
out.mkdir(parents=True, exist_ok=True)
library = here.parent / "export/spare/helmet01-stock"
scene = bk.reset()
model.assemble()
arm = rigkit.armature(
    {
        k: (V(p), V(p) + V((0, 0, 2)), V((1, 0, 0)), parent)
        for k, (p, parent) in geo.hinges.items()
    }
)
mats = {
    name: finish.material(name, library)
    for name in sorted({m for _, m, _, _ in geo.pieces})
}


# Keep each link's material slots in the same order across distances.
slots = {
    k: list(dict.fromkeys(m for owner, m, _, _ in geo.pieces if owner == k))
    for k in geo.hinges
}


def make(name):
    verts, faces, idx, keys = [], [], [], slots[name]
    for key, mat, points, polys in geo.pieces:
        if key != name:
            continue
        idx.extend([keys.index(mat)] * len(polys))
        faces.extend([[len(verts) + i for i in p] for p in polys])
        verts.extend(points)
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    for k in keys:
        me.materials.append(mats[k])
    me.polygons.foreach_set("material_index", np.array(idx, "i"))
    me.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    me.set_sharp_from_angle(angle=0.68)
    uv = me.uv_layers.new(name="Stock")
    coords = []
    for p in me.polygons:
        n = np.array(p.normal)
        a = np.argmax(abs(n))
        u, v = (a + 1) % 3, (a + 2) % 3
        scale = stock.RECIPES.get(keys[p.material_index], (None, 6))[1]
        for j in p.vertices:
            coords.extend(
                (verts[j][u] * (1 if n[a] > 0 else -1) / scale, verts[j][v] / scale)
            )
    uv.data.foreach_set("uv", np.array(coords, "f"))
    edge = np.zeros(len(verts))
    for p in me.polygons:
        for i in p.vertices:
            edge[i] = max(edge[i], 1 - p.normal.dot(me.vertices[i].normal))
    cols = np.ones((len(verts), 4), "f")
    cols[:, 0] = np.clip(0.058 + 1.63 * edge, 0, 0.92)
    if geo.lod:
        # Without bevels, the large panels share corners with right-angle end caps.
        # Avoid treating an entire panel as an exposed edge at a distance.
        cols[:, 0] = np.minimum(cols[:, 0], 0.43 if geo.lod == 1 else 0.27)
    me.color_attributes.new(
        name="Wear", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set("color", cols.ravel())
    assert not me.validate(), name
    obj = bpy.data.objects.new("I6_" + name, me)
    scene.collection.objects.link(obj)
    obj.vertex_groups.new(name=name).add(list(range(len(verts))), 1, "REPLACE")
    rigkit.bind(obj, arm)
    return obj


objects = [make(k) for k in geo.hinges if k != "root"]
counts = {o.name: bk.tris(o) for o in objects}
print(counts, sum(counts.values()))
assert sum(counts.values()) <= 40000
v = np.array([tuple(v.co) for o in objects for v in o.data.vertices])
report = dict(
    material_slots=slots,
    triangles=counts,
    total=sum(counts.values()),
    bounds_cm=[v.min(0).tolist(), v.max(0).tolist()],
    dimensions_cm=np.ptp(v, axis=0).tolist(),
    hinges_cm=geo.hinges,
    clips={},
    fps=30,
)
delivery.fbx(str(out / "SK_Rescue.fbx"), [arm, *objects], {"MESH", "ARMATURE"})
# Keep the preview scene at full detail. Rebuild further levels on the same bones.
report["lods"] = {}
for obj in objects:
    obj.name = "Near_" + obj.name
for level in (1, 2):
    geo.pieces.clear()
    geo.lod = level
    model.assemble()
    far = [make(k) for k in geo.hinges if k != "root"]
    counts = {o.name: bk.tris(o) for o in far}
    total = sum(counts.values())
    assert total < (report["total"] if level == 1 else report["lods"]["LOD1"]["total"])
    tag = "LOD" + str(level)
    report["lods"][tag] = dict(triangles=counts, total=total)
    delivery.fbx(str(out / f"SK_Rescue_{tag}.fbx"), [arm, *far], {"MESH", "ARMATURE"})
    for obj in far:
        mesh = obj.data
        bpy.data.objects.remove(obj, do_unlink=True)
        bpy.data.meshes.remove(mesh)
for obj in objects:
    obj.name = obj.name.removeprefix("Near_")
geo.lod = 0
actions = {}
for name, n in flight.clips.items():
    act = rigkit.action(
        arm,
        "I6_" + name,
        [flight.frame(name, i) for i in range(n + 1)],
        name in ("Hover", "Bank"),
        complete=True,
    )
    actions[name] = act
    rigkit.export_action(arm, act, str(out / f"AS_Rescue_{name}.fbx"))
    report["clips"][name] = n + 1
rigkit.play(arm, actions["Hover"])
scene.frame_start, scene.frame_end = 0, 60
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
            s.region_3d.view_distance = 77
            s.region_3d.view_location = (0, 0, 23)
            s.region_3d.view_rotation = V((1, 0.1, -0.59)).to_track_quat("-Z", "Y")
bpy.ops.object.select_all(action="DESELECT")
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(
    filepath=str(out / "Rescue.blend"), compress=True, copy=True, relative_remap=False
)
report["fbx_bytes"] = {p.name: p.stat().st_size for p in sorted(out.glob("*.fbx"))}
report["shared_stock_bytes"] = {
    im.name + ".png": (library / (im.name + ".png")).stat().st_size
    for im in bpy.data.images
    if im.name.startswith("T_Stock_")
}
report["total_bytes"] = sum(report["fbx_bytes"].values()) + sum(
    report["shared_stock_bytes"].values()
)
(out / "Rescue.json").write_text(json.dumps(report, indent=2) + "\n")
print(report["total_bytes"], report["dimensions_cm"])
