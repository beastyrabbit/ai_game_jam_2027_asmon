"""Render transparent foreground frames over the static bank study."""

import bpy, sys
from pathlib import Path
from math import sin, cos, exp, tau
from mathutils import Vector as V
from random import Random

src = Path(__file__).resolve().parent
scene = bpy.context.scene


def link(name, data):
    ob = bpy.data.objects.new(name, data)
    scene.collection.objects.link(ob)
    return ob


exec((src / "render.py").read_text().split('if "evening" in sys.argv')[0])
for ob in scene.objects:
    if ob.type == "LIGHT":
        ob.hide_render = True
sun((0.57, 0.32, -0.61), 3.8, (1, 0.75, 0.52))
sun((0.3, -1, -0.28), 10.2, (1, 0.74, 0.39))
scene.render.film_transparent = True
scene.render.resolution_x = 1280
scene.render.resolution_y = 720
scene.render.image_settings.color_mode = "RGBA"
scene.render.image_settings.compression = 8
scene.cycles.samples = 6
scene.cycles.use_denoising = False
scene.cycles.max_bounces = 2
scene.render.use_persistent_data = True
cam = camera((0, 0, 0), (0, 600, 0), 1)
cam.data.type = "PERSP"
cam.data.lens = 21
with bpy.data.libraries.load(str(src / "Luft.blend"), link=False) as (a, b):
    b.meshes = [m for m in a.meshes if "LOD0" in m]
rng = Random(71)
bits = []
for m in b.meshes:
    kind = next(k for k in ("Haut", "Faden", "Spore") if k in m.name)
    if kind == "Haut":
        mat = m.materials[0].copy()
        m.materials[0] = mat
        nodes = mat.node_tree.nodes
        wire = mat.node_tree.links.new
        out = nodes.get("Material Output").inputs[0]
        old = out.links[0].from_socket
        mix = nodes.new("ShaderNodeMixShader")
        mix.inputs[0].default_value = 0.4
        wire(old, mix.inputs[1])
        wire(nodes.new("ShaderNodeBsdfTransparent").outputs[0], mix.inputs[2])
        wire(mix.outputs[0], out)
    for i in range(24 if kind == "Spore" else 5):
        ob = link(kind, m.copy())
        bits.append(
            (
                ob,
                kind,
                i,
                rng.random(),
                rng.random(),
                rng.random(),
                [v.co.copy() for v in m.vertices],
            )
        )
args = sys.argv[sys.argv.index("--") + 1 :]
for frame in list(map(int, args[1:])) or range(1, 241):
    scene.frame_set(frame)
    t = (frame - 1) / 24
    approach = exp(-(((t - 5) / 1.4) ** 2))
    cam.location = (24 * sin(t * 0.4), 82 * approach, 5 * sin(t * 0.94))
    for ob, kind, i, a, b, c, rest in bits:
        phase = t * 2.7 + a * tau
        if kind == "Spore":
            u = (t - 1.6 - 2.27 * (i // 8) - 0.16 * a) / 1.32
            ob.hide_render = not 0 < u < 1
            if ob.hide_render:
                continue
            ob.location = (
                -130 + 85 * (i // 8) + u * (95 * b - 21),
                cam.location.y + 235 + 30 * c,
                -91 + u * (56 + 63 * c) - 60 * u * u,
            )
            ob.scale = (2.1 * sin(u * 3.14),) * 3
        else:
            y = 300 + b * 175
            if kind == "Haut":
                ob.location = (
                    -352 + i * 89 + 33 * t + 18 * sin(phase * 0.5),
                    y,
                    140 + 85 * a - t * (23 + 10 * c),
                )
                ob.rotation_euler = (
                    0.5 * sin(phase),
                    t * 1.3 + a * 5,
                    0.8 * cos(phase) + i,
                )
            else:
                ob.location = (
                    -400 + 134 * i + 39 * t,
                    y + 100,
                    -17 + 139 * (c - 0.5) + 12 * cos(phase) + approach * 65,
                )
                ob.rotation_euler = (0.9, 0.13 * sin(phase), 0.32 * sin(phase * 0.7))
            for v, p in zip(ob.data.vertices, rest):
                v.co = p + V((0, 1, 0.47)) * (
                    0.4 * sin(phase) * abs(p.z)
                    if kind == "Haut"
                    else 0.19 * p.x * sin(phase + p.x * 0.15)
                )
            ob.data.update()
    scene.render.filepath = str(Path(args[0]) / ("%04d.png" % frame))
    bpy.ops.render.render(write_still=True)
