#!/usr/bin/env python3
"""Selective LFS-safe staging, UE 5.9 headless import, and JSON-driven material builder
for the separate 'Qualitaet' test map (/Game/QualityTest/...).

Assets:
  - RunnerUE03 (origin/jam/gegner-3d@af7f689): SK_RunnerUE03 + LOD1..3 + 17 PNG + 13 JSON slots
  - Ovid Still 2048 (origin/jam/modelle@259c523): SM_Ovid_Study + 2048/ ONLY + 12 JSON slots

Strict LFS safety:
  - NEVER touches 4096/, .blend/.blend1, or breach_ue.
  - --dry-run runs completely offline in pure Python without Unreal or Git LFS downloads.
  - --print-lfs-includes prints exact minimal git lfs pull --include commands.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import subprocess
import sys
from typing import Any

# Reuse verified pure-Python helpers (Sobel height->normal baker, LFS pointer parser, PNG size reader).
TOOLS_DIR = pathlib.Path(__file__).resolve().parent.parent
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

import import_models as im  # type: ignore  # noqa: E402

try:
    import unreal  # type: ignore

    IN_UNREAL = True
except ImportError:
    unreal = None
    IN_UNREAL = False

QUALITY_GRAPH_VERSION = "qt-mat-v1"


def assert_quality_path_allowed(repo_rel: str, manifest: dict[str, Any]) -> None:
    im.assert_allowed_lfs_path(repo_rel)
    norm = repo_rel.replace("\\", "/").strip("/")
    low = norm.lower()
    for suf in manifest.get("forbiddenSuffixes", [".blend", ".blend1"]):
        if low.endswith(str(suf).lower()):
            raise ValueError(f"Gesperrte Dateiendung im Qualitaetstest: {repo_rel}")
    parts = {p.lower() for p in norm.split("/") if p}
    for bad in manifest.get("forbiddenPathParts", ["4096", "breach_ue"]):
        if str(bad).lower() in parts:
            raise ValueError(f"Gesperrter Ordner '{bad}' im Qualitaetstest: {repo_rel}")


def collect_quality_git_files(manifest: dict[str, Any]) -> list[tuple[str, str, str]]:
    """Returns list of (asset_id, commit, repo_rel) strictly whitelisted — zero 4096/, zero .blend."""
    assets = manifest["assets"]
    files: list[tuple[str, str, str]] = []

    # 1. RunnerUE03
    r = assets["runner_ue03"]
    r_commit = str(r["sourceCommit"])
    r_dir = str(r["sourceDir"]).rstrip("/")
    r_items = [
        str(r["metadataJson"]),
        str(r["materialsJson"]),
        f"{r_dir}/{r['skeletalMesh']}",
        *[f"{r_dir}/{lf}" for lf in r.get("lodFiles", [])],
        *[f"{r_dir}/{t}" for t in r.get("textures", [])],
    ]
    for rel in r_items:
        assert_quality_path_allowed(rel, manifest)
        files.append(("runner_ue03", r_commit, rel))
    fb_anim = r.get("fallbackAnimSource")
    if isinstance(fb_anim, dict) and fb_anim.get("sourceFile"):
        anim_rel = str(fb_anim["sourceFile"])
        assert_quality_path_allowed(anim_rel, manifest)
        files.append(("runner_ue03", str(fb_anim["sourceCommit"]), anim_rel))

    # 2. Ovid Still 2048 ONLY
    o = assets["ovid_still_2048"]
    o_commit = str(o["sourceCommit"])
    o_dir = str(o["sourceDir"]).rstrip("/")
    o_items = [
        str(o["checksJson"]),
        str(o["materialsJson"]),
        f"{o_dir}/{o['staticMesh']}",
        *[f"{o_dir}/{t}" for t in o.get("textures", [])],
    ]
    for rel in o_items:
        assert_quality_path_allowed(rel, manifest)
        files.append(("ovid_still_2048", o_commit, rel))

    return files


def print_quality_lfs_includes(manifest: dict[str, Any]) -> None:
    files = collect_quality_git_files(manifest)
    by_commit: dict[str, list[str]] = {}
    for _aid, commit, rel in files:
        by_commit.setdefault(commit, []).append(rel)
    exclude_glob = "*.blend,*.blend1,**/4096/**,art-source/export/plants/breach_ue/**"
    print("# Selektive LFS-Includes fuer Testkarte Qualitaet (strikt OHNE 4096/, .blend, breach_ue):")
    for commit, rels in sorted(by_commit.items()):
        inc = ",".join(sorted(set(rels)))
        print(f"# Commit {commit} ({len(set(rels))} Dateien):")
        print(f'git lfs pull --include="{inc}" --exclude="{exclude_glob}"')


def stage_quality_files(
    manifest: dict[str, Any],
    repo_root: pathlib.Path,
    staging_root: pathlib.Path,
    resolve_lfs: bool,
) -> list[dict[str, Any]]:
    staged: list[dict[str, Any]] = []
    for asset_id, commit, rel in collect_quality_git_files(manifest):
        assert_quality_path_allowed(rel, manifest)
        dest = staging_root / asset_id / rel
        im._export_git_file(repo_root, commit, rel, dest, resolve_lfs=resolve_lfs)
        size_b, is_ptr = im.effective_file_size(dest)
        staged.append(
            {
                "asset_id": asset_id,
                "commit": commit,
                "repo_rel": rel,
                "bytes": size_b,
                "is_lfs_pointer": is_ptr,
            }
        )
    return staged


def ue_import_quality_texture(
    src_file: pathlib.Path,
    dest_path: str,
    kind: str,
    flip_green: bool,
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool]:
    """Imports a texture for the quality test:
      - 'color': sRGB TC_DEFAULT
      - 'normal': linear TC_NORMALMAP, flip_green_channel=flip_green (+Y OpenGL -> UE DirectX)
      - 'rgba_linear': linear TC_DEFAULT (preserves full RGBA alpha for ARCT thickness!)
      - 'orm_linear': linear TC_MASKS (R=AO, G=Roughness, B=Metallic)
    """
    name = im.asset_name_from_file(src_file.name)
    obj_path = f"{dest_path}/{name}"
    sig = im.hash_inputs([src_file], {"kind": kind, "flip_green": flip_green, "dest": dest_path})
    if not force and state.get(obj_path) == sig and unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        return unreal.EditorAssetLibrary.load_asset(obj_path), False

    task = unreal.AssetImportTask()
    task.filename = str(src_file)
    task.destination_path = dest_path
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    tex = unreal.EditorAssetLibrary.load_asset(obj_path)
    if tex is not None:
        if kind == "normal":
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("flip_green_channel", bool(flip_green))
        elif kind == "orm_linear":
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        elif kind == "rgba_linear":
            # Keep TC_DEFAULT + sRGB=False so the 4th channel (ARCT.A thickness) is preserved intact.
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        else:
            tex.set_editor_property("srgb", True)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)
        state[obj_path] = sig
    return tex, True


def _ue_open_or_reset_material(dest_path: str, mat_name: str, sig: str, state: dict[str, str], force: bool) -> tuple[Any, bool]:
    obj_path = f"{dest_path}/{mat_name}"
    existed = unreal.EditorAssetLibrary.does_asset_exist(obj_path)
    if existed and not force and state.get(obj_path) == sig:
        return unreal.EditorAssetLibrary.load_asset(obj_path), False
    mel = unreal.MaterialEditingLibrary
    if existed:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        mel.delete_all_material_expressions(mat)
    else:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        mat = asset_tools.create_asset(mat_name, dest_path, unreal.Material, unreal.MaterialFactoryNew())
    return mat, True


def _ue_make_channel_formula(
    mel: Any,
    mat: Any,
    arct_smp: Any,
    spec: Any,
    x: int,
    y: int,
    errors: list[str],
    label: str,
) -> Any:
    """Builds scalar expression from either a float constant or RunnerUE03 JSON formula {channel, multiply, add, clamp}."""
    if isinstance(spec, (int, float)):
        c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
        c.set_editor_property("r", float(spec))
        return c
    if isinstance(spec, dict) and arct_smp is not None:
        ch = str(spec.get("channel", "ARCT.A")).split(".")[-1].upper()
        if ch not in ("R", "G", "B", "A"):
            ch = "A"
        mul = float(spec.get("multiply", 1.0))
        add = float(spec.get("add", 0.0))
        do_clamp = bool(spec.get("clamp", True))
        hlsl = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
        hlsl.set_editor_property("description", label)
        hlsl.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        expr = f"V * {mul:.6f} + {add:.6f}"
        hlsl.set_editor_property("code", f"return saturate({expr});" if do_clamp else f"return {expr};")
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", "V")
        hlsl.set_editor_property("inputs", [ci])
        im._ue_connect(mel, arct_smp, ch, hlsl, "V", errors, label)
        return hlsl
    c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
    c.set_editor_property("r", 0.0)
    return c


def ue_build_runner_ue03_materials(
    mat_json: dict[str, Any],
    dest_mat_path: str,
    textures_by_name: dict[str, Any],
    relief_normals_by_name: dict[str, Any],
    state: dict[str, str],
    force: bool,
) -> tuple[dict[str, Any], int, list[str]]:
    """Builds all 13 RunnerUE03 materials dynamically from RunnerUE03/materials.json."""
    mel = unreal.MaterialEditingLibrary
    built: dict[str, Any] = {}
    errors: list[str] = []
    changed = 0

    for slot_name, slot_spec in sorted(mat_json.get("slots", {}).items(), key=lambda kv: int(kv[1].get("index", 0))):
        sig = hashlib.sha256(
            json.dumps({"v": QUALITY_GRAPH_VERSION, "slot": slot_name, "spec": slot_spec}, sort_keys=True).encode("utf-8")
        ).hexdigest()
        mat, dirty = _ue_open_or_reset_material(dest_mat_path, slot_name, sig, state, force)
        if mat is None:
            errors.append(f"{slot_name}: Material konnte nicht erstellt werden")
            continue
        if dirty:
            imgs = slot_spec.get("images", {})
            vals = slot_spec.get("values", {})
            trans_spec = vals.get("Transmission Weight", 0.0)
            sss_spec = vals.get("Subsurface Weight", 0.0)
            coat_w = float(vals.get("Coat Weight", 0.0) or 0.0)
            coat_r = float(vals.get("Coat Roughness", 0.1) or 0.1)
            em_str = float(vals.get("Emission Strength", 0.0) or 0.0)
            norm_str = float(vals.get("normal_strength", 1.0) or 1.0)
            metallic = float(vals.get("Metallic", 0.0) or 0.0)

            is_trans_const = isinstance(trans_spec, (int, float)) and float(trans_spec) > 0.3
            has_sss = (isinstance(sss_spec, dict)) or (isinstance(sss_spec, (int, float)) and float(sss_spec) > 0.01)

            if is_trans_const:
                mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
                mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
                mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
            else:
                mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
                if has_sss:
                    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
                elif coat_w > 0.01:
                    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
                else:
                    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
            mat.set_editor_property("two_sided", False)

            c_tex = textures_by_name.get(str(imgs.get("Color", "")))
            n_tex = textures_by_name.get(str(imgs.get("Normal", "")))
            a_tex = textures_by_name.get(str(imgs.get("ARCT", "")))
            d_tex = textures_by_name.get(str(imgs.get("Detail", "")))
            r_tex = textures_by_name.get(str(imgs.get("Relief", "")))
            rn_tex = relief_normals_by_name.get(str(imgs.get("Relief", "")))

            c_smp = None
            if c_tex is not None:
                c_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, -320)
                c_smp.set_editor_property("texture", c_tex)
                c_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)

            a_smp = None
            if a_tex is not None:
                a_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, -40)
                a_smp.set_editor_property("texture", a_tex)
                a_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)

            # BaseColor (with optional Moss color_multiplier = 0.32 + 1.98 * Relief)
            base_expr = c_smp
            base_pin = "RGB"
            if c_smp is not None and vals.get("color_multiplier") and r_tex is not None:
                uv0 = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1340, -560)
                r_scale = float((slot_spec.get("relief") or {}).get("uv_scale", 1.0))
                uv_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1160, -560)
                uv_mul.set_editor_property("const_b", r_scale)
                im._ue_connect(mel, uv0, "", uv_mul, "A", errors, f"{slot_name}.MossUV")
                r_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, -560)
                r_smp.set_editor_property("texture", r_tex)
                r_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
                im._ue_connect(mel, uv_mul, "", r_smp, "UVs", errors, f"{slot_name}.MossReliefUV")
                cmul = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -520, -420)
                cmul.set_editor_property("description", "MossColorMul")
                cmul.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                cmul.set_editor_property("code", "return Col * (0.32 + 1.98 * Rel);")
                ci_c, ci_r = unreal.CustomInput(), unreal.CustomInput()
                ci_c.set_editor_property("input_name", "Col")
                ci_r.set_editor_property("input_name", "Rel")
                cmul.set_editor_property("inputs", [ci_c, ci_r])
                im._ue_connect(mel, c_smp, "RGB", cmul, "Col", errors, f"{slot_name}.MossCol")
                im._ue_connect(mel, r_smp, "R", cmul, "Rel", errors, f"{slot_name}.MossRel")
                base_expr = cmul
                base_pin = ""

            if base_expr is not None:
                im._ue_connect_prop(mel, base_expr, base_pin, unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{slot_name}.BaseColor")

            met_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -520, -140)
            met_c.set_editor_property("r", metallic)
            im._ue_connect_prop(mel, met_c, "", unreal.MaterialProperty.MP_METALLIC, errors, f"{slot_name}.Metallic")

            if a_smp is not None:
                im._ue_connect_prop(mel, a_smp, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, errors, f"{slot_name}.AO")
                im._ue_connect_prop(mel, a_smp, "G", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{slot_name}.Roughness")

            # Normal + optional Detail Normal (Whiteout @ UV0*16) or Sobel-baked Relief Normal
            if n_tex is not None:
                n_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, 260)
                n_smp.set_editor_property("texture", n_tex)
                n_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)

                sec_tex = d_tex if d_tex is not None else rn_tex
                sec_cfg = slot_spec.get("detail_normal") if d_tex is not None else slot_spec.get("relief")
                if sec_tex is not None and isinstance(sec_cfg, dict):
                    uv_s = float(sec_cfg.get("uv_scale", 1.0))
                    sec_str = float(sec_cfg.get("strength", 0.73))
                    uv0_n = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1340, 480)
                    uv_m = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1160, 480)
                    uv_m.set_editor_property("const_b", uv_s)
                    im._ue_connect(mel, uv0_n, "", uv_m, "A", errors, f"{slot_name}.DetailUV")
                    sec_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, 480)
                    sec_smp.set_editor_property("texture", sec_tex)
                    sec_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
                    im._ue_connect(mel, uv_m, "", sec_smp, "UVs", errors, f"{slot_name}.DetailUVs")

                    # Whiteout normal blend: normalize(float3(n1.xy + n2.xy, n1.z * n2.z))
                    wo = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -520, 340)
                    wo.set_editor_property("description", "WhiteoutNormalBlend")
                    wo.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                    wo.set_editor_property(
                        "code",
                        f"float3 a = normalize(float3(N1.xy * {norm_str:.4f}, max(0.001, N1.z)));"
                        f"float3 b = normalize(float3(N2.xy * {sec_str:.4f}, max(0.001, N2.z)));"
                        "return normalize(float3(a.xy + b.xy, a.z * b.z));",
                    )
                    ci1, ci2 = unreal.CustomInput(), unreal.CustomInput()
                    ci1.set_editor_property("input_name", "N1")
                    ci2.set_editor_property("input_name", "N2")
                    wo.set_editor_property("inputs", [ci1, ci2])
                    im._ue_connect(mel, n_smp, "RGB", wo, "N1", errors, f"{slot_name}.N1")
                    im._ue_connect(mel, sec_smp, "RGB", wo, "N2", errors, f"{slot_name}.N2")
                    im._ue_connect_prop(mel, wo, "", unreal.MaterialProperty.MP_NORMAL, errors, f"{slot_name}.Normal")
                else:
                    n_wt = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -520, 260)
                    n_wt.set_editor_property("description", "WeightedNormal")
                    n_wt.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                    n_wt.set_editor_property("code", f"return normalize(float3(N.xy * {norm_str:.4f}, max(0.001, N.z)));")
                    ci_n = unreal.CustomInput()
                    ci_n.set_editor_property("input_name", "N")
                    n_wt.set_editor_property("inputs", [ci_n])
                    im._ue_connect(mel, n_smp, "RGB", n_wt, "N", errors, f"{slot_name}.N")
                    im._ue_connect_prop(mel, n_wt, "", unreal.MaterialProperty.MP_NORMAL, errors, f"{slot_name}.Normal")

            # Emissive = BaseColor * Emission Strength
            if em_str > 0.0 and base_expr is not None:
                em_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -280, -240)
                em_mul.set_editor_property("const_b", em_str)
                im._ue_connect(mel, base_expr, base_pin, em_mul, "A", errors, f"{slot_name}.EmA")
                im._ue_connect_prop(mel, em_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{slot_name}.Emissive")

            # Subsurface / ClearCoat / Translucent Opacity
            if is_trans_const:
                op_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 140)
                op_c.set_editor_property("r", max(0.08, 1.0 - float(trans_spec)))
                im._ue_connect_prop(mel, op_c, "", unreal.MaterialProperty.MP_OPACITY, errors, f"{slot_name}.Opacity")
            elif has_sss:
                sss_w = _ue_make_channel_formula(mel, mat, a_smp, sss_spec, -520, 80, errors, f"{slot_name}.SSSWeight")
                im._ue_connect_prop(mel, sss_w, "", unreal.MaterialProperty.MP_OPACITY, errors, f"{slot_name}.SSSOpacity")
                if base_expr is not None:
                    sss_col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -280, 80)
                    sss_col.set_editor_property("const_b", 0.65)
                    im._ue_connect(mel, base_expr, base_pin, sss_col, "A", errors, f"{slot_name}.SSSColA")
                    im._ue_connect_prop(mel, sss_col, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR, errors, f"{slot_name}.SSSColor")
            elif coat_w > 0.01:
                cc_w = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 80)
                cc_w.set_editor_property("r", coat_w)
                cc_r = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 160)
                cc_r.set_editor_property("r", coat_r)
                im._ue_connect_prop(mel, cc_w, "", unreal.MaterialProperty.MP_CLEAR_COAT, errors, f"{slot_name}.ClearCoat")
                im._ue_connect_prop(mel, cc_r, "", unreal.MaterialProperty.MP_CLEAR_COAT_ROUGHNESS, errors, f"{slot_name}.ClearCoatRough")

            mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
            mel.layout_material_expressions(mat)
            compile_errs = list(mel.recompile_material(mat) or [])
            if compile_errs:
                errors.extend([f"{slot_name}: {e}" for e in compile_errs])
            else:
                unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
                state[f"{dest_mat_path}/{slot_name}"] = sig
            changed += 1
        built[slot_name] = mat
        # Also allow short slot name lookup (e.g. "Skin" -> "Runner_Skin")
        if slot_name.startswith("Runner_"):
            built[slot_name[len("Runner_"):]] = mat

    return built, changed, errors


def ue_build_ovid_2048_materials(
    mat_json: dict[str, Any],
    dest_mat_path: str,
    textures_by_role: dict[str, Any],
    state: dict[str, str],
    force: bool,
) -> tuple[dict[str, Any], int, list[str]]:
    """Builds all 12 Ovid 2048 materials dynamically from 2048/Materials.json (shared 4-map atlas)."""
    mel = unreal.MaterialEditingLibrary
    built: dict[str, Any] = {}
    errors: list[str] = []
    changed = 0

    base_tex = textures_by_role.get("Base")
    norm_tex = textures_by_role.get("Normal")
    orm_tex = textures_by_role.get("ORM")
    ct_tex = textures_by_role.get("CT")

    for slot_name, slot_spec in sorted(mat_json.get("slots", {}).items(), key=lambda kv: int(kv[1].get("index", 0))):
        sig = hashlib.sha256(
            json.dumps({"v": QUALITY_GRAPH_VERSION, "slot": slot_name, "spec": slot_spec}, sort_keys=True).encode("utf-8")
        ).hexdigest()
        mat, dirty = _ue_open_or_reset_material(dest_mat_path, slot_name, sig, state, force)
        if mat is None:
            errors.append(f"{slot_name}: Material konnte nicht erstellt werden")
            continue
        if dirty:
            sss_w = float(slot_spec.get("subsurface_weight", 0.0) or 0.0)
            sheen_w = float(slot_spec.get("sheen_weight", 0.0) or 0.0)
            mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
            mat.set_editor_property("two_sided", True)
            if sss_w > 0.01:
                mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
            elif sheen_w > 0.01:
                mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLOTH)
            else:
                mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

            b_smp = None
            if base_tex is not None:
                b_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -920, -280)
                b_smp.set_editor_property("texture", base_tex)
                b_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
                im._ue_connect_prop(mel, b_smp, "RGB", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{slot_name}.BaseColor")

            if orm_tex is not None:
                o_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -920, 0)
                o_smp.set_editor_property("texture", orm_tex)
                o_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
                im._ue_connect_prop(mel, o_smp, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, errors, f"{slot_name}.AO")
                im._ue_connect_prop(mel, o_smp, "G", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{slot_name}.Roughness")
                im._ue_connect_prop(mel, o_smp, "B", unreal.MaterialProperty.MP_METALLIC, errors, f"{slot_name}.Metallic")

            if norm_tex is not None:
                n_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -920, 280)
                n_smp.set_editor_property("texture", norm_tex)
                n_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
                im._ue_connect_prop(mel, n_smp, "RGB", unreal.MaterialProperty.MP_NORMAL, errors, f"{slot_name}.Normal")

            if sss_w > 0.01 and b_smp is not None:
                # Modulate skin/clay subsurface scatter with CT.G (thickness_cm / 4)
                if ct_tex is not None:
                    ct_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -920, 520)
                    ct_smp.set_editor_property("texture", ct_tex)
                    ct_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
                    sss_op = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -460, 480)
                    sss_op.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
                    sss_op.set_editor_property("code", f"return saturate({sss_w:.4f} * (1.0 - 0.55 * Thick));")
                    ci_t = unreal.CustomInput()
                    ci_t.set_editor_property("input_name", "Thick")
                    sss_op.set_editor_property("inputs", [ci_t])
                    im._ue_connect(mel, ct_smp, "G", sss_op, "Thick", errors, f"{slot_name}.CTThick")
                    im._ue_connect_prop(mel, sss_op, "", unreal.MaterialProperty.MP_OPACITY, errors, f"{slot_name}.SSSOpacity")
                else:
                    sc = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -460, 480)
                    sc.set_editor_property("r", sss_w)
                    im._ue_connect_prop(mel, sc, "", unreal.MaterialProperty.MP_OPACITY, errors, f"{slot_name}.SSSOpacity")
                sss_col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -460, 340)
                sss_col.set_editor_property("const_b", 0.72)
                im._ue_connect(mel, b_smp, "RGB", sss_col, "A", errors, f"{slot_name}.SSSColA")
                im._ue_connect_prop(mel, sss_col, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR, errors, f"{slot_name}.SSSColor")
            elif sheen_w > 0.01 and b_smp is not None:
                # Cloth sheen lobe driven by sheen_weight from JSON
                cloth_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -460, 420)
                cloth_c.set_editor_property("r", sheen_w)
                im._ue_connect_prop(mel, cloth_c, "", unreal.MaterialProperty.MP_CLOTH, errors, f"{slot_name}.Cloth")
                fuzz_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -460, 320)
                fuzz_mul.set_editor_property("const_b", 1.15)
                im._ue_connect(mel, b_smp, "RGB", fuzz_mul, "A", errors, f"{slot_name}.FuzzA")
                im._ue_connect_prop(mel, fuzz_mul, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR, errors, f"{slot_name}.FuzzColor")

            mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_NANITE, True)
            mel.layout_material_expressions(mat)
            compile_errs = list(mel.recompile_material(mat) or [])
            if compile_errs:
                errors.extend([f"{slot_name}: {e}" for e in compile_errs])
            else:
                unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
                state[f"{dest_mat_path}/{slot_name}"] = sig
            changed += 1
        built[slot_name] = mat

    return built, changed, errors


def ue_import_ovid_static_mesh(
    src_file: pathlib.Path,
    dest_path: str,
    enable_nanite: bool,
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool]:
    """Imports SM_Ovid_Study.fbx preserving FBX normals, computing MikkTSpace tangents, and enabling Nanite."""
    name = im.asset_name_from_file(src_file.name)
    obj_path = f"{dest_path}/{name}"
    sig = im.hash_inputs([src_file], {"kind": "qt_ovid_static", "nanite": enable_nanite, "dest": dest_path})
    if not force and state.get(obj_path) == sig and unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        return unreal.EditorAssetLibrary.load_asset(obj_path), False

    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm_data = ui.get_editor_property("static_mesh_import_data")
    sm_data.set_editor_property("import_uniform_scale", 1.0)
    sm_data.set_editor_property("combine_meshes", True)
    sm_data.set_editor_property("auto_generate_collision", False)
    sm_data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    sm_data.set_editor_property("normal_generation_method", unreal.FBXNormalGenerationMethod.MIKK_T_SPACE)
    sm_data.set_editor_property("build_nanite", bool(enable_nanite))

    task = unreal.AssetImportTask()
    task.filename = str(src_file)
    task.destination_path = dest_path
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    task.options = ui
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    mesh = unreal.EditorAssetLibrary.load_asset(obj_path)
    if mesh is not None:
        try:
            ns = mesh.get_editor_property("nanite_settings")
            ns.set_editor_property("enabled", bool(enable_nanite))
            mesh.set_editor_property("nanite_settings", ns)
        except Exception:
            pass
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
        state[obj_path] = sig
    return mesh, True


def run_quality_import(
    manifest: dict[str, Any],
    staging_root: pathlib.Path,
    state: dict[str, str],
    force: bool,
) -> dict[str, Any]:
    assets = manifest["assets"]
    mismatches: list[str] = []
    summary: dict[str, Any] = {"runner_ue03": {}, "ovid_still_2048": {}}

    # --- 1. RunnerUE03 ---
    r_cfg = assets["runner_ue03"]
    r_root = staging_root / "runner_ue03"
    r_dir = r_root / r_cfg["sourceDir"]
    r_meta = im.load_json(r_root / r_cfg["metadataJson"])
    r_mats = im.load_json(r_root / r_cfg["materialsJson"])

    # Verify 4 FBX sizes & LOD counts
    r_total_bytes = 0
    for lod_k, fspec in sorted(r_meta.get("files", {}).items()):
        fp = r_dir / fspec["file"]
        if not fp.is_file():
            mismatches.append(f"RunnerUE03 fehlt: {fspec['file']}")
            continue
        actual_b, is_ptr = im.effective_file_size(fp)
        r_total_bytes += actual_b
        if IN_UNREAL and is_ptr:
            mismatches.append(f"RunnerUE03 {fspec['file']} ist ein unaufgeloester LFS-Pointer")
        elif actual_b != int(fspec["bytes"]):
            mismatches.append(f"RunnerUE03 {fspec['file']} Groesse Soll={fspec['bytes']} Ist={actual_b}")

    # Verify 17 textures
    r_tex_objs: dict[str, Any] = {}
    r_relief_norm_objs: dict[str, Any] = {}
    flip_types = set(r_mats.get("textures", {}).get("flip_green_for_directx", ["Normal", "Detail"]))
    for tname in r_cfg.get("textures", []):
        tp = r_dir / tname
        if not tp.is_file():
            mismatches.append(f"RunnerUE03 Textur fehlt: {tname}")
            continue
        actual_b, is_ptr = im.effective_file_size(tp)
        r_total_bytes += actual_b
        if IN_UNREAL and is_ptr:
            mismatches.append(f"RunnerUE03 Textur {tname} ist ein LFS-Pointer")
            continue
        if IN_UNREAL:
            if "_Color." in tname:
                kind, flip = "color", False
            elif "_Normal." in tname:
                kind, flip = "normal", ("Normal" in flip_types)
            elif "_Detail." in tname:
                kind, flip = "normal", ("Detail" in flip_types)
            else:
                kind, flip = "rgba_linear", False
            tex_obj, _ = ue_import_quality_texture(tp, r_cfg["destTexturePath"], kind, flip, state, force)
            if tex_obj is not None:
                r_tex_objs[tname] = tex_obj
            # Bake Sobel tangent-space normal map for Relief height maps (no DDX/DDY 2x2 pixel blocks!)
            if "_Relief." in tname:
                baked_path = r_dir / "_baked_normals" / tname.replace("_Relief.png", "_ReliefN.png")
                im.bake_normal_png_from_height(tp, 0, 2.2, baked_path)
                rn_obj, _ = ue_import_quality_texture(baked_path, r_cfg["destTexturePath"], "normal", False, state, force)
                if rn_obj is not None:
                    r_relief_norm_objs[tname] = rn_obj

    r_changed = 0
    if IN_UNREAL:
        slot_mats, m_ch, m_errs = ue_build_runner_ue03_materials(
            r_mats, r_cfg["destMaterialPath"], r_tex_objs, r_relief_norm_objs, state, force
        )
        r_changed += m_ch
        mismatches.extend(m_errs)

        ext_skel = None
        ext_path = str(r_cfg.get("sharedSkeletonAsset", ""))
        if ext_path and unreal.EditorAssetLibrary.does_asset_exist(ext_path):
            ext_skel = unreal.EditorAssetLibrary.load_asset(ext_path)
        sk_mesh, sk_ch = im.ue_import_skeletal_mesh(
            r_dir / r_cfg["skeletalMesh"],
            [r_dir / lf for lf in r_cfg.get("lodFiles", [])],
            r_cfg["destContentPath"],
            {"uniformScale": 1.0, "importMeshLods": True},
            state,
            force,
            shared_skeleton=ext_skel,
        )
        r_changed += int(sk_ch)
        if sk_mesh is None:
            mismatches.append("SK_RunnerUE03 Import fehlgeschlagen")
        else:
            im.ue_assign_skeletal_materials_by_slot(sk_mesh, slot_mats, None)
            skel = sk_mesh.get_editor_property("skeleton")
            fb_anim = r_cfg.get("fallbackAnimSource")
            if skel is not None and isinstance(fb_anim, dict) and fb_anim.get("sourceFile"):
                af = r_root / str(fb_anim["sourceFile"])
                if af.is_file():
                    im.ue_import_animation(af, skel, str(fb_anim["destContentPath"]), {}, state, force)

    summary["runner_ue03"] = {
        "bones_soll": int(r_meta.get("bones", 0)),
        "lods_soll": r_meta.get("lods", {}),
        "slots_count": len(r_mats.get("slots", {})),
        "textures_count": len(r_cfg.get("textures", [])),
        "source_bytes": r_total_bytes,
        "changed_assets": r_changed,
    }

    # --- 2. Ovid Still 2048 ONLY ---
    o_cfg = assets["ovid_still_2048"]
    o_root = staging_root / "ovid_still_2048"
    o_dir = o_root / o_cfg["sourceDir"]
    # Hard safety check: confirm 4096 directory does NOT exist in staging!
    if (o_dir / "4096").exists():
        mismatches.append("SICHERHEITSFEHLER: 4096/-Ordner darf im Qualitaetstest niemals gestaged werden!")

    o_checks = im.load_json(o_root / o_cfg["checksJson"])
    o_mats = im.load_json(o_root / o_cfg["materialsJson"])
    expected_2048_bytes = (o_checks.get("variants") or {}).get("2048", {}).get("bytes", {})

    o_total_bytes = 0
    for rel_name, exp_b in sorted(expected_2048_bytes.items()):
        assert_quality_path_allowed(rel_name, manifest)
        fp = o_dir / rel_name
        if not fp.is_file():
            mismatches.append(f"Ovid 2048 Datei fehlt: {rel_name}")
            continue
        actual_b, is_ptr = im.effective_file_size(fp)
        o_total_bytes += actual_b
        if IN_UNREAL and is_ptr:
            mismatches.append(f"Ovid 2048 {rel_name} ist ein LFS-Pointer")
        elif actual_b != int(exp_b):
            mismatches.append(f"Ovid 2048 {rel_name} Groesse Soll={exp_b} Ist={actual_b}")

    o_changed = 0
    if IN_UNREAL:
        o_tex_by_role: dict[str, Any] = {}
        role_map = [
            ("Base", "2048/Ovid_Base.png", "color", False),
            ("Normal", "2048/Ovid_Normal.png", "normal", True),
            ("ORM", "2048/Ovid_ORM.png", "orm_linear", False),
            ("CT", "2048/Ovid_CT.png", "rgba_linear", False),
        ]
        for role, rel_png, kind, flip in role_map:
            tp = o_dir / rel_png
            if tp.is_file():
                tex_obj, t_ch = ue_import_quality_texture(tp, o_cfg["destTexturePath"], kind, flip, state, force)
                o_changed += int(t_ch)
                if tex_obj is not None:
                    o_tex_by_role[role] = tex_obj

        o_slot_mats, om_ch, om_errs = ue_build_ovid_2048_materials(
            o_mats, o_cfg["destMaterialPath"], o_tex_by_role, state, force
        )
        o_changed += om_ch
        mismatches.extend(om_errs)

        o_mesh, om_mch = ue_import_ovid_static_mesh(
            o_dir / o_cfg["staticMesh"],
            o_cfg["destContentPath"],
            bool(o_cfg.get("enableNanite", True)),
            state,
            force,
        )
        o_changed += int(om_mch)
        if o_mesh is None:
            mismatches.append("SM_Ovid_Study Import fehlgeschlagen")
        else:
            im.ue_assign_mesh_materials(o_mesh, o_slot_mats, None)

    summary["ovid_still_2048"] = {
        "variant": "2048",
        "triangles_soll": int(o_cfg.get("expectedTriangles", 0)),
        "slots_count": len(o_mats.get("slots", {})),
        "textures_count": len(o_cfg.get("textures", [])),
        "source_bytes": o_total_bytes,
        "nanite_enabled": bool(o_cfg.get("enableNanite", True)),
        "changed_assets": o_changed,
    }

    return {
        "mode": "Unreal 5.9 Quality Import" if IN_UNREAL else "Dry-Run (ohne Unreal)",
        "summary": summary,
        "mismatches": mismatches,
        "status": "OK" if not mismatches else "MISMATCH",
    }


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Selective importer & JSON material builder for Quality Test Map")
    p.add_argument("--manifest", default=os.environ.get("QT_MANIFEST", ""))
    p.add_argument("--staging", default=os.environ.get("QT_STAGING", ""))
    p.add_argument("--report", default=os.environ.get("QT_IMPORT_REPORT", ""))
    p.add_argument("--stage-from-git", action="store_true")
    p.add_argument("--stage-only", action="store_true")
    p.add_argument("--resolve-lfs", action="store_true")
    p.add_argument("--dry-run", action="store_true")
    p.add_argument("--force", action="store_true", default=os.environ.get("QT_FORCE", "0") == "1")
    p.add_argument("--print-lfs-includes", action="store_true")
    return p.parse_args()


def main() -> int:
    args = parse_args()
    here = pathlib.Path(__file__).resolve().parent
    project_dir = here.parent.parent
    repo_root = project_dir.parent

    manifest_path = pathlib.Path(args.manifest) if args.manifest else (here / "quality_manifest.json")
    staging_root = pathlib.Path(args.staging) if args.staging else (project_dir / "Intermediate" / "QualityTestStaging")
    report_path = pathlib.Path(args.report) if args.report else (staging_root / "quality_import_report.json")
    manifest = im.load_json(manifest_path)

    if args.print_lfs_includes:
        print_quality_lfs_includes(manifest)
        return 0

    if args.stage_from_git or args.stage_only:
        staged = stage_quality_files(manifest, repo_root, staging_root, resolve_lfs=args.resolve_lfs)
        total_mb = sum(x["bytes"] for x in staged) / (1024 * 1024)
        print(f"Quality-Staging abgeschlossen: {len(staged)} Dateien, {total_mb:.2f} MiB (resolve_lfs={args.resolve_lfs}, kein 4096/, kein .blend)")
        if args.stage_only:
            return 0

    state_path = staging_root / "quality_import_state.json"
    state = im.load_state(state_path)
    result = run_quality_import(manifest, staging_root, state, args.force)
    if IN_UNREAL and not args.dry_run:
        im.save_state(state_path, state)

    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(json.dumps(result, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"Quality-Import ({result['mode']}): Status={result['status']}, Abweichungen={len(result['mismatches'])}")
    for mm in result["mismatches"]:
        print("  ABWEICHUNG:", mm)
    return 0 if not result["mismatches"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
