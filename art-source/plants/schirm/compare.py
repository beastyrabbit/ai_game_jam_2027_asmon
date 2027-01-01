"""Use identical world, lens, light and camera position in each pair."""

from pathlib import Path
import bpy, sys, random
from math import sin, cos
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree

src = Path(__file__).resolve().parents[1]
cache = Path(sys.argv[-1]).resolve()
bpy.ops.wm.open_mainfile(filepath=str(src / "shore/Ufer.blend"), load_ui=False)
sc = bpy.context.scene
for o in sc.objects:
    o.hide_render = True
wood = next(o for o in sc.objects if o.name.startswith("SM_Nah_Hohlstamm_"))
root = next(o for o in sc.objects if o.name.startswith("SM_Nah_Wurzel_"))
material = wood.data.materials[0]
exec((src / "schirm/bark.py").read_text())
family = sys.argv[sys.argv.index("compact") + 1] if "compact" in sys.argv else "Schirm"
with bpy.data.libraries.load(str(cache / (family + ".blend")), link=False) as (a, b):
    b.meshes = [f"SM_{family}_{piece}_LOD0" for piece in ("Stamm", "Wurzel")]


def place(mesh):
    obj = bpy.data.objects.new("Test", mesh)
    sc.collection.objects.link(obj)
    return obj


trees = {
    family: [place(m) for m in b.meshes],
    "Referenz": [place(wood.data), place(root.data)],
}
for o in trees[family]:
    o.data.materials[0] = material
soil = place(bpy.data.meshes["Shore"].copy())
soilmat = soil.data.materials[0].copy()
soil.data.materials[0] = soilmat
bs = soilmat.node_tree.nodes["Principled BSDF"]
for key, value in [("Roughness", 0.86), ("Specular IOR Level", 0.16)]:
    socket = bs.inputs[key]
    for wire in list(socket.links):
        soilmat.node_tree.links.remove(wire)
    socket.default_value = value
from mathutils import noise


def elevation(x, y):
    p = V((x / 102, y / 102, 1))
    return (
        2.85
        + 4.4 * noise.noise(p)
        + 1.5 * noise.noise(p * 4.77)
        + 0.85 * noise.noise(p * 14)
    )


for v in soil.data.vertices:
    x, y, z = v.co
    v.co.z = elevation(x, y)
for i in range(-4, 5):
    for j in range(0, 7):
        if i or j:
            place(soil.data).location = (i * 1000, j * 1000, -2)
# Shared wetland litter adds scale at the contact line.
scatter = random.Random(437)
for i in range(640):
    x, y = scatter.uniform(-440, 440), scatter.uniform(-193, 425)
    k = scatter.randrange(3)
    leaf = place(bpy.data.meshes[("moss_01" if i % 9 else "bark_debris_01") + str(k)])
    leaf.location = (x, y, elevation(x, y) - 0.25)
    leaf.rotation_euler.z = scatter.random() * 6.28
    leaf.scale = (scatter.uniform(0.62, 1.24),) * 3
sky = next(n for n in sc.world.node_tree.nodes if n.type == "TEX_SKY")
sky.sun_rotation = 3.8
camera = sc.objects["Ufer"]
sc.camera = camera
sc.cycles.samples = 6 if "draft" in sys.argv else 24
sc.render.resolution_x, sc.render.resolution_y = (
    (630, 510) if "draft" in sys.argv else (1120, 910)
)
sc.view_settings.exposure = -3.11
for key, pair in trees.items():
    if "only" in sys.argv and key not in sys.argv:
        continue
    for other, objs in trees.items():
        for o in objs:
            o.hide_render = other != key
    rng = random.Random(44)
    moss = []
    for f in pair[1].data.polygons:
        if (
            f.normal.z > 0.42
            and 6 < f.center.z < 58
            and rng.random() < 0.114
            and sin(f.center.x * 0.15) + cos(f.center.y * 0.27) > 0.26
        ):
            m = place(bpy.data.meshes["moss_01" + str(rng.randrange(3))])
            m.parent = pair[1]
            m.location = f.center - V((0, 0, 0.38))
            m.rotation_euler.z = rng.random() * 6.28
            m.scale = (rng.uniform(0.52, 1.31),) * 3
            moss.append(m)
    for name, height, distance, lens in [("Fuss", 116, 300, 20), ("Haut", 338, 50, 40)]:
        m = pair[int(key == "Referenz" and name == "Fuss")].data
        tree = BVHTree.FromPolygons(
            [v.co for v in m.vertices],
            [p.vertices[:] for p in m.polygons if p.material_index == 0],
        )
        x = (
            (28 if key == "Schirm" else 177)
            if name == "Fuss"
            else (-6 if key == "Schirm" else 116)
        )
        hit = tree.ray_cast(V((x, -950, height)), V((0, 1, 0)))[0]
        if hit is None:
            hit = next(
                pt
                for dx in range(1, 151)
                for sign in (-1, 1)
                if (
                    pt := tree.ray_cast(V((x + sign * dx, -950, height)), V((0, 1, 0)))[
                        0
                    ]
                )
                is not None
            )
        assert abs(hit.z - height) < 0.001
        for o in pair:
            o.location = (-hit.x, -hit.y, 0)
        camera.location = (0, -distance, hit.z)
        camera.rotation_euler = V((0, 1, 0)).to_track_quat("-Z", "Y").to_euler()
        camera.data.lens = lens
        label = "Hohl" if key == "Referenz" else key
        sc.render.filepath = str(cache / (label + name + ".png"))
        print(key, name, hit, flush=True)
        bpy.ops.render.render(write_still=True)

    for m in moss:
        m.hide_render = True
