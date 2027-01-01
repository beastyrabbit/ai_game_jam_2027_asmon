"""Look at the actual near meshes under raking daylight. Dimensions in metres."""

import sys
import os
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common
import cult
import brood
import finish
import kit
from preview_kit import light, render
from forms import Part
import bpy
from mathutils import Vector

SHOTS = {
    "Eigruppe": ((1.38, -4.41, 1.58), (0, 0, 0.589), 45),
    "Kiste": ((2.12, -1.62, 1.33), (0, 0, 0.403), 37),
    "Plane": ((7.5, -7.42, 4.29), (0, 0, 1.58), 34),
    "Geschuetzsockel": ((5.95, -6.47, 3.54), (0, 0, 0.47), 40),
    "Zifferblatt": ((3.75, -12, 4.58), (0, 0, 3.5), 32),
}


def shot(name, out, width, samples):
    scene = common.reset()
    mats = kit.materials({**(brood.PALETTE if name in brood.KIT else cult.PALETTE), "Stein": kit.PALETTE["Stein"]})
    finish.apply(mats)
    layout = [(name, (0, 0, 3 if name == "Plane" else 0), (0, 0, 0))]
    if name == "Zifferblatt":
        layout = [
            (k, (0, -d, 3.5), (90, a, 0))
            for k, d, a in [("Zifferblatt", 0, 0), ("Minute", 0.28, -35), ("Stunde", 0.38, -145)]
        ]
    parts = kit.create({k: (brood.KIT if k in brood.KIT else cult.KIT)[k] for k, _, _ in layout}, mats)
    kit.place(parts, layout)
    ground = Part(0)
    ground.box("Stein", (0, 0, -0.153), (100, 100, 0.3))
    if name in ("Plane", "Zifferblatt"):
        ground.box("Stein", (0, 11 if name == "Zifferblatt" else 4.7, 9), (80, 0.28, 19))
    ground.object("Pruefboden", mats)
    pos, focus, lens = SHOTS[name]
    cam = common.camera(scene, pos, focus, lens)
    dist = (Vector(pos) - Vector(focus)).length
    cam.data.dof.use_dof = True
    cam.data.dof.focus_distance = dist
    cam.data.dof.aperture_fstop = 5.6
    world = bpy.data.worlds.new("Sky")
    world.color = (0.17, 0.23, 0.3)
    scene.world = world
    for direction, color, energy, size in [
        ((0.19, -0.64, 0.72), (1, 0.79, 0.57), 24, 0.49),
        ((-0.44, 0.38, 0.45), (0.66, 0.79, 1), 24, 0.4),
        ((0.6, 0.22, 0.21), (1, 0.83, 0.62), 6, 0.55),
    ]:
        light("AREA", Vector(focus) + Vector(direction) * dist, focus, color, energy * dist**2, size * dist)
    if name in brood.KIT:
        scene.view_settings.exposure = -1.42
        light("AREA", (-0.1, 0.94, 0.71), (0, 0, 0.54), (1, 0.54, 0.29), 84, 1.46)
    render(scene, str(out / ("nah-" + name.lower() + ".png")), width, samples)


if __name__ == "__main__":
    out, w, n, *names = sys.argv[sys.argv.index("--") + 1 :]
    for key in names or SHOTS:
        shot(key, Path(out), int(w), int(n))
