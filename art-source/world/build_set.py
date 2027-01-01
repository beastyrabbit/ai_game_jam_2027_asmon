"""Rebuild one set, verify FBX and motion, optionally render the assembly."""

from pathlib import Path
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import common
import finish
import kit
from build_kit import export, save
from preview_kit import render


def build(module, args):
    scene = common.reset()
    name = module.NAME
    mats = kit.materials(module.PALETTE)
    layout = list(module.layout())
    parts = export(name.title(), name, module.KIT, mats, layout)
    folder = Path(common.EXPORT) / name
    finish.apply(mats)
    finish.write_recipes(folder, mats)
    kit.place(parts, layout)
    module.assemble(scene, parts, layout, mats, folder)
    save(scene, name)
    scene = bpy.context.scene
    module.verify(scene)
    if args:
        render(scene, args[0], int(args[1]), int(args[2]))


if __name__ == "__main__":
    name, *args = sys.argv[sys.argv.index("--") + 1 :]
    if name == "brut":
        import brood as module
    elif name == "raeumer":
        import raeumer as module
    else:
        raise ValueError(name)
    build(module, args)
