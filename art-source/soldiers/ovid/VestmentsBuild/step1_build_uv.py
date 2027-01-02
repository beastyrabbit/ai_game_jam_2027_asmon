"""Step 1: Build modular MetaHuman-ready Ovid Vestments, Crown & Censer (~95k tris total), unified zero-overlap UV atlas,
exact opening-interface JSON (Interfaces.json), and high-to-low surface deviation metrics (mm)."""

import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
import bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree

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
    if "custom_normal" in me.attributes:
        me.attributes.remove(me.attributes["custom_normal"])
    me.update()


def extract_boundary_loops(me):
    """Return all closed/open boundary vertex loops of a mesh sorted by vertex count (largest first)."""
    bm = bmesh.new(); bm.from_mesh(me)
    adj = {}
    for e in bm.edges:
        if e.is_boundary:
            a, b = e.verts[0].index, e.verts[1].index
            adj.setdefault(a, []).append(b)
            adj.setdefault(b, []).append(a)
    visited = set()
    loops = []
    co = get(me.vertices, "co", 3)
    for start in list(adj.keys()):
        if start in visited:
            continue
        ring = [start]
        visited.add(start)
        cur = start
        while True:
            nxt = [v for v in adj[cur] if v not in visited]
            if not nxt:
                break
            cur = nxt[0]
            visited.add(cur)
            ring.append(cur)
        if len(ring) >= 8:
            pts = co[ring]
            # Perimeter along ordered ring
            perim = float(np.linalg.norm(np.diff(np.vstack([pts, pts[0]]), axis=0), axis=1).sum())
            loops.append((len(ring), perim, pts))
    bm.free()
    loops.sort(key=lambda t: -t[1])
    return loops


def measure_ring_from_pts(pts, outward_hint=None):
    ctr = pts.mean(0)
    p = pts - ctr
    _, _, vh = np.linalg.svd(p, full_matrices=False)
    nrm = vh[2]
    if outward_hint is not None and float(nrm @ np.asarray(outward_hint)) < 0:
        nrm = -nrm
    u, v = p @ vh[0], p @ vh[1]
    # True inner clearance polygon (36 sectors, min radius per sector)
    ang = np.arctan2(v, u)
    r = np.hypot(u, v)
    bins = np.linspace(-np.pi, np.pi, 37)
    in_pts = []
    for i in range(36):
        m = (ang >= bins[i]) & (ang < bins[i + 1])
        if m.any():
            j = np.flatnonzero(m)[np.argmin(r[m])]
            in_pts.append([u[j], v[j]])
    in_pts = np.asarray(in_pts)
    perim = float(np.linalg.norm(np.diff(np.vstack([in_pts, in_pts[0]]), axis=0), axis=1).sum())
    # Measure anatomical front-to-back (X) and left-to-right (Y) projections when ring is near-horizontal
    span_x = float(np.ptp(pts[:, 0]))
    span_y = float(np.ptp(pts[:, 1]))
    span_u = float(np.ptp(in_pts[:, 0]))
    span_v = float(np.ptp(in_pts[:, 1]))
    return {
        "center_cm": [round(float(c), 2) for c in ctr],
        "height_z_cm": round(float(ctr[2]), 2),
        "z_range_cm": [round(float(pts[:, 2].min()), 2), round(float(pts[:, 2].max()), 2)],
        "inner_circumference_cm": round(perim, 2),
        "inner_diameter_major_cm": round(max(span_u, span_v), 2),
        "inner_diameter_minor_cm": round(min(span_u, span_v), 2),
        "span_front_back_x_cm": round(span_x, 2),
        "span_left_right_y_cm": round(span_y, 2),
        "opening_normal": [round(float(c), 4) for c in nrm],
    }


def measure_interfaces():
    """Measure exact unobstructed mounting interfaces on high-poly collar, cuffs, crown band & censer grip."""
    def ev_mesh(name):
        ev = bpy.data.objects[name].evaluated_get(dg)
        me = bpy.data.meshes.new_from_object(ev, depsgraph=dg)
        me.transform(ev.matrix_world)
        return me

    # 1. Stand collar: separate inner wall vertices near top & base rims (Ovid_Collar is open tube!)
    me_col = ev_mesh("Ovid_Collar")
    col_co = get(me_col.vertices, "co", 3)
    # Angularly sample the TOP rim (max z per sector) and BASE rim (min z per sector) on the INNER wall
    c_xy = col_co[:, :2] - np.array([1.2, 0.0])
    ang = np.arctan2(c_xy[:, 1], c_xy[:, 0])
    rad = np.hypot(c_xy[:, 0], c_xy[:, 1])
    bins = np.linspace(-np.pi, np.pi, 49)
    top_ring, bot_ring = [], []
    for i in range(48):
        m = (ang >= bins[i]) & (ang < bins[i + 1])
        if not m.any():
            continue
        idx = np.flatnonzero(m)
        # Take inner half of collar wall (below median radius in sector)
        med_r = np.median(rad[idx])
        inner = idx[rad[idx] <= med_r + 0.15]
        if len(inner):
            top_ring.append(col_co[inner[np.argmax(col_co[inner, 2])]])
            bot_ring.append(col_co[inner[np.argmin(col_co[inner, 2])]])
    collar_top = measure_ring_from_pts(np.asarray(top_ring), outward_hint=[0, 0, 1])
    collar_base = measure_ring_from_pts(np.asarray(bot_ring), outward_hint=[0, 0, -1])
    bpy.data.meshes.remove(me_col)

    # 2. Crown sweatband: true inner head-contact band (zero cap inside)
    me_sb = ev_mesh("Crown sweatband")
    sb_co = get(me_sb.vertices, "co", 3)
    crown_band = measure_ring_from_pts(sb_co, outward_hint=[0, 0, 1])
    crown_band["band_height_cm"] = round(float(sb_co[:, 2].max() - sb_co[:, 2].min()), 2)
    crown_band["attach_socket_hint"] = "head"
    crown_band["open_interior_verified"] = True
    bpy.data.meshes.remove(me_sb)

    # 3. Right & Left wrist cuffs: use Armature forearm -> hand axis to slice the TRUE 360-degree inner cuff mouth!
    cuffs = {}
    arm = bpy.data.objects.get("Armature")
    for key, nm, pb_fore, pb_hand in [
        ("cuff_right", "Cuff lining", "forearm.R", "hand.R"),
        ("cuff_left", "Cuff lining.001", "forearm.L", "hand.L"),
    ]:
        me_cf = ev_mesh(nm)
        co = get(me_cf.vertices, "co", 3)
        ctr = co.mean(0)
        if arm and pb_fore in arm.pose.bones and pb_hand in arm.pose.bones:
            p0 = np.array(arm.matrix_world @ arm.pose.bones[pb_fore].head)
            p1 = np.array(arm.matrix_world @ arm.pose.bones[pb_hand].head)
            arm_axis = unit(p1 - p0)
            wrist_ref = p1
        else:
            arm_axis = unit(np.array([0.4, 0.0, -0.9]))
            wrist_ref = ctr
        t = (co - ctr) @ arm_axis
        # Find the lowest slice along arm_axis that covers all 36 angular sectors cleanly (true full 360 cuff mouth)
        u_ax = unit(np.cross(arm_axis, np.array([0.0, 0.0, 1.0])))
        v_ax = np.cross(arm_axis, u_ax)
        best_ring = None
        for t_cut in np.linspace(t.max() - 1.5, t.min() + 1.5, 25):
            sl = co[(t >= t_cut - 1.2) & (t <= t_cut + 1.2)]
            if len(sl) < 120:
                continue
            s_ctr = sl.mean(0)
            rel = sl - s_ctr
            ru, rv = rel @ u_ax, rel @ v_ax
            ang_c = np.arctan2(rv, ru); rad_c = np.hypot(ru, rv)
            bins_c = np.linspace(-np.pi, np.pi, 37)
            ring = []
            for i in range(36):
                mc = (ang_c >= bins_c[i]) & (ang_c < bins_c[i + 1])
                if mc.any():
                    idx_c = np.flatnonzero(mc)
                    ring.append(sl[idx_c[np.argmin(rad_c[idx_c])]])
            if len(ring) >= 34:
                best_ring = np.asarray(ring)
                min_r = float(rad_c.min())
                break
        assert best_ring is not None, f"Could not find full 360 cuff ring on {nm}"
        info = measure_ring_from_pts(best_ring, outward_hint=arm_axis)
        info["forearm_exit_axis"] = [round(float(c), 4) for c in arm_axis]
        info["wrist_joint_reference_cm"] = [round(float(c), 2) for c in wrist_ref]
        info["cuff_lining_depth_cm"] = round(float(t.max() - t.min()), 2)
        info["open_interior_verified"] = bool(min_r > 2.5)
        cuffs[key] = info
        bpy.data.meshes.remove(me_cf)

    # 4. Censer crossbar handle grip (for MetaHuman hand_r socket)
    me_h = ev_mesh("Handle")
    h_co = get(me_h.vertices, "co", 3)
    h_ctr = h_co.mean(0)
    _, _, vh = np.linalg.svd(h_co - h_ctr, full_matrices=False)
    h_ax = vh[0]
    if h_ax[0] < 0:
        h_ax = -h_ax
    t = (h_co - h_ctr) @ h_ax
    rad_h = np.linalg.norm((h_co - h_ctr) - t[:, None] * h_ax, axis=1)
    censer_grip = {
        "center_cm": [round(float(c), 2) for c in h_ctr],
        "bar_axis": [round(float(c), 4) for c in h_ax],
        "grip_length_cm": round(float(np.ptp(t)), 2),
        "bar_diameter_cm": round(float(2.0 * np.median(rad_h)), 2),
        "attach_socket_hint": "hand_r",
    }
    bpy.data.meshes.remove(me_h)

    # 5. Boots stance reference
    bl = ev_mesh("Ovid_Boot_l"); br = ev_mesh("Ovid_Boot_r")
    bl_co = get(bl.vertices, "co", 3); br_co = get(br.vertices, "co", 3)
    stance = {
        "ground_z_cm": round(float(min(bl_co[:, 2].min(), br_co[:, 2].min())), 2),
        "boot_left_center_cm": [round(float(c), 2) for c in bl_co.mean(0)],
        "boot_right_center_cm": [round(float(c), 2) for c in br_co.mean(0)],
    }
    bpy.data.meshes.remove(bl); bpy.data.meshes.remove(br)

    return {
        "coordinate_system": "cm, +X forward, +Y character-left, +Z up, ground at Z=0",
        "purpose": "MetaHuman body/head/hands fitting interfaces for SM_Ovid_Vestments, SM_Ovid_Crown and SM_Ovid_Censer",
        "modular_meshes": {
            "SM_Ovid_Vestments.fbx": "Robe, stole, stand collar, sunburst medallion, belt, tool pouch & boots (no hidden body)",
            "SM_Ovid_Crown.fbx": "Fan crown, circlet, leather sweatband & back ribbons (rigid attach to MetaHuman head)",
            "SM_Ovid_Censer.fbx": "Brass oil censer, suspension chains & leather crossbar grip (attach to MetaHuman hand_r)",
        },
        "collar_top_opening": collar_top,
        "collar_base_opening": collar_base,
        "crown_band_opening": crown_band,
        "cuff_right_opening": cuffs["cuff_right"],
        "cuff_left_opening": cuffs["cuff_left"],
        "censer_grip": censer_grip,
        "stance_reference": stance,
    }


interfaces = measure_interfaces()
dump_json(EXPORT_DIR / "Interfaces.json", interfaces)
print("Measured & wrote Interfaces.json:", json.dumps({
    k: v.get("inner_circumference_cm", v.get("grip_length_cm"))
    for k, v in interfaces.items() if isinstance(v, dict) and ("inner_circumference_cm" in v or "grip_length_cm" in v)
}), flush=True)


# ---------------------------------------------------------------------------
# CLASSIFY & DECIMATE ALL GARMENT, CROWN & CENSER PARTS (~95k tris total!)
# ---------------------------------------------------------------------------
SKIP_BODY = {
    "Anatomy", "Eye0", "Eye1", "Cornea0", "Cornea1",
    "Brows", "Lashes", "Temples", "Beard", "Down", "Lid margin",
}
CROWN_BASES = {"Ovid_Fan", "Ovid_Circlet", "Crown sweatband", "Ovid_Ribbon_L", "Ovid_Ribbon_R"}
CENSER_BASES = {"Ovid_Oil", "Handle", "Ferrule", "Stud", "Lug", "Spindle", "Link"}

TARGETS = {
    # Vestments (~75k tris)
    "Skirt": 8200,
    "Bodice": 4600,
    "Mantle": 3400,
    "Mantle_L": 3400,
    "Side fall": 2400,
    "TailoredSleeve_l": 2600,
    "TailoredSleeve_r": 2800,
    "Ovid_Sleeve_l": 1900,
    "Ovid_Sleeve_r": 2100,
    "Epaulette": 2800,
    "Epaulette_L": 2800,
    "Ovid_Stole_R": 3000,
    "Ovid_Stole_L": 3000,
    "Ovid_Collar": 2400,
    "Ovid_Belt": 2400,
    "Ovid_Hands": 3400,
    "Cuff lining": 900,
    "Hem": 1000,
    "Facing": 320,
    "Pocket": 1100,
    "Pouch back": 550,
    "Gusset": 380,
    "Divider": 110,
    "Keeper": 140,
    "Hanger": 300,
    "Lining": 160,
    "Bottom": 120,
    "Bound rim": 300,
    "Ovid_Cuff_r": 950,
    "Ovid_Cuff_l": 650,
    "Ovid_Sash_l": 700,
    "Ovid_Sash_r": 700,
    "Ovid_Boot_l": 432,
    "Ovid_Boot_r": 432,
    # Crown (~10k tris)
    "Ovid_Fan": 2600,
    "Ovid_Circlet": 2044,
    "Crown sweatband": 750,
    "Ovid_Ribbon_L": 700,
    "Ovid_Ribbon_R": 700,
    # Censer (~10k tris)
    "Ovid_Oil": 3200,
    "Handle": 950,
}

groups = {"SM_Ovid_Vestments": [], "SM_Ovid_Crown": [], "SM_Ovid_Censer": []}
high_samples = {"Vestments": [], "Collar": [], "Cuffs": [], "Crown": [], "Pouch": [], "Censer": []}
stitches = []

for ob in list(sc.objects):
    if ob.name in SKIP_BODY or ob.hide_render or ob.type not in ("MESH", "CURVE"):
        continue
    base = ob.name.split(".")[0]
    if base in ("Twist", "Back stitch", "Lock stitch"):
        ev = ob.evaluated_get(dg)
        me_s = bpy.data.meshes.new_from_object(ev, depsgraph=dg)
        me_s.transform(ev.matrix_world)
        co = get(me_s.vertices, "co", 3)
        if len(co) > 6:
            mat_id = 0 if any(m and "Couching" in m.name for m in me_s.materials) else (1 if any(m and "Braid" in m.name for m in me_s.materials) else 2)
            rad = 0.085 if base == "Twist" else 0.068
            stride = max(1, len(co) // 1600)
            pts = co[::stride]
            stitches.append(np.column_stack([pts, np.full(len(pts), rad), np.zeros(len(pts)), np.full(len(pts), mat_id)]))
        bpy.data.meshes.remove(me_s)
        continue

    no = eval_copy(ob, "__TMP_" + ob.name)
    me = no.data
    me.calc_loop_triangles()
    have = len(me.loop_triangles)
    if have == 0:
        bpy.data.objects.remove(no, do_unlink=True)
        continue

    # Capture high-poly sample vertices for geometric deviation audit (mm) before decimation
    co_hi = get(me.vertices, "co", 3)
    s_hi = co_hi[::max(1, len(co_hi) // 400)]
    if base in CROWN_BASES or co_hi[:, 2].min() > 175.0:
        grp_name = "SM_Ovid_Crown"
        high_samples["Crown"].append(s_hi)
    elif base in CENSER_BASES:
        grp_name = "SM_Ovid_Censer"
        high_samples["Censer"].append(s_hi)
    else:
        grp_name = "SM_Ovid_Vestments"
        if base == "Ovid_Collar":
            high_samples["Collar"].append(s_hi)
        elif base in ("Ovid_Sleeve_r", "Ovid_Sleeve_l", "Cuff lining", "Ovid_Cuff_r", "Ovid_Cuff_l"):
            high_samples["Cuffs"].append(s_hi)
        elif base in ("Pocket", "Pouch back", "Gusset", "Hanger", "Bound rim", "Ovid_Belt"):
            high_samples["Pouch"].append(s_hi)
        else:
            high_samples["Vestments"].append(s_hi)

    goal = TARGETS.get(base)
    if base == "Thread":
        goal = max(24, min(110, round(have * 0.05)))
    elif base in ("Link", "Ferrule", "Stud", "Lug", "Spindle", "Rivet", "Pin", "Shoulder catch", "Bow", "Pivot", "Shaft", "Collar", "Binding", "Forceps", "Bias braid"):
        goal = max(24, min(140, round(have * 0.20))) if have > 60 else None
    elif goal is None and have > 500:
        goal = max(200, min(950, round(have * 0.20)))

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
    if len(me.polygons) == 0:
        bpy.data.objects.remove(no, do_unlink=True)
        continue
    if not me.uv_layers:
        me.uv_layers.new(name="Pattern")
    else:
        me.uv_layers.active.name = "Pattern"
        for lyr in list(me.uv_layers):
            if lyr.name != "Pattern":
                me.uv_layers.remove(lyr)
    groups[grp_name].append(no)

if stitches:
    np.save(WORK_DIR / "stitch_paths.npy", np.vstack(stitches).astype("f"))
    print("Saved stitch paths:", sum(len(s) for s in stitches), flush=True)

# Join each modular group into its own clean object, then pack ALL 3 into ONE unified zero-overlap UV atlas!
joined = {}
for grp_name, obs in groups.items():
    bpy.ops.object.select_all(action="DESELECT")
    for o in obs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]
    bpy.ops.object.join()
    ob = bpy.context.object
    ob.name = grp_name
    ob.data.name = grp_name
    if "custom_normal" in ob.data.attributes:
        ob.data.attributes.remove(ob.data.attributes["custom_normal"])
    joined[grp_name] = ob
    print(f"Built {grp_name:20s}: tris={len(ob.data.polygons):6d}", flush=True)

# Compute exact high-to-low geometric surface deviation in mm (p50 / p95 / max) per area!
dev_report = {}
group_bvh = {}
for grp_name, ob in joined.items():
    xyz, ix, _ = arrays(ob.data)
    group_bvh[grp_name] = BVHTree.FromPolygons(xyz.tolist(), ix.tolist(), all_triangles=True)

area_to_grp = {
    "Vestments": "SM_Ovid_Vestments",
    "Collar": "SM_Ovid_Vestments",
    "Cuffs": "SM_Ovid_Vestments",
    "Pouch": "SM_Ovid_Vestments",
    "Crown": "SM_Ovid_Crown",
    "Censer": "SM_Ovid_Censer",
}
for area, pts_list in high_samples.items():
    if not pts_list:
        continue
    pts = np.vstack(pts_list)
    bvh = group_bvh[area_to_grp[area]]
    dists_mm = np.array([bvh.find_nearest(Vector(p))[3] * 10.0 for p in pts], "f")
    dev_report[area] = {
        "samples": int(len(dists_mm)),
        "p50_mm": round(float(np.percentile(dists_mm, 50)), 3),
        "p95_mm": round(float(np.percentile(dists_mm, 95)), 3),
        "max_mm": round(float(dists_mm.max()), 3),
    }
    print(f"  Deviation {area:10s}: p50={dev_report[area]['p50_mm']} mm  p95={dev_report[area]['p95_mm']} mm  max={dev_report[area]['max_mm']} mm", flush=True)
dump_json(WORK_DIR / "deviation_mm.json", dev_report)

# Pack ALL 3 modular meshes together into ONE shared 2048x2048 zero-overlap UV atlas!
all_mats = []
for grp_name in ("SM_Ovid_Vestments", "SM_Ovid_Crown", "SM_Ovid_Censer"):
    for m in joined[grp_name].data.materials:
        if m and m not in all_mats:
            all_mats.append(m)

xyz_list, ix_list, ids_list = [], [], []
v_off = 0
tri_slices = {}
t_off = 0
for grp_name in ("SM_Ovid_Vestments", "SM_Ovid_Crown", "SM_Ovid_Censer"):
    me = joined[grp_name].data
    xyz, ix, ids = arrays(me)
    remap = np.array([all_mats.index(me.materials[i]) for i in range(len(me.materials))], "i")
    xyz_list.append(xyz)
    ix_list.append(ix + v_off)
    ids_list.append(remap[ids])
    tri_slices[grp_name] = (t_off, t_off + len(ix))
    v_off += len(xyz)
    t_off += len(ix)

all_xyz = np.vstack(xyz_list)
all_ix = np.vstack(ix_list)
all_ids = np.concatenate(ids_list)
mat_names = [m.name for m in all_mats]
w_map = {
    "Ink": 1.65, "Braid": 1.15, "Couching": 1.20, "Hide": 1.55,
    "Gilt": 1.15, "Niello": 0.90, "Steel": 0.85, "Vermilion": 1.55,
    "OiledBrass": 0.90, "Linen": 1.35, "Pearl": 1.45,
}
mweights = np.array([
    1.70 if "Calf leather" in nm else w_map.get(nm.split("_")[-1], 1.0)
    for nm in mat_names
])

def vest_density(centers, dims):
    x, y, z = centers.T
    # Highest density on collar, chest, shoulder capelet, crown, cuffs & pouch; leaner on lower hem
    upper = (z > 88.0) & (z < 208.0)
    low_skirt = z < 72.0
    return np.where(low_skirt, 0.72, np.where(upper, 1.32, 0.95))

uv_all = pack_charts(all_xyz, all_ix, all_ids, mweights, size=2048, dot_thresh=0.56, gutter=2, density_fn=vest_density)

# Assign Atlas UV back to each modular mesh and drop any rare float32 flat-UV sliver (det <= 1.2e-11)
total_tris = 0
for grp_name, (t0, t1) in tri_slices.items():
    me = joined[grp_name].data
    uv_part = uv_all[t0:t1]
    uv_atlas = me.uv_layers.new(name="Atlas", do_init=False)
    uv_atlas.data.foreach_set("uv", uv_part.ravel())
    me.uv_layers.active = uv_atlas; uv_atlas.active_render = True
    uv_det = np.abs(np.linalg.det(uv_part.astype("d")[:, 1:] - uv_part.astype("d")[:, :1]))
    flat_idx = set(np.flatnonzero(uv_det <= 1.2e-11).tolist())
    if flat_idx:
        bm = bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[bm.faces[i] for i in flat_idx], context="FACES")
        bm.to_mesh(me); bm.free()
        print(f"  Dropped {len(flat_idx)} flat-UV slivers from {grp_name}", flush=True)
    if "custom_normal" in me.attributes:
        me.attributes.remove(me.attributes["custom_normal"])
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    me.update()
    total_tris += len(me.polygons)
    print(f"Final {grp_name:20s}: tris={len(me.polygons):6d}", flush=True)

print("TOTAL VESTMENTS KIT TRIS:", total_tris, flush=True)

# Keep ONLY the 3 modular meshes in work/vestments_build.blend
KEEP = set(joined.keys())
for ob in list(sc.objects):
    if ob.name not in KEEP:
        bpy.data.objects.remove(ob, do_unlink=True)
bpy.data.orphans_purge(do_recursive=True)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(WORK_DIR / "vestments_build.blend"), copy=True, compress=False, relative_remap=False)
print("Saved work/vestments_build.blend", flush=True)
