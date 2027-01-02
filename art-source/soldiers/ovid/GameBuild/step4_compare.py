"""Step 4: Render High-Poly Master vs Re-imported Game FBX side-by-side at 50 cm and 2 m in identical workshop light."""

import sys, json
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from mathutils import Vector
import blkit as bk
import workshop

ensure_dirs()
FAST = "fast" in sys.argv
SAMPLES = 8 if FAST else 24
PCT = 60 if FAST else 100

# Camera views matching Main's request: 50 cm (Face, Profile, Hand) and 2 m (Upper Body) + Full Figure, Clay, Wire
VIEWS = {
    "50cm-face":    ([6, 0, 175],     [43, -25, 2.1],  64, 1100, 1100),  # ~50 cm portrait
    "50cm-profile": ([3, 0, 175],     [16, -52, 0],    64, 1000, 1000),  # ~54 cm profile
    "50cm-hand":    ([21, -37, 99],   [28, -41, 1.5],  64, 1020, 960),   # ~50 cm hand & cuff
    "2m-body":      ([3, 0, 157],     [190, -80, 6],   48, 1040, 1320),  # ~2.0 m upper body, full crown & pouch
    "figure":       ([3, 0, 113],     [399, -158, 20], 61, 960, 1640),   # full figure
    "clay":         ([5, 0, 175],     [49, -24, 1],    67, 960, 960),    # game gray clay
    "wire":         ([5, 0, 175],     [49, -24, 1],    67, 960, 960),    # game wireframe
}


def setup_workshop(sc):
    if not sc.world:
        # Load the exact same Studio Small 09 World HDRI from MASTER_BLEND so High and Game have 100% identical light
        with bpy.data.libraries.load(str(MASTER_BLEND), link=False) as (df, dt):
            dt.worlds = [w for w in df.worlds if w == "w"] or df.worlds[:1]
        if dt.worlds:
            sc.world = dt.worlds[0]
        else:
            w = bpy.data.worlds.new("World")
            w.use_nodes = True
            sc.world = w
    sc.cycles.device = "CPU"
    sc.render.use_persistent_data = True
    sc.cycles.use_denoising = True
    shoot = bk.shot
    bk.shot = lambda *_: None
    workshop.test(WORK_DIR, True)
    bk.shot = shoot
    o = bpy.data.objects
    sc.world.node_tree.nodes["Background"].inputs[1].default_value = 0.172
    o["Strip"].data.size = 38
    o["Strip"].data.energy = 288000
    o["Strip"].data.color = (1, 0.827, 0.682)
    o["Strip.002"].location = (96, 83, 225)
    o["Strip.002"].rotation_euler = (Vector((0, 0, 165)) - o["Strip.002"].location).to_track_quat("-Z", "Y").to_euler()
    o["Strip.002"].data.size = 40
    o["Strip.002"].data.energy = 53000
    sc.view_settings.exposure = 0.20
    sc.cycles.max_bounces = 3
    return shoot


def set_camera(sc, g, d, lens, w, h):
    c = bk.camera(np.array(g) + np.array(d), g, lens=lens)
    c.data.dof.use_dof = True
    c.data.dof.focus_distance = float(np.linalg.norm(d)) - (2.8 if lens > 60 and w <= 1200 else 0.0)
    c.data.dof.aperture_fstop = 0.105 if h < 1300 else 0.058
    sc.render.resolution_x = w
    sc.render.resolution_y = h
    sc.render.resolution_percentage = PCT
    sc.cycles.samples = SAMPLES


def wire_game_materials(ob, doc):
    """Build pure Unreal-equivalent Cycles preview materials using ONLY exported PNGs & shared 512 detail tiles."""
    for mat in ob.data.materials:
        v = doc["slots"][mat.name]
        mat.use_nodes = True
        t = mat.node_tree
        t.nodes.clear()
        add = t.nodes.new
        lnk = t.links.new
        out = add("ShaderNodeOutputMaterial")

        def load_img(rel, srgb=False):
            nd = add("ShaderNodeTexImage")
            nd.image = bpy.data.images.load(str((EXPORT_DIR / rel).resolve()), check_existing=True)
            nd.image.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
            return nd

        if mat.name == "M_Ovid_Cornea":
            trans = add("ShaderNodeBsdfTransparent")
            gloss = add("ShaderNodeBsdfAnisotropic")
            gloss.inputs["Roughness"].default_value = v["roughness"]
            gloss.inputs["Anisotropy"].default_value = 0.0
            fr = add("ShaderNodeFresnel"); fr.inputs[0].default_value = v["ior"]
            mul = add("ShaderNodeMath"); mul.operation = "MULTIPLY_ADD"
            lnk(fr.outputs[0], mul.inputs[0]); mul.inputs[1].default_value = 1.25; mul.inputs[2].default_value = 0.022
            clmp = add("ShaderNodeMath"); clmp.operation = "MINIMUM"
            lnk(mul.outputs[0], clmp.inputs[0]); clmp.inputs[1].default_value = 1.0
            m1 = add("ShaderNodeMixShader")
            lnk(clmp.outputs[0], m1.inputs[0]); lnk(trans.outputs[0], m1.inputs[1]); lnk(gloss.outputs[0], m1.inputs[2])
            geo = add("ShaderNodeNewGeometry")
            lp = add("ShaderNodeLightPath")
            hide_m = add("ShaderNodeMath"); hide_m.operation = "MAXIMUM"
            lnk(geo.outputs["Backfacing"], hide_m.inputs[0]); lnk(lp.outputs["Is Shadow Ray"], hide_m.inputs[1])
            hide_m2 = add("ShaderNodeMath"); hide_m2.operation = "MAXIMUM"
            lnk(hide_m.outputs[0], hide_m2.inputs[0]); lnk(lp.outputs["Is Diffuse Ray"], hide_m2.inputs[1])
            m2 = add("ShaderNodeMixShader")
            lnk(hide_m2.outputs[0], m2.inputs[0]); lnk(m1.outputs[0], m2.inputs[1]); lnk(trans.outputs[0], m2.inputs[2])
            lnk(m2.outputs[0], out.inputs[0])
            continue

        bs = add("ShaderNodeBsdfPrincipled")
        lnk(bs.outputs[0], out.inputs[0])

        if mat.name == "M_Ovid_Hair":
            bc = load_img(v["maps"]["Base"], srgb=True)
            lnk(bc.outputs[0], bs.inputs["Base Color"])
            bs.inputs["Roughness"].default_value = v["roughness_default"]
            bs.inputs["Specular IOR Level"].default_value = v["specular_ior_level"]
            continue

        if mat.name == "M_Ovid_Eyes":
            bc = load_img(v["maps"]["Base"], srgb=True)
            nor = load_img(v["maps"]["Normal"], srgb=False)
            orm = load_img(v["maps"]["ORM"], srgb=False)
            sep = add("ShaderNodeSeparateColor"); lnk(orm.outputs[0], sep.inputs[0])
            nmap = add("ShaderNodeNormalMap"); lnk(nor.outputs[0], nmap.inputs["Color"])
            lnk(bc.outputs[0], bs.inputs["Base Color"])
            lnk(nmap.outputs[0], bs.inputs["Normal"])
            lnk(sep.outputs[1], bs.inputs["Roughness"])
            lnk(sep.outputs[2], bs.inputs["Specular IOR Level"])
            bs.inputs["Subsurface Weight"].default_value = v["subsurface_weight"]
            bs.inputs["Subsurface Scale"].default_value = v["subsurface_scale_cm"]
            continue

        if mat.name == "M_Ovid_Skin":
            bc = load_img(v["maps"]["Base"], srgb=True)
            nor = load_img(v["maps"]["Normal"], srgb=False)
            orm = load_img(v["maps"]["ORM"], srgb=False)
            ct = load_img(v["maps"]["CT"], srgb=False)
            sep = add("ShaderNodeSeparateColor"); lnk(orm.outputs[0], sep.inputs[0])
            csep = add("ShaderNodeSeparateColor"); lnk(ct.outputs[0], csep.inputs[0])
            nmap = add("ShaderNodeNormalMap"); lnk(nor.outputs[0], nmap.inputs["Color"])
            lnk(bc.outputs[0], bs.inputs["Base Color"])
            lnk(nmap.outputs[0], bs.inputs["Normal"])
            lnk(sep.outputs[1], bs.inputs["Roughness"])
            # Dual-lobe oily coat from ORM.B!
            lnk(sep.outputs[2], bs.inputs["Coat Weight"])
            cr = add("ShaderNodeMapRange")
            cr.inputs[1].default_value = 0.0; cr.inputs[2].default_value = 1.0
            cr.inputs[3].default_value = v["coat_roughness_matte"]; cr.inputs[4].default_value = v["coat_roughness_oily"]
            lnk(sep.outputs[2], cr.inputs[0])
            lnk(cr.outputs[0], bs.inputs["Coat Roughness"])
            lnk(nmap.outputs[0], bs.inputs["Coat Normal"])
            # Modulate SSS slightly by baked thickness (CT.G) so thin ear never glows red!
            sss_m = add("ShaderNodeMapRange")
            sss_m.inputs[1].default_value = 0.05; sss_m.inputs[2].default_value = 0.35
            sss_m.inputs[3].default_value = 0.08; sss_m.inputs[4].default_value = v["subsurface_weight"]
            lnk(csep.outputs[1], sss_m.inputs[0])
            lnk(sss_m.outputs[0], bs.inputs["Subsurface Weight"])
            bs.inputs["Subsurface Scale"].default_value = v["subsurface_scale_cm"]
            bs.inputs["Subsurface Radius"].default_value = tuple(v["subsurface_radius"])
            bs.inputs["Specular IOR Level"].default_value = v["specular_ior_level"]
            continue

        # Garment / Crown / Leather / Metal slots: baked 2048 maps + Shared 512x512 detail tile!
        bc = load_img(v["maps"]["Base"], srgb=True)
        nor = load_img(v["maps"]["Normal"], srgb=False)
        orm = load_img(v["maps"]["ORM"], srgb=False)
        sep = add("ShaderNodeSeparateColor"); lnk(orm.outputs[0], sep.inputs[0])
        nmap = add("ShaderNodeNormalMap"); lnk(nor.outputs[0], nmap.inputs["Color"])

        dt = v["detail_tile"]
        tc = add("ShaderNodeTexCoord")
        sc_v = add("ShaderNodeVectorMath"); sc_v.operation = "SCALE"
        lnk(tc.outputs["Object"], sc_v.inputs[0]); sc_v.inputs["Scale"].default_value = 1.0 / dt["repeat_cm"]
        dtex = load_img(dt["file"], srgb=False)
        dtex.projection = "BOX"; dtex.projection_blend = 0.32
        lnk(sc_v.outputs[0], dtex.inputs[0])

        # Detail bump layered cleanly on top of baked normal map
        bump = add("ShaderNodeBump")
        bump.inputs["Distance"].default_value = dt["bump_cm"]
        bump.inputs["Strength"].default_value = 0.72
        lnk(dtex.outputs[0], bump.inputs["Height"])
        lnk(nmap.outputs[0], bump.inputs["Normal"])
        lnk(bump.outputs[0], bs.inputs["Normal"])

        # Subtle micro-albedo & roughness modulation from shared detail tile
        sub = add("ShaderNodeMath"); sub.operation = "SUBTRACT"
        lnk(dtex.outputs[0], sub.inputs[0]); sub.inputs[1].default_value = 0.5
        mc = add("ShaderNodeMath"); mc.operation = "MULTIPLY_ADD"
        lnk(sub.outputs[0], mc.inputs[0]); mc.inputs[1].default_value = dt["albedo_contrast"]; mc.inputs[2].default_value = 1.0
        mixc = add("ShaderNodeMixRGB"); mixc.blend_type = "MULTIPLY"
        mixc.inputs[0].default_value = 1.0; lnk(bc.outputs[0], mixc.inputs[1]); lnk(mc.outputs[0], mixc.inputs[2])
        lnk(mixc.outputs[0], bs.inputs["Base Color"])

        mr = add("ShaderNodeMath"); mr.operation = "MULTIPLY"
        lnk(sub.outputs[0], mr.inputs[0]); mr.inputs[1].default_value = -0.14
        add_r = add("ShaderNodeMath"); add_r.operation = "ADD"; add_r.use_clamp = True
        lnk(sep.outputs[1], add_r.inputs[0]); lnk(mr.outputs[0], add_r.inputs[1])
        lnk(add_r.outputs[0], bs.inputs["Roughness"])
        lnk(sep.outputs[2], bs.inputs["Metallic"])

        bs.inputs["Sheen Weight"].default_value = v["sheen_weight"]
        bs.inputs["Sheen Roughness"].default_value = v["sheen_roughness"]
        bs.inputs["Anisotropic"].default_value = v["anisotropy"]


mode = "game" if "game" in sys.argv else ("high" if "high" in sys.argv else "both")

# 1. Render High-Poly Master views (50cm-face, 50cm-profile, 50cm-hand, 2m-body)
if mode in ("high", "both"):
    bpy.ops.wm.read_homefile(filepath=str(MASTER_BLEND), load_ui=False)
    sc = bpy.context.scene
    sc.frame_set(39)
    shoot = setup_workshop(sc)
    for k in ("50cm-face", "50cm-profile", "50cm-hand", "2m-body"):
        set_camera(sc, *VIEWS[k])
        shoot(WORK_DIR / f"high-{k}{'-fast' if FAST else ''}.png")

# 2. Render Re-imported Game FBX views inside the EXACT same Master workshop lighting & AgX color management!
if mode in ("game", "both"):
    bpy.ops.wm.read_homefile(filepath=str(MASTER_BLEND), load_ui=False)
    sc = bpy.context.scene
    sc.unit_settings.scale_length = 0.01
    # Delete EVERY Ovid mesh, curve, armature & empty from MASTER_BLEND, keeping ONLY lights & world!
    for o in list(sc.objects):
        if o.type not in ("LIGHT", "CAMERA"):
            bpy.data.objects.remove(o, do_unlink=True)
    bpy.data.orphans_purge(do_recursive=True)
    shoot = setup_workshop(sc)
    doc = json.loads((EXPORT_DIR / "Materials.json").read_text())
    bpy.ops.import_scene.fbx(filepath=str(EXPORT_DIR / doc["mesh"]))
    (ob,) = bpy.context.selected_objects
    sc.cycles.transparent_max_bounces = 8
    wire_game_materials(ob, doc)
    for k in ("50cm-face", "50cm-profile", "50cm-hand", "2m-body", "figure"):
        set_camera(sc, *VIEWS[k])
        shoot(WORK_DIR / f"game-{k}{'-fast' if FAST else ''}.png")
    # Game Clay & Wireframe
    for k in ("clay", "wire"):
        set_camera(sc, *VIEWS[k])
        m = bpy.data.materials.new("GameClay_" + k); m.use_nodes = True
        bs = m.node_tree.nodes["Principled BSDF"]
        bs.inputs["Base Color"].default_value = (0.28, 0.28, 0.28, 1)
        bs.inputs["Roughness"].default_value = 0.71
        if k == "wire":
            w = m.node_tree.nodes.new("ShaderNodeWireframe"); w.inputs[0].default_value = 0.012
            mx = m.node_tree.nodes.new("ShaderNodeMixRGB")
            mx.inputs[1].default_value = (0.33, 0.33, 0.33, 1); mx.inputs[2].default_value = (0.018, 0.027, 0.031, 1)
            m.node_tree.links.new(w.outputs[0], mx.inputs[0])
            m.node_tree.links.new(mx.outputs[0], bs.inputs["Base Color"])
        sc.view_layers[0].material_override = m
        shoot(WORK_DIR / f"game-{k}{'-fast' if FAST else ''}.png")
    sc.view_layers[0].material_override = None
print("Step 4 comparison renders COMPLETE!", flush=True)
