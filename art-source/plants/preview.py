"""Render saved geometry without touching the exported assets."""

import bpy, sys, json
from pathlib import Path
from mathutils import Vector as V
from math import sin, cos, tau, pi
from random import Random

scene = bpy.context.scene
src = Path(__file__).resolve().parent
docs = src.parents[1] / "_bmad-output/pflanzen"
specs = json.loads((src / "species.json").read_text())
models = [
    scene.objects["SM_" + s["id"] + ("_LOD0" if s["combined"] else "_source")]
    for s in specs
]


def link(name, data):
    ob = bpy.data.objects.new(name, data)
    scene.collection.objects.link(ob)
    return ob


exec((src / "render.py").read_text())
