"""Round-trip the actual exports and compare on the runtime skeleton."""

import sys, json
from mathutils.bvhtree import BVHTree
from pathlib import Path
import bpy
import numpy as np
from mathutils import Vector as V

here = Path(__file__).resolve().parent
src = here.parents[1]
sys.path[:0] = [str(here.parent), str(src / "lib")]
from check_ground import import_fbx
import kit, spare, blkit as bk, rigkit

out = Path(sys.argv[-1])
root = out / "ovid"
j = json.loads((root / "Ovid.json").read_text())
bpy.ops.wm.open_mainfile(filepath=str(out / "Ovid.blend"))
sc = bpy.context.scene
ref = bpy.data.objects["Armature"]
report = {}
models = []
_, joint, ring, _, _ = next(kit.seam_rows())
for i, lod in enumerate(j["lods"]):
    suffix = f"_{lod}" if i else ""
    arm, obs = import_fbx(root / f"SK_Ovid{suffix}.fbx")
    models.append(arm)
    if i == 0:
        body = next(o for o in obs if o.name.startswith("Ovid_Body"))
        can = next(o for o in obs if o.name.startswith("Ovid_Censer"))
    assert set(arm.data.bones.keys()) == set(ref.data.bones.keys())
    for k, (h, t, _, p) in spare.skeleton().items():
        b = arm.data.bones[k]
        assert (b.head_local - V(h)).length < 0.003 and (
            b.parent.name if b.parent else None
        ) == p, k
    for ob in obs:
        key = ob.name.split(".")[0]
        assert bk.tris(ob) == j["lods"][lod][key]
        assert ob.data.uv_layers and ob.data.color_attributes.get("Workshop")
        if key.startswith(("Ovid_Head", "Ovid_Body")):
            points = np.array(
                [
                    v.co[:]
                    for v in ob.data.vertices
                    if len(v.groups) == 1
                    and ob.vertex_groups[v.groups[0].group].name == joint
                ]
            )
            assert (
                max(np.min(np.linalg.norm(points - a, axis=1)) for a in np.array(ring))
                < 0.001
            )
print("PASS neck, materials and Spare", flush=True)


class Surface:
    def __init__(self, ob, bone=None):
        self.ob = ob
        self.v = np.empty((len(ob.data.vertices), 3), dtype="f")
        ob.data.calc_loop_triangles()
        self.faces = np.empty((len(ob.data.loop_triangles), 3), dtype="i")
        ob.data.loop_triangles.foreach_get("vertices", self.faces.ravel())
        if bone:
            keep = np.array(
                [
                    any(ob.vertex_groups[g.group].name == bone for g in v.groups)
                    for v in ob.data.vertices
                ]
            )
            self.faces = self.faces[keep[self.faces].all(axis=1)]

    def tree(self, dg, transform=None):
        self.ob.evaluated_get(dg).data.vertices.foreach_get("co", self.v.ravel())
        v = self.v
        if transform is not None:
            v = v @ np.array(transform.to_3x3()).T + np.array(transform.translation)
        return BVHTree.FromPolygons(v.tolist(), self.faces.tolist(), all_triangles=True)


robe = Surface(body)
censer = Surface(can, "censer")
weapon, parts = import_fbx(src / "export/patience/SK_Patience.fbx")
dg = bpy.context.evaluated_depsgraph_get()
stock = [Surface(o).tree(dg) for o in parts]
hits = []
for name, count in j["clips"].items():
    rig, meshes = import_fbx(root / ("AS_Ovid_" + name + ".fbx"))
    ac = rig.animation_data.action
    start, stop = map(round, ac.frame_range)
    assert stop - start + 1 == count and not meshes
    ac.use_fake_user = True
    arm = models[0]
    for b in arm.pose.bones:
        b.matrix_basis.identity()
    arm.animation_data_create()
    rigkit.play(arm, ac)
    rigkit.play(ref, bpy.data.actions[name])
    worst = 0
    rotation = 0
    peak = None
    for f in range(count):
        sc.frame_set(f)
        expect = {b.name: b.matrix.copy() for b in ref.pose.bones}
        sc.frame_set(start + f)
        dg = bpy.context.evaluated_depsgraph_get()
        if name == "Offer":
            if f <= 61:
                b = arm.pose.bones["offer"]
                tree = robe.tree(dg, b.bone.matrix_local @ b.matrix.inverted())
                if any(tree.overlap(t) for t in stock):
                    hits.append((name, f))
        elif robe.tree(dg).overlap(censer.tree(dg)):
            hits.append((name, f))
        for b in arm.pose.bones:
            rotation = max(
                rotation,
                max(
                    abs(x)
                    for row in (expect[b.name].to_3x3() - b.matrix.to_3x3())
                    for x in row
                ),
            )
            d = (expect[b.name].translation - b.head).length
            if d > worst:
                worst = d
                peak = (f, b.name)
    print(name, start, stop, worst, peak, flush=True)
    report[name] = dict(
        max_joint_cm=round(worst, 6), max_basis_error=round(rotation, 6), frames=count
    )
    assert worst < 0.02 and rotation < 0.002, (name, worst, rotation)
print("Intersections", hits)
assert not hits
report.update(
    neck_vertices_per_side=len(ring),
    lods=len(models),
    spare_bones=len(spare.skeleton()),
    censer_frames=sum(j["clips"].values()) - j["clips"]["Offer"],
    weapon_frames=62,
    intersections=hits,
)
assert j["bytes"] == {
    p.name: p.stat().st_size for p in root.iterdir() if p.suffix in (".fbx", ".png")
}
(root / "checks.json").write_text(json.dumps(report, indent=2) + "\n")
print(report)
