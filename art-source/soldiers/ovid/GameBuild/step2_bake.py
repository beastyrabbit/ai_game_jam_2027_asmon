"""Step 2: Bake full-res Head+Hands (2048), Eyes (1024), Garment+Gear (2048) maps + Shared 512 detail tiles."""

import sys, shutil
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
from textile import project, occlusion

ensure_dirs()
bpy.ops.wm.read_homefile(filepath=str(WORK_DIR / "low_and_high.blend"), load_ui=False)
sc = bpy.context.scene
sc.unit_settings.scale_length = 0.01
enable_metal()
sc.cycles.samples = 4
sc.cycles.use_denoising = False
sc.render.use_persistent_data = True


def lin_to_srgb(a):
    a = np.maximum(a, 0.0)
    return np.where(a <= 0.0031308, a * 12.92, 1.055 * np.power(a, 1.0 / 2.4) - 0.055)


def make_bake_image(name, size):
    img = bpy.data.images.new(name, size, size, alpha=True, float_buffer=True)
    img.colorspace_settings.name = "Non-Color"
    return img


def read_image(img, size):
    buf = np.empty((size, size, 4), "f")
    img.pixels.foreach_get(buf.ravel())
    return buf


def assign_bake_target(ob, img):
    for mat in ob.data.materials:
        if not mat:
            continue
        mat.use_nodes = True
        nt = mat.node_tree
        for n in list(nt.nodes):
            if n.name == "__BAKE_TARGET__":
                nt.nodes.remove(n)
        dest = nt.nodes.new("ShaderNodeTexImage")
        dest.name = "__BAKE_TARGET__"
        dest.image = img
        nt.nodes.active = dest


def wire_emit(mat, mode):
    """Return (out_node, orig_socket) after rewiring Material Output to Emission for Base or Finish."""
    nt = mat.node_tree
    out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL" and n.is_active_output)
    orig = out.inputs[0].links[0].from_socket
    bs = orig.node
    if bs.type != "BSDF_PRINCIPLED":
        # Walk back if needed
        bs = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
    assert bs is not None, f"No Principled BSDF in {mat.name}"
    emit = nt.nodes.new("ShaderNodeEmission")
    if mode == "Base":
        sock = bs.inputs["Base Color"]
        if sock.is_linked:
            nt.links.new(sock.links[0].from_socket, emit.inputs[0])
        else:
            emit.inputs[0].default_value = sock.default_value
    elif mode == "Finish":
        pack = nt.nodes.new("ShaderNodeCombineXYZ")
        # Channel 0: Roughness, Channel 1: Metallic (or Coat Weight for skin), Channel 2: Pointiness
        r_sock = bs.inputs["Roughness"]
        if r_sock.is_linked:
            nt.links.new(r_sock.links[0].from_socket, pack.inputs[0])
        else:
            pack.inputs[0].default_value = r_sock.default_value
        sec_key = "Coat Weight" if "Skin" in mat.name else ("Specular IOR Level" if "Eye" in mat.name else "Metallic")
        s_sock = bs.inputs[sec_key]
        if s_sock.is_linked:
            nt.links.new(s_sock.links[0].from_socket, pack.inputs[1])
        else:
            pack.inputs[1].default_value = s_sock.default_value
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        nt.links.new(geo.outputs["Pointiness"], pack.inputs[2])
        nt.links.new(pack.outputs[0], emit.inputs[0])
    nt.links.new(emit.outputs[0], out.inputs[0])
    return out, orig


def restore_surface(saved):
    for mat, (out, orig) in saved:
        mat.node_tree.links.new(orig, out.inputs[0])


def bake_hi_to_lo(hi_ob, lo_ob, size, prefix, cage_ext=0.35, max_ray=0.70, is_skin=False):
    print(f"=== Baking {prefix} ({size}x{size}) from {hi_ob.name} -> {lo_ob.name} ===", flush=True)
    # Hide unrelated objects during hi-to-lo bake so nothing occludes rays
    for o in sc.objects:
        o.hide_render = o not in (hi_ob, lo_ob)
        o.hide_viewport = o not in (hi_ob, lo_ob)
    bpy.ops.object.select_all(action="DESELECT")
    hi_ob.select_set(True)
    lo_ob.select_set(True)
    bpy.context.view_layer.objects.active = lo_ob

    img = make_bake_image(prefix + "_Bake", size)
    assign_bake_target(lo_ob, img)

    # 1. NORMAL (captures 660k geometry + procedural pores/wrinkles/lip cracks!)
    # Calibrate procedural Bump strength for 0.058 mm texel bake so micro-pores match 50 cm camera render (not 2.5x amplified)
    saved_bumps = []
    if is_skin:
        for m in hi_ob.data.materials:
            if m and m.use_nodes:
                for nd in m.node_tree.nodes:
                    if nd.type == "BUMP":
                        saved_bumps.append((nd, nd.inputs["Strength"].default_value))
                        nd.inputs["Strength"].default_value = 0.36
    bpy.ops.object.bake(
        type="NORMAL",
        use_selected_to_active=True,
        cage_extrusion=cage_ext,
        max_ray_distance=max_ray,
        normal_space="TANGENT",
        margin=8,
        margin_type="EXTEND",
        use_clear=True,
    )
    for nd, orig_s in saved_bumps:
        nd.inputs["Strength"].default_value = orig_s
    nor = read_image(img, size)[:, :, :3].copy()
    print(f"  {prefix} Normal mean={nor.mean((0,1)).round(3)}", flush=True)

    # 2. BASE COLOR
    saved = [(m, wire_emit(m, "Base")) for m in hi_ob.data.materials if m]
    bpy.ops.object.bake(
        type="EMIT",
        use_selected_to_active=True,
        cage_extrusion=cage_ext,
        max_ray_distance=max_ray,
        margin=8,
        margin_type="EXTEND",
        use_clear=True,
    )
    base = read_image(img, size)[:, :, :3].copy()
    restore_surface(saved)
    print(f"  {prefix} Base mean={base.mean((0,1)).round(3)} max={base.max((0,1)).round(3)}", flush=True)

    # 3. FINISH (Roughness, CoatWeight/Spec/Metallic, Pointiness)
    saved = [(m, wire_emit(m, "Finish")) for m in hi_ob.data.materials if m]
    bpy.ops.object.bake(
        type="EMIT",
        use_selected_to_active=True,
        cage_extrusion=cage_ext,
        max_ray_distance=max_ray,
        margin=8,
        margin_type="EXTEND",
        use_clear=True,
    )
    fin = read_image(img, size)[:, :, :3].copy()
    restore_surface(saved)
    print(f"  {prefix} Finish mean={fin.mean((0,1)).round(3)}", flush=True)

    bpy.data.images.remove(img)
    for o in sc.objects:
        o.hide_render = False
        o.hide_viewport = False

    # Compute raycast AO & inward Thickness for Skin (against whole low-poly figure for real collar/hat AO!)
    occ = np.ones((size, size), "f")
    thick = np.full((size, size), 1.7, "f")
    if is_skin:
        xyz, ix, _ = arrays(lo_ob.data)
        nrm = get(lo_ob.data.vertices, "normal", 3)
        # Build full scene BVH (Skin + Garment) so collar, circlet & fingers cast real AO onto skin!
        g_ob = bpy.data.objects["Ovid_Garment_Low"]
        gx, gi, _ = arrays(g_ob.data)
        all_v = np.vstack([xyz, gx])
        all_f = np.vstack([ix, gi + len(xyz)])
        scene_bvh = BVHTree.FromPolygons(all_v.tolist(), all_f.tolist(), all_triangles=True)
        skin_bvh = BVHTree.FromPolygons(xyz.tolist(), ix.tolist(), all_triangles=True)
        ao_v = occlusion(xyz[:, None, :], nrm[:, None, :], scene_bvh)[:, 0]
        th_v = np.array([skin_bvh.ray_cast(p - 0.015 * d, -d, 4.0)[3] or 1.8 for p, d in zip(xyz, nrm)], "f")
        print(f"  Skin AO mean={ao_v.mean():.3f}, Thickness mean={th_v.mean():.2f} cm", flush=True)
        uv = get(lo_ob.data.uv_layers["UVMap"].data, "uv", 2).reshape(-1, 3, 2).astype("d")
        vattr = np.column_stack([ao_v[ix.ravel()], th_v[ix.ravel()]]).reshape(-1, 3, 2)
        mask = np.zeros((size, size), bool)
        for (px, py), a in project(uv, vattr, size):
            if len(px):
                mask[py, px] = True
                occ[py, px] = a[:, 0]
                thick[py, px] = a[:, 1]
        for _ in range(8):
            border = mask.copy()
            for dx, dy in ((0, -1), (0, 1), (-1, 0), (1, 0)):
                py, px = np.nonzero(np.roll(mask, (dy, dx), (0, 1)) & ~border)
                sy, sx = py - dy, px - dx
                valid = (sy >= 0) & (sy < size) & (sx >= 0) & (sx < size)
                py, px, sy, sx = py[valid], px[valid], sy[valid], sx[valid]
                border[py, px] = True
                occ[py, px] = occ[sy, sx]
                thick[py, px] = thick[sy, sx]
            mask = border

    # Write PNGs
    write_png_rgb(EXPORT_DIR / f"{prefix}_Base.png", np.clip(lin_to_srgb(base) * 255.0 + 0.5, 0, 255).astype("uint8"))
    nor_n = 0.5 + 0.5 * unit(nor - 0.5)
    write_png_rgb(EXPORT_DIR / f"{prefix}_Normal.png", np.clip(nor_n * 255.0 + 0.5, 0, 255).astype("uint8"))
    orm = np.stack([occ, np.clip(fin[:, :, 0], 0, 1), np.clip(fin[:, :, 1], 0, 1)], 2)
    write_png_rgb(EXPORT_DIR / f"{prefix}_ORM.png", np.clip(orm * 255.0 + 0.5, 0, 255).astype("uint8"))
    if is_skin:
        ct = np.stack([np.clip(fin[:, :, 2], 0, 1), np.clip(thick / 4.0, 0, 1), np.zeros_like(occ)], 2)
        write_png_rgb(EXPORT_DIR / f"{prefix}_CT.png", np.clip(ct * 255.0 + 0.5, 0, 255).astype("uint8"))


# ---------------------------------------------------------------------------
# 1. BAKE SKIN (2048x2048 full resolution dedicated to Head, Neck & Both Hands!)
# ---------------------------------------------------------------------------
bake_hi_to_lo(
    bpy.data.objects["Anatomy_High"],
    bpy.data.objects["Ovid_Skin_Low"],
    size=2048,
    prefix="Ovid_Skin",
    cage_ext=0.35,
    max_ray=0.75,
    is_skin=True,
)

# ---------------------------------------------------------------------------
# 2. BAKE EYES (1024x1024 dedicated to Both Eyeballs)
# ---------------------------------------------------------------------------
# Fix TexCoord object reference on Eyes_High (world coords match head rest coords because me.transform was applied!)
eyes_hi = bpy.data.objects["Eyes_High"]
for m in eyes_hi.data.materials:
    if m and m.use_nodes:
        for nd in m.node_tree.nodes:
            if nd.type == "TEX_COORD":
                nd.object = None
bake_hi_to_lo(
    eyes_hi,
    bpy.data.objects["Ovid_Eyes_Low"],
    size=1024,
    prefix="Ovid_Eyes",
    cage_ext=0.15,
    max_ray=0.35,
    is_skin=False,
)

# ---------------------------------------------------------------------------
# 3. WRITE HAIR PALETTE (256x16 salt-and-pepper gradient strip)
# ---------------------------------------------------------------------------
shades = np.array([
    [0.008, 0.006, 0.005],
    [0.028, 0.020, 0.015],
    [0.080, 0.070, 0.058],
    [0.210, 0.190, 0.165],
    [0.390, 0.365, 0.335],
], "f")
pal = np.zeros((16, 256, 3), "f")
for i in range(5):
    x0 = int(round(i * 256 / 5))
    x1 = int(round((i + 1) * 256 / 5))
    pal[:, x0:x1] = shades[i]
write_png_rgb(EXPORT_DIR / "Ovid_Hair_Base.png", np.clip(lin_to_srgb(pal) * 255.0 + 0.5, 0, 255).astype("uint8"))
print("Wrote Ovid_Hair_Base.png (256x16)", flush=True)

# ---------------------------------------------------------------------------
# 4. BAKE GARMENT & EQUIPMENT (2048x2048) + HIGH-POLY STITCH PROJECTION + AO/THICKNESS
# ---------------------------------------------------------------------------
print("=== Baking Ovid_Garment (2048x2048) ===", flush=True)
garm = bpy.data.objects["Ovid_Garment_Low"]
gme = garm.data
size = 2048
for o in sc.objects:
    o.hide_render = o != garm
    o.hide_viewport = o != garm
bpy.ops.object.select_all(action="DESELECT")
garm.select_set(True)
bpy.context.view_layer.objects.active = garm

# Rewire Pattern UV & suppress sub-mm TEX_WAVE aliasing (micro-weave comes from shared 512 detail tiles!)
# Also calm Calf leather bump during garment bake so it doesn't bake chunky 4mm marbled hills
for mat in gme.materials:
    if not mat or not mat.use_nodes:
        continue
    nt = mat.node_tree
    uv_n = nt.nodes.new("ShaderNodeUVMap"); uv_n.uv_map = "Pattern"
    for nd in list(nt.nodes):
        if nd.type == "BUMP" and "Calf leather" in mat.name:
            nd.inputs["Strength"].default_value = 0.22
        if nd.type == "TEX_WAVE":
            for lnk in list(nd.outputs[0].links):
                dst = lnk.to_socket
                nt.links.remove(lnk)
                dst.default_value = (0.5, 0.5, 0.5, 1.0) if dst.type == "RGBA" else 0.5
        if nd.type == "TEX_COORD":
            for lnk in list(nd.outputs["UV"].links):
                nt.links.new(uv_n.outputs[0], lnk.to_socket)

img = make_bake_image("Garment_Bake", size)
assign_bake_target(garm, img)

bpy.ops.object.bake(type="NORMAL", margin=3, margin_type="EXTEND", use_clear=True, uv_layer="Atlas", normal_space="TANGENT")
g_nor = read_image(img, size)[:, :, :3].copy()

saved = [(m, wire_emit(m, "Base")) for m in gme.materials if m]
bpy.ops.object.bake(type="EMIT", margin=3, margin_type="EXTEND", use_clear=True, uv_layer="Atlas")
g_base = read_image(img, size)[:, :, :3].copy()
restore_surface(saved)

saved = [(m, wire_emit(m, "Finish")) for m in gme.materials if m]
bpy.ops.object.bake(type="EMIT", margin=3, margin_type="EXTEND", use_clear=True, uv_layer="Atlas")
g_fin = read_image(img, size)[:, :, :3].copy()
restore_surface(saved)
bpy.data.images.remove(img)
for o in sc.objects:
    o.hide_render = False
    o.hide_viewport = False

# Project high-poly stitch paths (Twist & Back stitch) + raycast AO & thickness onto Garment atlas!
xyz, ix, ids = arrays(gme)
nrm = get(gme.vertices, "normal", 3)
s_ob = bpy.data.objects["Ovid_Skin_Low"]
sx, si, _ = arrays(s_ob.data)
all_v = np.vstack([xyz, sx])
all_f = np.vstack([ix, si + len(xyz)])
scene_bvh = BVHTree.FromPolygons(all_v.tolist(), all_f.tolist(), all_triangles=True)
ao_v = occlusion(xyz[:, None, :], nrm[:, None, :], scene_bvh)[:, 0]
print(f"  Garment AO mean={ao_v.mean():.3f}", flush=True)

gme.calc_tangents(uvmap="Atlas")
uv = get(gme.uv_layers["Atlas"].data, "uv", 2).reshape(-1, 3, 2).astype("d")
tan = get(gme.loops, "tangent", 3)
cn = get(gme.corner_normals, "vector", 3)
bit = np.cross(cn, tan) * get(gme.loops, "bitangent_sign")[:, None]
attr = np.column_stack([xyz[ix.ravel()], tan, bit, cn, ao_v[ix.ravel()], np.repeat(ids, 3)])

names = [m.name if m else "M_Ovid_Pearl" for m in gme.materials]
thick_map = {"Pearl": 0.15, "Linen": 0.13, "Braid": 0.12, "Gilt": 0.30, "Couching": 0.11, "Niello": 0.18, "Vermilion": 0.18, "Ink": 0.26, "Hide": 0.35, "OiledBrass": 0.35, "Steel": 0.40}
thick_arr = np.array([0.32 if "Calf leather" in nm else thick_map.get(nm.split("_")[-1], 0.20) for nm in names], "f")
stitch_slot = np.array([any(k in nm for k in ("Pearl", "Linen", "Braid", "Ink", "Hide", "Calf leather")) for nm in names])

paths_file = WORK_DIR / "stitch_paths.npy"
kd = None
if paths_file.exists():
    paths = np.load(paths_file)
    kd = KDTree(len(paths))
    for j, row in enumerate(paths):
        kd.insert(row[:3], j)
    kd.balance()

occ_g = np.ones((size, size), "f")
gauge_g = np.full((size, size), 0.20, "f")
mask_g = np.zeros((size, size), bool)
ink_cols = np.array([[0.66, 0.377, 0.119], [0.77, 0.624, 0.462], [0.157, 0.068, 0.024]], "f")
sewn = 0
counts = np.zeros(len(names), int)

uv_det = np.abs(np.linalg.det(uv[:, 1:] - uv[:, :1]))
valid_tri = uv_det > 1e-11
if not valid_tri.all():
    print(f"  Skipping {(~valid_tri).sum()} degenerate UV triangles during stitch projection", flush=True)
for (px, py), a in project(uv[valid_tri], attr.reshape(-1, 3, 14)[valid_tri], size):
    if not len(px):
        continue
    pos = a[:, :3]
    T, B, N = map(unit, [a[:, 3:6], a[:, 6:9], a[:, 9:12]])
    m = np.rint(a[:, 13]).astype(int)
    counts += np.bincount(m, minlength=len(names))
    mask_g[py, px] = True
    occ_g[py, px] = a[:, 12]
    gauge_g[py, px] = thick_arr[m]
    if kd is not None:
        hit = np.flatnonzero(stitch_slot[m])
        if len(hit):
            pairs = [(i, r) for i in hit if (r := kd.find_range(pos[i], 0.44))]
            if pairs:
                hit = np.array([i for i, _ in pairs])
                j = np.array([min(r, key=lambda e: e[2])[1] for _, r in pairs])
                c0 = paths[j, :3]
                axis = unit(paths[np.minimum(len(paths) - 1, j + 1), :3] - paths[np.maximum(0, j - 1), :3])
                off = c0 - pos[hit]
                up = N[hit]
                side = unit(np.cross(up, axis))
                depth = (up * off).sum(1)
                lat = -(side * off).sum(1)
                rad = np.maximum(paths[j, 3], 0.145)
                alpha = np.clip((rad + 0.08 - abs(lat)) / 0.09, 0, 1) * np.clip((0.40 - abs(depth)) / 0.14, 0, 1)
                amt = (lat / np.maximum(rad, 0.065)).clip(-1, 1) * alpha
                qy, qx = py[hit], px[hit]
                mat_id = paths[j, 5].astype(int)
                sewn += int((alpha > 0.2).sum())
                g_base[qy, qx] = g_base[qy, qx] * (1 - alpha[:, None]) + ink_cols[mat_id] * alpha[:, None]
                for k, u_v in enumerate([T, B]):
                    g_nor[qy, qx, k] += 0.38 * amt * (u_v[hit] * side).sum(1)
                g_fin[qy, qx, 0] = g_fin[qy, qx, 0] * (1 - alpha) + 0.46 * alpha
                g_fin[qy, qx, 1] = g_fin[qy, qx, 1] * (1 - alpha) + 0.48 * alpha * (mat_id == 0)

print(f"  Garment projected stitch texels={sewn}, slot coverage={dict(zip(names, counts.tolist()))}", flush=True)
# Guarantee zero black/unbaked pixels on thin sub-pixel metal/gold wires (e.g. Circlet diagonal gold stripes!)
FALLBACK_MAT = {
    "M_Ovid_Gilt": ([0.82, 0.54, 0.16], 0.29, 0.95),
    "M_Ovid_Couching": ([0.64, 0.36, 0.11], 0.45, 0.52),
    "M_Ovid_OiledBrass": ([0.52, 0.34, 0.13], 0.34, 0.88),
    "M_Ovid_Steel": ([0.42, 0.44, 0.46], 0.31, 0.91),
    "M_Ovid_Niello": ([0.05, 0.06, 0.07], 0.31, 0.51),
    "M_Ovid_Braid": ([0.50, 0.31, 0.14], 0.55, 0.09),
    "M_Ovid_Vermilion": ([0.58, 0.05, 0.02], 0.42, 0.06),
    "M_Ovid_Ink": ([0.03, 0.045, 0.042], 0.68, 0.0),
    "M_Ovid_Hide": ([0.09, 0.042, 0.022], 0.54, 0.0),
    "M_Ovid_Pearl": ([0.55, 0.46, 0.34], 0.62, 0.0),
    "M_Ovid_Linen": ([0.45, 0.36, 0.25], 0.78, 0.0),
}
filled_subpx = 0
for mi, nm in enumerate(names):
    key = "M_Ovid_Hide" if "Calf leather" in nm else nm
    f_rgb, f_r, f_m = FALLBACK_MAT.get(key, ([0.4, 0.35, 0.28], 0.6, 0.0))
    sel_t = np.flatnonzero(ids == mi)
    if not len(sel_t):
        continue
    # Check both triangle corners and centers in pixel coordinates
    pts_uv = np.vstack([uv[sel_t].reshape(-1, 2), uv[sel_t].mean(1)])
    qx = np.clip((pts_uv[:, 0] * size).astype(int), 0, size - 1)
    qy = np.clip((pts_uv[:, 1] * size).astype(int), 0, size - 1)
    # Paint a 3x3 patch around any unbaked black pixel so bilinear filtering never samples black!
    dark = g_base[qy, qx].sum(1) < 0.004
    if dark.any():
        dqx, dqy = qx[dark], qy[dark]
        for oy in (-1, 0, 1):
            for ox in (-1, 0, 1):
                ny = np.clip(dqy + oy, 0, size - 1)
                nx = np.clip(dqx + ox, 0, size - 1)
                upd = g_base[ny, nx].sum(1) < 0.004
                if upd.any():
                    g_base[ny[upd], nx[upd]] = f_rgb
                    g_nor[ny[upd], nx[upd]] = [0.5, 0.5, 1.0]
                    g_fin[ny[upd], nx[upd], 0] = f_r
                    g_fin[ny[upd], nx[upd], 1] = f_m
                    filled_subpx += int(upd.sum())
print(f"  Filled {filled_subpx} unbaked sub-pixel garment texels with material fallbacks", flush=True)
for _ in range(6):
    border = mask_g.copy()
    for dx, dy in ((0, -1), (0, 1), (-1, 0), (1, 0)):
        py, px = np.nonzero(np.roll(mask_g, (dy, dx), (0, 1)) & ~border)
        sy, sx = py - dy, px - dx
        valid = (sy >= 0) & (sy < size) & (sx >= 0) & (sx < size)
        py, px, sy, sx = py[valid], px[valid], sy[valid], sx[valid]
        border[py, px] = True
        for buf in (occ_g, gauge_g):
            buf[py, px] = buf[sy, sx]
    mask_g = border

write_png_rgb(EXPORT_DIR / "Ovid_Garment_Base.png", np.clip(lin_to_srgb(g_base) * 255.0 + 0.5, 0, 255).astype("uint8"))
g_nor_n = 0.5 + 0.5 * unit(g_nor - 0.5)
write_png_rgb(EXPORT_DIR / "Ovid_Garment_Normal.png", np.clip(g_nor_n * 255.0 + 0.5, 0, 255).astype("uint8"))
g_orm = np.stack([occ_g, np.clip(g_fin[:, :, 0], 0, 1), np.clip(g_fin[:, :, 1], 0, 1)], 2)
write_png_rgb(EXPORT_DIR / "Ovid_Garment_ORM.png", np.clip(g_orm * 255.0 + 0.5, 0, 255).astype("uint8"))
g_ct = np.stack([np.clip(g_fin[:, :, 2], 0, 1), np.clip(gauge_g / 4.0, 0, 1), np.zeros_like(occ_g)], 2)
write_png_rgb(EXPORT_DIR / "Ovid_Garment_CT.png", np.clip(g_ct * 255.0 + 0.5, 0, 255).astype("uint8"))

# ---------------------------------------------------------------------------
# 5. SHARED 512x512 DETAIL TILES (reusing project-validated shared detail tiles)
# ---------------------------------------------------------------------------
ref_shared = LOCAL_STORE / "ovid-detail-259c523/shared"
for tile_name in ("Silk.png", "Linen.png", "Hide.png", "Brush.png", "Enamel.png"):
    src = ref_shared / tile_name
    assert src.exists(), f"Missing shared tile {src}"
    shutil.copy2(src, SHARED_DIR / tile_name)
print("Copied 5 shared 512x512 detail tiles to", SHARED_DIR, flush=True)
print("Step 2 bake COMPLETE!", flush=True)
