"""Optional shelf fungi. Keep offsets local to the individual tree."""

from mathutils import bvhtree

exec((src / "bracket_material.py").read_text())
cap.materials.clear()
cap.materials.append(bracket_material("//../../export/plants/detail/"))
sc.view_layers[0].update()
wood_faces = bvhtree.BVHTree.FromPolygons(
    [v.co for v in hollow.vertices],
    [p.vertices[:] for p in hollow.polygons if p.material_index == 0],
)
seed = int(
    next((arg.split("=")[1] for arg in sys.argv if arg.startswith("spores=")), "27")
)


def add_fungi(tree, seed):
    if not seed:
        return
    spores = random.Random(seed)
    for sign in (1, -1):
        height = spores.uniform(504, 848)
        for i in range(spores.randint(2, 4)):
            z = height + 31 * i
            start = V((sign * 500, -385 + 79 * i, z))
            hit, n, _, _ = wood_faces.ray_cast(
                start, (V((sign * 236, 0, z)) - start).normalized()
            )
            if hit is None:
                continue
            k = spores.uniform(0.58, 1.12) * (1 - 0.13 * i)
            ob = place(
                cap,
                hit - n * 5,
                math.atan2(n.y, n.x) + 0.16 * math.sin(5 * i + sign),
                (
                    k * (0.79 + 0.16 * math.cos(3 * i + sign)),
                    k * (0.9 + 0.18 * math.sin(4 * i + sign)),
                    k * 0.85,
                ),
                (0, spores.uniform(-0.11, 0.07)),
            )
            ob.parent = tree


if "legacy" in sys.argv:
    add_fungi(trunk, seed)
