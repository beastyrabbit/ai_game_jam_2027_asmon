"""Film the delivered ring sequence in the cave with the team's original Drop clip."""

import json
import sys
from math import radians
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent)]
import common
import journey
import kit
import ringfall
from corekit import meters, read
from in_place import context
from ring_state import sample


def film(folder, out, frames):
    site = journey.Site("bastion")
    scene = site.scene
    scene.world.color = (0.22, 0.28, 0.36)
    center = ringfall.CENTER
    eye = center + Vector((-18.6, 0, 1.7))
    context(site, eye, ringfall.shot[1], ringfall.ZONE, ".", "SM_Ringfall_")
    original = [
        ob
        for ob, r in [*zip(site.objects, site.rows, strict=True), *site.bulbs]
        if r["mesh"] == "SM_Brut_Ringbruch"
    ]
    assert len(original) == 28
    group = read("ringfall/szene.json")
    parts = kit.create(ringfall.KIT, site.mats)
    pieces = []
    for row in group["instances"]:
        key = row["mesh"].removeprefix("SM_Ringfall_")
        obj = bpy.data.objects.new(key, parts[key][0].data)
        scene.collection.objects.link(obj)
        pieces.append(obj)

    with bpy.data.libraries.load(str(folder / "Mater.blend"), link=False) as (_, dest):
        dest.objects = ["Armature", "SK_Mater_LOD0"]
        dest.actions = ["Drop"]
    arm, body = dest.objects
    for ob in (arm, body):
        scene.collection.objects.link(ob)
    for img in bpy.data.images:
        path = folder / Path(img.filepath).name
        if not img.packed_file and path.is_file():
            img.filepath = str(path)
            img.reload()
            assert img.size[0]
    anim = arm.animation_data_create()
    anim.action = dest.actions[0]
    anim.action_slot = anim.action.slots[0]
    meta = json.loads((folder / "Mater.json").read_text())
    drop = meta["drop"]
    event = group["events"][drop["event"]]
    to_room = Matrix.Translation(center) @ Matrix.Diagonal((-0.01, -0.01, 0.01, 1))
    scene.render.fps = meta["fps"]
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 6
    scene.cycles.max_bounces = 3
    scene.cycles.transparent_max_bounces = 12
    scene.cycles.use_denoising = True
    scene.render.use_persistent_data = True
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = 960
    scene.render.resolution_y = 540
    cam = common.camera(scene, eye, center)
    out.mkdir(exist_ok=True, parents=True)
    for i in frames or range(0, len(drop["room_matrices"]), 2):
        scene.frame_set(i)
        arm.matrix_world = to_room @ Matrix(drop["room_matrices"][i])
        state = sample(event, (i - drop["release_frame"]) / meta["fps"])
        for obj in original:
            obj.hide_render = not state["intact"]
        for j, obj in enumerate(pieces):
            obj.hide_render = not state["visible"].get(j, state["torn"])
            pose = state["poses"].get(j, group["instances"][j])
            obj.location = meters(pose["cm"])
            obj.rotation_euler = tuple(
                map(radians, (pose["roll"], -pose["pitch"], -pose["yaw"]))
            )
        t = min(1, max(0, (i - 12) / 46)) ** 2
        target = center + Vector((-6.3, 0, 11.8 - 8.6 * t))
        cam.rotation_euler = (target - eye).to_track_quat("-Z", "Y").to_euler()
        cam.data.lens = 19 - 1.6 * t
        scene.render.filepath = str(out / f"{i // 2:04d}.png")
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    src, dst, *indices = sys.argv[sys.argv.index("--") + 1 :]
    film(Path(src), Path(dst), list(map(int, indices)))
