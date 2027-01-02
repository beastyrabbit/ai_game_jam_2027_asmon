"""Soft juvenile, sharing the runner bind, locomotion and two existing surface maps."""

from pathlib import Path
import bpy, sys, json, numpy as np

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
from carapace02 import bk, delivery, variants, studio, picture
import motion, rigkit, larva02

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[0]).resolve()
out.mkdir(parents=True, exist_ok=True)
name = "Hatchling02"
# Append only the required data so the FBX scene metadata has no workstation path.
sc = bk.reset()
with bpy.data.libraries.load(str(here / "Runner02.blend")) as (src, dst):
    dst.objects = ["Armature"]
    dst.materials = ["M_Husk_Resin"]
for obj in dst.objects:
    sc.collection.objects.link(obj)
for im in bpy.data.images:
    if im.packed_file:
        im.filepath_raw = "//" + Path(im.filepath_raw).name
        for packed in im.packed_files:
            packed.filepath = im.filepath_raw
arm = bpy.data.objects["Armature"]
arm.animation_data_clear()
for bone in arm.pose.bones:
    bone.matrix_basis.identity()
sc.frame_set(0)
soft = bpy.data.materials["M_Husk_Resin"].copy()
soft.name = "M_Brood_Milk"
bs = soft.node_tree.nodes["Principled BSDF"]
bs.inputs["Coat Weight"].default_value = 0.18
bs.inputs["Emission Strength"].default_value = 0.045
bs.inputs["Subsurface Weight"].default_value = 0.13
bs.inputs["Subsurface Scale"].default_value = 2.4
soft.node_tree.nodes["Normal Map"].inputs["Strength"].default_value = 0.67
soft.node_tree.nodes["Dye"].inputs[1].links[0].from_node.inputs[0].default_value = 0.66
bs.inputs["Coat Roughness"].default_value = 0.17
paint = next(node for node in soft.node_tree.nodes if node.type == "VERTEX_COLOR")
soft.node_tree.links.new(paint.outputs["Alpha"], bs.inputs["Roughness"])
resin = bpy.data.materials["M_Husk_Resin"]
report = dict(
    bones=51,
    fps=30,
    scale=0.39,
    shared="Runner02",
    tag="Enemy.Boss.BroodHatchling",
    materials={
        soft.name: dict(
            map="Resin",
            coat=0.18,
            coat_roughness=0.17,
            subsurface=0.13,
            subsurface_scale_cm=2.4,
            normal=0.67,
            blue_mix=0.66,
            emission=0.045,
            roughness="Wear.a",
        ),
        resin.name: dict(map="Resin", emission=1.18),
    },
    lods={},
    clips={"Hatch": dict(frames=32, loop=False, speed_cm_s=0)},
)
for lod in [0, 1]:
    obj = larva02.build("SK_" + name + ("_LOD1" if lod else ""), lod, [soft, resin])
    rigkit.bind(obj, arm)
    obj.hide_render = bool(lod)
    mesh = obj.data
    report["lods"]["LOD" + str(lod)] = bk.tris(obj)
    if not lod:
        xyz = np.array([v.co[:] for v in mesh.vertices])
        report["bounds_cm"] = [xyz.min(0).tolist(), xyz.max(0).tolist()]
        if "probe" in args:
            studio(7, (656, 478))
            picture("Runner", (0, 0, 58), 302, out / "probe.png", (487, 576, 292))
            sys.exit(0)
    delivery.fbx(str(out / (obj.name + ".fbx")), [arm, obj], {"ARMATURE", "MESH"})
    obj.hide_set(bool(lod))

idle = motion.clips()["Idle"][0](0)


def hatch(f):
    def c(*keys):
        return motion.curve(f, keys)

    tuck = c((0, 1), (5, 0.84), (8, 1), (14, 0.12), (18, -0.21), (24, 0.09), (32, 0))
    pop = c((0, 0), (9, 0), (15, 1), (23, 0), (32, 0))
    ch = idle.copy()
    for k, d in dict(
        z=-16,
        x=-4,
        head_pitch=15,
        tail_pitch=-11,
        fan_lift=-9,
        vane_drop=5,
        organ=-0.14,
    ).items():
        ch[k] = ch.get(k, 0) + d * tuck
    ch.update(
        jaw=pop * 26,
        vane_open=idle["vane_open"] + pop * 17,
        head_roll=5 * np.sin(f * 0.61) * tuck,
    )
    for side, delay in [("l", 0), ("r", 2)]:
        ch["blink_" + side] = c(
            (0, 1), (10 + delay, 1), (14 + delay, 0), (22, 0.65), (25, 0)
        )
        ch["flutter_" + side] += 10 * np.sin(f * 0.82 + delay) * pop
        for leg, at, dx in [("front", 9, -11), ("mid", 13, 0), ("rear", 17, 12)]:
            start = at + delay
            k = c((0, 1), (start, 1), (start + 7, 0))
            h = c((0, 0), (start, 0), (start + 3, 7), (start + 7, 0))
            ch[leg + "_" + side] = (dx * k, -6 * k, h, -h * 0.5)
    return ch


frames = variants.animate("Runner", (hatch, 32))
act = rigkit.action(arm, "Hatch", frames, False)
from takes02 import export_takes

arm.animation_data.action = None
for action in list(bpy.data.actions):
    if action != act:
        bpy.data.actions.remove(action)
for b in arm.pose.bones:
    b.matrix_basis.identity()
sc.frame_set(0)
export_takes(arm, out / ("AS_" + name + ".fbx"))
rigkit.play(arm, act)
sc.frame_start = 0
sc.frame_end = 32
sc.frame_set(0)
sc.render.filepath = "//"
bpy.data.libraries.write(
    str(out / (name + ".blend")), {sc, act}, fake_user=True, compress=True
)
report["fbx_bytes"] = {p.name: p.stat().st_size for p in sorted(out.glob("*.fbx"))}
(out / (name + ".json")).write_text(json.dumps(report, indent=2) + "\n")
if "test" in args:
    sys.exit(0)
studio(8, (752, 540))
for frame in [0, 15, 32]:
    sc.frame_set(frame)
    picture("Runner", (0, 0, 55), 289, out / f"h{frame}.png", (512, 633, 245))
