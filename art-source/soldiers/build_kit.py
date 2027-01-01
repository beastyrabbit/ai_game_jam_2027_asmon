"""Rebuild the modular wardrobe. Arguments: output root [preview-only]."""

import sys, json
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "lib")]
import bpy, sway, road, trial
import blkit as bk, delivery, rigkit, finish, mounts, portrait, spare, kit
from mathutils import Matrix
from kit import SLOTS, SETS, BASE

args = sys.argv[sys.argv.index("--") + 1 :]
root = Path(args[0]).resolve()
out = root / "modules"
out.mkdir(exist_ok=True, parents=True)
scene = bk.reset()
# Construct the same packed atlas without recording an originating library path.
mat = finish.surface(str(root / "atlas"), modular=True)


def duplicate(o):
    clone = o.copy()
    clone.data = o.data.copy()
    scene.collection.objects.link(clone)
    return clone


def combine(o, extra):
    bpy.ops.object.select_all(action="DESELECT")
    for item in (o, *extra):
        item.select_set(True)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.join()


def part_name(kind, slot):
    return BASE[slot] if kind == "Base" else kind + "_" + slot


skeleton = spare.skeleton()
arm = rigkit.armature(skeleton)
locations = {
    "Tags": ("spine_05", (21.6, 0, 151)),
    "Badge": ("spine_05", (20.6, 10, 145)),
    "NightVision": ("head", (19, 0, 184)),
    "Pouches": ("pelvis", (-17.5, 0, 105)),
    "Holster": ("thigh_r", (0, -27, 86)),
}
frames = mounts.spare(*portrait.grasp(spare.skeleton()))
frames["Shoulder_R"] = ("clavicle_r", kit.PAD)
frames.update({"Mount_" + k: (bone, Matrix.Translation(p)) for k, (bone, p) in locations.items()})
report = mounts.attach(arm, frames)
report.update(
    parts={},
    choices=SETS,
    slot_choices=kit.OPTIONS,
    mixed_tints_linear=finish.MIXED,
    emission_linear=finish.EMISSION,
    sway=sway.spec(),
    slots=list(SLOTS),
    base=BASE,
    tints_linear=finish.TINTS,
    surface=finish.LAYOUT,
    interfaces=kit.SPEC,
    envelopes=kit.ENVELOPES,
    skeleton={
        "bones": len(skeleton),
        "root": "root",
        "scale": 1,
        "neck_centers_cm": {k: skeleton[k][0] for k in kit.ENVELOPES["neck_chain"]},
    },
)
seals = {o.name: o for o in kit.Seals().build()}
for slot, o in seals.items():
    o.name = "Lining_" + slot
    finish.coat(o, mat)
gauge = finish.health_display()
objects = {}
choices = {}
for family, cls in [
    ("Base", kit.Base),
    ("A01", kit.Starter),
    ("A05", kit.Heavy),
    ("A03", road.Barricade),
    (None, trial.Trial),
]:
    for o in cls().meshes():
        slot = o.name
        kind = family or kit.EXTRA.get(slot)
        if slot in SLOTS:
            name = part_name(kind, slot)
        elif kind == "A01":
            name = "Gear_" + slot
        else:
            bpy.data.objects.remove(o, do_unlink=True)
            continue
        choices[name] = kit.OPTIONS[slot].index(kind) if slot in SLOTS else 1
        o.name = name
        # Keep the location of scuffs and colour boundaries stable across LODs.
        finish.coat(o, mat, "Head" if name == "Head" else kind)
        spec = dict(
            slot=slot,
            hides=[BASE[slot]] if slot in SLOTS and kind != "Base" else [],
            files={},
            materials=[],
            seams=[k for k, v in kit.SPEC["seams"].items() if slot in v["parts"]],
            design=kind[1:3] if slot in SLOTS and kind != "Base" else None,
            weight=kit.WEIGHT[kind] if slot in SLOTS else None,
            spread_deg={"arms": 0, "legs": 0},
        )
        report["parts"][name] = spec
        # Protect the thin gauntlet over the sleeve when simplifying the kit.
        compact = 0.2 if slot == "Gloves" else 0.175
        ratios = (1, 0.34, 0.19, 0.055) if kind == "A11H" else (1, 0.37, compact, 0.055)
        for level, ratio in enumerate(ratios[:1] if len(args) > 1 else ratios):
            obj = duplicate(o)
            if level:
                delivery.decimate(obj, max(120, round(bk.tris(obj) * ratio)))
                obj.data.validate()
                delivery.limit_weights(obj)
                if slot == "Chest":
                    # Edge collapse can push a vertex beyond the flexible bellows.
                    limit = kit.ENVELOPES["soft_neck_radius"] - 0.01
                    for v in obj.data.vertices:
                        k = obj.vertex_groups[max(v.groups, key=lambda g: g.weight).group].name
                        if k.startswith("neck_") and v.co.xy.length > limit:
                            v.co.xy = v.co.xy.normalized() * limit
                if slot == "Gloves" and level >= 2:
                    # At a distance simplify away raised fingertip pads.
                    for v in obj.data.vertices:
                        k = obj.vertex_groups[max(v.groups, key=lambda g: g.weight).group].name
                        if "_03_" in k:
                            a, b = [kit.V(p) for p in skeleton[k][:2]]
                            core = a + (v.co - a).project(b - a)
                            v.co = core.lerp(v.co, 0.78 if level == 2 else 0.65)
            if slot in seals:
                extra = [duplicate(seals[slot])]
                if slot == "Chest" and kind != "Base":
                    extra.append(duplicate(gauge))
                combine(obj, extra)
            if level == 0:
                spec["materials"] = [m.name for m in obj.data.materials]
            rigkit.bind(obj, arm)
            suffix = f"_LOD{level}" if level else ""
            obj.name = name + suffix if level else name + "_Full"
            if len(args) == 1:
                path = out / ("SK_Spare_" + name + suffix + ".fbx")
                delivery.fbx(str(path), [arm, obj], {"ARMATURE", "MESH"})
                spec["files"][path.name] = dict(bytes=path.stat().st_size, triangles=bk.tris(obj))
            if level:
                bpy.data.objects.remove(obj, do_unlink=True)
            else:
                objects[name] = obj
        bpy.data.objects.remove(o, do_unlink=True)
        objects[name].name = name
for o in [*seals.values(), gauge]:
    bpy.data.objects.remove(o, do_unlink=True)

# Simple number controls work without a plug-in or an embedded Python script.
for slot in (*SLOTS, "Pouches", "Holster"):
    arm[slot] = 1 if slot in SLOTS else 0
    arm.id_properties_ui(slot).update(
        min=0,
        max=len(kit.OPTIONS[slot]) - 1 if slot in SLOTS else 1,
        description="0 = Unteranzug, 1 = Spare, 2 = Schachtwache, 3 = Leitplanke"
        + {
            "Helmet": ", 4 = Erbstück schwer",
            "Chest": ", 4 = Erbstück leicht",
            "Gloves": ", 4 = Glutwerk schwer",
        }.get(slot, "")
        if slot in SLOTS
        else "0 = aus, 1 = an",
    )
for name, obj in objects.items():
    slot = report["parts"][name]["slot"]
    value = choices[name]
    for attr in ("hide_render", "hide_viewport"):
        driver = obj.driver_add(attr).driver
        var = driver.variables.new()
        var.name = "choice"
        var.type = "SINGLE_PROP"
        var.targets[0].id = arm
        var.targets[0].data_path = '["' + slot + '"]'
        driver.expression = f"choice != {value}"


def equip(code):
    for v, slot in zip(code, SLOTS):
        arm[slot] = int(v)
    arm.update_tag()
    bpy.context.view_layer.update()
    assert sum(not ob.hide_render for ob in objects.values()) == 5


equip("11111")
scene.render.filepath = "//"
bpy.ops.object.select_all(action="DESELECT")
arm.select_set(True)
bpy.context.view_layer.objects.active = arm
for screen in bpy.data.screens:
    for area in screen.areas:
        space = area.spaces.active
        if area.type == "FILE_BROWSER" and space.params:
            space.params.directory = b"/" * 1023
            space.params.directory = b"//"
        if area.type == "VIEW_3D":
            space.overlay.show_overlays = False
            space.shading.color_type = "TEXTURE"
            space.region_3d.view_distance = 265
            space.region_3d.view_location = (0, 0, 96)
            space.region_3d.view_rotation = (
                Matrix.Rotation(1.21, 4, "Z") @ Matrix.Rotation(1.48, 4, "X")
            ).to_quaternion()
mat.node_tree.nodes.active = next(
    n for n in mat.node_tree.nodes if n.type == "TEX_IMAGE" and n.image.name == "T_Spare_D"
)
if len(args) == 1:
    sway.bake(arm, root)
    for name, spec in report["parts"].items():
        (out / f"SK_Spare_{name}.json").write_text(json.dumps(spec, indent=2) + "\n")
    (out / "sizes.json").write_text(json.dumps(report, indent=2) + "\n")
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(
        filepath=str(root / "wardrobe.blend"), compress=True, relative_remap=False, copy=True
    )
portrait.studio((760, 1152), 16)
for code in (
    kit.TRIAL,
    "41111",
    "14111",
    "11411",
    "44411",
    "33333",
    "31313",
    "13131",
    "11333",
    "00000",
    "11111",
    "22222",
    "12121",
    "21212",
    "02112",
):
    equip(code)
    bk.camera((515, -179, 119), (0, 0, 97), ortho=213)
    bk.shot(str(root / (code + ".png")))
bpy.data.materials["M_Health"].node_tree.nodes["Fill"].outputs[0].default_value = 0.67
bk.camera((-425, 245, 135), (0, 0, 97), ortho=213)
bk.shot(str(root / "rear.png"))

equip(kit.TRIAL)
bk.camera((-425, 245, 135), (0, 0, 97), ortho=213)
bk.shot(str(root / "trial-rear.png"))
bk.camera((460, -195, 172), (0, 0, 155), ortho=112)
bk.shot(str(root / "trial-close.png"))
