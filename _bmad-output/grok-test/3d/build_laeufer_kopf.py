#!/usr/bin/env python3
"""Build a runner head and neck, then render it beside the existing model."""

from __future__ import annotations

import math
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector

ROOT = Path(__file__).resolve().parent
OUT = ROOT / "bilder"
OUT.mkdir(parents=True, exist_ok=True)
OLD_FBX = Path(__file__).resolve().parent / "quelle-alt" / "SK_Beetle_Runner.fbx"
OLD_D = Path(__file__).resolve().parent / "quelle-alt" / "T_Beetle_D.png"
OLD_N = Path(__file__).resolve().parent / "quelle-alt" / "T_Beetle_N.png"

CAM_LOC = Vector((1.35, -0.95, 0.78))
CAM_LOOK = Vector((0.62, 0.0, 0.50))


def reset_scene() -> None:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 40
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 1280
    scene.render.resolution_y = 900
    scene.render.image_settings.file_format = "PNG"
    scene.view_settings.view_transform = "Filmic"


def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def mesh_from_bm(name, bm):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    return link(obj)


def shade_smooth(obj):
    mesh = obj.data
    if hasattr(mesh, "shade_smooth"):
        mesh.shade_smooth()
    else:
        for poly in mesh.polygons:
            poly.use_smooth = True


def apply_mods(obj):
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    for mod in list(obj.modifiers):
        bpy.ops.object.modifier_apply(modifier=mod.name)
    obj.select_set(False)


def subsurf(obj, levels):
    mod = obj.modifiers.new("Subsurf", "SUBSURF")
    mod.levels = levels
    mod.render_levels = levels


def displace(obj, strength, scale, name):
    tex = bpy.data.textures.new(name, "CLOUDS")
    tex.noise_scale = scale
    tex.noise_depth = 5
    mod = obj.modifiers.new(name, "DISPLACE")
    mod.texture = tex
    mod.strength = strength
    mod.mid_level = 0.5


def bevel(obj, width=0.008, segs=3):
    mod = obj.modifiers.new("Bevel", "BEVEL")
    mod.width = width
    mod.segments = segs
    mod.limit_method = "ANGLE"


def cube(name, loc, scale, rot=(0.0, 0.0, 0.0)):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    obj = mesh_from_bm(name, bm)
    obj.location = loc
    obj.scale = scale
    obj.rotation_euler = rot
    return obj


def sphere(name, loc, scale, segs=32, rings=16):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=rings, radius=1.0)
    obj = mesh_from_bm(name, bm)
    obj.location = loc
    obj.scale = scale
    return obj


def cone(name, loc, scale, rot=(0.0, 0.0, 0.0), segs=16):
    bm = bmesh.new()
    bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=segs, radius1=1.0, radius2=0.12, depth=2.0
    )
    obj = mesh_from_bm(name, bm)
    obj.location = loc
    obj.scale = scale
    obj.rotation_euler = rot
    return obj


def principled(name, color, rough=0.55, metal=0.0, sss=0.0, emit=None, emit_str=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if sss > 0.0 and "Subsurface Weight" in bsdf.inputs:
        bsdf.inputs["Subsurface Weight"].default_value = sss
    if emit is not None:
        if "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = (*emit, 1.0)
        if "Emission Strength" in bsdf.inputs:
            bsdf.inputs["Emission Strength"].default_value = emit_str
    return mat, nt, bsdf


def limestone_material():
    mat, nt, bsdf = principled("M_Kalk", (0.70, 0.66, 0.58), rough=0.64, sss=0.1)
    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    vor.feature = "DISTANCE_TO_EDGE"
    vor.inputs["Scale"].default_value = 18.0
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.015
    ramp.color_ramp.elements[0].color = (0.18, 0.15, 0.12, 1)
    ramp.color_ramp.elements[1].position = 0.07
    ramp.color_ramp.elements[1].color = (0.70, 0.66, 0.58, 1)
    nt.links.new(vor.outputs["Distance"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 35.0
    noise.inputs["Detail"].default_value = 10.0
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.28
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(vor.outputs["Distance"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def moss_material():
    mat, nt, bsdf = principled("M_Moos", (0.16, 0.26, 0.09), rough=0.9, sss=0.15)
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 55.0
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.5
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def make_materials():
    mats = {
        "kalk": limestone_material(),
        "moos": moss_material(),
        "gelenk": principled("M_Gelenk", (0.06, 0.05, 0.045), rough=0.4)[0],
        "auge": principled("M_Auge", (0.012, 0.012, 0.014), rough=0.06)[0],
        "hauer": principled("M_Hauer", (0.80, 0.74, 0.60), rough=0.32, sss=0.2)[0],
        "blatt": principled("M_Blatt", (0.52, 0.50, 0.36), rough=0.48, sss=0.22)[0],
        "bernstein": principled(
            "M_Bernstein", (0.9, 0.45, 0.08), rough=0.16, sss=0.4, emit=(1.0, 0.55, 0.1), emit_str=3.5
        )[0],
        "ton": principled("M_Ton", (0.55, 0.55, 0.55), rough=0.72)[0],
    }
    return mats


def assign(obj, mat):
    obj.data.materials.clear()
    obj.data.materials.append(mat)


def plate(name, loc, scale, rot, mats, levels=2):
    obj = cube(name, loc, scale, rot)
    assign(obj, mats["kalk"])
    bevel(obj, 0.012, 3)
    subsurf(obj, levels)
    displace(obj, 0.006, 0.07, name + "Disp")
    shade_smooth(obj)
    return obj


def build_high(mats):
    objs = []

    neck = sphere("Halsfleisch", (0.30, 0.0, 0.50), (0.20, 0.15, 0.13), 36, 18)
    assign(neck, mats["gelenk"])
    subsurf(neck, 2)
    displace(neck, 0.01, 0.16, "HalsDisp")
    shade_smooth(neck)
    objs.append(neck)

    for i, x in enumerate((0.20, 0.30, 0.40)):
        ring = plate(
            f"Halsplatte{i}",
            (x, 0.0, 0.50),
            (0.07, 0.30 - i * 0.02, 0.26 - i * 0.015),
            (0.0, math.radians(8), 0.0),
            mats,
        )
        objs.append(ring)

    skull = plate("Kopfkern", (0.62, 0.0, 0.50), (0.34, 0.26, 0.18), (0.0, math.radians(-12), 0.0), mats, 3)
    objs.append(skull)

    brow = plate("Stirnschild", (0.64, 0.0, 0.60), (0.30, 0.22, 0.05), (math.radians(-22), 0.0, 0.0), mats)
    objs.append(brow)

    snout = plate("Schnauze", (0.80, 0.0, 0.46), (0.16, 0.14, 0.08), (math.radians(8), 0.0, 0.0), mats)
    objs.append(snout)

    jaw = plate("Kiefer", (0.74, 0.0, 0.40), (0.18, 0.16, 0.05), (math.radians(12), 0.0, 0.0), mats)
    objs.append(jaw)

    for side, ysign in (("L", 1.0), ("R", -1.0)):
        cheek = plate(
            f"Wange{side}",
            (0.64, 0.12 * ysign, 0.48),
            (0.22, 0.05, 0.10),
            (0.0, math.radians(6), math.radians(16 * ysign)),
            mats,
        )
        objs.append(cheek)

        eye = sphere(f"Auge{side}", (0.76, 0.13 * ysign, 0.52), (0.028, 0.022, 0.022), 20, 10)
        assign(eye, mats["auge"])
        subsurf(eye, 1)
        shade_smooth(eye)
        objs.append(eye)

        lid = plate(
            f"Lid{side}",
            (0.75, 0.13 * ysign, 0.545),
            (0.06, 0.04, 0.018),
            (math.radians(-10), 0.0, 0.0),
            mats,
            1,
        )
        objs.append(lid)

        tusk = cone(
            f"Hauer{side}",
            (0.90, 0.10 * ysign, 0.40),
            (0.022, 0.022, 0.11),
            (math.radians(72), 0.0, math.radians(22 * ysign)),
            18,
        )
        assign(tusk, mats["hauer"])
        subsurf(tusk, 2)
        shade_smooth(tusk)
        objs.append(tusk)

        stem = cone(
            f"Fuehlerstiel{side}",
            (0.52, 0.16 * ysign, 0.62),
            (0.01, 0.01, 0.08),
            (math.radians(-40), 0.0, math.radians(35 * ysign)),
            10,
        )
        assign(stem, mats["gelenk"])
        shade_smooth(stem)
        objs.append(stem)

        leaf = sphere(f"Fuehlerblatt{side}", (0.46, 0.26 * ysign, 0.70), (0.09, 0.045, 0.01), 24, 12)
        leaf.rotation_euler = (math.radians(18), math.radians(-12 * ysign), math.radians(28 * ysign))
        assign(leaf, mats["blatt"])
        subsurf(leaf, 2)
        displace(leaf, 0.0025, 0.04, f"BlattDisp{side}")
        shade_smooth(leaf)
        objs.append(leaf)

    amber = sphere("Halsbernstein", (0.36, 0.0, 0.63), (0.045, 0.035, 0.025), 18, 10)
    assign(amber, mats["bernstein"])
    shade_smooth(amber)
    objs.append(amber)

    moss_spots = [
        (0.55, 0.08, 0.62, (0.06, 0.04, 0.015)),
        (0.48, -0.07, 0.61, (0.05, 0.035, 0.014)),
        (0.32, 0.09, 0.60, (0.05, 0.04, 0.014)),
        (0.26, -0.08, 0.58, (0.045, 0.03, 0.012)),
        (0.70, 0.03, 0.63, (0.035, 0.025, 0.01)),
        (0.40, 0.0, 0.64, (0.04, 0.03, 0.012)),
        (0.60, -0.10, 0.55, (0.04, 0.025, 0.012)),
    ]
    for i, (x, y, z, sc) in enumerate(moss_spots):
        moss = sphere(f"Moos{i}", (x, y, z), sc, 14, 8)
        assign(moss, mats["moos"])
        subsurf(moss, 1)
        displace(moss, 0.006, 0.03, f"MoosDisp{i}")
        shade_smooth(moss)
        objs.append(moss)

    return objs


def triangle_count(objs):
    total = 0
    for obj in objs:
        if obj.type != "MESH":
            continue
        mesh = obj.data
        mesh.calc_loop_triangles()
        total += len(mesh.loop_triangles)
    return total


def duplicate_applied(objs, prefix):
    copies = []
    for obj in objs:
        dup = obj.copy()
        dup.data = obj.data.copy()
        dup.name = prefix + obj.name
        link(dup)
        bpy.context.view_layer.objects.active = dup
        dup.select_set(True)
        for mod in list(dup.modifiers):
            bpy.ops.object.modifier_apply(modifier=mod.name)
        dup.select_set(False)
        copies.append(dup)
    return copies


def make_game_mesh(high_objs):
    copies = duplicate_applied(high_objs, "Spiel_")
    bpy.ops.object.select_all(action="DESELECT")
    for obj in copies:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = copies[0]
    bpy.ops.object.join()
    game = bpy.context.active_object
    game.name = "SK_Laeufer_Kopf_Spiel"
    tris = triangle_count([game])
    if tris > 18000:
        dec = game.modifiers.new("Decimate", "DECIMATE")
        dec.ratio = max(0.12, 18000 / float(tris))
        apply_mods(game)
    shade_smooth(game)
    return game


def setup_world_and_lights():
    world = bpy.data.worlds.new("Neutral")
    bpy.context.scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.22, 0.22, 0.23, 1.0)
    bg.inputs["Strength"].default_value = 0.55

    sun = bpy.data.lights.new("Key", "SUN")
    sun.energy = 3.0
    sun.angle = math.radians(7)
    sun_obj = bpy.data.objects.new("Key", sun)
    sun_obj.rotation_euler = (math.radians(50), math.radians(12), math.radians(30))
    link(sun_obj)

    fill = bpy.data.lights.new("Fill", "AREA")
    fill.energy = 70
    fill.size = 1.6
    fill_obj = bpy.data.objects.new("Fill", fill)
    fill_obj.location = (0.1, 1.4, 1.0)
    fill_obj.rotation_euler = (math.radians(68), 0.0, math.radians(200))
    link(fill_obj)


def setup_camera():
    cam = bpy.data.cameras.new("Cam")
    cam.lens = 65
    cam_obj = bpy.data.objects.new("Cam", cam)
    cam_obj.location = CAM_LOC
    direction = CAM_LOOK - CAM_LOC
    cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    link(cam_obj)
    bpy.context.scene.camera = cam_obj


def hide_all_meshes():
    for obj in bpy.data.objects:
        if obj.type == "MESH":
            obj.hide_render = True
            obj.hide_viewport = True


def show_only(objs):
    hide_all_meshes()
    for obj in objs:
        obj.hide_render = False
        obj.hide_viewport = False


def render_to(path: Path):
    bpy.context.scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def clay_override(objs, clay):
    old = []
    for obj in objs:
        old.append((obj, list(obj.data.materials)))
        obj.data.materials.clear()
        obj.data.materials.append(clay)
    return old


def restore_mats(pairs):
    for obj, mats in pairs:
        obj.data.materials.clear()
        for mat in mats:
            obj.data.materials.append(mat)


def import_old_head():
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(OLD_FBX))
    imported = [o for o in bpy.data.objects if o not in before]
    mesh_obj = next(o for o in imported if o.type == "MESH")
    # Parent armature already converts the FBX to metres. Do not scale again.
    # Head sits at negative X. Keep the comparison mesh whole; framing is done by the camera.
    shade_smooth(mesh_obj)

    mat = bpy.data.materials.new("M_Beetle_Alt")
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    if OLD_D.exists():
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(str(OLD_D))
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    if OLD_N.exists():
        ntex = nt.nodes.new("ShaderNodeTexImage")
        ntex.image = bpy.data.images.load(str(OLD_N))
        ntex.image.colorspace_settings.name = "Non-Color"
        nmap = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(ntex.outputs["Color"], nmap.inputs["Color"])
        nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    mesh_obj.data.materials.clear()
    mesh_obj.data.materials.append(mat)
    return [mesh_obj]


def export_game(game):
    bpy.ops.object.select_all(action="DESELECT")
    game.hide_set(False)
    game.hide_viewport = False
    game.select_set(True)
    bpy.context.view_layer.objects.active = game
    bpy.ops.export_scene.fbx(
        filepath=str(ROOT / "SK_Laeufer_Kopf_Spiel.fbx"),
        use_selection=True,
        apply_scale_options="FBX_SCALE_ALL",
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
        path_mode="AUTO",
    )
    bpy.ops.export_scene.gltf(
        filepath=str(ROOT / "SK_Laeufer_Kopf_Spiel.glb"),
        use_selection=True,
        export_format="GLB",
    )


def main():
    reset_scene()
    mats = make_materials()
    setup_world_and_lights()
    setup_camera()

    high = build_high(mats)
    for obj in high:
        apply_mods(obj)
    high_tris = triangle_count(high)

    game = make_game_mesh(high)
    game_tris = triangle_count([game])

    old = import_old_head()
    old_tris = triangle_count(old)

    show_only(high)
    render_to(OUT / "neu-hoch-farbe.png")
    pairs = clay_override(high, mats["ton"])
    render_to(OUT / "neu-hoch-grau.png")
    restore_mats(pairs)

    show_only([game])
    render_to(OUT / "neu-spiel-farbe.png")
    pairs = clay_override([game], mats["ton"])
    render_to(OUT / "neu-spiel-grau.png")
    restore_mats(pairs)

    show_only(old)
    render_to(OUT / "alt-farbe.png")
    pairs = clay_override(old, mats["ton"])
    render_to(OUT / "alt-grau.png")
    restore_mats(pairs)

    export_game(game)
    show_only(high)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT / "laeufer-kopf.blend"))

    stats = ROOT / "messwerte.txt"
    stats.write_text(
        f"high_triangles {high_tris}\n"
        f"game_triangles {game_tris}\n"
        f"old_head_triangles {old_tris}\n",
        encoding="utf-8",
    )
    print(stats.read_text(encoding="utf-8"))


if __name__ == "__main__":
    main()
