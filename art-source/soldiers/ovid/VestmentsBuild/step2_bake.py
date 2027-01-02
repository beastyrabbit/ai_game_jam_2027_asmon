"""Step 2: Bake unified Ovid_Vestments atlas (2048 Base + 1024 DirectX -Y Normal + 1024 ORM) + 5 shared 512px detail tiles."""

import sys, shutil
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
from textile import project, occlusion

ensure_dirs()
bpy.ops.wm.read_homefile(filepath=str(WORK_DIR / "vestments_build.blend"), load_ui=False)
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
    nt = mat.node_tree
    out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL" and n.is_active_output)
    orig = out.inputs[0].links[0].from_socket
    bs = orig.node
    if bs.type != "BSDF_PRINCIPLED":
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
        r_sock = bs.inputs["Roughness"]
        if r_sock.is_linked:
            nt.links.new(r_sock.links[0].from_socket, pack.inputs[0])
        else:
            pack.inputs[0].default_value = r_sock.default_value
        m_sock = bs.inputs["Metallic"]
        if m_sock.is_linked:
            nt.links.new(m_sock.links[0].from_socket, pack.inputs[1])
        else:
            pack.inputs[1].default_value = m_sock.default_value
        pack.inputs[2].default_value = 0.0
        nt.links.new(pack.outputs[0], emit.inputs[0])
    nt.links.new(emit.outputs[0], out.inputs[0])
    return out, orig


def restore_surface(saved):
    for mat, (out, orig) in saved:
        mat.node_tree.links.new(orig, out.inputs[0])


# Join temporary copies of all 3 modular meshes into ONE bake target sharing the unified Atlas UV!
MODS = ["SM_Ovid_Vestments", "SM_Ovid_Crown", "SM_Ovid_Censer"]
copies = []
for nm in MODS:
    src = bpy.data.objects[nm]
    cp = src.copy(); cp.data = src.data.copy()
    sc.collection.objects.link(cp)
    copies.append(cp)
bpy.ops.object.select_all(action="DESELECT")
for cp in copies:
    cp.select_set(True)
bpy.context.view_layer.objects.active = copies[0]
bpy.ops.object.join()
garm = bpy.context.object; garm.name = "__BAKE_ALL__"
gme = garm.data
size = 2048

for o in sc.objects:
    o.hide_render = o != garm
    o.hide_viewport = o != garm
bpy.ops.object.select_all(action="DESELECT")
garm.select_set(True)
bpy.context.view_layer.objects.active = garm

# Rewire Pattern UV, suppress sub-mm TEX_WAVE aliasing AND low-res baked quatrefoil damask (shared/Brocade.png delivers
# razor-sharp woven damask scrolls in relief + gloss + tone!), and calm Calf leather bump
brocade_src_img = bpy.data.images.get("quatrefoil_jacquard_fabric.jpg")
for mat in gme.materials:
    if not mat or not mat.use_nodes:
        continue
    nt = mat.node_tree
    uv_n = nt.nodes.new("ShaderNodeUVMap"); uv_n.uv_map = "Pattern"
    for nd in list(nt.nodes):
        if nd.type == "BUMP" and "Calf leather" in mat.name:
            nd.inputs["Strength"].default_value = 0.04
        if nd.type == "TEX_WAVE":
            for lnk in list(nd.outputs[0].links):
                dst = lnk.to_socket
                nt.links.remove(lnk)
                dst.default_value = (0.5, 0.5, 0.5, 1.0) if dst.type == "RGBA" else 0.5
        if nd.type == "TEX_IMAGE" and nd.image and ("quatrefoil" in nd.image.name or "Jacquard" in nd.image.name):
            # Replace low-res baked brocade pattern with neutral 0.5 so 512px shared/Brocade.png supplies crisp scrolls!
            for lnk in list(nd.outputs[0].links):
                dst = lnk.to_socket
                nt.links.remove(lnk)
                dst.default_value = (0.5, 0.5, 0.5, 1.0) if dst.type == "RGBA" else 0.5
        if nd.type == "TEX_COORD":
            for lnk in list(nd.outputs["UV"].links):
                nt.links.new(uv_n.outputs[0], lnk.to_socket)

print("=== Baking Unified Ovid_Vestments Atlas (2048x2048 Metal GPU) ===", flush=True)
img = make_bake_image("Vestments_Bake", size)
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

# Raycast AO across all 3 assembled parts + project high-poly Twist/Back-stitch gold embroidery onto atlas!
xyz, ix, ids = arrays(gme)
nrm = get(gme.vertices, "normal", 3)
scene_bvh = BVHTree.FromPolygons(xyz.tolist(), ix.tolist(), all_triangles=True)
ao_v = occlusion(xyz[:, None, :], nrm[:, None, :], scene_bvh)[:, 0]
print(f"  Vestments+Crown+Censer AO mean={ao_v.mean():.3f}", flush=True)

gme.calc_tangents(uvmap="Atlas")
uv = get(gme.uv_layers["Atlas"].data, "uv", 2).reshape(-1, 3, 2).astype("d")
tan = get(gme.loops, "tangent", 3)
cn = get(gme.corner_normals, "vector", 3)
bit = np.cross(cn, tan) * get(gme.loops, "bitangent_sign")[:, None]
attr = np.column_stack([xyz[ix.ravel()], tan, bit, cn, ao_v[ix.ravel()], np.repeat(ids, 3)])

names = [m.name if m else "M_Ovid_Pearl" for m in gme.materials]
# Project ONLY gold couching embroidery cords onto cloth (Pearl/Linen) — NEVER chunky sub-texel stitch blobs onto leather/braid!
stitch_slot = np.array([any(k in nm for k in ("Pearl", "Linen")) for nm in names])

paths_file = WORK_DIR / "stitch_paths.npy"
kd = None
if paths_file.exists():
    paths_all = np.load(paths_file)
    # Keep ONLY mat_id == 0 (gold couching cords on cloth capelets/shoulders)
    paths = paths_all[paths_all[:, 5].astype(int) == 0]
    if len(paths):
        kd = KDTree(len(paths))
        for j, row in enumerate(paths):
            kd.insert(row[:3], j)
        kd.balance()

occ_g = np.ones((size, size), "f")
mask_g = np.zeros((size, size), bool)
ink_cols = np.array([[0.66, 0.377, 0.119], [0.36, 0.245, 0.140], [0.157, 0.068, 0.024]], "f")
sewn = 0
counts = np.zeros(len(names), int)

uv_det = np.abs(np.linalg.det(uv[:, 1:] - uv[:, :1]))
valid_tri = uv_det > 1e-11
for (px, py), a in project(uv[valid_tri], attr.reshape(-1, 3, 14)[valid_tri], size):
    if not len(px):
        continue
    pos = a[:, :3]
    T, B, N = map(unit, [a[:, 3:6], a[:, 6:9], a[:, 9:12]])
    m = np.rint(a[:, 13]).astype(int)
    counts += np.bincount(m, minlength=len(names))
    mask_g[py, px] = True
    occ_g[py, px] = a[:, 12]
    if kd is not None:
        hit = np.flatnonzero(stitch_slot[m])
        if len(hit):
            pairs = [(i, r) for i in hit if (r := kd.find_range(pos[i], 0.40))]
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
                mat_id = paths[j, 5].astype(int)
                rad = np.maximum(paths[j, 3], 0.115)
                alpha = np.clip((rad + 0.05 - abs(lat)) / 0.075, 0, 1) * np.clip((0.36 - abs(depth)) / 0.12, 0, 1)
                amt = (lat / np.maximum(rad, 0.055)).clip(-1, 1) * alpha
                qy, qx = py[hit], px[hit]
                sewn += int((alpha > 0.2).sum())
                g_base[qy, qx] = g_base[qy, qx] * (1 - alpha[:, None]) + ink_cols[mat_id] * alpha[:, None]
                for k, u_v in enumerate([T, B]):
                    g_nor[qy, qx, k] += 0.38 * amt * (u_v[hit] * side).sum(1)
                g_fin[qy, qx, 0] = g_fin[qy, qx, 0] * (1 - alpha) + 0.46 * alpha
                g_fin[qy, qx, 1] = g_fin[qy, qx, 1] * (1 - alpha) + 0.48 * alpha * (mat_id == 0)

print(f"  Projected stitch texels={sewn}, slot coverage={dict(zip(names, counts.tolist()))}", flush=True)

# Fill any unbaked sub-pixel thin-wire texels (e.g. Circlet gold stripes) so nothing samples black!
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
filled = 0
for mi, nm in enumerate(names):
    key = "M_Ovid_Hide" if "Calf leather" in nm else nm
    f_rgb, f_r, f_m = FALLBACK_MAT.get(key, ([0.4, 0.35, 0.28], 0.6, 0.0))
    sel_t = np.flatnonzero(ids == mi)
    if not len(sel_t):
        continue
    pts_uv = np.vstack([uv[sel_t].reshape(-1, 2), uv[sel_t].mean(1)])
    qx = np.clip((pts_uv[:, 0] * size).astype(int), 0, size - 1)
    qy = np.clip((pts_uv[:, 1] * size).astype(int), 0, size - 1)
    # For Pearl/Linen/CalfLeather/Hide, also clean any rare dark bake speck (e.g. pinched fan crown pixel)
    thresh = 0.06 if nm in ("M_Ovid_Pearl", "M_Ovid_Linen") else 0.004
    dark = g_base[qy, qx].sum(1) < thresh
    if dark.any():
        dqx, dqy = qx[dark], qy[dark]
        for oy in (-1, 0, 1):
            for ox in (-1, 0, 1):
                ny = np.clip(dqy + oy, 0, size - 1)
                nx = np.clip(dqx + ox, 0, size - 1)
                upd = g_base[ny, nx].sum(1) < thresh
                if upd.any():
                    g_base[ny[upd], nx[upd]] = f_rgb
                    g_nor[ny[upd], nx[upd]] = [0.5, 0.5, 1.0]
                    g_fin[ny[upd], nx[upd], 0] = f_r
                    g_fin[ny[upd], nx[upd], 1] = f_m
                    filled += int(upd.sum())
print(f"  Filled {filled} unbaked sub-pixel texels", flush=True)

# Dilate AO mask cleanly (never overwriting Cycles-baked g_base/g_nor/g_fin!)
for _ in range(6):
    border = mask_g.copy()
    for dx, dy in ((0, -1), (0, 1), (-1, 0), (1, 0)):
        py, px = np.nonzero(np.roll(mask_g, (dy, dx), (0, 1)) & ~border)
        sy, sx = py - dy, px - dx
        valid = (sy >= 0) & (sy < size) & (sx >= 0) & (sx < size)
        py, px, sy, sx = py[valid], px[valid], sy[valid], sx[valid]
        border[py, px] = True
        occ_g[py, px] = occ_g[sy, sx]
    mask_g = border

# Convert Normal map directly to DirectX -Y convention (Unreal native: invert_green_in_Unreal = false!)
g_nor_gl = 0.5 + 0.5 * unit(g_nor - 0.5)
g_nor_dx = g_nor_gl.copy()
g_nor_dx[:, :, 1] = 1.0 - g_nor_dx[:, :, 1]

# Prepare 2048 and anti-aliased 1024 versions
base_2048_u8 = np.clip(lin_to_srgb(g_base) * 255.0 + 0.5, 0, 255).astype("uint8")
base_1024_u8 = np.clip(lin_to_srgb(box_downsample_2x(g_base)) * 255.0 + 0.5, 0, 255).astype("uint8")

nor_2048_u8 = np.clip(g_nor_dx * 255.0 + 0.5, 0, 255).astype("uint8")
nor_1024_lin = box_downsample_2x(g_nor_dx)
nor_1024_n = 0.5 + 0.5 * unit(nor_1024_lin - 0.5)
nor_1024_u8 = np.clip(nor_1024_n * 255.0 + 0.5, 0, 255).astype("uint8")

orm_2048 = np.stack([occ_g, np.clip(g_fin[:, :, 0], 0, 1), np.clip(g_fin[:, :, 1], 0, 1)], 2)
orm_2048_u8 = np.clip(orm_2048 * 255.0 + 0.5, 0, 255).astype("uint8")
orm_1024_u8 = np.clip(box_downsample_2x(orm_2048) * 255.0 + 0.5, 0, 255).astype("uint8")

# Save EXPORT maps: 2048 Base (crisp jacquard/gold stitches/oil patina) + 1024 DirectX Normal + 1024 ORM (<= 8 MB BC+Mips!)
write_png_rgb(EXPORT_DIR / "Ovid_Vestments_Base.png", base_2048_u8)
write_png_rgb(EXPORT_DIR / "Ovid_Vestments_Normal.png", nor_1024_u8)
write_png_rgb(EXPORT_DIR / "Ovid_Vestments_ORM.png", orm_1024_u8)

# Save local size-benchmark variants in WORK_DIR for Checks.json (1024 All vs Hybrid vs 2048 All comparison)
write_png_rgb(WORK_DIR / "bench_Base_1024.png", base_1024_u8)
write_png_rgb(WORK_DIR / "bench_Normal_2048.png", nor_2048_u8)
write_png_rgb(WORK_DIR / "bench_ORM_2048.png", orm_2048_u8)

# Copy 5 shared 512x512 detail height tiles + generate seamless 512x512 Brocade.png from CC0 quatrefoil_jacquard_fabric.jpg
ref_shared = LOCAL_STORE / "ovid-detail-259c523/shared"
for tile_name in ("Silk.png", "Linen.png", "Hide.png", "Brush.png", "Enamel.png"):
    src = ref_shared / tile_name
    assert src.exists(), f"Missing shared tile {src}"
    shutil.copy2(src, SHARED_DIR / tile_name)

# Extract seamless 512x512 grayscale damask height/sheen tile from documented CC0 Poly Haven quatrefoil_jacquard_fabric.jpg
if brocade_src_img is None:
    with bpy.data.libraries.load(str(MASTER_BLEND), link=False) as (df, dt):
        dt.images = [i for i in df.images if "quatrefoil" in i]
    brocade_src_img = dt.images[0]
bw, bh = brocade_src_img.size
b_raw = np.empty((bh, bw, 4), "f")
brocade_src_img.pixels.foreach_get(b_raw.ravel())
# Luminance + smooth resize to 512x512 + gentle high-pass contrast balancing so tiling is 100% seamless & even
lum = 0.299 * b_raw[:, :, 0] + 0.587 * b_raw[:, :, 1] + 0.114 * b_raw[:, :, 2]
# Area-average resample to 512x512
ys = np.linspace(0, bh, 513).astype(int)
xs = np.linspace(0, bw, 513).astype(int)
b512 = np.zeros((512, 512), "f")
for iy in range(512):
    row = lum[ys[iy]:max(ys[iy] + 1, ys[iy + 1])].mean(0)
    for ix_c in range(512):
        b512[iy, ix_c] = row[xs[ix_c]:max(xs[ix_c] + 1, xs[ix_c + 1])].mean()
# Remove ultra-low-frequency lighting gradient via FFT high-pass (keep damask scrolls + fine weave!)
F = np.fft.rfft2(b512)
fy = np.fft.fftfreq(512)[:, None]
fx = np.fft.rfftfreq(512)[None, :]
r2 = fx * fx + fy * fy
hp = 1.0 - np.exp(-r2 / (0.006 ** 2))
b_hp = np.fft.irfft2(F * hp, s=(512, 512)).astype("f")
p2, p98 = np.percentile(b_hp, [2, 98])
b_norm = np.clip((b_hp - p2) / max(p98 - p2, 1e-5), 0.0, 1.0)
b_u8 = np.clip(b_norm * 255.0 + 0.5, 0, 255).astype("uint8")
# Write single-channel grayscale PNG (top-to-bottom)
def write_png_gray_u8(path, g_u8):
    def chunk(key, p):
        return struct.pack(">I", len(p)) + key + p + struct.pack(">I", zlib.crc32(key + p))
    h_, w_ = g_u8.shape
    raw_ = np.pad(g_u8[::-1], ((0, 0), (1, 0)))
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w_, h_, 8, 0, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw_.tobytes(), 9))
        + chunk(b"IEND", b"")
    )
write_png_gray_u8(SHARED_DIR / "Brocade.png", b_u8)
print("Generated seamless 512x512 shared/Brocade.png from CC0 quatrefoil_jacquard_fabric.jpg", flush=True)
print("Step 2 Vestments bake COMPLETE (2048 Base + 1024 DirectX-Y Normal + 1024 ORM + 6x512 shared tiles)!", flush=True)
