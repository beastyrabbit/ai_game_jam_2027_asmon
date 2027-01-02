"""Matched head cameras. Render raw charts for the master and reimport for the game."""

import sys, bpy, numpy as np
from pathlib import Path
from mathutils import Vector


here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "lib")]
from grid06f import read, faces, optics
import blkit as bk

args = sys.argv[sys.argv.index("--") + 1 :]
root = Path(args[0])
rev = args[1]
test = "test" in args
raking = "raking" in args
both = "both" in args


def shader(key):
    m = bpy.data.materials.new(key)
    m.use_nodes = True
    tree = m.node_tree
    b = tree.nodes["Principled BSDF"]
    if key in ["Temple", "Gum", "Tongue", "Palate", "Fan"]:
        b.inputs["Subsurface Weight"].default_value = 0.085
        b.inputs["Subsurface Scale"].default_value = 0.14
    b.inputs["IOR"].default_value = {"Temple": 1.39, "Lens": 1.43}.get(key, 1.46)
    if key == "Lens":
        b.inputs["Specular IOR Level"].default_value = 0.68
        b.inputs["Coat Weight"].default_value = 1.0
        b.inputs["Coat IOR"].default_value = 1.50
        b.inputs["Coat Roughness"].default_value = 0.022
    if key in ("Gum", "Tongue", "Palate"):
        b.inputs["Coat Weight"].default_value = 0.44
        b.inputs["Coat Roughness"].default_value = 0.115
    return m, b, tree


def high():
    mats = {}
    for name, key, p, c, holes, S in read(root, rev == "cage"):
        f = faces(name, p.shape, holes, S)
        if key not in mats:
            m, b, tree = shader(key)
            col = tree.nodes.new("ShaderNodeVertexColor")
            col.layer_name = "Pigment"
            tree.links.new(col.outputs[0], b.inputs["Base Color"])
            tree.links.new(col.outputs[1], b.inputs["Roughness"])
            from export06f import detail

            detail(tree, b, key, col.outputs[1])
            mats[key] = m
        mesh = bpy.data.meshes.new(name)
        mesh.vertices.add(p.size // 3)
        mesh.vertices.foreach_set("co", p.ravel())
        mesh.loops.add(f.size)
        mesh.loops.foreach_set("vertex_index", f.ravel())
        mesh.polygons.add(len(f))
        mesh.polygons.foreach_set("loop_start", np.arange(0, f.size, 3, dtype="i"))
        mesh.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
        mesh.update(calc_edges=True)
        layer = mesh.color_attributes.new(
            name="Pigment", type="FLOAT_COLOR", domain="POINT"
        )
        c = c.copy()
        col = c[:, :, :3]
        c[:, :, :3] = np.where(
            col <= 0.04045, col / 12.92, ((col + 0.055) / 1.055) ** 2.4
        )
        layer.data.foreach_set("color", c.ravel())
        mesh.materials.append(mats[key])
        if name.startswith("Temple"):
            if "Lens" not in mats:
                m, b, tree = shader("Lens")
                col = tree.nodes.new("ShaderNodeVertexColor")
                col.layer_name = "Pigment"
                tree.links.new(col.outputs[0], b.inputs["Base Color"])
                tree.links.new(col.outputs[1], b.inputs["Roughness"])
                mats["Lens"] = m
            mesh.materials.append(mats["Lens"])
            mesh.polygons.foreach_set("material_index", optics(c, f).astype("i"))
        ob = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(ob)
        yield ob


sc = bk.reset()
if rev == "04":
    base = root.parent / "runner04"
    bpy.ops.wm.open_mainfile(filepath=str(base / "Runner04.blend"))
    sc = bpy.context.scene
    for im in bpy.data.images:
        if im.source == "FILE" and not im.packed_file:
            im.filepath = str(
                (base / "2048" if im.name.startswith("Runner_Plate_") else base)
                / im.name
            )
    sc.frame_set(0)
    ob = bpy.data.objects["SK_Runner04"]
    arm = bpy.data.objects["Armature"]
    bone = arm.pose.bones["head"]
    transform = arm.matrix_world @ bone.matrix @ bone.bone.matrix_local.inverted()
    ob.matrix_world = transform.inverted() @ ob.matrix_world
    arm.matrix_world = transform.inverted() @ arm.matrix_world
    # Retain exactly the head branch of the old skeleton for this comparison.
    import bmesh

    names = ("head", "jaw", "lid_l", "lid_r", "tusk_l", "tusk_r", "fan_l", "fan_r")
    keep = {g.index for g in ob.vertex_groups if g.name in names}
    unwanted = [
        v.index
        for v in ob.data.vertices
        if not any(w.group in keep and w.weight > 0.5 for w in v.groups)
    ]
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[bm.verts[i] for i in unwanted], context="VERTS")
    bm.to_mesh(ob.data)
    bm.free()
    objs = [ob]
elif rev == "game":
    from export06f import imported

    objs = imported(root, shader)
    sc = bpy.context.scene
else:
    objs = list(high())
w = 840 if test else 1296
bk.studio(
    (w, 2 * w // 3), 4 if test else 11, (0.03, 0.04, 0.04), False, sun=0, strength=0.44
)
sc.cycles.device = "CPU"
sc.cycles.max_bounces = 4
sc.cycles.use_adaptive_sampling = True
sc.cycles.adaptive_threshold = 0.035
sc.cycles.sample_clamp_indirect = 3
sc.render.use_persistent_data = True
world = sc.world.node_tree
env = world.nodes.new("ShaderNodeTexEnvironment")
env.image = bpy.data.images.load(
    str(Path(bpy.utils.system_resource("DATAFILES")) / "studiolights/world/forest.exr")
)
world.links.new(env.outputs[0], world.nodes["Background"].inputs[0])
target = Vector((83, 0, 50))
lights = []
for delta, power, tint, size in [
    ((-115, 56, 94), 305000, (1, 0.84, 0.64), 65),
    ((80, 53, 133), 225000, (0.87, 0.91, 1), 90),
    ((86, 45, -39), 103000, (0.62, 0.76, 1), 68),
    ((22, -89, 40), 220000, (1, 0.71, 0.46), 75),
]:
    lamp = bpy.data.lights.new("Canopy", "AREA")
    lamp.energy = power
    lights.append((lamp, power))
    lamp.size = size
    lamp.color = tint
    o = bpy.data.objects.new(lamp.name, lamp)
    sc.collection.objects.link(o)
    o.location = target + Vector(delta)
    o.rotation_euler = (-Vector(delta)).to_track_quat("-Z", "Y").to_euler()
for mode in ["gray", "color", "wire"]:
    if mode not in args:
        continue
    old = []
    for ob in objs:
        old.append(list(ob.data.materials))
    if mode != "color":
        m, b, tree = shader("Clay")
        b.inputs["Base Color"].default_value = (0.34, 0.34, 0.34, 1)
        b.inputs["Roughness"].default_value = 0.64
        if mode == "wire":
            line = tree.nodes.new("ShaderNodeWireframe")
            line.use_pixel_size = True
            line.inputs[0].default_value = 0.68
            mix = tree.nodes.new("ShaderNodeMixRGB")
            mix.inputs[1].default_value = (0.59, 0.52, 0.39, 1)
            mix.inputs[2].default_value = (0.006, 0.009, 0.009, 1)
            tree.links.new(line.outputs[0], mix.inputs[0])
            tree.links.new(mix.outputs[0], b.inputs["Base Color"])
        for ob in objs:
            for j in range(len(ob.data.materials)):
                ob.data.materials[j] = m
    for dst, point, offset, lens in [
        (200, (79, 0, 49), (0.96, 1, 0.29), 37),
        (50, (88, 20, 47), (0.52, 1, 0.37), 32),
        (52, (101, 4, 38), (0.96, 0.42, 0.20), 34),
        (60, (100, 10, 29), (1, 0.57, -0.15), 34),
        (90, (92, 0, 40), (1, 0.34, 0.08), 31),
    ]:
        if str(dst) not in args:
            continue
        if mode == "wire" and dst != 200:
            continue
        # Raking key and weak fill reveal the muzzle profile, chitin pores,
        # terraces and socket transitions without changing the paired cameras.
        passes = (
            [("raking-", True), ("", False)]
            if (both and dst in (200, 50) and mode != "wire")
            else [
                (
                    "raking-" if (raking and dst != 90 and mode != "wire") else "",
                    raking or dst == 90,
                )
            ]
        )
        t = Vector(point)
        bk.camera(t + Vector(offset).normalized() * dst, t, lens)
        for tag, use_raking in passes:
            for (lamp, power), fraction in zip(lights, (1.45, 0.12, 0.08, 0.39)):
                lamp.energy = power * (fraction if use_raking else 1)
            if mode == "color" and dst == 200 and tag != "" and "save" in args:
                for im in bpy.data.images:
                    if im.source == "FILE" and im.users and not im.packed_file:
                        im.pack()
                bpy.ops.wm.save_as_mainfile(
                    filepath=str(root / "Head06f.blend"), compress=True, copy=True
                )
            bk.shot(
                root
                / (("test-" if test else "") + rev + "-" + tag + mode + str(dst) + ".png")
            )
    for ob, arr in zip(objs, old):
        for j, m in enumerate(arr):
            ob.data.materials[j] = m
