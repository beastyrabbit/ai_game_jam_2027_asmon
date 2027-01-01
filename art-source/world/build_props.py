"""Static props on a neutral inspection floor. Each kit has its own output directory."""

import os
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common
import kit
import finish
import cult
from build_kit import export, save
from preview_kit import light, render
from forms import Part
import bpy


def sheet(assets):
    for i, name in enumerate(assets):
        x, y = (i % 4 - 1.5) * 7, (1.5 - i // 4) * 6
        if name in ("Minute", "Stunde", "Zifferblatt"):
            offset, angle = {"Zifferblatt": (0, 0), "Minute": (0.28, -40), "Stunde": (0.38, -152)}[name]
            yield name, (-10.5, 6.35 - offset, 3.55), (90, angle, 0)
        elif name == "Panzerplatte":
            yield name, (2, 4, 0), (0, 0, -64)
        elif name == "Gelenkfuss":
            yield name, (-3, 4, 0), (0, 0, -35)
        elif name == "Plane":
            yield name, (x, y, 3), (0, 0, 0)
        elif name == "Horn":
            yield name, (x, y, 0.67), (0, 0, -55)
        elif name == "Kabel":
            yield name, (x - 2, y, 0), (0, 0, 0)
        else:
            yield name, (x, y, 0), (0, 0, -56)


def studio(scene):
    ground = Part(0)
    ground.box("ground", (0, 0, -0.26), (100, 100, 0.5))
    ground.object("Pruefboden", {"ground": common.material("Pruefboden", (0.077, 0.086, 0.091))})
    scene.world = bpy.data.worlds.new("Studio")
    scene.world.color = (0.24, 0.29, 0.31)
    light("SUN", (-6, -9, 16), (0, 0, 0), (1, 0.84, 0.69), 3.7, 0.3)
    light("AREA", (6, 6, 15), (0, 0, 2), (0.56, 0.76, 1), 4800, 12)
    common.camera(scene, (6, -37, 32), (0, 0, 1.3), ortho=36)


if __name__ == "__main__":
    name = sys.argv[sys.argv.index("--") + 1]
    if name == "cult":
        module = cult
    else:
        raise ValueError(name)
    scene = common.reset()
    mats = kit.materials(module.PALETTE)
    layout = list(sheet(module.KIT))
    parts = export(name.title(), name, module.KIT, mats, layout)
    kit.place(parts, layout)
    studio(scene)
    finish.apply(mats)
    finish.write_recipes(Path(common.EXPORT) / name, mats)
    finish.prepare_save()
    save(scene, name)
    for img in bpy.data.images:
        if img.source == "FILE" and img.filepath:
            assert img.filepath.startswith("//../export/world/fotos/") and tuple(img.size) == (1024, 1024), (
                img.filepath
            )
    render(bpy.context.scene, sys.argv[-1], 1600, 12)
