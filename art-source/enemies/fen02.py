"""Fifty metre readability test among original stilt-root trees. Horizontal FOV 90 degrees."""

import math, sys
from pathlib import Path
import numpy as np, bpy

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
from workshop import A, X, Y, Z, sweep, oval, mesh, unit
import blkit as bk
from check_ground import import_fbx

args = sys.argv[sys.argv.index("--") + 1 :]
root = Path(args[0]).resolve()
out = Path(args[1]).resolve()
out.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.open_mainfile(filepath=str(root / (root.name + ".blend")))
scene = bpy.context.scene
for ob in scene.objects:
    ob.hide_render = True
mats = {m.name: m for m in bpy.data.materials}
arm, (frog,) = import_fbx(root / ("SK_" + root.name + "_LOD2.fbx"))
for i, m in enumerate(frog.data.materials):
    frog.data.materials[i] = mats[m.name.split(".")[0]]
arm.scale = [1.35] * 3
arm.rotation_euler.z = 0.22
rng = np.random.default_rng(625)
rand = rng.uniform


def foliage(k, out):
    m = bpy.data.materials.new("Landscape_" + k)
    m.use_nodes = True
    nd = m.node_tree
    bs = nd.nodes["Principled BSDF"]
    vc = nd.nodes.new("ShaderNodeVertexColor")
    vc.layer_name = "Wear"
    noise = nd.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 2.8
    tc = nd.nodes.new("ShaderNodeTexCoord")
    nd.links.new(tc.outputs["UV"], noise.inputs["Vector"])
    mul = nd.nodes.new("ShaderNodeMixRGB")
    mul.blend_type = "MULTIPLY"
    mul.inputs[0].default_value = 0.85
    nd.links.new(vc.outputs[0], mul.inputs[1])
    nd.links.new(noise.outputs[0], mul.inputs[2])
    nd.links.new(mul.outputs[0], bs.inputs["Base Color"])
    bump = nd.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.56
    nd.links.new(noise.outputs[0], bump.inputs["Height"])
    nd.links.new(bump.outputs[0], bs.inputs["Normal"])
    bs.inputs["Roughness"].default_value = 0.64
    return m


def stem(points, radii, tint, m=7):
    points = A(points)
    sweep(
        "forest",
        "Wood",
        [(*p, r) for p, r in zip(points, radii)],
        m,
        guide=Y if abs(unit(points[-1] - points[0])[1]) < 0.9 else X,
        tint=tint,
        rough=0.14,
    )


def tree(x, y, h):
    base = A([x, y, 0.0])
    bark = A([0.107, 0.063, 0.071]) * rand(0.52, 1.3)
    lean = A([rand(-0.16, 0.16), rand(-0.15, 0.15), 1])
    top = base + h * lean
    join = base + h * 0.23 * lean
    stem(
        [base + Z * h * 0.08, join, base + 0.6 * h * lean + Y * h * 0.073, top],
        [0.026 * h, 0.04 * h, 0.021 * h, 0.034 * h],
        bark,
        10,
    )
    for i in range(5):
        a = math.tau * i / 5 + rand(-0.2, 0.2)
        d = X * math.cos(a) + Y * math.sin(a)
        stem(
            [
                join + Z * h * 0.06,
                join + d * 0.05 * h,
                base + 0.12 * h * d + 0.15 * h * Z,
                base + 0.16 * h * d + 0.025 * h * Z,
                base + 0.22 * h * d - 19 * Z,
            ],
            h * A([0.023, 0.022, 0.017, 0.012, 0.006]),
            bark,
        )
        center = top + d * h * rand(0.10, 0.19)
        stem(
            [
                top - 0.07 * h * Z,
                top,
                center,
                0.5 * (center + top) + d * h * 0.20 - Z * h * 0.03,
            ],
            h * A([0.009, 0.013, 0.008, 0.001]),
            bark,
        )
        for j in range(3):
            p = center + [rand(-55, 55), rand(-57, 57), rand(-26, 26)]
            oval(
                "forest",
                "Shell",
                p,
                h * A([0.153, 0.143, 0.044]),
                10,
                6,
                tint=A([0.275, 0.147, 0.033]) * rand(0.52, 1.36),
                rough=0.28,
            )
            if j < 2:
                p = p + 0.098 * h * d
                stem(
                    [p, p - 0.09 * h * Z, p - 0.17 * h * Z + 0.009 * h * d],
                    [5, 2, 0.61],
                    bark,
                    5,
                )


for row in range(5):
    for y in np.arange(-8700, 8700, 655):
        tree(rand(-900, -430) - row * 1290, y + rand(-290, 290), rand(1070, 2530))
for s in [-1, 1]:
    tree(1620, s * 2130, 1730)
    tree(3360, s * 1340, 1140)
for j in range(285):
    x = rand(-2700, 4560)
    y = rand(-5100, 5100)
    if abs(y) < 270 + max(0, x) * 0.092:
        continue
    c = A([x, y, -3])
    oval(
        "forest",
        "Shell",
        c,
        [rand(39, 180), rand(31, 189), rand(19, 54)],
        8,
        6,
        tint=(0.067, 0.096, 0.072),
        rough=0.23,
    )
    for i in range(9):
        a = i * math.tau / 9
        d = A([math.cos(a), math.sin(a), 0])
        h = rand(44, 191)
        stem(
            [
                c,
                c + h * (0.12 * d + 0.44 * Z),
                c + h * (0.53 * d + 0.85 * Z),
                c + h * (d + 0.52 * Z),
            ],
            [3, h * 0.064, h * 0.084, 0.45],
            A([0.14, 0.239, 0.156] if i % 4 else [0.29, 0.093, 0.076]) * rand(0.6, 1.3),
            5,
        )
mesh("Fen", out, foliage)
bk.studio((1920, 1080), 6, (0.291, 0.353, 0.406), False, sun=2.4, strength=0.5)
scene.cycles.device = "CPU"
scene.cycles.max_bounces = 3
bpy.ops.mesh.primitive_plane_add(size=33000, location=(0, 0, -1))
floor = bpy.context.object
m = bpy.data.materials.new("Waterline")
m.use_nodes = True
nd = m.node_tree
bs = nd.nodes["Principled BSDF"]
bs.inputs["Base Color"].default_value = (0.056, 0.087, 0.079, 1)
tc = nd.nodes.new("ShaderNodeTexCoord")
n = nd.nodes.new("ShaderNodeTexNoise")
n.inputs["Scale"].default_value = 156
nd.links.new(tc.outputs["Generated"], n.inputs[0])
b = nd.nodes.new("ShaderNodeBump")
b.inputs["Strength"].default_value = 0.47
b.inputs["Distance"].default_value = 9
nd.links.new(n.outputs[0], b.inputs["Height"])
nd.links.new(b.outputs[0], bs.inputs["Normal"])
nd.links.new(n.outputs[0], bs.inputs["Roughness"])
floor.data.materials.append(m)
bk.camera((5000, 0, 164), (0, 0, 148), 18)
scene.camera.data.sensor_width = 36
scene.camera.data.clip_end = 37000
bk.shot(out / "fen.png")
