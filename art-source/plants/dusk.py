"""Alternative lighting for the roof study only. All distances in centimetres."""

import numpy as np

# Give the clouds and both suns the same depth plane so cloud banks cross the discs.
sky = scene.objects["Sunset"]
sky.location = eye
sky.scale = (1, 1, 1)
dist = 81000
ceiling = 1.0 if "canopy" in sys.argv else 0.42
for v, (u, h) in zip(
    sky.data.vertices, [(-1, -0.28), (1, -0.28), (1, ceiling), (-1, ceiling)]
):
    v.co = (u * dist, dist, h * dist)
disk.hide_render = moon.hide_render = True
w, h = (1600, 560) if draft else (3600, 1260)
x = np.linspace(-1, 1, w, dtype="f")[None, :]
z = np.linspace(-0.28, ceiling, h, dtype="f")[:, None]
seed = np.random.default_rng(42)


def clouds(u, v):
    result = 0
    for i in range(9):
        a, b = u * (2**i), v * (2**i)
        l, k = np.floor(a).astype("i"), np.floor(b).astype("i")
        f, g = a - l, b - k
        f, g = f * f * (3 - 2 * f), g * g * (3 - 2 * g)
        t = seed.standard_normal((256, 256), dtype="f")

        def corner(j, m):
            return t[(k + j) % 256, (l + m) % 256]

        result += (
            (1 - g) * ((1 - f) * corner(0, 0) + f * corner(0, 1))
            + g * ((1 - f) * corner(1, 0) + f * corner(1, 1))
        ) * 0.57**i
    return result.astype("f")


def sat(v):
    return np.clip(v, 0, 1)


def blend(a, b, t):
    return a + (np.array(b, dtype="f") - a) * sat(t)[..., None]


p = clouds(x * 4, z * 13)
q = clouds(x * 8 + p * 0.23, z * 38 - x * x * 5 + p * 0.46)
d = np.hypot(x + 0.315, z - 0.066)
r = np.hypot(x + 0.205, z - 0.166)
color = blend(np.array([1.7, 0.58, 0.21]), [0.133, 0.033, 0.098], (z - 0.012) * 5.7)
color = blend(color, [0.048, 0.025, 0.075], (z - 0.15) * 6)
color = color + np.exp(-d * 10)[..., None] * [2.2, 0.46, 0.075]
color += sat((0.049 - d) * 2300)[..., None] * [6, 2.1, 0.19]
color += sat((0.019 - r) * 2300)[..., None] * [3, 0.12, 0.17]
mass = q * 0.42 + p * 0.29 + z * 2.7 - 0.41 - 0.84 * sat(1 - r * 16)
rim = blend(np.array([1.7, 0.32, 0.11]), [0.32, 0.046, 0.069], z * 4 + p * 0.16)
shadow = blend(np.array([0.34, 0.097, 0.097]), [0.049, 0.026, 0.057], z * 5 + q * 0.17)
color = blend(color, blend(rim, shadow, mass * 3.1), mass * 6 - 0.35)
pixels = np.ones((h, w, 4), dtype="f")
pixels[:, :, :3] = color
im = bpy.data.images.new("Dusk sky", w, h, float_buffer=True)
im.pixels.foreach_set(pixels.ravel())
nodes = sky.active_material.node_tree
tex = nodes.nodes.new("ShaderNodeTexImage")
tex.image = im
coord = nodes.nodes.new("ShaderNodeTexCoord")
split = nodes.nodes.new("ShaderNodeSeparateXYZ")
join = nodes.nodes.new("ShaderNodeCombineXYZ")
nodes.links.new(coord.outputs["Generated"], split.inputs[0])
for i, j in [(0, 0), (2, 1)]:
    nodes.links.new(split.outputs[i], join.inputs[j])
nodes.links.new(join.outputs[0], tex.inputs[0])
nodes.links.new(
    tex.outputs[0], next(n for n in nodes.nodes if n.type == "EMISSION").inputs[0]
)
for ob in scene.objects:
    if ob.name.startswith("Ridge"):
        ob.location.z -= 1200
        bs = ob.active_material.node_tree.nodes["Principled BSDF"]
        bs.inputs["Base Color"].default_value = (0.043, 0.022, 0.037, 1)
        bs.inputs["Emission Color"].default_value = (0.15, 0.069, 0.083, 1)
    if ob.type == "LIGHT" and not ob.hide_render:
        if ob.data.energy > 9:
            ob.data.energy = 14
            ob.data.angle = 0.085
            ob.rotation_euler = V((0.34, -1, -0.38)).to_track_quat("-Z", "Y").to_euler()
        else:
            ob.data.energy *= 0.52
scene.world.color = (0.49, 0.48, 0.68)
volume.location = (0, 23100, 0)
volume.scale = (36000, 24800, 3200)
node.inputs["Density"].default_value = 0.000014
node.inputs["Color"].default_value = (0.39, 0.46, 0.74, 1)
for ob in scene.objects:
    if ob.name.startswith("MarshPlant"):
        a, b, c = ob.location - eye
        if b > 3600:
            ob.scale.z *= 0.81
        if b > 1700 and abs(a / b + 0.19) < 0.105:
            ob.scale *= 0.48
        if a / b < -0.32 and b > 1300 and b < 2100:
            ob.scale.z *= 1 if ob.location.x < -900 else 0.7
tree.scale *= 1.04
for mat in ("Oxide", "Lip"):
    nt = bpy.data.materials[mat].node_tree
    bs = nt.nodes["Principled BSDF"]
    bs.inputs["Metallic"].default_value = 0.76
    coord = nt.nodes.new("ShaderNodeNewGeometry")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 0.15
    noise.inputs["Detail"].default_value = 7
    noise.inputs["Roughness"].default_value = 0.77
    nt.links.new(coord.outputs["Position"], noise.inputs[0])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.3
    ramp.color_ramp.elements[0].color = (0.022, 0.014, 0.017, 1)
    ramp.color_ramp.elements[1].position = 0.69
    ramp.color_ramp.elements[1].color = (0.28, 0.24, 0.21, 1)
    ramp.color_ramp.elements.new(0.42).color = (0.19, 0.045, 0.013, 1)
    nt.links.new(noise.outputs[0], ramp.inputs[0])
    nt.links.new(ramp.outputs[0], bs.inputs[0])
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 0.27
    nt.links.new(noise.outputs[0], bump.inputs["Height"])
    nt.links.new(bump.outputs[0], bs.inputs["Normal"])
scene.cycles.samples = 4 if draft else 16
# Broad shoreline behind the near channel.
scene.objects["Plane"].scale.y = 0.25
water.inputs["Metallic"].default_value = 0.4
for i in range(330):
    y = rand(6600, 25500)
    x = rand(-0.74, 0.74) * y
    if abs(x / y + 0.19) > 0.095:
        ob = place(rng.choice(forest), x, y, rand(0.36, 0.68), 2)
        ob.location.z = -0.077 * max(0, y - 11000)
for i in range(110):
    y = rand(2650, 9900)
    x = rand(-0.72, 0.72) * y
    if abs(x / y + 0.18) < 0.05 and y > 5900:
        continue
    size = rand(0.18, 0.44)
    place(rng.choice(forest), x, y, size, 1)
    for j in range(5):
        place(
            rng.choice(["Moos", "Schuppenbusch", "Ried"]),
            x + rand(-130, 130),
            y + rand(-130, 130),
            rand(1, 3),
            1,
            sink=9,
        )
for ob in scene.objects:
    if ob.name.startswith("MarshPlant"):
        a, b, c = ob.location - eye
        if b > 3950:
            ob.rotation_euler.x = rand(-0.16, 0.16)
            ob.rotation_euler.y = rand(-0.22, 0.22)
            ob.scale.z *= rand(0.66, 1.08)
            if abs(a / b + 0.12 + 0.075 * sin(b / 900)) < 0.055:
                ob.hide_render = True
water.inputs["Base Color"].default_value = (0.3, 0.23, 0.26, 1)
water.inputs["Emission Color"].default_value = (0.28, 0.116, 0.09, 1)
water.inputs["Emission Strength"].default_value = 0.085
scene.view_settings.exposure = 0.17
for ob in scene.objects:
    if (
        ob.name.startswith("MarshPlant")
        and abs(ob.location.x + 1100) < 1
        and abs(ob.location.y - 782) < 1
    ):
        ob.scale.z *= 0.72
for n in bpy.data.materials["Water"].node_tree.nodes:
    if n.type == "TEX_NOISE":
        n.inputs["Scale"].default_value = 480
    if n.type == "BUMP":
        n.inputs["Distance"].default_value = 3
