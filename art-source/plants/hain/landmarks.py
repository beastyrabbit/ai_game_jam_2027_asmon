with bpy.data.libraries.load(str(src / "Wahrzeichen.blend"), link=False) as (a, b):
    b.meshes = ["SM_Totholz_LOD1"]
site = read(base / "Wahrzeichen/Standort.json")
place(b.meshes[0], local(site["cm"])).rotation_euler.z = -radians(site["yaw"])
if roof:
    with bpy.data.libraries.load(str(src / "Brustwehr.blend"), link=False) as (a, b):
        b.meshes = ["Bank_Salt", "Bank_Rust", "Bank_Beacon"]
    for i in range(-5, 6):
        rail = place(b.meshes[i % 2], (i * 86, -2375, 2400))
        if i == -1:
            place(b.meshes[2], (i * 86, -2371, 2465))
ridge = bpy.data.materials.new("Cliffs")
ridge.use_nodes = True
ridge.node_tree.nodes["Principled BSDF"].inputs[0].default_value = (
    0.064,
    0.102,
    0.129,
    1,
)


def cliffs(x, y):
    v = noise.fractal(V((x / 12600, y / 17100, 0.74)), 1, 2.1, 5)
    return -2900 + min(1, max(0, (-y - 52000) / 24000)) * (
        8500 + v * 7800 - 5200 * max(0, 1 - abs(x + 0.19 * y) / 23600)
    )


patch("Ridge", -160000, -155000, 900, 360, 120, cliffs, ridge)
