"""Step 3: Export modular FBXs (SM_Ovid_Vestments, SM_Ovid_Crown, SM_Ovid_Censer), verify strict re-import,
tangent error < 1e-4, 0 cross-mesh UV overlaps, and exact BC1/BC4/BC5 + mip-chain + compact-mesh Deflate-9 <= 8 MB."""

import sys, json, zipfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from delivery import fbx
from audit_uv import measure, overlaps

ensure_dirs()
bpy.ops.wm.read_homefile(filepath=str(WORK_DIR / "vestments_build.blend"), load_ui=False)
sc = bpy.context.scene
sc.unit_settings.scale_length = 0.01

MODS = ["SM_Ovid_Vestments", "SM_Ovid_Crown", "SM_Ovid_Censer"]

# Normalize material names and clean single UVMap across all 3 modular meshes
for nm in MODS:
    ob = bpy.data.objects[nm]
    me = ob.data
    if "Pattern" in me.uv_layers:
        me.uv_layers.remove(me.uv_layers["Pattern"])
    me.uv_layers["Atlas"].name = "UVMap"
    for a in list(me.color_attributes):
        me.color_attributes.remove(a)
    uniq_mats = []
    remap = {}
    for i, mt in enumerate(me.materials):
        if not mt:
            continue
        clean_name = "M_Ovid_CalfLeather" if "Calf leather" in mt.name else mt.name
        new_m = bpy.data.materials.get("__CLEAN_" + clean_name)
        if not new_m:
            new_m = bpy.data.materials.new("__CLEAN_" + clean_name)
        if new_m not in uniq_mats:
            uniq_mats.append(new_m)
        remap[i] = uniq_mats.index(new_m)
    old_ids = get(me.polygons, "material_index", 1, "i")
    new_ids = np.array([remap[int(i)] for i in old_ids], "i")
    me.materials.clear()
    for mt in uniq_mats:
        me.materials.append(mt)
    me.polygons.foreach_set("material_index", new_ids)
    me.update()

for mt in list(bpy.data.materials):
    if not mt.name.startswith("__CLEAN_"):
        mt.name = "__OLD_" + mt.name
for mt in list(bpy.data.materials):
    if mt.name.startswith("__CLEAN_"):
        mt.name = mt.name[len("__CLEAN_"):]


def corners(target_ob):
    m = target_ob.data
    xyz, ix, ids = arrays(m)
    uv = get(m.uv_layers.active.data, "uv", 2)
    return np.column_stack([xyz[ix.ravel()], uv]), ids


expected = {}
for nm in MODS:
    ob = bpy.data.objects[nm]
    c_arr, c_ids = corners(ob)
    expected[nm] = (c_arr, c_ids, [m.name for m in ob.data.materials])
    fbx_path = EXPORT_DIR / f"{nm}.fbx"
    fbx(str(fbx_path), [ob], {"MESH"})
    raw = fbx_path.read_bytes()
    for bad in (b".png", b".jpg", b".hdr", b".blend", b"/Users/"):
        assert bad not in raw, f"Embedded path {bad} found in {nm}.fbx!"

# Strict clean re-import verification of ALL 3 modular FBXs into ONE empty scene!
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length = 0.01

re_obs = []
all_uv = []
per_mesh_stats = {}
all_slot_names = []
max_reimport_err = 0.0
max_tangent_err = 0.0

for nm in MODS:
    fbx_path = EXPORT_DIR / f"{nm}.fbx"
    bpy.ops.import_scene.fbx(filepath=str(fbx_path))
    (re_ob,) = bpy.context.selected_objects
    assert re_ob.type == "MESH" and len(re_ob.data.uv_layers) == 1
    act, act_ids = corners(re_ob)
    exp, exp_ids, exp_mats = expected[nm]
    err = float(np.abs(exp - act).max())
    max_reimport_err = max(max_reimport_err, err)
    assert np.allclose(exp, act, atol=1e-4, rtol=0), f"{nm} reimport err={err}"
    assert np.array_equal(exp_ids, act_ids), f"{nm} mat ID mismatch"
    assert exp_mats == [m.name.split(".")[0] for m in re_ob.data.materials], f"{nm} mat order mismatch: {exp_mats} vs {[m.name for m in re_ob.data.materials]}"
    assert act[:, 3:].min() >= -1e-5 and act[:, 3:].max() <= 1.0 + 1e-5

    # MikkTSpace tangent orthogonality check (< 1e-4)
    re_ob.data.calc_tangents()
    tan = get(re_ob.data.loops, "tangent", 3)
    nrm = get(re_ob.data.loops, "normal", 3)
    t_err = float(np.abs((tan * nrm).sum(1)).max())
    max_tangent_err = max(max_tangent_err, t_err)
    assert t_err < 1e-4, f"{nm} tangent error {t_err} >= 1e-4"

    info_raw = measure(re_ob)
    info = {k.split(".")[0]: v for k, v in info_raw.items()}
    for k, v in info.items():
        assert v["flat_xyz"] == 0 and v["flat_uv"] == 0, (nm, k, v)
        assert v["stretch_max"] < 2.2, (nm, k, v)
        if k not in all_slot_names:
            all_slot_names.append(k)

    uv_r = get(re_ob.data.uv_layers.active.data, "uv", 2).reshape(-1, 3, 2).astype(float)
    all_uv.append(uv_r)
    re_obs.append(re_ob)
    per_mesh_stats[nm] = {
        "triangles": len(uv_r),
        "dimensions_cm": [round(float(x), 2) for x in re_ob.dimensions],
        "reimport_error": err,
        "tangent_ortho_error": round(t_err, 7),
        "fbx_bytes": fbx_path.stat().st_size,
        "slots": info,
    }
    print(f"Verified {nm:20s}: tris={len(uv_r):6d} tan_err={t_err:.2e} stretch_max={max(v['stretch_max'] for v in info.values()):.3f}", flush=True)

# Check ZERO UV overlaps across ALL 3 modular meshes combined on the shared atlas!
combined_uv = np.vstack(all_uv)
combined_overlap = int(overlaps(combined_uv).sum())
total_tris = len(combined_uv)
print(f"Combined 3-mesh shared atlas: total_tris={total_tris}, cross_mesh_uv_overlaps={combined_overlap}", flush=True)
assert combined_overlap == 0, f"Cross-mesh UV overlap found: {combined_overlap}"

# Build Unreal 5.9 Materials.json manifest (DirectX -Y normal, NO separate CT, 6 shared 512px detail tiles incl. Brocade.png!)
# (tile, repeat_cm, bump_cm, albedo_contrast, rough_delta, sheen, srough, aniso, metal, rough, constant_base_linear_or_None)
DETAIL_MAP = {
    "M_Ovid_Pearl":      ("shared/Brocade.png", 14.50, 0.026, 0.24, -0.18, 0.30, 0.44, 0.32, 0.0,  0.62, None),
    "M_Ovid_Ink":        ("shared/Brocade.png", 13.50, 0.018, 0.16, -0.14, 0.28, 0.46, 0.30, 0.0,  0.68, None),
    "M_Ovid_Linen":      ("shared/Linen.png",    6.40, 0.044, 0.16, -0.12, 0.16, 0.72, 0.11, 0.0,  0.80, None),
    "M_Ovid_CalfLeather":("shared/Hide.png",     4.60, 0.012, 0.08, -0.10, 0.0,  0.50, 0.0,  0.0,  0.56, None),
    "M_Ovid_Hide":       ("shared/Hide.png",     5.60, 0.036, 0.18, -0.12, 0.0,  0.50, 0.0,  0.0,  0.52, None),
    "M_Ovid_Braid":      ("shared/Hide.png",     5.20, 0.028, 0.16, -0.12, 0.04, 0.50, 0.0,  0.09, 0.55, None),
    # Dedicated constant-gold material slots so thin 3D gold circuit lines on crown & stole NEVER have baked ray-miss gaps!
    "M_Ovid_Gilt":       ("shared/Brush.png",    6.90, 0.016, 0.14, -0.10, 0.0,  0.50, 0.38, 0.95, 0.29, [0.78, 0.52, 0.17]),
    "M_Ovid_Couching":   ("shared/Silk.png",     4.50, 0.018, 0.14, -0.12, 0.32, 0.46, 0.58, 0.52, 0.42, [0.66, 0.40, 0.13]),
    "M_Ovid_OiledBrass": ("shared/Brush.png",    6.90, 0.017, 0.18, -0.12, 0.0,  0.50, 0.38, 0.88, 0.34, None),
    "M_Ovid_Steel":      ("shared/Brush.png",    6.90, 0.016, 0.14, -0.10, 0.0,  0.50, 0.38, 0.91, 0.31, None),
    "M_Ovid_Niello":     ("shared/Enamel.png",   4.90, 0.015, 0.09, -0.10, 0.0,  0.50, 0.0,  0.51, 0.31, None),
    "M_Ovid_Vermilion":  ("shared/Enamel.png",   5.20, 0.010, 0.08, -0.08, 0.0,  0.50, 0.0,  0.06, 0.42, None),
}

slots_doc = {}
for name in all_slot_names:
    dtile, dcm, ddepth, dcon, rdel, sheen, srough, aniso, metal, rough, const_base = DETAIL_MAP.get(
        name, ("shared/Silk.png", 6.5, 0.025, 0.20, -0.12, 0.20, 0.50, 0.0, 0.0, 0.60, None)
    )
    entry = {
        "domain": "Opaque",
        "two_sided": True,
        "use_baked_base": const_base is None,
        "maps": {
            "Base": "Ovid_Vestments_Base.png",
            "Normal": "Ovid_Vestments_Normal.png",
            "ORM": "Ovid_Vestments_ORM.png",
        },
        "detail_tile": {
            "file": dtile,
            "repeat_cm": dcm,
            "bump_cm": ddepth,
            "albedo_contrast": dcon,
            "roughness_delta": rdel,
            "projection": "triplanar_object",
        },
        "sheen_weight": sheen,
        "sheen_roughness": srough,
        "anisotropy": aniso,
        "metallic_default": metal,
        "roughness_default": rough,
    }
    if const_base is not None:
        entry["base_color_linear"] = const_base
        entry["maps"] = {"ORM": "Ovid_Vestments_ORM.png"}
    slots_doc[name] = entry

manifest = {
    "asset": "Ovid_Vestments_Kit",
    "meshes": ["SM_Ovid_Vestments.fbx", "SM_Ovid_Crown.fbx", "SM_Ovid_Censer.fbx"],
    "interfaces": "Interfaces.json",
    "axes": "cm, +X forward, +Y character-left, +Z up",
    "uv_channel": 0,
    "triangles_total": total_tris,
    "textures": {
        "Base": {"file": "Ovid_Vestments_Base.png", "size": 2048, "space": "sRGB", "bc_format": "BC1"},
        "Normal": {
            "file": "Ovid_Vestments_Normal.png",
            "size": 1024,
            "space": "linear",
            "convention": "DirectX tangent XYZ, -Y (MikkTSpace)",
            "invert_green_in_Unreal": False,
            "bc_format": "BC5",
        },
        "ORM": {"file": "Ovid_Vestments_ORM.png", "size": 1024, "space": "linear", "channels": "R=AO, G=Roughness, B=Metallic", "bc_format": "BC1"},
        "SharedDetail": {"size": 512, "space": "linear", "channel": "grayscale_height", "bc_format": "BC4", "shared_across_characters": True},
    },
    "slots": slots_doc,
}
dump_json(EXPORT_DIR / "Materials.json", manifest)

# Compute REAL BC1 / BC4 / BC5 + Full Mip-Chain + Compact Mesh Buffer Deflate-9 Size!
def load_u8(path):
    im = bpy.data.images.load(str(path), check_existing=False)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.empty((h, w, 4), "f")
    im.pixels.foreach_get(a.ravel())
    bpy.data.images.remove(im)
    return np.clip(np.rint(a[:, :, :3] * 255.0), 0, 255).astype("uint8")

mesh_raw, mesh_comp = estimate_compact_mesh_deflate9(re_obs)
bc_maps = {}
for label, path, fmt in [
    ("Ovid_Vestments_Base_2048", EXPORT_DIR / "Ovid_Vestments_Base.png", "BC1"),
    ("Ovid_Vestments_Normal_1024", EXPORT_DIR / "Ovid_Vestments_Normal.png", "BC5"),
    ("Ovid_Vestments_ORM_1024", EXPORT_DIR / "Ovid_Vestments_ORM.png", "BC1"),
    ("bench_Base_1024", WORK_DIR / "bench_Base_1024.png", "BC1"),
    ("bench_Normal_2048", WORK_DIR / "bench_Normal_2048.png", "BC5"),
    ("bench_ORM_2048", WORK_DIR / "bench_ORM_2048.png", "BC1"),
]:
    r_b, c_b = estimate_bc_mips_deflate9(load_u8(path), fmt)
    bc_maps[label] = {"format": fmt, "mips_raw_bytes": r_b, "mips_deflate9_bytes": c_b, "mips_deflate9_mb": round(c_b / 1e6, 3)}

shared_bc = {}
shared_comp_total = 0
for tile_name in ("Brocade.png", "Silk.png", "Linen.png", "Hide.png", "Brush.png", "Enamel.png"):
    r_b, c_b = estimate_bc_mips_deflate9(load_u8(SHARED_DIR / tile_name), "BC4")
    shared_bc[tile_name] = {"format": "BC4", "mips_raw_bytes": r_b, "mips_deflate9_bytes": c_b, "mips_deflate9_mb": round(c_b / 1e6, 3)}
    shared_comp_total += c_b

ovid_own_bc_bytes = (
    mesh_comp
    + bc_maps["Ovid_Vestments_Base_2048"]["mips_deflate9_bytes"]
    + bc_maps["Ovid_Vestments_Normal_1024"]["mips_deflate9_bytes"]
    + bc_maps["Ovid_Vestments_ORM_1024"]["mips_deflate9_bytes"]
)
ovid_with_shared_bc_bytes = ovid_own_bc_bytes + shared_comp_total
alt_1024_all_bytes = (
    mesh_comp
    + bc_maps["bench_Base_1024"]["mips_deflate9_bytes"]
    + bc_maps["Ovid_Vestments_Normal_1024"]["mips_deflate9_bytes"]
    + bc_maps["Ovid_Vestments_ORM_1024"]["mips_deflate9_bytes"]
    + shared_comp_total
)
alt_2048_all_bytes = (
    mesh_comp
    + bc_maps["Ovid_Vestments_Base_2048"]["mips_deflate9_bytes"]
    + bc_maps["bench_Normal_2048"]["mips_deflate9_bytes"]
    + bc_maps["bench_ORM_2048"]["mips_deflate9_bytes"]
    + shared_comp_total
)

# Also compute raw repo file sizes & Deflate-9 ZIP of raw source export
files = sorted(p for p in EXPORT_DIR.rglob("*") if p.is_file() and p.name != "Checks.json")
raw_sizes = {str(p.relative_to(EXPORT_DIR)): p.stat().st_size for p in files}
zip_tmp = WORK_DIR / "ovid_vestments_raw.zip"
with zipfile.ZipFile(zip_tmp, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for p in files:
        zf.write(p, str(p.relative_to(EXPORT_DIR)))
raw_zip_bytes = zip_tmp.stat().st_size

dev_mm = json.loads((WORK_DIR / "deviation_mm.json").read_text())

checks = {
    "triangles_total": total_tris,
    "cross_mesh_uv_overlaps": combined_overlap,
    "max_reimport_error": max_reimport_err,
    "max_tangent_ortho_error": round(max_tangent_err, 7),
    "surface_deviation_mm": dev_mm,
    "unreal_packed_estimate_bc_mips_deflate9": {
        "budget_cap_mb": 8.0,
        "compact_mesh_raw_bytes": mesh_raw,
        "compact_mesh_deflate9_bytes": mesh_comp,
        "compact_mesh_deflate9_mb": round(mesh_comp / 1e6, 3),
        "ovid_unique_maps_plus_mesh_mb": round(ovid_own_bc_bytes / 1e6, 2),
        "ovid_total_including_all_shared_tiles_mb": round(ovid_with_shared_bc_bytes / 1e6, 2),
        "shared_6x512_bc4_total_mb": round(shared_comp_total / 1e6, 2),
        "variants_including_mesh_and_shared_tiles_mb": {
            "1024_all_bc": round(alt_1024_all_bytes / 1e6, 2),
            "chosen_2048_base_1024_normal_orm_bc": round(ovid_with_shared_bc_bytes / 1e6, 2),
            "2048_all_bc": round(alt_2048_all_bytes / 1e6, 2),
        },
        "maps": bc_maps,
        "shared_tiles": shared_bc,
    },
    "raw_export_source": {
        "raw_total_bytes": sum(raw_sizes.values()),
        "raw_total_mb": round(sum(raw_sizes.values()) / 1e6, 2),
        "deflate9_zip_mb": round(raw_zip_bytes / 1e6, 2),
        "files": raw_sizes,
    },
    "meshes": per_mesh_stats,
}
dump_json(EXPORT_DIR / "Checks.json", checks)

est = checks["unreal_packed_estimate_bc_mips_deflate9"]
print(f"=== UNREAL BC+MIPS+COMPACT MESH (DEFLATE-9) ===", flush=True)
print(f"  Compact Mesh ({total_tris} tris): {est['compact_mesh_deflate9_mb']:.3f} MB", flush=True)
print(f"  Ovid unique (mesh + 2048 Base + 1024 Normal + 1024 ORM): {est['ovid_unique_maps_plus_mesh_mb']:.2f} MB", flush=True)
print(f"  Ovid TOTAL incl. all 6 shared 512px tiles (incl. Brocade): {est['ovid_total_including_all_shared_tiles_mb']:.2f} MB (cap <= 8.0 MB)", flush=True)
print(f"  Variants incl. shared: 1024_all={est['variants_including_mesh_and_shared_tiles_mb']['1024_all_bc']} MB | chosen={est['variants_including_mesh_and_shared_tiles_mb']['chosen_2048_base_1024_normal_orm_bc']} MB | 2048_all={est['variants_including_mesh_and_shared_tiles_mb']['2048_all_bc']} MB", flush=True)
print(f"  Raw source FBX+PNG total: {checks['raw_export_source']['raw_total_mb']} MB (raw zip {checks['raw_export_source']['deflate9_zip_mb']} MB)", flush=True)
assert est["ovid_total_including_all_shared_tiles_mb"] <= 8.0, "Exceeded 8.0 MB BC+Mips cap!"
print("Step 3 Vestments export & strict verification PASSED!", flush=True)
