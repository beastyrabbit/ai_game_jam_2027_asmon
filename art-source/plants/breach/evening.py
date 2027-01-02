"""Frame the existing two-sun sky relative to the portable sample."""

from math import atan2, cos, radians, sin, tan

import bpy
import numpy as np
from mathutils import Vector

from breach.common import draft, env, material, mesh, node, obj, sc, sun
from sunset import sunset


def evening(shoot):
    eye = (-1.95, -3.93, 1.42)
    aim = (0.35, 0.15, 1.02)
    bearing = atan2(aim[0] - eye[0], aim[1] - eye[1])
    lights = []

    def source(az, el, rgb, power):
        delta = radians(az - 162.5)
        a = bearing + delta
        e = radians(el)
        lamp = obj("Sonne " + str(az), bpy.data.lights.new("Abend", "SUN"))
        lamp.data.energy = power
        lamp.data.angle = 0.085
        lamp.data.color = rgb
        lamp.rotation_euler = (
            (-Vector((sin(a) * cos(e), cos(a) * cos(e), sin(e))))
            .to_track_quat("-Z", "Y")
            .to_euler()
        )
        lights.append(lamp)
        return tan(delta), tan(e) / cos(delta)

    a = source(156, 4, (1, 0.56, 0.19), 10)
    b = source(163, 7, (1, 0.18, 0.26), 1.25)
    m = material("Abendhimmel")
    sky = node("TexImage")
    sky.image = sunset(draft, 0.71, a, b, 1.42)
    nt = m.node_tree
    nt.links.new(
        node("Emission", sky.outputs[0], 1).outputs[0],
        nt.nodes["Material Output"].inputs[0],
    )
    uv = [(0, 0), (1, 0), (1, 1), (0, 1)]
    points = [
        Vector(eye)
        + 50
        * Vector((sin(bearing) + x * cos(bearing), cos(bearing) - x * sin(bearing), z))
        for u, v in uv
        for x, z in [((2 * u - 1) * 1.42, v * 0.99 - 0.28)]
    ]
    plate = mesh("Himmel", points, [(0, 1, 2, 3)], m, uv)
    plate.visible_shadow = plate.visible_diffuse = False
    # Distant ridges are part of the sky plate, outside the 8 m study.
    seed = np.random.default_rng(424)
    for i, color in enumerate(
        [(0.53, 0.19, 0.16, 1), (0.21, 0.072, 0.089, 1), (0.059, 0.026, 0.047, 1)]
    ):
        ridge = material("Dunst")
        ridge.node_tree.links.new(
            node("Emission", color, 1).outputs[0],
            ridge.node_tree.nodes["Material Output"].inputs[0],
        )
        x = np.linspace(-1, 1, 1601)
        h = (
            -0.035
            - 0.056 * i
            + sum(
                np.interp(x, np.linspace(-1, 1, n), seed.normal(0, amp, n))
                for n, amp in [(12, 0.026), (51, 0.009), (550, 0.004), (1601, 0.003)]
            )
        )
        coords = [
            Vector(eye)
            + (44 - i)
            * Vector(
                (sin(bearing) + q * cos(bearing), cos(bearing) - q * sin(bearing), z)
            )
            for q, y in zip(x, h)
            for z in [-0.5, y]
        ]
        band = mesh(
            "Höhenzug",
            coords,
            [(k, k + 2, k + 3, k + 1) for k in range(0, len(coords) - 2, 2)],
            ridge,
        )
        band.visible_diffuse = band.visible_shadow = False
        lights.append(band)
    world = sc.world.node_tree
    bg = world.nodes["Background"]
    world.links.remove(bg.inputs[0].links[0])
    bg.inputs[0].default_value = (0.5, 0.46, 0.54, 1)
    sun.hide_render = True
    shoot("Abend", eye, aim, 30)
    sun.hide_render = False
    world.links.new(env.outputs[0], bg.inputs[0])
    for ob in lights + [plate]:
        bpy.data.objects.remove(ob, do_unlink=True)
