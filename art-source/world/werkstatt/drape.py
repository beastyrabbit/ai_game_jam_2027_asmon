"""Simulate one oily wipe on the rounded bench edge, save the settled surface."""

import sys
from pathlib import Path

import bpy
import numpy as np


def settle(root):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    bpy.ops.mesh.primitive_cube_add(size=1, location=(-1.25, 0.84, 0.994))
    table = bpy.context.object
    table.dimensions = (2.65, 1.012, 0.132)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bevel = table.modifiers.new("Edge", "BEVEL")
    bevel.width = 0.009
    bevel.segments = 4
    table.modifiers.new("Contact", "COLLISION")
    table.collision.thickness_outer = 0.002
    table.collision.cloth_friction = 38
    n, m = 35, 55
    u, v = np.meshgrid(np.linspace(-0.5, 0.5, n), np.linspace(-0.5, 0.5, m))
    x = -0.989 + u * 0.284 + v * 0.046
    y = 0.369 + v * 0.521 - u * 0.054
    z = 1.145 + 0.024 * np.sin(15 * u + 5 * v) + 0.009 * np.sin(28 * u - 13 * v) + 0.048 * u
    z = 1.065 + (z - 1.065) * np.clip((0.56 - y) * 10, 0, 1)
    mesh = bpy.data.meshes.new("Wipe")
    mesh.from_pydata(
        np.stack((x, y, z), axis=-1).reshape(-1, 3).tolist(),
        [],
        [(a, a + 1, a + n + 1, a + n) for a in range(n * (m - 1)) if a % n < n - 1],
    )
    obj = bpy.data.objects.new("Rag", mesh)
    scene.collection.objects.link(obj)
    cloth = obj.modifiers.new("Drop", "CLOTH")
    cfg = cloth.settings
    anchor = obj.vertex_groups.new(name="Resting seam")
    anchor.add([k for k, y0 in enumerate(y.ravel()) if y0 > 0.56], 1.0, "REPLACE")
    cfg.vertex_group_mass = anchor.name
    cfg.quality = 9
    cfg.mass = 0.26
    cfg.bending_stiffness = 0.085
    cfg.air_damping = 2
    cfg.tension_stiffness = 33
    cfg.compression_stiffness = 28
    col = cloth.collision_settings
    col.collision_quality = 4
    col.distance_min = 0.002
    col.use_self_collision = True
    col.self_distance_min = 0.003
    for frame in range(1, 61):
        scene.frame_set(frame)
        deps = bpy.context.evaluated_depsgraph_get()
        points = np.array([v.co[:] for v in obj.evaluated_get(deps).data.vertices]).reshape(m, n, 3)
        if frame % 10 == 0:
            print(frame, points.min((0, 1)), points.max((0, 1)), flush=True)
    assert 0.64 < points[:, :, 2].min() < 0.98 and 1.06 < points[:, :, 2].max() < 1.14
    np.save(root / "hoch" / "Drape.npy", points)


if __name__ == "__main__":
    settle(Path(sys.argv[-1]))
