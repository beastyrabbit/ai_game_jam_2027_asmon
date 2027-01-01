"""Run inside Blender with -- export_root source_root preview_root."""

import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "lib"), HERE]
import bpy
import numpy as np
from mathutils import Matrix
import blkit as bk, hardkit as h, fieldkit, rigkit, delivery, sidearms, mounts

out, src, show = sys.argv[sys.argv.index("--") + 1 :]
for path in (out, src, show):
    os.makedirs(path, exist_ok=True)


def motion(keys, rifle):
    def pose(frame, reload):
        def mix(*pairs):
            return np.interp(frame, *zip(*pairs))

        f = {k: np.eye(4) for k in keys}
        if reload:
            v = mix((0, 0), (4, 0), (14, 1), (24, 1), (34, 0))
            f["magazine"][:3, 3] = np.array([2.5 if rifle else -4.7, 0, -20]) * v
            pull = mix((0, 0), (34, 0), (40, 1), (44, 0))
        else:
            pull = mix((0, 0), (1, 1), (3 if rifle else 5, 0))
            p = Matrix.Translation((4, 0, 0))
            f["trigger"] = np.array(p @ Matrix.Rotation(0.27 * pull, 4, "Y") @ p.inverted())
        f["bolt" if rifle else "slide"][0, 3] = -(4.8 if rifle else 3.6) * pull
        return f

    return {
        "Fire": [pose(i, False) for i in range(4 if rifle else 7)],
        "Reload": [pose(i, True) for i in range(46)],
    }


for name, fn, de in [("Rifle", sidearms.rifle, "gewehr"), ("Pistol", sidearms.pistol, "pistole")]:
    scene = bk.reset()
    mat = fieldkit.surface(os.path.join(out, "field"))
    rifle = name == "Rifle"
    pieces = fn(h.materials())
    heads = [(0, 0, 0), (15, 0, -3) if rifle else (-3, 0, -1), (4, 0, 6), (4, 0, 0)]
    keys = ["root", "magazine", "bolt" if rifle else "slide", "trigger"]
    skel = {}
    for o, k, a in zip(pieces, keys, heads):
        fieldkit.coat(o, mat)
        o.vertex_groups.new(name=k).add(range(len(o.data.vertices)), 1, "REPLACE")
        skel[k] = (a, (a[0] + 2, 0, a[2]), (0, 0, 1), None if k == "root" else "root")
    x0, x1, d, z0, z1 = sidearms.WINDOW[rifle]
    # Opposite winding on the far side. U starts at the muzzle on both.
    window = fieldkit.gauge(
        "Ammo_" + name,
        [
            [(x1, d, z0), (x0, d, z0), (x0, d, z1), (x1, d, z1)],
            [(x1, -d, z1), (x0, -d, z1), (x0, -d, z0), (x1, -d, z0)],
        ],
        (1, 0.068, 0.012),
    )
    window.vertex_groups.new(name="root").add(range(8), 1, "REPLACE")
    pieces.append(window)
    arm = rigkit.armature(skel)
    metadata = {"muzzle_cm": [59, 0, 4.96] if rifle else [21.04, 0, 5.03], "grip_cm": [0, 0, 0]}
    if rifle:
        metadata.update(mounts.attach(arm, mounts.rifle()))
    delivery.export_set(
        os.path.join(out, name.lower()),
        name,
        arm,
        pieces,
        motion(keys, rifle),
        (1, 0.52, 0.24, 0.1),
        metadata,
    )
    scene.render.filepath = "//"
    bpy.data.libraries.write(
        os.path.join(src, name.lower() + ".blend"), {scene, *bpy.data.actions}, fake_user=True, compress=True
    )
    bk.studio((1440, 820), samples=16, floor=False, bg=(0.20, 0.225, 0.26), strength=0.66, sun=3.0)
    c, size = ((15, 0, -3), 101) if rifle else ((6, 0, -1.8), 42)
    # Long soft highlights reveal the different finishes and the bevels in a still.
    from mathutils import Vector

    for pos, power, area, color in [
        ((12, 49, 58), 43500, 55, (1, 0.87, 0.71)),
        ((-18, -43, 27), 31500, 42, (0.73, 0.84, 1)),
    ]:
        lamp = bpy.data.lights.new("Softbox", "AREA")
        lamp.energy, lamp.color = power, color
        lamp.shape, lamp.size, lamp.size_y = "RECTANGLE", area, 14
        obj = bpy.data.objects.new("Softbox", lamp)
        scene.collection.objects.link(obj)
        obj.location = pos
        obj.rotation_euler = (Vector(c) - obj.location).to_track_quat("-Z", "Y").to_euler()
    ps = []
    for i, (dx, dy, dz) in enumerate([(0, 2, 0.07), (1.3, 1.66, 0.79), (-1.3, -1.55, 1.02), (0, -2, 0)]):
        if i == 1:
            window.data.materials[0].node_tree.nodes["Fill"].outputs[0].default_value = 0.68
        if i == 3:
            window.data.materials[0].node_tree.nodes["Fill"].outputs[0].default_value = 0
            scene.frame_set(18)
            c = (15, 0, -13) if rifle else (4, 0, -11)
            size = 108 if rifle else 80
        bk.camera(
            (c[0] + dx * size, dy * size, c[2] + dz * size),
            c,
            lens=66 if not rifle else 78,
            ortho=size if not dx else None,
        )
        path = os.path.join(show, f"{de}_{i}.png")
        bk.shot(path)
        ps.append(path)
    bk.sheet(ps, os.path.join(show, de + "_color.png"))
