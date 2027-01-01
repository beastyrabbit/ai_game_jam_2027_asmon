# Rebuild the previous bank with its own textures, ground cover and water.
with bpy.data.libraries.load(str(src / "Pflanzen.blend"), link=False) as (a, b):
    b.meshes = ["SM_P_" + s + "_LOD0" for s in ("Ried", "Moos", "Stein", "UferRanke")]
reed, moss, stone, vine = b.meshes
floor.materials[0] = shader("Silt")
damp = remap(node("SeparateXYZ", geo.outputs["Position"]).outputs[2], 0, 43, 0.12, 0.88)
tex0 = node("TexImage", tile(279))
tex0.image = bpy.data.images.load(str(src / "photos/forest_floor_diff_1k.png"))
color = node(
    "MixRGB",
    1,
    tex0.outputs[0],
    mix(damp, (0.24, 0.135, 0.14, 1), (0.19, 0.33, 0.13, 1)),
)
color.blend_type = "MULTIPLY"
setin(bs, 0, color.outputs[0])
setin(bs, "Roughness", damp)
setin(bs, "Normal", relief(tex0.outputs[0], 2.8))
water.materials[0] = shader("Old water", (0.3, 0.23, 0.26), 0.087)
setin(bs, "Metallic", 0.4)
setin(bs, "Emission Color", (0.28, 0.116, 0.09, 1))
setin(bs, "Emission Strength", 0.085)
setin(bs, "Normal", relief(turbulence(23), 1.6))
for i in range(830):
    x, y = R(-494, 494), R(-494, 494)
    z = ground(x, y)
    if z < 0:
        continue
    part = rng.choice([reed, reed, reed, moss, stone, vine])
    k = R(0.38, 1.14) if part != stone else R(0.08, 0.47)
    place(
        part,
        (x, y, z - 4),
        R(0, tau),
        (k, k, k * (0.42 if part in (moss, stone) else 1)),
    )
