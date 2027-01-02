"""Phase 2 D12 Watchbill Review Renderer: CC0 HDRI Daylight + Gray Clay (No Normal) + LOD0 Wireframe.

Re-imports the ACTUAL exported LOD0 FBXs + Watchbill_materials.json + unaltered ce823c74 SK_Patience_LOD1.fbx
so every review render proves the exact delivered game assets!

Run under the shared render lock:
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 \
    blender -b --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/drones_v2/watchbill_render.py -- \
    --export-dir art-source/export/drones_v2/Watchbill \
    --local-dir "$HOME/.local/share/down-comes-heaven/watchbill-v2" \
    --out-webp _bmad-output/3d-drohnen-muster/bilder/watchbill_v2
"""

import argparse
import json
import math
import sys
import time
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector


def import_fbx(path):
    before = set(bpy.context.scene.objects)
    bpy.ops.import_scene.fbx(filepath=str(path))
    added = set(bpy.context.scene.objects) - before
    arms = [o for o in added if o.type == "ARMATURE"]
    meshes = [o for o in added if o.type == "MESH"]
    return (arms[0] if arms else None), meshes


def wire_decal_material(mat, decals_dir: Path):
    """Wire shared fleet Trim/Mesh-Decal shader (RGBA alpha cutout + DirectX -Y Normal + ORM, CastShadow=False!)."""
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    lp = nt.nodes.new("ShaderNodeLightPath")
    mix_sh = nt.nodes.new("ShaderNodeMixShader")
    # Floating Mesh-Decals cast ZERO offset shadow onto the underlying panel (matches UE CastShadow=False!)
    nt.links.new(lp.outputs["Is Shadow Ray"], mix_sh.inputs["Fac"])
    nt.links.new(bsdf.outputs["BSDF"], mix_sh.inputs[1])
    nt.links.new(transp.outputs["BSDF"], mix_sh.inputs[2])
    nt.links.new(mix_sh.outputs["Shader"], out.inputs["Surface"])

    uv = nt.nodes.new("ShaderNodeUVMap")
    uv.uv_map = "Stock"

    def load_tex(fname, colorspace):
        img = bpy.data.images.load(str(decals_dir / fname), check_existing=True)
        img.colorspace_settings.name = colorspace
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = img
        nt.links.new(uv.outputs["UV"], t.inputs["Vector"])
        return t

    t_bc = load_tex("T_DroneDecal_BaseColor.png", "sRGB")
    t_no = load_tex("T_DroneDecal_Normal.png", "Non-Color")
    t_orm = load_tex("T_DroneDecal_ORM.png", "Non-Color")

    sep_orm = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(t_orm.outputs["Color"], sep_orm.inputs["Color"])

    mix_ao = nt.nodes.new("ShaderNodeMix")
    mix_ao.data_type = "RGBA"
    mix_ao.blend_type = "MULTIPLY"
    mix_ao.inputs["Factor"].default_value = 0.55
    nt.links.new(t_bc.outputs["Color"], mix_ao.inputs["A"])
    nt.links.new(sep_orm.outputs["Red"], mix_ao.inputs["B"])
    nt.links.new(mix_ao.outputs["Result"], bsdf.inputs["Base Color"])
    nt.links.new(t_bc.outputs["Alpha"], bsdf.inputs["Alpha"])
    nt.links.new(sep_orm.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep_orm.outputs["Blue"], bsdf.inputs["Metallic"])

    # DirectX (-Y) Normal -> OpenGL (+Y) for Cycles
    sn = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(t_no.outputs["Color"], sn.inputs["Color"])
    ig = nt.nodes.new("ShaderNodeMath")
    ig.operation = "SUBTRACT"
    ig.inputs[0].default_value = 1.0
    nt.links.new(sn.outputs["Green"], ig.inputs[1])
    cn = nt.nodes.new("ShaderNodeCombineColor")
    nt.links.new(sn.outputs["Red"], cn.inputs["Red"])
    nt.links.new(ig.outputs["Value"], cn.inputs["Green"])
    nt.links.new(sn.outputs["Blue"], cn.inputs["Blue"])
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nmap.inputs["Strength"].default_value = 1.0
    nt.links.new(cn.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])


def wire_pbr_material(mat, atlas_dir: Path, shared_dir: Path, prefix: str, mat_base: str, is_drive=False):
    """Wire full Unreal-matching PBR shader: baked BaseColor + DirectX(-Y) Normal + ORM + shared 512px CC0 tiling detail."""
    is_amber = mat_base == "M_WB_AmberLight"
    is_glass = mat_base == "M_WB_OpticsGlass"
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    uv = nt.nodes.new("ShaderNodeUVMap")
    uv.uv_map = "Stock"

    def load_tex(dirpath, fname, colorspace, vec_out=uv.outputs["UV"]):
        img = bpy.data.images.load(str(dirpath / fname), check_existing=True)
        img.colorspace_settings.name = colorspace
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = img
        nt.links.new(vec_out, t.inputs["Vector"])
        return t

    t_bc = load_tex(atlas_dir, f"T_{prefix}_BaseColor.png", "sRGB")
    t_no = load_tex(atlas_dir, f"T_{prefix}_Normal.png", "Non-Color")
    t_orm = load_tex(atlas_dir, f"T_{prefix}_ORM.png", "Non-Color")

    # FIX 3: Strong, 2m-visible per-pod variation via Wear vertex color (ZERO extra texture maps!):
    #   R = extra exhaust soot/oil grime darkening
    #   G > 0.5 = field-replaced matte dark-grey primer cowl (strips red stripe & beige on CeramicBeige!)
    #   B = heavy paint abrasion / fading
    bc_out = t_bc.outputs["Color"]
    if is_drive and not is_amber and not is_glass:
        vc = nt.nodes.new("ShaderNodeVertexColor")
        vc.layer_name = "Wear"
        sep_w = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(vc.outputs["Color"], sep_w.inputs["Color"])

        # 1) On CeramicBeige pods where Wear.G > 0.5, replace painted cowl with matte dark-grey primer spare hood!
        if mat_base == "M_WB_CeramicBeige":
            mix_primer = nt.nodes.new("ShaderNodeMix")
            mix_primer.data_type = "RGBA"
            mix_primer.inputs["B"].default_value = (0.145, 0.152, 0.158, 1.0)
            nt.links.new(sep_w.outputs["Green"], mix_primer.inputs["Factor"])
            nt.links.new(bc_out, mix_primer.inputs["A"])
            bc_out = mix_primer.outputs["Result"]

            # Also fade/desaturate heavily abraded pods (Wear.B > 0.5)
            sub_b = nt.nodes.new("ShaderNodeMath")
            sub_b.operation = "SUBTRACT"
            sub_b.inputs[1].default_value = 0.40
            nt.links.new(sep_w.outputs["Blue"], sub_b.inputs[0])
            mul_b = nt.nodes.new("ShaderNodeMath")
            mul_b.operation = "MULTIPLY"
            mul_b.use_clamp = True
            mul_b.inputs[1].default_value = 0.65
            nt.links.new(sub_b.outputs["Value"], mul_b.inputs[0])
            mix_fade = nt.nodes.new("ShaderNodeMix")
            mix_fade.data_type = "RGBA"
            mix_fade.inputs["B"].default_value = (0.24, 0.22, 0.18, 1.0)
            nt.links.new(mul_b.outputs["Value"], mix_fade.inputs["Factor"])
            nt.links.new(bc_out, mix_fade.inputs["A"])
            bc_out = mix_fade.outputs["Result"]

        # 2) Heavy soot/oil darkening where Wear.R > 0.45
        sub_r = nt.nodes.new("ShaderNodeMath")
        sub_r.operation = "SUBTRACT"
        sub_r.inputs[1].default_value = 0.42
        nt.links.new(sep_w.outputs["Red"], sub_r.inputs[0])
        mul_r = nt.nodes.new("ShaderNodeMath")
        mul_r.operation = "MULTIPLY"
        mul_r.use_clamp = True
        mul_r.inputs[1].default_value = 0.72
        nt.links.new(sub_r.outputs["Value"], mul_r.inputs[0])
        mix_soot = nt.nodes.new("ShaderNodeMix")
        mix_soot.data_type = "RGBA"
        mix_soot.inputs["B"].default_value = (0.028, 0.026, 0.024, 1.0)
        nt.links.new(mul_r.outputs["Value"], mix_soot.inputs["Factor"])
        nt.links.new(bc_out, mix_soot.inputs["A"])
        bc_out = mix_soot.outputs["Result"]

    sep_orm = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(t_orm.outputs["Color"], sep_orm.inputs["Color"])

    # Multiply subtle AO into BaseColor for deep crevice readability
    mix_ao = nt.nodes.new("ShaderNodeMix")
    mix_ao.data_type = "RGBA"
    mix_ao.blend_type = "MULTIPLY"
    mix_ao.inputs["Factor"].default_value = 0.50
    nt.links.new(bc_out, mix_ao.inputs["A"])
    nt.links.new(sep_orm.outputs["Red"], mix_ao.inputs["B"])
    nt.links.new(mix_ao.outputs["Result"], bsdf.inputs["Base Color"])

    nt.links.new(sep_orm.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep_orm.outputs["Blue"], bsdf.inputs["Metallic"])

    # DirectX (-Y) Baked Normal -> invert G back to OpenGL (+Y) for Cycles viewport!
    def dx_to_gl(tex_node):
        sn = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(tex_node.outputs["Color"], sn.inputs["Color"])
        ig = nt.nodes.new("ShaderNodeMath")
        ig.operation = "SUBTRACT"
        ig.inputs[0].default_value = 1.0
        nt.links.new(sn.outputs["Green"], ig.inputs[1])
        cn = nt.nodes.new("ShaderNodeCombineColor")
        nt.links.new(sn.outputs["Red"], cn.inputs["Red"])
        nt.links.new(ig.outputs["Value"], cn.inputs["Green"])
        nt.links.new(sn.outputs["Blue"], cn.inputs["Blue"])
        return cn.outputs["Color"]

    gl_base_n = dx_to_gl(t_no)

    # Blend shared 512px CC0 tiling detail normal (matching Watchbill_materials.json & detailkarten.md!)
    detail_cfg = {
        "M_WB_CeramicBeige": ("T_DroneDetail_Ceramic_N.png", 14.0, 0.25),
        "M_WB_Rubber": ("T_DroneDetail_Ceramic_N.png", 18.0, 0.22),
        "M_WB_DarkSteel": ("T_DroneDetail_Steel_N.png", 12.0, 0.28),
        "M_WB_MachinedSteel": ("T_DroneDetail_Steel_N.png", 16.0, 0.12),
        "M_WB_Brass": ("T_DroneDetail_Steel_N.png", 16.0, 0.18),
        "M_WB_HeatMetal": ("T_DroneDetail_WearRust_N.png", 10.0, 0.26),
    }
    if mat_base in detail_cfg:
        d_file, d_tile, d_str = detail_cfg[mat_base]
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (d_tile, d_tile, 1.0)
        nt.links.new(uv.outputs["UV"], mp.inputs["Vector"])
        t_dn = load_tex(shared_dir, d_file, "Non-Color", mp.outputs["Vector"])
        gl_det_n = dx_to_gl(t_dn)
        mix_n = nt.nodes.new("ShaderNodeMix")
        mix_n.data_type = "RGBA"
        mix_n.inputs["Factor"].default_value = d_str
        nt.links.new(gl_base_n, mix_n.inputs["A"])
        nt.links.new(gl_det_n, mix_n.inputs["B"])
        final_n_col = mix_n.outputs["Result"]
    else:
        final_n_col = gl_base_n

    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nmap.inputs["Strength"].default_value = 1.0
    nt.links.new(final_n_col, nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])

    if is_glass:
        # FIX 1: Readable multi-coated convex AR optical glass (NOT a pitch-black hole!)
        bsdf.inputs["Base Color"].default_value = (0.04, 0.16, 0.19, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.03
        bsdf.inputs["Metallic"].default_value = 0.08
        bsdf.inputs["IOR"].default_value = 1.65
        if "Specular IOR Level" in bsdf.inputs:
            bsdf.inputs["Specular IOR Level"].default_value = 0.90
        if "Coat Weight" in bsdf.inputs:
            bsdf.inputs["Coat Weight"].default_value = 1.0
            bsdf.inputs["Coat Roughness"].default_value = 0.02
            bsdf.inputs["Coat Tint"].default_value = (0.35, 0.85, 0.95, 1.0)
        if "Transmission Weight" in bsdf.inputs:
            bsdf.inputs["Transmission Weight"].default_value = 0.45
    if is_amber:
        bsdf.inputs["Emission Color"].default_value = (1.0, 0.48, 0.06, 1.0)
        bsdf.inputs["Emission Strength"].default_value = 3.5


def make_patience_material(mat):
    """Give the unaltered mounted Patience weapon clean worn gunmetal + beige military shading in HDRI."""
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    name_l = mat.name.lower()
    if "brass" in name_l or "gold" in name_l:
        bsdf.inputs["Base Color"].default_value = (0.48, 0.34, 0.14, 1.0)
        bsdf.inputs["Metallic"].default_value = 1.0
        bsdf.inputs["Roughness"].default_value = 0.38
    elif "paint" in name_l or "red" in name_l:
        bsdf.inputs["Base Color"].default_value = (0.28, 0.05, 0.04, 1.0)
        bsdf.inputs["Metallic"].default_value = 0.0
        bsdf.inputs["Roughness"].default_value = 0.65
    elif "ceramic" in name_l or "beige" in name_l:
        bsdf.inputs["Base Color"].default_value = (0.38, 0.32, 0.22, 1.0)
        bsdf.inputs["Metallic"].default_value = 0.0
        bsdf.inputs["Roughness"].default_value = 0.76
    else:
        bsdf.inputs["Base Color"].default_value = (0.12, 0.13, 0.145, 1.0)
        bsdf.inputs["Metallic"].default_value = 0.92
        bsdf.inputs["Roughness"].default_value = 0.44
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])


def setup_hdri_world(scene, hdri_path: Path, cc0_dir: Path):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = 0.025
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 6
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 3
    scene.cycles.transmission_bounces = 4
    scene.cycles.transparent_max_bounces = 8
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass

    world = bpy.data.worlds.new("HDRI_Airfield")
    scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    bg = nt.nodes.new("ShaderNodeBackground")
    bg.inputs["Strength"].default_value = 1.05
    env = nt.nodes.new("ShaderNodeTexEnvironment")
    env.image = bpy.data.images.load(str(hdri_path), check_existing=True)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(115.0))
    nt.links.new(tc.outputs["Generated"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], env.inputs["Vector"])
    nt.links.new(env.outputs["Color"], bg.inputs["Color"])
    nt.links.new(bg.outputs["Background"], out.inputs["Surface"])

    # Weathered matte concrete airfield apron at Z = 0.0 (using CC0 plaster_grey_04 scan!)
    bpy.ops.mesh.primitive_plane_add(size=4000.0, location=(0.0, 0.0, 0.0))
    floor = bpy.context.active_object
    floor.name = "AirfieldApron"
    fm = bpy.data.materials.new("M_Airfield_Concrete")
    fm.use_nodes = True
    fnt = fm.node_tree
    fnt.nodes.clear()
    fout = fnt.nodes.new("ShaderNodeOutputMaterial")
    fbsdf = fnt.nodes.new("ShaderNodeBsdfPrincipled")
    fbsdf.inputs["Roughness"].default_value = 0.88
    ftc = fnt.nodes.new("ShaderNodeTexCoord")
    fmp = fnt.nodes.new("ShaderNodeMapping")
    fmp.inputs["Scale"].default_value = (28.0, 28.0, 1.0)
    fnt.links.new(ftc.outputs["UV"], fmp.inputs["Vector"])
    fd = fnt.nodes.new("ShaderNodeTexImage")
    fd.image = bpy.data.images.load(str(cc0_dir / "plaster_grey_04_diffuse_1k.png"), check_existing=True)
    fnt.links.new(fmp.outputs["Vector"], fd.inputs["Vector"])
    fmix = fnt.nodes.new("ShaderNodeMix")
    fmix.data_type = "RGBA"
    fmix.blend_type = "MULTIPLY"
    fmix.inputs["Factor"].default_value = 0.72
    fmix.inputs["B"].default_value = (0.36, 0.35, 0.33, 1.0)
    fnt.links.new(fd.outputs["Color"], fmix.inputs["A"])
    fnt.links.new(fmix.outputs["Result"], fbsdf.inputs["Base Color"])
    fnt.links.new(fbsdf.outputs["BSDF"], fout.inputs["Surface"])
    floor.data.materials.append(fm)

    cam_d = bpy.data.cameras.new("Cam")
    cam_d.clip_start = 1.0
    cam_d.clip_end = 10000.0
    cam = bpy.data.objects.new("Cam", cam_d)
    scene.collection.objects.link(cam)
    scene.camera = cam
    return cam, floor


def place_cam(cam, eye, target, lens_mm=50.0, ortho_scale=None):
    e, t = Vector(eye), Vector(target)
    cam.location = e
    cam.rotation_euler = (t - e).to_track_quat("-Z", "Y").to_euler()
    if ortho_scale is not None:
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = ortho_scale
    else:
        cam.data.type = "PERSP"
        cam.data.lens = lens_mm


def render_png(scene, path: Path, res_x=1920, res_y=1200, samples=36):
    t0 = time.time()
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    if scene.render.engine == "CYCLES":
        scene.cycles.samples = samples
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)
    print(f"RENDER {path.name} ({res_x}x{res_y}, {scene.render.engine} {samples}spp) in {time.time() - t0:.2f}s", flush=True)


def main():
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--export-dir", required=True)
    ap.add_argument("--local-dir", required=True)
    ap.add_argument("--out-webp", required=True)
    args = ap.parse_args(argv)

    export_dir = Path(args.export_dir)
    local_dir = Path(args.local_dir)
    out_webp = Path(args.out_webp)
    renders_dir = local_dir / "renders"
    cc0_dir = local_dir / "cc0"
    patience_dir = local_dir / "patience_ref"
    tex_dir = export_dir / "textures"
    renders_dir.mkdir(parents=True, exist_ok=True)
    out_webp.mkdir(parents=True, exist_ok=True)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    scene.unit_settings.length_unit = "CENTIMETERS"
    scene.render.fps = 30

    cam, floor = setup_hdri_world(scene, cc0_dir / "derelict_airfield_02_2k.hdr", cc0_dir)

    craft = json.loads((export_dir / "Watchbill.json").read_text(encoding="utf-8"))
    # Re-import ACTUAL exported Watchbill LOD0 modular FBXs (excluding placeholder Weapon -> mounting REAL Patience!)
    shared_decals_dir = export_dir.parent / "shared_decals"
    wb_arms = []
    wb_arm_by_slot = {}
    wb_meshes = []
    for slot in ("Frame", "Face", "Antenna", "Drive", "Mount"):
        rec = craft["lods"]["LOD0"]["parts"][slot]
        arm, meshes = import_fbx(export_dir / rec["file"])
        wb_arms.append(arm)
        wb_arm_by_slot[slot] = arm
        is_drv = slot == "Drive"
        prefix = "WB_Drive" if is_drv else "WB_Body"
        for ob in meshes:
            wb_meshes.append(ob)
            for i, m in enumerate(ob.data.materials):
                base_n = m.name.split(".")[0]
                new_m = m.copy()
                new_m.name = f"{base_n}_{prefix}"
                ob.data.materials[i] = new_m
                if base_n == "M_WB_Decal":
                    wire_decal_material(new_m, shared_decals_dir)
                else:
                    wire_pbr_material(
                        new_m,
                        tex_dir,
                        export_dir.parent / "shared_details",
                        prefix,
                        base_n,
                        is_drive=is_drv,
                    )

    # Mount the REAL unaltered ce823c74 SK_Patience_LOD1.fbx at origin (0, 0, 30) (payload (1, 0, 44))!
    pat_arm, pat_meshes = import_fbx(patience_dir / "SK_Patience_LOD1.fbx")
    pat_arm.location = (0.0, 0.0, 30.0)
    for pm in pat_meshes:
        for m in pm.data.materials:
            make_patience_material(m)

    # --- 1. HDRI Daylight Shots (Realistic lighting with CC0 Airfield HDRI!) ---
    # 1a. Full 3/4 view (landed, with Patience mounted)
    place_cam(cam, (245.0, -230.0, 152.0), (4.0, 0.0, 56.0), lens_mm=50.0)
    render_png(scene, renders_dir / "wb-hdri-gesamt.png", 1920, 1200, samples=40)

    # 1b. 2 m Side Profile (full Watchbill + all 4 skids on apron + Patience 11.86 cm clearance)
    place_cam(cam, (2.0, -300.0, 58.0), (2.0, 0.0, 54.0), lens_mm=46.0)
    render_png(scene, renders_dir / "wb-hdri-seite-2m.png", 1920, 1200, samples=36)

    # 1c. 2 m Rear 3/4 View (nozzle throats, heat bluing, carbon soot, oil streaks, twin fins, field repairs!)
    place_cam(cam, (-225.0, -195.0, 138.0), (-4.0, 0.0, 62.0), lens_mm=50.0)
    render_png(scene, renders_dir / "wb-hdri-heck-2m.png", 1920, 1200, samples=36)

    # 1d. 50 cm Detail: Deep Armored Optical Turret + Glare Shield + Nose Hood Corners + Front Pod (proves ZERO smears!)
    place_cam(cam, (112.0, -56.0, 79.0), (54.0, -12.0, 73.0), lens_mm=44.0)
    render_png(scene, renders_dir / "wb-hdri-50cm-optik-duese.png", 1920, 1200, samples=44)

    # 1e. 50 cm Detail (NEW): Roof Crimson Stencil Stripes, Bolted Service Hatches, Rivet Seams, Nose Hood & Pod Stripes!
    place_cam(cam, (82.0, -78.0, 146.0), (12.0, -8.0, 88.0), lens_mm=48.0)
    render_png(scene, renders_dir / "wb-hdri-50cm-haube-dach.png", 1920, 1200, samples=44)

    # 1f. 50 cm Detail (NEW): Twin Tail Fins, Aft Louver Bay, Wing Hatches & Repaired Grey Primer Pod Drive_-1_1!
    place_cam(cam, (-115.0, -82.0, 132.0), (-34.0, -18.0, 92.0), lens_mm=48.0)
    render_png(scene, renders_dir / "wb-hdri-50cm-heck-flosse.png", 1920, 1200, samples=44)

    # 1g. 50 cm Detail: Bolted Swivel Turret, Ribbed U-Yoke, Side-Clamping Jaws, Corrugated Hose, Wheel Well & Heavy Oleo Leg!
    place_cam(cam, (42.0, -96.0, 44.0), (8.0, 0.0, 43.0), lens_mm=46.0)
    render_png(scene, renders_dir / "wb-hdri-50cm-waffenschuh.png", 1920, 1200, samples=44)

    # 1h. Retracted Hover / Bank Flight Pose (proving legs fold cleanly into wheel wells & Patience tracks exact payload bone!)
    hover_arm, _ = import_fbx(export_dir / craft["clips"]["Hover"]["file"])
    hover_act = hover_arm.animation_data.action
    hover_slot = hover_arm.animation_data.action_slot
    for a in wb_arms:
        ad = a.animation_data_create()
        ad.action = hover_act
        if hover_slot:
            ad.action_slot = hover_slot
    scene.frame_set(15)
    bpy.context.view_layer.update()
    # MAIN POINT 2: Bind Patience rigidly to Mount's exact animated `payload` bone matrix (ZERO artificial hover gap!)
    mount_arm = wb_arm_by_slot["Mount"]
    pb_pay = mount_arm.pose.bones["payload"]
    delta_pay = mount_arm.matrix_world @ pb_pay.matrix @ pb_pay.bone.matrix_local.inverted()
    pat_arm.matrix_world = delta_pay @ Matrix.Translation((0.0, 0.0, 30.0))
    bpy.context.view_layer.update()
    place_cam(cam, (235.0, -215.0, 82.0), (4.0, 0.0, 92.0), lens_mm=48.0)
    render_png(scene, renders_dir / "wb-hdri-schweben.png", 1920, 1200, samples=36)

    # Reset to landed rest pose for Gray Clay & Wireframe shots
    for a in wb_arms:
        a.animation_data_clear()
        for pb in a.pose.bones:
            pb.matrix_basis.identity()
    pat_arm.matrix_world = Matrix.Translation((0.0, 0.0, 30.0))
    bpy.data.objects.remove(hover_arm, do_unlink=True)
    scene.frame_set(0)

    # --- 2. Pure Uniform Gray Clay WITHOUT Normal Map (fast Workbench < 0.3 s!) ---
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.render_aa = "16"
    sh = scene.display.shading
    sh.light = "STUDIO"
    sh.studio_light = "studio.sl"
    sh.color_type = "SINGLE"
    sh.single_color = (0.52, 0.52, 0.52)
    sh.show_shadows = True
    sh.shadow_intensity = 0.52
    sh.show_cavity = True
    sh.cavity_type = "BOTH"
    sh.cavity_ridge_factor = 1.0
    sh.cavity_valley_factor = 1.35
    sh.curvature_ridge_factor = 1.05
    sh.curvature_valley_factor = 1.25
    scene.display.light_direction = (0.52, -0.46, 0.72)
    scene.view_settings.view_transform = "Standard"
    scene.world.color = (0.14, 0.15, 0.165)

    # Hide Patience on clay & wire, AND strip floating alpha-masked M_WB_Decal polygons for clean solid Workbench clay/wire!
    import bmesh as _bm
    for ob in wb_meshes:
        dec_idx = next((i for i, mt in enumerate(ob.data.materials) if mt and mt.name.startswith("M_WB_Decal")), None)
        if dec_idx is not None:
            bm = _bm.new()
            bm.from_mesh(ob.data)
            del_f = [f for f in bm.faces if f.material_index == dec_idx]
            if del_f:
                _bm.ops.delete(bm, geom=del_f, context="FACES")
            bm.to_mesh(ob.data)
            bm.free()
    for pm in pat_meshes:
        pm.hide_render = True
    floor.hide_render = True
    place_cam(cam, (245.0, -230.0, 152.0), (4.0, 0.0, 56.0), lens_mm=50.0)
    render_png(scene, renders_dir / "wb-grau-ohne-normal.png", 1920, 1200, samples=1)

    # --- 3. Clean LOD0 Wireframe over Light Gray Clay ---
    sh.color_type = "MATERIAL"
    clay_lt = bpy.data.materials.new("M_WB_ClayWireBase")
    clay_lt.diffuse_color = (0.68, 0.68, 0.68, 1.0)
    wire_dk = bpy.data.materials.new("M_WB_WireDark")
    wire_dk.diffuse_color = (0.04, 0.05, 0.06, 1.0)
    wire_clones = []
    for ob in wb_meshes:
        wc = ob.copy()
        wc.data = ob.data.copy()
        wc.modifiers.clear()
        wf = wc.modifiers.new("Wire", "WIREFRAME")
        wf.thickness = 0.14  # 1.4 mm in cm scene!
        wf.offset = 1.0
        wf.use_replace = True
        wf.use_even_offset = True
        wc.data.materials.clear()
        wc.data.materials.append(wire_dk)
        scene.collection.objects.link(wc)
        wire_clones.append(wc)
        ob.data.materials.clear()
        ob.data.materials.append(clay_lt)
    render_png(scene, renders_dir / "wb-draht.png", 1920, 1200, samples=1)
    for wc in wire_clones:
        bpy.data.objects.remove(wc, do_unlink=True)

    print("ALL RENDERS COMPLETE.", flush=True)


if __name__ == "__main__":
    main()
