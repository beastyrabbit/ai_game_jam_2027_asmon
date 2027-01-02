"""Step 3: Export SM_Ovid_Game.fbx, write Unreal 5.9 Materials.json, and strictly verify via clean FBX re-import."""

import sys, zipfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from delivery import fbx
from audit_uv import measure, overlaps

ensure_dirs()
bpy.ops.wm.read_homefile(filepath=str(WORK_DIR / "low_and_high.blend"), load_ui=False)
sc = bpy.context.scene
sc.unit_settings.scale_length = 0.01

PARTS = ["Ovid_Skin_Low", "Ovid_Eyes_Low", "Ovid_Cornea_Low", "Ovid_Hair_Low", "Ovid_Garment_Low"]

# Normalize material names and ensure single active UVMap across all 5 parts before joining
for name in PARTS:
    ob = bpy.data.objects[name]
    me = ob.data
    if name == "Ovid_Garment_Low":
        if "Pattern" in me.uv_layers:
            me.uv_layers.remove(me.uv_layers["Pattern"])
        me.uv_layers["Atlas"].name = "UVMap"
    for a in list(me.color_attributes):
        me.color_attributes.remove(a)
    for i, mt in enumerate(me.materials):
        if not mt:
            continue
        clean_name = "M_Ovid_CalfLeather" if "Calf leather" in mt.name else mt.name
        new_m = bpy.data.materials.get("__CLEAN_" + clean_name)
        if not new_m:
            new_m = bpy.data.materials.new("__CLEAN_" + clean_name)
        me.materials[i] = new_m

# Strip prefix cleanly
for mt in list(bpy.data.materials):
    if not mt.name.startswith("__CLEAN_"):
        mt.name = "__OLD_" + mt.name
for mt in list(bpy.data.materials):
    if mt.name.startswith("__CLEAN_"):
        mt.name = mt.name[len("__CLEAN_"):]

# Deduplicate material slots on Ovid_Garment_Low (Circlet + Collar both map to M_Ovid_CalfLeather)
g_ob = bpy.data.objects["Ovid_Garment_Low"]
g_me = g_ob.data
uniq_mats = []
remap = {}
for i, mt in enumerate(g_me.materials):
    if mt not in uniq_mats:
        uniq_mats.append(mt)
    remap[i] = uniq_mats.index(mt)
old_ids = get(g_me.polygons, "material_index", 1, "i")
new_ids = np.array([remap[int(i)] for i in old_ids], "i")
g_me.materials.clear()
for mt in uniq_mats:
    g_me.materials.append(mt)
g_me.polygons.foreach_set("material_index", new_ids)
g_me.update()

# Join into single unified Unreal-ready mesh SM_Ovid_Game
bpy.ops.object.select_all(action="DESELECT")
for name in PARTS:
    bpy.data.objects[name].select_set(True)
bpy.context.view_layer.objects.active = bpy.data.objects["Ovid_Skin_Low"]
bpy.ops.object.join()
ob = bpy.context.object
ob.name = "SM_Ovid_Game"
me = ob.data
me.name = "SM_Ovid_Game"


def corners(target_ob):
    m = target_ob.data
    xyz, ix, ids = arrays(m)
    uv = get(m.uv_layers.active.data, "uv", 2)
    return np.column_stack([xyz[ix.ravel()], uv]), ids


expected, exp_ids = corners(ob)
exp_mats = [m.name for m in me.materials]

fbx_path = EXPORT_DIR / "SM_Ovid_Game.fbx"
fbx(str(fbx_path), [ob], {"MESH"})
raw_bytes = fbx_path.read_bytes()
assert not any(k in raw_bytes for k in (b".png", b".jpg", b".hdr", b".blend")), "Embedded path found in FBX!"

# Strict clean re-import verification
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length = 0.01
bpy.ops.import_scene.fbx(filepath=str(fbx_path))
(re_ob,) = bpy.context.selected_objects
assert re_ob.type == "MESH" and len(re_ob.data.uv_layers) == 1
actual, act_ids = corners(re_ob)
assert np.allclose(expected, actual, atol=1e-4, rtol=0), f"Max corner err={np.abs(expected - actual).max()}"
assert np.array_equal(exp_ids, act_ids), "Material ID mismatch after FBX reimport"
assert exp_mats == [m.name for m in re_ob.data.materials], "Material slot order changed"
assert actual[:, 3:].min() >= -1e-5 and actual[:, 3:].max() <= 1.0 + 1e-5

# Audit UV metrics per material slot & overlap within each map atlas group
info = measure(re_ob)
xyz_r, ix_r, ids_r = arrays(re_ob.data)
uv_r = get(re_ob.data.uv_layers.active.data, "uv", 2).reshape(-1, 3, 2).astype(float)
garment_mask = np.isin([exp_mats[i] for i in ids_r], [m for m in exp_mats if m not in ("M_Ovid_Skin", "M_Ovid_Eyes", "M_Ovid_Cornea", "M_Ovid_Hair")])
garm_overlap = int(overlaps(uv_r[garment_mask]).sum())
skin_overlap = int(overlaps(uv_r[ids_r == exp_mats.index("M_Ovid_Skin")]).sum())
eyes_overlap = int(overlaps(uv_r[ids_r == exp_mats.index("M_Ovid_Eyes")]).sum())
print(f"Reimported SM_Ovid_Game: tris={len(ix_r)}, dims_cm={[round(x,2) for x in re_ob.dimensions]}", flush=True)
print(f"Atlas overlaps: Skin={skin_overlap}, Eyes={eyes_overlap}, Garment={garm_overlap}", flush=True)
for k, v in info.items():
    print(f"  {k:20s}: tris={v['triangles']:6d} flat_xyz={v['flat_xyz']} flat_uv={v['flat_uv']} stretch_max={v['stretch_max']:.3f}", flush=True)

assert 120000 <= len(ix_r) <= 250000, f"Triangle count {len(ix_r)} outside hero budget 120k-250k"
assert skin_overlap == 0 and eyes_overlap == 0 and garm_overlap == 0
for k, v in info.items():
    if k != "M_Ovid_Hair":
        assert v["flat_xyz"] == 0 and v["flat_uv"] == 0, (k, v)
        assert v["stretch_max"] < 2.2, (k, v)

# Build Unreal 5.9 Materials.json manifest
DETAIL_MAP = {
    "M_Ovid_Pearl": ("shared/Silk.png", 8.35, 0.026, 0.24, 0.28, 0.46, 0.31, 0.0, 0.62, 0.15),
    "M_Ovid_Ink": ("shared/Silk.png", 6.90, 0.023, 0.22, 0.28, 0.46, 0.31, 0.0, 0.68, 0.26),
    "M_Ovid_Linen": ("shared/Linen.png", 6.40, 0.044, 0.16, 0.16, 0.72, 0.11, 0.0, 0.80, 0.13),
    "M_Ovid_CalfLeather": ("shared/Hide.png", 4.60, 0.012, 0.08, 0.0, 0.50, 0.0, 0.0, 0.56, 0.32),
    "M_Ovid_Hide": ("shared/Hide.png", 5.60, 0.038, 0.20, 0.0, 0.50, 0.0, 0.0, 0.52, 0.35),
    "M_Ovid_Braid": ("shared/Hide.png", 5.20, 0.030, 0.18, 0.04, 0.50, 0.0, 0.09, 0.55, 0.12),
    "M_Ovid_Gilt": ("shared/Brush.png", 6.90, 0.017, 0.14, 0.0, 0.50, 0.38, 0.95, 0.29, 0.30),
    "M_Ovid_OiledBrass": ("shared/Brush.png", 6.90, 0.017, 0.18, 0.0, 0.50, 0.38, 0.88, 0.34, 0.35),
    "M_Ovid_Steel": ("shared/Brush.png", 6.90, 0.016, 0.14, 0.0, 0.50, 0.38, 0.91, 0.31, 0.40),
    "M_Ovid_Couching": ("shared/Silk.png", 4.50, 0.018, 0.14, 0.32, 0.46, 0.58, 0.48, 0.46, 0.11),
    "M_Ovid_Niello": ("shared/Enamel.png", 4.90, 0.015, 0.09, 0.0, 0.50, 0.0, 0.51, 0.31, 0.18),
    "M_Ovid_Vermilion": ("shared/Enamel.png", 5.20, 0.010, 0.08, 0.0, 0.50, 0.0, 0.06, 0.42, 0.18),
}

slots_doc = {}
for idx, name in enumerate(exp_mats):
    if name == "M_Ovid_Skin":
        slots_doc[name] = {
            "index": idx,
            "domain": "SubsurfaceProfile",
            "two_sided": False,
            "resolution": 2048,
            "maps": {
                "Base": "Ovid_Skin_Base.png",
                "Normal": "Ovid_Skin_Normal.png",
                "ORM": "Ovid_Skin_ORM.png",
                "CT": "Ovid_Skin_CT.png",
            },
            "orm_channels": {"r": "ambient_occlusion", "g": "roughness", "b": "dual_lobe_coat_weight"},
            "subsurface_weight": 0.24,
            "subsurface_scale_cm": 0.070,
            "subsurface_radius": [1.0, 0.40, 0.21],
            "coat_roughness_oily": 0.17,
            "coat_roughness_matte": 0.34,
            "specular_ior_level": 0.50,
            "notes": "Full 2048x2048 dedicated exclusively to Head, Neck and Both Hands. No shared tile needed; pores, 55+ wrinkles, lip cracks & veins are baked directly.",
        }
    elif name == "M_Ovid_Eyes":
        slots_doc[name] = {
            "index": idx,
            "domain": "Opaque",
            "two_sided": False,
            "resolution": 1024,
            "maps": {"Base": "Ovid_Eyes_Base.png", "Normal": "Ovid_Eyes_Normal.png", "ORM": "Ovid_Eyes_ORM.png"},
            "orm_channels": {"r": "unused_1", "g": "roughness", "b": "specular_ior_level_not_pupil"},
            "subsurface_weight": 0.10,
            "subsurface_scale_cm": 0.05,
        }
    elif name == "M_Ovid_Cornea":
        slots_doc[name] = {
            "index": idx,
            "domain": "TranslucentGlass",
            "two_sided": False,
            "maps": {},
            "ior": 1.42,
            "roughness": 0.012,
            "casts_shadow": False,
            "notes": "Thin wet physiological spherical cornea dome (R=0.86 cm). Transparent on backfaces, Fresnel specular only.",
        }
    elif name == "M_Ovid_Hair":
        slots_doc[name] = {
            "index": idx,
            "domain": "OpaqueTwoSided",
            "two_sided": True,
            "maps": {"Base": "Ovid_Hair_Base.png"},
            "roughness_default": 0.40,
            "specular_ior_level": 0.35,
            "notes": "Tapered 3D ribbon cards for brows, lashes, close-cropped temples/nape and directional beard stubble.",
        }
    else:
        dtile, dcm, ddepth, dcon, sheen, srough, aniso, metal, rough, thick = DETAIL_MAP.get(
            name, ("shared/Silk.png", 6.5, 0.025, 0.20, 0.20, 0.50, 0.0, 0.0, 0.60, 0.20)
        )
        slots_doc[name] = {
            "index": idx,
            "domain": "Opaque",
            "two_sided": True,
            "resolution": 2048,
            "maps": {
                "Base": "Ovid_Garment_Base.png",
                "Normal": "Ovid_Garment_Normal.png",
                "ORM": "Ovid_Garment_ORM.png",
                "CT": "Ovid_Garment_CT.png",
            },
            "detail_tile": {"file": dtile, "repeat_cm": dcm, "bump_cm": ddepth, "albedo_contrast": dcon, "projection": "triplanar_object"},
            "sheen_weight": sheen,
            "sheen_roughness": srough,
            "anisotropy": aniso,
            "metallic_default": metal,
            "roughness_default": rough,
            "thickness_cm": thick,
        }

manifest = {
    "asset": "SM_Ovid_Game",
    "mesh": "SM_Ovid_Game.fbx",
    "axes": "cm, +X forward, +Z up",
    "uv_channel": 0,
    "triangles": len(ix_r),
    "dimensions_cm": [round(float(x), 2) for x in re_ob.dimensions],
    "textures": {
        "Base": {"space": "sRGB", "rgb": "base_color"},
        "Normal": {"space": "linear", "rgb": "tangent XYZ, +Y", "invert_green_in_Unreal": True},
        "ORM": {"space": "linear", "r": "ambient_occlusion", "g": "roughness", "b": "metallic_or_skin_coat"},
        "CT": {"space": "linear", "r": "curvature_neutral_0.5", "g": "thickness_cm_div_4", "b": "unused"},
        "SharedDetail": {"space": "linear", "size": 512, "channel": "grayscale_height"},
    },
    "slots": slots_doc,
}
dump_json(EXPORT_DIR / "Materials.json", manifest)

# Compute exact raw and Deflate-9 ZIP package size
files = sorted(p for p in EXPORT_DIR.rglob("*") if p.is_file() and p.name != "Checks.json")
raw_sizes = {str(p.relative_to(EXPORT_DIR)): p.stat().st_size for p in files}
zip_tmp = WORK_DIR / "ovid_game_pkg.zip"
with zipfile.ZipFile(zip_tmp, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for p in files:
        zf.write(p, str(p.relative_to(EXPORT_DIR)))
zip_bytes = zip_tmp.stat().st_size

checks = {
    "triangles": len(ix_r),
    "corners": len(actual),
    "dimensions_cm": [round(float(x), 2) for x in re_ob.dimensions],
    "max_reimport_error": float(np.abs(expected - actual).max()),
    "atlas_overlaps": {"Skin": skin_overlap, "Eyes": eyes_overlap, "Garment": garm_overlap},
    "raw_total_bytes": sum(raw_sizes.values()),
    "raw_total_mb": round(sum(raw_sizes.values()) / 1e6, 2),
    "deflate9_zip_bytes": zip_bytes,
    "deflate9_zip_mb": round(zip_bytes / 1e6, 2),
    "files": raw_sizes,
    "slots": info,
}
dump_json(EXPORT_DIR / "Checks.json", checks)
print(f"PACKAGE SIZE: raw={checks['raw_total_mb']} MB, deflate9_zip={checks['deflate9_zip_mb']} MB", flush=True)
print("Step 3 export & strict FBX verification PASSED!", flush=True)
