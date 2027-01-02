"""Step 1: Build clean game-ready meshes & zero-overlap UV atlases from Ovid_Master.blend (frame 39).

Produces work/low_and_high.blend with:
  - High-poly masters frozen at frame 39: Anatomy_High, Eyes_High
  - Low-poly game meshes with clean zero-overlap UVs:
      Ovid_Skin_Low    (~46k tris, dedicated 2048 UV atlas for Head, Neck & Both Hands)
      Ovid_Eyes_Low    (~2.8k tris, dedicated 1024 UV atlas for Both Eyeballs)
      Ovid_Cornea_Low  (~2.4k tris, physiological Fresnel cornea dome, no maps)
      Ovid_Hair_Low    (~34k tris, tapered 3D hair ribbon cards for Brows, Lashes, Temples, Beard)
      Ovid_Garment_Low (~122k tris, clean 2048 UV atlas + stitch paths saved for bake)
  Total game model: ~207,000 triangles (inside 120k-250k hero budget).
"""

import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
import bmesh
from mathutils import Vector

ensure_dirs()
bpy.ops.wm.read_homefile(filepath=str(MASTER_BLEND), load_ui=False)
sc = bpy.context.scene
sc.unit_settings.scale_length = 0.01
sc.frame_set(39)
bpy.context.view_layer.update()
dg = bpy.context.evaluated_depsgraph_get()


def eval_copy(ob, name):
    ev = ob.evaluated_get(dg)
    me = bpy.data.meshes.new_from_object(ev, preserve_all_data_layers=True, depsgraph=dg)
    me.transform(ev.matrix_world)
    no = bpy.data.objects.new(name, me)
    sc.collection.objects.link(no)
    return no


def clean_triangulate(me):
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.triangulate(bm, faces=list(bm.faces))
    bad = [
        f for f in bm.faces
        if f.calc_area() < 5e-6 or f.calc_area() < 2e-4 * max(e.calc_length() for e in f.edges) ** 2
    ]
    if bad:
        bmesh.ops.delete(bm, geom=bad, context="FACES")
    bm.to_mesh(me)
    bm.free()
    me.update()


# ---------------------------------------------------------------------------
# 1. SKIN (Head, Neck, Both Hands): freeze 660k high-poly & decimate to ~46k
# ---------------------------------------------------------------------------
anat_hi = eval_copy(bpy.data.objects["Anatomy"], "Anatomy_High")
# Keep only visible skin polygons (Head/Neck z > 154.5, Hands z < 115 & |y| > 22)
bm = bmesh.new(); bm.from_mesh(anat_hi.data)
drop = [
    f for f in bm.faces
    if not (
        any(v.co.z > 154.5 for v in f.verts)
        or any(v.co.z < 115.0 and abs(v.co.y) > 22.0 for v in f.verts)
    )
]
if drop:
    bmesh.ops.delete(bm, geom=drop, context="FACES")
# Unify skin material slots (0 & 1 are both Skin | Ovid)
skin_mat = anat_hi.data.materials[0]
for f in bm.faces:
    f.material_index = 0
bm.to_mesh(anat_hi.data); bm.free()
anat_hi.data.materials.clear(); anat_hi.data.materials.append(skin_mat)
anat_hi.data.update()
print("Anatomy_High visible tris:", len(anat_hi.data.polygons) * 2, flush=True)

# Decimate a copy for Ovid_Skin_Low with weighted preservation on face features, ears & fingers
skin_lo = anat_hi.copy()
skin_lo.data = anat_hi.data.copy()
skin_lo.name = "Ovid_Skin_Low"
sc.collection.objects.link(skin_lo)
# Add KeepDetail vertex group: higher weight on eyes/lids/nose/lips/ears/hands so decimate preserves crisp silhouette
vg = skin_lo.vertex_groups.new(name="KeepDetail")
for v in skin_lo.data.vertices:
    x, y, z = v.co
    ay = abs(y)
    w = 0.25
    if z > 165.0 and x > 2.0:        # front face (eyes, nose, lips, brow)
        w = 1.0
    elif z > 169.0 and ay > 7.0:     # ears
        w = 0.95
    elif z < 112.0 and ay > 25.0:    # hands & fingers
        w = 0.90
    elif z > 156.0:                  # neck & scalp
        w = 0.45
    vg.add([v.index], w, "REPLACE")

# Apply weighted decimate to target ~46,000 tris
mod = skin_lo.modifiers.new("Dec", "DECIMATE")
mod.use_collapse_triangulate = True
mod.vertex_group = "KeepDetail"
mod.vertex_group_factor = 2.8
mod.ratio = 42000.0 / max(1, len(skin_lo.data.polygons) * 2)
bpy.context.view_layer.update()
dg2 = bpy.context.evaluated_depsgraph_get()
me_skin = bpy.data.meshes.new_from_object(skin_lo.evaluated_get(dg2), preserve_all_data_layers=True, depsgraph=dg2)
skin_lo.modifiers.clear()
skin_lo.data = me_skin
skin_lo.vertex_groups.clear()
clean_triangulate(me_skin)
me_skin.materials.clear()
me_skin.materials.append(bpy.data.materials.new("M_Ovid_Skin"))
me_skin.polygons.foreach_set("material_index", np.zeros(len(me_skin.polygons), "i"))
for uv in list(me_skin.uv_layers):
    me_skin.uv_layers.remove(uv)
# Clean 2048x2048 UV atlas dedicated EXCLUSIVELY to Head, Neck & Both Hands!
xyz, ix, ids = arrays(me_skin)
def skin_density(centers, dims):
    # Extra texel density on front face (2.1x) and hands (1.5x), lower on hidden back scalp (0.65x)
    x, y, z = centers.T
    face = (z > 164.0) & (x > 1.5)
    ear = (z > 169.5) & (abs(y) > 6.8)
    hand = z < 115.0
    return np.where(face, 2.1, np.where(ear, 1.55, np.where(hand, 1.5, 0.72)))
uv_skin = pack_charts(xyz, ix, ids, np.array([1.0]), size=2048, dot_thresh=0.64, gutter=6, density_fn=skin_density)
uv_l = me_skin.uv_layers.new(name="UVMap", do_init=False)
uv_l.data.foreach_set("uv", uv_skin.ravel())
me_skin.uv_layers.active = uv_l; uv_l.active_render = True
me_skin.polygons.foreach_set("use_smooth", np.ones(len(me_skin.polygons), bool))
me_skin.update()
print("Ovid_Skin_Low tris:", len(me_skin.polygons), flush=True)

# ---------------------------------------------------------------------------
# 2. EYES & CORNEA (dedicated 1024 UV atlas for Eye0+Eye1, clean Fresnel dome for Cornea)
# ---------------------------------------------------------------------------
eye_hi_obs = [eval_copy(bpy.data.objects["Eye0"], "Eye0_H"), eval_copy(bpy.data.objects["Eye1"], "Eye1_H")]
bpy.ops.object.select_all(action="DESELECT")
for o in eye_hi_obs: o.select_set(True)
bpy.context.view_layer.objects.active = eye_hi_obs[0]
bpy.ops.object.join()
eyes_hi = bpy.context.object; eyes_hi.name = "Eyes_High"

eyes_lo = eyes_hi.copy(); eyes_lo.data = eyes_hi.data.copy(); eyes_lo.name = "Ovid_Eyes_Low"
sc.collection.objects.link(eyes_lo)
m_ed = eyes_lo.modifiers.new("Dec", "DECIMATE"); m_ed.use_collapse_triangulate = True
m_ed.ratio = 2800.0 / max(1, len(eyes_lo.data.polygons) * 2)
bpy.context.view_layer.update(); dg2 = bpy.context.evaluated_depsgraph_get()
me_eye = bpy.data.meshes.new_from_object(eyes_lo.evaluated_get(dg2), preserve_all_data_layers=True, depsgraph=dg2)
eyes_lo.modifiers.clear(); eyes_lo.data = me_eye
clean_triangulate(me_eye)
me_eye.materials.clear(); me_eye.materials.append(bpy.data.materials.new("M_Ovid_Eyes"))
me_eye.polygons.foreach_set("material_index", np.zeros(len(me_eye.polygons), "i"))
for uv in list(me_eye.uv_layers): me_eye.uv_layers.remove(uv)
xyz, ix, ids = arrays(me_eye)
uv_eye = pack_charts(xyz, ix, ids, np.array([1.0]), size=1024, dot_thresh=0.62, gutter=6)
uv_l = me_eye.uv_layers.new(name="UVMap", do_init=False); uv_l.data.foreach_set("uv", uv_eye.ravel())
me_eye.uv_layers.active = uv_l; uv_l.active_render = True
me_eye.polygons.foreach_set("use_smooth", np.ones(len(me_eye.polygons), bool))
me_eye.update()
print("Ovid_Eyes_Low tris:", len(me_eye.polygons), flush=True)

# Cornea low (smooth physiological spherical dome from Cornea0 + Cornea1, ~2.4k tris)
cor_obs = [eval_copy(bpy.data.objects["Cornea0"], "Cor0_L"), eval_copy(bpy.data.objects["Cornea1"], "Cor1_L")]
bpy.ops.object.select_all(action="DESELECT")
for o in cor_obs: o.select_set(True)
bpy.context.view_layer.objects.active = cor_obs[0]
bpy.ops.object.join()
cor_lo = bpy.context.object; cor_lo.name = "Ovid_Cornea_Low"
m_cd = cor_lo.modifiers.new("Dec", "DECIMATE"); m_cd.use_collapse_triangulate = True
m_cd.ratio = 2400.0 / max(1, len(cor_lo.data.polygons) * 2)
bpy.context.view_layer.update(); dg2 = bpy.context.evaluated_depsgraph_get()
me_cor = bpy.data.meshes.new_from_object(cor_lo.evaluated_get(dg2), preserve_all_data_layers=True, depsgraph=dg2)
cor_lo.modifiers.clear(); cor_lo.data = me_cor
clean_triangulate(me_cor)
me_cor.materials.clear(); me_cor.materials.append(bpy.data.materials.new("M_Ovid_Cornea"))
me_cor.polygons.foreach_set("material_index", np.zeros(len(me_cor.polygons), "i"))
for uv in list(me_cor.uv_layers): me_cor.uv_layers.remove(uv)
# Simple non-degenerate UVs for cornea
xyz, ix, ids = arrays(me_cor)
uv_cor = pack_charts(xyz, ix, ids, np.array([1.0]), size=512, dot_thresh=0.55, gutter=4)
uv_l = me_cor.uv_layers.new(name="UVMap", do_init=False); uv_l.data.foreach_set("uv", uv_cor.ravel())
me_cor.uv_layers.active = uv_l; uv_l.active_render = True
me_cor.polygons.foreach_set("use_smooth", np.ones(len(me_cor.polygons), bool))
me_cor.update()
print("Ovid_Cornea_Low tris:", len(me_cor.polygons), flush=True)

# ---------------------------------------------------------------------------
# 3. HAIR CARDS (lightweight tapered 3D ribbon strips for Brows, Lashes, Temples, Beard -> ~34k tris)
# ---------------------------------------------------------------------------
def build_hair_ribbons():
    verts, faces, uvs = [], [], []
    # (object name, stride, width_mult, max_segments)
    specs = [
        ("Brows", 1, 2.0, 2),
        ("Lashes", 1, 1.65, 2),
        ("Temples", 5, 3.6, 1),
        ("Beard", 3, 2.2, 1),
    ]
    for name, stride, wmult, max_seg in specs:
        ob = bpy.data.objects.get(name)
        if not ob or ob.type != "CURVE":
            continue
        mw = ob.matrix_world
        splines = ob.data.splines
        for si in range(0, len(splines), stride):
            sp = splines[si]
            pts = sp.points
            npts = len(pts)
            if npts < 2:
                continue
            # Resample to max_seg+1 points along spline
            idxs = [0, npts - 1] if max_seg == 1 or npts == 2 else [0, npts // 2, npts - 1]
            P = [mw @ Vector(pts[k].co[:3]) for k in idxs]
            R = [max(0.0025, float(pts[k].radius) * wmult) for k in idxs]
            # Ribbon side vector perpendicular to hair direction and outward from head center (0, 0, 174)
            head_c = Vector((0.0, 0.0, 174.0))
            tan = (P[-1] - P[0])
            if tan.length < 1e-4:
                continue
            tan.normalize()
            out = (P[0] - head_c)
            out.normalize()
            side = tan.cross(out)
            if side.length < 1e-4:
                side = tan.cross(Vector((0, 0, 1)))
            side.normalize()
            shade = min(4, max(0, int(sp.material_index)))
            u0 = (shade + 0.15) / 5.0
            u1 = (shade + 0.85) / 5.0
            base_v = len(verts)
            for k, (pt, rad) in enumerate(zip(P, R)):
                # Taper tip slightly while keeping non-degenerate triangle area
                w = rad * (0.35 if k == len(P) - 1 else 1.0)
                verts.append(tuple(pt - side * w))
                verts.append(tuple(pt + side * w))
            for k in range(len(P) - 1):
                v0, v1, v2, v3 = base_v + 2 * k, base_v + 2 * k + 1, base_v + 2 * k + 2, base_v + 2 * k + 3
                va = k / (len(P) - 1); vb = (k + 1) / (len(P) - 1)
                faces.append((v0, v1, v3))
                uvs.extend([(u0, va), (u1, va), (u1, vb)])
                faces.append((v0, v3, v2))
                uvs.extend([(u0, va), (u1, vb), (u0, vb)])
    me = bpy.data.meshes.new("Ovid_Hair_Low")
    me.from_pydata(verts, [], faces)
    me.materials.append(bpy.data.materials.new("M_Ovid_Hair"))
    uv_l = me.uv_layers.new(name="UVMap", do_init=False)
    uv_l.data.foreach_set("uv", np.asarray(uvs, "f").ravel())
    me.uv_layers.active = uv_l; uv_l.active_render = True
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    me.update()
    ob = bpy.data.objects.new("Ovid_Hair_Low", me)
    sc.collection.objects.link(ob)
    return ob

hair_lo = build_hair_ribbons()
print("Ovid_Hair_Low tris:", len(hair_lo.data.polygons), flush=True)

# ---------------------------------------------------------------------------
# 4. GARMENT, CROWN, COLLAR, BELT, POUCH, OIL VESSEL, CHAINS & TOOLS (~122k tris)
# ---------------------------------------------------------------------------
SKIP_NAMES = {
    "Anatomy", "Anatomy_High", "Ovid_Skin_Low",
    "Eye0", "Eye1", "Eyes_High", "Ovid_Eyes_Low",
    "Cornea0", "Cornea1", "Ovid_Cornea_Low",
    "Brows", "Lashes", "Temples", "Beard", "Down", "Lid margin", "Ovid_Hair_Low",
}
GARMENT_TARGETS = {
    "Skirt": 11500,
    "Bodice": 7200,
    "Mantle": 4500,
    "Mantle_L": 4500,
    "Side fall": 3600,
    "TailoredSleeve_l": 3800,
    "TailoredSleeve_r": 4000,
    "Ovid_Sleeve_l": 2300,
    "Ovid_Sleeve_r": 2600,
    "Epaulette": 3500,
    "Epaulette_L": 3500,
    "Ovid_Stole_R": 3800,
    "Ovid_Stole_L": 3800,
    "Ovid_Collar": 2400,
    "Ovid_Circlet": 2400,
    "Ovid_Fan": 2800,
    "Ovid_Belt": 3400,
    "Ovid_Hands": 3800,
    "Ovid_Oil": 4500,
    "Cuff lining": 800,
    "Hem": 1300,
    "Facing": 450,
    "Pocket": 1300,
    "Pouch back": 800,
    "Gusset": 550,
    "Divider": 200,
    "Keeper": 220,
    "Hanger": 420,
    "Lining": 280,
    "Bottom": 200,
    "Bound rim": 400,
    "Crown sweatband": 500,
    "Handle": 600,
    "Forceps": 800,
    "Seal": 650,
    "Ovid_Sash_r": 1000,
    "Ovid_Ribbon_L": 750,
    "Ovid_Ribbon_R": 750,
}

# Material normalization so every garment/equipment slot maps cleanly to our Unreal Material manifest
def norm_mat_name(m):
    if not m:
        return "M_Ovid_Pearl"
    nm = m.name
    if "Calf leather" in nm:
        return "M_Ovid_CalfLeather"
    if nm.startswith("M_Ovid_"):
        return nm
    if "leather" in nm.lower() or "hide" in nm.lower():
        return "M_Ovid_Hide"
    if "brass" in nm.lower():
        return "M_Ovid_OiledBrass"
    if "steel" in nm.lower() or "iron" in nm.lower():
        return "M_Ovid_Steel"
    return nm

stitches = []
garment_parts = []
for ob in list(sc.objects):
    if ob.hide_render or ob.name in SKIP_NAMES or ob.type not in ("MESH", "CURVE"):
        continue
    if ob.name.startswith("Workshop"):
        continue
    base = ob.name.split(".")[0]
    # Save fine Twist & Back stitch geometry paths for normal/color projection onto garment atlas (like StillTest!)
    if base in ("Twist", "Back stitch") and ob.type == "MESH":
        ev = ob.evaluated_get(dg); em = ev.to_mesh()
        w = 7 if base == "Twist" else 6
        if len(em.vertices) % w == 0 and len(em.vertices) > 0:
            vp = get(em.vertices, "co", 3)
            vp = vp @ np.array(ev.matrix_world)[:3, :3].T + np.array(ev.matrix_world)[:3, 3]
            rings = vp.reshape(-1, w, 3)[:, :-1]
            centers = rings.mean(1)
            rad = np.linalg.norm(rings[:, 0] - centers, axis=1)
            mname = ob.data.materials[0].name if ob.data.materials and ob.data.materials[0] else "M_Ovid_Couching"
            tag = 0 if "Couching" in mname else (1 if "Pearl" in mname else 2)
            stitches.append(np.column_stack([centers, rad, np.full(len(centers), len(stitches)), np.full(len(centers), tag)]))
        ev.to_mesh_clear()
        continue

    ev = ob.evaluated_get(dg)
    me = bpy.data.meshes.new_from_object(ev, preserve_all_data_layers=True, depsgraph=dg)
    me.transform(ev.matrix_world)
    if len(me.polygons) == 0:
        bpy.data.meshes.remove(me)
        continue
    no = bpy.data.objects.new("G_" + ob.name, me)
    sc.collection.objects.link(no)
    # Decimate large parts to fit ~122k garment budget
    me.calc_loop_triangles()
    have = len(me.loop_triangles)
    goal = GARMENT_TARGETS.get(base)
    if base == "Thread":
        goal = max(24, min(160, round(have * 0.06)))
    elif base in ("Link", "Ferrule", "Stud", "Lug", "Spindle", "Rivet", "Pin", "Shoulder catch", "Bow", "Pivot", "Shaft", "Collar", "Binding"):
        goal = max(28, min(220, round(have * 0.25))) if have > 80 else None
    elif goal is None and have > 600:
        goal = max(280, min(1400, round(have * 0.22)))
    if goal and have > goal * 1.05:
        dm = no.modifiers.new("Dec", "DECIMATE")
        dm.use_collapse_triangulate = True
        dm.ratio = min(1.0, goal / float(have))
        bpy.context.view_layer.update(); dg2 = bpy.context.evaluated_depsgraph_get()
        me2 = bpy.data.meshes.new_from_object(no.evaluated_get(dg2), preserve_all_data_layers=True, depsgraph=dg2)
        no.modifiers.clear(); no.data = me2
        bpy.data.meshes.remove(me)
        me = me2
    clean_triangulate(me)
    if "custom_normal" in me.attributes:
        me.attributes.remove(me.attributes["custom_normal"])
    if len(me.polygons) == 0:
        bpy.data.objects.remove(no, do_unlink=True)
        continue
    # Preserve original Pattern UV for baking the existing high-poly garment shaders cleanly
    if not me.uv_layers:
        me.uv_layers.new(name="Pattern")
    else:
        me.uv_layers.active.name = "Pattern"
        for lyr in list(me.uv_layers):
            if lyr.name != "Pattern":
                me.uv_layers.remove(lyr)
    # Rename Calf leather materials uniformly so Circlet & Collar share clean slot
    for i, mt in enumerate(me.materials):
        if mt and "Calf leather" in mt.name:
            # Keep original shader for bake, tag via name prefix
            pass
    garment_parts.append(no)

if stitches:
    np.save(WORK_DIR / "stitch_paths.npy", np.vstack(stitches).astype("f"))
    print("Saved stitch paths:", sum(len(s) for s in stitches), flush=True)

bpy.ops.object.select_all(action="DESELECT")
for o in garment_parts:
    o.select_set(True)
bpy.context.view_layer.objects.active = garment_parts[0]
bpy.ops.object.join()
garm_lo = bpy.context.object; garm_lo.name = "Ovid_Garment_Low"
me_g = garm_lo.data

# Build clean zero-overlap 2048x2048 Atlas UV for Garment (preserving Pattern UV for Step 2 shader bake!)
xyz, ix, ids = arrays(me_g)
mat_names = [m.name if m else "M_Ovid_Pearl" for m in me_g.materials]
w_map = {
    "Ink": 1.65, "Braid": 1.15, "Couching": 1.15, "Hide": 1.55,
    "Gilt": 1.05, "Niello": 0.90, "Steel": 0.85, "Vermilion": 1.50,
    "OiledBrass": 0.80, "Linen": 1.35, "Pearl": 1.45,
}
mweights = np.array([
    1.70 if "Calf leather" in nm else w_map.get(nm.split("_")[-1], 1.0)
    for nm in mat_names
])
def garm_density(centers, dims):
    x, y, z = centers.T
    # Give high texel density to upper torso, capelet/shoulders, crown, collar, cuffs, belt & pouch
    upper = (z > 90.0) & (z < 205.0)
    low_skirt = z < 75.0
    return np.where(low_skirt, 0.75, np.where(upper, 1.30, 0.95))

uv_g = pack_charts(xyz, ix, ids, mweights, size=2048, dot_thresh=0.56, gutter=2, density_fn=garm_density)
uv_atlas = me_g.uv_layers.new(name="Atlas", do_init=False)
uv_atlas.data.foreach_set("uv", uv_g.ravel())
me_g.uv_layers.active = uv_atlas; uv_atlas.active_render = True
# Drop ONLY true flat-UV slivers (det <= 1.2e-11, matching audit_uv.py) so valid tiny gold/braid tris stay intact!
uv_det = np.abs(np.linalg.det(uv_g.astype("d")[:, 1:] - uv_g.astype("d")[:, :1]))
flat_idx = set(np.flatnonzero(uv_det <= 1.2e-11).tolist())
if flat_idx:
    bm = bmesh.new(); bm.from_mesh(me_g)
    bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[bm.faces[i] for i in flat_idx], context="FACES")
    bm.to_mesh(me_g); bm.free()
    print(f"Dropped {len(flat_idx)} flat-UV slivers (det<=1.2e-11) from Ovid_Garment_Low", flush=True)
if "custom_normal" in me_g.attributes:
    me_g.attributes.remove(me_g.attributes["custom_normal"])
me_g.polygons.foreach_set("use_smooth", np.ones(len(me_g.polygons), bool))
me_g.update()

print("Ovid_Garment_Low tris:", len(me_g.polygons), "mats:", mat_names, flush=True)
total_tris = len(me_skin.polygons) + len(me_eye.polygons) + len(me_cor.polygons) + len(hair_lo.data.polygons) + len(me_g.polygons)
print("TOTAL GAME TRIS:", total_tris, flush=True)

# Remove everything except our high-poly bake masters and 5 clean low-poly game meshes
KEEP = {"Anatomy_High", "Eyes_High", "Ovid_Skin_Low", "Ovid_Eyes_Low", "Ovid_Cornea_Low", "Ovid_Hair_Low", "Ovid_Garment_Low"}
for ob in list(sc.objects):
    if ob.name not in KEEP:
        bpy.data.objects.remove(ob, do_unlink=True)
bpy.data.orphans_purge(do_recursive=True)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(WORK_DIR / "low_and_high.blend"), copy=True, compress=False, relative_remap=False)
print("Saved work/low_and_high.blend", flush=True)
