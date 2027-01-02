"""Blender-only utilities for the isolated Ovid still transfer."""

from pathlib import Path
import bpy, sys, json, numpy as np

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here.parent), str(here.parents[1]), str(here.parents[2] / "lib")]
root = Path(sys.argv[sys.argv.index("--") + 1])
root.mkdir(parents=True, exist_ok=True)
package = root / "Ovid"
package.mkdir(exist_ok=True)


def source():
    bpy.ops.wm.read_homefile(
        filepath=str(here.parent / "Ovid_Study.blend"), load_ui=False
    )
    assert not bpy.data.filepath
    bpy.context.scene.unit_settings.scale_length = 0.01


def save(k):
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(
        filepath=str(root / (k + ".blend")),
        copy=True,
        compress=False,
        relative_remap=False,
    )


def restore(k):
    bpy.ops.wm.read_homefile(filepath=str(root / (k + ".blend")), load_ui=False)


def get(a, key, n=1, dtype="f"):
    v = np.empty((len(a), n), dtype)
    a.foreach_get(key, v.ravel())
    return v if n > 1 else v.ravel()


def arrays(me):
    xyz = get(me.vertices, "co", 3)
    ix = get(me.loops, "vertex_index", 1, "i").reshape(-1, 3)
    ids = get(me.polygons, "material_index", 1, "i")
    return xyz, ix, ids


def dump(p, v):
    p.write_text(json.dumps(v, indent=2) + "\n")


def metal():
    sc = bpy.context.scene
    pr = bpy.context.preferences.addons["cycles"].preferences
    try:
        pr.compute_device_type = "METAL"
        pr.get_devices()
        for d in pr.devices:
            d.use = d.type == "METAL"
        sc.cycles.device = "GPU" if any(d.use for d in pr.devices) else "CPU"
    except (TypeError, RuntimeError):
        sc.cycles.device = "CPU"
    print(sc.cycles.device, flush=True)
