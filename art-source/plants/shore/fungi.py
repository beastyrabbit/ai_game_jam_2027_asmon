"""Optional shelf fungi. Keep offsets local to the individual tree."""

from mathutils import bvhtree

cap.materials.clear()
fungus = shader("Rust bracket", (0.34, 0.097, 0.028), 0.53)
rings = node("VectorMath", node("TexCoord").outputs["Generated"], (0.49, 0.5, 0.5))
rings.operation = "DISTANCE"
growth = op("SINE", plus(mul(rings.outputs["Value"], 53), mul(turbulence(9), 2.6)))
tone = mix(remap(growth, -1, 1), (0.12, 0.033, 0.01, 1), (0.44, 0.16, 0.048, 1))
setin(
    bs, 0, mix(remap(rings.outputs["Value"], 0.418, 0.47), tone, (0.72, 0.47, 0.23, 1))
)
setin(bs, "Normal", relief(turbulence(2), 0.12))
cap.materials.append(fungus)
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
            z = height + 25 * i
            start = V((sign * 530, -360 + 31 * i, z))
            hit, n, _, _ = wood_faces.ray_cast(
                start, (V((sign * 236, 0, z)) - start).normalized()
            )
            if hit is None:
                continue
            k = spores.uniform(0.58, 1.12) * (1 - 0.11 * i)
            ob = place(
                cap,
                hit - n * 5,
                math.atan2(n.y, n.x),
                k,
                (0, spores.uniform(-0.11, 0.07)),
            )
            ob.parent = tree


add_fungi(trunk, seed)
