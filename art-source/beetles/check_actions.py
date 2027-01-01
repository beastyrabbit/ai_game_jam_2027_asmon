"""Compare the effective per-bone transforms of imported FBX clips with the Blender sources.

Blender -P check_actions.py -- SOURCE_DIR EXPORT_DIR
"""

import json
import os
import sys
from pathlib import Path

import bpy
import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "lib"))
import rigkit
from check_ground import check_export


def sample(arm, action):
    rigkit.play(arm, action)
    bones = sorted(arm.pose.bones, key=lambda b: b.name)
    rest = np.linalg.inv(np.array([b.bone.matrix_local for b in bones]))
    frames = []
    first, last = map(round, action.frame_range)
    for frame in range(first, last + 1):
        bpy.context.scene.frame_set(frame)
        frames.append(np.array([b.matrix for b in bones]) @ rest)
    return [b.name for b in bones], np.array(frames)


source, export = [Path(p).resolve() for p in sys.argv[sys.argv.index("--") + 1 :]]
for kind in ("Runner", "Spitter", "Porter"):
    key = "beetle_" + kind.lower()
    root = export / key
    with (root / f"Beetle_{kind}.json").open() as meta:
        data = json.load(meta)
    bpy.ops.wm.open_mainfile(filepath=str(source / (key + ".blend")))
    originals = {act.name: sample(bpy.data.objects["Armature"], act) for act in list(bpy.data.actions)}
    assert set(originals) == data["clips"].keys()
    for name, (bones, expected) in originals.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        s = bpy.context.scene
        s.render.fps = 30
        s.unit_settings.scale_length = 0.01
        bpy.ops.import_scene.fbx(filepath=str(root / f"AS_Beetle_{kind}_{name}.fbx"))
        (arm,) = [o for o in s.objects if o.type == "ARMATURE"]
        keys, actual = sample(arm, arm.animation_data.action)
        assert keys == bones
        assert actual.shape == expected.shape, (kind, name, actual.shape, expected.shape)
        error = np.abs(actual - expected)
        print("COMPARE", kind, name, len(actual), np.max(error[..., :3]), np.max(error[..., 3]), flush=True)
        np.testing.assert_allclose(actual[..., :3], expected[..., :3], atol=0.0001)
        np.testing.assert_allclose(actual[..., 3], expected[..., 3], atol=0.02)
    check_export(root)
