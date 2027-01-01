"""Proof from the exported scene data. Only the six suit stand-ins are repeated."""

import json
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import bpy
import common
import fixtures
import horizon
import journey
import landing
from forms import Part
from horizon import DEST, ROOT
from mathutils import Vector
from preview_kit import light, render


def read(path):
    return json.loads(path.read_text())


def sky(scene, spec):
    # Directions in Blender space. The left edge is north, the centre is south.
    verts, faces, coords = [], [], []
    for j in range(37):
        h = math.radians(spec["bottomDegrees"] + j * 2.5)
        for i in range(181):
            a = math.radians(i * 2)
            verts.append(
                (
                    8900 * math.sin(a) * math.cos(h),
                    8900 * math.cos(a) * math.cos(h),
                    25 + 8900 * math.sin(h),
                )
            )
            if i and j:
                k = len(verts) - 1
                faces.append((k - 182, k - 181, k, k - 1))
                for u, v in ((i - 1, j - 1), (i, j - 1), (i, j), (i - 1, j)):
                    coords.extend((u / 180, v / 36))
    mat = common.material("Clemency", (0, 0, 0))
    tree = mat.node_tree
    tex = tree.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(str(DEST / spec["image"]))
    emit = tree.nodes.new("ShaderNodeEmission")
    emit.inputs[1].default_value = 1.23
    tree.links.new(tex.outputs[0], emit.inputs[0])
    tree.links.new(emit.outputs[0], tree.nodes["Material Output"].inputs[0])
    dome = common.mesh_object("Clemency", verts, faces, [mat])
    dome.data.uv_layers.new().data.foreach_set("uv", coords)
    dome.visible_shadow = dome.visible_diffuse = dome.visible_glossy = False
    scene.world.color = (0.047, 0.072, 0.14)
    light("SUN", (15, -25, 19), (0, -20, 22), (0.85, 0.53, 0.51), 0.92, 0.19)
    light("SUN", (-6, -12, 32), (0, -22, 24), (0.43, 0.64, 1), 1.26, 0.38)


def cast(scene, folder, marks):
    with bpy.data.libraries.load(str(folder / "spare.blend"), link=False) as (a, b):
        b.objects = [n for n in a.objects if "_LOD" not in n]
    for img in bpy.data.images:
        if img.name.startswith("T_Spare"):
            if not img.packed_file:
                img.filepath = str(folder / (img.name + ".png"))
                img.reload()
            assert img.size[0]
    for obj in b.objects:
        if obj.type in ("ARMATURE", "MESH"):
            scene.collection.objects.link(obj)
            obj.hide_render = False
    scene.frame_set(0)
    bpy.context.view_layer.update()
    deps = bpy.context.evaluated_depsgraph_get()
    pieces = [
        bpy.data.meshes.new_from_object(obj.evaluated_get(deps))
        for obj in b.objects
        if obj.type == "MESH"
    ]
    for obj in b.objects:
        if obj.name in scene.collection.objects:
            scene.collection.objects.unlink(obj)
    actors = []
    for name, row in marks.items():
        anchor = bpy.data.objects.new(name, None)
        scene.collection.objects.link(anchor)
        anchor.location = journey.metres(row["feetCm"])
        anchor.rotation_euler.z = -math.radians(row["yaw"])
        anchor.scale = (0.01,) * 3
        for mesh in pieces:
            obj = bpy.data.objects.new(name + "_" + mesh.name, mesh)
            scene.collection.objects.link(obj)
            obj.parent = anchor
        actors.append((anchor, row))
    return actors


def landscape(site, art, core=False):
    plants = art / "plants"
    if core:
        from reference.woodland import woodland

        woodland(site, art)
    else:
        site.rows.extend(
            r
            for r in read(art / "export/plants/kern.json")["instances"]
            if r["zone"] == "wald_sued"
        )
        for row in site.rows:
            if row["zone"] == "wald_sued":
                row["minLOD"] = 2
        site.load(plants, art / "export/plants/T_Wetland.png")
    marker = read(art / "export/plants/Wahrzeichen/Standort.json")
    with bpy.data.libraries.load(str(plants / "Wahrzeichen.blend"), link=False) as (
        _a,
        b,
    ):
        b.meshes = [marker["mesh"] + "_LOD1"]
    tree = bpy.data.objects.new("Totholz", b.meshes[0])
    tree.scale = (0.01,) * 3
    tree.location = journey.metres(marker["cm"])
    tree.rotation_euler.z = -math.radians(marker["yaw"])
    site.scene.collection.objects.link(tree)
    if not core:
        # Ground reference until the terrain is installed. No landscape is exported here.
        p = Part(1)
        p.box("marsh", (0, -4000, -17), (15000, 8050, 2))
        p.object(
            "Waterline", {"marsh": common.material("Mire", (0.037, 0.064, 0.079), 0.36)}
        )
    p = Part(1)
    # Low ground mist, as in the swamp brief. Both signal rays and the sky stay above it.
    mist = bpy.data.materials.new("Ground mist")
    mist.use_nodes = True
    tree = mist.node_tree
    output = tree.nodes["Material Output"]
    tree.nodes.remove(tree.nodes["Principled BSDF"])
    scatter = tree.nodes.new("ShaderNodeVolumeScatter")
    scatter.inputs["Color"].default_value = (0.50, 0.57, 0.78, 1)
    scatter.inputs["Anisotropy"].default_value = 0.26
    height = tree.nodes.new("ShaderNodeSeparateXYZ")
    tree.links.new(
        tree.nodes.new("ShaderNodeNewGeometry").outputs["Position"], height.inputs[0]
    )
    fade = tree.nodes.new("ShaderNodeMapRange")
    fade.interpolation_type = "SMOOTHSTEP"
    for socket, val in zip(
        ("From Min", "From Max", "To Min", "To Max"),
        (-14, 18, 0.0028 if core else 0.007, 0),
        strict=True,
    ):
        fade.inputs[socket].default_value = val
    tree.links.new(height.outputs["Z"], fade.inputs["Value"])
    tree.links.new(fade.outputs[0], scatter.inputs["Density"])
    tree.links.new(scatter.outputs[0], output.inputs["Volume"])
    p.box("fog", (0, -395, -2), (1640, 706, 40))
    p.object("Low mist", {"fog": mist})
    p = Part(1)
    p.box("floor", (0, -21, 23.75), (12, 6, 0.5))
    p.object("Terrace", {"floor": bpy.data.materials["Ref_Tread"]})


def models(scene, data):
    mats = {
        k: common.material(k, r["colorLinear"], r["roughness"], 0, r["emission"])
        for k, r in read(DEST / "material.json").items()
    }
    targets = []
    for row in data["instances"]:
        key = row["mesh"]
        bpy.ops.import_scene.fbx(
            filepath=str(DEST / (key + ".fbx")), use_anim=False, use_image_search=False
        )
        obj = bpy.data.objects[key]
        obj.location = journey.metres(row["cm"])
        obj.rotation_euler.z = -math.radians(row["yaw"])
        for i, m in enumerate(obj.data.materials):
            obj.data.materials[i] = mats[m.name.split(".")[0]]
        if "switch" in row:
            targets.append(obj)
    bulbs = fixtures.preview(data)
    scene.camera = None
    return targets, bulbs


def check(scene, data, targets, actors):
    bpy.context.view_layer.update()
    deps = bpy.context.evaluated_depsgraph_get()
    eye = journey.metres(data["camera"][-1]["eyeCm"])
    path = [journey.metres(point) for point in data["cameraPathCm"]]
    for a, b in ((path[0], path[1]), (path[1], path[2])):
        for dx in (-0.08, 0, 0.08):
            for dz in (-0.08, 0, 0.08):
                origin = a + Vector((dx, 0, dz))
                hit, _, _, _, first, _ = scene.ray_cast(
                    deps, origin, (b - a).normalized(), distance=(b - a).length
                )
                assert not hit, first.name
    shoulder = journey.metres(data["camera"][0]["eyeCm"])
    for name in ("Garrity", "Tully"):
        face = journey.metres(data["cast"][name]["feetCm"]) + Vector((0, 0, 1.66))
        direction = face - shoulder
        hit, _, _, _, first, _ = scene.ray_cast(
            deps, shoulder, direction.normalized(), distance=direction.length + 0.12
        )
        assert hit and first.name.startswith(name + "_"), (name, first and first.name)
    for actor, row in actors:
        actor.rotation_euler.z = -math.radians(row["endYaw"])
    bpy.context.view_layer.update()
    for obj in targets:
        faces = [
            f
            for f in obj.data.polygons
            if obj.data.materials[f.material_index].name.startswith(
                ("M_H9_Ring", "M_H9_Ore", "M_H9_Beacon")
            )
        ]
        assert faces, obj.name
        seen = set()
        for f in faces:
            direction = obj.matrix_world @ f.center - eye
            hit, _, _, index, first, _ = scene.ray_cast(
                deps, eye, direction.normalized(), distance=8500
            )
            if hit and first == obj:
                seen.add(
                    obj.data.materials[obj.data.polygons[index].material_index].name
                )
        print(obj.name, sorted(seen), flush=True)
        for m in {obj.data.materials[f.material_index].name for f in faces}:
            assert m in seen, (obj.name, m)
    print("Line of sight OK", flush=True)


def proof(art, folder, out, width, samples, shots):
    data = read(DEST / "ende.json")
    horizon.verify(data)
    site = journey.Site("landing")
    journey.LIB["Landing"] = landing.KIT
    scene = site.scene
    site.rows.extend(
        r
        for r in read(ROOT / "landing/szene.json")["instances"]
        if r["zone"] == "aussen_dach"
    )
    landscape(site, art, "terrain" in shots)
    sky(scene, data["sky"])
    actors = cast(scene, folder, data["cast"])
    targets, bulbs = models(scene, data)
    check(scene, data, targets, actors)
    if "cut" in shots:
        import terrain

        def eye(x, y, z):
            return [100 * x, -100 * y, 100 * (terrain.height(x, y) + z)]

        data["camera"].append(
            {
                "name": "cut",
                "eyeCm": eye(-39, -135, 1.65),
                "aimCm": eye(-31, -157, 2.45),
                "hfov": 78,
            }
        )
    if "evening" in shots or "cut" in shots:
        from reference.woodland import evening

        evening(scene)
        data["camera"].append(
            {
                "name": "evening",
                "eyeCm": [0, 2130, 2575],
                "aimCm": [1100, 22130, -45],
                "hfov": 68,
            }
        )
    for shot in data["camera"]:
        key = shot["name"]
        if key not in shots:
            continue
        shoulder = key == "shoulder"
        for actor, row in actors:
            actor.rotation_euler.z = -math.radians(row["yaw" if shoulder else "endYaw"])
        for obj in targets:
            obj.hide_render = key in ("shoulder", "rail", "evening", "cut")
        for bulb, _ in bulbs:
            bulb.hide_render = key in ("shoulder", "rail", "evening", "cut")
        cam = common.camera(
            scene,
            journey.metres(shot["eyeCm"]),
            journey.metres(shot["aimCm"]),
            18 / math.tan(math.radians(shot["hfov"] / 2)),
        )
        cam.data.clip_end = data["sky"]["farClipCm"] / 100
        cam.data.clip_start = 0.05
        render(scene, str(out / (key + ".png")), width, samples)


if __name__ == "__main__":
    art, folder, out, width, samples, *shots = sys.argv[sys.argv.index("--") + 1 :]
    proof(Path(art), Path(folder), Path(out), int(width), int(samples), shots)
