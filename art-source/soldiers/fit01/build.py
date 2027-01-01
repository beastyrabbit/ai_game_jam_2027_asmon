"""Re-use the actual exported modules, including seam strips and their original weights."""

import sys, json, time
from pathlib import Path
import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import proportions as fit
from proportions import here, ck
import kit
import blkit as bk, delivery, rigkit, portrait

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
out.mkdir(parents=True, exist_ok=True)
scene = bk.reset()
root = here.parents[1] / "export/spare/modules"
with bpy.data.libraries.load(str(here.parent / "wardrobe.blend")) as (data, dest):
    dest.materials = ["M_Spare", "M_Health"]
mats = {m.name: m for m in dest.materials}
arm = rigkit.armature(fit.B)
rows = {}


def read(code, fixed=None):
    chunks = []
    for part in kit.outfit(code):
        source, (ob,) = ck.import_fbx(root / f"SK_Spare_{part}.fbx")
        assert set(source.data.bones.keys()) == set(fit.B)
        ob.parent = None
        ob.modifiers.clear()
        ob.matrix_world.identity()
        for slot in ob.material_slots:
            slot.material = mats[slot.material.name.split(".")[0]]
        bpy.data.objects.remove(source, do_unlink=True)
        if fixed is not None:
            sex, w = fixed
            base, offsets, _ = fit.targets(ob)
            coords(ob, base + np.einsum("i,ijk->jk", [float(sex == "F"), *w], offsets))
        chunks.append(ob)
    bpy.ops.object.select_all(action="DESELECT")
    for ob in chunks:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = chunks[0]
    bpy.ops.object.join()
    ob = chunks[0]
    rigkit.bind(ob, arm)
    return ob


def copy(ob, name):
    o = ob.copy()
    o.name = name
    o.data = ob.data.copy()
    scene.collection.objects.link(o)
    return o


def coords(o, p):
    o.data.vertices.foreach_set("co", np.asarray(p, "f").ravel())
    o.data.update()


def export(o):
    path = out / ("SK_" + o.name + ".fbx")
    delivery.fbx(str(path), [arm, o], {"MESH", "ARMATURE"})
    rows[o.name] = dict(
        bytes=path.stat().st_size, triangles=bk.tris(o), vertices=len(o.data.vertices)
    )
    print(o.name, rows[o.name], flush=True)


def deform(o, p, mat):
    posed = np.zeros_like(p)
    for v in o.data.vertices:
        for g in v.groups:
            posed[v.index] += g.weight * fit.apply(
                mat[o.vertex_groups[g.group].name], p[v.index]
            )
    return posed


def clean(o):
    bpy.data.objects.remove(o, do_unlink=True)


def shape(sex, weights):
    return p + (delta * np.array([float(sex == "F"), *weights])[:, None, None]).sum(0)


info = dict(
    sets={},
    presets=fit.presets,
    files=rows,
    hit_capsule=fit.capsule,
    controls=fit.controls,
    targets=fit.shapes,
)
for kind, code in (("Body", "00000"), ("A01", "11111")):
    t = time.perf_counter()
    original = read(code)
    p, delta, lock = fit.targets(original)
    if kind == "Body":
        crown = float(p[:, 2].max())
        info["base_crown_cm"] = crown
    info["sets"][kind] = dict(
        parts=list(kit.outfit(code)),
        hard_vertices=int(lock.sum()),
        soft_vertices=int((~lock).sum()),
    )
    for sex in ("F", "M"):
        obj = copy(original, kind + "_" + sex)
        base = shape(sex, [0, 0, 0])
        coords(obj, base)
        obj.shape_key_add(name="Basis")
        for i, k in enumerate(fit.shapes):
            key = obj.shape_key_add(name=k, from_mix=False)
            key.data.foreach_set("co", np.asarray(base + delta[i + 1], "f").ravel())
        export(obj)
        clean(obj)
    info["sets"][kind]["build_seconds"] = round(time.perf_counter() - t, 3)
    if kind == "Body":
        clean(original)
        continue
    for i, (sex, h, w, c) in enumerate(fit.presets):
        obj = read(code, (sex, w))
        obj.name = "A01_Fixed_" + str(i + 1)
        m = fit.rest(h, c, crown)
        data = np.array([v.co[:] for v in obj.data.vertices])
        export(obj)
        display = copy(obj, "Example_" + str(i + 1))
        clean(obj)
        display.modifiers.clear()
        display.parent = None
        coords(display, deform(display, data, m))
        display.location.y = (i - 2.5) * 135
        display.rotation_euler.z = -0.16
    clean(original)
clean(arm)
info["costs"] = {}
for count in (1, 12, 36):
    base = sum(rows["Body_" + s]["bytes"] for s in ("M", "F"))
    gear = sum(rows["A01_" + s]["bytes"] for s in ("M", "F"))
    fixed = sum(rows["A01_Fixed_" + str(i + 1)]["bytes"] for i in range(6))
    info["costs"][count] = dict(
        shared_body=base,
        morph_armor=gear * count,
        morph_total=base + gear * count,
        fixed_six=base + fixed * count,
        sets_to_fit=count,
    )
(out / "Fit01.json").write_text(json.dumps(info, indent=2) + "\n")
portrait.studio((2430, 756), 15)
floor = bpy.data.objects["floor"]
floor.scale.y *= 7
for lamp in list(scene.objects):
    if lamp.type != "LIGHT" or lamp.data.type != "AREA":
        continue
    lamp.data.energy *= 0.68
    for s in (-1, 1):
        extra = lamp.copy()
        scene.collection.objects.link(extra)
        extra.location.y += s * 270
bk.camera((965, 0, 120), (0, 0, 103), ortho=833)
bk.shot(out / "line.png")

# Compare the same equipment in the tested stances. The bottom of each boot is
# placed on the paper floor only for this illustration.
with bpy.data.libraries.load(str(here.parents[1] / "weapons/rifle.blend")) as (
    data,
    dest,
):
    dest.materials = ["M_Field", "M_Ammo_Rifle"]
rifle_arm, rifle = ck.import_fbx(here.parents[1] / "export/rifle/SK_Rifle.fbx")
for item in rifle:
    for m in item.material_slots:
        m.material = bpy.data.materials[m.material.name.split(".")[0]]
    item.hide_render = True
    item.parent = None
    item.modifiers.clear()
clean(rifle_arm)
from mathutils import Matrix

for i, (sex, h, w, c) in enumerate(fit.presets):
    show = bpy.data.objects["Example_" + str(i + 1)]
    fixed, (base,) = ck.import_fbx(out / f"SK_A01_Fixed_{i + 1}.fbx")
    points = np.array([v.co[:] for v in base.data.vertices])
    name = ["aim", "run", "crouch", "run", "crouch", "aim"][i]
    m, weapon, _ = fit.moved(fit.rest(h, c, crown), name)
    verts = deform(base, points, m)
    coords(show, verts)
    show.location.z = -verts[:, 2].min()
    show.rotation_euler.z = -1.52 if weapon is not None else -0.53
    bpy.context.view_layer.update()
    if weapon is not None:
        for obj in rifle:
            gun = copy(obj, "Grip")
            gun.hide_render = False
            gun.matrix_world = show.matrix_world @ Matrix(weapon.tolist())
    clean(base)
    clean(fixed)
bk.camera((965, 0, 124), (0, 0, 103), ortho=833)
bk.shot(out / "poses.png")
