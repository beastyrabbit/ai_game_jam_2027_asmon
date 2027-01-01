"""Roof proof from Hain tree assemblies and the round-tripped terrain tiles."""

import json
import math
import runpy
from functools import lru_cache

import bpy
import common
import numpy as np
import terrain
from mathutils import Matrix


def read(path):
    return json.loads(path.read_text())


def cover(env):
    # Silt supplies the same leaf, soil, moss and relief textures as the woodland.
    bs = env["bs"]
    node, mix, tint, mul, remap, setin = (
        env[k] for k in ("node", "mix", "tint", "mul", "remap", "setin")
    )
    control = node("TexImage")
    control.image = bpy.data.images.load(
        str(terrain.ROOT / terrain.image_name("cover"))
    )
    control.image.colorspace_settings.name = "Non-Color"
    control.extension = "EXTEND"
    wet, rock, grass = node("SeparateXYZ", control.outputs[0]).outputs
    # A film on the banks, none on the dry grass or the bare ridgeline.
    bank = node("Attribute")
    bank.attribute_name = "bank"
    setin(bs, "Coat Weight", mul(0.18, bank.outputs["Fac"]))
    setin(bs, "Roughness", remap(wet, 0, 1, 0.93, 0.54))
    setin(bs, "Specular IOR Level", remap(wet, 0, 1, 0.065, 0.33))
    soil = bs.inputs[0].links[0].from_socket
    base = tint(soil, (0.64, 0.77, 0.41))
    grain = env["turbulence"](360)
    blade = env["turbulence"](39)
    turf = mix(
        remap(blade, 0.32, 0.71), (0.022, 0.035, 0.009, 1), (0.116, 0.139, 0.032, 1)
    )
    base = mix(grass, base, turf)
    shale = node("TexImage")
    shale.image = bpy.data.images.load(
        str(terrain.ROOT.parent / "beschlaege/Stone_C.png")
    )
    shale.projection = "BOX"
    shale.projection_blend = 0.28
    setin(shale, 0, env["tile"](340))
    crag = mix(
        remap(grain, 0.39, 0.61),
        tint(shale.outputs[0], (0.27, 0.29, 0.26)),
        tint(shale.outputs[0], (0.74, 0.67, 0.54)),
    )
    moss = tint(env["tex"]("moss", "diff", env["tile"](72)), (0.57, 0.74, 0.19))
    crag = mix(remap(blade, 0.46, 0.74, 0, 0.72), crag, moss)
    colour = mix(rock, base, crag)
    setin(bs, 0, colour)
    original = bs.inputs["Normal"].links[0].from_socket
    setin(
        bs,
        "Normal",
        env["relief"](
            mul(rock, grain), 18, env["relief"](mul(grass, blade), 3, original)
        ),
    )

    # Newer plant mixes also use a diffuse branch for dry soil.
    for node in env["nt"].nodes:
        if node.type == "BSDF_DIFFUSE":
            setin(node, 0, colour)
            setin(node, "Normal", bs.inputs["Normal"].links[0].from_socket)


def ground_material(src, images):
    ns = runpy.run_path(str(src / "shore/surfaces.py"), init_globals={"bpy": bpy})
    ns["images"].update({im.name: im for im in images})

    # The plant shader expects centimetres. The world scene uses metres.
    scaled = ns["tile"]
    bump = ns["relief"]

    def tile(k):
        return scaled(k / 100)

    def relief(h, d, normal=None):
        return bump(h, d / 100, normal)

    env = ns["shader"].__globals__
    env["dest"] = src.parent / "export/plants/hain"
    env["tile"] = tile
    env["relief"] = relief
    # Plant scripts share the shader nodes created at call time in one namespace.
    exec((src / "hain/silt.py").read_text(), env)  # noqa: S102
    ground = env["silt"](world_masks=True)
    cover(env)
    return ground


def materials(src):
    with bpy.data.libraries.load(str(src / "shore/Ufer.blend"), link=False) as (a, b):
        b.objects = [
            next(n for n in a.objects if n.startswith(k))
            for k in ("SM_Nah_Hohlstamm", "SM_Nah_Laub")
        ]
        b.images = [n for n in a.images if n.startswith(("forest_floor", "moss_"))]
    trunk, leaf = b.objects
    ground = ground_material(src, b.images)
    env = runpy.run_path(
        str(src / "hain/material.py"),
        init_globals={"bpy": bpy, "src": src, "json": json},
    )
    masked = runpy.run_path(
        str(src / "benchmark/read_crown.py"), init_globals={"bpy": bpy}
    )["read_crown"]
    solid = leaf.data.materials[0]
    cutout = masked(src.parent / "export/plants/benchmark", solid).materials[1]
    return ground, solid, cutout, env["bark"], trunk.data.materials[0]


def woodland(site, art):
    src = art / "plants"
    base = art / "export/plants"
    forms = read(base / "hain/Formen.json")
    rows = read(base / "kern-hain.json")["instances"]
    for row in rows:
        if row["zone"] != "wald_sued":
            continue
        x, y, _ = row["cm"]
        row["cm"][2] = terrain.height(x / 100, -y / 100) * 100
        if row["mesh"] not in forms:
            site.rows.append(dict(row, minLOD=2))
    site.load(src, base / "T_Wetland.png")
    ground, solid, cutout, bark, plain = materials(src)
    geom = runpy.run_path(str(src / "hain/geometry.py"))
    with bpy.data.libraries.load(str(src / "Baumgarten.blend"), link=False) as (_, b):
        b.materials = [
            "M_Baumdach_Honig",
            "M_Baumdach_Moos",
            "M_Wetland",
            "M_Aufsitzer",
        ]
    gold, leaves, wet, growth = b.materials

    @lru_cache(None)
    def mesh(key, lod, family=None):
        name = key + "_LOD" + str(lod)
        data = geom["geometry"](geom["models"](key)[name], name)
        if family:
            data.materials.append(bark(plain, family))
        elif key.startswith("SM_Wald"):
            data.materials.append(solid)
            data.materials.append(cutout)
        else:
            data.materials.append(
                gold
                if "Faecher" in key
                else leaves
                if "SM_Dach_" in key
                else growth
                if "SM_Auf_" in key
                else wet
            )
        return data

    @lru_cache(None)
    def tree(tag, lod):
        f = forms[tag]
        group = bpy.data.collections.new(tag + str(lod))
        for k in f["wood"]:
            group.objects.link(bpy.data.objects.new(k, mesh(k, lod, f["family"])))
        level = f["levels"][lod]
        for i, r in enumerate(f["canopy"]):
            k = r["mesh"]
            sl = level["canopy"][k]
            if sl < 0 or i in level["omit"]:
                continue
            ob = bpy.data.objects.new(k, mesh(k, sl))
            group.objects.link(ob)
            ob.matrix_world = geom["matrix"](r)
        return group

    for r in rows:
        if r["zone"] != "wald_sued" or r["mesh"] not in forms:
            continue
        x, y, z = r["cm"]
        ob = bpy.data.objects.new(r["mesh"], None)
        site.scene.collection.objects.link(ob)
        ob.instance_type = "COLLECTION"
        distance = math.dist((x, y, z), (0, 2130, 2575)) / r["scale"][2]
        ob.instance_collection = tree(r["mesh"], 2 if distance < 9600 else 3)
        ob.matrix_world = Matrix.Scale(0.01, 4) @ geom["matrix"](r)
    scene = read(terrain.ROOT / "szene.json")
    mats = read(terrain.ROOT / "material.json")
    for row in scene["instances"]:
        name = row["mesh"]
        if row["cm"][1] < -3000:
            continue
        bpy.ops.import_scene.fbx(
            filepath=str(terrain.ROOT / (name + ".fbx")),
            use_anim=False,
            use_image_search=False,
        )
        objects = [o for o in bpy.context.selected_objects if o.type == "MESH"]
        first = min(objects, key=lambda ob: ob.name)
        for obj in objects:
            if obj != first:
                obj.hide_render = True
        ob = first
        mat = ob.data.materials[0].name.split(".")[0]
        if mat == "M_MireGround":
            ob.data.materials[0] = ground
            x, y, _ = row["cm"]
            weights = np.asarray(
                [
                    list(
                        terrain.sample(
                            round(x / 100 + v.co.x * ob.matrix_world.to_scale()[0], 4),
                            round(-y / 100 + v.co.y * ob.matrix_world.to_scale()[0], 4),
                        )[1].values()
                    )
                    for v in ob.data.vertices
                ],
                dtype="f",
            )
            for j, k in enumerate(terrain.MASKS):
                ob.data.attributes.new(k, "FLOAT", "POINT").data.foreach_set(
                    "value", weights[:, j].copy()
                )
        else:
            spec = mats[mat]
            ob.data.materials[0] = common.material(
                "Ref_" + mat, spec["colorLinear"], spec["roughness"]
            )
        ob.matrix_world = (
            Matrix.Translation((row["cm"][0] / 100, -row["cm"][1] / 100, 0))
            @ ob.matrix_world
        )


def evening(scene):
    """Two low suns and their matching discs. Only for the daylight proof."""
    from math import cos, radians, sin

    from preview_kit import light

    sky = bpy.data.objects["Clemency"]
    for obj in scene.objects:
        if obj.type == "LIGHT" and obj.data.type == "SUN":
            obj.hide_render = True
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes["Background"]
    bg.inputs[0].default_value = (0.51, 0.64, 0.86, 1)
    bg.inputs[1].default_value = 1.28
    tree = sky.data.materials[0].node_tree
    tex = next(n for n in tree.nodes if n.type == "TEX_IMAGE")
    width, rows = 4096, 1024
    img = bpy.data.images.new("Dusk", width, rows, float_buffer=True)
    pixels = np.ones((rows, width, 4), "f")
    x = np.arange(width, dtype="f")[None, :] * 360 / width
    y = np.arange(rows, dtype="f")[:, None] * 90 / rows - 12
    clouds = np.zeros((rows, width), "f")
    rng = np.random.default_rng(411)
    for k in range(7):
        n = 20 << k
        field = rng.normal(size=(n // 2 + 2, n + 1)).astype("f")
        u = x * n / 360
        v = (y + 12) * n / 180
        i, j = u.astype(int), v.astype(int)
        a, b = u - i, v - j
        a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
        clouds += 0.58**k * (
            (1 - a) * ((1 - b) * field[j, i] + b * field[j + 1, i])
            + a * ((1 - b) * field[j, i + 1] + b * field[j + 1, i + 1])
        )
    pixels[:, :, :3] = (0.06, 0.24, 0.63)
    pixels[:, :, :3] += np.exp(-abs(y) / 9)[:, :, None] * (2.55, 0.91, 0.21)
    cloud = np.clip(clouds * 0.36 + 0.21, 0, 0.92) * np.exp(-(((y - 10) / 11) ** 2))
    pixels[:, :, :3] = pixels[:, :, :3] * (1 - cloud[:, :, None]) + cloud[
        :, :, None
    ] * (0.64, 0.36, 0.44)
    from daylight import SUNS

    for _, az, el, r, color, power in SUNS:
        a, e = radians(az), radians(el)
        light(
            "SUN",
            (cos(e) * sin(a), cos(e) * cos(a), sin(e)),
            (0, 0, 0),
            color,
            power,
            radians(2 * r),
        )
        d = np.hypot(x - az, y - el)
        halo = (
            np.exp(-d / 4) * 3 + np.exp(-d / r) * 6 + (d < r) * (24 if az == 156 else 6)
        )
        pixels[:, :, :3] += halo[:, :, None] * color
    img.pixels.foreach_set(pixels.ravel())
    img.update()
    tex.image = img
