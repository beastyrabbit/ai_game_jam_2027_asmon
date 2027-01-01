"""Check packed sources, skeleton motion, bounds and surface mapping after a rebuild.
Argument: source directory.
"""

import os, sys
import bpy
import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib"))
import rigkit

(root,) = sys.argv[sys.argv.index("--") + 1 :]


def open_source(path, kind):
    bpy.ops.wm.open_mainfile(filepath=os.path.abspath(path))
    name = "SK_Beetle_" + kind + "_LOD"
    objects = [bpy.data.objects[name + str(i)] for i in range(4)]
    assert len([im for im in bpy.data.images if im.packed_file and tuple(im.size) == (2048, 2048)]) == 3
    arm = bpy.data.objects["Armature"]
    assert len(arm.data.bones) == 51
    for o in objects:
        uv = o.data.uv_layers.active
        a = np.empty(2 * len(uv.data), "f")
        uv.data.foreach_get("uv", a)
        assert np.isfinite(a).all() and a.min() >= 0 and a.max() <= 1
    return arm, objects


def vertices(me):
    coords = np.empty(len(me.vertices) * 3, "f")
    me.vertices.foreach_get("co", coords)
    return coords.reshape(-1, 3)


def motion_data(arm, ob):
    scene = bpy.context.scene
    result = {}
    for act in list(bpy.data.actions):
        rigkit.play(arm, act)
        poses = []
        zmin = 0
        for frame in range(int(act.frame_range[1]) + 1):
            scene.frame_set(frame)
            poses.append([np.array(b.matrix) for b in arm.pose.bones])
            dg = bpy.context.evaluated_depsgraph_get()
            xyz = vertices(ob.evaluated_get(dg).data)
            assert np.isfinite(xyz).all()
            zmin = min(zmin, xyz[:, 2].min())
        result[act.name] = np.array(poses)
        assert zmin > -0.05, (ob.name, act.name, zmin)
        if act.use_cyclic or act.name in ("Blink", "Snap"):
            np.testing.assert_allclose(poses[0], poses[-1], atol=0.001)
        print("MOTION", ob.name, act.name, len(poses), "minimum Z", round(float(zmin), 2))
    return result


for kind in ["Runner", "Spitter", "Porter"]:
    arm, obs = open_source(os.path.join(root, "beetle_" + kind.lower() + ".blend"), kind)
    xyz = vertices(obs[0].data)
    print("BOUNDS", kind, xyz.min(0), xyz.max(0))
    now = motion_data(arm, obs[0])
    for side in "lr":
        for key, clip in [("lid_", "Blink"), ("tusk_", "Snap")]:
            idx = arm.pose.bones.find(key + side)
            assert idx >= 0 and np.abs(now[clip][:, idx] - now[clip][0, idx]).max() > 0.1
        for position in ("front", "mid", "rear"):
            for i in range(3):
                bone = arm.pose.bones[f"{position}_toe{i}_{side}"]
                assert bone.parent.name == f"{position}_foot_{side}"
                rigkit.play(arm, bpy.data.actions["Walk"])
                angles = []
                for frame in range(29):
                    bpy.context.scene.frame_set(frame)
                    angles.append(bone.rotation_quaternion.angle)
                assert max(angles) - min(angles) > 0.05
    if kind == "Spitter":
        # No triangle may bridge the moving halves of the throat.
        for ob in obs:
            valves = {ob.vertex_groups["tusk_" + s].index for s in "lr"}
            groups = [{g.group for g in v.groups} & valves for v in ob.data.vertices]
            for poly in ob.data.polygons:
                assert len(set.union(*(groups[v] for v in poly.vertices))) < 2, (ob.name, poly.index)
        index = arm.pose.bones.find("organ")
        assert np.linalg.det(now["Spit"][24, index, :3, :3]) > 2.5
    if kind == "Porter":
        assert "RamStuck" in now
    print("PASS", kind)
