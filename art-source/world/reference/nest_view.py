"""Fixed eye-level checks in the assembled nest, using the opaque clutch variant."""

import json
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

here = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(here / "reference"), str(here)]
import common
import journey
from brood import at
from in_place import context


def mother(scene, folder):
    meta = json.loads((folder / "Mater.json").read_text())
    spec = json.loads((folder / "MaterBudget.json").read_text())
    with bpy.data.libraries.load(str(folder / "Mater.blend"), link=False) as (_, src):
        src.objects = ["Armature", "SK_Mater_LOD0"]
        src.actions = ["Drop"]
    arm, body = src.objects
    for ob in src.objects:
        scene.collection.objects.link(ob)
    replace = spec["overrides"]["baked"]
    with bpy.data.libraries.load(str(folder / "MaterBudget.blend"), link=False) as (
        _,
        dest,
    ):
        dest.materials = list(replace.values())
    for slot in body.material_slots:
        key = slot.material.name
        if key in replace:
            slot.material = dest.materials[list(replace).index(key)]
    for image in bpy.data.images:
        path = folder / Path(image.filepath).name
        if path.is_file() and not image.packed_file:
            image.filepath = str(path)
            image.reload()
            assert image.size[0]
    anim = arm.animation_data_create()
    anim.action = src.actions[0]
    anim.action_slot = anim.action.slots[0]
    scene.frame_set(0)
    arm.matrix_world = (
        Matrix.Translation(Vector(at(0, 0)))
        @ Matrix.Diagonal((-0.01, -0.01, 0.01, 1))
        @ Matrix(meta["drop"]["room_matrices"][0])
    )


def draw(folder, out, width, samples, shots):
    site = journey.Site("bastion")
    scene = site.scene
    scene.world.color = (0.22, 0.28, 0.36)
    context(site, at(180, 18.6, 1.67), at(0, 0, 9), "nest6_hoehle", ".", "SM_Ringfall_")
    assert len(site.objects) == 442
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 4
    scene.cycles.transparent_max_bounces = 12
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = width
    scene.render.resolution_y = width * 9 // 16
    scene.render.image_settings.file_format = "PNG"
    scene.view_settings.exposure = -1.58
    out.mkdir(exist_ok=True, parents=True)
    views = {
        "foot": (at(39, 14.8, 1.67), at(43, 18.55, 1.05), 27),
        "wall": (at(60, 12.8, 1.67), at(55, 18.85, 3.8), 22),
        "arch": (at(180, 18.6, 1.67), at(180, 6.3, 11.8), 19),
    }
    for key in shots:
        if key == "arch":
            mother(scene, folder)
        common.camera(scene, *views[key])
        scene.render.filepath = str(out / (key + ".png"))
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    src, dst, w, n, *keys = sys.argv[sys.argv.index("--") + 1 :]
    draw(Path(src), Path(dst), int(w), int(n), keys)
