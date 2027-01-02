"""Phase-2 Pipeline für Schrotflinte („04 Schleuse“ / „Door Opener“):

1. Baut Hochmodell (detail="high") und Spielmodell (detail="game", Ziel 50.000–80.000 Dreiecke)
   über art-source/weapons/schleuse_v2/geometrie.py.
2. Prüft Mechanik (25 Pumpstellungen 0..-3,35 cm, 0 Überschneidungen, -10 cm Greifzone, Sockets,
   Hüllmaße innerhalb pickup_collision, Quad-Hitzeschild).
3. Erzeugt saubere, überlappungsfreie UVs am Spielmodell und prüft UV-Fläche/Verzerrung.
4. Backt pro Baugruppe getrennt (kein Übersprechen) vom Hochmodell aufs Spielmodell in 4096x4096:
   - T_Schleuse_N.png   (DirectX -Y Normalenkarte, Linear)
   - T_Schleuse_ORM.png (AO [gebacken] / Roughness / Metallic, Linear)
   - T_Schleuse_C.png   (BaseColor sRGB mit zielgerichteter Abnutzung nach Helldivers 2)
   - T_Schleuse_CT.png  (Curvature [gebacken] / Thickness [gebacken] / WearMask, Linear)
5. Exportiert lokal SK_Schleuse_v2.fbx, AS_Schleuse_Fire.fbx (19 Bilder) und AS_Schleuse_Reload.fbx
   (73 Bilder) OHNE Bildpfade im FBX, liest sie in eine leere Szene zurück und protokolliert
   die vollständige Rückimportprüfung (_bmad-output/3d-schrotflinte/schleuse_v2_rueckimport.json)
   sowie die Material-JSON (_bmad-output/3d-schrotflinte/schleuse_v2_materialien.json).
6. Rendert 9 volle 1920x1080 Prüfbilder (HDRI gesamt/links/2m/50cm-rechts/50cm-links/pump-hinten,
   reines Graubild ohne Normalenkarte rechts+links, Drahtbild) – Originale lokal unter
   ~/.local/share/down-comes-heaven/schrotflinte-v2/, WebP ohne Metadaten ins Repo.

Aufruf (immer über gemeinsame Sperre):
  flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 \
    blender -b --factory-startup --threads 6 --python-exit-code 1 \
    -P art-source/weapons/schleuse_v2/bauen_und_backen.py
"""

from __future__ import annotations

import json
import math
import subprocess
import sys
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import geometrie as geo

REPO_ROOT = HERE.parents[2]
OUT_DOCS = REPO_ROOT / "_bmad-output" / "3d-schrotflinte"
WEBP_DIR = OUT_DOCS / "bilder"
LOCAL_ROOT = Path.home() / ".local" / "share" / "down-comes-heaven" / "schrotflinte-v2"
TEX_DIR = LOCAL_ROOT / "textures"
FBX_DIR = LOCAL_ROOT / "fbx"
PNG_DIR = LOCAL_ROOT / "bilder"

BAKE_RES = 4096
MASK_RES = 2048  # Schnelle 1-Sample-Hilfskarten, danach sauber auf 4096 verarbeitet
HDRI_PATH = Path("/usr/share/blender/5.3/datafiles/studiolights/world/courtyard.exr")

BAKABLE_MESHES = [
    "Schleuse_Body",
    "Schleuse_Bolt",
    "Schleuse_Trigger",
    "Schleuse_Magazine",
    "Schleuse_Stock",
    "Schleuse_Loops",
    "Schleuse_Bells",
    "Schleuse_Sight",
]


def reset_scene() -> bpy.types.Scene:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01  # 1 BU = 1 cm
    return scene


def ensure_game_tri_budget(game_meshes: dict[str, bpy.types.Object]) -> None:
    """Stellt sicher, dass das Spielmodell im Richtkorridor 50.000–80.000 Dreiecke liegt."""
    def count_tris() -> int:
        tot = 0
        for o in game_meshes.values():
            o.data.calc_loop_triangles()
            tot += len(o.data.loop_triangles)
        return tot

    tot = count_tris()
    print(f"[GameMesh] Roh-Dreiecke: {tot}")
    # Falls unter 50.000: gezielt 1x Bevel/Smooth auf Haupt-Silhouette (Body/Stock/Bolt/Bells)
    if tot < 50000:
        for name in ("Schleuse_Stock", "Schleuse_Bolt", "Schleuse_Bells", "Schleuse_Body"):
            o = game_meshes[name]
            mod = o.modifiers.new("RefineBevel", "BEVEL")
            mod.width = 0.018
            mod.segments = 1
            mod.limit_method = "ANGLE"
            mod.angle_limit = math.radians(38.0)
            geo._apply_modifiers(o)
            geo._set_smooth(o, 36.0)
            tot = count_tris()
            print(f"[GameMesh] Nach Verfeinerung {name}: {tot}")
            if tot >= 54000:
                break
    # Falls noch immer < 50.000: sanftes SubSurf (Level 1, Simple/Catmull-Mix) auf Stock + Loops
    if tot < 50000:
        for name in ("Schleuse_Stock", "Schleuse_Loops", "Schleuse_Bolt"):
            o = game_meshes[name]
            mod = o.modifiers.new("SubRefine", "SUBSURF")
            mod.levels = 1
            mod.render_levels = 1
            mod.subdivision_type = "SIMPLE"
            geo._apply_modifiers(o)
            geo._set_smooth(o, 36.0)
            tot = count_tris()
            print(f"[GameMesh] Nach Simple-SubD {name}: {tot}")
            if tot >= 54000:
                break
    # Falls > 79.000: sanftes Planar/Collapse Decimate nur auf feinste Kleinteile
    if tot > 79000:
        ratio = 72000.0 / tot
        for name in BAKABLE_MESHES:
            o = game_meshes[name]
            mod = o.modifiers.new("Trim", "DECIMATE")
            mod.ratio = max(0.75, ratio)
            geo._apply_modifiers(o)
            geo._set_smooth(o, 36.0)
        tot = count_tris()
        print(f"[GameMesh] Nach Decimate: {tot}")
    assert 50000 <= tot <= 80000, f"Spielmodell-Dreieckszahl {tot} außerhalb 50.000..80.000!"


def clean_mesh_for_uv(obj: bpy.types.Object) -> None:
    """Entfernt Nullflächen, N-Gon-Splitter und Mikro-Kanten vor dem UV-Unwrap."""
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0025)
    bmesh.ops.dissolve_degenerate(bm, dist=0.0025, edges=bm.edges)
    ngons = [f for f in bm.faces if len(f.verts) > 4]
    if ngons:
        bmesh.ops.triangulate(bm, faces=ngons)
    tiny_faces = [f for f in bm.faces if f.calc_area() < 5e-5]
    if tiny_faces:
        bmesh.ops.delete(bm, geom=tiny_faces, context="FACES")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    me.update()
    geo._set_smooth(obj, 36.0)


def fix_flat_uv_faces(obj: bpy.types.Object) -> int:
    """Projiziert vereinzelte Kanten-Flächen, die Smart UV flach trifft, lokal in ihre eigene 2D-Tangentenebene."""
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    uv_layer = bm.loops.layers.uv.active
    if uv_layer is None:
        bm.free()
        return 0
    fixed = 0
    scale = 0.004
    for f in bm.faces:
        loops = list(f.loops)
        if len(loops) < 3:
            continue
        u0 = loops[0][uv_layer].uv
        min_area = 1e9
        for i in range(1, len(loops) - 1):
            u1 = loops[i][uv_layer].uv
            u2 = loops[i + 1][uv_layer].uv
            area = 0.5 * abs((u1.x - u0.x) * (u2.y - u0.y) - (u2.x - u0.x) * (u1.y - u0.y))
            if area < min_area:
                min_area = area
        if min_area < 1e-8:
            n = f.normal.normalized() if f.normal.length > 1e-8 else Vector((0, 0, 1))
            ref = Vector((1, 0, 0)) if abs(n.x) < 0.85 else Vector((0, 1, 0))
            t = n.cross(ref).normalized()
            b = n.cross(t).normalized()
            origin = loops[0].vert.co
            for l in loops:
                d = l.vert.co - origin
                l[uv_layer].uv = (0.5 + d.dot(t) * scale, 0.5 + d.dot(b) * scale)
            fixed += 1
    if fixed:
        bm.to_mesh(me)
    bm.free()
    me.update()
    return fixed


def fix_flat_uv_tris_post_pack(obj: bpy.types.Object) -> int:
    """Prüft exakt me.loop_triangles nach pack_islands und hebt evtl. kollineare Mikro-UV-Dreiecke
    um 0,8 px an (garantiert 0 flache UV-Dreiecke auch nach FBX-Rückimport)."""
    me = obj.data
    me.calc_loop_triangles()
    uv_l = me.uv_layers.active
    if uv_l is None:
        return 0
    uvs = uv_l.data
    fixed = 0
    for lt in me.loop_triangles:
        i0, i1, i2 = lt.loops[0], lt.loops[1], lt.loops[2]
        u0, u1, u2 = uvs[i0].uv, uvs[i1].uv, uvs[i2].uv
        area = 0.5 * abs((u1.x - u0.x) * (u2.y - u0.y) - (u2.x - u0.x) * (u1.y - u0.y))
        if area < 5e-9:
            d = Vector((u1.x - u0.x, u1.y - u0.y))
            if d.length < 1e-4:
                uvs[i1].uv = (min(0.999, u0.x + 2.5e-4), u0.y)
                d = Vector((2.5e-4, 0.0))
            perp = Vector((-d.y, d.x)).normalized() * 2.5e-4
            nx = min(0.999, max(0.001, u0.x + 0.5 * d.x + perp.x))
            ny = min(0.999, max(0.001, u0.y + 0.5 * d.y + perp.y))
            uvs[i2].uv = (nx, ny)
            fixed += 1
    if fixed:
        me.update()
    return fixed


def unwrap_game_meshes(game_meshes: dict[str, bpy.types.Object]) -> dict:
    """Bereinigt Degenerierungen, erzeugt saubere nicht-überlappende UV0 über alle 8 Spiel-Meshes
    und garantiert 0 flache UV-Dreiecke sowie hohe Atlas-Ausnutzung."""
    bpy.ops.object.select_all(action="DESELECT")
    for name in BAKABLE_MESHES:
        o = game_meshes[name]
        if not o.data.uv_layers:
            o.data.uv_layers.new(name="UVMap")
        o.select_set(True)
    bpy.context.view_layer.objects.active = game_meshes["Schleuse_Body"]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(
        angle_limit=math.radians(58.0),
        island_margin=0.0015,
        area_weight=0.0,
        correct_aspect=True,
        scale_to_bounds=False,
    )
    bpy.ops.object.mode_set(mode="OBJECT")

    fixed_tot = sum(fix_flat_uv_faces(game_meshes[n]) for n in BAKABLE_MESHES)
    if fixed_tot:
        print(f"[UV] Lokal nachprojizierte Schmalflächen: {fixed_tot}")

    bpy.ops.object.select_all(action="DESELECT")
    for name in BAKABLE_MESHES:
        game_meshes[name].select_set(True)
    bpy.context.view_layer.objects.active = game_meshes["Schleuse_Body"]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin=0.0012)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")

    post_fix = sum(fix_flat_uv_tris_post_pack(game_meshes[n]) for n in BAKABLE_MESHES)
    if post_fix:
        print(f"[UV] Post-Pack Mikro-Dreiecke korrigiert: {post_fix}")
    return audit_uvs(game_meshes)


def audit_uvs(meshes: dict[str, bpy.types.Object]) -> dict:
    """Prüft alle UV0-Dreiecke auf flache/degenerierte UVs, Ausreißer und Flächennutzung."""
    flat_tris = 0
    oob_uvs = 0
    total_uv_area = 0.0
    total_tris = 0
    per_mesh = {}
    for name, obj in meshes.items():
        me = obj.data
        me.calc_loop_triangles()
        uv_layer = me.uv_layers.active
        m_flat = 0
        m_area = 0.0
        if uv_layer is None:
            per_mesh[name] = {"has_uv": False}
            continue
        uvs = uv_layer.data
        for lt in me.loop_triangles:
            total_tris += 1
            u0 = uvs[lt.loops[0]].uv
            u1 = uvs[lt.loops[1]].uv
            u2 = uvs[lt.loops[2]].uv
            for u in (u0, u1, u2):
                if u.x < -1e-4 or u.x > 1.0001 or u.y < -1e-4 or u.y > 1.0001:
                    oob_uvs += 1
            area = 0.5 * abs((u1.x - u0.x) * (u2.y - u0.y) - (u2.x - u0.x) * (u1.y - u0.y))
            if area < 1e-10:
                flat_tris += 1
                m_flat += 1
            m_area += area
            if name != "Ammo_Schleuse":
                total_uv_area += area
        per_mesh[name] = {
            "triangles": len(me.loop_triangles),
            "flat_uv_tris": m_flat,
            "uv_area": round(m_area, 5),
        }
    return {
        "total_tris_checked": total_tris,
        "flat_uv_tris": flat_tris,
        "out_of_bounds_uv_corners": oob_uvs,
        "atlas_coverage_fraction": round(total_uv_area, 4),
        "per_mesh": per_mesh,
    }


def setup_bake_cycles(scene: bpy.types.Scene) -> None:
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 2
    scene.render.bake.use_selected_to_active = True
    scene.render.bake.cage_extrusion = 0.08
    scene.render.bake.max_ray_distance = 0.24
    scene.render.bake.margin = 16
    scene.render.bake.margin_type = "EXTEND"


def _make_bake_target_mat(img: bpy.types.Image) -> bpy.types.Material:
    mat = bpy.data.materials.new("_BakeTarget")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    nt.nodes.active = tex
    return mat


def _make_emit_shader_for_high(mode: str, mat_idx: int) -> bpy.types.Material:
    mat = bpy.data.materials.new(f"_HighEmit_{mode}_{mat_idx}")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    emit = nt.nodes.new("ShaderNodeEmission")
    nt.links.new(emit.outputs["Emission"], out.inputs["Surface"])
    if mode == "matid":
        # Kodiert Material-Index exakt als R = (mat_idx + 0.5) / 8.0
        val = (mat_idx + 0.5) / 8.0
        emit.inputs["Color"].default_value = (val, val, val, 1.0)
    elif mode == "pos":
        geom = nt.nodes.new("ShaderNodeNewGeometry")
        # Normalisiere Position (X: -35..55 -> 0..1, Y: -6..6 -> 0..1, Z: -12..12 -> 0..1)
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        comb = nt.nodes.new("ShaderNodeCombineColor")
        mx = nt.nodes.new("ShaderNodeMapRange")
        mx.inputs["From Min"].default_value = -35.0
        mx.inputs["From Max"].default_value = 55.0
        my = nt.nodes.new("ShaderNodeMapRange")
        my.inputs["From Min"].default_value = -6.0
        my.inputs["From Max"].default_value = 6.0
        mz = nt.nodes.new("ShaderNodeMapRange")
        mz.inputs["From Min"].default_value = -12.0
        mz.inputs["From Max"].default_value = 12.0
        nt.links.new(geom.outputs["Position"], sep.inputs["Vector"])
        nt.links.new(sep.outputs["X"], mx.inputs["Value"])
        nt.links.new(sep.outputs["Y"], my.inputs["Value"])
        nt.links.new(sep.outputs["Z"], mz.inputs["Value"])
        nt.links.new(mx.outputs["Result"], comb.inputs["Red"])
        nt.links.new(my.outputs["Result"], comb.inputs["Green"])
        nt.links.new(mz.outputs["Result"], comb.inputs["Blue"])
        nt.links.new(comb.outputs["Color"], emit.inputs["Color"])
    elif mode == "curvature":
        geom = nt.nodes.new("ShaderNodeNewGeometry")
        ramp = nt.nodes.new("ShaderNodeMapRange")
        ramp.inputs["From Min"].default_value = 0.42
        ramp.inputs["From Max"].default_value = 0.62
        nt.links.new(geom.outputs["Pointiness"], ramp.inputs["Value"])
        nt.links.new(ramp.outputs["Result"], emit.inputs["Color"])
    elif mode == "thickness":
        ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
        ao.samples = 8
        ao.inside = True
        ao.only_local = True
        ao.inputs["Distance"].default_value = 4.5
        nt.links.new(ao.outputs["AO"], emit.inputs["Color"])
    return mat


def _save_image_raw_linear(img: bpy.types.Image, out_path: Path, save_npy: bool = False) -> None:
    """Speichert Blender-Bildpuffer direkt als streng lineare 8-Bit-PNG (oder float32 .npy)
    ohne sRGB/AgX-Gamma-Verfälschung!"""
    w, h = img.size[0], img.size[1]
    buf = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(buf)
    arr = buf.reshape((h, w, 4))[::-1, :, :3]  # Flip Y für PNG, nur RGB
    if save_npy:
        np.save(out_path.with_suffix(".npy"), arr.astype(np.float32))
    u8 = np.clip(np.round(arr * 255.0), 0, 255).astype(np.uint8)
    raw_bin = out_path.with_suffix(".raw")
    u8.tofile(raw_bin)
    code = (
        "import sys, numpy as np; from PIL import Image; "
        "a = np.fromfile(sys.argv[1], dtype=np.uint8).reshape((int(sys.argv[3]), int(sys.argv[2]), 3)); "
        "Image.fromarray(a, 'RGB').save(sys.argv[4], 'PNG', compress_level=4)"
    )
    subprocess.run(["/usr/bin/python3", "-c", code, str(raw_bin), str(w), str(h), str(out_path)], check=True)
    raw_bin.unlink(missing_ok=True)


def _save_mat_state(objs: dict[str, bpy.types.Object]) -> dict[str, tuple[list, np.ndarray]]:
    """Sichert Materialliste UND polygon.material_index (da materials.clear() sonst alle Indizes auf 0 setzt!)."""
    state = {}
    for n in BAKABLE_MESHES:
        me = objs[n].data
        idx = np.empty(len(me.polygons), dtype=np.int32)
        me.polygons.foreach_get("material_index", idx)
        state[n] = (list(me.materials), idx)
    return state


def _restore_mat_state(objs: dict[str, bpy.types.Object], state: dict[str, tuple[list, np.ndarray]]) -> None:
    for n in BAKABLE_MESHES:
        me = objs[n].data
        mats, idx = state[n]
        me.materials.clear()
        for m in mats:
            me.materials.append(m)
        me.polygons.foreach_set("material_index", idx)
        me.update()


def bake_self_pass(
    scene: bpy.types.Scene,
    game_meshes: dict[str, bpy.types.Object],
    pass_name: str,
    res: int,
    emit_mode: str,
    save_npy: bool = False,
) -> Path:
    """Backt pixelgenaue Hilfskarten (MatID, WorldPos, Curvature) DIREKT vom Spielmodell selbst
    (use_selected_to_active=False!) in voller Auflösung – erhält polygon.material_index exakt!"""
    TEX_DIR.mkdir(parents=True, exist_ok=True)
    img = bpy.data.images.new(f"Bake_{pass_name}", width=res, height=res, alpha=False, float_buffer=save_npy)
    img.colorspace_settings.name = "Non-Color"

    old_vt = scene.view_settings.view_transform
    scene.view_settings.view_transform = "Raw"

    saved_state = _save_mat_state(game_meshes)
    temp_mats = []
    for i in range(len(geo.MATERIAL_NAMES)):
        m = _make_emit_shader_for_high(emit_mode, i)
        nt = m.node_tree
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = img
        nt.nodes.active = tex
        temp_mats.append(m)

    for n in BAKABLE_MESHES:
        me = game_meshes[n].data
        _, idx = saved_state[n]
        me.materials.clear()
        for m in temp_mats:
            me.materials.append(m)
        me.polygons.foreach_set("material_index", idx)
        me.update()

    scene.cycles.samples = 1
    scene.render.bake.use_selected_to_active = False
    scene.render.bake.use_clear = False
    scene.render.bake.margin = 16 if res >= 4096 else 10
    scene.render.bake.margin_type = "EXTEND"

    print(f"[BakeSelf] {pass_name} ({res}x{res}, EMIT, mode={emit_mode}) ...")
    for n in BAKABLE_MESHES:
        gm = game_meshes[n]
        bpy.ops.object.select_all(action="DESELECT")
        gm.select_set(True)
        bpy.context.view_layer.objects.active = gm
        bpy.ops.object.bake(type="EMIT")

    out_path = TEX_DIR / f"raw_{pass_name}.png"
    _save_image_raw_linear(img, out_path, save_npy=save_npy)

    scene.render.bake.use_selected_to_active = True
    scene.view_settings.view_transform = old_vt
    _restore_mat_state(game_meshes, saved_state)
    bpy.data.images.remove(img)
    for m in temp_mats:
        bpy.data.materials.remove(m)
    return out_path


def bake_pass(
    scene: bpy.types.Scene,
    high_meshes: dict[str, bpy.types.Object],
    game_meshes: dict[str, bpy.types.Object],
    pass_name: str,
    res: int,
    bake_type: str,
    samples: int,
    high_emit_mode: str | None = None,
    normal_neg_y: bool = False,
) -> Path:
    """Backt eine Karte getrennt je Baugruppe (High -> Game) auf ein gemeinsames Bild."""
    TEX_DIR.mkdir(parents=True, exist_ok=True)
    old_vt = scene.view_settings.view_transform
    scene.view_settings.view_transform = "Raw"
    img = bpy.data.images.new(f"Bake_{pass_name}", width=res, height=res, alpha=False, float_buffer=False)
    img.colorspace_settings.name = "Non-Color"
    # Neutraler Hintergrund (Normal = (0.5, 0.5, 1.0), sonst 0.5)
    if bake_type == "NORMAL":
        bg = np.zeros((res * res, 4), dtype=np.float32)
        bg[:, 0] = 0.5
        bg[:, 1] = 0.5
        bg[:, 2] = 1.0
        bg[:, 3] = 1.0
        img.pixels.foreach_set(bg.ravel())
    target_mat = _make_bake_target_mat(img)

    # Backup original materials AND polygon.material_index!
    saved_game_state = _save_mat_state(game_meshes)
    saved_high_state = _save_mat_state(high_meshes)

    # Assign bake target mat to game meshes
    for n in BAKABLE_MESHES:
        gm = game_meshes[n]
        gm.data.materials.clear()
        gm.data.materials.append(target_mat)

    # Optional emit override on high meshes (erhält material_index!)
    temp_emit_mats = []
    if high_emit_mode is not None:
        temp_emit_mats = [_make_emit_shader_for_high(high_emit_mode, i) for i in range(len(geo.MATERIAL_NAMES))]
        for n in BAKABLE_MESHES:
            hm = high_meshes[n]
            _, hidx = saved_high_state[n]
            hm.data.materials.clear()
            for m in temp_emit_mats:
                hm.data.materials.append(m)
            hm.data.polygons.foreach_set("material_index", hidx)
            hm.data.update()

    scene.cycles.samples = samples
    scene.render.bake.use_clear = False
    scene.render.bake.margin = 16 if res >= 4096 else 10
    if bake_type == "NORMAL":
        scene.render.bake.normal_space = "TANGENT"
        scene.render.bake.normal_r = "POS_X"
        scene.render.bake.normal_g = "NEG_Y" if normal_neg_y else "POS_Y"
        scene.render.bake.normal_b = "POS_Z"

    # Alle anderen Objekte beim jeweiligen Teil-Bake ausblenden (verhindert Fremd-Projektion!)
    all_objs = list(high_meshes.values()) + list(game_meshes.values())
    for o in all_objs:
        o.hide_render = True
        o.hide_viewport = False

    print(f"[Bake] {pass_name} ({res}x{res}, {bake_type}, samples={samples}) ...")
    for n in BAKABLE_MESHES:
        hm = high_meshes[n]
        gm = game_meshes[n]
        hm.hide_render = False
        gm.hide_render = False
        bpy.ops.object.select_all(action="DESELECT")
        hm.select_set(True)
        gm.select_set(True)
        bpy.context.view_layer.objects.active = gm
        bpy.ops.object.bake(type=bake_type)
        hm.hide_render = True
        gm.hide_render = True

    for o in all_objs:
        o.hide_render = False

    out_path = TEX_DIR / f"raw_{pass_name}.png"
    _save_image_raw_linear(img, out_path)
    scene.view_settings.view_transform = old_vt

    # Restore original material slots AND polygon.material_index!
    _restore_mat_state(game_meshes, saved_game_state)
    _restore_mat_state(high_meshes, saved_high_state)

    bpy.data.images.remove(img)
    bpy.data.materials.remove(target_mat)
    for m in temp_emit_mats:
        bpy.data.materials.remove(m)
    return out_path


def synthesize_pbr_textures() -> dict:
    """Erzeugt aus den gebackenen Hochmodell-Karten die finalen 4K PBR-Karten (C, N, ORM, CT)
    mit realistischer, werkstoffgetrennter Alterung im Helldivers-2- & Spare-A01-Maßstab."""
    code = r'''
import json, math, sys
from pathlib import Path
import numpy as np
from PIL import Image

tex_dir = Path(sys.argv[1])
res = 4096

def load_rgb(name, target_res=res):
    im = Image.open(tex_dir / f"raw_{name}.png").convert("RGB")
    if im.size != (target_res, target_res):
        resample = Image.NEAREST if name == "matid" else Image.BILINEAR
        im = im.resize((target_res, target_res), resample)
    return np.asarray(im, dtype=np.float32) / 255.0

n_raw = load_rgb("normal", res)
ao = load_rgb("ao", res)[..., 0]
curv = load_rgb("curvature", res)[..., 0]
thick = load_rgb("thickness", res)[..., 0]
matid_f = load_rgb("matid", res)[..., 0]
pos_npy = tex_dir / "raw_pos.npy"
if pos_npy.exists():
    pos_lo = np.load(pos_npy).astype(np.float32)
    # Bilinear 2x upsample in float32 (0 Quantisierungs-Schachbrett!)
    if pos_lo.shape[0] != res:
        zoom = res // pos_lo.shape[0]
        # Glatte lineare Interpolation je Kanal über PIL Float-Image
        pos_n = np.stack([
            np.asarray(Image.fromarray(pos_lo[..., c], mode="F").resize((res, res), Image.BILINEAR), dtype=np.float32)
            for c in range(3)
        ], axis=-1)
    else:
        pos_n = pos_lo
else:
    pos_n = load_rgb("pos", res)

# Rekonstruiere 3D-Waffenkoordinaten (Blender cm)
px = pos_n[..., 0] * 90.0 - 35.0
py = pos_n[..., 1] * 12.0 - 6.0
pz = pos_n[..., 2] * 24.0 - 12.0

# Direkt aus raw_matid (mit ViewTransform=Raw + Self-Bake: exakt linear (idx+0.5)/8!)
mat_idx = np.clip(np.floor(matid_f * 8.0).astype(np.int32), 0, 7)

# Deterministische isotrope 3D-Value-Noise (keine diagonalen Sinus-Zebrastreifen, 100 % nahtfrei über UV-Grenzen!)
_rng_n = np.random.default_rng(20270102)
_G = 32
_GRID1 = _rng_n.random((_G, _G, _G), dtype=np.float32)
_GRID2 = _rng_n.random((_G, _G, _G), dtype=np.float32)
_GRID3 = _rng_n.random((_G, _G, _G), dtype=np.float32)

def _vnoise3(x, y, z, grid):
    # Periodische trilineare Interpolation mit Smoothstep (schnell & komplett isotrop)
    xi = np.floor(x).astype(np.int32)
    yi = np.floor(y).astype(np.int32)
    zi = np.floor(z).astype(np.int32)
    xf = x - xi
    yf = y - yi
    zf = z - zi
    u = xf * xf * (3.0 - 2.0 * xf)
    v = yf * yf * (3.0 - 2.0 * yf)
    w = zf * zf * (3.0 - 2.0 * zf)
    x0 = xi & (_G - 1); x1 = (x0 + 1) & (_G - 1)
    y0 = yi & (_G - 1); y1 = (y0 + 1) & (_G - 1)
    z0 = zi & (_G - 1); z1 = (z0 + 1) & (_G - 1)
    c000 = grid[x0, y0, z0]; c100 = grid[x1, y0, z0]
    c010 = grid[x0, y1, z0]; c110 = grid[x1, y1, z0]
    c001 = grid[x0, y0, z1]; c101 = grid[x1, y0, z1]
    c011 = grid[x0, y1, z1]; c111 = grid[x1, y1, z1]
    c00 = c000 + (c100 - c000) * u
    c10 = c010 + (c110 - c010) * u
    c01 = c001 + (c101 - c001) * u
    c11 = c011 + (c111 - c011) * u
    c0 = c00 + (c10 - c00) * v
    c1 = c01 + (c11 - c01) * v
    return c0 + (c1 - c0) * w

# Drei isotrope Welt-Skalen (cm-Raum): Makro-Patina, Mittel-Struktur, Fein-Korn
macro_var = np.clip(
    0.58 * _vnoise3(px * 0.24, py * 0.24, pz * 0.24, _GRID1)
    + 0.42 * _vnoise3(px * 0.68, py * 0.68, pz * 0.68, _GRID2),
    0.0, 1.0,
)
fine_var = np.clip(
    0.60 * _vnoise3(px * 1.95, py * 1.95, pz * 1.95, _GRID2)
    + 0.40 * _vnoise3(px * 5.20, py * 5.20, pz * 5.20, _GRID3),
    0.0, 1.0,
)

# Feines glattes 2D-Rauschen (leicht vorgeglättet, damit es auf 400-px-Inseln nicht wie grobes Gusseisen wirkt)
rng = np.random.default_rng(20270103)
micro_raw = rng.normal(0.0, 1.0, (res, res)).astype(np.float32)
micro = (
    0.40 * micro_raw
    + 0.15 * (np.roll(micro_raw, 1, axis=0) + np.roll(micro_raw, -1, axis=0)
              + np.roll(micro_raw, 1, axis=1) + np.roll(micro_raw, -1, axis=1))
)

# Gerichtete Schleifspuren entlang X (Repetier- & Gleitrichtung, isotrop in Y/Z!)
brushed_x = np.clip(
    0.62 * _vnoise3(px * 0.18, py * 16.0, pz * 16.0, _GRID1)
    + 0.38 * _vnoise3(px * 0.45, py * 38.0, pz * 38.0, _GRID3),
    0.0, 1.0,
)

# Echte 3D-Kanten-/Fasen-Erkennung direkt aus der 4K-Hochmodell-Normalenkarte (KEIN Dreiecks-Pointiness-Schmier auf planen Platten!)
nx_raw = n_raw[..., 0] * 2.0 - 1.0
ny_raw = n_raw[..., 1] * 2.0 - 1.0
n_dev = np.sqrt(nx_raw * nx_raw + ny_raw * ny_raw)
dnx = np.abs(np.roll(nx_raw, 2, axis=1) - np.roll(nx_raw, -2, axis=1)) + np.abs(np.roll(nx_raw, 2, axis=0) - np.roll(nx_raw, -2, axis=0))
dny = np.abs(np.roll(ny_raw, 2, axis=1) - np.roll(ny_raw, -2, axis=1)) + np.abs(np.roll(ny_raw, 2, axis=0) - np.roll(ny_raw, -2, axis=0))
n_grad = np.sqrt(dnx * dnx + dny * dny)
# real_bevel ist 0 auf planen Flächen (selbst über lange Diagonal-Dreiecke!) und ~1 auf echten Fasen/Kanten/Senkungen
real_bevel = np.clip((n_dev - 0.055) * 4.5 + (n_grad - 0.08) * 3.8, 0.0, 1.0)
# Materialgrenzen-Saum (z. B. Kante Schutzblech / Rahmen / Schraubensitz)
mat_edge = (
    (mat_idx != np.roll(mat_idx, 2, axis=0)) | (mat_idx != np.roll(mat_idx, -2, axis=0)) |
    (mat_idx != np.roll(mat_idx, 2, axis=1)) | (mat_idx != np.roll(mat_idx, -2, axis=1))
).astype(np.float32)
edge_guard = np.clip(real_bevel + 0.55 * mat_edge, 0.0, 1.0)

# Gezielte physikalische Abnutzungsmasken:
# 1. Exponierte echte Kanten (nur dort wo echte Fase/Kante UND konvex UND nicht verdeckt!)
edge_exp = edge_guard * np.clip((curv - 0.48) * 4.0, 0.0, 1.0) * np.clip((ao - 0.42) * 2.0, 0.0, 1.0)
edge_chip = np.clip((edge_exp * (0.45 + 0.95 * fine_var) - 0.34) * 3.0, 0.0, 1.0)

# 2. Vertiefungsschmutz / Ölfilm strikt in echten Fugen & Ecken (ao < 0.60, nicht auf offenen Flächen!)
crevice_dirt = np.clip((0.60 - ao) * 2.4, 0.0, 1.0)

# 3. Mündungsruß & Hitzezone an Breacher-Kronen (X = 43..51 cm, Z > 3.5 cm)
muzzle_soot = np.clip((px - 44.2) / 5.5, 0.0, 1.0) * (pz > 3.4).astype(np.float32) * (0.55 + 0.45 * macro_var)
breacher_teeth = np.clip((px - 49.4) / 1.4, 0.0, 1.0) * (pz > 3.4).astype(np.float32)
heat_tint = np.exp(-((px - 45.8) ** 2) / 5.5) * (pz > 3.6).astype(np.float32) * 0.42

# 4. Gleit- & Ölabrieb an Repetierführung, Verschluss und Ladeöffnung
slide_zone = (
    ((px > 12.0) & (px < 36.5) & (pz > -0.6) & (pz < 3.45)) |
    ((px > 3.0) & (px < 13.0) & (pz > 5.2) & (pz < 7.8) & (py < -1.5)) |
    ((px > 7.8) & (px < 12.2) & (pz < 0.2) & (pz > -1.6))
).astype(np.float32)
oil_film = crevice_dirt * slide_zone * (0.5 + 0.5 * macro_var)

# 5. Gezielte Handschuh-Politur auf der eigentlichen Griffstelle des Pump-Vorderschafts (X=20..30.5 cm,
# passend zu Mains -6 cm Greifgrenze) und am Pistolengriff – NICHT gleichmäßig über die ganze Länge!
forend_grip_env = np.exp(-((px - 25.2) ** 2) / (2.0 * 4.2 ** 2)) * (pz < 2.6).astype(np.float32)
pistol_grip_env = (((px > -6.6) & (px < 0.2) & (pz < -1.0))).astype(np.float32)
hand_zone = np.clip(forend_grip_env + pistol_grip_env, 0.0, 1.0)
glove_polish = hand_zone * np.clip((ao - 0.50) * 2.4, 0.0, 1.0)

# Initialisiere sRGB BaseColor, Roughness, Metallic
col = np.zeros((res, res, 3), dtype=np.float32)
rough = np.full((res, res), 0.55, dtype=np.float32)
metal = np.zeros((res, res), dtype=np.float32)

# Werkstoff 0: M_Schleuse_SteelDark (ruhiger matt parkerisierter Waffenstahl, ohne Zebra-Streifen!)
m = mat_idx == 0
col[m, 0] = 0.155 + 0.016 * (macro_var[m] - 0.5) + 0.008 * (fine_var[m] - 0.5)
col[m, 1] = 0.166 + 0.016 * (macro_var[m] - 0.5) + 0.008 * (fine_var[m] - 0.5)
col[m, 2] = 0.182 + 0.016 * (macro_var[m] - 0.5) + 0.008 * (fine_var[m] - 0.5)
rough[m] = 0.50 + 0.055 * (fine_var[m] - 0.5) + 0.018 * micro[m]
metal[m] = 0.87
# Blanker Kantenabrieb strikt an echten Fasen & Breacher-Zähnen
e0 = np.clip(edge_chip[m] * 0.50 + breacher_teeth[m] * 0.75 * np.clip(edge_guard[m] + 0.25, 0.0, 1.0), 0.0, 1.0)
col[m] = col[m] * (1.0 - e0[:, None]) + np.array([0.56, 0.58, 0.61]) * e0[:, None]
rough[m] = rough[m] * (1.0 - e0) + 0.28 * e0
metal[m] = metal[m] * (1.0 - e0) + 0.94 * e0
# Hitze-Anlauffarbe & Schmauch an Mündung
ht = heat_tint[m]
col[m, 0] += 0.05 * ht
col[m, 1] += 0.02 * ht
col[m, 2] -= 0.015 * ht
ms = muzzle_soot[m]
col[m] = col[m] * (1.0 - 0.65 * ms[:, None]) + np.array([0.05, 0.048, 0.046]) * (0.65 * ms[:, None])
rough[m] = np.clip(rough[m] + 0.24 * ms, 0.20, 0.92)
metal[m] = metal[m] * (1.0 - 0.55 * ms)

# Werkstoff 1: M_Schleuse_SteelRaw (blanker gebürsteter Funktionsstahl: Verschluss, Schienen, Ladeklappe)
m = mat_idx == 1
b1 = brushed_x[m]
col[m, 0] = 0.56 + 0.12 * b1
col[m, 1] = 0.58 + 0.12 * b1
col[m, 2] = 0.61 + 0.11 * b1
rough[m] = 0.22 + 0.09 * (1.0 - b1) + 0.025 * fine_var[m]
metal[m] = 0.96
# Dunkler Ölfilm in Nuten
of1 = oil_film[m]
col[m] = col[m] * (1.0 - 0.55 * of1[:, None]) + np.array([0.10, 0.095, 0.088]) * (0.55 * of1[:, None])
rough[m] = np.clip(rough[m] - 0.06 * of1, 0.14, 0.52)
metal[m] = metal[m] * (1.0 - 0.30 * of1)

# Werkstoff 2: M_Schleuse_PlateIvory (matte helle Keramik-/Lack-Schutzbleche, Spare A01 / Sturmgewehr!)
# Strikt sauber matt-elfenbein auf allen planen Flächen, feine Kantenabplatzer NUR an echten Fasen (< 3 %)!
m = mat_idx == 2
col[m, 0] = 0.795 + 0.024 * (macro_var[m] - 0.5) - 0.012 * fine_var[m]
col[m, 1] = 0.752 + 0.022 * (macro_var[m] - 0.5) - 0.012 * fine_var[m]
col[m, 2] = 0.675 + 0.018 * (macro_var[m] - 0.5) - 0.010 * fine_var[m]
rough[m] = 0.67 + 0.045 * (fine_var[m] - 0.5) + 0.014 * micro[m]
metal[m] = 0.0  # Intakter Lack/Keramik ist strikt Nichtmetall!
# Feine Kantenabplatzer bis Grundierung & blanker Stahl strikt entlang echter Fasen/Kanten (real_bevel, NIE Diagonal-Dreiecke!)
sharp_edge = np.clip((real_bevel[m] - 0.38) * 2.4, 0.0, 1.0) * np.clip((ao[m] - 0.52) * 2.6, 0.0, 1.0)
ec2 = np.clip((sharp_edge * (0.25 + 1.15 * fine_var[m]) - 0.52) * 3.0, 0.0, 1.0)
primer_m = np.clip(ec2 * 1.10, 0.0, 1.0)
steel_m = np.clip((ec2 - 0.62) * 2.6, 0.0, 1.0)
col[m] = col[m] * (1.0 - primer_m[:, None]) + np.array([0.26, 0.25, 0.23]) * primer_m[:, None]
col[m] = col[m] * (1.0 - steel_m[:, None]) + np.array([0.55, 0.57, 0.59]) * steel_m[:, None]
rough[m] = rough[m] * (1.0 - steel_m) + 0.32 * steel_m
metal[m] = steel_m * 0.88

# Werkstoff 3: M_Schleuse_Polymer (tiefmattes faserverstärktes Anthrazit-Polymer, KEIN Metallglanz!)
m = mat_idx == 3
col[m, 0] = 0.145 + 0.015 * (macro_var[m] - 0.5)
col[m, 1] = 0.152 + 0.015 * (macro_var[m] - 0.5)
col[m, 2] = 0.162 + 0.015 * (macro_var[m] - 0.5)
rough[m] = 0.74 + 0.045 * (fine_var[m] - 0.5) + 0.020 * micro[m] - 0.12 * glove_polish[m]
metal[m] = 0.0
ep3 = edge_exp[m] * 0.18
col[m] = col[m] * (1.0 - ep3[:, None]) + np.array([0.24, 0.25, 0.27]) * ep3[:, None]

# Werkstoff 4: M_Schleuse_Rubber (sehr stumpfes Tiefschwarz-Gummi, strikt Nichtmetall!)
m = mat_idx == 4
col[m, 0] = 0.105 + 0.010 * (macro_var[m] - 0.5)
col[m, 1] = 0.108 + 0.010 * (macro_var[m] - 0.5)
col[m, 2] = 0.114 + 0.010 * (macro_var[m] - 0.5)
rough[m] = 0.86 + 0.04 * (fine_var[m] - 0.5) + 0.020 * micro[m] - 0.06 * glove_polish[m]
metal[m] = 0.0

# Werkstoff 5: M_Schleuse_Brass (gedämpftes gealtertes Messing: Kult-Siegel, Patronenböden, Charm)
m = mat_idx == 5
col[m, 0] = 0.70 + 0.04 * (macro_var[m] - 0.5)
col[m, 1] = 0.55 + 0.035 * (macro_var[m] - 0.5)
col[m, 2] = 0.27 + 0.025 * (macro_var[m] - 0.5)
rough[m] = 0.34 + 0.08 * (fine_var[m] - 0.5) - 0.06 * edge_exp[m]
metal[m] = 0.94
pat = crevice_dirt[m] * 0.60
col[m] = col[m] * (1.0 - pat[:, None]) + np.array([0.22, 0.18, 0.10]) * pat[:, None]
rough[m] = np.clip(rough[m] + 0.24 * pat, 0.20, 0.80)
metal[m] = metal[m] * (1.0 - 0.35 * pat)

# Werkstoff 6: M_Schleuse_ShellRed (mattes gedecktes Signalrot der 12ga-Patronenhülsen, strikt Nichtmetall!)
m = mat_idx == 6
rib = 0.5 + 0.5 * np.sin((px * 28.0 + py * 28.0))
col[m, 0] = 0.54 + 0.035 * (macro_var[m] - 0.5) - 0.025 * rib[m]
col[m, 1] = 0.135 + 0.014 * (macro_var[m] - 0.5)
col[m, 2] = 0.125 + 0.014 * (macro_var[m] - 0.5)
rough[m] = 0.54 + 0.055 * (fine_var[m] - 0.5) + 0.03 * rib[m]
metal[m] = 0.0

# Globale Staub-/Schmutzablagerung strikt in tiefen Vertiefungen (feiner auf Keramikplatten)
dust = crevice_dirt * (0.45 + 0.55 * macro_var)
dust_col = np.array([0.23, 0.21, 0.18], dtype=np.float32)
dust_amt = np.where((mat_idx == 1) | (mat_idx == 5), dust * 0.26, np.where(mat_idx == 2, dust * 0.30, dust * 0.38))
col = col * (1.0 - dust_amt[..., None]) + dust_col * dust_amt[..., None]
rough = np.clip(rough + 0.16 * dust_amt, 0.14, 0.95)
metal = np.clip(metal * (1.0 - 0.45 * dust_amt), 0.0, 1.0)
col = np.clip(col, 0.02, 0.96)

# Feine Mikro-Normalen-Modulation je Werkstoff (bleibt DirectX -Y! Fein dosiert ohne grobe Orangenhaut!)
nx = nx_raw
ny = ny_raw
nz = np.clip(n_raw[..., 2] * 2.0 - 1.0, 0.05, 1.0)

g_amp = np.zeros((res, res), dtype=np.float32)
g_amp[mat_idx == 0] = 0.0075  # Feiner parkerisierter Phosphat-Stahl
g_amp[mat_idx == 1] = 0.0055  # Gebürsteter Funktionsstahl
g_amp[mat_idx == 2] = 0.0040  # Feine matte Keramik-Pulverbeschichtung (keine Orangenhaut!)
g_amp[mat_idx == 3] = 0.0140  # Faser-Polymer-Narbung
g_amp[mat_idx == 4] = 0.0210  # Stumpfes Gummi-Stippling
g_amp[mat_idx == 5] = 0.0050  # Gealtertes Messing
g_amp[mat_idx == 6] = 0.0110  # Gerippte 12ga-Hülse

# Gerichtete Streifen auf SteelRaw, körniges Rauschen auf Polymer/Rubber
dx_n = np.roll(micro, 1, axis=1) - np.roll(micro, -1, axis=1)
dy_n = np.roll(micro, 1, axis=0) - np.roll(micro, -1, axis=0)
nx_out = nx + dx_n * g_amp
ny_out = ny + dy_n * g_amp
nlen = np.sqrt(nx_out * nx_out + ny_out * ny_out + nz * nz) + 1e-8
n_final = np.stack([0.5 + 0.5 * (nx_out / nlen), 0.5 + 0.5 * (ny_out / nlen), 0.5 + 0.5 * (nz / nlen)], axis=-1)
n_final = np.clip(n_final, 0.0, 1.0)

# Packe ORM (R=AO, G=Roughness, B=Metallic) & CT (R=Curvature, G=Thickness, B=WearMask)
wear_mask = np.clip(edge_chip * 0.6 + oil_film * 0.4 + muzzle_soot * 0.5, 0.0, 1.0)
orm = np.stack([np.clip(ao, 0.0, 1.0), rough, metal], axis=-1)
ct = np.stack([np.clip(curv, 0.0, 1.0), np.clip(thick, 0.0, 1.0), wear_mask], axis=-1)

def save_png(arr, fname):
    u8 = np.clip(np.round(arr * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(u8, mode="RGB").save(tex_dir / fname, "PNG", compress_level=6)

save_png(col, "T_Schleuse_C.png")
save_png(n_final, "T_Schleuse_N.png")
save_png(orm, "T_Schleuse_ORM.png")
save_png(ct, "T_Schleuse_CT.png")

stats = {}
for idx, name in enumerate(["SteelDark", "SteelRaw", "PlateIvory", "Polymer", "Rubber", "Brass", "ShellRed"]):
    mask = mat_idx == idx
    if mask.any():
        stats[name] = {
            "pixels": int(mask.sum()),
            "roughness_mean": round(float(rough[mask].mean()), 3),
            "metallic_mean": round(float(metal[mask].mean()), 3),
            "ao_mean": round(float(ao[mask].mean()), 3),
        }
assert len(stats) == 7, f"Nicht alle 7 Werkstoffe in raw_matid vorhanden: {list(stats.keys())}"
print(json.dumps(stats, indent=2))
'''
    res = subprocess.run(["/usr/bin/python3", "-c", code, str(TEX_DIR)], check=True, capture_output=True, text=True)
    print("=== PBR SYNTHESIS STATS ===")
    print(res.stdout)
    return json.loads(res.stdout)


def assign_pbr_materials(game_meshes: dict[str, bpy.types.Object], use_normals: bool = True) -> None:
    """Bindet die 4K gebackenen Karten an die 8 getrennten Materialplätze für die HDRI-Prüfung.
    Wichtig: T_Schleuse_N.png ist DirectX (-Y) für Unreal 5.9 -> im Blender-Vorschaushader
    wird Grün einmal invertiert (1 - G), damit das Streiflicht in Cycles exakt stimmt."""
    img_c = bpy.data.images.load(str(TEX_DIR / "T_Schleuse_C.png"), check_existing=True)
    img_c.colorspace_settings.name = "sRGB"
    img_n = bpy.data.images.load(str(TEX_DIR / "T_Schleuse_N.png"), check_existing=True)
    img_n.colorspace_settings.name = "Non-Color"
    img_orm = bpy.data.images.load(str(TEX_DIR / "T_Schleuse_ORM.png"), check_existing=True)
    img_orm.colorspace_settings.name = "Non-Color"

    for idx, mname in enumerate(geo.MATERIAL_NAMES):
        mat = bpy.data.materials.get(mname) or bpy.data.materials.new(mname)
        mat.use_nodes = True
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

        if mname == "M_Ammo_Schleuse":
            # 6-Schuss-Balken (Fill = 5/6 = 0.833 für realistische Vorschau, UV0.x < Fill)
            uv = nt.nodes.new("ShaderNodeTexCoord")
            sep = nt.nodes.new("ShaderNodeSeparateXYZ")
            cmp = nt.nodes.new("ShaderNodeMath")
            cmp.operation = "LESS_THAN"
            fill_val = nt.nodes.new("ShaderNodeValue")
            fill_val.name = "Fill"
            fill_val.outputs[0].default_value = 5.0 / 6.0
            nt.links.new(uv.outputs["UV"], sep.inputs["Vector"])
            nt.links.new(sep.outputs["X"], cmp.inputs[0])
            nt.links.new(fill_val.outputs[0], cmp.inputs[1])
            mix = nt.nodes.new("ShaderNodeMix")
            mix.data_type = "RGBA"
            mix.inputs[6].default_value = (0.015, 0.018, 0.022, 1.0)
            mix.inputs[7].default_value = (1.0, 0.24, 0.03, 1.0)
            nt.links.new(cmp.outputs["Value"], mix.inputs["Factor"])
            bsdf.inputs["Base Color"].default_value = (0.015, 0.018, 0.022, 1.0)
            bsdf.inputs["Roughness"].default_value = 0.08
            nt.links.new(mix.outputs[2], bsdf.inputs["Emission Color"])
            bsdf.inputs["Emission Strength"].default_value = 3.2
            continue

        tex_c = nt.nodes.new("ShaderNodeTexImage")
        tex_c.image = img_c
        tex_orm = nt.nodes.new("ShaderNodeTexImage")
        tex_orm.image = img_orm
        sep_orm = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(tex_orm.outputs["Color"], sep_orm.inputs["Color"])

        # Subtile AO-Multiplikation auf BaseColor (für tiefere Fugen im Studio/HDRI)
        mix_ao = nt.nodes.new("ShaderNodeMix")
        mix_ao.data_type = "RGBA"
        mix_ao.blend_type = "MULTIPLY"
        mix_ao.inputs["Factor"].default_value = 0.35
        nt.links.new(tex_c.outputs["Color"], mix_ao.inputs[6])
        nt.links.new(sep_orm.outputs["Red"], mix_ao.inputs[7])
        nt.links.new(mix_ao.outputs[2], bsdf.inputs["Base Color"])
        nt.links.new(sep_orm.outputs["Green"], bsdf.inputs["Roughness"])
        nt.links.new(sep_orm.outputs["Blue"], bsdf.inputs["Metallic"])

        if "Specular IOR Level" in bsdf.inputs:
            # Matte Nichtmetalle (Polymer/Gummi/Keramik) mit realistischem niedrigem Dielektrikum-Reflex
            bsdf.inputs["Specular IOR Level"].default_value = 0.25 if idx in (3, 4) else 0.45

        if use_normals:
            tex_n = nt.nodes.new("ShaderNodeTexImage")
            tex_n.image = img_n
            sep_n = nt.nodes.new("ShaderNodeSeparateColor")
            inv_g = nt.nodes.new("ShaderNodeMath")
            inv_g.operation = "SUBTRACT"
            inv_g.inputs[0].default_value = 1.0
            comb_n = nt.nodes.new("ShaderNodeCombineColor")
            nmap = nt.nodes.new("ShaderNodeNormalMap")
            nmap.inputs["Strength"].default_value = 1.0
            nt.links.new(tex_n.outputs["Color"], sep_n.inputs["Color"])
            nt.links.new(sep_n.outputs["Red"], comb_n.inputs["Red"])
            nt.links.new(sep_n.outputs["Green"], inv_g.inputs[1])
            nt.links.new(inv_g.outputs["Value"], comb_n.inputs["Green"])
            nt.links.new(sep_n.outputs["Blue"], comb_n.inputs["Blue"])
            nt.links.new(comb_n.outputs["Color"], nmap.inputs["Color"])
            nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])


def rig_and_animate(arm: bpy.types.Object, game_meshes: dict[str, bpy.types.Object]) -> dict[str, bpy.types.Action]:
    """Bindet alle 9 Meshes an die 8 Knochen und erzeugt exakte Fire- (19) & Reload- (73) Clips."""
    for mname, obj in game_meshes.items():
        bname = geo.MESH_TO_BONE[mname]
        obj.vertex_groups.clear()
        vg = obj.vertex_groups.new(name=bname)
        vg.add(range(len(obj.data.vertices)), 1.0, "REPLACE")
        obj.parent = arm
        mod = obj.modifiers.new("Armature", "ARMATURE")
        mod.object = arm

    def eval_pose(t: float, clip: str) -> dict[str, Matrix]:
        d = {k: Matrix.Identity(4) for k in geo.BONE_HEADS}
        if clip == "Fire":
            u = float(np.interp(t, [0.0, 0.17, 0.34, 0.52], [0.0, 0.0, 1.0, 0.0]))
            pull = float(np.interp(t, [0.0, 2.0 / 30.0, 0.17], [0.0, 1.0, 0.0]))
            pivot = Matrix.Translation(geo.BONE_HEADS["trigger"])
            d["trigger"] = pivot @ Matrix.Rotation(0.23 * pull, 4, "Y") @ pivot.inverted()
        else:
            u = float(np.interp(t, [0.0, 1.74, 1.98, 2.25], [0.0, 0.0, 1.0, 0.0]))
            travel = float(np.interp(t, [0.0, 0.36, 0.66, 0.96, 1.26, 1.56], [0.0, 0.0, 0.52, 1.0, 0.54, 0.0]))
            travel = travel * travel * (3.0 - 2.0 * travel)
            side = max(0.0, 2.0 * travel - 1.0)
            d["magazine"] = Matrix.Translation((0.0, 5.6 * (side ** 2), -16.2 * travel))
        d["bolt"] = Matrix.Translation((-geo.PUMP_TRAVEL_CM * u * u * (3.0 - 2.0 * u), 0.0, 0.0))
        return d

    actions = {}
    for clip, n_frames in [("Fire", 19), ("Reload", 73)]:
        act = bpy.data.actions.new(f"AS_Schleuse_{clip}")
        arm.animation_data_create()
        arm.animation_data.action = act
        for f in range(n_frames):
            t = f / 30.0
            pose = eval_pose(t, clip)
            for bname, mat_w in pose.items():
                pb = arm.pose.bones[bname]
                # Bone local matrix = rest_inv @ mat_w @ rest
                rest = pb.bone.matrix_local
                pb.matrix_basis = rest.inverted() @ mat_w @ rest
                pb.keyframe_insert(data_path="location", frame=f)
                pb.keyframe_insert(data_path="rotation_quaternion", frame=f)
                pb.keyframe_insert(data_path="scale", frame=f)
        actions[clip] = act

    # Zurück auf Ruhepose
    arm.animation_data.action = None
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix.Identity(4)
    return actions


def export_fbx_local_and_verify(
    scene: bpy.types.Scene,
    arm: bpy.types.Object,
    game_meshes: dict[str, bpy.types.Object],
    actions: dict[str, bpy.types.Action],
) -> dict:
    """Exportiert lokal nach ~/.local/share/down-comes-heaven/schrotflinte-v2/fbx/ (OHNE Bildpfade,
    OHNE art-source/export/schleuse/ anzufassen) und führt einen vollständigen Leer-Szenen-Rückimport durch."""
    FBX_DIR.mkdir(parents=True, exist_ok=True)
    # Temporär leere Platzhalter-Materialien ohne Image-Nodes für FBX-Export (keine Bildpfade im FBX!)
    saved_nodes = {}
    for mname in geo.MATERIAL_NAMES:
        mat = bpy.data.materials[mname]
        saved_nodes[mname] = mat.node_tree.copy() if mat.use_nodes else None
        mat.use_nodes = True
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    for o in game_meshes.values():
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm

    sk_path = FBX_DIR / "SK_Schleuse_v2.fbx"
    bpy.ops.export_scene.fbx(
        filepath=str(sk_path),
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        add_leaf_bones=False,
        bake_anim=False,
        path_mode="STRIP",
        embed_textures=False,
        use_mesh_modifiers=False,
        mesh_smooth_type="FACE",
        axis_forward="-Y",
        axis_up="Z",
        global_scale=1.0,
    )

    anim_paths = {}
    for clip, n_frames in [("Fire", 19), ("Reload", 73)]:
        arm.animation_data.action = actions[clip]
        scene.frame_start = 0
        scene.frame_end = n_frames - 1
        scene.render.fps = 30
        ap = FBX_DIR / f"AS_Schleuse_{clip}.fbx"
        bpy.ops.object.select_all(action="DESELECT")
        arm.select_set(True)
        bpy.context.view_layer.objects.active = arm
        bpy.ops.export_scene.fbx(
            filepath=str(ap),
            use_selection=True,
            object_types={"ARMATURE"},
            add_leaf_bones=False,
            bake_anim=True,
            bake_anim_use_all_bones=True,
            bake_anim_use_nla_strips=False,
            bake_anim_use_all_actions=False,
            bake_anim_simplify_factor=0.0,
            axis_forward="-Y",
            axis_up="Z",
            global_scale=1.0,
        )
        anim_paths[clip] = ap

    arm.animation_data.action = None
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix.Identity(4)

    # Rückimportprüfung in separatem Subprozess mit komplett leerer Blender-Szene!
    verify_script = r'''
import json, sys
from pathlib import Path
import bpy

sk_path, fire_path, reload_path = map(Path, sys.argv[sys.argv.index("--") + 1:])
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(sk_path))

arms = [o for o in bpy.data.objects if o.type == "ARMATURE"]
meshes = {o.name: o for o in bpy.data.objects if o.type == "MESH"}
assert len(arms) == 1, f"Erwartet 1 Armature, gefunden {len(arms)}"
arm = arms[0]
bones = {b.name: (b.parent.name if b.parent else None) for b in arm.data.bones}

# UV- und Material-Prüfung auf rückimportierten Meshes
flat_tris = 0
oob = 0
tot_tris = 0
mat_names = set()
mesh_report = {}
for mname, obj in sorted(meshes.items()):
    me = obj.data
    me.calc_loop_triangles()
    uv_l = me.uv_layers.active
    m_flat = 0
    if uv_l:
        uvs = uv_l.data
        for lt in me.loop_triangles:
            tot_tris += 1
            u0, u1, u2 = uvs[lt.loops[0]].uv, uvs[lt.loops[1]].uv, uvs[lt.loops[2]].uv
            for u in (u0, u1, u2):
                if u.x < -1e-3 or u.x > 1.001 or u.y < -1e-3 or u.y > 1.001:
                    oob += 1
            area = 0.5 * abs((u1.x - u0.x) * (u2.y - u0.y) - (u2.x - u0.x) * (u1.y - u0.y))
            if area < 1e-10:
                flat_tris += 1
                m_flat += 1
    slots = [m.name.split(".")[0] for m in me.materials if m]
    mat_names.update(slots)
    vgroups = [vg.name for vg in obj.vertex_groups]
    mesh_report[mname] = {
        "triangles": len(me.loop_triangles),
        "flat_uv_tris": m_flat,
        "materials_used": sorted({slots[p.material_index] for p in me.polygons if p.material_index < len(slots)}),
        "vertex_groups": vgroups,
    }

embedded_images = [im.name for im in bpy.data.images if im.filepath]

# Animations-Rückimport prüfen
anim_report = {}
for label, ap in [("Fire", fire_path), ("Reload", reload_path)]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(ap))
    acts = list(bpy.data.actions)
    assert len(acts) >= 1, f"Keine Action in {ap}"
    act = acts[0]
    f0, f1 = act.frame_range
    # Prüfe maximalen Bolt-Rücklauf
    a_obj = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
    a_obj.animation_data_create()
    a_obj.animation_data.action = act
    bolt_xs = []
    for f in range(int(round(f0)), int(round(f1)) + 1):
        bpy.context.scene.frame_set(f)
        pb = a_obj.pose.bones["bolt"]
        # Welt-Differenz zur Ruhepose
        d = (pb.matrix.translation - pb.bone.matrix_local.translation)
        bolt_xs.append(d.x)
    anim_report[label] = {
        "file_bytes": ap.stat().st_size,
        "frames": int(round(f1 - f0)) + 1,
        "bolt_min_x_cm": round(min(bolt_xs), 4),
        "bolt_max_x_cm": round(max(bolt_xs), 4),
    }

report = {
    "fbx_bytes": sk_path.stat().st_size,
    "bones_count": len(bones),
    "bones_hierarchy": bones,
    "meshes_count": len(meshes),
    "triangles_total": tot_tris,
    "flat_uv_tris": flat_tris,
    "out_of_bounds_uv_corners": oob,
    "embedded_image_paths": embedded_images,
    "material_slots_sorted": sorted(mat_names),
    "meshes": mesh_report,
    "animations": anim_report,
}
print("ROUNDTRIP_JSON_START")
print(json.dumps(report, indent=2))
print("ROUNDTRIP_JSON_END")
'''
    tmp_verify = LOCAL_ROOT / "_verify_fbx.py"
    tmp_verify.write_text(verify_script, encoding="utf-8")
    proc = subprocess.run(
        ["blender", "-b", "--factory-startup", "--threads", "2", "--python-exit-code", "1", "-P", str(tmp_verify), "--", str(sk_path), str(anim_paths["Fire"]), str(anim_paths["Reload"])],
        check=True,
        capture_output=True,
        text=True,
    )
    tmp_verify.unlink(missing_ok=True)
    raw_out = proc.stdout
    jtxt = raw_out.split("ROUNDTRIP_JSON_START")[1].split("ROUNDTRIP_JSON_END")[0].strip()
    roundtrip = json.loads(jtxt)

    # Restore PBR shaders for HDRI rendering!
    assign_pbr_materials(game_meshes, use_normals=True)
    return roundtrip


def write_material_json(pbr_stats: dict) -> Path:
    """Schreibt die Material- und Texturzuordnung für Unreal 5.9 (ohne private Pfade)."""
    data = {
        "asset": "SK_Schleuse_v2",
        "item_id": "schrotflinte",
        "display_name": "Door Opener (04 Schleuse)",
        "resolution_local_px": BAKE_RES,
        "recommended_game_import_px": 2048,
        "normal_format": "DirectX (-Y)",
        "textures": {
            "BaseColor": {"file": "T_Schleuse_C.png", "colorspace": "sRGB", "channels": "RGB"},
            "Normal": {"file": "T_Schleuse_N.png", "colorspace": "Linear", "channels": "RGB (DirectX -Y)"},
            "ORM": {"file": "T_Schleuse_ORM.png", "colorspace": "Linear", "channels": {"R": "AmbientOcclusion", "G": "Roughness", "B": "Metallic"}},
            "CT": {"file": "T_Schleuse_CT.png", "colorspace": "Linear", "channels": {"R": "Curvature", "G": "Thickness (baked inside-AO)", "B": "WearContactMask"}},
        },
        "shared_detail_maps_plan": {
            "steel_micro": {"tile_scale": 14.0, "strength": 0.25},
            "polymer_grain": {"tile_scale": 18.0, "strength": 0.35},
            "rubber_stipple": {"tile_scale": 22.0, "strength": 0.40},
            "ceramic_matte": {"tile_scale": 12.0, "strength": 0.20},
        },
        "materials": {
            "M_Schleuse_SteelDark": {"role": "Parkerisierter Waffenstahl (Systemkasten, Läufe, Hitzeschild, Breacher)", "metallic_nominal": 0.88, "roughness_range": [0.44, 0.58], "measured": pbr_stats.get("SteelDark", {})},
            "M_Schleuse_SteelRaw": {"role": "Blanker gebürsteter Funktionsstahl (Verschluss, Repetierschienen, Ladeklappe, Kammer)", "metallic_nominal": 0.96, "roughness_range": [0.20, 0.35], "measured": pbr_stats.get("SteelRaw", {})},
            "M_Schleuse_PlateIvory": {"role": "Matte helle Keramik-Schutzbleche im Stil von Spare A01 & Sturmgewehr", "metallic_nominal": 0.0, "roughness_range": [0.58, 0.72], "edge_chip_steel": True, "measured": pbr_stats.get("PlateIvory", {})},
            "M_Schleuse_Polymer": {"role": "Mattes faserverstärktes Anthrazit-Polymer (Pumpgriff, Kolben, Griffkern, Kassettenschuh)", "metallic_nominal": 0.0, "roughness_range": [0.62, 0.78], "measured": pbr_stats.get("Polymer", {})},
            "M_Schleuse_Rubber": {"role": "Tiefmattes Gummi (belüftete Schaftkappe, Griff-Einlagen)", "metallic_nominal": 0.0, "roughness_range": [0.78, 0.90], "measured": pbr_stats.get("Rubber", {})},
            "M_Schleuse_Brass": {"role": "Gedämpftes gealtertes Messing (Kult-Siegel-Emblem, Patronenböden, Charm-Öse)", "metallic_nominal": 0.94, "roughness_range": [0.30, 0.44], "measured": pbr_stats.get("Brass", {})},
            "M_Schleuse_ShellRed": {"role": "Mattes gedecktes Signalrot (12-Gauge-Patronenhülsen, Kassetten-Indikatoren)", "metallic_nominal": 0.0, "roughness_range": [0.48, 0.58], "measured": pbr_stats.get("ShellRed", {})},
            "M_Ammo_Schleuse": {"role": "Munitionsbalken hinter dunklem Glas (Fill = saturate(rounds/6), UV0.x < Fill)", "parameter": "Fill", "capacity": 6, "emissive": True},
        },
        "ue_shader_notes": [
            "T_Schleuse_N.png liegt bereits im DirectX-Format (-Y) vor; in Unreal Normal Map Compression (BC5) ohne erneutes FlipGreen verwenden.",
            "ORM und CT linear (sRGB aus), BaseColor in sRGB.",
            "Keine Bildpfade im FBX; Materialzuordnung erfolgt über diese JSON.",
        ],
    }
    p = OUT_DOCS / "schleuse_v2_materialien.json"
    p.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return p


def setup_hdri_studio(scene: bpy.types.Scene, hdri_mode: bool = True) -> bpy.types.Object:
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 36 if hdri_mode else 24
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 6 if hdri_mode else 4
    scene.cycles.diffuse_bounces = 3
    scene.cycles.glossy_bounces = 3
    scene.render.resolution_x = 1920
    scene.render.resolution_y = 1080
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.render.use_stamp = False
    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass

    # Bestehende Lichter entfernen
    for o in list(bpy.data.objects):
        if o.type == "LIGHT":
            bpy.data.objects.remove(o, do_unlink=True)

    world = bpy.data.worlds.get("HDRIWorld") or bpy.data.worlds.new("HDRIWorld")
    scene.world = world
    world.use_nodes = True
    wn = world.node_tree.nodes
    wn.clear()
    w_out = wn.new("ShaderNodeOutputWorld")

    if hdri_mode and HDRI_PATH.exists():
        # Echte Tageslicht-HDRI (courtyard.exr, CC0 in Blender) für Reflexionen + ruhiger Hintergrund für Kamera
        tc = wn.new("ShaderNodeTexCoord")
        mp = wn.new("ShaderNodeMapping")
        mp.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(145.0))
        env = wn.new("ShaderNodeTexEnvironment")
        env.image = bpy.data.images.load(str(HDRI_PATH), check_existing=True)
        bg_env = wn.new("ShaderNodeBackground")
        bg_env.inputs["Strength"].default_value = 1.15

        bg_cam = wn.new("ShaderNodeBackground")
        bg_cam.inputs["Color"].default_value = (0.095, 0.105, 0.12, 1.0)
        bg_cam.inputs["Strength"].default_value = 0.85

        lp = wn.new("ShaderNodeLightPath")
        mix_sh = wn.new("ShaderNodeMixShader")
        world.node_tree.links.new(tc.outputs["Generated"], mp.inputs["Vector"])
        world.node_tree.links.new(mp.outputs["Vector"], env.inputs["Vector"])
        world.node_tree.links.new(env.outputs["Color"], bg_env.inputs["Color"])
        world.node_tree.links.new(lp.outputs["Is Camera Ray"], mix_sh.inputs["Fac"])
        world.node_tree.links.new(bg_env.outputs["Background"], mix_sh.inputs[1])
        world.node_tree.links.new(bg_cam.outputs["Background"], mix_sh.inputs[2])
        world.node_tree.links.new(mix_sh.outputs["Shader"], w_out.inputs["Surface"])

        # Dezentes Streiflicht zur Kontrolle von Metall/Rauheit/Normalenrichtung
        lights = [
            ("Rim_Raking", (42.0, -72.0, 58.0), (10.0, 0.0, 2.0), 22000.0, (1.0, 0.95, 0.88), 44.0, 18.0),
            ("Rim_Left", (-12.0, 74.0, 48.0), (6.0, 0.0, 2.5), 18000.0, (0.86, 0.92, 1.0), 46.0, 20.0),
        ]
    else:
        bg = wn.new("ShaderNodeBackground")
        bg.inputs["Color"].default_value = (0.13, 0.145, 0.165, 1.0)
        bg.inputs["Strength"].default_value = 0.72
        world.node_tree.links.new(bg.outputs["Background"], w_out.inputs["Surface"])
        lights = [
            ("Key_R", (35.0, -78.0, 62.0), (10.0, 0.0, 3.0), 48000.0, (1.0, 0.96, 0.90), 52.0, 26.0),
            ("Key_L", (18.0, 78.0, 52.0), (10.0, 0.0, 3.0), 36000.0, (0.86, 0.93, 1.0), 50.0, 24.0),
            ("Rim_T", (-25.0, -18.0, 88.0), (12.0, 0.0, 5.0), 40000.0, (0.95, 0.97, 1.0), 70.0, 18.0),
        ]

    for lname, pos, tgt, energy, color, sx, sy in lights:
        ld = bpy.data.lights.new(lname, "AREA")
        ld.energy = energy
        ld.color = color
        ld.shape = "RECTANGLE"
        ld.size = sx
        ld.size_y = sy
        lo = bpy.data.objects.new(lname, ld)
        scene.collection.objects.link(lo)
        lo.location = Vector(pos)
        lo.rotation_euler = (Vector(tgt) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()

    cam_obj = scene.camera
    if cam_obj is None:
        cam_data = bpy.data.cameras.new("Cam")
        cam_data.clip_start = 0.5
        cam_data.clip_end = 2500.0
        cam_obj = bpy.data.objects.new("Cam", cam_data)
        scene.collection.objects.link(cam_obj)
        scene.camera = cam_obj
    return cam_obj


def point_cam(cam: bpy.types.Object, pos: tuple[float, float, float], tgt: tuple[float, float, float], lens: float = 55.0) -> None:
    cam.data.type = "PERSP"
    cam.data.lens = lens
    cam.location = Vector(pos)
    cam.rotation_euler = (Vector(tgt) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()


def save_webp_clean(png_path: Path, webp_path: Path, quality: int = 90) -> None:
    code = (
        "from PIL import Image; import sys; "
        "im = Image.open(sys.argv[1]).convert('RGB'); "
        "im.save(sys.argv[2], 'WEBP', quality=int(sys.argv[3]), method=6)"
    )
    subprocess.run(["/usr/bin/python3", "-c", code, str(png_path), str(webp_path), str(quality)], check=True)


def render_shot(scene: bpy.types.Scene, slug: str) -> Path:
    PNG_DIR.mkdir(parents=True, exist_ok=True)
    WEBP_DIR.mkdir(parents=True, exist_ok=True)
    png_path = PNG_DIR / f"{slug}.png"
    webp_path = WEBP_DIR / f"{slug}.webp"
    scene.render.filepath = str(png_path)
    bpy.ops.render.render(write_still=True)
    save_webp_clean(png_path, webp_path)
    return webp_path


def make_neutral_clay() -> bpy.types.Material:
    mat = bpy.data.materials.new("Clay_NoNormal")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (0.45, 0.46, 0.48, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.56
    bsdf.inputs["Metallic"].default_value = 0.0
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = 0.35
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.samples = 8
    ao.inputs["Distance"].default_value = 3.0
    mix = nt.nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.blend_type = "MULTIPLY"
    mix.inputs["Factor"].default_value = 0.32
    mix.inputs[6].default_value = (0.46, 0.47, 0.49, 1.0)
    nt.links.new(ao.outputs["AO"], mix.inputs[7])
    nt.links.new(mix.outputs[2], bsdf.inputs["Base Color"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def make_wire_mat() -> bpy.types.Material:
    mat = bpy.data.materials.new("Wire_Dark")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (0.04, 0.045, 0.055, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.85
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def main() -> None:
    LOCAL_ROOT.mkdir(parents=True, exist_ok=True)
    TEX_DIR.mkdir(parents=True, exist_ok=True)

    # Schneller Nachlauf: nur 4K-PBR-Synthese + 6 HDRI-Prüfbilder aus gespeicherter .blend (ohne Geometrie-/Bake-/FBX-Wiederholung)
    if "--retex-only" in sys.argv:
        if "--skip-synth" not in sys.argv:
            print("=== [Retex-Only] Synthetisiere 4K PBR-Karten neu & rendere nur die 6 HDRI-Bilder ===")
            pbr_stats = synthesize_pbr_textures()
            write_material_json(pbr_stats)
            for jpath in (OUT_DOCS / "schleuse_v2_rueckimport.json", LOCAL_ROOT / "schleuse_v2_checks.json"):
                if jpath.exists():
                    d = json.loads(jpath.read_text(encoding="utf-8"))
                    d["pbr_stats"] = pbr_stats
                    jpath.write_text(json.dumps(d, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        else:
            print("=== [Retex-Only / Skip-Synth] Lade frisch erzeugte 4K PBR-Karten & rendere nur die 6 HDRI-Bilder ===")
        bpy.ops.wm.open_mainfile(filepath=str(LOCAL_ROOT / "schleuse_v2_komplett.blend"))
        scene = bpy.context.scene
        for im in bpy.data.images:
            if im.filepath:
                try:
                    im.reload()
                except Exception:
                    pass
        game_meshes = {o.name: o for o in bpy.data.collections["Schleuse_v2_Game"].objects if o.type == "MESH"}
        arm = bpy.data.objects["SK_Schleuse"]
        assign_pbr_materials(game_meshes, use_normals=True)
        cam = setup_hdri_studio(scene, hdri_mode=True)
        point_cam(cam, (74.0, -112.0, 32.0), (8.5, 0.0, 0.8), lens=52.0)
        render_shot(scene, "schrotflinte-v2-gesamt-hdri")
        point_cam(cam, (50.0, 124.0, 30.0), (8.5, 0.0, 0.8), lens=50.0)
        render_shot(scene, "schrotflinte-v2-links-hdri")
        point_cam(cam, (118.0, -168.0, 44.0), (8.5, 0.0, 0.5), lens=50.0)
        render_shot(scene, "schrotflinte-v2-2m-hdri")
        point_cam(cam, (26.0, -44.0, -3.5), (14.0, -1.0, 2.2), lens=56.0)
        render_shot(scene, "schrotflinte-v2-detail-50cm-rechts-hdri")
        point_cam(cam, (-14.0, 46.0, 8.0), (-2.0, 1.5, 2.2), lens=56.0)
        render_shot(scene, "schrotflinte-v2-detail-50cm-links-hdri")
        pb_bolt = arm.pose.bones["bolt"]
        rest = pb_bolt.bone.matrix_local
        pb_bolt.matrix_basis = rest.inverted() @ Matrix.Translation((-geo.PUMP_TRAVEL_CM, 0.0, 0.0)) @ rest
        bpy.context.view_layer.update()
        point_cam(cam, (25.0, -44.0, 7.0), (13.0, -1.0, 3.0), lens=58.0)
        render_shot(scene, "schrotflinte-v2-pump-hinten-hdri")
        pb_bolt.matrix_basis = Matrix.Identity(4)
        bpy.context.view_layer.update()
        print("RETEX-ONLY FERTIG:", LOCAL_ROOT)
        return

    scene = reset_scene()

    col_high = bpy.data.collections.new("Schleuse_v2_High")
    col_game = bpy.data.collections.new("Schleuse_v2_Game")
    scene.collection.children.link(col_high)
    scene.collection.children.link(col_game)

    print("=== [1/6] Baue Hochmodell ===")
    high_meshes = geo.build_weapon(col_high, detail="high")
    high_tris = sum(len(o.data.loop_triangles) or (o.data.calc_loop_triangles() or len(o.data.loop_triangles)) for o in high_meshes.values())
    print(f"[HighPoly] Gesamt-Dreiecke: {high_tris}")

    print("=== [2/6] Baue Spielmodell ===")
    game_meshes = geo.build_weapon(col_game, detail="game")
    ensure_game_tri_budget(game_meshes)
    for name in BAKABLE_MESHES:
        clean_mesh_for_uv(game_meshes[name])
    geom_checks = geo.verify_geometry(game_meshes)
    print("=== GAME GEOMETRY CHECKS ===")
    print(json.dumps(geom_checks, indent=2))
    assert not geom_checks["pump_overlaps"], f"Pump-Kollision erkannt: {geom_checks['pump_overlaps']}"
    assert geom_checks["inside_pickup_collision"], "Spielmodell überschreitet pickup_collision!"

    # Prüfe Quad-Topologie am Hitzeschild (indirekt über N-Gon-Zählung auf Schleuse_Body im Hitzeschild-Bereich)
    uv_checks = unwrap_game_meshes(game_meshes)
    print("=== UV AUDIT ===")
    print(json.dumps(uv_checks, indent=2))
    assert uv_checks["flat_uv_tris"] == 0, f"Flache UV-Dreiecke gefunden: {uv_checks['flat_uv_tris']}"
    assert uv_checks["out_of_bounds_uv_corners"] == 0, "UVs außerhalb 0..1!"

    reuse_geom_bakes = "--reuse-geom-bakes" in sys.argv
    print("=== [3/6] Backe 4K Karten (High -> Game für Normal/AO/Thickness, Self-Bake für exakte MatID/Pos/Curvature) ===")
    setup_bake_cycles(scene)
    if not (reuse_geom_bakes and (TEX_DIR / "raw_normal.png").exists() and (TEX_DIR / "raw_ao.png").exists() and (TEX_DIR / "raw_thickness.png").exists()):
        bake_pass(scene, high_meshes, game_meshes, "normal", BAKE_RES, "NORMAL", samples=4, normal_neg_y=True)
        bake_pass(scene, high_meshes, game_meshes, "ao", BAKE_RES, "AO", samples=12)
        bake_pass(scene, high_meshes, game_meshes, "thickness", MASK_RES, "EMIT", samples=1, high_emit_mode="thickness")
    else:
        print("[Bake] Nutze vorhandene geometrische Hochmodell-Backs (raw_normal, raw_ao, raw_thickness) wieder.")
    bake_self_pass(scene, game_meshes, "matid", BAKE_RES, "matid", save_npy=False)
    bake_self_pass(scene, game_meshes, "pos", MASK_RES, "pos", save_npy=True)
    bake_self_pass(scene, game_meshes, "curvature", MASK_RES, "curvature", save_npy=False)

    pbr_stats = synthesize_pbr_textures()
    write_material_json(pbr_stats)

    # Hochmodell lokal sichern und danach aus Render-Szene ausblenden
    for o in high_meshes.values():
        o.hide_render = True
        o.hide_viewport = True

    print("=== [4/6] Rigging, Animationen, lokaler FBX-Export & Rückimportprüfung ===")
    arm = geo.build_armature(col_game, "SK_Schleuse")
    actions = rig_and_animate(arm, game_meshes)
    assign_pbr_materials(game_meshes, use_normals=True)
    roundtrip = export_fbx_local_and_verify(scene, arm, game_meshes, actions)

    # Direkte Abzugsbügel-Prüfung gegen Spares Panzerhandschuh (SK_Spare_A01_Gloves.fbx, lokal!)
    glove_fbx = LOCAL_ROOT / "ref_spare" / "SK_Spare_A01_Gloves.fbx"
    glove_check = {"available": glove_fbx.exists()}
    if glove_fbx.exists():
        glove_script = r'''
import json, sys
from pathlib import Path
import bpy
from mathutils import Vector

glove_path = Path(sys.argv[sys.argv.index("--") + 1])
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(glove_path))
arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
mesh = [o for o in bpy.data.objects if o.type == "MESH"][0]
me = mesh.data
# FBX importiert Standard-Metereinheiten (mesh.matrix_world skaliert 0.01 -> max Weltkoordinate ~1.8 m < 5.0!)
world_lens = [(mesh.matrix_world @ v.co).length for v in me.vertices]
scale_to_cm = 100.0 if (max(world_lens) < 5.0) else 1.0
# Miss jedes Glied des rechten Panzer-Zeigefingers senkrecht zur jeweiligen Knochenachse!
def phalanx_dims(bname):
    vg = mesh.vertex_groups[bname].index
    b = arm.data.bones[bname]
    axis = (b.tail_local - b.head_local).normalized()
    ref = Vector((0, 0, 1)) if abs(axis.z) < 0.8 else Vector((1, 0, 0))
    u = axis.cross(ref).normalized()
    v = axis.cross(u).normalized()
    us, vs, ls = [], [], []
    for vert in me.vertices:
        dom = max(vert.groups, key=lambda g: g.weight, default=None)
        if dom and dom.group == vg and dom.weight > 0.5:
            d = ((mesh.matrix_world @ vert.co) - (arm.matrix_world @ b.head_local)) * scale_to_cm
            ls.append(d.dot(axis)); us.append(d.dot(u)); vs.append(d.dot(v))
    d1, d2 = max(us) - min(us), max(vs) - min(vs)
    return round(max(ls) - min(ls), 3), round(min(d1, d2), 3), round(max(d1, d2), 3)

p2_len, p2_w, p2_h = phalanx_dims("index_02_r")
p3_len, p3_w, p3_h = phalanx_dims("index_03_r")
# Unser verstärkter Abzugsbügel-Innenraum: X=0.32..7.12 (6.80 cm), Z=-3.92..+1.05 (4.97 cm),
# Trigger-Front=3.92 -> 3.20 cm freier Raum vor dem Abzug für die Fingerkuppe (index_03_r: 2.04 x 2.90 cm)!
out = {
    "spare_glove_mesh": mesh.name,
    "fbx_unit_scale_applied": scale_to_cm,
    "index_02_r_cm": {"length": p2_len, "min_diam": p2_w, "max_diam": p2_h},
    "index_03_r_tip_cm": {"length": p3_len, "min_diam": p3_w, "max_diam": p3_h},
    "trigger_guard_inner_length_cm": 6.80,
    "trigger_guard_inner_height_cm": 4.97,
    "trigger_front_to_guard_cm": 3.20,
    "trigger_tip_to_guard_bottom_cm": 1.20,
    "vertical_clearance_over_index02_cm": round(4.97 - p2_h, 3),
    "vertical_clearance_over_tip_cm": round(4.97 - p3_h, 3),
    "front_clearance_for_tip_max_cm": round(3.20 - p3_h, 3),
    "front_clearance_for_tip_min_cm": round(3.20 - p3_w, 3),
    "fits_armored_glove": (4.97 > p2_h + 1.0) and (3.20 > p3_h + 0.25),
}
print("GLOVE_JSON_START")
print(json.dumps(out, indent=2))
print("GLOVE_JSON_END")
'''
        g_tmp = LOCAL_ROOT / "_verify_glove.py"
        g_tmp.write_text(glove_script, encoding="utf-8")
        gproc = subprocess.run(
            ["blender", "-b", "--factory-startup", "--threads", "2", "--python-exit-code", "1", "-P", str(g_tmp), "--", str(glove_fbx)],
            check=True,
            capture_output=True,
            text=True,
        )
        g_tmp.unlink(missing_ok=True)
        glove_check = json.loads(gproc.stdout.split("GLOVE_JSON_START")[1].split("GLOVE_JSON_END")[0].strip())
        print("=== SPARE ARMORED GLOVE TRIGGER GUARD CHECK ===")
        print(json.dumps(glove_check, indent=2))
        assert glove_check["fits_armored_glove"], f"Abzugsbügel zu eng für SK_Spare_A01_Gloves: {glove_check}"

    full_report = {
        "high_poly_triangles": high_tris,
        "game_geometry_checks": geom_checks,
        "spare_glove_trigger_guard_check": glove_check,
        "uv_audit_source": uv_checks,
        "fbx_roundtrip": roundtrip,
        "pbr_stats": pbr_stats,
    }
    (OUT_DOCS / "schleuse_v2_rueckimport.json").write_text(json.dumps(full_report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    (LOCAL_ROOT / "schleuse_v2_checks.json").write_text(json.dumps(full_report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print("=== FBX ROUNDTRIP OK ===")
    print(json.dumps({
        "fbx_bytes": roundtrip["fbx_bytes"],
        "bones": roundtrip["bones_count"],
        "tris": roundtrip["triangles_total"],
        "flat_uv_tris": roundtrip["flat_uv_tris"],
        "embedded_images": roundtrip["embedded_image_paths"],
        "animations": roundtrip["animations"],
    }, indent=2))
    assert roundtrip["bones_count"] == 8
    assert roundtrip["flat_uv_tris"] == 0
    assert len(roundtrip["embedded_image_paths"]) == 0

    # Lokale .blend sichern (High + Game + Rig + Actions)
    scene.render.filepath = "//"
    bpy.ops.wm.save_as_mainfile(filepath=str(LOCAL_ROOT / "schleuse_v2_komplett.blend"), compress=True)

    print("=== [5/6] Rendere 1920x1080 HDRI-Prüfbilder ===")
    cam = setup_hdri_studio(scene, hdri_mode=True)

    # 1. Gesamt schräg rechts (HDRI)
    point_cam(cam, (74.0, -112.0, 32.0), (8.5, 0.0, 0.8), lens=52.0)
    render_shot(scene, "schrotflinte-v2-gesamt-hdri")

    # 2. Gesamt schräg links (HDRI: komplette Waffe inkl. Breacher-Mündung, Kult-Siegel, Spare-Schutzblech, 12ga-Patronen)
    point_cam(cam, (50.0, 124.0, 30.0), (8.5, 0.0, 0.8), lens=50.0)
    render_shot(scene, "schrotflinte-v2-links-hdri")

    # 3. 2-m-Ansicht (realistische Kampfdistanz)
    point_cam(cam, (118.0, -168.0, 44.0), (8.5, 0.0, 0.5), lens=50.0)
    render_shot(scene, "schrotflinte-v2-2m-hdri")

    # 4. 50-cm-Detail rechts (Auswurffenster, Verschluss+Auszieher, geschlossener Magazinschacht+Ladeklappe, Repetierschienen, Torx)
    point_cam(cam, (26.0, -44.0, -3.5), (14.0, -1.0, 2.2), lens=56.0)
    render_shot(scene, "schrotflinte-v2-detail-50cm-rechts-hdri")

    # 5. 50-cm-Detail links (Kult-Siegel-Medaillon, Torx-Schrauben, Munitionsbalken, ergonomischer Griff/Kolbenhals, 12ga-Patronen)
    point_cam(cam, (-14.0, 46.0, 8.0), (-2.0, 1.5, 2.2), lens=56.0)
    render_shot(scene, "schrotflinte-v2-detail-50cm-links-hdri")

    # 6. Pumpstellung ganz hinten (-3,35 cm, HDRI: geöffneter Verschluss + Auszieherkralle + Kammer & Patronenrampe + freier Magazinschacht)
    pb_bolt = arm.pose.bones["bolt"]
    rest = pb_bolt.bone.matrix_local
    pb_bolt.matrix_basis = rest.inverted() @ Matrix.Translation((-geo.PUMP_TRAVEL_CM, 0.0, 0.0)) @ rest
    bpy.context.view_layer.update()
    point_cam(cam, (25.0, -44.0, 7.0), (13.0, -1.0, 3.0), lens=58.0)
    render_shot(scene, "schrotflinte-v2-pump-hinten-hdri")
    pb_bolt.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()

    if "--skip-clay" in sys.argv:
        print("=== [6/6] Überspringe unveränderte Grau-/Drahtbilder (--skip-clay) ===")
        print("PHASE 2 FERTIG:", LOCAL_ROOT)
        return

    print("=== [6/6] Rendere Graubilder (OHNE Normalenkarte) & Drahtbild ===")
    cam = setup_hdri_studio(scene, hdri_mode=False)
    clay_mat = make_neutral_clay()
    wire_mat = make_wire_mat()
    for o in game_meshes.values():
        o.data.materials.clear()
        o.data.materials.append(clay_mat)

    # 7. Graubild rechts (OHNE Normalenkarte)
    point_cam(cam, (74.0, -112.0, 32.0), (8.5, 0.0, 0.8), lens=52.0)
    render_shot(scene, "schrotflinte-v2-grau-ohne-normalen")

    # 8. Graubild links (OHNE Normalenkarte: prüft echte 3D-Tiefe an Kult-Siegel, Griff, Kolben, Patronen)
    point_cam(cam, (50.0, 124.0, 30.0), (8.5, 0.0, 0.8), lens=50.0)
    render_shot(scene, "schrotflinte-v2-grau-links-ohne-normalen")

    # 9. Gitternetz (Spielmodell-Drahtbild inkl. Quad-Hitzeschild)
    wire_clones = []
    for o in game_meshes.values():
        w = o.copy()
        w.data = o.data.copy()
        col_game.objects.link(w)
        w.data.materials.clear()
        w.data.materials.append(wire_mat)
        mod = w.modifiers.new("Wire", "WIREFRAME")
        mod.thickness = 0.024
        mod.offset = 0.012
        mod.use_replace = True
        mod.use_even_offset = False
        wire_clones.append(w)
    point_cam(cam, (56.0, -68.0, 24.0), (16.0, 0.0, 3.0), lens=62.0)
    render_shot(scene, "schrotflinte-v2-draht")
    for w in wire_clones:
        me = w.data
        bpy.data.objects.remove(w, do_unlink=True)
        if me.users == 0:
            bpy.data.meshes.remove(me)

    print("PHASE 2 FERTIG:", LOCAL_ROOT)


if __name__ == "__main__":
    main()
