"""Measure the deformed FBX geometry of whole characters in centimetres.

Run at the end of export verification, since the importer clears the scene.
Blender -b --factory-startup --python-exit-code 1 -P check_ground.py -- EXPORT_DIR ...
"""

import json
from pathlib import Path
import sys

import bpy
import numpy as np

MAX_DEPTH_CM = 2.0


def import_fbx(path):
    before = set(bpy.context.scene.objects)
    bpy.ops.import_scene.fbx(filepath=str(path))
    added = set(bpy.context.scene.objects) - before
    (arm,) = [ob for ob in added if ob.type == "ARMATURE"]
    return arm, [ob for ob in added if ob.type == "MESH"]


def lowest_z(ob, graph, coords):
    obj = ob.evaluated_get(graph)
    obj.data.vertices.foreach_get("co", coords.ravel())
    # The scene is in cm. Account for object translation, rotation and scale.
    x, y, z, offset = obj.matrix_world[2]
    height = coords[:, 0] * x + coords[:, 1] * y + coords[:, 2] * z + offset
    return float(height.min())


def check_character(root, name, data):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.scale_length = 0.01
    scene.render.fps = 30
    models = {}
    for lod in data["lods"]:
        suffix = "" if lod == "LOD0" else "_" + lod
        arm, parts = import_fbx(root / f"SK_{name}{suffix}.fbx")
        if not parts or any(not obj.data.vertices for obj in parts):
            raise ValueError(f"{name} {lod}: no geometry")
        models[lod] = arm, [(obj, np.empty((len(obj.data.vertices), 3), "f")) for obj in parts]
    if not models or not data["clips"]:
        raise ValueError(f"{name}: missing models or clips")

    total = 0
    failures = []
    for clip in data["clips"]:
        source, _ = import_fbx(root / f"AS_{name}_{clip}.fbx")
        action = source.animation_data.action
        first, last = map(round, action.frame_range)
        # Beetle loops include the repeated end key. Fit counts both endpoints.
        spec = data["clips"][clip]
        count = spec["frames"] + 1 if isinstance(spec, dict) else spec
        if last - first + 1 != count:
            raise ValueError(f"{name} {clip}: expected {count} frames, got {last - first + 1}")
        for lod, (arm, _) in models.items():
            if set(arm.data.bones.keys()) != set(source.data.bones.keys()):
                raise ValueError(f"{name} {lod} {clip}: incompatible skeleton")
            animation = arm.animation_data_create()
            animation.action = action
            animation.action_slot = source.animation_data.action_slot
        samples = 2 * (last - first) + 1
        minima = dict.fromkeys(models, (float("inf"), 0, ""))
        for i in range(samples):
            scene.frame_set(first + i // 2, subframe=(i % 2) * 0.5)
            graph = bpy.context.evaluated_depsgraph_get()
            for lod, (_, parts) in models.items():
                for obj, coords in parts:
                    z = lowest_z(obj, graph, coords)
                    if not np.isfinite(z):
                        raise ValueError(f"{name} {lod} {clip} frame {i / 2:g}, {obj.name}: invalid coordinates")
                    if z < minima[lod][0]:
                        minima[lod] = (z, i / 2, obj.name)
        print("GROUND", name, clip, samples, {k: round(v[0], 5) for k, v in minima.items()}, flush=True)
        for lod, (z, frame, part) in minima.items():
            if z < -MAX_DEPTH_CM:
                failures.append(f"{name} {lod} {clip} frame {frame:g}, {part}: Z {z:.5f} cm")
        total += samples * len(models)
        bpy.data.objects.remove(source, do_unlink=True)
    if failures:
        raise ValueError(f"Ground penetration exceeds {MAX_DEPTH_CM:g} cm:\n" + "\n".join(failures))
    print("PASS GROUND", name, total, "samples", flush=True)


def check_export(directory):
    root = Path(directory).resolve()
    if not root.is_dir():
        raise FileNotFoundError(root)
    # The optional individual modules are already included in the complete character.
    found = {f.name for f in root.glob("*.fbx") if f.name.startswith(("AS_", "SK_"))}
    if not found:
        if any(root.glob("SM_*.fbx")):
            return
        raise ValueError(f"No FBX export in {root.name}")
    if root.name == "modules" and (root / "sizes.json").exists() and not any(root.glob("AS_*.fbx")):
        return
    for path in sorted(root.glob("*.json")):
        if path.stem == "sizes":
            continue
        data = json.loads(path.read_text())
        if "lods" not in data and "clips" not in data:
            continue
        # Held equipment uses the grip, not the floor, as its origin.
        if path.stem in ("Pistol", "Rifle", "Patience", "Schleuse"):
            return
        expected = {f"AS_{path.stem}_{key}.fbx" for key in data["clips"]}
        expected.update(f"SK_{path.stem}{'' if lod == 'LOD0' else '_' + lod}.fbx" for lod in data["lods"])
        if expected != found:
            raise ValueError(f"{path.stem}: FBX and manifest differ: {sorted(expected ^ found)}")
        check_character(root, path.stem, data)
        return
    raise ValueError(f"No character manifest in {root.name}")


if __name__ == "__main__":
    for directory in sys.argv[sys.argv.index("--") + 1 :]:
        check_export(directory)
