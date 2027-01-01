"""Reimport each deliverable, including the actual FBX takes and reduced meshes."""

from pathlib import Path
import sys, json, bpy, numpy as np

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "lib")]
from check_ground import import_fbx
import contact, blkit as bk

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[0]).resolve()
name = out.name
meta = json.loads((out / (name + ".json")).read_text())


def layout(rig):
    return {
        b.name: (b.parent.name if b.parent else None, np.array(b.matrix_local))
        for b in rig.data.bones
    }


def compare(a, b):
    assert a.keys() == b.keys()
    for k, (parent, m) in a.items():
        assert b[k][0] == parent and np.allclose(m, b[k][1], atol=0.002), k


base = None
if name.startswith("Beetle"):
    old = here.parent / "export" / name.lower()
    original = json.loads((old / (name + ".json")).read_text())
    assert meta["clips"].keys() == original["clips"].keys()
    for k, spec in meta["clips"].items():
        assert all(original["clips"][k][j] == v for j, v in spec.items())
    bk.reset()
    base = layout(import_fbx(old / ("SK_" + name + ".fbx"))[0])
results = {}
for lod, total in meta["lods"].items():
    scene = bk.reset()
    rig, (obj,) = import_fbx(
        out / ("SK_" + name + ("" if lod == "LOD0" else "_" + lod) + ".fbx")
    )
    if base is None:
        base = layout(rig)
    compare(base, layout(rig))
    assert (
        len(base) == meta["bones"]
        and bk.tris(obj) == total
        and obj.data.uv_layers.get("Stock")
        and obj.data.color_attributes.get("Wear")
    )
    survey = contact.Survey(obj)
    source, _ = import_fbx(out / ("AS_" + name + ".fbx"))
    acts = {a.name.split("|")[-1]: a for a in bpy.data.actions}
    print("ACTIONS", acts.keys(), flush=True)
    assert acts.keys() == meta["clips"].keys()
    anim = rig.animation_data_create()
    pts = np.empty_like(survey.raw)
    timing = {}
    for k, act in acts.items():
        anim.action = act
        anim.action_slot = act.slots[0]
        start, end = map(round, act.frame_range)
        assert end - start == meta["clips"][k]["frames"], (k, start, end)
        first = None
        for t in np.arange(start, end + 0.1, 0.5):
            scene.frame_set(int(t), subframe=t % 1)
            ob = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
            ob.data.vertices.foreach_get("co", pts.ravel())
            assert np.isfinite(pts).all() and np.allclose(
                np.array(ob.matrix_world), np.eye(4), atol=0.0002
            )
            survey.test(pts, k, t - start)
            if first is None:
                first = pts.copy()
        if meta["clips"][k]["loop"]:
            assert np.max(abs(pts - first)) < 0.015, (k, np.max(abs(pts - first)))
        timing[k] = int((end - start) * 2 + 1)
    survey.report()
    results[lod] = dict(
        samples=survey.total,
        timing=timing,
        min_cm=round(min(survey.z), 5),
        max_cm=round(max(survey.z), 5),
        contacts={
            a + " " + b: sorted("/".join(p) for p in survey.detail[a, b])
            for a, b in survey.count
        },
    )
    print("FINISHED", lod, flush=True)
(out / "checks.json").write_text(json.dumps(results, indent=2) + "\n")
