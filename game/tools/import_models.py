#!/usr/bin/env python3
"""Headless Unreal Engine 5.9 asset importer and Soll/Ist validator for Outpost.

Reads all expected values (triangles, LODs, bones, clips, parts, pivots, heights,
collision hulls, file sizes) dynamically from the JSON metadata files alongside the
exported models - nothing model-specific is hardcoded here.

Modes:
  1. Inside UnrealEditor-Cmd.exe (-ExecutePythonScript): imports assets idempotently
     (a second run with unchanged sources modifies nothing) and writes a Soll/Ist report.
  2. Outside Unreal (--dry-run): validates manifest, staged files and metadata JSONs
     and generates a Soll-only verification report without touching Unreal.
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

try:
    import unreal  # type: ignore
    IN_UNREAL = True
except ImportError:
    unreal = None
    IN_UNREAL = False


LFS_POINTER_PREFIX = b"version https://git-lfs.github.com/spec/v1"


def read_lfs_pointer_size(path: pathlib.Path) -> int | None:
    """Returns declared byte size if path is an unsmudged Git LFS pointer, else None."""
    if not path.is_file() or path.stat().st_size >= 512:
        return None
    raw = path.read_bytes()
    if not raw.startswith(LFS_POINTER_PREFIX):
        return None
    for line in raw.decode("ascii", errors="ignore").splitlines():
        if line.startswith("size "):
            try:
                return int(line.split()[1])
            except (IndexError, ValueError):
                return 0
    return 0


def effective_file_size(path: pathlib.Path) -> tuple[int, bool]:
    """Returns (byte_size, is_lfs_pointer)."""
    lfs_size = read_lfs_pointer_size(path)
    if lfs_size is not None:
        return lfs_size, True
    return (path.stat().st_size if path.is_file() else 0), False


def sha256_file(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def hash_inputs(paths: list[pathlib.Path], options: dict[str, Any]) -> str:
    h = hashlib.sha256()
    h.update(json.dumps(options, sort_keys=True).encode("utf-8"))
    for p in sorted(paths, key=lambda item: item.as_posix()):
        h.update(p.name.encode("utf-8"))
        h.update(sha256_file(p).encode("ascii"))
    return h.hexdigest()


def asset_name_from_file(filename: str) -> str:
    return pathlib.Path(filename).stem


def load_json(path: pathlib.Path) -> Any:
    return json.loads(path.read_text(encoding="utf-8"))


def save_state(state_path: pathlib.Path, state: dict[str, str]) -> None:
    state_path.parent.mkdir(parents=True, exist_ok=True)
    state_path.write_text(json.dumps(state, indent=2, sort_keys=True), encoding="utf-8")


def load_state(state_path: pathlib.Path) -> dict[str, str]:
    if state_path.is_file():
        try:
            data = json.loads(state_path.read_text(encoding="utf-8"))
            if isinstance(data, dict):
                return {str(k): str(v) for k, v in data.items()}
        except (OSError, json.JSONDecodeError):
            pass
    return {}


def resolve_staged_file(staging_root: pathlib.Path, entry_id: str, rel_path: str) -> pathlib.Path:
    direct = staging_root / entry_id / rel_path
    if direct.is_file():
        return direct
    shared = staging_root / rel_path
    if shared.is_file():
        return shared
    return direct


def uasset_disk_bytes(project_content_dir: pathlib.Path, content_path: str, asset_name: str) -> int:
    rel = content_path.removeprefix("/Game").lstrip("/")
    asset_dir = project_content_dir / rel
    total = 0
    for ext in (".uasset", ".uexp", ".ubulk"):
        candidate = asset_dir / (asset_name + ext)
        if candidate.is_file():
            total += candidate.stat().st_size
    return total


def ue_import_texture(
    src_file: pathlib.Path,
    dest_path: str,
    role: str,
    green_flipped: bool,
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool]:
    name = asset_name_from_file(src_file.name)
    obj_path = f"{dest_path}/{name}"
    sig = hash_inputs([src_file], {"role": role, "green_flipped": green_flipped, "dest": dest_path})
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
        if role == "normal":
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            # Source green channel is already flipped for Unreal (DirectX normal map).
            tex.set_editor_property("flip_green_channel", not green_flipped)
        elif role == "mask_linear":
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        else:
            tex.set_editor_property("srgb", True)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)
        state[obj_path] = sig
    return tex, True


def ue_configure_vertex_colors(static_data: Any, mode: str) -> None:
    if mode == "replace":
        static_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    elif mode == "ignore":
        static_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.IGNORE)


def ue_import_skeletal_mesh(
    src_file: pathlib.Path,
    lod_files: list[pathlib.Path],
    dest_path: str,
    options: dict[str, Any],
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool]:
    name = asset_name_from_file(src_file.name)
    obj_path = f"{dest_path}/{name}"
    sig = hash_inputs([src_file, *lod_files], {"kind": "skeletal", "dest": dest_path, **options})
    if not force and state.get(obj_path) == sig and unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        return unreal.EditorAssetLibrary.load_asset(obj_path), False

    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    sk_data = ui.get_editor_property("skeletal_mesh_import_data")
    sk_data.set_editor_property("import_uniform_scale", float(options.get("uniformScale", 1.0)))
    sk_data.set_editor_property("import_mesh_lo_ds", bool(options.get("importMeshLods", True)))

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
        subsys = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        for lod_idx, lod_path in enumerate(lod_files, start=1):
            subsys.import_lod(mesh, lod_idx, str(lod_path))
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
        skeleton = mesh.get_editor_property("skeleton")
        if skeleton is not None:
            unreal.EditorAssetLibrary.save_loaded_asset(skeleton, only_if_is_dirty=False)
        state[obj_path] = sig
    return mesh, True


def ue_import_animation(
    src_file: pathlib.Path,
    skeleton: Any,
    dest_path: str,
    options: dict[str, Any],
    state: dict[str, str],
    force: bool,
    additive_local_frame_zero: bool = False,
) -> tuple[Any, bool]:
    name = asset_name_from_file(src_file.name)
    obj_path = f"{dest_path}/{name}"
    sig = hash_inputs([src_file], {"kind": "anim", "dest": dest_path, "additive_f0": additive_local_frame_zero, **options})
    if not force and state.get(obj_path) == sig and unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        return unreal.EditorAssetLibrary.load_asset(obj_path), False

    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", False)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_animations", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("skeleton", skeleton)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)

    task = unreal.AssetImportTask()
    task.filename = str(src_file)
    task.destination_path = dest_path
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    task.options = ui
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    anim = unreal.EditorAssetLibrary.load_asset(obj_path)
    if anim is not None:
        if additive_local_frame_zero:
            anim.set_editor_property("additive_anim_type", unreal.AdditiveAnimationType.AAT_LOCAL_SPACE_BASE)
            anim.set_editor_property("ref_pose_type", unreal.AdditiveBasePoseType.ABPT_ANIM_FRAME)
            anim.set_editor_property("ref_pose_seq", anim)
            anim.set_editor_property("ref_frame_index", 0)
        unreal.EditorAssetLibrary.save_loaded_asset(anim, only_if_is_dirty=False)
        state[obj_path] = sig
    return anim, True


def ue_import_static_mesh(
    src_file: pathlib.Path,
    dest_path: str,
    options: dict[str, Any],
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool]:
    name = asset_name_from_file(src_file.name)
    obj_path = f"{dest_path}/{name}"
    sig = hash_inputs([src_file], {"kind": "static", "dest": dest_path, **options})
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
    sm_data.set_editor_property("import_uniform_scale", float(options.get("uniformScale", 1.0)))
    sm_data.set_editor_property("import_mesh_lo_ds", bool(options.get("importMeshLods", True)))
    sm_data.set_editor_property("auto_generate_collision", bool(options.get("autoGenerateCollision", False)))
    sm_data.set_editor_property("combine_meshes", True)
    if "vertexColorImport" in options:
        ue_configure_vertex_colors(sm_data, str(options["vertexColorImport"]))

    task = unreal.AssetImportTask()
    task.filename = str(src_file)
    task.destination_path = dest_path
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    task.options = ui
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    mesh = unreal.EditorAssetLibrary.load_asset(obj_path)
    if mesh is not None:
        state[obj_path] = sig
    return mesh, True


def ue_ensure_world_master_material(dest_path: str, master_name: str, kind: str) -> Any:
    """Creates a minimal shared master material (flat, photo, map, or plant_wetland) once in UE 5.9."""
    obj_path = f"{dest_path}/{master_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        return unreal.EditorAssetLibrary.load_asset(obj_path)

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = asset_tools.create_asset(master_name, dest_path, unreal.Material, unreal.MaterialFactoryNew())
    mel = unreal.MaterialEditingLibrary

    if kind == "flat":
        base_col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -380, -120)
        base_col.set_editor_property("parameter_name", "BaseColor")
        base_col.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
        mel.connect_material_property(base_col, "", unreal.MaterialProperty.MP_BASE_COLOR)

        rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -380, 80)
        rough.set_editor_property("parameter_name", "Roughness")
        rough.set_editor_property("default_value", 0.5)
        mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

        metal = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -380, 180)
        metal.set_editor_property("parameter_name", "Metallic")
        metal.set_editor_property("default_value", 0.0)
        mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)

        emissive_scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -380, 280)
        emissive_scale.set_editor_property("parameter_name", "EmissiveStrength")
        emissive_scale.set_editor_property("default_value", 0.0)
        mul_em = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -160, 240)
        mel.connect_material_expressions(base_col, "", mul_em, "A")
        mel.connect_material_expressions(emissive_scale, "", mul_em, "B")
        mel.connect_material_property(mul_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    elif kind in ("photo", "map"):
        tex_param = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -560, -160)
        tex_param.set_editor_property("parameter_name", "BaseTex")

        tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -560, 60)
        tint.set_editor_property("parameter_name", "BaseColor")
        tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))

        mul_col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -260, -80)
        mel.connect_material_expressions(tex_param, "", mul_col, "A")
        mel.connect_material_expressions(tint, "", mul_col, "B")
        mel.connect_material_property(mul_col, "", unreal.MaterialProperty.MP_BASE_COLOR)

        rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -380, 160)
        rough.set_editor_property("parameter_name", "Roughness")
        rough.set_editor_property("default_value", 0.5)
        mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

        metal = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -380, 260)
        metal.set_editor_property("parameter_name", "Metallic")
        metal.set_editor_property("default_value", 0.0)
        mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)

        emissive_scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -380, 360)
        emissive_scale.set_editor_property("parameter_name", "EmissiveStrength")
        emissive_scale.set_editor_property("default_value", 0.0)
        mul_em = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -160, 320)
        mel.connect_material_expressions(mul_col, "", mul_em, "A")
        mel.connect_material_expressions(emissive_scale, "", mul_em, "B")
        mel.connect_material_property(mul_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    elif kind == "plant_wetland":
        tex_param = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -520, -140)
        tex_param.set_editor_property("parameter_name", "BaseTex")
        mel.connect_material_property(tex_param, "", unreal.MaterialProperty.MP_BASE_COLOR)
        rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 80)
        rough.set_editor_property("r", 0.72)
        mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
        mat.set_editor_property("two_sided", True)

    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
    return mat


def ue_import_world_material_instance(
    mat_name: str,
    mat_spec: dict[str, Any],
    dest_path: str,
    masters: dict[str, Any],
    textures_by_rel: dict[str, Any],
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool]:
    obj_path = f"{dest_path}/{mat_name}"
    sig = hashlib.sha256(json.dumps(mat_spec, sort_keys=True).encode("utf-8")).hexdigest()
    if not force and state.get(obj_path) == sig and unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        return unreal.EditorAssetLibrary.load_asset(obj_path), False

    tex_rel = mat_spec.get("base") or mat_spec.get("map")
    tex_asset = textures_by_rel.get(tex_rel) if tex_rel else None
    master_key = "photo" if (tex_asset is not None and "base" in mat_spec) else ("map" if tex_asset is not None else "flat")
    parent_mat = masters[master_key]

    if unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        inst = unreal.EditorAssetLibrary.load_asset(obj_path)
    else:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        inst = asset_tools.create_asset(mat_name, dest_path, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())

    mel = unreal.MaterialEditingLibrary
    mel.set_material_instance_parent(inst, parent_mat)
    rgb = mat_spec.get("tintLinear") or mat_spec.get("baseLinear") or mat_spec.get("colorLinear") or [0.5, 0.5, 0.5]
    col = unreal.LinearColor(float(rgb[0]), float(rgb[1]), float(rgb[2]), 1.0)
    mel.set_material_instance_vector_parameter_value(inst, "BaseColor", col)
    mel.set_material_instance_scalar_parameter_value(inst, "Roughness", float(mat_spec.get("roughness", 0.5)))
    mel.set_material_instance_scalar_parameter_value(inst, "Metallic", float(mat_spec.get("metallic", 0.0)))
    mel.set_material_instance_scalar_parameter_value(inst, "EmissiveStrength", float(mat_spec.get("emission", 0.0)))
    if tex_asset is not None:
        mel.set_material_instance_texture_parameter_value(inst, "BaseTex", tex_asset)

    unreal.EditorAssetLibrary.save_loaded_asset(inst, only_if_is_dirty=False)
    state[obj_path] = sig
    return inst, True


def ue_assign_mesh_materials(mesh: Any, materials_by_name: dict[str, Any], default_material: Any = None) -> int:
    """Binds imported mesh material slots to shared world/plant materials by slot name."""
    if mesh is None:
        return 0
    assigned = 0
    slots = list(mesh.get_editor_property("static_materials"))
    for idx, slot in enumerate(slots):
        slot_name = str(slot.get_editor_property("material_slot_name"))
        imported_name = str(slot.get_editor_property("imported_material_slot_name"))
        target = materials_by_name.get(slot_name) or materials_by_name.get(imported_name) or default_material
        if target is not None and slot.get_editor_property("material_interface") != target:
            mesh.set_material(idx, target)
            assigned += 1
    if assigned > 0:
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
    return assigned


def inspect_texture(tex: Any, spec: dict[str, Any], src_file: pathlib.Path, disk_bytes: int) -> dict[str, Any]:
    role = spec["role"]
    expected_srgb = role == "diffuse"
    expected_flip = False if role != "normal" else (not bool(spec.get("greenChannelAlreadyFlipped", False)))
    if not IN_UNREAL or tex is None:
        return {
            "asset": asset_name_from_file(src_file.name),
            "role": role,
            "source_bytes": src_file.stat().st_size if src_file.is_file() else 0,
            "expected_srgb": expected_srgb,
            "expected_flip_green": expected_flip,
            "status": "DRY_RUN" if not IN_UNREAL else "FAIL_MISSING",
        }
    actual_srgb = bool(tex.get_editor_property("srgb"))
    actual_flip = bool(tex.get_editor_property("flip_green_channel"))
    size_x = int(tex.blueprint_get_size_x())
    size_y = int(tex.blueprint_get_size_y())
    ok = (actual_srgb == expected_srgb) and (role != "normal" or actual_flip == expected_flip) and size_x > 0 and size_y > 0
    return {
        "asset": asset_name_from_file(src_file.name),
        "role": role,
        "source_bytes": src_file.stat().st_size,
        "uasset_bytes": disk_bytes,
        "size": [size_x, size_y],
        "expected_srgb": expected_srgb,
        "actual_srgb": actual_srgb,
        "expected_flip_green": expected_flip,
        "actual_flip_green": actual_flip,
        "status": "OK" if ok else "MISMATCH",
    }


def ue_list_lods(subsys: Any, sk_mesh: Any) -> list[Any]:
    fn = getattr(subsys, "list_lods", None) or getattr(subsys, "list_lo_ds", None)
    return list(fn(sk_mesh)) if fn else []


def inspect_static_mesh_against_model_meta(
    mesh: Any,
    model_key: str,
    model_meta: dict[str, Any],
    src_file: pathlib.Path,
    disk_bytes: int,
) -> dict[str, Any]:
    expected_tris = [int(t) for t in model_meta.get("triangles", [])]
    expected_collision = int(model_meta.get("collision", 0))
    expected_height = float(model_meta.get("height_cm", 0.0))
    expected_bytes = int(model_meta.get("bytes", 0))
    actual_src_bytes, is_lfs_ptr = effective_file_size(src_file)

    row: dict[str, Any] = {
        "asset": model_key,
        "source_bytes_soll": expected_bytes,
        "source_bytes_ist": actual_src_bytes,
        "lods_soll": len(expected_tris),
        "triangles_soll": expected_tris,
        "collision_soll": expected_collision,
        "height_cm_soll": expected_height,
    }
    if IN_UNREAL and is_lfs_ptr:
        row["status"] = "FAIL_LFS_POINTER"
        row["mismatches"] = [f"{src_file.name} ist ein unaufgeloester Git-LFS-Pointer (bitte via import.ps1 mit git lfs smudge stagen)"]
        return row
    if not IN_UNREAL:
        row["status"] = "DRY_RUN_OK" if actual_src_bytes == expected_bytes else "SOURCE_SIZE_MISMATCH"
        return row
    if mesh is None:
        row["status"] = "FAIL_IMPORT"
        return row

    sm_subsys = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    lod_count = int(sm_subsys.get_lod_count(mesh))
    actual_tris = [int(mesh.get_num_triangles(i)) for i in range(lod_count)]
    actual_collision = int(sm_subsys.get_convex_collision_count(mesh))
    bbox = mesh.get_bounding_box()
    size_xyz = [
        round(float(bbox.max.x - bbox.min.x), 2),
        round(float(bbox.max.y - bbox.min.y), 2),
        round(float(bbox.max.z - bbox.min.z), 2),
    ]
    actual_height = round(float(bbox.max.z), 2)

    mismatches: list[str] = []
    if lod_count != len(expected_tris):
        mismatches.append(f"LODs Soll={len(expected_tris)} Ist={lod_count}")
    for idx, (s_t, a_t) in enumerate(zip(expected_tris, actual_tris)):
        if s_t != a_t:
            mismatches.append(f"LOD{idx} Dreiecke Soll={s_t} Ist={a_t}")
    if actual_collision != expected_collision:
        mismatches.append(f"Kollision Soll={expected_collision} Ist={actual_collision}")
    if expected_height > 0.0 and abs(actual_height - expected_height) > max(5.0, expected_height * 0.03):
        mismatches.append(f"Hoehe cm Soll={expected_height} Ist={actual_height}")

    row.update(
        {
            "lods_ist": lod_count,
            "triangles_ist": actual_tris,
            "collision_ist": actual_collision,
            "size_cm_ist": size_xyz,
            "height_cm_ist": actual_height,
            "uasset_bytes": disk_bytes,
            "mismatches": mismatches,
            "status": "OK" if not mismatches else "MISMATCH",
        }
    )
    return row


def process_skeletal_character(
    entry: dict[str, Any],
    staging_root: pathlib.Path,
    project_content_dir: pathlib.Path,
    state: dict[str, str],
    force: bool,
) -> dict[str, Any]:
    entry_id = entry["id"]
    src_dir = staging_root / entry_id / entry["sourceDir"]
    meta_path = resolve_staged_file(staging_root, entry_id, entry["metadataJson"])
    meta = load_json(meta_path)

    dest = entry["destContentPath"]
    options = entry.get("importOptions", {})
    changed_count = 0
    checks: list[dict[str, Any]] = []
    mismatches: list[str] = []

    # 1. Shared textures
    tex_results = []
    for tspec in entry.get("textures", []):
        tfile = resolve_staged_file(staging_root, entry_id, tspec["sourceFile"])
        if not tfile.is_file():
            mismatches.append(f"Textur fehlt: {tspec['sourceFile']}")
            continue
        tex = None
        if IN_UNREAL:
            tex, changed = ue_import_texture(
                tfile,
                tspec["destContentPath"],
                tspec["role"],
                bool(tspec.get("greenChannelAlreadyFlipped", False)),
                state,
                force,
            )
            changed_count += int(changed)
        t_bytes = uasset_disk_bytes(project_content_dir, tspec["destContentPath"], asset_name_from_file(tfile.name)) if IN_UNREAL else 0
        tinfo = inspect_texture(tex, tspec, tfile, t_bytes)
        tex_results.append(tinfo)
        if tinfo["status"] not in ("OK", "DRY_RUN"):
            mismatches.append(f"Textur {tinfo['asset']}: {tinfo['status']}")

    # 2. Source byte verification from JSON files_bytes
    files_bytes = meta.get("files_bytes", {})
    for fname, expected_b in sorted(files_bytes.items()):
        fpath = src_dir / fname
        if not fpath.is_file():
            mismatches.append(f"Exportdatei fehlt: {fname}")
        else:
            actual_b, is_ptr = effective_file_size(fpath)
            if IN_UNREAL and is_ptr:
                mismatches.append(f"{fname} ist ein unaufgeloester Git-LFS-Pointer")
            elif actual_b != int(expected_b):
                mismatches.append(f"Dateigroesse {fname}: Soll={expected_b} Ist={actual_b}")

    # 3. Skeletal Mesh + LODs
    sk_file = src_dir / entry["skeletalMesh"]
    lod_files = [src_dir / lf for lf in entry.get("lodFiles", [])]
    expected_bones = int(meta["bones"])
    expected_root = str(entry.get("expectedRootBone", "root"))
    expected_lods = {k: int(v["triangles"]) for k, v in meta.get("lods", {}).items()}

    sk_mesh = None
    skeleton = None
    bone_names: set[str] = set()
    sk_report: dict[str, Any] = {
        "asset": asset_name_from_file(sk_file.name),
        "bones_soll": expected_bones,
        "root_bone_soll": expected_root,
        "lods_soll": expected_lods,
    }
    if IN_UNREAL:
        sk_mesh, changed = ue_import_skeletal_mesh(sk_file, lod_files, dest, options, state, force)
        changed_count += int(changed)
        if sk_mesh is None:
            mismatches.append(f"SkeletalMesh Import fehlgeschlagen: {sk_file.name}")
            sk_report["status"] = "FAIL_IMPORT"
        else:
            skeleton = sk_mesh.get_editor_property("skeleton")
            subsys = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
            mesh_info = subsys.get_mesh_info(sk_mesh)
            bones = list(subsys.list_bones(sk_mesh))
            bone_names = {str(b.name) for b in bones}
            root_bones = [str(b.name) for b in bones if not str(b.parent_name)]
            actual_bones = int(mesh_info.num_bones)
            actual_root = root_bones[0] if root_bones else ""
            lods_info = ue_list_lods(subsys, sk_mesh)
            actual_lods = {f"LOD{int(l.index)}": int(l.num_triangles) for l in lods_info}
            bounds = sk_mesh.get_imported_bounds()
            ext = bounds.box_extent
            origin = bounds.origin
            size_cm = [round(float(ext.x * 2.0), 1), round(float(ext.y * 2.0), 1), round(float(ext.z * 2.0), 1)]
            min_z_cm = round(float(origin.z - ext.z), 2)

            if actual_bones != expected_bones:
                mismatches.append(f"Knochen Soll={expected_bones} Ist={actual_bones}")
            if actual_root != expected_root:
                mismatches.append(f"Wurzelknochen Soll={expected_root} Ist={actual_root}")
            for lk, s_tris in expected_lods.items():
                a_tris = actual_lods.get(lk, -1)
                if a_tris != s_tris:
                    mismatches.append(f"{lk} Dreiecke Soll={s_tris} Ist={a_tris}")

            # Fail import check if ground contact (min_z) or overall scale is off.
            max_ground_gap_cm = float(entry.get("maxGroundOffsetCm", 5.0))
            if abs(min_z_cm) > max_ground_gap_cm:
                mismatches.append(f"Bodenabstand min_z_cm={min_z_cm} (erwartet innerhalb +/-{max_ground_gap_cm} cm)")
            if any(dim < 20.0 or dim > 1500.0 for dim in size_cm):
                mismatches.append(f"Unplausible Masse size_cm={size_cm} (erwartet 20..1500 cm je Achse)")
            expected_size = meta.get("size_cm") or entry.get("expectedSizeCm")
            if expected_size and len(expected_size) == 3:
                for axis_name, s_dim, a_dim in zip(("X", "Y", "Z"), expected_size, size_cm):
                    tol = max(10.0, float(s_dim) * 0.10)
                    if abs(a_dim - float(s_dim)) > tol:
                        mismatches.append(f"Mass {axis_name} Soll={s_dim} cm Ist={a_dim} cm")

            sk_report.update(
                {
                    "bones_ist": actual_bones,
                    "root_bone_ist": actual_root,
                    "lods_ist": actual_lods,
                    "size_cm_ist": size_cm,
                    "min_z_cm_ist": min_z_cm,
                    "uasset_bytes": uasset_disk_bytes(project_content_dir, dest, asset_name_from_file(sk_file.name)),
                    "status": "OK" if not mismatches else "MISMATCH",
                }
            )
    else:
        sk_report["status"] = "DRY_RUN_OK"

    # 4. Animations (including optional additive_local_frame_zero clips and bone masks from JSON)
    anim_prefix = str(entry.get("animPrefix", "AS_"))
    expected_fps = int(entry.get("expectedAnimFps", 30))
    additive_masks: dict[str, list[str]] = meta.get("additive_local_frame_zero", {})
    anim_rows = []
    for clip_name, cmeta in meta.get("clips", {}).items():
        afile = src_dir / f"{anim_prefix}{clip_name}.fbx"
        expected_frames = int(cmeta["frames"])
        speed_cm_s = float(cmeta.get("speed_cm_s", 0))
        mask_bones = [str(b) for b in additive_masks.get(clip_name, [])]
        is_additive_f0 = clip_name in additive_masks
        arow: dict[str, Any] = {
            "clip": clip_name,
            "frames_soll": expected_frames,
            "fps_soll": expected_fps,
            "speed_cm_s_soll": speed_cm_s,
            "loop": bool(cmeta.get("loop", False)),
            "additive_mask": mask_bones,
        }
        if not afile.is_file():
            arow["status"] = "MISSING_FILE"
            mismatches.append(f"Animation fehlt: {afile.name}")
        elif IN_UNREAL and skeleton is not None:
            anim, changed = ue_import_animation(
                afile, skeleton, f"{dest}/Animations", options, state, force, additive_local_frame_zero=is_additive_f0
            )
            changed_count += int(changed)
            if anim is None:
                arow["status"] = "FAIL_IMPORT"
                mismatches.append(f"Animation Import fehlgeschlagen: {afile.name}")
            else:
                dm = anim.get_editor_property("data_model_interface")
                actual_frames = int(dm.get_number_of_frames()) if dm else 0
                fr = dm.get_frame_rate() if dm else None
                actual_fps = round(float(fr.numerator) / max(1.0, float(fr.denominator)), 2) if fr else 0.0
                play_len = round(float(anim.get_play_length()), 4)
                missing_mask_bones = [b for b in mask_bones if b not in bone_names]
                ok = abs(actual_fps - expected_fps) <= 0.1 and abs(actual_frames - expected_frames) <= 1 and not missing_mask_bones
                if not ok:
                    mismatches.append(
                        f"Animation {clip_name}: Frames Soll={expected_frames} Ist={actual_frames}, "
                        f"FPS Soll={expected_fps} Ist={actual_fps}, fehlende Maskenknochen={missing_mask_bones}"
                    )
                arow.update(
                    {
                        "frames_ist": actual_frames,
                        "fps_ist": actual_fps,
                        "length_s_ist": play_len,
                        "uasset_bytes": uasset_disk_bytes(project_content_dir, f"{dest}/Animations", asset_name_from_file(afile.name)),
                        "status": "OK" if ok else "MISMATCH",
                    }
                )
        else:
            arow["status"] = "DRY_RUN_OK"
        anim_rows.append(arow)

    # 5. Broken parts
    part_prefix = str(entry.get("partPrefix", "SM_"))
    part_rows = []
    for part_name, pmeta in meta.get("parts", {}).items():
        pfile = src_dir / f"{part_prefix}{part_name}.fbx"
        expected_tris = int(pmeta["triangles"])
        pivot_cm = pmeta.get("pivot_cm", [])
        prow: dict[str, Any] = {
            "part": part_name,
            "triangles_soll": expected_tris,
            "pivot_cm_soll": pivot_cm,
        }
        if not pfile.is_file():
            prow["status"] = "MISSING_FILE"
            mismatches.append(f"Bruchstueck fehlt: {pfile.name}")
        elif IN_UNREAL:
            pmesh, changed = ue_import_static_mesh(pfile, f"{dest}/Parts", options, state, force)
            changed_count += int(changed)
            if pmesh is None:
                prow["status"] = "FAIL_IMPORT"
                mismatches.append(f"Bruchstueck Import fehlgeschlagen: {pfile.name}")
            else:
                actual_tris = int(pmesh.get_num_triangles(0))
                bbox = pmesh.get_bounding_box()
                # Part mesh pivot is at local (0,0,0) = joint; verify bounding box spans near origin and has valid scale.
                def _axis_dist_to_zero(lo: float, hi: float) -> float:
                    if lo <= 0.0 <= hi:
                        return 0.0
                    return min(abs(lo), abs(hi))
                origin_gap_cm = round(
                    max(
                        _axis_dist_to_zero(float(bbox.min.x), float(bbox.max.x)),
                        _axis_dist_to_zero(float(bbox.min.y), float(bbox.max.y)),
                        _axis_dist_to_zero(float(bbox.min.z), float(bbox.max.z)),
                    ),
                    1,
                )
                part_size_cm = [
                    round(float(bbox.max.x - bbox.min.x), 1),
                    round(float(bbox.max.y - bbox.min.y), 1),
                    round(float(bbox.max.z - bbox.min.z), 1),
                ]
                max_pivot_gap = float(entry.get("maxPartPivotGapCm", 15.0))
                part_issues: list[str] = []
                if actual_tris != expected_tris:
                    part_issues.append(f"Dreiecke Soll={expected_tris} Ist={actual_tris}")
                if not isinstance(pivot_cm, list) or len(pivot_cm) != 3:
                    part_issues.append(f"pivot_cm im JSON ungueltig: {pivot_cm}")
                if origin_gap_cm > max_pivot_gap:
                    part_issues.append(f"Drehpunkt-Abstand zum Ursprung {origin_gap_cm} cm > {max_pivot_gap} cm")
                if max(part_size_cm) < 1.0 or max(part_size_cm) > 500.0:
                    part_issues.append(f"Unplausible Bruchstueck-Masse {part_size_cm} cm")
                ok = not part_issues
                if not ok:
                    mismatches.append(f"Bruchstueck {part_name}: " + "; ".join(part_issues))
                prow.update(
                    {
                        "triangles_ist": actual_tris,
                        "size_cm_ist": part_size_cm,
                        "bbox_min_cm_ist": [round(float(bbox.min.x), 1), round(float(bbox.min.y), 1), round(float(bbox.min.z), 1)],
                        "bbox_max_cm_ist": [round(float(bbox.max.x), 1), round(float(bbox.max.y), 1), round(float(bbox.max.z), 1)],
                        "origin_gap_cm_ist": origin_gap_cm,
                        "uasset_bytes": uasset_disk_bytes(project_content_dir, f"{dest}/Parts", asset_name_from_file(pfile.name)),
                        "status": "OK" if ok else "MISMATCH",
                    }
                )
        else:
            prow["status"] = "DRY_RUN_OK"
        part_rows.append(prow)

    return {
        "id": entry_id,
        "label": entry["label"],
        "type": entry["type"],
        "source": f"{entry['sourceBranch']}@{entry['sourceCommit']}",
        "changed_assets": changed_count,
        "textures": tex_results,
        "skeletal": sk_report,
        "animations": anim_rows,
        "parts": part_rows,
        "known_notes": entry.get("knownSourceNotes", []),
        "mismatches": mismatches,
        "status": "DRY_RUN_OK" if (not IN_UNREAL and not mismatches) else ("OK" if not mismatches else "MISMATCH"),
    }


def process_static_mesh_entry(
    entry: dict[str, Any],
    staging_root: pathlib.Path,
    project_content_dir: pathlib.Path,
    state: dict[str, str],
    force: bool,
) -> dict[str, Any]:
    entry_id = entry["id"]
    src_dir = staging_root / entry_id / entry["sourceDir"]
    models_meta = load_json(resolve_staged_file(staging_root, entry_id, entry["metadataJson"]))
    model_name = entry["modelName"]
    model_meta = models_meta[model_name]
    dest = entry["destContentPath"]
    options = entry.get("importOptions", {})

    changed_count = 0
    mismatches: list[str] = []
    tex_results = []
    for tspec in entry.get("textures", []):
        tfile = resolve_staged_file(staging_root, entry_id, tspec["sourceFile"])
        if not tfile.is_file():
            mismatches.append(f"Textur fehlt: {tspec['sourceFile']}")
            continue
        tex = None
        if IN_UNREAL:
            tex, changed = ue_import_texture(
                tfile,
                tspec["destContentPath"],
                tspec["role"],
                bool(tspec.get("greenChannelAlreadyFlipped", False)),
                state,
                force,
            )
            changed_count += int(changed)
        t_bytes = uasset_disk_bytes(project_content_dir, tspec["destContentPath"], asset_name_from_file(tfile.name)) if IN_UNREAL else 0
        tinfo = inspect_texture(tex, tspec, tfile, t_bytes)
        tex_results.append(tinfo)
        if tinfo["status"] not in ("OK", "DRY_RUN"):
            mismatches.append(f"Textur {tinfo['asset']}: {tinfo['status']}")

    mfile = src_dir / entry["staticMesh"]
    mesh = None
    if not mfile.is_file():
        mismatches.append(f"StaticMesh fehlt: {entry['staticMesh']}")
    elif IN_UNREAL:
        mesh, changed = ue_import_static_mesh(mfile, dest, options, state, force)
        changed_count += int(changed)

    disk_b = uasset_disk_bytes(project_content_dir, dest, asset_name_from_file(mfile.name)) if IN_UNREAL else 0
    mesh_row = inspect_static_mesh_against_model_meta(mesh, model_name, model_meta, mfile, disk_b)
    mismatches.extend(mesh_row.get("mismatches", []))
    if mesh_row["status"] not in ("OK", "DRY_RUN_OK"):
        if not mesh_row.get("mismatches"):
            mismatches.append(f"{model_name}: {mesh_row['status']}")

    return {
        "id": entry_id,
        "label": entry["label"],
        "type": entry["type"],
        "source": f"{entry['sourceBranch']}@{entry['sourceCommit']}",
        "changed_assets": changed_count,
        "textures": tex_results,
        "meshes": [mesh_row],
        "mismatches": mismatches,
        "status": "DRY_RUN_OK" if (not IN_UNREAL and not mismatches) else ("OK" if not mismatches else "MISMATCH"),
    }


def process_modular_kit_entry(
    entry: dict[str, Any],
    staging_root: pathlib.Path,
    project_content_dir: pathlib.Path,
    state: dict[str, str],
    force: bool,
) -> dict[str, Any]:
    entry_id = entry["id"]
    src_dir = staging_root / entry_id / entry["sourceDir"]
    kit_data = load_json(resolve_staged_file(staging_root, entry_id, entry["kitJson"]))
    models_meta = load_json(resolve_staged_file(staging_root, entry_id, entry["metadataJson"]))
    kit_entry = kit_data[entry["kitEntry"]]
    placements = kit_entry.get("parts", [])
    unique_part_keys = sorted({str(p["mesh"]) for p in placements})

    dest = entry["destContentPath"]
    options = entry.get("importOptions", {})
    changed_count = 0
    mismatches: list[str] = []

    tex_results = []
    for tspec in entry.get("textures", []):
        tfile = resolve_staged_file(staging_root, entry_id, tspec["sourceFile"])
        if not tfile.is_file():
            mismatches.append(f"Textur fehlt: {tspec['sourceFile']}")
            continue
        tex = None
        if IN_UNREAL:
            tex, changed = ue_import_texture(
                tfile,
                tspec["destContentPath"],
                tspec["role"],
                bool(tspec.get("greenChannelAlreadyFlipped", False)),
                state,
                force,
            )
            changed_count += int(changed)
        t_bytes = uasset_disk_bytes(project_content_dir, tspec["destContentPath"], asset_name_from_file(tfile.name)) if IN_UNREAL else 0
        tinfo = inspect_texture(tex, tspec, tfile, t_bytes)
        tex_results.append(tinfo)
        if tinfo["status"] not in ("OK", "DRY_RUN"):
            mismatches.append(f"Textur {tinfo['asset']}: {tinfo['status']}")

    mesh_rows = []
    parts_subdir = entry.get("partsSubdir", "parts")
    for part_key in unique_part_keys:
        pfile = src_dir / parts_subdir / f"{part_key}.fbx"
        mesh = None
        if not pfile.is_file():
            mismatches.append(f"Baustein fehlt: {parts_subdir}/{part_key}.fbx")
        elif IN_UNREAL:
            mesh, changed = ue_import_static_mesh(pfile, f"{dest}/Parts", options, state, force)
            changed_count += int(changed)
        disk_b = uasset_disk_bytes(project_content_dir, f"{dest}/Parts", part_key) if IN_UNREAL else 0
        if part_key not in models_meta:
            mismatches.append(f"Metadaten fehlen fuer Baustein: {part_key}")
            continue
        mrow = inspect_static_mesh_against_model_meta(mesh, part_key, models_meta[part_key], pfile, disk_b)
        mismatches.extend(mrow.get("mismatches", []))
        if mrow["status"] not in ("OK", "DRY_RUN_OK") and not mrow.get("mismatches"):
            mismatches.append(f"{part_key}: {mrow['status']}")
        mesh_rows.append(mrow)

    # Far LOD mesh
    far_rel = entry.get("farMesh")
    far_name = entry.get("farModelName")
    if far_rel and far_name:
        ffile = src_dir / far_rel
        fmesh = None
        if not ffile.is_file():
            mismatches.append(f"Fernform fehlt: {far_rel}")
        elif IN_UNREAL:
            fmesh, changed = ue_import_static_mesh(ffile, f"{dest}/Far", options, state, force)
            changed_count += int(changed)
        disk_b = uasset_disk_bytes(project_content_dir, f"{dest}/Far", far_name) if IN_UNREAL else 0
        if far_name in models_meta:
            frow = inspect_static_mesh_against_model_meta(fmesh, far_name, models_meta[far_name], ffile, disk_b)
            mismatches.extend(frow.get("mismatches", []))
            if frow["status"] not in ("OK", "DRY_RUN_OK") and not frow.get("mismatches"):
                mismatches.append(f"{far_name}: {frow['status']}")
            mesh_rows.append(frow)

    return {
        "id": entry_id,
        "label": entry["label"],
        "type": entry["type"],
        "source": f"{entry['sourceBranch']}@{entry['sourceCommit']}",
        "kit_entry": entry["kitEntry"],
        "kit_height_cm_soll": float(kit_entry.get("height_cm", 0.0)),
        "kit_placements_count": len(placements),
        "kit_unique_parts": unique_part_keys,
        "changed_assets": changed_count,
        "textures": tex_results,
        "meshes": mesh_rows,
        "mismatches": mismatches,
        "status": "DRY_RUN_OK" if (not IN_UNREAL and not mismatches) else ("OK" if not mismatches else "MISMATCH"),
    }


def merge_world_materials(world_src_dir: pathlib.Path, kits: list[str]) -> dict[str, dict[str, Any]]:
    """Merges per-kit material.json definitions without duplicates, preferring textured maps."""
    order = ["landing", "bastion", "descent", "cult", "lager", "quartier", "raeumer", "brut", "hochkultur"]
    ordered_kits = [k for k in order if k in kits] + [k for k in kits if k not in order]
    merged: dict[str, dict[str, Any]] = {}
    for kit in ordered_kits:
        mat_path = world_src_dir / kit / "material.json"
        if not mat_path.is_file():
            continue
        data = load_json(mat_path)
        for mname, props in data.items():
            cur = merged.setdefault(mname, {})
            for k, v in props.items():
                if k == "bytes":
                    continue
                if k in ("base", "control", "map"):
                    norm = os.path.normpath(os.path.join(kit, str(v))).replace("\\", "/")
                    cur[k] = norm
                elif k not in cur or k in ("roughness", "metallic", "emission"):
                    cur[k] = v
    return merged


def process_world_bundle_entry(
    entry: dict[str, Any],
    staging_root: pathlib.Path,
    project_content_dir: pathlib.Path,
    state: dict[str, str],
    seen_assets: set[str],
    force: bool,
) -> dict[str, Any]:
    entry_id = entry["id"]
    src_dir = staging_root / entry_id / entry["sourceDir"]
    meta_dir = staging_root / entry_id / entry["metadataDir"]
    kits = [str(k) for k in entry.get("kits", [])]
    tex_dirs = [str(d) for d in entry.get("textureDirs", [])]
    dest_meshes = str(entry["destMeshPath"])
    dest_textures = str(entry["destTexturePath"])
    dest_materials = str(entry["destMaterialPath"])
    options = entry.get("importOptions", {})

    changed_count = 0
    mismatches: list[str] = []
    tex_results: list[dict[str, Any]] = []
    mesh_rows: list[dict[str, Any]] = []
    textures_by_rel: dict[str, Any] = {}
    materials_by_name: dict[str, Any] = {}

    # 1. Shared world textures (deduplicated)
    for tdir in tex_dirs:
        full_dir = src_dir / tdir
        if not full_dir.is_dir():
            mismatches.append(f"Textur-Ordner fehlt: {tdir}")
            continue
        for png in sorted(full_dir.glob("*.png")):
            rel = f"{tdir}/{png.name}"
            role = "mask_linear" if png.name.startswith("H_") else "diffuse"
            obj_key = f"{dest_textures}/{asset_name_from_file(png.name)}"
            if obj_key in seen_assets:
                continue
            seen_assets.add(obj_key)
            tex = None
            if IN_UNREAL:
                tex, changed = ue_import_texture(png, dest_textures, role, False, state, force)
                changed_count += int(changed)
                if tex is not None:
                    textures_by_rel[rel] = tex
            disk_b = uasset_disk_bytes(project_content_dir, dest_textures, asset_name_from_file(png.name)) if IN_UNREAL else 0
            tinfo = inspect_texture(tex, {"role": role}, png, disk_b)
            tex_results.append(tinfo)
            if tinfo["status"] not in ("OK", "DRY_RUN"):
                mismatches.append(f"Textur {rel}: {tinfo['status']}")

    # 2. Merged shared materials (42 unique materials)
    merged_mats = merge_world_materials(src_dir, kits)
    if IN_UNREAL:
        masters = {
            "flat": ue_ensure_world_master_material(dest_materials, "M_World_Flat", "flat"),
            "photo": ue_ensure_world_master_material(dest_materials, "M_World_Photo", "photo"),
            "map": ue_ensure_world_master_material(dest_materials, "M_World_Map", "map"),
        }
        for mname, mspec in sorted(merged_mats.items()):
            obj_key = f"{dest_materials}/{mname}"
            if obj_key in seen_assets:
                continue
            seen_assets.add(obj_key)
            inst, changed = ue_import_world_material_instance(mname, mspec, dest_materials, masters, textures_by_rel, state, force)
            changed_count += int(changed)
            if inst is not None:
                materials_by_name[mname] = inst

    # 3. All 160 game FBX across the 9 kits (no graybox/, no duplicates), checked against messwerte-<kit>.json
    prefix_map = {"hochkultur": "Hoch", "brut": "Brut"}
    for kit in kits:
        kit_dir = src_dir / kit
        if not kit_dir.is_dir():
            mismatches.append(f"Welt-Kit fehlt: {kit}")
            continue
        meta_path = meta_dir / f"messwerte-{kit}.json"
        kit_meta = load_json(meta_path).get("teile", {}) if meta_path.is_file() else {}
        prefix = prefix_map.get(kit, kit.title())
        expected_by_stem = {
            f"SM_{prefix}_{part_name}": {
                "triangles": [int(t) for t in pdata.get("dreiecke", [])],
                "bytes": int(pdata.get("bytes", 0)),
                "collision": int(pdata.get("kollision", -1)),
            }
            for part_name, pdata in kit_meta.items()
        }

        fbx_files = sorted(kit_dir.glob("*.fbx"))
        if len(fbx_files) != len(expected_by_stem) and expected_by_stem:
            mismatches.append(f"Kit {kit}: FBX-Anzahl Soll={len(expected_by_stem)} Ist={len(fbx_files)}")

        for fbx in fbx_files:
            stem = fbx.stem
            obj_key = f"{dest_meshes}/{stem}"
            if obj_key in seen_assets:
                mismatches.append(f"Doppelter Modellname im Welt-Import: {stem} ({kit})")
                continue
            seen_assets.add(obj_key)

            mesh = None
            if IN_UNREAL:
                mesh, changed = ue_import_static_mesh(fbx, dest_meshes, options, state, force)
                changed_count += int(changed)
                if mesh is not None:
                    ue_assign_mesh_materials(mesh, materials_by_name)

            meta_row = expected_by_stem.get(stem, {})
            expected_tris = meta_row.get("triangles", [])
            expected_bytes = int(meta_row.get("bytes", 0))
            actual_bytes, is_lfs_ptr = effective_file_size(fbx)
            row: dict[str, Any] = {
                "asset": stem,
                "kit": kit,
                "source_bytes_soll": expected_bytes,
                "source_bytes_ist": actual_bytes,
                "lods_soll": len(expected_tris),
                "triangles_soll": expected_tris,
                "collision_soll": -1,
                "height_cm_soll": 0.0,
            }
            if IN_UNREAL and is_lfs_ptr:
                row["status"] = "FAIL_LFS_POINTER"
                mismatches.append(f"{fbx.name}: unaufgeloester Git-LFS-Pointer")
            elif not IN_UNREAL:
                ok = expected_bytes == 0 or actual_bytes == expected_bytes
                row["status"] = "DRY_RUN_OK" if ok else "SOURCE_SIZE_MISMATCH"
                if not ok:
                    mismatches.append(f"{stem}: Dateigroesse Soll={expected_bytes} Ist={actual_bytes}")
            elif mesh is None:
                row["status"] = "FAIL_IMPORT"
                mismatches.append(f"{stem}: StaticMesh-Import fehlgeschlagen")
            else:
                sm_subsys = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
                lod_count = int(sm_subsys.get_lod_count(mesh))
                actual_tris = [int(mesh.get_num_triangles(i)) for i in range(lod_count)]
                actual_col = int(sm_subsys.get_convex_collision_count(mesh))
                row_mismatches: list[str] = []
                if expected_tris and lod_count != len(expected_tris):
                    row_mismatches.append(f"LODs Soll={len(expected_tris)} Ist={lod_count}")
                for idx, (s_t, a_t) in enumerate(zip(expected_tris, actual_tris)):
                    if s_t != a_t:
                        row_mismatches.append(f"LOD{idx} Dreiecke Soll={s_t} Ist={a_t}")
                row.update(
                    {
                        "lods_ist": lod_count,
                        "triangles_ist": actual_tris,
                        "collision_ist": actual_col,
                        "uasset_bytes": uasset_disk_bytes(project_content_dir, dest_meshes, stem),
                        "mismatches": row_mismatches,
                        "status": "OK" if not row_mismatches else "MISMATCH",
                    }
                )
                mismatches.extend([f"{stem}: {m}" for m in row_mismatches])
            mesh_rows.append(row)

    return {
        "id": entry_id,
        "label": entry["label"],
        "type": entry["type"],
        "source": f"{entry['sourceBranch']}@{entry['sourceCommit']}",
        "changed_assets": changed_count,
        "materials_count": len(merged_mats),
        "textures": tex_results,
        "meshes": mesh_rows,
        "mismatches": mismatches,
        "status": "DRY_RUN_OK" if (not IN_UNREAL and not mismatches) else ("OK" if not mismatches else "MISMATCH"),
    }


def process_plant_library_entry(
    entry: dict[str, Any],
    staging_root: pathlib.Path,
    project_content_dir: pathlib.Path,
    state: dict[str, str],
    seen_assets: set[str],
    force: bool,
) -> dict[str, Any]:
    entry_id = entry["id"]
    src_dir = staging_root / entry_id / entry["sourceDir"]
    models_meta = load_json(resolve_staged_file(staging_root, entry_id, entry["metadataJson"]))
    dest_meshes_root = str(entry["destMeshPath"])
    dest_mat_path = str(entry["destMaterialPath"])
    options = entry.get("importOptions", {})

    changed_count = 0
    mismatches: list[str] = []
    tex_results: list[dict[str, Any]] = []
    mesh_rows: list[dict[str, Any]] = []
    wetland_tex = None
    wetland_mat = None

    for tspec in entry.get("textures", []):
        tfile = resolve_staged_file(staging_root, entry_id, tspec["sourceFile"])
        if not tfile.is_file():
            mismatches.append(f"Textur fehlt: {tspec['sourceFile']}")
            continue
        obj_key = f"{tspec['destContentPath']}/{asset_name_from_file(tfile.name)}"
        tex = None
        if IN_UNREAL:
            tex, changed = ue_import_texture(tfile, tspec["destContentPath"], tspec["role"], False, state, force)
            changed_count += int(changed)
            wetland_tex = tex
        seen_assets.add(obj_key)
        disk_b = uasset_disk_bytes(project_content_dir, tspec["destContentPath"], asset_name_from_file(tfile.name)) if IN_UNREAL else 0
        tinfo = inspect_texture(tex, tspec, tfile, disk_b)
        tex_results.append(tinfo)
        if tinfo["status"] not in ("OK", "DRY_RUN"):
            mismatches.append(f"Textur {tinfo['asset']}: {tinfo['status']}")

    if IN_UNREAL:
        master = ue_ensure_world_master_material(dest_mat_path, "M_Wetland_Master", "plant_wetland")
        inst_path = f"{dest_mat_path}/M_Wetland"
        if unreal.EditorAssetLibrary.does_asset_exist(inst_path):
            wetland_mat = unreal.EditorAssetLibrary.load_asset(inst_path)
        else:
            asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
            wetland_mat = asset_tools.create_asset("M_Wetland", dest_mat_path, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel = unreal.MaterialEditingLibrary
        mel.set_material_instance_parent(wetland_mat, master)
        if wetland_tex is not None:
            mel.set_material_instance_texture_parameter_value(wetland_mat, "BaseTex", wetland_tex)
        unreal.EditorAssetLibrary.save_loaded_asset(wetland_mat, only_if_is_dirty=False)

    for sub in entry.get("subfolders", []):
        src_sub = src_dir / sub["sourceSubdir"]
        dest_sub = f"{dest_meshes_root}/{sub['destSubdir']}"
        if not src_sub.is_dir():
            mismatches.append(f"Pflanzen-Unterordner fehlt: {sub['sourceSubdir']}")
            continue
        for fbx in sorted(src_sub.glob("*.fbx")):
            stem = fbx.stem
            obj_key = f"{dest_sub}/{stem}"
            if obj_key in seen_assets:
                continue
            seen_assets.add(obj_key)

            mesh = None
            if IN_UNREAL:
                mesh, changed = ue_import_static_mesh(fbx, dest_sub, options, state, force)
                changed_count += int(changed)
                if mesh is not None and wetland_mat is not None:
                    ue_assign_mesh_materials(mesh, {}, default_material=wetland_mat)

            disk_b = uasset_disk_bytes(project_content_dir, dest_sub, stem) if IN_UNREAL else 0
            if stem in models_meta:
                mrow = inspect_static_mesh_against_model_meta(mesh, stem, models_meta[stem], fbx, disk_b)
                mismatches.extend(mrow.get("mismatches", []))
                if mrow["status"] not in ("OK", "DRY_RUN_OK") and not mrow.get("mismatches"):
                    mismatches.append(f"{stem}: {mrow['status']}")
                mesh_rows.append(mrow)
            else:
                actual_b, is_ptr = effective_file_size(fbx)
                row_status = "FAIL_LFS_POINTER" if (IN_UNREAL and is_ptr) else ("DRY_RUN_OK" if not IN_UNREAL else ("OK" if mesh is not None else "FAIL_IMPORT"))
                if row_status not in ("OK", "DRY_RUN_OK"):
                    mismatches.append(f"{stem}: {row_status}")
                mesh_rows.append(
                    {
                        "asset": stem,
                        "source_bytes_soll": actual_b,
                        "source_bytes_ist": actual_b,
                        "lods_soll": 0,
                        "triangles_soll": [],
                        "collision_soll": 0,
                        "height_cm_soll": 0.0,
                        "uasset_bytes": disk_b,
                        "status": row_status,
                    }
                )

    return {
        "id": entry_id,
        "label": entry["label"],
        "type": entry["type"],
        "source": f"{entry['sourceBranch']}@{entry['sourceCommit']}",
        "changed_assets": changed_count,
        "textures": tex_results,
        "meshes": mesh_rows,
        "mismatches": mismatches,
        "status": "DRY_RUN_OK" if (not IN_UNREAL and not mismatches) else ("OK" if not mismatches else "MISMATCH"),
    }


def render_markdown_report(results: list[dict[str, Any]], mode: str) -> str:
    lines = [
        "# Importtest-Bericht (Auftrag 6a)",
        "",
        f"Modus: **{mode}**",
        "",
        "| Eintrag | Quelle | Typ | Geaenderte Assets | Status |",
        "| --- | --- | --- | ---: | --- |",
    ]
    for r in results:
        lines.append(f"| `{r['id']}` | `{r['source']}` | `{r['type']}` | {r['changed_assets']} | **{r['status']}** |")

    for r in results:
        lines.extend(["", f"## {r['label']} (`{r['id']}`)", ""])
        if r.get("known_notes"):
            for note in r["known_notes"]:
                lines.append(f"> Hinweis Quelle: {note}")
            lines.append("")

        if r["type"] == "skeletal_character":
            sk = r["skeletal"]
            lines.extend([
                "### Skelett-Modell und Detailstufen",
                "",
                "| Pruefpunkt | Soll (aus JSON) | Ist (Unreal) |",
                "| --- | --- | --- |",
                f"| Knochen | {sk['bones_soll']} | {sk.get('bones_ist', 'n/a (dry-run)')} |",
                f"| Wurzelknochen | `{sk['root_bone_soll']}` | `{sk.get('root_bone_ist', 'n/a')}` |",
                f"| Masse cm (X x Y x Z) | siehe stand.md | {sk.get('size_cm_ist', 'n/a')} (min Z: {sk.get('min_z_cm_ist', 'n/a')}) |",
            ])
            for lk, s_tris in sk["lods_soll"].items():
                a_tris = sk.get("lods_ist", {}).get(lk, "n/a")
                lines.append(f"| {lk} Dreiecke | {s_tris} | {a_tris} |")
            lines.extend(["", "### Bewegungen", "", "| Clip | Frames Soll | Frames Ist | FPS Soll / Ist | Tempo cm/s (Soll) | Additiv-Maske | Status |", "| --- | ---: | ---: | --- | ---: | --- | --- |"])
            for a in r["animations"]:
                mask_str = ", ".join(a.get("additive_mask", [])) or "-"
                lines.append(
                    f"| `{a['clip']}` | {a['frames_soll']} | {a.get('frames_ist', 'n/a')} | {a['fps_soll']} / {a.get('fps_ist', 'n/a')} | {a['speed_cm_s_soll']:.0f} | {mask_str} | {a['status']} |"
                )
            lines.extend(["", "### Abgebrochene Teile", "", "| Teil | Dreiecke Soll | Dreiecke Ist | Drehpunkt cm (Soll) | Status |", "| --- | ---: | ---: | --- | --- |"])
            for p in r["parts"]:
                lines.append(
                    f"| `{p['part']}` | {p['triangles_soll']} | {p.get('triangles_ist', 'n/a')} | {p['pivot_cm_soll']} | {p['status']} |"
                )

        if r.get("meshes"):
            if r["type"] == "modular_kit":
                lines.append(
                    f"Bausteinliste `{r['kit_entry']}`: **{r['kit_placements_count']}** Platzierungen aus {len(r['kit_unique_parts'])} Teilen, Soll-Hoehe {r['kit_height_cm_soll']:.0f} cm."
                )
                lines.append("")
            lines.extend(["| Modell | LODs Soll / Ist | Dreiecke Soll | Dreiecke Ist | Kollision Soll / Ist | Hoehe cm Soll / Ist | Status |", "| --- | --- | --- | --- | --- | --- | --- |"])
            for m in r["meshes"]:
                lines.append(
                    f"| `{m['asset']}` | {m['lods_soll']} / {m.get('lods_ist', 'n/a')} | {m['triangles_soll']} | {m.get('triangles_ist', 'n/a')} | {m['collision_soll']} / {m.get('collision_ist', 'n/a')} | {m['height_cm_soll']:.0f} / {m.get('height_cm_ist', 'n/a')} | {m['status']} |"
                )

        if r.get("textures"):
            lines.extend(["", "### Texturen", "", "| Datei | Rolle | sRGB Soll / Ist | FlipGreen Soll / Ist | Groesse px | Status |", "| --- | --- | --- | --- | --- | --- |"])
            for t in r["textures"]:
                lines.append(
                    f"| `{t['asset']}` | `{t['role']}` | {t['expected_srgb']} / {t.get('actual_srgb', 'n/a')} | {t['expected_flip_green']} / {t.get('actual_flip_green', 'n/a')} | {t.get('size', 'n/a')} | {t['status']} |"
                )

        if r["mismatches"]:
            lines.extend(["", "### Abweichungen", ""])
            for m in r["mismatches"]:
                lines.append(f"- {m}")

    return "\n".join(lines) + "\n"


def _export_git_file(repo_root: pathlib.Path, commit: str, repo_rel: str, dest: pathlib.Path, resolve_lfs: bool) -> None:
    dest.parent.mkdir(parents=True, exist_ok=True)
    res = subprocess.run(
        ["git", "-C", str(repo_root), "show", f"{commit}:{repo_rel}"],
        capture_output=True,
        check=True,
    )
    data = res.stdout
    is_lfs_pointer = 0 < len(data) < 512 and data.startswith(b"version https://git-lfs.github.com/spec/v1")
    if is_lfs_pointer and resolve_lfs:
        smudge = subprocess.run(
            ["git", "-C", str(repo_root), "lfs", "smudge"],
            input=data,
            capture_output=True,
            check=True,
        )
        dest.write_bytes(smudge.stdout)
    else:
        dest.write_bytes(data)


def stage_entry_from_git(entry: dict[str, Any], repo_root: pathlib.Path, staging_root: pathlib.Path, resolve_lfs: bool) -> int:
    commit = entry["sourceCommit"]
    entry_dir = staging_root / entry["id"]
    paths: set[str] = set()
    if entry.get("metadataJson"):
        paths.add(entry["metadataJson"])
    if entry.get("kitJson"):
        paths.add(entry["kitJson"])
    for tex in entry.get("textures", []):
        paths.add(tex["sourceFile"])

    etype = entry["type"]
    if etype == "skeletal_character":
        ls = subprocess.run(
            ["git", "-C", str(repo_root), "ls-tree", "-r", "--name-only", commit, entry["sourceDir"]],
            capture_output=True,
            text=True,
            check=True,
        )
        for line in ls.stdout.splitlines():
            line = line.strip()
            if line:
                paths.add(line)
    elif etype == "static_mesh":
        paths.add(f"{entry['sourceDir']}/{entry['staticMesh']}")
    elif etype == "modular_kit":
        kit_dest = entry_dir / entry["kitJson"]
        _export_git_file(repo_root, commit, entry["kitJson"], kit_dest, resolve_lfs=False)
        kit_data = load_json(kit_dest)
        kit_spec = kit_data[entry["kitEntry"]]
        parts_sub = entry.get("partsSubdir", "parts")
        for part in kit_spec.get("parts", []):
            paths.add(f"{entry['sourceDir']}/{parts_sub}/{part['mesh']}.fbx")
        if entry.get("farMesh"):
            paths.add(f"{entry['sourceDir']}/{entry['farMesh']}")
    elif etype == "world_bundle":
        kits = [str(k) for k in entry.get("kits", [])]
        tex_dirs = [str(d) for d in entry.get("textureDirs", [])]
        meta_dir = str(entry.get("metadataDir", ""))
        for kit in kits:
            ls = subprocess.run(
                ["git", "-C", str(repo_root), "ls-tree", "-r", "--name-only", commit, f"{entry['sourceDir']}/{kit}"],
                capture_output=True,
                text=True,
                check=True,
            )
            for line in ls.stdout.splitlines():
                line = line.strip()
                if line.endswith(".fbx") or line.endswith("material.json"):
                    paths.add(line)
            if meta_dir:
                paths.add(f"{meta_dir}/messwerte-{kit}.json")
        for tdir in tex_dirs:
            ls = subprocess.run(
                ["git", "-C", str(repo_root), "ls-tree", "-r", "--name-only", commit, f"{entry['sourceDir']}/{tdir}"],
                capture_output=True,
                text=True,
                check=True,
            )
            for line in ls.stdout.splitlines():
                line = line.strip()
                if line.endswith(".png"):
                    paths.add(line)
    elif etype == "plant_library":
        for sub in entry.get("subfolders", []):
            ls = subprocess.run(
                ["git", "-C", str(repo_root), "ls-tree", "-r", "--name-only", commit, f"{entry['sourceDir']}/{sub['sourceSubdir']}"],
                capture_output=True,
                text=True,
                check=True,
            )
            for line in ls.stdout.splitlines():
                line = line.strip()
                if line.endswith(".fbx"):
                    paths.add(line)

    for rel in sorted(paths):
        _export_git_file(repo_root, commit, rel, entry_dir / rel, resolve_lfs=resolve_lfs)
    return len(paths)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Outpost headless model importer and Soll/Ist checker")
    parser.add_argument("--manifest", default=os.environ.get("OUTPOST_IMPORT_MANIFEST", ""))
    parser.add_argument("--staging", default=os.environ.get("OUTPOST_IMPORT_STAGING", ""))
    parser.add_argument("--report", default=os.environ.get("OUTPOST_IMPORT_REPORT", ""))
    parser.add_argument("--entry", default=os.environ.get("OUTPOST_IMPORT_ENTRY", "all"))
    parser.add_argument("--force", action="store_true", default=os.environ.get("OUTPOST_IMPORT_FORCE", "0") == "1")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--stage-from-git", action="store_true", help="Stage source files from Git commits before running")
    parser.add_argument("--stage-only", action="store_true", help="Only stage source files from Git (for copying to a build PC without Git)")
    parser.add_argument("--resolve-lfs", action="store_true", help="Run 'git lfs smudge' on LFS pointer files during staging")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    script_dir = pathlib.Path(__file__).resolve().parent
    project_dir = script_dir.parent
    repo_root = project_dir.parent
    project_content_dir = project_dir / "Content"

    manifest_path = pathlib.Path(args.manifest) if args.manifest else (script_dir / "import_manifest.json")
    staging_root = pathlib.Path(args.staging) if args.staging else (project_dir / "Intermediate" / "ImportStaging")
    report_path = pathlib.Path(args.report) if args.report else (repo_root / "_bmad-output" / "technik" / "importtest.md")
    state_path = staging_root / "import_state.json"

    manifest = load_json(manifest_path)
    entries = manifest.get("entries", [])
    if args.entry and args.entry != "all":
        entries = [e for e in entries if e["id"] == args.entry]
        if not entries:
            print(f"FEHLER: Unbekannter Manifest-Eintrag '{args.entry}'", file=sys.stderr)
            return 1

    if args.stage_from_git or args.stage_only:
        total_staged = 0
        for entry in entries:
            n = stage_entry_from_git(entry, repo_root, staging_root, resolve_lfs=args.resolve_lfs)
            total_staged += n
            print(f"Staged {entry['id']}: {n} files (resolve_lfs={args.resolve_lfs})")
        if args.stage_only:
            print(f"Staging abgeschlossen: {total_staged} Dateien unter {staging_root}")
            return 0

    state = load_state(state_path)
    seen_assets: set[str] = set()
    results: list[dict[str, Any]] = []
    for entry in entries:
        etype = entry["type"]
        if etype == "skeletal_character":
            results.append(process_skeletal_character(entry, staging_root, project_content_dir, state, args.force))
        elif etype == "static_mesh":
            results.append(process_static_mesh_entry(entry, staging_root, project_content_dir, state, args.force))
        elif etype == "modular_kit":
            results.append(process_modular_kit_entry(entry, staging_root, project_content_dir, state, args.force))
        elif etype == "world_bundle":
            results.append(process_world_bundle_entry(entry, staging_root, project_content_dir, state, seen_assets, args.force))
        elif etype == "plant_library":
            results.append(process_plant_library_entry(entry, staging_root, project_content_dir, state, seen_assets, args.force))
        else:
            results.append({"id": entry["id"], "label": entry.get("label", entry["id"]), "type": etype, "source": "", "changed_assets": 0, "mismatches": [f"Unbekannter Typ: {etype}"], "status": "FAIL"})

    if IN_UNREAL and not args.dry_run:
        save_state(state_path, state)

    mode_label = "Unreal 5.9 Headless Import" if (IN_UNREAL and not args.dry_run) else "Dry-Run (ohne Unreal)"
    report_md = render_markdown_report(results, mode_label)
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(report_md, encoding="utf-8")
    report_json_path = report_path.with_suffix(".json")
    report_json_path.write_text(json.dumps({"mode": mode_label, "results": results}, indent=2, ensure_ascii=False), encoding="utf-8")

    total_mismatches = sum(len(r["mismatches"]) for r in results)
    total_changed = sum(int(r["changed_assets"]) for r in results)
    print(f"Importtest abgeschlossen ({mode_label}): {len(results)} Eintraege, {total_changed} geaenderte Assets, {total_mismatches} Abweichungen.")
    print(f"Bericht: {report_path}")
    return 1 if total_mismatches > 0 else 0


if __name__ == "__main__":
    raise SystemExit(main())
