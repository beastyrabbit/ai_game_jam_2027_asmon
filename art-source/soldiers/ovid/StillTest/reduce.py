import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import bpy, np, source, root, dump, save, get
import bmesh

source()
sc = bpy.context.scene
bpy.ops.object.select_all(action="DESELECT")
targets = {
    "Right_hand": 22400,
    "Bodice": 11700,
    "Skirt": 18600,
    "Side fall": 6000,
    "Ovid_Sleeve_l": 5500,
    "Ovid_Sleeve_r": 6800,
    "Ovid_Stole_L": 4900,
    "Ovid_Stole_R": 5100,
    "Ovid_Collar": 3200,
    "Ovid_Belt": 5100,
    "Ovid_Hands": 9200,
    "Ovid_Oil": 10100,
    "Ovid_Tools": 3500,
    "Ovid_Cuff_r": 1400,
    "Mantle": 7800,
    "Epaulette": 6100,
    "Cuff lining": 1200,
    "Facing": 1400,
    "Hem": 2100,
    "Keeper": 680,
}
items = []
report = {}
stitches = []
pair = None
for o in list(sc.objects):
    if o.type != "MESH" or o.hide_render:
        continue
    name = o.name.split(".")[0]
    if name in ("Twist", "Back stitch"):
        # Save the original stitch paths, orientation and colour for projection.
        w = 7 if name == "Twist" else 6
        rings = get(o.data.vertices, "co", 3).reshape(-1, w, 3)[:, :-1]
        centers = rings.mean(1)
        radius = np.linalg.norm(rings[:, 0] - centers, axis=1)
        stitches.append(
            np.column_stack(
                [
                    centers,
                    radius,
                    np.full(len(centers), len(stitches)),
                    np.full(
                        len(centers),
                        ["Couching", "Pearl", "Braid"].index(
                            o.data.materials[0].name.split("_")[-1]
                        ),
                    ),
                ]
            )
        )
        # A pair of coiled yarns reads as one raised piping at the outline.
        # Its winding and the neighbouring, flat stitches stay in the bake.
        if name == "Twist" and radius.mean() > 0.055:
            if pair is None:
                pair = centers
            else:
                from stitch import unit
                from study import grid

                center = (pair + centers) * 0.5
                pair = None
                q = center[np.r_[np.arange(0, len(center) - 1, 17), len(center) - 1]]
                d = unit(np.gradient(q, axis=0))
                # Parallel transport avoids flips along the curved corner.
                a = np.cross(d[0], np.eye(3)[np.argmin(abs(d[0]))])
                frame = []
                for tangent in d:
                    a = unit(a - (a @ tangent) * tangent)
                    frame.append(a)
                u = np.array(frame)
                v = np.cross(d, u)
                t = np.linspace(0, np.pi * 2, 6)[None, :, None]
                rim = grid(
                    "Piping",
                    q[:, None]
                    + radius.mean()
                    * 1.7
                    * (np.cos(t) * u[:, None] + np.sin(t) * v[:, None]),
                    o.data.materials[0],
                )
                items.append((rim, None))
        bpy.data.objects.remove(o, do_unlink=True)
        continue
    # Keep cords at silhouettes. Retain the evaluated shapes of the hardware.
    goal = targets.get(name)
    if name == "Thread":
        goal = max(26, round(len(o.data.vertices) * 0.245))
    for m in o.modifiers:
        if m.type == "SUBSURF":
            m.levels = 0 if name == "Right_hand" else min(1, m.levels)
        if m.type == "BEVEL":
            m.show_viewport = False
    if goal:
        m = o.modifiers.new("Budget", "DECIMATE")
        m.use_collapse_triangulate = True
    items.append((o, goal))
np.save(root / "paths.npy", np.vstack(stitches))
dg = bpy.context.evaluated_depsgraph_get()
for o, goal in items:
    if goal:
        have = len(o.evaluated_get(dg).data.loop_triangles)
        o.modifiers[-1].ratio = min(1.0, goal / have)
dg = bpy.context.evaluated_depsgraph_get()
results = []
for o, goal in items:
    me = bpy.data.meshes.new_from_object(
        o.evaluated_get(dg), depsgraph=dg, preserve_all_data_layers=True
    )
    results.append(me)
for (o, goal), me in zip(items, results):
    o.modifiers.clear()
    o.data = me
    o.vertex_groups.clear()
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.triangulate(bm, faces=list(bm.faces))
    bad = [
        f
        for f in bm.faces
        if f.calc_area() < 0.000002
        or f.calc_area() < 0.0002 * max(e.calc_length() for e in f.edges) ** 2
    ]
    if bad:
        bmesh.ops.delete(bm, geom=bad, context="FACES")
    bm.to_mesh(me)
    bm.free()
    me.update()
    assert len(me.polygons)
    report[o.name] = [len(me.polygons), len(bad)]
    if not me.uv_layers:
        me.uv_layers.new()
    me.uv_layers.active.name = "Pattern"
    for layer in list(me.uv_layers):
        if layer.name != "Pattern":
            me.uv_layers.remove(layer)
    o.select_set(True)
print("Budget", len(items), np.sum(list(report.values()), 0), flush=True)
dump(root / "parts.json", report)
bpy.context.view_layer.objects.active = bpy.data.objects["Bodice"]
bpy.ops.object.join()
ob = bpy.context.object
ob.name = "SM_Ovid_Study"
me = ob.data
print(
    "Joined",
    len(me.polygons),
    [m.name for m in me.materials],
    list(me.color_attributes.keys()),
    list(me.uv_layers.keys()),
    flush=True,
)
bpy.data.orphans_purge(do_recursive=True)
save("low")
