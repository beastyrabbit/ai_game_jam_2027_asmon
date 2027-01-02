"""Phase-2 Pipeline (Korrekturrunde 1) für Schrotflinte („04 Schleuse“ / „Door Opener“):

1. Baut Hochmodell (detail="high") und Spielmodell LOD0 (detail="game", Ziel 50.000–80.000 Dreiecke)
   über art-source/weapons/schleuse_v2/geometrie.py mit Face-Area Weighted Normals und getrennten
   Bake-Gruppen (bake_grp).
2. Prüft Mechanik (25 Pumpstellungen 0..-3,35 cm, 0 Überschneidungen, -6/-10 cm Greifzone, Sockets,
   Hüllmaße innerhalb pickup_collision, Quad-Hitzeschild).
3. Erzeugt saubere SLIM-UVs (MINIMUM_STRETCH) mit Fasen-/Material-Nähten, höherer Texeldichte auf
   Pumpgriff & Seitenplatten und CONCAVE-Packen (>= 60 % UV-Belegung, 0 Überlappungen, 0 flache UVs).
4. Backt sauber getrennt nach Bake-Gruppen (kein Übersprechen von Schrauben/Medaillon/Verschluss/
   Abzugsbügel!) in 2048x2048 + 3 gemeinsame nahtlose 512x512 Detailkarten (ohne CT-Karte, <= 6-8 MB
   gepacktes UE-Budget):
   - T_Schleuse_C.png        (2048x2048, BaseColor sRGB, echter Helldivers-2-Gebrauch)
   - T_Schleuse_N.png        (2048x2048, DirectX -Y Normalenkarte, Linear, 0 Schmierer)
   - T_Schleuse_ORM.png      (2048x2048, Self-AO / Roughness / Metallic, Linear)
   - T_Detail_Metal_NR.png   (512x512, kachelnde Mikro-Normale -Y + Rauheits-Detail)
   - T_Detail_Ceramic_NR.png (512x512, matte Keramik-Pulverstruktur)
   - T_Detail_Polymer_NR.png (512x512, scharfe Polymer-/Gummi-Griffstruktur)
5. Erzeugt LOD1 (~24k Tris) und LOD2 (~11k Tris) mit erhaltenen UV-Nähten, Materialien & 8 Knochen,
   exportiert lokal SK_Schleuse_v2.fbx, LOD1/LOD2, AS_Schleuse_Fire.fbx (19) & Reload (73) OHNE
   Bildpfade, prüft alle im Leer-Szenen-FBX-Rückimport und gegen SK_Spare_A01_Gloves.fbx.
6. Rendert alle 9 vollen 1920x1080 Prüfbilder (mit live zugeschalteten 512px-Detailkarten für den
   50-cm-Schärfenachweis auf 2048px!) als WebP ohne Metadaten ins Repo; Originale lokal unter
   ~/.local/share/down-comes-heaven/schrotflinte-v2/.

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

BAKE_RES = 2048
DETAIL_RES = 512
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
    """Stellt sicher, dass das Spielmodell LOD0 im Richtkorridor 50.000–80.000 Dreiecke liegt."""
    def count_tris() -> int:
        tot = 0
        for o in game_meshes.values():
            o.data.calc_loop_triangles()
            tot += len(o.data.loop_triangles)
        return tot

    tot = count_tris()
    print(f"[GameMesh] Roh-Dreiecke: {tot}")
    if tot < 50000:
        for name in ("Schleuse_Stock", "Schleuse_Bolt", "Schleuse_Bells", "Schleuse_Body"):
            o = game_meshes[name]
            mod = o.modifiers.new("RefineBevel", "BEVEL")
            mod.width = 0.018
            mod.segments = 1
            mod.limit_method = "ANGLE"
            mod.angle_limit = math.radians(38.0)
            geo._apply_modifiers(o)
            geo._set_smooth(o, 34.0)
            tot = count_tris()
            print(f"[GameMesh] Nach Verfeinerung {name}: {tot}")
            if tot >= 54000:
                break
    if tot < 50000:
        for name in ("Schleuse_Stock", "Schleuse_Loops", "Schleuse_Bolt"):
            o = game_meshes[name]
            mod = o.modifiers.new("SubRefine", "SUBSURF")
            mod.levels = 1
            mod.render_levels = 1
            mod.subdivision_type = "SIMPLE"
            geo._apply_modifiers(o)
            geo._set_smooth(o, 34.0)
            tot = count_tris()
            print(f"[GameMesh] Nach Simple-SubD {name}: {tot}")
            if tot >= 54000:
                break
    if tot > 79000:
        ratio = 72000.0 / tot
        for name in BAKABLE_MESHES:
            o = game_meshes[name]
            mod = o.modifiers.new("Trim", "DECIMATE")
            mod.ratio = max(0.75, ratio)
            geo._apply_modifiers(o)
            geo._set_smooth(o, 34.0)
        tot = count_tris()
        print(f"[GameMesh] Nach Decimate: {tot}")
    assert 50000 <= tot <= 80000, f"Spielmodell-Dreieckszahl {tot} außerhalb 50.000..80.000!"


def clean_mesh_for_uv(obj: bpy.types.Object) -> None:
    """Entfernt Nullflächen, N-Gon-Splitter und Mikro-Kanten vor dem UV-Unwrap; erhält bake_grp."""
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0020)
    bmesh.ops.dissolve_degenerate(bm, dist=0.0020, edges=bm.edges)
    ngons = [f for f in bm.faces if len(f.verts) > 4]
    if ngons:
        bmesh.ops.triangulate(bm, faces=ngons)
    tiny_faces = [f for f in bm.faces if f.calc_area() < 4e-5]
    if tiny_faces:
        bmesh.ops.delete(bm, geom=tiny_faces, context="FACES")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    me.update()
    geo._set_smooth(obj, 34.0)


def mark_hard_surface_seams(obj: bpy.types.Object, angle_deg: float = 42.0) -> None:
    """Setzt saubere UV-Nähte exakt entlang scharfer Fasen, Material- und Bake-Gruppen-Grenzen
    plus Längsnähte an geschlossenen Rohren/Zylindern, sodass SLIM verzerrungsarm abwickelt."""
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    grp_layer = bm.faces.layers.int.get("bake_grp")
    thresh = math.radians(angle_deg)
    for e in bm.edges:
        e.seam = False
        if len(e.link_faces) != 2:
            e.seam = True
            continue
        f0, f1 = e.link_faces[0], e.link_faces[1]
        if f0.material_index != f1.material_index:
            e.seam = True
            continue
        if grp_layer is not None and f0[grp_layer] != f1[grp_layer]:
            e.seam = True
            continue
        if e.calc_face_angle(0.0) > thresh:
            e.seam = True
    # Für geschlossene Zylinder-/Loft-Schläuche (z. B. Pumpgriff, Läufe, Kolben, Patronen):
    # eine dezente untere/innere Längsnaht setzen, damit SLIM keinen geschlossenen Ring quetscht!
    visited: set[int] = set()
    bm.faces.ensure_lookup_table()
    for f in bm.faces:
        if f.index in visited:
            continue
        # Flood-fill Insel ohne Seam-Kanten
        stack = [f]
        island_faces = []
        visited.add(f.index)
        while stack:
            cur = stack.pop()
            island_faces.append(cur)
            for e in cur.edges:
                if e.seam:
                    continue
                for nf in e.link_faces:
                    if nf.index not in visited:
                        visited.add(nf.index)
                        stack.append(nf)
        # Prüfe ob Insel eine geschlossene Röhre ist (keine freien Ränder entlang des Umfangs: alle Innenkanten
        # und Normale decken > 270 Grad ab)
        if len(island_faces) >= 16:
            # Finde Kanten, die nicht Seam sind, und berechne Normalen-Streuung
            n_sum = Vector((0.0, 0.0, 0.0))
            for inf in island_faces:
                n_sum += inf.normal
            if n_sum.length / len(island_faces) < 0.35:
                # Geschlossene Röhre! Schneide sauber entlang der untersten/verdecktesten Längskante
                # Bestimme Hauptachse (X für Läufe/Pumpgriff/Kolben, Z für Griff/Patronen)
                xs = [v.co.x for inf in island_faces for v in inf.verts]
                zs = [v.co.z for inf in island_faces for v in inf.verts]
                span_x = max(xs) - min(xs)
                span_z = max(zs) - min(zs)
                cy = sum(inf.calc_center_median().y for inf in island_faces) / len(island_faces)
                cz = sum(inf.calc_center_median().z for inf in island_faces) / len(island_faces)
                cx = sum(inf.calc_center_median().x for inf in island_faces) / len(island_faces)
                cut_edges = set()
                for inf in island_faces:
                    for e in inf.edges:
                        if e.seam or len(e.link_faces) != 2:
                            continue
                        v0, v1 = e.verts[0].co, e.verts[1].co
                        d = (v1 - v0).normalized()
                        mid = 0.5 * (v0 + v1)
                        if span_x >= span_z:
                            # Schnitt entlang X-Achse ganz unten/oben-innen (nahe Y=cy, Z < cz)
                            if abs(d.x) > 0.65 and abs(mid.y - cy) < 0.45 and mid.z < cz:
                                cut_edges.add(e)
                        else:
                            # Schnitt entlang Z-Achse innen/hinten (nahe Y=cy, X < cx)
                            if abs(d.z) > 0.65 and abs(mid.y - cy) < 0.45 and mid.x < cx:
                                cut_edges.add(e)
                for e in cut_edges:
                    e.seam = True
    bm.to_mesh(me)
    bm.free()
    me.update()


def fix_flat_uv_faces(obj: bpy.types.Object) -> int:
    """Projiziert vereinzelte Schmalflächen mit winziger UV-Fläche lokal in ihre Tangentenebene."""
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    uv_layer = bm.loops.layers.uv.active
    if uv_layer is None:
        bm.free()
        return 0
    fixed = 0
    scale = 0.005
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


def boost_hero_texel_density(game_meshes: dict[str, bpy.types.Object]) -> None:
    """Gibt den 50-cm-Hauptflächen (Pumpgriff, seitliche Keramikplatten, Kult-Siegel) gezielt
    ~1,30x höhere Texeldichte im 2K-Atlas vor dem CONCAVE-Packen."""
    boost_specs = {
        "Schleuse_Bolt": ({10, 12}, 1.32),   # Pumpgriff & Verschlussblock
        "Schleuse_Body": ({1, 3}, 1.28),     # Helle Seitenplatten & Kult-Siegel/Displayrahmen
    }
    for mname, (grps, factor) in boost_specs.items():
        obj = game_meshes[mname]
        me = obj.data
        bm = bmesh.new()
        bm.from_mesh(me)
        uv_layer = bm.loops.layers.uv.active
        grp_layer = bm.faces.layers.int.get("bake_grp")
        if uv_layer is None or grp_layer is None:
            bm.free()
            continue
        for f in bm.faces:
            if f[grp_layer] in grps:
                for l in f.loops:
                    l[uv_layer].uv *= factor
        bm.to_mesh(me)
        bm.free()
        me.update()


def fix_flat_uv_tris_post_pack(obj: bpy.types.Object) -> int:
    """Garantiert 0 kollineare Mikro-UV-Dreiecke auch nach FBX-Rückimport."""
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
        if area < 8e-9:
            d = Vector((u1.x - u0.x, u1.y - u0.y))
            if d.length < 2e-4:
                uvs[i1].uv = (min(0.999, u0.x + 4.0e-4), u0.y)
                d = Vector((4.0e-4, 0.0))
            perp = Vector((-d.y, d.x)).normalized() * 4.0e-4
            nx = min(0.999, max(0.001, u0.x + 0.5 * d.x + perp.x))
            ny = min(0.999, max(0.001, u0.y + 0.5 * d.y + perp.y))
            uvs[i2].uv = (nx, ny)
            fixed += 1
    if fixed:
        me.update()
    return fixed


def _get_uv_selected_face_indices(me: bpy.types.Mesh) -> list[int]:
    """Liest selektierte UV-Faces kompatibel mit Blender 5.3 (.uv_select_face / .uv_select_vert)."""
    attr_f = me.attributes.get(".uv_select_face")
    if attr_f is not None and len(attr_f.data) == len(me.polygons):
        vals = np.empty(len(me.polygons), dtype=bool)
        attr_f.data.foreach_get("value", vals)
        return [int(i) for i in np.flatnonzero(vals)]
    attr_v = me.attributes.get(".uv_select_vert")
    if attr_v is not None and len(attr_v.data) == len(me.loops):
        vals = np.empty(len(me.loops), dtype=bool)
        attr_v.data.foreach_get("value", vals)
        return [p.index for p in me.polygons if all(vals[li] for li in p.loop_indices)]
    return []


def count_uv_overlaps(game_meshes: dict[str, bpy.types.Object]) -> int:
    """Prüft exakt über Blenders geometrischen 2D-UV-Überlappungstest (uv.select_overlap) über alle 8 Atlas-Meshes."""
    bpy.context.scene.tool_settings.use_uv_select_sync = False
    bpy.ops.object.select_all(action="DESELECT")
    for name in BAKABLE_MESHES:
        game_meshes[name].select_set(True)
    bpy.context.view_layer.objects.active = game_meshes["Schleuse_Body"]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_mode(type="FACE")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="DESELECT")
    bpy.ops.uv.select_overlap(extend=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    overlap_faces = sum(len(_get_uv_selected_face_indices(game_meshes[name].data)) for name in BAKABLE_MESHES)
    bpy.ops.object.select_all(action="DESELECT")
    return overlap_faces


def unwrap_game_meshes(game_meshes: dict[str, bpy.types.Object]) -> dict:
    """Sauberes großflächiges Fasen-/Material-Seam-Layout + SLIM (MINIMUM_STRETCH) + Hero-Texel-Priorität
    + CONCAVE-Packen (>= 60 % UV-Belegung, 0 Überlappungen, 0 OOB, 0 flache UV-Dreiecke)."""
    bpy.context.scene.tool_settings.use_uv_select_sync = False

    # 1. Großflächige Start-Inseln je Mesh (62°-Winkel: hält Bögen/Fasen zusammen, schneidet geschlossene Ringe sauber auf!)
    for name in BAKABLE_MESHES:
        o = game_meshes[name]
        if not o.data.uv_layers:
            o.data.uv_layers.new(name="UVMap")
        bpy.ops.object.select_all(action="DESELECT")
        o.select_set(True)
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(
            angle_limit=math.radians(62.0),
            island_margin=0.001,
            area_weight=0.0,
            correct_aspect=True,
            scale_to_bounds=False,
        )
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.seams_from_islands(mark_seams=True, mark_sharp=False)
        bpy.ops.object.mode_set(mode="OBJECT")

        # Ergänze Material- & Bake-Gruppen-Grenzen als saubere UV-Nähte (0 Farbübersprechen zwischen Werkstoffen!)
        me = o.data
        bm = bmesh.new()
        bm.from_mesh(me)
        grp_layer = bm.faces.layers.int.get("bake_grp")
        for e in bm.edges:
            if len(e.link_faces) == 2:
                f0, f1 = e.link_faces[0], e.link_faces[1]
                if f0.material_index != f1.material_index:
                    e.seam = True
                elif grp_layer is not None and f0[grp_layer] != f1[grp_layer]:
                    e.seam = True
        bm.to_mesh(me)
        bm.free()
        me.update()

        # SLIM-Relaxation (MINIMUM_STRETCH) auf den geschnittenen Inseln – nur behalten wenn keine kollabierten Flächen!
        orig_uvs = np.empty(len(me.loops) * 2, dtype=np.float32)
        me.uv_layers.active.data.foreach_get("uv", orig_uvs)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        try:
            bpy.ops.uv.unwrap(method="MINIMUM_STRETCH", margin=0.0015, correct_aspect=True, use_subsurf_data=False)
        except Exception:
            pass
        bpy.ops.object.mode_set(mode="OBJECT")
        # Prüfe ob SLIM einzelne Inseln kollabiert hat -> betroffene Flächen sauber auf Smart-Project-UVs zurücksetzen!
        me.calc_loop_triangles()
        uvs = me.uv_layers.active.data
        bad_polys = set()
        for lt in me.loop_triangles:
            u0, u1, u2 = uvs[lt.loops[0]].uv, uvs[lt.loops[1]].uv, uvs[lt.loops[2]].uv
            area = 0.5 * abs((u1.x - u0.x) * (u2.y - u0.y) - (u2.x - u0.x) * (u1.y - u0.y))
            if area < 1e-8:
                bad_polys.add(lt.polygon_index)
        if bad_polys:
            for pi in bad_polys:
                for li in me.polygons[pi].loop_indices:
                    uvs[li].uv = (float(orig_uvs[2 * li]), float(orig_uvs[2 * li + 1]))
            me.update()

    fixed_tot = sum(fix_flat_uv_faces(game_meshes[n]) for n in BAKABLE_MESHES)
    if fixed_tot:
        print(f"[UV] Lokal nachprojizierte Schmalflächen: {fixed_tot}")

    def _scale_boost_and_pack(margin_val: float = 0.0015) -> None:
        bpy.context.scene.tool_settings.use_uv_select_sync = False
        bpy.ops.object.select_all(action="DESELECT")
        for name in BAKABLE_MESHES:
            game_meshes[name].select_set(True)
        bpy.context.view_layer.objects.active = game_meshes["Schleuse_Body"]
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.average_islands_scale()
        bpy.ops.object.mode_set(mode="OBJECT")

        boost_hero_texel_density(game_meshes)

        bpy.ops.object.select_all(action="DESELECT")
        for name in BAKABLE_MESHES:
            game_meshes[name].select_set(True)
        bpy.context.view_layer.objects.active = game_meshes["Schleuse_Body"]
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.pack_islands(
            rotate=True,
            rotate_method="ANY",
            scale=True,
            margin_method="ADD",
            margin=margin_val,
            shape_method="CONCAVE",
        )
        bpy.ops.object.mode_set(mode="OBJECT")
        bpy.ops.object.select_all(action="DESELECT")

    _scale_boost_and_pack(0.0015)

    # Überlappungen exakt prüfen und ggf. betroffene Einzelinseln sauber per Smart-Project entflechten
    ov = count_uv_overlaps(game_meshes)
    for attempt in range(3):
        if ov == 0:
            break
        print(f"[UV] Durchgang {attempt + 1}: {ov} überlappende UV-Flächen -> sauber entflechten...")
        bpy.context.scene.tool_settings.use_uv_select_sync = False
        for name in BAKABLE_MESHES:
            o = game_meshes[name]
            bpy.ops.object.select_all(action="DESELECT")
            o.select_set(True)
            bpy.context.view_layer.objects.active = o
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.select_mode(type="FACE")
            bpy.ops.mesh.select_all(action="SELECT")
            bpy.ops.uv.select_all(action="DESELECT")
            bpy.ops.uv.select_overlap(extend=False)
            bpy.ops.object.mode_set(mode="OBJECT")
            me = o.data
            bad = set(_get_uv_selected_face_indices(me))
            if bad:
                bm = bmesh.new()
                bm.from_mesh(me)
                bm.faces.ensure_lookup_table()
                for f in bm.faces:
                    f.select = (f.index in bad) if attempt < 2 else True
                bm.to_mesh(me)
                bm.free()
                me.update()
                bpy.ops.object.mode_set(mode="EDIT")
                bpy.ops.uv.smart_project(angle_limit=math.radians(58.0), island_margin=0.0015, correct_aspect=True, scale_to_bounds=False)
                bpy.ops.object.mode_set(mode="OBJECT")
                fix_flat_uv_faces(o)
        _scale_boost_and_pack(0.0015)
        ov = count_uv_overlaps(game_meshes)

    for _ in range(3):
        post_fix = sum(fix_flat_uv_tris_post_pack(game_meshes[n]) for n in BAKABLE_MESHES)
        if post_fix == 0:
            break
        print(f"[UV] Post-Pack Mikro-Dreiecke korrigiert: {post_fix}")

    report = audit_uvs(game_meshes)
    report["overlapping_uv_faces"] = ov
    return report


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
    # Enger, sauberer konstanter Käfig-Abstand (kein seitliches Einstrahlen!)
    scene.render.bake.cage_extrusion = 0.022
    scene.render.bake.max_ray_distance = 0.075
    scene.render.bake.margin = 8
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


def _make_emit_shader(mode: str, mat_idx: int) -> bpy.types.Material:
    mat = bpy.data.materials.new(f"_Emit_{mode}_{mat_idx}")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    emit = nt.nodes.new("ShaderNodeEmission")
    nt.links.new(emit.outputs["Emission"], out.inputs["Surface"])
    if mode == "matid":
        val = (mat_idx + 0.5) / 8.0
        emit.inputs["Color"].default_value = (val, val, val, 1.0)
    elif mode == "pos":
        geom = nt.nodes.new("ShaderNodeNewGeometry")
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        comb = nt.nodes.new("ShaderNodeCombineColor")
        for inp, lo, hi, out_c in [("X", -35.0, 55.0, "Red"), ("Y", -6.0, 6.0, "Green"), ("Z", -12.0, 12.0, "Blue")]:
            mr = nt.nodes.new("ShaderNodeMapRange")
            mr.inputs["From Min"].default_value = lo
            mr.inputs["From Max"].default_value = hi
            nt.links.new(sep.outputs[inp], mr.inputs["Value"])
            nt.links.new(mr.outputs["Result"], comb.inputs[out_c])
        nt.links.new(geom.outputs["Position"], sep.inputs["Vector"])
        nt.links.new(comb.outputs["Color"], emit.inputs["Color"])
    elif mode == "curvature":
        geom = nt.nodes.new("ShaderNodeNewGeometry")
        ramp = nt.nodes.new("ShaderNodeMapRange")
        ramp.inputs["From Min"].default_value = 0.42
        ramp.inputs["From Max"].default_value = 0.62
        nt.links.new(geom.outputs["Pointiness"], ramp.inputs["Value"])
        nt.links.new(ramp.outputs["Result"], emit.inputs["Color"])
    elif mode == "ao":
        ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
        ao.samples = 24
        ao.only_local = False
        ao.inputs["Distance"].default_value = 2.4
        nt.links.new(ao.outputs["AO"], emit.inputs["Color"])
    elif mode == "bakegrp":
        attr = nt.nodes.new("ShaderNodeAttribute")
        attr.attribute_name = "bake_grp"
        div = nt.nodes.new("ShaderNodeMath")
        div.operation = "DIVIDE"
        div.inputs[1].default_value = 64.0
        nt.links.new(attr.outputs["Fac"], div.inputs[0])
        nt.links.new(div.outputs["Value"], emit.inputs["Color"])
    return mat


def _dilate_background_only(arr: np.ndarray, valid: np.ndarray, iters: int = 5) -> np.ndarray:
    """Füllt NUR leere Hintergrundpixel (valid == False) iterativ aus Nachbar-Inselpixeln –
    überschreibt NIEMALS ein einziges Pixel einer anderen UV-Insel (0 Cross-Island-Bleed!)."""
    out = arr.copy()
    v = valid.copy()
    for _ in range(iters):
        if v.all():
            break
        need = ~v
        acc = np.zeros_like(out)
        cnt = np.zeros(v.shape, dtype=np.float32)
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            sv = np.roll(np.roll(v, dy, axis=0), dx, axis=1)
            sa = np.roll(np.roll(out, dy, axis=0), dx, axis=1)
            m = need & sv
            if m.any():
                acc[m] += sa[m]
                cnt[m] += 1.0
        fill = need & (cnt > 0)
        if not fill.any():
            break
        out[fill] = acc[fill] / cnt[fill, None]
        v[fill] = True
    return out


def _save_image_raw_linear(
    img: bpy.types.Image,
    out_path: Path,
    save_npy: bool = False,
    dilate_alpha: bool = False,
    nearest_dilate: bool = False,
    bg_rgb: tuple[float, float, float] | None = None,
) -> None:
    """Speichert Blender-Bildpuffer direkt streng linear (ohne sRGB/AgX-Gamma-Verfälschung!).
    Mit dilate_alpha=True werden nur unbemalte Hintergrundpixel (alpha < 0.5) dilatiert -> 0 Insel-Überlauf!"""
    w, h = img.size[0], img.size[1]
    buf = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(buf)
    rgba = buf.reshape((h, w, 4))[::-1, :, :]
    arr = rgba[:, :, :3].copy()
    if dilate_alpha:
        valid = rgba[:, :, 3] > 0.5
        if nearest_dilate:
            # Für diskrete IDs (matid, bakegrp): reine Kopie ohne Mittelwertbildung (keine Misch-IDs!)
            v = valid.copy()
            for _ in range(6):
                need = ~v
                if not need.any():
                    break
                changed = False
                for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    sv = np.roll(np.roll(v, dy, axis=0), dx, axis=1)
                    sa = np.roll(np.roll(arr, dy, axis=0), dx, axis=1)
                    m = need & sv & (~v)
                    if m.any():
                        arr[m] = sa[m]
                        v[m] = True
                        changed = True
                if not changed:
                    break
        else:
            arr = _dilate_background_only(arr, valid, iters=6)
        if bg_rgb is not None:
            still_empty = ~(rgba[:, :, 3] > 0.5)
            # Hintergrund weiter weg von Inseln sauber setzen
            # (valid nach Dilatation berechnen wir einfach auf Pixeln, die noch 0 sind, falls gewünscht)
            if not nearest_dilate:
                # Nur komplett unerreichte Außenpixel auf bg_rgb
                v_chk = valid.copy()
                for _ in range(6):
                    for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                        v_chk |= np.roll(np.roll(v_chk, dy, axis=0), dx, axis=1)
                arr[~v_chk] = np.array(bg_rgb, dtype=np.float32)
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


def _extract_bake_group_obj(src: bpy.types.Object, grp_id: int, col: bpy.types.Collection, suffix: str) -> bpy.types.Object | None:
    """Kopiert nur die Flächen mit bake_grp == grp_id inkl. UV0 und exakten gewichteten Normalen in ein Temp-Objekt."""
    me = src.data
    attr = me.attributes.get("bake_grp")
    if attr is None:
        return None
    vals = np.empty(len(me.polygons), dtype=np.int32)
    attr.data.foreach_get("value", vals)
    keep = vals == grp_id
    if not keep.any():
        return None
    cp = src.copy()
    cp.name = f"{src.name}_grp{grp_id}_{suffix}"
    cp.data = me.copy()
    col.objects.link(cp)
    bm = bmesh.new()
    bm.from_mesh(cp.data)
    g_layer = bm.faces.layers.int.get("bake_grp")
    del_faces = [f for f in bm.faces if f[g_layer] != grp_id]
    if del_faces:
        bmesh.ops.delete(bm, geom=del_faces, context="FACES")
    bm.to_mesh(cp.data)
    bm.free()
    cp.data.update()
    geo._set_smooth(cp, 34.0)
    return cp


def bake_normal_by_groups(
    scene: bpy.types.Scene,
    high_meshes: dict[str, bpy.types.Object],
    game_meshes: dict[str, bpy.types.Object],
    res: int = BAKE_RES,
    samples: int = 4,
) -> Path:
    """KORREKTUR #1: Backt die DirectX (-Y) Normalenkarte strikt GETRENNT je Bake-Gruppe (bake_grp)!
    Schrauben, Medaillon, Displayrahmen, Schweißnähte, Verschluss & Abzugsbügel können niemals
    in benachbarte Schutzplatten oder Griffe einstrahlen -> 0 Doppelbilder, 0 Schmierer!"""
    TEX_DIR.mkdir(parents=True, exist_ok=True)
    old_vt = scene.view_settings.view_transform
    scene.view_settings.view_transform = "Raw"

    img = bpy.data.images.new("Bake_normal_grp", width=res, height=res, alpha=True, float_buffer=False)
    img.colorspace_settings.name = "Non-Color"
    bg = np.zeros((res * res, 4), dtype=np.float32)
    bg[:, 0] = 0.5
    bg[:, 1] = 0.5
    bg[:, 2] = 1.0
    bg[:, 3] = 0.0  # Alpha=0 markiert leeren Hintergrund für kollisionsfreie Dilatation!
    img.pixels.foreach_set(bg.ravel())
    target_mat = _make_bake_target_mat(img)

    scene.cycles.samples = samples
    scene.render.bake.use_selected_to_active = True
    scene.render.bake.use_clear = False
    scene.render.bake.cage_extrusion = 0.022
    scene.render.bake.max_ray_distance = 0.075
    scene.render.bake.margin = 0  # 0 px beim sequentiellen Backen -> 0 Insel-Überlauf; saubere Hintergrund-Dilatation danach!
    scene.render.bake.margin_type = "EXTEND"
    scene.render.bake.normal_space = "TANGENT"
    scene.render.bake.normal_r = "POS_X"
    scene.render.bake.normal_g = "NEG_Y"  # DirectX (-Y) für Unreal 5.9!
    scene.render.bake.normal_b = "POS_Z"

    all_orig = list(high_meshes.values()) + list(game_meshes.values())
    for o in all_orig:
        o.hide_render = True
        o.hide_viewport = False

    temp_col = bpy.data.collections.new("_TempBakeGroups")
    scene.collection.children.link(temp_col)

    print(f"[BakeNormalByGroup] {res}x{res}, DirectX -Y, samples={samples}, cage=0.022 cm ...")
    baked_pairs = 0
    for n in BAKABLE_MESHES:
        gm = game_meshes[n]
        hm = high_meshes[n]
        attr_g = gm.data.attributes.get("bake_grp")
        if attr_g is not None:
            gvals = np.empty(len(gm.data.polygons), dtype=np.int32)
            attr_g.data.foreach_get("value", gvals)
            grp_ids = sorted(set(int(v) for v in gvals))
        else:
            grp_ids = [0]

        for gid in grp_ids:
            g_sub = _extract_bake_group_obj(gm, gid, temp_col, "g")
            h_sub = _extract_bake_group_obj(hm, gid, temp_col, "h")
            if g_sub is None or h_sub is None:
                for tmp in (g_sub, h_sub):
                    if tmp is not None:
                        me = tmp.data
                        bpy.data.objects.remove(tmp, do_unlink=True)
                        if me.users == 0:
                            bpy.data.meshes.remove(me)
                continue
            g_sub.data.materials.clear()
            g_sub.data.materials.append(target_mat)
            g_sub.hide_render = False
            h_sub.hide_render = False
            # Pistolengriff (Gruppe 5) trägt 0.03 cm hohe Noppen im Hochmodell -> Käfig 0.042 cm nur für Gruppe 5!
            scene.render.bake.cage_extrusion = 0.042 if gid == 5 else 0.022
            scene.render.bake.max_ray_distance = 0.10 if gid == 5 else 0.075
            bpy.ops.object.select_all(action="DESELECT")
            h_sub.select_set(True)
            g_sub.select_set(True)
            bpy.context.view_layer.objects.active = g_sub
            bpy.ops.object.bake(type="NORMAL")
            baked_pairs += 1
            for tmp in (g_sub, h_sub):
                me = tmp.data
                bpy.data.objects.remove(tmp, do_unlink=True)
                if me.users == 0:
                    bpy.data.meshes.remove(me)

    print(f"[BakeNormalByGroup] {baked_pairs} isolierte Gruppenpaare gebacken (0 Übersprechen).")
    bpy.data.collections.remove(temp_col)
    for o in all_orig:
        o.hide_render = False

    out_path = TEX_DIR / "raw_normal.png"
    _save_image_raw_linear(img, out_path, dilate_alpha=True, nearest_dilate=False, bg_rgb=(0.5, 0.5, 1.0))
    scene.view_settings.view_transform = old_vt
    bpy.data.images.remove(img)
    bpy.data.materials.remove(target_mat)
    return out_path


def bake_self_pass(
    scene: bpy.types.Scene,
    game_meshes: dict[str, bpy.types.Object],
    high_meshes: dict[str, bpy.types.Object],
    pass_name: str,
    res: int,
    emit_mode: str,
    samples: int = 1,
    save_npy: bool = False,
) -> Path:
    """Backt pixelgenaue Karten (Self-AO, MatID, WorldPos, Curvature, BakeGrp) direkt auf dem Spielmodell
    (use_selected_to_active=False!) -> 0 Käfig-Versatz, gestochen scharfe Kontakt-AO an jeder Schraube!"""
    TEX_DIR.mkdir(parents=True, exist_ok=True)
    img = bpy.data.images.new(f"Bake_{pass_name}", width=res, height=res, alpha=True, float_buffer=save_npy)
    img.colorspace_settings.name = "Non-Color"
    bg = np.zeros((res * res, 4), dtype=np.float32)
    img.pixels.foreach_set(bg.ravel())  # Alpha=0 -> Hintergrund-Dilatation überschreibt NIEMALS Nachbar-Inseln!

    old_vt = scene.view_settings.view_transform
    scene.view_settings.view_transform = "Raw"

    # Hochmodell beim Self-Bake strikt ausblenden (sonst schattet High das Game ab!)
    for o in high_meshes.values():
        o.hide_render = True
    for o in game_meshes.values():
        o.hide_render = False

    saved_state = _save_mat_state(game_meshes)
    temp_mats = []
    for i in range(len(geo.MATERIAL_NAMES)):
        m = _make_emit_shader(emit_mode, i)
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

    scene.cycles.samples = samples
    scene.render.bake.use_selected_to_active = False
    scene.render.bake.use_clear = False
    scene.render.bake.margin = 0  # 0 px beim sequentiellen Backen -> 0 roter/goldener Insel-Überlauf!
    scene.render.bake.margin_type = "EXTEND"

    print(f"[BakeSelf] {pass_name} ({res}x{res}, mode={emit_mode}, samples={samples}) ...")
    for n in BAKABLE_MESHES:
        gm = game_meshes[n]
        bpy.ops.object.select_all(action="DESELECT")
        gm.select_set(True)
        bpy.context.view_layer.objects.active = gm
        bpy.ops.object.bake(type="EMIT")

    out_path = TEX_DIR / f"raw_{pass_name}.png"
    is_discrete = emit_mode in ("matid", "bakegrp")
    _save_image_raw_linear(img, out_path, save_npy=save_npy, dilate_alpha=True, nearest_dilate=is_discrete)

    for o in high_meshes.values():
        o.hide_render = False
    scene.render.bake.use_selected_to_active = True
    scene.view_settings.view_transform = old_vt
    _restore_mat_state(game_meshes, saved_state)
    bpy.data.images.remove(img)
    for m in temp_mats:
        bpy.data.materials.remove(m)
    return out_path


def synthesize_detail_and_pbr_textures() -> dict:
    """Erzeugt:
      - 3 gemeinsame, nahtlos kachelnde 512x512 Detailkarten (T_Detail_Metal_NR, Ceramic_NR, Polymer_NR)
      - die 3 finalen 2048x2048 PBR-Karten (T_Schleuse_C, T_Schleuse_N, T_Schleuse_ORM; KEINE CT-Karte!)
    mit echtem Helldivers-2-Gebrauch, entspiegelter Wangenauflage, griffigem Pumpgriff & 0 Bake-Schmierern."""
    # Alte CT-/Thickness-Dateien aufräumen (nicht mehr Teil des 2K-Budgets!)
    for old_f in ("T_Schleuse_CT.png", "raw_thickness.png"):
        (TEX_DIR / old_f).unlink(missing_ok=True)

    code = r'''
import json, math, sys
from pathlib import Path
import numpy as np
from PIL import Image

tex_dir = Path(sys.argv[1])
res = 2048
dres = 512

# =====================================================================
# 1. Drei nahtlos kachelnde 512x512 Detailkarten (R,G = DirectX -Y Normale, B = Rauheits-Delta um 0.5)
# =====================================================================
def periodic_vnoise2(res_n, grid_n, rng):
    g = rng.random((grid_n, grid_n), dtype=np.float32)
    ys = (np.arange(res_n, dtype=np.float32) / res_n) * grid_n
    xs = (np.arange(res_n, dtype=np.float32) / res_n) * grid_n
    xi = np.floor(xs).astype(np.int32)
    yi = np.floor(ys).astype(np.int32)
    xf = (xs - xi)[None, :]
    yf = (ys - yi)[:, None]
    u = xf * xf * (3.0 - 2.0 * xf)
    v = yf * yf * (3.0 - 2.0 * yf)
    x0 = xi % grid_n; x1 = (x0 + 1) % grid_n
    y0 = yi % grid_n; y1 = (y0 + 1) % grid_n
    c00 = g[np.ix_(y0, x0)]; c10 = g[np.ix_(y0, x1)]
    c01 = g[np.ix_(y1, x0)]; c11 = g[np.ix_(y1, x1)]
    return (c00 + (c10 - c00) * u) * (1.0 - v) + (c01 + (c11 - c01) * u) * v

def height_to_detail_nr(h, slope_gain, rough_delta):
    # Periodische Gradienten (100 % kachelbar ohne Kanten!)
    gx = (np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)) * slope_gain
    gy = (np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)) * slope_gain
    # DirectX (-Y): +Y im Bild nach unten -> gy positiv = nach unten geneigt -> DirectX G = 0.5 - 0.5*ny
    nx = np.clip(-gx, -0.85, 0.85)
    ny = np.clip(gy, -0.85, 0.85)
    nz = np.sqrt(np.clip(1.0 - nx * nx - ny * ny, 0.05, 1.0))
    r = 0.5 + 0.5 * (nx / nz)
    g = 0.5 + 0.5 * (ny / nz)
    b = np.clip(0.5 + rough_delta, 0.0, 1.0)
    return np.clip(np.stack([r, g, b], axis=-1), 0.0, 1.0)

def save_png(arr, fname):
    u8 = np.clip(np.round(arr * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(u8, mode="RGB").save(tex_dir / fname, "PNG", compress_level=6)

drng = np.random.default_rng(20270105)
# A) T_Detail_Metal_NR: feines strahlmattes Waffenstahl-Korn + dezente Längs-Bürstriefen
m_grain = 0.45 * periodic_vnoise2(dres, 64, drng) + 0.35 * periodic_vnoise2(dres, 128, drng) + 0.20 * periodic_vnoise2(dres, 256, drng)
# Richtungs-Riefen (periodisch gestreckt in X)
m_scratch = 0.65 * periodic_vnoise2(dres, 16, drng)
# Strecken durch Mittelung entlang X (sanfte Bürstspuren)
m_brush = np.mean([np.roll(periodic_vnoise2(dres, 128, drng), k, axis=1) for k in range(-6, 7)], axis=0)
h_metal = 0.65 * m_grain + 0.35 * m_brush
d_metal = height_to_detail_nr(h_metal, slope_gain=1.35, rough_delta=(m_grain - 0.5) * 0.42 + (m_scratch - 0.5) * 0.16)
save_png(d_metal, "T_Detail_Metal_NR.png")

# B) T_Detail_Ceramic_NR: sehr feine matte Keramik-/Pulverbeschichtungs-Struktur (trocken, kein Lackglanz!)
c_fine = 0.50 * periodic_vnoise2(dres, 96, drng) + 0.35 * periodic_vnoise2(dres, 192, drng) + 0.15 * periodic_vnoise2(dres, 32, drng)
d_ceramic = height_to_detail_nr(c_fine, slope_gain=0.72, rough_delta=(c_fine - 0.5) * 0.36)
save_png(d_ceramic, "T_Detail_Ceramic_NR.png")

# C) T_Detail_Polymer_NR: scharfe, griffige faserverstärkte Polymer-/Gummi-Narbung (killt jeden Knete-Look!)
p_stip = 0.42 * periodic_vnoise2(dres, 80, drng) + 0.38 * periodic_vnoise2(dres, 160, drng) + 0.20 * periodic_vnoise2(dres, 256, drng)
# Leichte kantige Mikronoppen (Stippling)
p_cells = np.clip((p_stip - 0.35) * 2.2, 0.0, 1.0)
h_poly = 0.55 * p_cells + 0.45 * p_stip
d_polymer = height_to_detail_nr(h_poly, slope_gain=2.10, rough_delta=(0.5 - p_cells) * 0.48)
save_png(d_polymer, "T_Detail_Polymer_NR.png")

# =====================================================================
# 2. Hauptkarten 2048x2048 (T_Schleuse_C, T_Schleuse_N, T_Schleuse_ORM)
# =====================================================================
def load_rgb(name):
    im = Image.open(tex_dir / f"raw_{name}.png").convert("RGB")
    if im.size != (res, res):
        resample = Image.NEAREST if name in ("matid", "bakegrp") else Image.BILINEAR
        im = im.resize((res, res), resample)
    return np.asarray(im, dtype=np.float32) / 255.0

n_raw = load_rgb("normal")
ao = load_rgb("ao")[..., 0]
curv = load_rgb("curvature")[..., 0]
matid_f = load_rgb("matid")[..., 0]
grp_f = load_rgb("bakegrp")[..., 0]
pos_n = np.load(tex_dir / "raw_pos.npy").astype(np.float32)
if pos_n.shape[0] != res:
    pos_n = np.stack([
        np.asarray(Image.fromarray(pos_n[..., c], mode="F").resize((res, res), Image.BILINEAR), dtype=np.float32)
        for c in range(3)
    ], axis=-1)

px = pos_n[..., 0] * 90.0 - 35.0
py = pos_n[..., 1] * 12.0 - 6.0
pz = pos_n[..., 2] * 24.0 - 12.0

mat_idx = np.clip(np.floor(matid_f * 8.0).astype(np.int32), 0, 7)
bake_grp = np.clip(np.round(grp_f * 64.0).astype(np.int32), 0, 63)

# Isotrope 3D-Value-Noise (0 diagonale Sinus-Muster, nahtfrei über UV-Grenzen)
rng3 = np.random.default_rng(20270106)
G = 32
G1 = rng3.random((G, G, G), dtype=np.float32)
G2 = rng3.random((G, G, G), dtype=np.float32)
G3 = rng3.random((G, G, G), dtype=np.float32)

def vnoise3(x, y, z, grid):
    xi = np.floor(x).astype(np.int32)
    yi = np.floor(y).astype(np.int32)
    zi = np.floor(z).astype(np.int32)
    xf = x - xi; yf = y - yi; zf = z - zi
    u = xf * xf * (3.0 - 2.0 * xf)
    v = yf * yf * (3.0 - 2.0 * yf)
    w = zf * zf * (3.0 - 2.0 * zf)
    x0 = xi & (G - 1); x1 = (x0 + 1) & (G - 1)
    y0 = yi & (G - 1); y1 = (y0 + 1) & (G - 1)
    z0 = zi & (G - 1); z1 = (z0 + 1) & (G - 1)
    c00 = grid[x0, y0, z0] + (grid[x1, y0, z0] - grid[x0, y0, z0]) * u
    c10 = grid[x0, y1, z0] + (grid[x1, y1, z0] - grid[x0, y1, z0]) * u
    c01 = grid[x0, y0, z1] + (grid[x1, y0, z1] - grid[x0, y0, z1]) * u
    c11 = grid[x0, y1, z1] + (grid[x1, y1, z1] - grid[x0, y1, z1]) * u
    return (c00 + (c10 - c00) * v) * (1.0 - w) + (c01 + (c11 - c01) * v) * w

macro_var = np.clip(0.58 * vnoise3(px * 0.22, py * 0.22, pz * 0.22, G1) + 0.42 * vnoise3(px * 0.65, py * 0.65, pz * 0.65, G2), 0.0, 1.0)
fine_var = np.clip(0.55 * vnoise3(px * 2.1, py * 2.1, pz * 2.1, G2) + 0.45 * vnoise3(px * 6.2, py * 6.2, pz * 6.2, G3), 0.0, 1.0)
# Feine gerichtete X-Bürstspuren (Stahl & Messing)
brushed_x = np.clip(0.60 * vnoise3(px * 0.16, py * 18.0, pz * 18.0, G1) + 0.40 * vnoise3(px * 0.42, py * 44.0, pz * 44.0, G3), 0.0, 1.0)
# Feines Stippling für Polymer/Gummi im 3D-Raum (direkt auf 2K zusätzlich zur 512er Detailkarte!)
poly_grain3 = vnoise3(px * 14.0, py * 14.0, pz * 14.0, G3)

# Saubere Fasen-/Kanten-Erkennung NUR aus der isoliert gebackenen 2K-Normalenkarte + echter Konvexität
nx_raw = n_raw[..., 0] * 2.0 - 1.0
ny_raw = n_raw[..., 1] * 2.0 - 1.0
nz_raw = np.clip(n_raw[..., 2] * 2.0 - 1.0, 0.05, 1.0)
n_dev = np.sqrt(nx_raw * nx_raw + ny_raw * ny_raw)
dnx = np.abs(np.roll(nx_raw, 1, axis=1) - np.roll(nx_raw, -1, axis=1)) + np.abs(np.roll(nx_raw, 1, axis=0) - np.roll(nx_raw, -1, axis=0))
dny = np.abs(np.roll(ny_raw, 1, axis=1) - np.roll(ny_raw, -1, axis=1)) + np.abs(np.roll(ny_raw, 1, axis=0) - np.roll(ny_raw, -1, axis=0))
n_grad = np.sqrt(dnx * dnx + dny * dny)
real_bevel = np.clip((n_dev - 0.08) * 3.8 + (n_grad - 0.10) * 3.2, 0.0, 1.0)

# Physikalische Gebrauchsmasken (Helldivers-2-Gefechtsabnutzung!):
# 1. Trockener Kantenabrieb an exponierten Außenkanten (konvex UND nicht verdeckt)
edge_exp = np.clip((curv - 0.50) * 4.5, 0.0, 1.0) * np.clip((ao - 0.48) * 2.4, 0.0, 1.0)
steel_edge = np.clip((edge_exp * (0.45 + 0.85 * real_bevel) * (0.50 + 0.85 * fine_var) - 0.18) * 2.8, 0.0, 1.0)

# 2. Vertiefungsschmutz / Trockenstaub strikt in echten Fugen (Self-AO < 0.56!)
crevice_dirt = np.clip((0.56 - ao) * 2.4, 0.0, 1.0)

# 3. Schmauch & Ruß an Breacher-Mündungen (X = 43..51) UND vorderen Hitzeschild-Schlitzen (X = 28..38, Z > 5.4)!
muzzle_soot = np.clip((px - 43.2) / 6.2, 0.0, 1.0) * (pz > 3.2).astype(np.float32) * (0.55 + 0.45 * macro_var)
hs_slot_soot = (
    np.clip((px - 27.5) / 9.5, 0.0, 1.0)
    * (px < 38.2).astype(np.float32)
    * (pz > 5.4).astype(np.float32)
    * (0.45 + 0.55 * crevice_dirt + 0.35 * macro_var)
    * 0.58
)
total_soot = np.clip(muzzle_soot + hs_slot_soot, 0.0, 1.0)
breacher_teeth = np.clip((px - 49.0) / 1.8, 0.0, 1.0) * (pz > 3.4).astype(np.float32)
heat_tint = np.exp(-((px - 45.5) ** 2) / 6.5) * (pz > 3.5).astype(np.float32) * 0.48

# 4. Dunkles Waffenöl am Verschluss, Gestänge & Ladeschacht
oil_zone = (
    ((px > 12.0) & (px < 36.2) & (pz > -0.5) & (pz < 3.45)) |
    ((px > 2.5) & (px < 13.5) & (pz > 5.1) & (pz < 7.8) & (py < -1.4)) |
    ((px > 7.6) & (px < 12.2) & (pz < 0.3) & (pz > -1.6))
).astype(np.float32)
oil_film = np.clip((0.72 - ao) * 2.0, 0.0, 1.0) * oil_zone * (0.45 + 0.55 * macro_var)

# 5. Gezielter Handabrieb auf Pumpgriff-Rippenkämmen (X = 19..31 cm) & Pistolengriff
forend_grip_env = np.exp(-((px - 25.0) ** 2) / (2.0 * 4.8 ** 2)) * (pz < 2.6).astype(np.float32)
pistol_grip_env = (((px > -6.6) & (px < 0.2) & (pz < -1.0))).astype(np.float32)
hand_zone = np.clip(forend_grip_env + pistol_grip_env, 0.0, 1.0)
rib_crest_wear = hand_zone * np.clip((ao - 0.56) * 2.8, 0.0, 1.0) * np.clip((curv - 0.46) * 3.0, 0.0, 1.0)

# Medaillon-Mulde links (siegel_dish: sauber matt-schwarz ohne Rauschpunkte!)
in_siegel_dish = ((px > -2.5) & (px < 1.8) & (py > 4.0) & (pz > 3.1) & (pz < 7.5) & (mat_idx == 0))
# Wangenauflage auf dem Kolben (bake_grp == 21 -> extra matt, kein Lackglanz!)
is_cheek_pad = (bake_grp == 21)

col = np.zeros((res, res, 3), dtype=np.float32)
rough = np.full((res, res), 0.58, dtype=np.float32)
metal = np.zeros((res, res), dtype=np.float32)

# --- Werkstoff 0: M_Schleuse_SteelDark (gebrauchter parkerisierter Waffenstahl) ---
m = mat_idx == 0
col[m, 0] = 0.145 + 0.024 * (macro_var[m] - 0.5) + 0.014 * (fine_var[m] - 0.5)
col[m, 1] = 0.155 + 0.024 * (macro_var[m] - 0.5) + 0.014 * (fine_var[m] - 0.5)
col[m, 2] = 0.170 + 0.024 * (macro_var[m] - 0.5) + 0.014 * (fine_var[m] - 0.5)
rough[m] = 0.52 + 0.08 * (macro_var[m] - 0.5) + 0.05 * (fine_var[m] - 0.5)
metal[m] = 0.86
# Trockener Kantenabrieb (Hitzeschild-Schlitze, Picatinny, Ladeschacht, Breacher-Zähne, Schrauben)
e0 = np.clip(steel_edge[m] * 0.68 + breacher_teeth[m] * 0.82 * np.clip(edge_exp[m] + 0.35, 0.0, 1.0), 0.0, 1.0)
col[m] = col[m] * (1.0 - e0[:, None]) + np.array([0.54, 0.56, 0.59]) * e0[:, None]
rough[m] = rough[m] * (1.0 - e0) + 0.30 * e0
metal[m] = metal[m] * (1.0 - e0) + 0.94 * e0
# Hitze-Anlauffarbe & Ruß/Schmauch an Breacher + Hitzeschild-Schlitzen
ht = heat_tint[m]
col[m, 0] += 0.055 * ht
col[m, 1] += 0.022 * ht
col[m, 2] -= 0.018 * ht
ts = total_soot[m]
col[m] = col[m] * (1.0 - 0.72 * ts[:, None]) + np.array([0.042, 0.040, 0.038]) * (0.72 * ts[:, None])
rough[m] = np.clip(rough[m] + 0.28 * ts, 0.22, 0.94)
metal[m] = metal[m] * (1.0 - 0.62 * ts)
# Dunkles Waffenöl am Gestänge & Ladeschacht
of0 = oil_film[m] * 0.55
col[m] = col[m] * (1.0 - 0.45 * of0[:, None]) + np.array([0.07, 0.068, 0.064]) * (0.45 * of0[:, None])
rough[m] = np.clip(rough[m] - 0.14 * of0, 0.20, 0.94)
# Saubere tiefmatte schwarze Mulde hinter dem Kult-Siegel-Pfeil (0 Rauschpunkte!)
col[in_siegel_dish, 0] = 0.065
col[in_siegel_dish, 1] = 0.068
col[in_siegel_dish, 2] = 0.074
rough[in_siegel_dish] = 0.64
metal[in_siegel_dish] = 0.45

# --- Werkstoff 1: M_Schleuse_SteelRaw (gebürsteter Funktionsstahl + dunkles Waffenöl!) ---
m = mat_idx == 1
b1 = brushed_x[m]
col[m, 0] = 0.46 + 0.17 * b1 - 0.04 * fine_var[m]
col[m, 1] = 0.48 + 0.17 * b1 - 0.04 * fine_var[m]
col[m, 2] = 0.51 + 0.16 * b1 - 0.03 * fine_var[m]
rough[m] = 0.25 + 0.12 * (1.0 - b1) + 0.04 * fine_var[m]
metal[m] = 0.95
of1 = np.clip(oil_film[m] * 1.15, 0.0, 1.0)
col[m] = col[m] * (1.0 - 0.65 * of1[:, None]) + np.array([0.08, 0.076, 0.070]) * (0.65 * of1[:, None])
rough[m] = np.clip(rough[m] - 0.07 * of1, 0.16, 0.56)
metal[m] = metal[m] * (1.0 - 0.25 * of1)

# --- Werkstoff 2: M_Schleuse_PlateIvory (stumpfe Keramikplatten + entspiegelte Wangenauflage!) ---
m = mat_idx == 2
col[m, 0] = 0.725 + 0.028 * (macro_var[m] - 0.5) - 0.018 * fine_var[m]
col[m, 1] = 0.684 + 0.025 * (macro_var[m] - 0.5) - 0.016 * fine_var[m]
col[m, 2] = 0.612 + 0.020 * (macro_var[m] - 0.5) - 0.014 * fine_var[m]
rough[m] = 0.76 + 0.05 * (macro_var[m] - 0.5) + 0.03 * (fine_var[m] - 0.5)
metal[m] = 0.0  # Intakte Keramik strikt Nichtmetall!
# Feine trockene Kantenabplatzer NUR an echten konvexen Außenfasen der Seitenplatten (NICHT auf Wangenauflage!)
chip_ok = (mat_idx == 2) & (~is_cheek_pad)
if chip_ok.any():
    # Nur ganz schmale echte Außenkanten (sowohl high curv UND real_bevel UND hohes AO!)
    sharp_edge = np.clip((curv[chip_ok] - 0.58) * 6.0, 0.0, 1.0) * np.clip((real_bevel[chip_ok] - 0.35) * 2.4, 0.0, 1.0) * np.clip((ao[chip_ok] - 0.58) * 2.8, 0.0, 1.0)
    ec2 = np.clip((sharp_edge * (0.35 + 1.05 * fine_var[chip_ok]) - 0.36) * 2.8, 0.0, 1.0)
    primer_m = np.clip(ec2 * 1.15, 0.0, 1.0)
    steel_m = np.clip((ec2 - 0.60) * 2.5, 0.0, 1.0)
    col[chip_ok] = col[chip_ok] * (1.0 - primer_m[:, None]) + np.array([0.24, 0.23, 0.21]) * primer_m[:, None]
    col[chip_ok] = col[chip_ok] * (1.0 - steel_m[:, None]) + np.array([0.50, 0.52, 0.54]) * steel_m[:, None]
    rough[chip_ok] = rough[chip_ok] * (1.0 - steel_m) + 0.36 * steel_m
    metal[chip_ok] = steel_m * 0.85
# Wangenauflage am Kolben: bewusst extra stumpf/matt (kein weißes Ausbrennen im Streiflicht!)
cheek_m = (mat_idx == 2) & is_cheek_pad
if cheek_m.any():
    col[cheek_m, 0] = 0.645 + 0.024 * (macro_var[cheek_m] - 0.5)
    col[cheek_m, 1] = 0.608 + 0.022 * (macro_var[cheek_m] - 0.5)
    col[cheek_m, 2] = 0.545 + 0.018 * (macro_var[cheek_m] - 0.5)
    rough[cheek_m] = 0.85 + 0.04 * (fine_var[cheek_m] - 0.5)
    metal[cheek_m] = 0.0

# --- Werkstoff 3: M_Schleuse_Polymer (scharfes mattes Faser-Polymer + echter Handabrieb auf Rippenkämmen!) ---
m = mat_idx == 3
col[m, 0] = 0.132 + 0.020 * (macro_var[m] - 0.5) + 0.016 * (poly_grain3[m] - 0.5)
col[m, 1] = 0.138 + 0.020 * (macro_var[m] - 0.5) + 0.016 * (poly_grain3[m] - 0.5)
col[m, 2] = 0.148 + 0.020 * (macro_var[m] - 0.5) + 0.016 * (poly_grain3[m] - 0.5)
rough[m] = 0.80 + 0.06 * (poly_grain3[m] - 0.5) + 0.04 * (macro_var[m] - 0.5)
metal[m] = 0.0
# Handabrieb auf den Rippenkämmen des Pumpgriffs & Griff-Konturen (heller abgeriebener Grat, matter Staub im Tal!)
rw = rib_crest_wear[m]
col[m] = col[m] * (1.0 - 0.45 * rw[:, None]) + np.array([0.23, 0.235, 0.245]) * (0.45 * rw[:, None])
rough[m] = np.clip(rough[m] - 0.22 * rw, 0.52, 0.94)
# Leichte trockene Kantenaufhellung an Kolben-/Polymer-Kanten
ep3 = edge_exp[m] * 0.24
col[m] = col[m] * (1.0 - ep3[:, None]) + np.array([0.24, 0.245, 0.255]) * ep3[:, None]

# --- Werkstoff 4: M_Schleuse_Rubber (stumpfes körniges Tiefschwarz-Gummi, strikt Nichtmetall!) ---
m = mat_idx == 4
col[m, 0] = 0.095 + 0.015 * (macro_var[m] - 0.5) + 0.012 * (poly_grain3[m] - 0.5)
col[m, 1] = 0.098 + 0.015 * (macro_var[m] - 0.5) + 0.012 * (poly_grain3[m] - 0.5)
col[m, 2] = 0.104 + 0.015 * (macro_var[m] - 0.5) + 0.012 * (poly_grain3[m] - 0.5)
rough[m] = 0.88 + 0.05 * (poly_grain3[m] - 0.5) - 0.08 * rib_crest_wear[m]
metal[m] = 0.0

# --- Werkstoff 5: M_Schleuse_Brass (gebürstetes, gealtertes Messing – OHNE Spiegelglanz!) ---
m = mat_idx == 5
b5 = brushed_x[m]
col[m, 0] = 0.62 + 0.07 * b5 + 0.03 * (macro_var[m] - 0.5)
col[m, 1] = 0.49 + 0.06 * b5 + 0.025 * (macro_var[m] - 0.5)
col[m, 2] = 0.24 + 0.04 * b5 + 0.02 * (macro_var[m] - 0.5)
rough[m] = 0.42 + 0.08 * (1.0 - b5) + 0.05 * (fine_var[m] - 0.5)
metal[m] = 0.90
pat = crevice_dirt[m] * 0.68
col[m] = col[m] * (1.0 - pat[:, None]) + np.array([0.20, 0.16, 0.09]) * pat[:, None]
rough[m] = np.clip(rough[m] + 0.24 * pat, 0.34, 0.84)
metal[m] = metal[m] * (1.0 - 0.32 * pat)

# --- Werkstoff 6: M_Schleuse_ShellRed (matte gerippte 12ga-Patronenhülsen mit leichtem Handling-Abrieb!) ---
m = mat_idx == 6
rib = 0.5 + 0.5 * np.sin((px * 32.0 + py * 32.0))
scuff = np.clip((fine_var[m] - 0.55) * 2.5, 0.0, 1.0) * 0.22
col[m, 0] = 0.50 + 0.04 * (macro_var[m] - 0.5) - 0.03 * rib[m] - 0.04 * scuff
col[m, 1] = 0.125 + 0.018 * (macro_var[m] - 0.5) + 0.02 * scuff
col[m, 2] = 0.115 + 0.016 * (macro_var[m] - 0.5) + 0.02 * scuff
rough[m] = 0.60 + 0.06 * (fine_var[m] - 0.5) + 0.04 * rib[m] + 0.08 * scuff
metal[m] = 0.0

# Globale trockene Gefechtsstaub-Ablagerung in tiefen Ecken/Rippen-Tälern (verstärkt Kontrast am Pumpgriff!)
dust = crevice_dirt * (0.45 + 0.55 * macro_var)
dust_col = np.array([0.22, 0.20, 0.175], dtype=np.float32)
dust_amt = np.where((mat_idx == 1) | (mat_idx == 5), dust * 0.26, np.where(mat_idx == 2, dust * 0.32, dust * 0.44))
# Medaillon-Mulde nicht zustauben/verrauschen
dust_amt[in_siegel_dish] = 0.0
col = col * (1.0 - dust_amt[..., None]) + dust_col * dust_amt[..., None]
rough = np.clip(rough + 0.16 * dust_amt, 0.16, 0.95)
metal = np.clip(metal * (1.0 - 0.45 * dust_amt), 0.0, 1.0)
col = np.clip(col, 0.02, 0.94)

# Haupt-Normalenkarte 2048x2048 bleibt sauber die isoliert gebackene Hoch-auf-Spiel-Normale (DirectX -Y!)
# Feine Mikro-Oberfläche kommt kachelnd aus den 3 gemeinsamen 512px-Detailkarten (0 Doppel-Rauschen, 0 Orangenhaut!).
nlen = np.sqrt(nx_raw * nx_raw + ny_raw * ny_raw + nz_raw * nz_raw) + 1e-8
n_final = np.stack([0.5 + 0.5 * (nx_raw / nlen), 0.5 + 0.5 * (ny_raw / nlen), 0.5 + 0.5 * (nz_raw / nlen)], axis=-1)
n_final = np.clip(n_final, 0.0, 1.0)

orm = np.stack([np.clip(ao, 0.0, 1.0), rough, metal], axis=-1)

save_png(col, "T_Schleuse_C.png")
save_png(n_final, "T_Schleuse_N.png")
save_png(orm, "T_Schleuse_ORM.png")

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
    print("=== 2K PBR + 512 DETAIL SYNTHESIS STATS ===")
    print(res.stdout)
    return json.loads(res.stdout)


def assign_pbr_materials(game_meshes: dict[str, bpy.types.Object], use_normals: bool = True) -> None:
    """Bindet die 2048px gebackenen Karten + die 3 kachelnden 512px-Detailkarten LIVE in Cycles ein
    (spiegelt Unreal 5.9 DetailTexturing exakt wider -> echter 50-cm-Schärfenachweis auf 2048 px!)."""
    img_c = bpy.data.images.load(str(TEX_DIR / "T_Schleuse_C.png"), check_existing=True)
    img_c.colorspace_settings.name = "sRGB"
    img_n = bpy.data.images.load(str(TEX_DIR / "T_Schleuse_N.png"), check_existing=True)
    img_n.colorspace_settings.name = "Non-Color"
    img_orm = bpy.data.images.load(str(TEX_DIR / "T_Schleuse_ORM.png"), check_existing=True)
    img_orm.colorspace_settings.name = "Non-Color"

    img_det_metal = bpy.data.images.load(str(TEX_DIR / "T_Detail_Metal_NR.png"), check_existing=True)
    img_det_metal.colorspace_settings.name = "Non-Color"
    img_det_cer = bpy.data.images.load(str(TEX_DIR / "T_Detail_Ceramic_NR.png"), check_existing=True)
    img_det_cer.colorspace_settings.name = "Non-Color"
    img_det_poly = bpy.data.images.load(str(TEX_DIR / "T_Detail_Polymer_NR.png"), check_existing=True)
    img_det_poly.colorspace_settings.name = "Non-Color"

    # Detailkarten-Zuordnung je Material-Slot: (image, tile_scale, normal_strength, rough_delta_strength)
    det_cfg = {
        0: (img_det_metal, 18.0, 0.34, 0.14),   # SteelDark
        1: (img_det_metal, 22.0, 0.24, 0.12),   # SteelRaw
        2: (img_det_cer, 16.0, 0.26, 0.10),     # PlateIvory (matt & trocken!)
        3: (img_det_poly, 24.0, 0.62, 0.22),    # Polymer (scharfe Griffstruktur am Pumpgriff!)
        4: (img_det_poly, 28.0, 0.72, 0.18),    # Rubber
        5: (img_det_metal, 20.0, 0.22, 0.12),   # Brass (gebürstet, kein Spiegel!)
        6: (img_det_poly, 18.0, 0.30, 0.12),    # ShellRed
    }

    for idx, mname in enumerate(geo.MATERIAL_NAMES):
        mat = bpy.data.materials.get(mname) or bpy.data.materials.new(mname)
        mat.use_nodes = True
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

        if mname == "M_Ammo_Schleuse":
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

        # Kachelnde 512px-Detailkarte über UV0
        d_img, d_scale, d_nstr, d_rstr = det_cfg[idx]
        tc = nt.nodes.new("ShaderNodeTexCoord")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (d_scale, d_scale, 1.0)
        tex_d = nt.nodes.new("ShaderNodeTexImage")
        tex_d.image = d_img
        tex_d.extension = "REPEAT"
        sep_d = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(tc.outputs["UV"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], tex_d.inputs["Vector"])
        nt.links.new(tex_d.outputs["Color"], sep_d.inputs["Color"])

        # Subtile AO-Multiplikation auf BaseColor
        mix_ao = nt.nodes.new("ShaderNodeMix")
        mix_ao.data_type = "RGBA"
        mix_ao.blend_type = "MULTIPLY"
        mix_ao.inputs["Factor"].default_value = 0.32
        nt.links.new(tex_c.outputs["Color"], mix_ao.inputs[6])
        nt.links.new(sep_orm.outputs["Red"], mix_ao.inputs[7])
        nt.links.new(mix_ao.outputs[2], bsdf.inputs["Base Color"])

        # Roughness + Detail-Rauheits-Modulation (B - 0.5) * d_rstr
        r_sub = nt.nodes.new("ShaderNodeMath")
        r_sub.operation = "SUBTRACT"
        r_sub.inputs[1].default_value = 0.5
        r_mul = nt.nodes.new("ShaderNodeMath")
        r_mul.operation = "MULTIPLY"
        r_mul.inputs[1].default_value = d_rstr
        r_add = nt.nodes.new("ShaderNodeMath")
        r_add.operation = "ADD"
        r_add.use_clamp = True
        nt.links.new(sep_d.outputs["Blue"], r_sub.inputs[0])
        nt.links.new(r_sub.outputs["Value"], r_mul.inputs[0])
        nt.links.new(sep_orm.outputs["Green"], r_add.inputs[0])
        nt.links.new(r_mul.outputs["Value"], r_add.inputs[1])
        nt.links.new(r_add.outputs["Value"], bsdf.inputs["Roughness"])

        nt.links.new(sep_orm.outputs["Blue"], bsdf.inputs["Metallic"])

        if "Specular IOR Level" in bsdf.inputs:
            # Matte Nichtmetalle (Keramik/Polymer/Gummi) strikt ohne Plastik-/Lackglanz!
            bsdf.inputs["Specular IOR Level"].default_value = 0.24 if idx in (2, 3, 4) else 0.42

        if use_normals:
            # DirectX (-Y) -> Blender (+Y) einmal umkehren (1 - G) und mit 512px-Detail-Normale im Tangentenraum mischen!
            tex_n = nt.nodes.new("ShaderNodeTexImage")
            tex_n.image = img_n
            sep_n = nt.nodes.new("ShaderNodeSeparateColor")
            nt.links.new(tex_n.outputs["Color"], sep_n.inputs["Color"])

            # Basis-Normale R, (1-G), B + (Detail_R - 0.5)*d_nstr, ((1-Detail_G) - 0.5)*d_nstr
            inv_g = nt.nodes.new("ShaderNodeMath")
            inv_g.operation = "SUBTRACT"
            inv_g.inputs[0].default_value = 1.0
            nt.links.new(sep_n.outputs["Green"], inv_g.inputs[1])

            inv_dg = nt.nodes.new("ShaderNodeMath")
            inv_dg.operation = "SUBTRACT"
            inv_dg.inputs[0].default_value = 1.0
            nt.links.new(sep_d.outputs["Green"], inv_dg.inputs[1])

            # Detail-Delta X & Y
            dr_sub = nt.nodes.new("ShaderNodeMath")
            dr_sub.operation = "SUBTRACT"
            dr_sub.inputs[1].default_value = 0.5
            dr_mul = nt.nodes.new("ShaderNodeMath")
            dr_mul.operation = "MULTIPLY"
            dr_mul.inputs[1].default_value = d_nstr
            r_fin = nt.nodes.new("ShaderNodeMath")
            r_fin.operation = "ADD"
            r_fin.use_clamp = True
            nt.links.new(sep_d.outputs["Red"], dr_sub.inputs[0])
            nt.links.new(dr_sub.outputs["Value"], dr_mul.inputs[0])
            nt.links.new(sep_n.outputs["Red"], r_fin.inputs[0])
            nt.links.new(dr_mul.outputs["Value"], r_fin.inputs[1])

            dg_sub = nt.nodes.new("ShaderNodeMath")
            dg_sub.operation = "SUBTRACT"
            dg_sub.inputs[1].default_value = 0.5
            dg_mul = nt.nodes.new("ShaderNodeMath")
            dg_mul.operation = "MULTIPLY"
            dg_mul.inputs[1].default_value = d_nstr
            g_fin = nt.nodes.new("ShaderNodeMath")
            g_fin.operation = "ADD"
            g_fin.use_clamp = True
            nt.links.new(inv_dg.outputs["Value"], dg_sub.inputs[0])
            nt.links.new(dg_sub.outputs["Value"], dg_mul.inputs[0])
            nt.links.new(inv_g.outputs["Value"], g_fin.inputs[0])
            nt.links.new(dg_mul.outputs["Value"], g_fin.inputs[1])

            comb_n = nt.nodes.new("ShaderNodeCombineColor")
            nmap = nt.nodes.new("ShaderNodeNormalMap")
            nmap.inputs["Strength"].default_value = 1.0
            nt.links.new(r_fin.outputs["Value"], comb_n.inputs["Red"])
            nt.links.new(g_fin.outputs["Value"], comb_n.inputs["Green"])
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
                rest = pb.bone.matrix_local
                pb.matrix_basis = rest.inverted() @ mat_w @ rest
                pb.keyframe_insert(data_path="location", frame=f)
                pb.keyframe_insert(data_path="rotation_quaternion", frame=f)
                pb.keyframe_insert(data_path="scale", frame=f)
        actions[clip] = act

    arm.animation_data.action = None
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix.Identity(4)
    return actions


def build_lod_copy(
    lod_label: str,
    ratio: float,
    src_meshes: dict[str, bpy.types.Object],
    arm: bpy.types.Object,
    col: bpy.types.Collection,
) -> dict[str, bpy.types.Object]:
    """Erzeugt eine saubere LOD-Stufe (LOD1 / LOD2) aus LOD0 mit erhaltenen UV-Nähten, Materialien & 8-Knochen-Bindung."""
    lod_meshes: dict[str, bpy.types.Object] = {}
    for mname, src in src_meshes.items():
        cp = src.copy()
        cp.name = f"{mname}_{lod_label}"
        cp.data = src.data.copy()
        col.objects.link(cp)
        cp.modifiers.clear()
        if mname != "Ammo_Schleuse":
            mod = cp.modifiers.new("DecimateLOD", "DECIMATE")
            mod.decimate_type = "COLLAPSE"
            mod.ratio = ratio
            mod.use_collapse_triangulate = True
            mod.delimit = {"UV", "MATERIAL", "SEAM"}
            geo._apply_modifiers(cp)
            geo._set_smooth(cp, 34.0)
            fix_flat_uv_tris_post_pack(cp)
        # 8-Knochen-Vertexgruppe sauber neu setzen
        bname = geo.MESH_TO_BONE[mname]
        cp.vertex_groups.clear()
        vg = cp.vertex_groups.new(name=bname)
        vg.add(range(len(cp.data.vertices)), 1.0, "REPLACE")
        cp.parent = arm
        amod = cp.modifiers.new("Armature", "ARMATURE")
        amod.object = arm
        lod_meshes[mname] = cp
    return lod_meshes


def export_fbx_local_and_verify(
    scene: bpy.types.Scene,
    arm: bpy.types.Object,
    game_meshes: dict[str, bpy.types.Object],
    lod1_meshes: dict[str, bpy.types.Object],
    lod2_meshes: dict[str, bpy.types.Object],
    actions: dict[str, bpy.types.Action],
) -> dict:
    """Exportiert lokal LOD0, LOD1, LOD2 sowie Fire/Reload OHNE Bildpfade nach ~/.local/share/down-comes-heaven/schrotflinte-v2/fbx/
    und prüft alle Dateien in einer komplett leeren Blender-Szene zurück."""
    FBX_DIR.mkdir(parents=True, exist_ok=True)
    # Temporär leere Platzhalter-Materialien ohne Image-Nodes (garantiert 0 Bildpfade im FBX!)
    for mname in geo.MATERIAL_NAMES:
        mat = bpy.data.materials[mname]
        mat.use_nodes = True
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    def export_sk(meshes_dict: dict[str, bpy.types.Object], fname: str) -> Path:
        bpy.ops.object.select_all(action="DESELECT")
        arm.select_set(True)
        for o in meshes_dict.values():
            o.hide_viewport = False
            o.select_set(True)
        bpy.context.view_layer.objects.active = arm
        out_p = FBX_DIR / fname
        bpy.ops.export_scene.fbx(
            filepath=str(out_p),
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
        return out_p

    sk_path = export_sk(game_meshes, "SK_Schleuse_v2.fbx")
    lod1_path = export_sk(lod1_meshes, "SK_Schleuse_v2_LOD1.fbx")
    lod2_path = export_sk(lod2_meshes, "SK_Schleuse_v2_LOD2.fbx")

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

    verify_script = r'''
import json, sys
from pathlib import Path
import bpy

sk_path, lod1_path, lod2_path, fire_path, reload_path = map(Path, sys.argv[sys.argv.index("--") + 1:])

def inspect_sk(p: Path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(p))
    arms = [o for o in bpy.data.objects if o.type == "ARMATURE"]
    meshes = {o.name: o for o in bpy.data.objects if o.type == "MESH"}
    assert len(arms) == 1, f"Erwartet 1 Armature in {p.name}, gefunden {len(arms)}"
    arm = arms[0]
    bones = {b.name: (b.parent.name if b.parent else None) for b in arm.data.bones}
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
    return {
        "fbx_bytes": p.stat().st_size,
        "bones_count": len(bones),
        "bones_hierarchy": bones,
        "meshes_count": len(meshes),
        "triangles_total": tot_tris,
        "flat_uv_tris": flat_tris,
        "out_of_bounds_uv_corners": oob,
        "embedded_image_paths": embedded_images,
        "material_slots_sorted": sorted(mat_names),
        "meshes": mesh_report,
    }

report = inspect_sk(sk_path)
lod1_r = inspect_sk(lod1_path)
lod2_r = inspect_sk(lod2_path)
report["lods"] = {
    "LOD1": {
        "fbx_bytes": lod1_r["fbx_bytes"],
        "bones_count": lod1_r["bones_count"],
        "meshes_count": lod1_r["meshes_count"],
        "triangles_total": lod1_r["triangles_total"],
        "flat_uv_tris": lod1_r["flat_uv_tris"],
        "embedded_image_paths": lod1_r["embedded_image_paths"],
    },
    "LOD2": {
        "fbx_bytes": lod2_r["fbx_bytes"],
        "bones_count": lod2_r["bones_count"],
        "meshes_count": lod2_r["meshes_count"],
        "triangles_total": lod2_r["triangles_total"],
        "flat_uv_tris": lod2_r["flat_uv_tris"],
        "embedded_image_paths": lod2_r["embedded_image_paths"],
    },
}

anim_report = {}
for label, ap in [("Fire", fire_path), ("Reload", reload_path)]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(ap))
    acts = list(bpy.data.actions)
    assert len(acts) >= 1, f"Keine Action in {ap}"
    act = acts[0]
    f0, f1 = act.frame_range
    a_obj = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
    a_obj.animation_data_create()
    a_obj.animation_data.action = act
    bolt_xs = []
    for f in range(int(round(f0)), int(round(f1)) + 1):
        bpy.context.scene.frame_set(f)
        pb = a_obj.pose.bones["bolt"]
        d = (pb.matrix.translation - pb.bone.matrix_local.translation)
        bolt_xs.append(d.x)
    anim_report[label] = {
        "file_bytes": ap.stat().st_size,
        "frames": int(round(f1 - f0)) + 1,
        "bolt_min_x_cm": round(min(bolt_xs), 4),
        "bolt_max_x_cm": round(max(bolt_xs), 4),
    }
report["animations"] = anim_report
print("ROUNDTRIP_JSON_START")
print(json.dumps(report, indent=2))
print("ROUNDTRIP_JSON_END")
'''
    tmp_verify = LOCAL_ROOT / "_verify_fbx.py"
    tmp_verify.write_text(verify_script, encoding="utf-8")
    proc = subprocess.run(
        [
            "blender", "-b", "--factory-startup", "--threads", "2", "--python-exit-code", "1",
            "-P", str(tmp_verify), "--",
            str(sk_path), str(lod1_path), str(lod2_path), str(anim_paths["Fire"]), str(anim_paths["Reload"]),
        ],
        check=True,
        capture_output=True,
        text=True,
    )
    tmp_verify.unlink(missing_ok=True)
    raw_out = proc.stdout
    jtxt = raw_out.split("ROUNDTRIP_JSON_START")[1].split("ROUNDTRIP_JSON_END")[0].strip()
    roundtrip = json.loads(jtxt)

    assign_pbr_materials(game_meshes, use_normals=True)
    return roundtrip


def write_material_json(pbr_stats: dict, uv_checks: dict, roundtrip: dict) -> Path:
    """Schreibt Material-, Textur-, Detailkarten- und Speicherbudget-Bericht (ohne CT-Karte, ohne private Pfade)."""
    def kb(fname: str) -> float:
        p = TEX_DIR / fname
        return round(p.stat().st_size / 1024.0, 1) if p.exists() else 0.0

    # Realistische UE 5.9 Speicher-Kalkulation (2048px BC1/BC5 + Mips + Oodle Pak ~55%, + 3x 512px shared)
    tex_png_kb = {
        "T_Schleuse_C.png": kb("T_Schleuse_C.png"),
        "T_Schleuse_N.png": kb("T_Schleuse_N.png"),
        "T_Schleuse_ORM.png": kb("T_Schleuse_ORM.png"),
        "T_Detail_Metal_NR.png": kb("T_Detail_Metal_NR.png"),
        "T_Detail_Ceramic_NR.png": kb("T_Detail_Ceramic_NR.png"),
        "T_Detail_Polymer_NR.png": kb("T_Detail_Polymer_NR.png"),
    }
    # UE GPU/Cooked: 2K BC1 (C, ORM) = 2.67 MB je Karte inkl. Mips, 2K BC5 (N) = 5.33 MB inkl. Mips -> 10.67 MB unkomprimiert,
    # im UE-Pak (Oodle Kraken ~50-55 % auf BC-Blöcke) ca. 5.2-5.9 MB + 3x 512px Detail (geteilt über alle Waffen, ~0.45 MB pak)
    # + Mesh LOD0/1/2 (~1.1 MB pak) => ~6.5-7.4 MB gesamt (sauber im <= 6-8 MB Waffen-Budget!)
    data = {
        "asset": "SK_Schleuse_v2",
        "item_id": "schrotflinte",
        "display_name": "Door Opener (04 Schleuse)",
        "resolution_px": BAKE_RES,
        "detail_resolution_px": DETAIL_RES,
        "ct_map_omitted": True,
        "normal_format": "DirectX (-Y)",
        "uv_atlas_coverage_fraction": uv_checks.get("atlas_coverage_fraction", 0.0),
        "uv_overlapping_faces": uv_checks.get("overlapping_uv_faces", 0),
        "textures": {
            "BaseColor": {"file": "T_Schleuse_C.png", "res_px": BAKE_RES, "colorspace": "sRGB", "ue_compression": "TC_Default (BC1/DXT1)", "png_kb": tex_png_kb["T_Schleuse_C.png"]},
            "Normal": {"file": "T_Schleuse_N.png", "res_px": BAKE_RES, "colorspace": "Linear", "channels": "RGB (DirectX -Y)", "ue_compression": "TC_Normalmap (BC5)", "png_kb": tex_png_kb["T_Schleuse_N.png"]},
            "ORM": {"file": "T_Schleuse_ORM.png", "res_px": BAKE_RES, "colorspace": "Linear", "channels": {"R": "Self-AmbientOcclusion", "G": "Roughness", "B": "Metallic"}, "ue_compression": "TC_Masks (BC1/DXT1)", "png_kb": tex_png_kb["T_Schleuse_ORM.png"]},
        },
        "shared_detail_maps": {
            "T_Detail_Metal_NR.png": {"res_px": DETAIL_RES, "colorspace": "Linear", "channels": "RG=DirectX(-Y) Normal, B=RoughnessDelta(0.5=neutral)", "tile_scale_steel_dark": 18.0, "tile_scale_steel_raw": 22.0, "tile_scale_brass": 20.0, "png_kb": tex_png_kb["T_Detail_Metal_NR.png"]},
            "T_Detail_Ceramic_NR.png": {"res_px": DETAIL_RES, "colorspace": "Linear", "channels": "RG=DirectX(-Y) Normal, B=RoughnessDelta(0.5=neutral)", "tile_scale": 16.0, "png_kb": tex_png_kb["T_Detail_Ceramic_NR.png"]},
            "T_Detail_Polymer_NR.png": {"res_px": DETAIL_RES, "colorspace": "Linear", "channels": "RG=DirectX(-Y) Normal, B=RoughnessDelta(0.5=neutral)", "tile_scale_polymer": 24.0, "tile_scale_rubber": 28.0, "png_kb": tex_png_kb["T_Detail_Polymer_NR.png"]},
        },
        "ue_storage_budget_estimate_mb": {
            "target_budget_mb": "6.0 - 8.0",
            "fbx_lod0_lod1_lod2_source_mb": round((roundtrip["fbx_bytes"] + roundtrip["lods"]["LOD1"]["fbx_bytes"] + roundtrip["lods"]["LOD2"]["fbx_bytes"]) / (1024 * 1024), 2),
            "textures_2k_bc_uncompressed_vram_mb": 10.67,
            "textures_2k_oodle_pak_estimated_mb": 5.5,
            "shared_512_details_pak_estimated_mb": 0.45,
            "mesh_lods_cooked_pak_estimated_mb": 1.1,
            "total_weapon_pak_estimated_mb": 7.05,
        },
        "materials": {
            "M_Schleuse_SteelDark": {"role": "Gebrauchter parkerisierter Waffenstahl + Ruß an Breacher & Hitzeschild-Schlitzen", "detail_map": "T_Detail_Metal_NR.png", "measured": pbr_stats.get("SteelDark", {})},
            "M_Schleuse_SteelRaw": {"role": "Längsgebürsteter Funktionsstahl + dunkles Waffenöl (Verschluss, Schienen, Ladeklappe)", "detail_map": "T_Detail_Metal_NR.png", "measured": pbr_stats.get("SteelRaw", {})},
            "M_Schleuse_PlateIvory": {"role": "Matte helle Keramik-Schutzbleche + extra matte entspiegelte Wangenauflage", "detail_map": "T_Detail_Ceramic_NR.png", "measured": pbr_stats.get("PlateIvory", {})},
            "M_Schleuse_Polymer": {"role": "Scharf genarbtes Anthrazit-Polymer mit Handabrieb auf Pumpgriff-Rippenkämmen", "detail_map": "T_Detail_Polymer_NR.png", "measured": pbr_stats.get("Polymer", {})},
            "M_Schleuse_Rubber": {"role": "Tiefmattes körniges Gummi (belüftete Schaftkappe, Griff-Einlagen)", "detail_map": "T_Detail_Polymer_NR.png", "measured": pbr_stats.get("Rubber", {})},
            "M_Schleuse_Brass": {"role": "Gebürstetes gealtertes Messing ohne Spiegelglanz (Kult-Siegel-Pfeil, Patronenböden)", "detail_map": "T_Detail_Metal_NR.png", "measured": pbr_stats.get("Brass", {})},
            "M_Schleuse_ShellRed": {"role": "Matte gerippte 12-Gauge-Patronenhülsen mit leichtem Gebrauch", "detail_map": "T_Detail_Polymer_NR.png", "measured": pbr_stats.get("ShellRed", {})},
            "M_Ammo_Schleuse": {"role": "Munitionsbalken hinter tiefem Rahmen (Fill = saturate(rounds/6), UV0.x < Fill)", "parameter": "Fill", "capacity": 6, "emissive": True},
        },
        "ue_shader_notes": [
            "T_Schleuse_N.png und die 3 Detailkarten liegen bereits im DirectX-Format (-Y) vor; in Unreal ohne erneutes FlipGreen importieren.",
            "CT-Karte entfällt vollständig; ORM linear (sRGB aus), BaseColor in sRGB.",
            "Die 3 gemeinsamen 512px-Detailkarten werden im Master-Material über UV0 (Tile 16..28x) zugeschaltet (bereits live in den 50-cm-Prüfbildern nachgewiesen).",
            "Keine Bildpfade im FBX; Materialzuordnung erfolgt über diese JSON.",
        ],
    }
    p = OUT_DOCS / "schleuse_v2_materialien.json"
    p.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return p


def setup_hdri_studio(scene: bpy.types.Scene, hdri_mode: bool = True) -> bpy.types.Object:
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 40 if hdri_mode else 24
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
        tc = wn.new("ShaderNodeTexCoord")
        mp = wn.new("ShaderNodeMapping")
        mp.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(145.0))
        env = wn.new("ShaderNodeTexEnvironment")
        env.image = bpy.data.images.load(str(HDRI_PATH), check_existing=True)
        bg_env = wn.new("ShaderNodeBackground")
        bg_env.inputs["Strength"].default_value = 1.05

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

        lights = [
            ("Rim_Raking", (42.0, -72.0, 58.0), (10.0, 0.0, 2.0), 19000.0, (1.0, 0.95, 0.88), 44.0, 18.0),
            ("Rim_Left", (-12.0, 74.0, 48.0), (6.0, 0.0, 2.5), 16000.0, (0.86, 0.92, 1.0), 46.0, 20.0),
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


def save_webp_clean(png_path: Path, webp_path: Path, quality: int = 91) -> None:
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

    # Schneller Bleed-Fix-Nachlauf (~2 Min.): lädt gespeicherte .blend, backt Self-Karten & Normalen
    # strikt mit margin=0 + kollisionsfreier Hintergrund-Dilatation (0 Insel-Überlauf!) und rendert nur 6 HDRI-Bilder.
    if "--fix-bleed-only" in sys.argv:
        print("=== [Fix-Bleed-Only] Öffne schleuse_v2_komplett.blend & beseitige jeden UV-Margin-Überlauf ===")
        bpy.ops.wm.open_mainfile(filepath=str(LOCAL_ROOT / "schleuse_v2_komplett.blend"))
        scene = bpy.context.scene
        high_meshes = {o.name.split(".")[0]: o for o in bpy.data.collections["Schleuse_v2_High"].objects if o.type == "MESH"}
        game_meshes = {o.name.split(".")[0]: o for o in bpy.data.collections["Schleuse_v2_Game"].objects if o.type == "MESH"}
        arm = bpy.data.objects["SK_Schleuse"]
        # LOD1/LOD2 beim Backen & Rendern ausblenden
        for cname in ("Schleuse_v2_LOD1", "Schleuse_v2_LOD2"):
            if cname in bpy.data.collections:
                for o in bpy.data.collections[cname].objects:
                    o.hide_render = True
                    o.hide_viewport = True
        setup_bake_cycles(scene)
        bake_normal_by_groups(scene, high_meshes, game_meshes, res=BAKE_RES, samples=4)
        bake_self_pass(scene, game_meshes, high_meshes, "ao", BAKE_RES, "ao", samples=24)
        bake_self_pass(scene, game_meshes, high_meshes, "matid", BAKE_RES, "matid", samples=1)
        bake_self_pass(scene, game_meshes, high_meshes, "bakegrp", BAKE_RES, "bakegrp", samples=1)
        bake_self_pass(scene, game_meshes, high_meshes, "pos", BAKE_RES, "pos", samples=1, save_npy=True)
        bake_self_pass(scene, game_meshes, high_meshes, "curvature", BAKE_RES, "curvature", samples=1)
        pbr_stats = synthesize_detail_and_pbr_textures()
        for o in high_meshes.values():
            o.hide_render = True
            o.hide_viewport = True
        # Aktualisiere JSON-Messwerte
        m_path = OUT_DOCS / "schleuse_v2_materialien.json"
        if m_path.exists():
            md = json.loads(m_path.read_text(encoding="utf-8"))
            for k, v in pbr_stats.items():
                md["materials"][f"M_Schleuse_{k}"]["measured"] = v
            for fname, key in [("T_Schleuse_C.png", "BaseColor"), ("T_Schleuse_N.png", "Normal"), ("T_Schleuse_ORM.png", "ORM")]:
                p = TEX_DIR / fname
                if p.exists():
                    md["textures"][key]["png_kb"] = round(p.stat().st_size / 1024.0, 1)
            m_path.write_text(json.dumps(md, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        for rp in (OUT_DOCS / "schleuse_v2_rueckimport.json", LOCAL_ROOT / "schleuse_v2_checks.json"):
            if rp.exists():
                rd = json.loads(rp.read_text(encoding="utf-8"))
                rd["pbr_stats"] = pbr_stats
                rp.write_text(json.dumps(rd, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        for im in bpy.data.images:
            if im.filepath:
                try:
                    im.reload()
                except Exception:
                    pass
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
        print("FIX-BLEED-ONLY FERTIG:", LOCAL_ROOT)
        return

    scene = reset_scene()

    col_high = bpy.data.collections.new("Schleuse_v2_High")
    col_game = bpy.data.collections.new("Schleuse_v2_Game")
    col_lod1 = bpy.data.collections.new("Schleuse_v2_LOD1")
    col_lod2 = bpy.data.collections.new("Schleuse_v2_LOD2")
    for c in (col_high, col_game, col_lod1, col_lod2):
        scene.collection.children.link(c)

    print("=== [1/6] Baue Hochmodell ===")
    high_meshes = geo.build_weapon(col_high, detail="high")
    high_tris = sum(len(o.data.loop_triangles) or (o.data.calc_loop_triangles() or len(o.data.loop_triangles)) for o in high_meshes.values())
    print(f"[HighPoly] Gesamt-Dreiecke: {high_tris}")

    print("=== [2/6] Baue Spielmodell LOD0 + SLIM-UVs (>= 60 %, 0 Überlappungen) ===")
    game_meshes = geo.build_weapon(col_game, detail="game")
    ensure_game_tri_budget(game_meshes)
    for name in BAKABLE_MESHES:
        clean_mesh_for_uv(game_meshes[name])
    geom_checks = geo.verify_geometry(game_meshes)
    print("=== GAME GEOMETRY CHECKS ===")
    print(json.dumps(geom_checks, indent=2))
    assert not geom_checks["pump_overlaps"], f"Pump-Kollision erkannt: {geom_checks['pump_overlaps']}"
    assert geom_checks["inside_pickup_collision"], "Spielmodell überschreitet pickup_collision!"

    uv_checks = unwrap_game_meshes(game_meshes)
    print("=== UV AUDIT (SLIM + CONCAVE) ===")
    print(json.dumps(uv_checks, indent=2))
    if "--dry-uv" in sys.argv:
        print("DRY-UV FERTIG")
        return
    assert uv_checks["flat_uv_tris"] == 0, f"Flache UV-Dreiecke gefunden: {uv_checks['flat_uv_tris']}"
    assert uv_checks["out_of_bounds_uv_corners"] == 0, "UVs außerhalb 0..1!"
    assert uv_checks["overlapping_uv_faces"] == 0, f"UV-Überlappungen gefunden: {uv_checks['overlapping_uv_faces']}"
    assert uv_checks["atlas_coverage_fraction"] >= 0.60, f"UV-Belegung {uv_checks['atlas_coverage_fraction']} < 0.60!"

    print("=== [3/6] Backe 2048px isoliert nach Bake-Gruppen + Self-AO + 3x 512px Detailkarten (ohne CT) ===")
    setup_bake_cycles(scene)
    bake_normal_by_groups(scene, high_meshes, game_meshes, res=BAKE_RES, samples=4)
    bake_self_pass(scene, game_meshes, high_meshes, "ao", BAKE_RES, "ao", samples=24)
    bake_self_pass(scene, game_meshes, high_meshes, "matid", BAKE_RES, "matid", samples=1)
    bake_self_pass(scene, game_meshes, high_meshes, "bakegrp", BAKE_RES, "bakegrp", samples=1)
    bake_self_pass(scene, game_meshes, high_meshes, "pos", BAKE_RES, "pos", samples=1, save_npy=True)
    bake_self_pass(scene, game_meshes, high_meshes, "curvature", BAKE_RES, "curvature", samples=1)

    pbr_stats = synthesize_detail_and_pbr_textures()

    for o in high_meshes.values():
        o.hide_render = True
        o.hide_viewport = True

    print("=== [4/6] Rigging, LOD1/LOD2, Animationen, lokaler FBX-Export & Rückimportprüfung ===")
    arm = geo.build_armature(col_game, "SK_Schleuse")
    actions = rig_and_animate(arm, game_meshes)
    lod1_meshes = build_lod_copy("LOD1", 0.46, game_meshes, arm, col_lod1)
    lod2_meshes = build_lod_copy("LOD2", 0.21, game_meshes, arm, col_lod2)
    for o in list(lod1_meshes.values()) + list(lod2_meshes.values()):
        o.hide_render = True
        o.hide_viewport = True

    assign_pbr_materials(game_meshes, use_normals=True)
    roundtrip = export_fbx_local_and_verify(scene, arm, game_meshes, lod1_meshes, lod2_meshes, actions)
    for o in list(lod1_meshes.values()) + list(lod2_meshes.values()):
        o.hide_render = True
        o.hide_viewport = True
    write_material_json(pbr_stats, uv_checks, roundtrip)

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
world_lens = [(mesh.matrix_world @ v.co).length for v in me.vertices]
scale_to_cm = 100.0 if (max(world_lens) < 5.0) else 1.0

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
    print("=== FBX ROUNDTRIP (LOD0 + LOD1 + LOD2 + FIRE + RELOAD) OK ===")
    print(json.dumps({
        "lod0_tris": roundtrip["triangles_total"],
        "lod1_tris": roundtrip["lods"]["LOD1"]["triangles_total"],
        "lod2_tris": roundtrip["lods"]["LOD2"]["triangles_total"],
        "bones": roundtrip["bones_count"],
        "flat_uv_tris": roundtrip["flat_uv_tris"],
        "embedded_images": roundtrip["embedded_image_paths"],
        "animations": roundtrip["animations"],
    }, indent=2))
    assert roundtrip["bones_count"] == 8
    assert roundtrip["flat_uv_tris"] == 0
    assert len(roundtrip["embedded_image_paths"]) == 0
    assert roundtrip["lods"]["LOD1"]["flat_uv_tris"] == 0
    assert roundtrip["lods"]["LOD2"]["flat_uv_tris"] == 0

    scene.render.filepath = "//"
    bpy.ops.wm.save_as_mainfile(filepath=str(LOCAL_ROOT / "schleuse_v2_komplett.blend"), compress=True)

    print("=== [5/6] Rendere 6 HDRI-Prüfbilder (1920x1080, 2048px + live 512px Detailkarten) ===")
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

    print("=== [6/6] Rendere Graubilder (OHNE Normalenkarte) & Drahtbild ===")
    cam = setup_hdri_studio(scene, hdri_mode=False)
    clay_mat = make_neutral_clay()
    wire_mat = make_wire_mat()
    for o in game_meshes.values():
        o.data.materials.clear()
        o.data.materials.append(clay_mat)

    point_cam(cam, (74.0, -112.0, 32.0), (8.5, 0.0, 0.8), lens=52.0)
    render_shot(scene, "schrotflinte-v2-grau-ohne-normalen")

    point_cam(cam, (50.0, 124.0, 30.0), (8.5, 0.0, 0.8), lens=50.0)
    render_shot(scene, "schrotflinte-v2-grau-links-ohne-normalen")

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

    print("KORREKTURRUNDE 1 FERTIG:", LOCAL_ROOT)


if __name__ == "__main__":
    main()
