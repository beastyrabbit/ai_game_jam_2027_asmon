"""Lightweight family exports, with shared motion sources and two additional runner morphs."""

import sys, json, bpy, numpy as np
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
from carapace02 import bk, variants, delivery, husk02, object_for
import runner, rigkit
from check_ground import import_fbx

kind, dest = sys.argv[sys.argv.index("--") + 1 :][:2]
out = Path(dest).resolve()
out.mkdir(exist_ok=True, parents=True)
name = out.name
art = here.parent
old = "beetle_" + kind.lower()
folder = art / "export" / old
oldname = "Beetle_" + kind
meta = json.loads((folder / (oldname + ".json")).read_text())
morphs = {
    "Reed": dict(scale=0.93, dye=[0.49, 0.79, 0.63]),
    "Flint": dict(scale=1.07, dye=[0.68, 0.78, 1.36]),
}
bk.reset()
_, (reference,) = import_fbx(folder / ("SK_" + oldname + ".fbx"))
xyz = np.array([v.co[:] for v in reference.data.vertices])
bounds = np.array([xyz.min(0), xyz.max(0)])
scene = bk.reset()
mat = [husk02.material(i, out) for i in range(len(husk02.names))]
size = variants.SIZES[kind]
skel = {
    k: (h * size, t * size, up, parent)
    for k, (h, t, up, parent) in runner.skeleton().items()
}
arm = rigkit.armature(skel)
arm.animation_data_create()
with bpy.data.libraries.load(str(art / "beetles" / (old + ".blend")), link=False) as (
    src,
    dst,
):
    dst.actions = src.actions
assert set(bpy.data.actions.keys()) == set(meta["clips"])
for k, v in meta["clips"].items():
    assert round(bpy.data.actions[k].frame_range[1]) == v["frames"]
assert len(skel) == meta["bones"]
report = {
    k: meta[k]
    for k in (
        "bones",
        "clips",
        "additive_local_frame_zero",
        "weak_spot_cm_rest",
        "lip_cm_rest",
    )
    if k in meta
}
report.update(bounds_cm=bounds.tolist(), lods={}, fps=30)
if kind == "Runner":
    report["variants"] = {"Chalk": dict(scale=1, dye=[1, 1, 1]), **morphs}


def sculpt(ob):
    ob.shape_key_add(name="Basis")
    for key in morphs:
        target = ob.shape_key_add(name=key)
        for v in ob.data.vertices:
            g = ob.vertex_groups[max(v.groups, key=lambda x: x.weight).group].name
            if not g.startswith("vane"):
                continue
            x, y, z = v.co
            a = np.clip((z - 92) / 68, 0, 1)
            s = np.sign(y)
            if key == "Reed":
                d = np.array([23, 9 * s, -22]) * a**1.4
            else:
                d = np.array([7, 13 * s, 6]) * a + np.array([3, 5 * s, 2]) * a * np.sin(
                    0.22 * x + 0.13 * y
                )
            target.data[v.index].co = np.clip(v.co[:] + d, *bounds)


for lod, limit in enumerate([19980 if kind == "Runner" else 24980, 9700, 4370, 1390]):
    file = "SK_" + name + ("_LOD" + str(lod) if lod else "")
    ob = object_for(kind, lod, file, mat)
    ob.name = file
    coords = np.array([v.co[:] for v in ob.data.vertices])
    # Preserve the support envelope and the extremes used for targeting.
    directions = np.array(
        [
            [np.cos(a), np.sin(a), z]
            for a in np.linspace(0, 2 * np.pi, 20)
            for z in (-1, -0.35, 0.35, 1)
        ]
        + np.eye(3).tolist()
        + (-np.eye(3)).tolist()
    )
    points = coords[np.unique(np.argmax(coords @ directions.T, axis=0))]
    delivery.decimate(ob, limit)
    delivery.limit_weights(ob)
    pts = np.array([v.co[:] for v in ob.data.vertices])
    for q in points:
        j = int(np.sum((pts - q) ** 2, axis=1).argmin())
        pts[j] = q
    if not lod:
        for i in range(3):
            pts[pts[:, i].argmin(), i] = bounds[0, i]
            pts[pts[:, i].argmax(), i] = bounds[1, i]
    pts = np.clip(pts, *bounds)
    ob.data.vertices.foreach_set("co", pts.astype("f").ravel())
    ob.data.update()
    ob.data.validate()
    ob.data.update()
    assert bk.tris(ob) <= limit
    if kind == "Runner":
        sculpt(ob)
    rigkit.bind(ob, arm)
    report["lods"]["LOD" + str(lod)] = bk.tris(ob)
    delivery.fbx(str(out / (file + ".fbx")), [arm, ob], {"MESH", "ARMATURE"})
    if lod:
        ob.hide_set(True)
        ob.hide_render = True
bpy.ops.object.select_all(action="DESELECT")
arm.select_set(True)
bpy.context.view_layer.objects.active = arm
# Keep both boundaries of each varying channel. Blender's all-actions exporter
# otherwise writes endpoints even for identity scale/translation on every bone.
from io_scene_fbx import fbx_utils

original = fbx_utils.AnimationCurveNodeWrapper.simplify


def compact(self, fac, step, force_keep=False):
    original(self, fac, step, False)
    for row, values, default in zip(
        self._frame_write_mask_array, self._frame_values_array, self.default_values
    ):
        if np.max(abs(values - default)) < 0.00008:
            row[:] = False
        else:
            row[0] = row[-1] = True


fbx_utils.AnimationCurveNodeWrapper.simplify = compact
bpy.ops.export_scene.fbx(
    filepath=str(out / ("AS_" + name + ".fbx")),
    use_selection=True,
    object_types={"ARMATURE"},
    add_leaf_bones=False,
    axis_forward="-Z",
    axis_up="Y",
    bake_anim=True,
    bake_anim_use_all_actions=True,
    bake_anim_use_nla_strips=False,
    bake_anim_use_all_bones=False,
    bake_anim_force_startend_keying=False,
    bake_anim_simplify_factor=0.001,
    path_mode="STRIP",
)
fbx_utils.AnimationCurveNodeWrapper.simplify = original
rigkit.play(arm, bpy.data.actions["Idle"])
scene.frame_set(0)
scene.frame_start = 0
scene.frame_end = 144
scene.render.filepath = "//"
bpy.data.libraries.write(
    str(out / (name + ".blend")),
    {scene, *bpy.data.actions},
    path_remap="NONE",
    fake_user=True,
    compress=True,
)
report["fbx_bytes"] = {p.name: p.stat().st_size for p in sorted(out.glob("*.fbx"))}
(out / (name + ".json")).write_text(json.dumps(report, indent=2) + "\n")
print(report["lods"], report["fbx_bytes"], flush=True)
