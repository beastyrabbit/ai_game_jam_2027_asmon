"""Step 4: Render High-Poly Master (vestments-only) vs Re-imported Modular Game FBXs side-by-side at 50 cm & 2 m
in identical Master workshop lighting & AgX, flipping DirectX -Y normal green once for Blender preview."""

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

SKIP_BODY = {
    "Anatomy", "Eye0", "Eye1", "Cornea0", "Cornea1",
    "Brows", "Lashes", "Temples", "Beard", "Down", "Lid margin",
}

VIEWS = {
    "50cm-collar": ([4, 0, 149],    [56, -24, 14],   58, 1080, 1080),  # 50 cm stand collar opening, shoulder catches & sunburst emblem
    "50cm-crown":  ([3, 0, 194],    [72, -32, -10],  54, 1080, 1080),  # 50 cm crown, circlet gold stripes & open sweatband
    "50cm-pouch":  ([14, -8, 101],  [78, -42, 6],    54, 1080, 1080),  # 50 cm right cuff opening, tool pouch, belt & censer grip
    "2m-body":     ([3, 0, 155],    [192, -80, 8],   48, 1040, 1320),  # 2.0 m upper body, crown, capelet, stole, belt & pouch
    "figure":      ([3, 0, 113],    [399, -158, 20], 61, 960, 1640),   # full modular vestments + crown + censer
    "clay":        ([4, 0, 154],    [95, -42, 16],   52, 960, 1080),   # gray clay showing open collar, cuffs & sweatband
    "wire":        ([4, 0, 154],    [95, -42, 16],   52, 960, 1080),   # wireframe topology
}


def setup_workshop(sc):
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
    c.data.dof.focus_distance = float(np.linalg.norm(d))
    c.data.dof.aperture_fstop = 0.12 if h < 1300 else 0.06
    sc.render.resolution_x = w
    sc.render.resolution_y = h
    sc.render.resolution_percentage = PCT
    sc.cycles.samples = SAMPLES


def wire_vestment_materials(obs, doc):
    """Wire all 3 re-imported FBXs strictly to exported PNGs + 5 shared 512px detail tiles (flipping DX -Y green once for Blender)."""
    done = set()
    for ob in obs:
        for mat in ob.data.materials:
            if not mat or mat.name in done:
                continue
            done.add(mat.name)
            base_nm = mat.name.split(".")[0]
            v = doc["slots"][base_nm]
            mat.use_nodes = True
            t = mat.node_tree
            t.nodes.clear()
            add = t.nodes.new
            lnk = t.links.new
            out = add("ShaderNodeOutputMaterial")
            bs = add("ShaderNodeBsdfPrincipled")
            lnk(bs.outputs[0], out.inputs[0])

            def load_img(rel, srgb=False):
                nd = add("ShaderNodeTexImage")
                nd.image = bpy.data.images.load(str((EXPORT_DIR / rel).resolve()), check_existing=True)
                nd.image.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
                return nd

            dt = v["detail_tile"]
            tc = add("ShaderNodeTexCoord")
            sc_v = add("ShaderNodeVectorMath"); sc_v.operation = "SCALE"
            lnk(tc.outputs["Object"], sc_v.inputs[0]); sc_v.inputs["Scale"].default_value = 1.0 / dt["repeat_cm"]
            dtex = load_img(dt["file"], srgb=False)
            dtex.projection = "BOX"; dtex.projection_blend = 0.32
            lnk(sc_v.outputs[0], dtex.inputs[0])

            sub = add("ShaderNodeMath"); sub.operation = "SUBTRACT"
            lnk(dtex.outputs[0], sub.inputs[0]); sub.inputs[1].default_value = 0.5
            mc = add("ShaderNodeMath"); mc.operation = "MULTIPLY_ADD"
            lnk(sub.outputs[0], mc.inputs[0]); mc.inputs[1].default_value = dt["albedo_contrast"]; mc.inputs[2].default_value = 1.0

            mr = add("ShaderNodeMath"); mr.operation = "MULTIPLY"
            lnk(sub.outputs[0], mr.inputs[0]); mr.inputs[1].default_value = dt.get("roughness_delta", -0.14)

            if not v.get("use_baked_base", True):
                # Dedicated gap-free constant metallic gold material (M_Ovid_Gilt / M_Ovid_Couching) + shared micro-detail + gentle AO
                orm = load_img(v["maps"]["ORM"], srgb=False)
                sep = add("ShaderNodeSeparateColor"); lnk(orm.outputs[0], sep.inputs[0])
                ao_m = add("ShaderNodeMapRange")
                ao_m.inputs[1].default_value = 0.0; ao_m.inputs[2].default_value = 1.0
                ao_m.inputs[3].default_value = 0.68; ao_m.inputs[4].default_value = 1.0
                lnk(sep.outputs[0], ao_m.inputs[0])
                mul_a = add("ShaderNodeMath"); mul_a.operation = "MULTIPLY"
                lnk(mc.outputs[0], mul_a.inputs[0]); lnk(ao_m.outputs[0], mul_a.inputs[1])
                mixc = add("ShaderNodeMixRGB"); mixc.blend_type = "MULTIPLY"
                mixc.inputs[0].default_value = 1.0
                mixc.inputs[1].default_value = tuple(v["base_color_linear"]) + (1.0,)
                lnk(mul_a.outputs[0], mixc.inputs[2])
                lnk(mixc.outputs[0], bs.inputs["Base Color"])

                bump = add("ShaderNodeBump")
                bump.inputs["Distance"].default_value = dt["bump_cm"]
                bump.inputs["Strength"].default_value = 0.72
                lnk(dtex.outputs[0], bump.inputs["Height"])
                lnk(bump.outputs[0], bs.inputs["Normal"])

                add_r = add("ShaderNodeMath"); add_r.operation = "ADD"; add_r.use_clamp = True
                add_r.inputs[0].default_value = v["roughness_default"]
                lnk(mr.outputs[0], add_r.inputs[1])
                lnk(add_r.outputs[0], bs.inputs["Roughness"])
                bs.inputs["Metallic"].default_value = v["metallic_default"]
            else:
                bc = load_img(v["maps"]["Base"], srgb=True)
                nor = load_img(v["maps"]["Normal"], srgb=False)
                orm = load_img(v["maps"]["ORM"], srgb=False)
                sep = add("ShaderNodeSeparateColor"); lnk(orm.outputs[0], sep.inputs[0])

                # Flip DirectX -Y green channel (1 - G) ONCE for Blender Cycles OpenGL tangent normal map
                nsep = add("ShaderNodeSeparateColor"); lnk(nor.outputs[0], nsep.inputs[0])
                inv_g = add("ShaderNodeMath"); inv_g.operation = "SUBTRACT"
                inv_g.inputs[0].default_value = 1.0; lnk(nsep.outputs[1], inv_g.inputs[1])
                ncomb = add("ShaderNodeCombineColor")
                lnk(nsep.outputs[0], ncomb.inputs[0]); lnk(inv_g.outputs[0], ncomb.inputs[1]); lnk(nsep.outputs[2], ncomb.inputs[2])
                nmap = add("ShaderNodeNormalMap"); lnk(ncomb.outputs[0], nmap.inputs["Color"])

                bump = add("ShaderNodeBump")
                bump.inputs["Distance"].default_value = dt["bump_cm"]
                bump.inputs["Strength"].default_value = 0.75
                lnk(dtex.outputs[0], bump.inputs["Height"])
                lnk(nmap.outputs[0], bump.inputs["Normal"])
                lnk(bump.outputs[0], bs.inputs["Normal"])

                mixc = add("ShaderNodeMixRGB"); mixc.blend_type = "MULTIPLY"
                mixc.inputs[0].default_value = 1.0; lnk(bc.outputs[0], mixc.inputs[1]); lnk(mc.outputs[0], mixc.inputs[2])
                lnk(mixc.outputs[0], bs.inputs["Base Color"])

                add_r = add("ShaderNodeMath"); add_r.operation = "ADD"; add_r.use_clamp = True
                lnk(sep.outputs[1], add_r.inputs[0]); lnk(mr.outputs[0], add_r.inputs[1])
                lnk(add_r.outputs[0], bs.inputs["Roughness"])
                lnk(sep.outputs[2], bs.inputs["Metallic"])

            bs.inputs["Sheen Weight"].default_value = v["sheen_weight"]
            bs.inputs["Sheen Roughness"].default_value = v["sheen_roughness"]
            bs.inputs["Anisotropic"].default_value = v["anisotropy"]


mode = "game" if "game" in sys.argv else ("high" if "high" in sys.argv else "both")
sfx = "-fast" if FAST else ""

# 1. High-Poly Master (garment/crown/censer ONLY, human body hidden!)
if mode in ("high", "both"):
    bpy.ops.wm.read_homefile(filepath=str(MASTER_BLEND), load_ui=False)
    sc = bpy.context.scene
    sc.frame_set(39)
    for nm in SKIP_BODY:
        ob = bpy.data.objects.get(nm)
        if ob:
            ob.hide_render = True
            ob.hide_viewport = True
    shoot = setup_workshop(sc)
    for k in ("50cm-collar", "50cm-crown", "50cm-pouch", "2m-body"):
        set_camera(sc, *VIEWS[k])
        shoot(WORK_DIR / f"high-{k}{sfx}.png")

# 2. Re-imported Modular Game FBXs in EXACT same Master workshop lighting & AgX!
if mode in ("game", "both"):
    bpy.ops.wm.read_homefile(filepath=str(MASTER_BLEND), load_ui=False)
    sc = bpy.context.scene
    sc.unit_settings.scale_length = 0.01
    for o in list(sc.objects):
        if o.type not in ("LIGHT", "CAMERA"):
            bpy.data.objects.remove(o, do_unlink=True)
    bpy.data.orphans_purge(do_recursive=True)
    shoot = setup_workshop(sc)
    doc = json.loads((EXPORT_DIR / "Materials.json").read_text())
    obs = []
    for m_file in doc["meshes"]:
        bpy.ops.import_scene.fbx(filepath=str(EXPORT_DIR / m_file))
        obs.extend(bpy.context.selected_objects)
    wire_vestment_materials(obs, doc)
    for k in ("50cm-collar", "50cm-crown", "50cm-pouch", "2m-body", "figure"):
        set_camera(sc, *VIEWS[k])
        shoot(WORK_DIR / f"game-{k}{sfx}.png")
    for k in ("clay", "wire"):
        set_camera(sc, *VIEWS[k])
        m = bpy.data.materials.new("GameClay_" + k); m.use_nodes = True
        bs = m.node_tree.nodes["Principled BSDF"]
        bs.inputs["Base Color"].default_value = (0.30, 0.30, 0.30, 1)
        bs.inputs["Roughness"].default_value = 0.70
        if k == "wire":
            w = m.node_tree.nodes.new("ShaderNodeWireframe"); w.inputs[0].default_value = 0.015
            mx = m.node_tree.nodes.new("ShaderNodeMixRGB")
            mx.inputs[1].default_value = (0.34, 0.34, 0.34, 1); mx.inputs[2].default_value = (0.018, 0.027, 0.031, 1)
            m.node_tree.links.new(w.outputs[0], mx.inputs[0])
            m.node_tree.links.new(mx.outputs[0], bs.inputs["Base Color"])
        sc.view_layers[0].material_override = m
        shoot(WORK_DIR / f"game-{k}{sfx}.png")
    sc.view_layers[0].material_override = None

print("Step 4 Vestments comparison renders COMPLETE!", flush=True)
