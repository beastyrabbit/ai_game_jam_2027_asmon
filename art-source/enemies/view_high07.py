"""Pre-bake High-Poly Runner 07 visual verification (Main's mandatory checkpoint before UV/Bake).

Loads the unbaked S=6 high-poly sculpted body from /tmp/runner07_high/data and mounts
the approved RunnerHead06f (with smooth Hermite-blended 1.45x fan antennae — zero step at socket)
onto the exact 51-bone runner.skeleton(). Renders:
  1. 3/4 charging pose matching a1/vorlage.webp (raking forest light + pure clay)
  2. 50 cm close-up on front leg fractured stone/chitin armor over muscles & swamp mud (color + clay)
  3. 50 cm close-up on seamless neck collar, smooth 1.45x fan socket & larger sculpted amber core (color + clay)

Run via fast lane:
  /tmp/jam-blender-run.sh fast -- blender -b --factory-startup --threads 6 \
    -P art-source/enemies/view_high07.py -- /tmp/runner07_high
"""

from pathlib import Path
import json
import math
import sys
import numpy as np
import bpy
from mathutils import Matrix, Vector
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
sys.path[:0] = [str(HERE), str(HERE.parent / "lib"), str(HERE.parent / "beetles")]

import blkit as bk
import motion
import rigkit
import runner

DATA_ROOT = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
OUT_DIR = DATA_ROOT / "high_renders"
OUT_DIR.mkdir(parents=True, exist_ok=True)
DOCS_OUT = REPO / "_bmad-output/gegner-3d"
HEAD_DIR = REPO / "art-source/export/enemies/RunnerHead06f"
FOREST_HDR = REPO / "art-source/enemies/.local/Runner04/forest.exr"


def _smooth(x, a, b):
    t = np.clip((x - a) / max(b - a, 1e-6), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def make_high_materials(clay=False, moss_amount=0.82):
    """Cycles materials reading per-vertex Color/Roughness/MossMask directly on the unbaked high-poly body."""
    mats = {}
    for name in ("Carapace", "Muscle", "Joint", "Horn", "Amber"):
        m = bpy.data.materials.new(f"High07_{name}" + ("_Clay" if clay else ""))
        nt = m.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bs = nt.nodes.new("ShaderNodeBsdfPrincipled")
        nt.links.new(bs.outputs["BSDF"], out.inputs["Surface"])

        if clay:
            # Neutral studio clay for honest geometry inspection (zero textures, zero normal maps!)
            tint = {
                "Carapace": (0.48, 0.46, 0.43, 1.0),
                "Muscle": (0.34, 0.32, 0.30, 1.0),
                "Joint": (0.24, 0.23, 0.22, 1.0),
                "Horn": (0.38, 0.36, 0.33, 1.0),
                "Amber": (0.58, 0.49, 0.30, 1.0),
            }[name]
            bs.inputs["Base Color"].default_value = tint
            bs.inputs["Roughness"].default_value = 0.62 if name != "Amber" else 0.36
            bs.inputs["Specular IOR Level"].default_value = 0.45
            mats[name] = m
            continue

        vc_col = nt.nodes.new("ShaderNodeAttribute")
        vc_col.attribute_name = "Col"
        vc_aux = nt.nodes.new("ShaderNodeAttribute")
        vc_aux.attribute_name = "Aux"  # R=Roughness, G=MossMask
        sep = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(vc_aux.outputs["Color"], sep.inputs["Color"])

        base_col_out = vc_col.outputs["Color"]
        rough_out = sep.outputs["Red"]

        if name == "Carapace" and moss_amount > 0.0:
            # Dynamic procedural moss driven by MossMask (G channel) — zero green baked in BaseColor!
            geom = nt.nodes.new("ShaderNodeNewGeometry")
            noise = nt.nodes.new("ShaderNodeTexNoise")
            noise.inputs["Scale"].default_value = 0.22
            noise.inputs["Detail"].default_value = 8.0
            noise.inputs["Roughness"].default_value = 0.72
            nt.links.new(geom.outputs["Position"], noise.inputs["Vector"])

            # Combine vertex MossMask with fine fibrous noise so moss forms organic tufts/clumps
            mul1 = nt.nodes.new("ShaderNodeMath")
            mul1.operation = "MULTIPLY"
            mul1.inputs[1].default_value = moss_amount
            nt.links.new(sep.outputs["Green"], mul1.inputs[0])

            sub = nt.nodes.new("ShaderNodeMath")
            sub.operation = "SUBTRACT"
            nt.links.new(mul1.outputs[0], sub.inputs[0])
            mul_n = nt.nodes.new("ShaderNodeMath")
            mul_n.operation = "MULTIPLY"
            mul_n.inputs[1].default_value = 0.38
            nt.links.new(noise.outputs["Fac"], mul_n.inputs[0])
            nt.links.new(mul_n.outputs[0], sub.inputs[1])

            ramp = nt.nodes.new("ShaderNodeValToRGB")
            ramp.color_ramp.elements[0].position = 0.14
            ramp.color_ramp.elements[0].color = (0, 0, 0, 1)
            ramp.color_ramp.elements[1].position = 0.42
            ramp.color_ramp.elements[1].color = (1, 1, 1, 1)
            nt.links.new(sub.outputs[0], ramp.inputs["Fac"])

            # Dark olive swamp moss palette (matte fibrous, NOT neon green!)
            moss_ramp = nt.nodes.new("ShaderNodeValToRGB")
            moss_ramp.color_ramp.elements[0].position = 0.25
            moss_ramp.color_ramp.elements[0].color = (0.045, 0.068, 0.018, 1.0)
            moss_ramp.color_ramp.elements[1].position = 0.78
            moss_ramp.color_ramp.elements[1].color = (0.145, 0.195, 0.038, 1.0)
            nt.links.new(noise.outputs["Fac"], moss_ramp.inputs["Fac"])

            mix_c = nt.nodes.new("ShaderNodeMix")
            mix_c.data_type = "RGBA"
            nt.links.new(ramp.outputs["Color"], mix_c.inputs["Factor"])
            nt.links.new(base_col_out, mix_c.inputs["A"])
            nt.links.new(moss_ramp.outputs["Color"], mix_c.inputs["B"])
            base_col_out = mix_c.outputs["Result"]

            mix_r = nt.nodes.new("ShaderNodeMix")
            mix_r.data_type = "FLOAT"
            nt.links.new(ramp.outputs["Color"], mix_r.inputs["Factor"])
            nt.links.new(rough_out, mix_r.inputs["A"])
            mix_r.inputs["B"].default_value = 0.94
            rough_out = mix_r.outputs["Result"]

            # Micro fibrous bump only where moss is present
            bump = nt.nodes.new("ShaderNodeBump")
            bump.inputs["Distance"].default_value = 0.55
            nt.links.new(ramp.outputs["Color"], bump.inputs["Strength"])
            nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
            nt.links.new(bump.outputs["Normal"], bs.inputs["Normal"])

        nt.links.new(base_col_out, bs.inputs["Base Color"])
        nt.links.new(rough_out, bs.inputs["Roughness"])
        bs.inputs["Metallic"].default_value = 0.0
        bs.inputs["Specular IOR Level"].default_value = 0.50

        if name == "Carapace":
            bs.inputs["IOR"].default_value = 1.46
        elif name == "Muscle":
            bs.inputs["IOR"].default_value = 1.39
            bs.inputs["Subsurface Weight"].default_value = 0.075
            bs.inputs["Subsurface Scale"].default_value = 0.14
        elif name == "Joint":
            bs.inputs["IOR"].default_value = 1.41
            bs.inputs["Coat Weight"].default_value = 0.18
            bs.inputs["Coat Roughness"].default_value = 0.24
        elif name == "Horn":
            bs.inputs["IOR"].default_value = 1.48
        elif name == "Amber":
            bs.inputs["IOR"].default_value = 1.54
            bs.inputs["Subsurface Weight"].default_value = 0.35
            bs.inputs["Subsurface Scale"].default_value = 1.2
            bs.inputs["Coat Weight"].default_value = 0.65
            bs.inputs["Coat Roughness"].default_value = 0.08
            nt.links.new(vc_col.outputs["Color"], bs.inputs["Emission Color"])
            bs.inputs["Emission Strength"].default_value = 0.42
        mats[name] = m
    return mats


def _smooth_enlarge_head_fans(head_ob, skel, scale_factor=1.45):
    """Smoothly enlarge Head06f_Fan with Hermite distance ramp from its socket boundary
    so the stalk base ring stays 100% locked onto Brow with ZERO step or bump!"""
    me = head_ob.data
    fan_slot_idxs = {i for i, m in enumerate(me.materials) if m and "Fan" in m.name}
    fan_v_l, fan_v_r, other_v = set(), set(), set()
    for poly in me.polygons:
        if poly.material_index in fan_slot_idxs:
            cy = sum(me.vertices[vi].co.y for vi in poly.vertices) / len(poly.vertices)
            (fan_v_l if cy >= 0.0 else fan_v_r).update(poly.vertices)
        else:
            other_v.update(poly.vertices)

    for side, vset in (("l", fan_v_l), ("r", fan_v_r)):
        if not vset:
            continue
        # Boundary vertices shared with Brow/non-Fan stay 100% untouched; compute base center from them
        shared = vset & other_v
        if shared:
            piv = sum((me.vertices[vi].co for vi in shared), Vector((0, 0, 0))) / len(shared)
        else:
            # Fallback to vertex closest to head centerline
            piv = min((me.vertices[vi].co for vi in vset), key=lambda p: abs(p.y)).copy()

        sgn = 1.0 if side == "l" else -1.0
        for vi in vset:
            if vi in shared:
                continue
            v = me.vertices[vi]
            rel = v.co - piv
            dist = rel.length
            # Smooth Hermite ramp from 0 at socket boundary (0..2 cm) to full effect by 12 cm along stalk!
            w = float(_smooth(dist, 1.2, 12.5))
            sc = 1.0 + (scale_factor - 1.0) * w
            rot = (
                Matrix.Rotation(math.radians(-16.0 * sgn * w), 3, "X")
                @ Matrix.Rotation(math.radians(14.0 * w), 3, "Y")
                @ Matrix.Rotation(math.radians(-10.0 * sgn * w), 3, "Z")
            )
            v.co = piv + (rot @ (rel * sc))
    me.update()
    return fan_v_l, fan_v_r


def _build_chart_object(entry, data_dir, mat, arm):
    npz = np.load(data_dir / f"{entry['name']}.npz")
    P = npz["xyz"]  # (nu, nv, 3)
    rgba = npz["rgba"]  # (nu, nv, 4) sRGB [0..1] + roughness
    moss = npz["moss"]  # (nu, nv)
    nu, nv = P.shape[:2]

    ix = np.arange(nu * nv, dtype="i").reshape(nu, nv)[:-1, :-1].ravel()
    q = ix[:, None] + np.array([0, nv, nv + 1, 1], dtype="i")
    if entry["flip"]:
        q = q[:, ::-1]

    me = bpy.data.meshes.new(entry["name"])
    me.vertices.add(nu * nv)
    me.vertices.foreach_set("co", P.astype(np.float32).ravel())
    me.loops.add(len(q) * 4)
    me.loops.foreach_set("vertex_index", q.ravel())
    me.polygons.add(len(q))
    me.polygons.foreach_set("loop_start", np.arange(0, len(q) * 4, 4, dtype="i"))
    me.polygons.foreach_set("use_smooth", np.ones(len(q), dtype=bool))
    me.update(calc_edges=True)

    # Convert sRGB pigment to linear for Blender COLOR_ATTRIBUTE (Cycles expects linear float color)
    rgb = np.clip(rgba[..., :3].reshape(-1, 3), 0.0, 1.0)
    lin = np.where(rgb <= 0.04045, rgb / 12.92, ((rgb + 0.055) / 1.055) ** 2.4).astype(np.float32)
    col_flat = np.concatenate([lin, np.ones((len(lin), 1), np.float32)], axis=-1)
    ca = me.color_attributes.new(name="Col", type="FLOAT_COLOR", domain="POINT")
    ca.data.foreach_set("color", col_flat.ravel())

    aux_flat = np.zeros((nu * nv, 4), np.float32)
    aux_flat[:, 0] = np.clip(rgba[..., 3].ravel(), 0.04, 1.0)
    aux_flat[:, 1] = np.clip(moss.ravel(), 0.0, 1.0)
    aux_flat[:, 3] = 1.0
    aa = me.color_attributes.new(name="Aux", type="FLOAT_COLOR", domain="POINT")
    aa.data.foreach_set("color", aux_flat.ravel())

    me.materials.append(mat)
    ob = bpy.data.objects.new(entry["name"], me)
    bpy.context.scene.collection.objects.link(ob)

    bone = entry["bone"]
    if bone == "body_weights":
        wdict = runner.body_weights(P)
        for bname, arr in wdict.items():
            vg = ob.vertex_groups.get(bname) or ob.vertex_groups.new(name=bname)
            flat = arr.ravel()
            nz = np.flatnonzero(flat > 1e-4)
            for idx in nz:
                vg.add([int(idx)], float(flat[idx]), "REPLACE")
    else:
        vg = ob.vertex_groups.new(name=bone)
        vg.add(list(range(nu * nv)), 1.0, "REPLACE")
    rigkit.bind(ob, arm)
    return ob


def apply_pose(arm, skel, ch):
    D = motion.solve(skel, ch)
    bpy.context.view_layer.update()
    order, seen = [], set()

    def visit(b):
        if b in seen:
            return
        par = skel[b][3]
        if par is not None:
            visit(par)
        seen.add(b)
        order.append(b)

    for b in skel:
        visit(b)

    for b in order:
        pb = arm.pose.bones[b]
        par = skel[b][3]
        M_cur = Matrix(D[b].tolist())
        M_par = Matrix(D[par].tolist()) if par is not None else Matrix.Identity(4)
        rest = arm.data.bones[b].matrix_local
        pb.matrix_basis = rest.inverted() @ M_par.inverted() @ M_cur @ rest
    bpy.context.view_layer.update()


def setup_world_and_lights():
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = True
    scene.cycles.samples = 48
    scene.cycles.max_bounces = 6
    scene.cycles.diffuse_bounces = 3
    scene.cycles.glossy_bounces = 3
    scene.cycles.transmission_bounces = 4
    scene.render.image_settings.file_format = "PNG"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.exposure = -0.15

    w = bpy.data.worlds.new("ForestRaking07")
    scene.world = w
    nt = w.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    bg = nt.nodes.new("ShaderNodeBackground")
    if FOREST_HDR.exists():
        env = nt.nodes.new("ShaderNodeTexEnvironment")
        env.image = bpy.data.images.load(str(FOREST_HDR))
        tc = nt.nodes.new("ShaderNodeTexCoord")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(52.0))
        nt.links.new(tc.outputs["Generated"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], env.inputs["Vector"])
        nt.links.new(env.outputs["Color"], bg.inputs["Color"])
        bg.inputs["Strength"].default_value = 0.62
    else:
        bg.inputs["Color"].default_value = (0.28, 0.30, 0.27, 1.0)
        bg.inputs["Strength"].default_value = 0.7
    nt.links.new(bg.outputs["Background"], out.inputs["Surface"])

    # Raking directional key sun + cool forest rim light (exposes every sculpted ridge, fracture & pore!)
    def add_sun(name, energy, rot_deg, angle_deg, col):
        ld = bpy.data.lights.new(name, "SUN")
        ld.energy = energy
        ld.angle = math.radians(angle_deg)
        ld.color = col
        lo = bpy.data.objects.new(name, ld)
        lo.rotation_euler = tuple(math.radians(a) for a in rot_deg)
        scene.collection.objects.link(lo)

    add_sun("RakingKey", 4.2, (58, 8, 22), 2.8, (1.0, 0.94, 0.85))
    add_sun("CoolRim", 1.1, (48, -12, -138), 16.0, (0.76, 0.86, 1.0))

    # Matte muddy forest ground plane
    bpy.ops.mesh.primitive_plane_add(size=2400, location=(0, 0, -0.4))
    fl = bpy.context.active_object
    fl.name = "floor"
    fm = bpy.data.materials.new("GroundMud")
    bs = fm.node_tree.nodes["Principled BSDF"]
    bs.inputs["Base Color"].default_value = (0.055, 0.048, 0.036, 1.0)
    bs.inputs["Roughness"].default_value = 0.90
    fl.data.materials.append(fm)


def set_cam(loc, target, lens=52.0):
    scene = bpy.context.scene
    cam = scene.camera
    if cam is None:
        cd = bpy.data.cameras.new("Cam")
        cam = bpy.data.objects.new("Cam", cd)
        scene.collection.objects.link(cam)
        scene.camera = cam
    cam.data.type = "PERSP"
    cam.data.lens = lens
    cam.data.clip_start = 1.0
    cam.data.clip_end = 6000.0
    cam.location = Vector(loc)
    cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return cam


def shoot(path):
    bpy.context.scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def _font(size=28):
    for p in (
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
    ):
        if Path(p).exists():
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def side_by_side(p_left, p_right, l_left, l_right, out_webp):
    im_l = Image.open(p_left).convert("RGB")
    im_r = Image.open(p_right).convert("RGB")
    w, h = im_l.size
    hdr, pad = 48, 12
    board = Image.new("RGB", (w * 2 + pad * 3, h + hdr + pad * 2), (22, 22, 24))
    dr = ImageDraw.Draw(board)
    fnt = _font(26)
    dr.text((pad + 8, pad + 8), l_left, fill=(240, 240, 240), font=fnt)
    dr.text((pad * 2 + w + 8, pad + 8), l_right, fill=(240, 240, 240), font=fnt)
    board.paste(im_l, (pad, pad + hdr))
    board.paste(im_r, (pad * 2 + w, pad + hdr))
    board.save(out_webp, "WEBP", quality=92, method=6)


def load_head06f_textured():
    """Read-only loader for RunnerHead06f with its exact 2K DirectX(-Y)->Cycles(+Y) & detail shader."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(HEAD_DIR / "SM_RunnerHead06f.fbx"))
    objs = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    assert objs, "Failed to import SM_RunnerHead06f.fbx"
    ob = objs[0]
    meta = json.loads((HEAD_DIR / "materials.json").read_text())
    slots = meta["slots"]
    for i, old in enumerate(list(ob.data.materials)):
        spec = slots[old.name]
        m = bpy.data.materials.new(old.name + "_View07")
        nt = m.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bs = nt.nodes.new("ShaderNodeBsdfPrincipled")
        nt.links.new(bs.outputs["BSDF"], out.inputs["Surface"])
        for k, val in spec["values"].items():
            if k in bs.inputs:
                bs.inputs[k].default_value = val

        # Color (sRGB)
        t_col = nt.nodes.new("ShaderNodeTexImage")
        t_col.image = bpy.data.images.load(str(HEAD_DIR / spec["images"]["Color"]), check_existing=True)
        t_col.image.colorspace_settings.name = "sRGB"
        nt.links.new(t_col.outputs["Color"], bs.inputs["Base Color"])

        # ARCT (Linear, R=AO, G=Roughness)
        t_arct = nt.nodes.new("ShaderNodeTexImage")
        t_arct.image = bpy.data.images.load(str(HEAD_DIR / spec["images"]["ARCT"]), check_existing=True)
        t_arct.image.colorspace_settings.name = "Non-Color"
        t_arct.image.alpha_mode = "CHANNEL_PACKED"
        sep_a = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(t_arct.outputs["Color"], sep_a.inputs["Color"])
        nt.links.new(sep_a.outputs["Green"], bs.inputs["Roughness"])

        # Normal (DirectX -Y -> flip green once for Blender Cycles +Y)
        t_nrm = nt.nodes.new("ShaderNodeTexImage")
        t_nrm.image = bpy.data.images.load(str(HEAD_DIR / spec["images"]["Normal"]), check_existing=True)
        t_nrm.image.colorspace_settings.name = "Non-Color"
        sep_n = nt.nodes.new("ShaderNodeSeparateColor")
        inv_g = nt.nodes.new("ShaderNodeMath")
        inv_g.operation = "SUBTRACT"
        inv_g.inputs[0].default_value = 1.0
        comb_n = nt.nodes.new("ShaderNodeCombineColor")
        nt.links.new(t_nrm.outputs["Color"], sep_n.inputs["Color"])
        nt.links.new(sep_n.outputs["Red"], comb_n.inputs["Red"])
        nt.links.new(sep_n.outputs["Green"], inv_g.inputs[1])
        nt.links.new(inv_g.outputs[0], comb_n.inputs["Green"])
        nt.links.new(sep_n.outputs["Blue"], comb_n.inputs["Blue"])
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(comb_n.outputs["Color"], nm.inputs["Color"])
        norm_out = nm.outputs["Normal"]

        # Shared triplanar detail height map
        det = spec.get("detail")
        if det:
            tc = nt.nodes.new("ShaderNodeTexCoord")
            sc = nt.nodes.new("ShaderNodeVectorMath")
            sc.operation = "SCALE"
            sc.inputs["Scale"].default_value = 1.0 / det["cm"]
            nt.links.new(tc.outputs["Object"], sc.inputs[0])
            t_det = nt.nodes.new("ShaderNodeTexImage")
            t_det.image = bpy.data.images.load(str(HEAD_DIR / det["map"]), check_existing=True)
            t_det.image.colorspace_settings.name = "Non-Color"
            t_det.projection = "BOX"
            t_det.projection_blend = det["blend"]
            nt.links.new(sc.outputs["Vector"], t_det.inputs["Vector"])
            bmp = nt.nodes.new("ShaderNodeBump")
            bmp.inputs["Distance"].default_value = det["distance_cm"]
            if isinstance(det["strength"], str):
                ma = nt.nodes.new("ShaderNodeMath")
                ma.operation = "MULTIPLY_ADD"
                ma.use_clamp = True
                ma.inputs[1].default_value = 2.8
                ma.inputs[2].default_value = -1.0
                nt.links.new(sep_a.outputs["Green"], ma.inputs[0])
                nt.links.new(ma.outputs[0], bmp.inputs["Strength"])
            else:
                bmp.inputs["Strength"].default_value = float(det["strength"])
            nt.links.new(t_det.outputs["Color"], bmp.inputs["Height"])
            nt.links.new(norm_out, bmp.inputs["Normal"])
            norm_out = bmp.outputs["Normal"]

        nt.links.new(norm_out, bs.inputs["Normal"])
        ob.data.materials[i] = m
    return ob


def main():
    scene = bk.reset()
    setup_world_and_lights()
    skel = runner.skeleton()
    arm = rigkit.armature(skel)

    info = json.loads((DATA_ROOT / "data/parts.json").read_text())
    mats_color = make_high_materials(clay=False, moss_amount=0.82)
    mats_clay = make_high_materials(clay=True)

    body_objs = []
    for entry in info["charts"]:
        ob = _build_chart_object(entry, DATA_ROOT / "data", mats_color[entry["mat"]], arm)
        body_objs.append((ob, entry["mat"]))

    # Mount the real textured RunnerHead06f with its exact 2K Cycles shader & smooth 1.45x fans!
    head_ob = load_head06f_textured()
    head_ob.name = "RunnerHead06f_Textured"
    fan_l, fan_r = _smooth_enlarge_head_fans(head_ob, skel, scale_factor=1.45)
    head_mats_orig = list(head_ob.data.materials)

    vg_h = head_ob.vertex_groups.new(name="head")
    vg_fl = head_ob.vertex_groups.new(name="fan_l")
    vg_fr = head_ob.vertex_groups.new(name="fan_r")
    all_v = set(range(len(head_ob.data.vertices)))
    vg_h.add(sorted(all_v - fan_l - fan_r), 1.0, "REPLACE")
    if fan_l:
        vg_fl.add(sorted(fan_l), 1.0, "REPLACE")
    if fan_r:
        vg_fr.add(sorted(fan_r), 1.0, "REPLACE")
    rigkit.bind(head_ob, arm)

    # Clay material for RunnerHead06f in clay shots
    head_clay_mat = mats_clay["Carapace"]

    def set_clay_mode(is_clay):
        for ob, mat_name in body_objs:
            ob.data.materials[0] = mats_clay[mat_name] if is_clay else mats_color[mat_name]
        for i in range(len(head_ob.data.materials)):
            head_ob.data.materials[i] = head_clay_mat if is_clay else head_mats_orig[i]

    # Exact 3/4 charging pose matching a1/vorlage.webp & 07b!
    vorlage_pose = {
        "z": 10.0,
        "pitch": 6.5,
        "chest_pitch": 2.5,
        "head_pitch": -7.5,
        "head_yaw": 10.0,
        "jaw": 14.0,
        "tusk": 4.0,
        "fan_lift": 12.0,
        "fan_sweep": 10.0,
        "vane_open": 7.0,
        "vane_drop": -2.0,
        "front_l": (36.0, -24.0, 0.0, 5.0),
        "front_r": (32.0, -22.0, 0.0, 4.0),
        "mid_l": (-22.0, -18.0, 4.0, -8.0),
        "mid_r": (-18.0, -10.0, 0.0, -4.0),
        "rear_l": (-24.0, -16.0, 26.0, -28.0),
        "rear_r": (-16.0, -10.0, 2.0, -8.0),
    }
    apply_pose(arm, skel, vorlage_pose)

    # 1. FULL 3/4 CHARGING POSE (Seitenlicht + Grau)
    scene.render.resolution_x, scene.render.resolution_y = 1296, 960
    set_cam((420.0, 435.0, 165.0), (-26.0, 6.0, 88.0), lens=50.0)
    p34_col = OUT_DIR / "high_34_col.png"
    p34_clay = OUT_DIR / "high_34_clay.png"
    set_clay_mode(False)
    shoot(p34_col)
    set_clay_mode(True)
    shoot(p34_clay)
    Image.open(p34_col).convert("RGB").save(DOCS_OUT / "laeufer-07-high-34-seitenlicht.webp", "WEBP", quality=92, method=6)
    Image.open(p34_clay).convert("RGB").save(DOCS_OUT / "laeufer-07-high-34-grau.webp", "WEBP", quality=92, method=6)

    # 2. 50 CM CLOSE-UP: FRONT LEG FRACTURED ARMOR EDGES OVER MUSCLES & SWAMP MUD
    scene.render.resolution_x, scene.render.resolution_y = 1080, 810
    set_cam((168.0, 168.0, 74.0), (88.0, 66.0, 34.0), lens=65.0)
    pleg_col = OUT_DIR / "high_leg_col.png"
    pleg_clay = OUT_DIR / "high_leg_clay.png"
    set_clay_mode(False)
    shoot(pleg_col)
    set_clay_mode(True)
    shoot(pleg_clay)
    side_by_side(
        pleg_col, pleg_clay,
        "Hochmodell 07 · Vorderbein 50 cm (Seitenlicht & Sumpf-Schlamm)",
        "Hochmodell 07 · Vorderbein 50 cm (Graubild · Bruchkanten & Muskeln)",
        DOCS_OUT / "laeufer-07-high-bein-50cm.webp",
    )

    # 3. 50 CM CLOSE-UP: SEAMLESS NECK COLLAR, SMOOTH 1.45x FAN SOCKET & BIGGER SCULPTED AMBER CORE
    set_cam((162.0, 152.0, 158.0), (14.0, 2.0, 92.0), lens=58.0)
    pneck_col = OUT_DIR / "high_neck_col.png"
    pneck_clay = OUT_DIR / "high_neck_clay.png"
    set_clay_mode(False)
    shoot(pneck_col)
    set_clay_mode(True)
    shoot(pneck_clay)
    side_by_side(
        pneck_col, pneck_clay,
        "Hochmodell 07 · Hals, Fühler & Bernsteinkern (Seitenlicht)",
        "Hochmodell 07 · Hals, Fühler & Bernsteinkern (Graubild ohne Textur)",
        DOCS_OUT / "laeufer-07-high-hals-bernstein-50cm.webp",
    )

    print("VIEW_HIGH07 DONE", flush=True)


if __name__ == "__main__":
    main()
