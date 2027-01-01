"""Render one eye-height inspection of each piece with the source version requested."""

import sys
from pathlib import Path

source, destination = sys.argv[sys.argv.index("--") + 1 :]
sys.path.insert(0, source)
import bpy
import common
import descent
import finish
import journey
import kit
import quarters
from forms import Part
from preview_kit import light, render

out = Path(destination)
out.mkdir(parents=True, exist_ok=True)
for kind in ("bed", "curtain"):
    scene = common.reset()
    mats = kit.materials(journey.PALETTE)
    finish.apply(mats)
    scene.world = bpy.data.worlds.new("Room")
    scene.world.color = (0.24, 0.23, 0.21)
    p = Part(0)
    p.box("Stein", (0, 0, -0.076), (9, 9, 0.15))
    p.box("Keramik", (-1.47, 0, 1.58), (0.12, 8, 3.2))
    p.object("Room", mats)
    p = Part(0)
    if kind == "bed":
        descent.bed(p)
        common.camera(scene, (1.67, -1.62, 1.65), (0, 0, 0.446), 42)
        light("AREA", (-0.5, -1.8, 2.4), (0, 0, 0.52), (1, 0.78, 0.62), 105, 1.35)
    else:
        quarters.KIT["Vorhang"](p)
        common.camera(scene, (3.94, 0.04, 1.65), (0, 1.48, 1.38), 30)
        light("AREA", (0.84, -0.3, 2.75), (0, 1.42, 1.18), (1, 0.78, 0.62), 125, 1.46)
    obj = p.object("Fixture", mats)
    print(kind, common.triangles(obj), flush=True)
    render(scene, str(out / (kind + ".png")), 1280, 12)
