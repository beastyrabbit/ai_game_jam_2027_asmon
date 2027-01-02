"""Shared world-probe lighting, color management, and approved floor-slab reference loader.

All 3D-Welt probes (Bodenriss, Putz, Werkbank, Schrein, etc.) import this single module so every
material is judged under the exact same warm desaturated courtyard daylight and color management,
always paired with an unlit pure Albedo check.
"""

from pathlib import Path
import bpy
from mathutils import Vector


def setup_shared_world_lighting(scene, scans_dir):
    """Fixed shared courtyard test lighting (identical to approved bodenriss08)."""
    scans_dir = Path(scans_dir)
    world = bpy.data.worlds.new("GroveShared")
    scene.world = world
    world.use_nodes = True
    nt = world.node_tree

    hdr = nt.nodes.new("ShaderNodeTexEnvironment")
    hdr.image = bpy.data.images.load(str(scans_dir / "forest_grove_hdri.hdr"), check_existing=True)

    # Desaturate blue zenith sky of forest_grove_hdri so shadowed recesses stay warm-neutral, never blue
    hsv_w = nt.nodes.new("ShaderNodeHueSaturation")
    hsv_w.inputs["Saturation"].default_value = 0.18
    hsv_w.inputs["Value"].default_value = 1.0
    nt.links.new(hdr.outputs[0], hsv_w.inputs["Color"])

    warm_w = nt.nodes.new("ShaderNodeMix")
    warm_w.data_type = "RGBA"
    warm_w.blend_type = "MULTIPLY"
    warm_w.inputs["Factor"].default_value = 1.0
    warm_w.inputs["B"].default_value = (1.0, 0.95, 0.87, 1.0)
    nt.links.new(hsv_w.outputs["Color"], warm_w.inputs["A"])

    bg = nt.nodes.get("Background")
    nt.links.new(warm_w.outputs["Result"], bg.inputs[0])
    bg.inputs[1].default_value = 0.65

    sun = bpy.data.lights.new("SharedSun", "SUN")
    sun.energy = 1.75
    sun.angle = 0.060
    sun.color = (1.0, 0.91, 0.78)
    obj = bpy.data.objects.new("SharedSun", sun)
    scene.collection.objects.link(obj)
    # Shines from front-left-above onto both horizontal floor (+Z) and standing wall (-Y)
    obj.rotation_euler = Vector((0.52, 0.78, -1.18)).to_track_quat("-Z", "Y").to_euler()


def apply_view_settings(scene, mode):
    """Exact shared color management: Standard/0.0 for unlit Albedo, AgX/0.45 for all lit modes."""
    if mode == "Albedo":
        scene.view_settings.view_transform = "Standard"
        scene.view_settings.look = "None"
        scene.view_settings.exposure = 0.0
    else:
        scene.view_settings.view_transform = "AgX"
        scene.view_settings.look = "AgX - Medium High Contrast"
        scene.view_settings.exposure = 0.45


def make_approved_floor_material(floor_spiel_dir, mode="Farbe"):
    """Exact material setup of approved bodenriss08 for side-by-side wall+floor renders."""
    floor_spiel_dir = Path(floor_spiel_dir)
    mat = bpy.data.materials.new("ApprovedFloorRef_" + mode)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    bsdf.inputs["Specular IOR Level"].default_value = 0.20

    if mode == "Draht":
        wire = nt.nodes.new("ShaderNodeWireframe")
        wire.use_pixel_size = True
        wire.inputs[0].default_value = 0.78
        mix = nt.nodes.new("ShaderNodeMixRGB")
        mix.inputs[1].default_value = (0.44, 0.52, 0.58, 1.0)
        mix.inputs[2].default_value = (0.008, 0.014, 0.018, 1.0)
        nt.links.new(wire.outputs[0], mix.inputs[0])
        nt.links.new(mix.outputs[0], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.88
        return mat

    if mode == "Albedo":
        nt.nodes.clear()
        out_n = nt.nodes.new("ShaderNodeOutputMaterial")
        emit = nt.nodes.new("ShaderNodeEmission")
        emit.inputs["Strength"].default_value = 1.0
        tex_c = nt.nodes.new("ShaderNodeTexImage")
        tex_c.image = bpy.data.images.load(str(floor_spiel_dir / "FloorCrack_C.png"), check_existing=True)
        tex_c.image.colorspace_settings.name = "sRGB"
        nt.links.new(tex_c.outputs["Color"], emit.inputs["Color"])
        nt.links.new(emit.outputs["Emission"], out_n.inputs["Surface"])
        return mat

    tex_dx = nt.nodes.new("ShaderNodeTexImage")
    tex_dx.image = bpy.data.images.load(str(floor_spiel_dir / "FloorCrack_DX.png"), check_existing=True)
    tex_dx.image.colorspace_settings.name = "Non-Color"
    flip_g = nt.nodes.new("ShaderNodeMixRGB")
    flip_g.blend_type = "DIFFERENCE"
    flip_g.inputs[0].default_value = 1.0
    flip_g.inputs[2].default_value = (0.0, 1.0, 0.0, 1.0)
    nt.links.new(tex_dx.outputs["Color"], flip_g.inputs[1])

    uv_node = nt.nodes.new("ShaderNodeTexCoord")
    uv_scale = nt.nodes.new("ShaderNodeVectorMath")
    uv_scale.operation = "SCALE"
    uv_scale.inputs[3].default_value = 11.0
    nt.links.new(uv_node.outputs["UV"], uv_scale.inputs[0])

    micro_dx = nt.nodes.new("ShaderNodeTexImage")
    micro_dx.image = bpy.data.images.load(str(floor_spiel_dir / "StoneMicro_DX.png"), check_existing=True)
    micro_dx.image.colorspace_settings.name = "Non-Color"
    nt.links.new(uv_scale.outputs[0], micro_dx.inputs["Vector"])
    mflip_g = nt.nodes.new("ShaderNodeMixRGB")
    mflip_g.blend_type = "DIFFERENCE"
    mflip_g.inputs[0].default_value = 1.0
    mflip_g.inputs[2].default_value = (0.0, 1.0, 0.0, 1.0)
    nt.links.new(micro_dx.outputs["Color"], mflip_g.inputs[1])

    n_mix = nt.nodes.new("ShaderNodeMixRGB")
    n_mix.blend_type = "OVERLAY"
    n_mix.inputs[0].default_value = 0.25
    nt.links.new(flip_g.outputs[0], n_mix.inputs[1])
    nt.links.new(mflip_g.outputs[0], n_mix.inputs[2])

    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nmap.inputs["Strength"].default_value = 1.0
    nt.links.new(n_mix.outputs[0], nmap.inputs["Color"])

    if mode == "Grau":
        bsdf.inputs["Base Color"].default_value = (0.42, 0.42, 0.42, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.88
        nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
        return mat

    tex_c = nt.nodes.new("ShaderNodeTexImage")
    tex_c.image = bpy.data.images.load(str(floor_spiel_dir / "FloorCrack_C.png"), check_existing=True)
    tex_c.image.colorspace_settings.name = "sRGB"

    tex_actr = nt.nodes.new("ShaderNodeTexImage")
    tex_actr.image = bpy.data.images.load(str(floor_spiel_dir / "FloorCrack_ACTR.png"), check_existing=True)
    tex_actr.image.colorspace_settings.name = "Non-Color"
    tex_actr.image.alpha_mode = "CHANNEL_PACKED"

    sep_actr = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(tex_actr.outputs["Color"], sep_actr.inputs["Color"])

    ao_mix = nt.nodes.new("ShaderNodeMixRGB")
    ao_mix.blend_type = "MULTIPLY"
    ao_mix.inputs[0].default_value = 0.22
    nt.links.new(tex_c.outputs["Color"], ao_mix.inputs[1])
    nt.links.new(sep_actr.outputs["Red"], ao_mix.inputs[2])

    micro_c = nt.nodes.new("ShaderNodeTexImage")
    micro_c.image = bpy.data.images.load(str(floor_spiel_dir / "StoneMicro_C.png"), check_existing=True)
    nt.links.new(uv_scale.outputs[0], micro_c.inputs["Vector"])

    det_mix = nt.nodes.new("ShaderNodeMixRGB")
    det_mix.blend_type = "OVERLAY"
    det_mix.inputs[0].default_value = 0.20
    nt.links.new(ao_mix.outputs[0], det_mix.inputs[1])
    nt.links.new(micro_c.outputs["Color"], det_mix.inputs[2])

    spec_map = nt.nodes.new("ShaderNodeMapRange")
    spec_map.inputs["From Min"].default_value = 0.72
    spec_map.inputs["From Max"].default_value = 0.96
    spec_map.inputs["To Min"].default_value = 0.24
    spec_map.inputs["To Max"].default_value = 0.05
    nt.links.new(tex_actr.outputs["Alpha"], spec_map.inputs["Value"])

    nt.links.new(det_mix.outputs[0], bsdf.inputs["Base Color"])
    nt.links.new(tex_actr.outputs["Alpha"], bsdf.inputs["Roughness"])
    nt.links.new(spec_map.outputs["Result"], bsdf.inputs["Specular IOR Level"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def load_approved_floor_slab(floor_spiel_dir):
    """Import approved bodenriss08 FBX placed cleanly at Y in [-1.0, 0.0], Z=0 in front of wall at Y=0."""
    floor_spiel_dir = Path(floor_spiel_dir)
    fbx_path = floor_spiel_dir / "SM_Bodenriss_Probe_LOD0.fbx"
    if not fbx_path.exists():
        return []
    prev = set(bpy.data.objects.keys())
    bpy.ops.import_scene.fbx(filepath=str(fbx_path))
    objs = [bpy.data.objects[n] for n in bpy.data.objects.keys() if n not in prev]
    bpy.context.view_layer.update()

    # Align floor slab so its back edge touches Y = 0.002 (flush against standing wall) and top sits at Z = 0.0
    xs, ys, zs = [], [], []
    for o in objs:
        if o.type == "MESH":
            for c in o.bound_box:
                w = o.matrix_world @ Vector(c)
                xs.append(w.x)
                ys.append(w.y)
                zs.append(w.z)
    if ys:
        dx = -0.5 * (min(xs) + max(xs))
        dy = 0.002 - max(ys)
        dz = -max(zs)
        for o in objs:
            o.location.x += dx
            o.location.y += dy
            o.location.z += dz
    return objs
