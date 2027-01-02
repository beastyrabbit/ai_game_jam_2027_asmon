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
import gzip
import hashlib
import json
import math
import os
import pathlib
import posixpath
import re
import shutil
import struct
import subprocess
import sys
import zlib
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


def read_png_size(path: pathlib.Path) -> tuple[int, int]:
    """Reads (width, height) directly from a PNG IHDR header without external dependencies."""
    if not path.is_file():
        return 0, 0
    try:
        with path.open("rb") as fh:
            header = fh.read(24)
        if len(header) < 24 or header[:8] != b"\x89PNG\r\n\x1a\n" or header[12:16] != b"IHDR":
            return 0, 0
        w, h = struct.unpack(">II", header[16:24])
        return int(w), int(h)
    except OSError:
        return 0, 0


def _paeth_predictor(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def _decode_png_channel(path: pathlib.Path, channel: int) -> tuple[int, int, bytearray]:
    """Pure-Python 8-bit PNG decoder (Gray/RGB/GrayA/RGBA, all 5 RFC 2083 filters) returning one channel."""
    raw = path.read_bytes()
    if len(raw) < 33 or raw[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"Keine gueltige PNG-Datei: {path}")
    pos = 8
    width = height = bit_depth = color_type = 0
    idat_parts: list[bytes] = []
    while pos + 12 <= len(raw):
        length = struct.unpack(">I", raw[pos : pos + 4])[0]
        ctype = raw[pos + 4 : pos + 8]
        cdata = raw[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bit_depth, color_type, _comp, _filt, interlace = struct.unpack(">IIBBBBB", cdata[:13])
            if bit_depth != 8 or interlace != 0:
                raise ValueError(f"Nur nicht-interlaced 8-Bit-PNG unterstuetzt: {path} (bit={bit_depth}, interlace={interlace})")
        elif ctype == b"IDAT":
            idat_parts.append(cdata)
        elif ctype == b"IEND":
            break

    bpp_map = {0: 1, 2: 3, 4: 2, 6: 4}
    if color_type not in bpp_map or width <= 0 or height <= 0:
        raise ValueError(f"Nicht unterstuetzter PNG-Farbtyp {color_type} in {path}")
    bpp = bpp_map[color_type]
    ch = min(max(0, channel), bpp - 1)
    if color_type == 4 and channel == 3:
        ch = 1

    inflated = zlib.decompress(b"".join(idat_parts))
    stride = width * bpp
    prev = bytearray(stride)
    out = bytearray(width * height)
    src_off = 0

    for y in range(height):
        ftype = inflated[src_off]
        src_off += 1
        row = bytearray(inflated[src_off : src_off + stride])
        src_off += stride

        if ftype == 1:  # Sub
            for i in range(bpp, stride):
                row[i] = (row[i] + row[i - bpp]) & 0xFF
        elif ftype == 2:  # Up
            for i in range(stride):
                row[i] = (row[i] + prev[i]) & 0xFF
        elif ftype == 3:  # Average
            for i in range(stride):
                a = row[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + ((a + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:  # Paeth
            for i in range(stride):
                a = row[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + _paeth_predictor(a, b, c)) & 0xFF
        elif ftype != 0:
            raise ValueError(f"Unbekannter PNG-Filtertyp {ftype} in {path}")

        row_base = y * width
        if bpp == 1:
            out[row_base : row_base + width] = row
        else:
            out[row_base : row_base + width] = row[ch::bpp]
        prev = row

    return width, height, out


def _png_chunk(ctype: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(ctype)
    crc = zlib.crc32(data, crc) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + ctype + data + struct.pack(">I", crc)


def _write_rgb_png(path: pathlib.Path, width: int, height: int, rgb: bytearray) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    raw = bytearray((width * 3 + 1) * height)
    stride = width * 3
    dst = 0
    src = 0
    for _ in range(height):
        raw[dst] = 0  # Filter None
        dst += 1
        raw[dst : dst + stride] = rgb[src : src + stride]
        dst += stride
        src += stride
    compressed = zlib.compress(bytes(raw), level=6)
    png_bytes = b"\x89PNG\r\n\x1a\n" + _png_chunk(b"IHDR", ihdr) + _png_chunk(b"IDAT", compressed) + _png_chunk(b"IEND", b"")
    path.write_bytes(png_bytes)


def bake_normal_png_from_height(
    src_png: pathlib.Path,
    channel: int,
    strength: float,
    dst_png: pathlib.Path,
) -> pathlib.Path:
    """Bakes a seamless tangent-space DirectX normal map PNG from a height channel via wrapped 3x3 Sobel."""
    sig = f"sobel-v1:{sha256_file(src_png)}:ch={channel}:s={strength:.4f}"
    sig_file = dst_png.with_suffix(".sig")
    if dst_png.is_file() and sig_file.is_file() and sig_file.read_text(encoding="ascii", errors="ignore").strip() == sig:
        return dst_png

    w, h, heights = _decode_png_channel(src_png, channel)
    rgb = bytearray(w * h * 3)
    scale = float(strength) / (8.0 * 255.0)
    sqrt_fn = math.sqrt

    for y in range(h):
        ym = ((y - 1) % h) * w
        y0 = y * w
        yp = ((y + 1) % h) * w
        row_out = y0 * 3
        for x in range(w):
            xm = (x - 1) % w
            xp = (x + 1) % w
            tl = heights[ym + xm]
            tc = heights[ym + x]
            tr = heights[ym + xp]
            ml = heights[y0 + xm]
            mr = heights[y0 + xp]
            bl = heights[yp + xm]
            bc = heights[yp + x]
            br = heights[yp + xp]

            dx = ((tr + (mr << 1) + br) - (tl + (ml << 1) + bl)) * scale
            dy = ((bl + (bc << 1) + br) - (tl + (tc << 1) + tr)) * scale
            nx = -dx
            ny = -dy
            inv_len = 1.0 / sqrt_fn(nx * nx + ny * ny + 1.0)
            nx *= inv_len
            ny *= inv_len
            nz = inv_len

            o = row_out + x * 3
            rgb[o] = max(0, min(255, int(nx * 127.5 + 128.0)))
            rgb[o + 1] = max(0, min(255, int(ny * 127.5 + 128.0)))
            rgb[o + 2] = max(0, min(255, int(nz * 127.5 + 128.0)))

    _write_rgb_png(dst_png, w, h, rgb)
    sig_file.write_text(sig, encoding="ascii")
    return dst_png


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
    if path.suffix == ".gz":
        with gzip.open(path, "rt", encoding="utf-8") as fh:
            return json.load(fh)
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
    clamp_address: bool = False,
) -> tuple[Any, bool]:
    name = asset_name_from_file(src_file.name)
    obj_path = f"{dest_path}/{name}"
    sig = hash_inputs([src_file], {"role": role, "green_flipped": green_flipped, "clamp": clamp_address, "dest": dest_path})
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
        if clamp_address:
            tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
            tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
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
    shared_skeleton: Any = None,
) -> tuple[Any, bool]:
    name = asset_name_from_file(src_file.name)
    obj_path = f"{dest_path}/{name}"
    sig = hash_inputs([src_file, *lod_files], {"kind": "skeletal", "dest": dest_path, "shared_skel": shared_skeleton is not None, **options})
    if not force and state.get(obj_path) == sig and unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        return unreal.EditorAssetLibrary.load_asset(obj_path), False

    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    if shared_skeleton is not None:
        ui.set_editor_property("skeleton", shared_skeleton)
    sk_data = ui.get_editor_property("skeletal_mesh_import_data")
    sk_data.set_editor_property("import_uniform_scale", float(options.get("uniformScale", 1.0)))
    sk_data.set_editor_property("import_mesh_lods", bool(options.get("importMeshLods", True)))
    if "vertexColorImport" in options:
        ue_configure_vertex_colors(sk_data, str(options["vertexColorImport"]))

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
    sm_data.set_editor_property("import_mesh_lods", bool(options.get("importMeshLods", True)))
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


MASTER_GRAPH_VERSION = "v5-baked-normalmaps-no-ddx-roughoff"


def _ue_connect(mel: Any, src_expr: Any, src_pin: str, dst_expr: Any, dst_pin: str, errors: list[str], label: str) -> None:
    if not mel.connect_material_expressions(src_expr, src_pin, dst_expr, dst_pin):
        errors.append(f"Materialverbindung fehlgeschlagen: {label} ({src_pin} -> {dst_pin})")


def _ue_connect_prop(mel: Any, src_expr: Any, src_pin: str, prop: Any, errors: list[str], label: str) -> None:
    if not mel.connect_material_property(src_expr, src_pin, prop):
        errors.append(f"Materialausgang fehlgeschlagen: {label} ({src_pin} -> {prop})")


def _ue_scale_tangent_normal(
    mel: Any,
    mat: Any,
    normal_tex_expr: Any,
    strength_expr: Any,
    base_x: int,
    base_y: int,
    errors: list[str],
    label: str,
) -> Any:
    """Scales XY of a real tangent-space TC_NORMALMAP sample cleanly without screen-space derivatives."""
    mask_rg = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, base_x, base_y)
    mask_rg.set_editor_property("r", True)
    mask_rg.set_editor_property("g", True)
    mask_rg.set_editor_property("b", False)
    mask_rg.set_editor_property("a", False)
    _ue_connect(mel, normal_tex_expr, "RGB", mask_rg, "", errors, f"{label}.maskRG")

    mask_b = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, base_x, base_y + 120)
    mask_b.set_editor_property("r", False)
    mask_b.set_editor_property("g", False)
    mask_b.set_editor_property("b", True)
    mask_b.set_editor_property("a", False)
    _ue_connect(mel, normal_tex_expr, "RGB", mask_b, "", errors, f"{label}.maskB")

    scaled_rg = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, base_x + 200, base_y)
    _ue_connect(mel, mask_rg, "", scaled_rg, "A", errors, f"{label}.scaledRGA")
    _ue_connect(mel, strength_expr, "", scaled_rg, "B", errors, f"{label}.scaledRGB")

    xyz = mel.create_material_expression(mat, unreal.MaterialExpressionAppendVector, base_x + 400, base_y + 40)
    _ue_connect(mel, scaled_rg, "", xyz, "A", errors, f"{label}.xyzA")
    _ue_connect(mel, mask_b, "", xyz, "B", errors, f"{label}.xyzB")

    norm = mel.create_material_expression(mat, unreal.MaterialExpressionNormalize, base_x + 580, base_y + 40)
    _ue_connect(mel, xyz, "", norm, "VectorInput", errors, f"{label}.norm")
    return norm


def ue_ensure_world_master_material(
    dest_path: str,
    master_name: str,
    kind: str,
    state: dict[str, str],
    force: bool,
    default_textures: dict[str, Any] | None = None,
) -> tuple[Any, bool, list[str]]:
    """Creates or upgrades a shared master material (flat, photo, map, plant_wetland) with ISM usage and exact channels."""
    obj_path = f"{dest_path}/{master_name}"
    sig = f"{MASTER_GRAPH_VERSION}:{kind}"
    mel = unreal.MaterialEditingLibrary
    errors: list[str] = []

    existed = unreal.EditorAssetLibrary.does_asset_exist(obj_path)
    if existed and not force and state.get(obj_path) == sig:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        if mat is not None:
            # Always guarantee MATUSAGE_InstancedStaticMeshes even on pre-existing master materials.
            mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
            compile_errs = list(mel.recompile_material(mat) or [])
            if compile_errs:
                errors.extend([f"{master_name}: {e}" for e in compile_errs])
        return mat, False, errors

    if existed:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        mel.delete_all_material_expressions(mat)
    else:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        mat = asset_tools.create_asset(master_name, dest_path, unreal.Material, unreal.MaterialFactoryNew())

    if mat is None:
        return None, False, [f"{master_name}: Mastermaterial konnte nicht erstellt werden"]

    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", kind == "plant_wetland")
    mat.set_editor_property(
        "shading_model",
        unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE if kind == "plant_wetland" else unreal.MaterialShadingModel.MSM_DEFAULT_LIT,
    )
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    if kind == "flat":
        base_col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -420, -120)
        base_col.set_editor_property("parameter_name", "BaseColor")
        base_col.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
        _ue_connect_prop(mel, base_col, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{master_name}.BaseColor")

        rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -420, 80)
        rough.set_editor_property("parameter_name", "Roughness")
        rough.set_editor_property("default_value", 0.5)
        _ue_connect_prop(mel, rough, "", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{master_name}.Roughness")

        metal = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -420, 180)
        metal.set_editor_property("parameter_name", "Metallic")
        metal.set_editor_property("default_value", 0.0)
        _ue_connect_prop(mel, metal, "", unreal.MaterialProperty.MP_METALLIC, errors, f"{master_name}.Metallic")

        emissive_scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -420, 280)
        emissive_scale.set_editor_property("parameter_name", "EmissiveStrength")
        emissive_scale.set_editor_property("default_value", 0.0)
        mul_em = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, 240)
        _ue_connect(mel, base_col, "", mul_em, "A", errors, f"{master_name}.EmA")
        _ue_connect(mel, emissive_scale, "", mul_em, "B", errors, f"{master_name}.EmB")
        _ue_connect_prop(mel, mul_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{master_name}.Emissive")

    elif kind == "map":
        # hochkultur.md:21-22: linear T_*.png (no sRGB); R/0.64 modulates baseLinear, G=Roughness, B=Height, 4m UV grid.
        map_tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -960, -120)
        map_tex.set_editor_property("parameter_name", "MapTex")
        map_tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        if default_textures and default_textures.get("mask") is not None:
            map_tex.set_editor_property("texture", default_textures["mask"])

        base_col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -960, -340)
        base_col.set_editor_property("parameter_name", "BaseColor")
        base_col.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))

        div_r = mel.create_material_expression(mat, unreal.MaterialExpressionDivide, -640, -240)
        div_r.set_editor_property("const_b", 0.64)
        _ue_connect(mel, map_tex, "R", div_r, "A", errors, f"{master_name}.RDiv")

        mul_col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, -280)
        _ue_connect(mel, base_col, "", mul_col, "A", errors, f"{master_name}.BaseA")
        _ue_connect(mel, div_r, "", mul_col, "B", errors, f"{master_name}.BaseB")
        _ue_connect_prop(mel, mul_col, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{master_name}.BaseColor")

        _ue_connect_prop(mel, map_tex, "G", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{master_name}.Roughness")

        metal = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -640, 40)
        metal.set_editor_property("parameter_name", "Metallic")
        metal.set_editor_property("default_value", 0.0)
        _ue_connect_prop(mel, metal, "", unreal.MaterialProperty.MP_METALLIC, errors, f"{master_name}.Metallic")

        norm_tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -960, 220)
        norm_tex.set_editor_property("parameter_name", "NormalTex")
        norm_tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        if default_textures and default_textures.get("normal") is not None:
            norm_tex.set_editor_property("texture", default_textures["normal"])

        bump_scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -960, 420)
        bump_scale.set_editor_property("parameter_name", "NormalStrength")
        bump_scale.set_editor_property("default_value", 1.0)
        norm = _ue_scale_tangent_normal(mel, mat, norm_tex, bump_scale, -680, 220, errors, master_name)
        _ue_connect_prop(mel, norm, "", unreal.MaterialProperty.MP_NORMAL, errors, f"{master_name}.Normal")

        emissive_scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -640, -80)
        emissive_scale.set_editor_property("parameter_name", "EmissiveStrength")
        emissive_scale.set_editor_property("default_value", 0.0)
        mul_em = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -340, -100)
        _ue_connect(mel, base_col, "", mul_em, "A", errors, f"{master_name}.EmA")
        _ue_connect(mel, emissive_scale, "", mul_em, "B", errors, f"{master_name}.EmB")
        _ue_connect_prop(mel, mul_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{master_name}.Emissive")

    elif kind == "photo":
        # cult.md:25 + hochkultur.md: UV*(4/repeatM), base(sRGB)*tintLinear+addLinear, control(linear) R=Height, G=Roughness, B=Metallic; fixed values override control.
        uv_coord = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1440, -120)
        uv_scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1440, 0)
        uv_scale.set_editor_property("parameter_name", "UVScale")
        uv_scale.set_editor_property("default_value", 1.0)
        uv_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1220, -60)
        _ue_connect(mel, uv_coord, "", uv_mul, "A", errors, f"{master_name}.UVA")
        _ue_connect(mel, uv_scale, "", uv_mul, "B", errors, f"{master_name}.UVB")

        base_tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -980, -320)
        base_tex.set_editor_property("parameter_name", "BaseTex")
        base_tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        if default_textures and default_textures.get("color") is not None:
            base_tex.set_editor_property("texture", default_textures["color"])
        _ue_connect(mel, uv_mul, "", base_tex, "Coordinates", errors, f"{master_name}.BaseUV")

        ctrl_tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -980, 100)
        ctrl_tex.set_editor_property("parameter_name", "ControlTex")
        ctrl_tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        if default_textures and default_textures.get("mask") is not None:
            ctrl_tex.set_editor_property("texture", default_textures["mask"])
        _ue_connect(mel, uv_mul, "", ctrl_tex, "Coordinates", errors, f"{master_name}.CtrlUV")

        tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -980, -540)
        tint.set_editor_property("parameter_name", "BaseColor")
        tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))

        add_col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, -540)
        add_col.set_editor_property("parameter_name", "AddColor")
        add_col.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, 0.0, 1.0))

        mul_col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -640, -340)
        _ue_connect(mel, base_tex, "RGB", mul_col, "A", errors, f"{master_name}.TintA")
        _ue_connect(mel, tint, "", mul_col, "B", errors, f"{master_name}.TintB")

        final_col = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -380, -340)
        _ue_connect(mel, mul_col, "", final_col, "A", errors, f"{master_name}.AddA")
        _ue_connect(mel, add_col, "", final_col, "B", errors, f"{master_name}.AddB")
        _ue_connect_prop(mel, final_col, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{master_name}.BaseColor")

        rough_offset = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -980, -40)
        rough_offset.set_editor_property("parameter_name", "RoughnessOffset")
        rough_offset.set_editor_property("default_value", 0.0)
        ctrl_rough_add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -760, -40)
        _ue_connect(mel, ctrl_tex, "G", ctrl_rough_add, "A", errors, f"{master_name}.RoughOffA")
        _ue_connect(mel, rough_offset, "", ctrl_rough_add, "B", errors, f"{master_name}.RoughOffB")
        ctrl_rough_clamp = mel.create_material_expression(mat, unreal.MaterialExpressionClamp, -580, -40)
        _ue_connect(mel, ctrl_rough_add, "", ctrl_rough_clamp, "", errors, f"{master_name}.RoughClamp")

        rough_param = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -580, 40)
        rough_param.set_editor_property("parameter_name", "Roughness")
        rough_param.set_editor_property("default_value", 0.5)
        use_fixed_rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -580, 120)
        use_fixed_rough.set_editor_property("parameter_name", "UseFixedRoughness")
        use_fixed_rough.set_editor_property("default_value", 0.0)
        lerp_rough = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -340, 0)
        _ue_connect(mel, ctrl_rough_clamp, "", lerp_rough, "A", errors, f"{master_name}.RoughA")
        _ue_connect(mel, rough_param, "", lerp_rough, "B", errors, f"{master_name}.RoughB")
        _ue_connect(mel, use_fixed_rough, "", lerp_rough, "Alpha", errors, f"{master_name}.RoughAlpha")
        _ue_connect_prop(mel, lerp_rough, "", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{master_name}.Roughness")

        metal_factor = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -980, 190)
        metal_factor.set_editor_property("parameter_name", "MetalFactor")
        metal_factor.set_editor_property("default_value", 1.0)
        ctrl_metal_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -760, 190)
        _ue_connect(mel, ctrl_tex, "B", ctrl_metal_mul, "A", errors, f"{master_name}.MetalFacA")
        _ue_connect(mel, metal_factor, "", ctrl_metal_mul, "B", errors, f"{master_name}.MetalFacB")
        ctrl_metal_clamp = mel.create_material_expression(mat, unreal.MaterialExpressionClamp, -580, 190)
        _ue_connect(mel, ctrl_metal_mul, "", ctrl_metal_clamp, "", errors, f"{master_name}.MetalClamp")

        metal_param = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -580, 270)
        metal_param.set_editor_property("parameter_name", "Metallic")
        metal_param.set_editor_property("default_value", 0.0)
        use_fixed_metal = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -580, 350)
        use_fixed_metal.set_editor_property("parameter_name", "UseFixedMetallic")
        use_fixed_metal.set_editor_property("default_value", 0.0)
        lerp_metal = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -340, 220)
        _ue_connect(mel, ctrl_metal_clamp, "", lerp_metal, "A", errors, f"{master_name}.MetalA")
        _ue_connect(mel, metal_param, "", lerp_metal, "B", errors, f"{master_name}.MetalB")
        _ue_connect(mel, use_fixed_metal, "", lerp_metal, "Alpha", errors, f"{master_name}.MetalAlpha")
        _ue_connect_prop(mel, lerp_metal, "", unreal.MaterialProperty.MP_METALLIC, errors, f"{master_name}.Metallic")

        norm_tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -980, 340)
        norm_tex.set_editor_property("parameter_name", "NormalTex")
        norm_tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        if default_textures and default_textures.get("normal") is not None:
            norm_tex.set_editor_property("texture", default_textures["normal"])
        _ue_connect(mel, uv_mul, "", norm_tex, "Coordinates", errors, f"{master_name}.NormUV")

        bump_scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -980, 540)
        bump_scale.set_editor_property("parameter_name", "NormalStrength")
        bump_scale.set_editor_property("default_value", 1.0)
        norm = _ue_scale_tangent_normal(mel, mat, norm_tex, bump_scale, -680, 380, errors, master_name)
        _ue_connect_prop(mel, norm, "", unreal.MaterialProperty.MP_NORMAL, errors, f"{master_name}.Normal")

        emissive_scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -640, -180)
        emissive_scale.set_editor_property("parameter_name", "EmissiveStrength")
        emissive_scale.set_editor_property("default_value", 0.0)
        mul_em = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, -220)
        _ue_connect(mel, final_col, "", mul_em, "A", errors, f"{master_name}.EmA")
        _ue_connect(mel, emissive_scale, "", mul_em, "B", errors, f"{master_name}.EmB")
        _ue_connect_prop(mel, mul_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{master_name}.Emissive")

    elif kind == "plant_wetland":
        # pflanzen/README.md:39: opaque TwoSidedFoliage; T_Wetland RGB=Color, A=Vein relief (not opacity);
        # linear VertexColor: R=wind, G=subsurface (32%), B=emissive (1.38x), A=capsule roughness (0.63 -> 0.17).
        tex_param = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -980, -240)
        tex_param.set_editor_property("parameter_name", "BaseTex")
        tex_param.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        if default_textures and default_textures.get("color") is not None:
            tex_param.set_editor_property("texture", default_textures["color"])
        _ue_connect_prop(mel, tex_param, "RGB", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{master_name}.BaseColor")

        vc = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -980, 120)

        # Roughness: Lerp(0.63, 0.17, VertexColor.A)
        lerp_rough = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -420, 40)
        lerp_rough.set_editor_property("const_a", 0.63)
        lerp_rough.set_editor_property("const_b", 0.17)
        _ue_connect(mel, vc, "A", lerp_rough, "Alpha", errors, f"{master_name}.RoughAlpha")
        _ue_connect_prop(mel, lerp_rough, "", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{master_name}.Roughness")

        # SubsurfaceColor: BaseTex.RGB * (VertexColor.G * 0.32)
        sss_fac = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -640, 160)
        sss_fac.set_editor_property("const_b", 0.32)
        _ue_connect(mel, vc, "G", sss_fac, "A", errors, f"{master_name}.SSSFactor")
        sss_col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -380, 160)
        _ue_connect(mel, tex_param, "RGB", sss_col, "A", errors, f"{master_name}.SSSColorA")
        _ue_connect(mel, sss_fac, "", sss_col, "B", errors, f"{master_name}.SSSColorB")
        _ue_connect_prop(mel, sss_col, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR, errors, f"{master_name}.Subsurface")

        # EmissiveColor: BaseTex.RGB * (VertexColor.B * 1.38)
        em_fac = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -640, 300)
        em_fac.set_editor_property("const_b", 1.38)
        _ue_connect(mel, vc, "B", em_fac, "A", errors, f"{master_name}.EmFactor")
        em_col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -380, 300)
        _ue_connect(mel, tex_param, "RGB", em_col, "A", errors, f"{master_name}.EmColorA")
        _ue_connect(mel, em_fac, "", em_col, "B", errors, f"{master_name}.EmColorB")
        _ue_connect_prop(mel, em_col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{master_name}.Emissive")

        # Vein relief from baked tangent-space TC_NORMALMAP derived from T_Wetland.A
        norm_tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -980, 420)
        norm_tex.set_editor_property("parameter_name", "NormalTex")
        norm_tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        if default_textures and default_textures.get("normal") is not None:
            norm_tex.set_editor_property("texture", default_textures["normal"])
        vein_scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -980, 620)
        vein_scale.set_editor_property("parameter_name", "NormalStrength")
        vein_scale.set_editor_property("default_value", 1.0)
        norm = _ue_scale_tangent_normal(mel, mat, norm_tex, vein_scale, -680, 440, errors, master_name)
        _ue_connect_prop(mel, norm, "", unreal.MaterialProperty.MP_NORMAL, errors, f"{master_name}.Normal")

    compile_errs = list(mel.recompile_material(mat) or [])
    if compile_errs:
        errors.extend([f"{master_name}: {e}" for e in compile_errs])
    unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
    if not errors:
        state[obj_path] = sig
    return mat, True, errors


def ue_import_world_material_instance(
    mat_name: str,
    mat_spec: dict[str, Any],
    dest_path: str,
    masters: dict[str, Any],
    textures_by_rel: dict[str, Any],
    baked_normals_by_rel: dict[str, Any],
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool]:
    obj_path = f"{dest_path}/{mat_name}"
    sig = hashlib.sha256(json.dumps({"v": MASTER_GRAPH_VERSION, "spec": mat_spec}, sort_keys=True).encode("utf-8")).hexdigest()
    if not force and state.get(obj_path) == sig and unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        return unreal.EditorAssetLibrary.load_asset(obj_path), False

    has_photo = "base" in mat_spec and textures_by_rel.get(mat_spec["base"]) is not None
    has_map = "map" in mat_spec and textures_by_rel.get(mat_spec["map"]) is not None
    master_key = "photo" if has_photo else ("map" if has_map else "flat")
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
    mel.set_material_instance_scalar_parameter_value(inst, "EmissiveStrength", float(mat_spec.get("emission", 0.0)))

    if master_key == "photo":
        base_tex = textures_by_rel.get(mat_spec["base"])
        ctrl_rel = mat_spec.get("control", "") or mat_spec.get("orm", "")
        ctrl_tex = textures_by_rel.get(ctrl_rel)
        mel.set_material_instance_texture_parameter_value(inst, "BaseTex", base_tex)
        if ctrl_tex is not None:
            mel.set_material_instance_texture_parameter_value(inst, "ControlTex", ctrl_tex)
        direct_norm_tex = textures_by_rel.get(mat_spec.get("normal", ""))
        norm_tex = direct_norm_tex or baked_normals_by_rel.get(ctrl_rel)
        if norm_tex is not None:
            mel.set_material_instance_texture_parameter_value(inst, "NormalTex", norm_tex)
        repeat_m = max(0.01, float(mat_spec.get("repeatM", 4.0)))
        mel.set_material_instance_scalar_parameter_value(inst, "UVScale", 4.0 / repeat_m)
        add_rgb = mat_spec.get("addLinear", [0.0, 0.0, 0.0])
        mel.set_material_instance_vector_parameter_value(
            inst, "AddColor", unreal.LinearColor(float(add_rgb[0]), float(add_rgb[1]), float(add_rgb[2]), 1.0)
        )
        if direct_norm_tex is not None:
            normal_strength = 1.0
        elif norm_tex is None:
            normal_strength = 0.0
        else:
            bump_m = float(mat_spec.get("bumpM", 0.01))
            bump_str = float(mat_spec.get("bumpStrength", 0.54))
            # Scale relative to canonical 0.01m * 0.54 strength used for baked height normal maps.
            normal_strength = max(0.0, min(2.5, (bump_m * bump_str) / 0.0054))
        mel.set_material_instance_scalar_parameter_value(inst, "NormalStrength", normal_strength)
        has_fixed_rough = "roughness" in mat_spec
        has_fixed_metal = "metallic" in mat_spec
        mel.set_material_instance_scalar_parameter_value(inst, "RoughnessOffset", float(mat_spec.get("roughnessOffset", 0.0)))
        mel.set_material_instance_scalar_parameter_value(inst, "UseFixedRoughness", 1.0 if has_fixed_rough else 0.0)
        mel.set_material_instance_scalar_parameter_value(inst, "Roughness", float(mat_spec.get("roughness", 0.5)))
        mel.set_material_instance_scalar_parameter_value(inst, "MetalFactor", float(mat_spec.get("metalFactor", 1.0)))
        mel.set_material_instance_scalar_parameter_value(inst, "UseFixedMetallic", 1.0 if has_fixed_metal else 0.0)
        mel.set_material_instance_scalar_parameter_value(inst, "Metallic", float(mat_spec.get("metallic", 0.0)))
    elif master_key == "map":
        map_rel = mat_spec["map"]
        map_tex = textures_by_rel.get(map_rel)
        mel.set_material_instance_texture_parameter_value(inst, "MapTex", map_tex)
        norm_tex = baked_normals_by_rel.get(map_rel)
        if norm_tex is not None:
            mel.set_material_instance_texture_parameter_value(inst, "NormalTex", norm_tex)
        mel.set_material_instance_scalar_parameter_value(inst, "Metallic", float(mat_spec.get("metallic", 0.0)))
        bump_m = float(mat_spec.get("bumpM", 0.01))
        bump_str = float(mat_spec.get("bumpStrength", 0.54))
        mel.set_material_instance_scalar_parameter_value(inst, "NormalStrength", max(0.2, min(2.5, (bump_m * bump_str) / 0.0054)))
    else:
        mel.set_material_instance_scalar_parameter_value(inst, "Roughness", float(mat_spec.get("roughness", 0.5)))
        mel.set_material_instance_scalar_parameter_value(inst, "Metallic", float(mat_spec.get("metallic", 0.0)))

    unreal.EditorAssetLibrary.save_loaded_asset(inst, only_if_is_dirty=False)
    state[obj_path] = sig
    return inst, True


def ue_ensure_boden_ground_material(
    dest_path: str,
    mat_name: str,
    boden_hlsl_path: pathlib.Path,
    textures_by_rel: dict[str, Any],
    low_variant: bool,
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool, list[str]]:
    """Builds terrain ground material from Boden.hlsl (jam/pflanzen 342a108, bodenmaterial.md).
    Reads FloorTex directly inside the custom node (no external FloorRGB input); RGB->BaseColor, A->Roughness, Specular=0.09, Coat=Bank*0.18."""
    if not boden_hlsl_path.is_file():
        return None, False, [f"{mat_name}: Boden.hlsl fehlt unter {boden_hlsl_path}"]
    boden_code = boden_hlsl_path.read_text(encoding="utf-8")
    obj_path = f"{dest_path}/{mat_name}"
    sig = hashlib.sha256(
        json.dumps({"v": MASTER_GRAPH_VERSION, "kind": "boden_hlsl_v1", "low": low_variant, "hlsl": boden_code}, sort_keys=True).encode("utf-8")
    ).hexdigest()
    mel = unreal.MaterialEditingLibrary
    errors: list[str] = []

    existed = unreal.EditorAssetLibrary.does_asset_exist(obj_path)
    if existed and not force and state.get(obj_path) == sig:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        if mat is not None:
            mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
            compile_errs = list(mel.recompile_material(mat) or [])
            if compile_errs:
                errors.extend([f"{mat_name}: {e}" for e in compile_errs])
        return mat, False, errors

    if existed:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        mel.delete_all_material_expressions(mat)
    else:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        mat = asset_tools.create_asset(mat_name, dest_path, unreal.Material, unreal.MaterialFactoryNew())

    if mat is None:
        return None, False, [f"{mat_name}: Bodenmaterial konnte nicht erstellt werden"]

    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    def _mask_tex(name: str, x: int, y: int) -> Any:
        node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        node.set_editor_property("parameter_name", name)
        node.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        tex = textures_by_rel.get(f"terrain/{name}.png")
        if tex is not None:
            node.set_editor_property("texture", tex)
        return node

    def _tex_obj(param_name: str, candidates: tuple[str, ...], x: int, y: int) -> Any:
        node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, x, y)
        node.set_editor_property("parameter_name", param_name)
        node.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        for c in candidates:
            tex = textures_by_rel.get(c)
            if tex is not None:
                node.set_editor_property("texture", tex)
                break
        return node

    wpos = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1100, -420)
    mud_n = _mask_tex("H_Terrain_mud", -1100, -240)
    cov_n = _mask_tex("H_Terrain_cover", -1100, -60)
    lit_n = _mask_tex("H_Terrain_litter", -1100, 120)
    pth_n = _mask_tex("H_Terrain_path", -1100, 300)
    bnk_n = _mask_tex("H_Terrain_bank", -1100, 480)
    flr_o = _tex_obj("FloorTex", ("terrain/forest_floor_diff.jpg", "plants/forest_floor_diff.jpg", "fotos/C_Waldboden.png"), -1100, 680)
    mos_o = _tex_obj("MossTex", ("terrain/moss_diff.jpg", "plants/moss_diff.jpg"), -1100, 860)
    stn_o = _tex_obj("StoneTex", ("plants/T_Wegstein.png", "beschlaege/Stone_C.png"), -1100, 1040)
    low_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1100, 1220)
    low_c.set_editor_property("r", 1.0 if low_variant else 0.0)

    custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -520, 120)
    custom.set_editor_property("description", "BodenHLSL")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    custom.set_editor_property("code", boden_code)
    in_names = ("WorldCm", "Mud", "Cover", "Litter", "Path", "Bank", "FloorTex", "MossTex", "StoneTex", "Low")
    c_inputs = []
    for nm in in_names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        c_inputs.append(ci)
    custom.set_editor_property("inputs", c_inputs)

    _ue_connect(mel, wpos, "", custom, "WorldCm", errors, f"{mat_name}.WorldCm")
    _ue_connect(mel, mud_n, "R", custom, "Mud", errors, f"{mat_name}.Mud")
    _ue_connect(mel, cov_n, "R", custom, "Cover", errors, f"{mat_name}.Cover")
    _ue_connect(mel, lit_n, "R", custom, "Litter", errors, f"{mat_name}.Litter")
    _ue_connect(mel, pth_n, "R", custom, "Path", errors, f"{mat_name}.Path")
    _ue_connect(mel, bnk_n, "R", custom, "Bank", errors, f"{mat_name}.Bank")
    _ue_connect(mel, flr_o, "", custom, "FloorTex", errors, f"{mat_name}.FloorTex")
    _ue_connect(mel, mos_o, "", custom, "MossTex", errors, f"{mat_name}.MossTex")
    _ue_connect(mel, stn_o, "", custom, "StoneTex", errors, f"{mat_name}.StoneTex")
    _ue_connect(mel, low_c, "", custom, "Low", errors, f"{mat_name}.Low")

    rgb_m = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -220, 40)
    rgb_m.set_editor_property("r", True)
    rgb_m.set_editor_property("g", True)
    rgb_m.set_editor_property("b", True)
    rgb_m.set_editor_property("a", False)
    _ue_connect(mel, custom, "", rgb_m, "", errors, f"{mat_name}.RGB")
    _ue_connect_prop(mel, rgb_m, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{mat_name}.BaseColor")

    a_m = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -220, 180)
    a_m.set_editor_property("r", False)
    a_m.set_editor_property("g", False)
    a_m.set_editor_property("b", False)
    a_m.set_editor_property("a", True)
    _ue_connect(mel, custom, "", a_m, "", errors, f"{mat_name}.A")
    _ue_connect_prop(mel, a_m, "", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{mat_name}.Roughness")

    spec_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -220, 300)
    spec_c.set_editor_property("r", 0.09)
    _ue_connect_prop(mel, spec_c, "", unreal.MaterialProperty.MP_SPECULAR, errors, f"{mat_name}.Specular")

    coat_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -220, 440)
    coat_mul.set_editor_property("const_b", 0.18)
    _ue_connect(mel, bnk_n, "R", coat_mul, "A", errors, f"{mat_name}.CoatBank")
    _ue_connect_prop(mel, coat_mul, "", unreal.MaterialProperty.MP_CUSTOM_DATA0, errors, f"{mat_name}.CoatWeight")

    mel.layout_material_expressions(mat)
    compile_errs = list(mel.recompile_material(mat) or [])
    if compile_errs:
        errors.extend([f"{mat_name}: {e}" for e in compile_errs])
    unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
    if not errors:
        state[obj_path] = sig
    return mat, True, errors


def ue_ensure_terrain_ground_material(
    dest_path: str,
    mat_name: str,
    terrain_dir: pathlib.Path,
    textures_by_rel: dict[str, Any],
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool, list[str]]:
    """Builds M_MireGround connecting terrain/cover.hlsl, H_Terrain_cover.png, H_Terrain_bank.png and soil masks."""
    cover_hlsl_path = terrain_dir / "cover.hlsl"
    masks_json_path = terrain_dir / "masks.json"
    if not cover_hlsl_path.is_file():
        return None, False, [f"{mat_name}: cover.hlsl fehlt unter {terrain_dir}"]

    cover_code = cover_hlsl_path.read_text(encoding="utf-8")
    masks_meta = load_json(masks_json_path) if masks_json_path.is_file() else {}
    tints = masks_meta.get("linearTint", {})

    obj_path = f"{dest_path}/{mat_name}"
    sig = hashlib.sha256(
        json.dumps({"v": MASTER_GRAPH_VERSION, "kind": "terrain_cover_hlsl", "hlsl": cover_code, "masks": masks_meta}, sort_keys=True).encode("utf-8")
    ).hexdigest()
    mel = unreal.MaterialEditingLibrary
    errors: list[str] = []

    existed = unreal.EditorAssetLibrary.does_asset_exist(obj_path)
    if existed and not force and state.get(obj_path) == sig:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        if mat is not None:
            mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
            compile_errs = list(mel.recompile_material(mat) or [])
            if compile_errs:
                errors.extend([f"{mat_name}: {e}" for e in compile_errs])
        return mat, False, errors

    if existed:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        mel.delete_all_material_expressions(mat)
    else:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        mat = asset_tools.create_asset(mat_name, dest_path, unreal.Material, unreal.MaterialFactoryNew())

    if mat is None:
        return None, False, [f"{mat_name}: Gelaendematerial konnte nicht erstellt werden"]

    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    def _mask_tex(name: str, x: int, y: int) -> Any:
        node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        node.set_editor_property("parameter_name", name)
        node.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        tex = textures_by_rel.get(f"terrain/{name}.png")
        if tex is not None:
            node.set_editor_property("texture", tex)
        return node

    # Soil color blend from the 4 linear weight masks (mud, moss, litter, path) + masks.json linearTint.
    soil_acc = None
    for idx, (mkey, fallback_rgb) in enumerate((
        ("mud", [0.42, 0.32, 0.28]),
        ("moss", [1.05, 1.17, 0.33]),
        ("litter", [0.84, 0.63, 0.46]),
        ("path", [0.42, 0.32, 0.28]),
    )):
        mnode = _mask_tex(f"H_Terrain_{mkey}", -1480, -680 + idx * 180)
        rgb = tints.get(mkey, fallback_rgb)
        cnode = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -1240, -680 + idx * 180)
        cnode.set_editor_property("constant", unreal.LinearColor(float(rgb[0]) * 0.22, float(rgb[1]) * 0.22, float(rgb[2]) * 0.22, 1.0))
        term = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1000, -680 + idx * 180)
        _ue_connect(mel, mnode, "R", term, "A", errors, f"{mat_name}.{mkey}A")
        _ue_connect(mel, cnode, "", term, "B", errors, f"{mat_name}.{mkey}B")
        if soil_acc is None:
            soil_acc = term
        else:
            add_n = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -760, -680 + idx * 140)
            _ue_connect(mel, soil_acc, "", add_n, "A", errors, f"{mat_name}.soilAddA{idx}")
            _ue_connect(mel, term, "", add_n, "B", errors, f"{mat_name}.soilAddB{idx}")
            soil_acc = add_n

    cover_node = _mask_tex("H_Terrain_cover", -980, 80)
    bank_node = _mask_tex("H_Terrain_bank", -980, 280)

    # World-space XY UVs for tiled Stone (rockCm = 340 cm) and Moss (mossCm = 72 cm).
    wpos = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1480, 480)
    wxy = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1260, 480)
    wxy.set_editor_property("r", True)
    wxy.set_editor_property("g", True)
    wxy.set_editor_property("b", False)
    wxy.set_editor_property("a", False)
    _ue_connect(mel, wpos, "", wxy, "", errors, f"{mat_name}.wxy")

    stone_tex_asset = textures_by_rel.get("beschlaege/Stone_C.png") or textures_by_rel.get("fotos/C_Beton.png")
    if stone_tex_asset is not None:
        stone_uv = mel.create_material_expression(mat, unreal.MaterialExpressionDivide, -1060, 460)
        stone_uv.set_editor_property("const_b", float(masks_meta.get("rockCm", 340.0)))
        _ue_connect(mel, wxy, "", stone_uv, "A", errors, f"{mat_name}.stoneUV")
        stone_expr = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -820, 460)
        stone_expr.set_editor_property("parameter_name", "StoneTex")
        stone_expr.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        stone_expr.set_editor_property("texture", stone_tex_asset)
        _ue_connect(mel, stone_uv, "", stone_expr, "Coordinates", errors, f"{mat_name}.stoneCoords")
        stone_pin = "RGB"
    else:
        stone_expr = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -820, 460)
        stone_expr.set_editor_property("parameter_name", "StoneColor")
        stone_expr.set_editor_property("default_value", unreal.LinearColor(0.32, 0.31, 0.29, 1.0))
        stone_pin = ""

    moss_expr = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -820, 680)
    moss_expr.set_editor_property("parameter_name", "MossColor")
    moss_expr.set_editor_property("default_value", unreal.LinearColor(0.18, 0.28, 0.08, 1.0))

    # Procedural noise Grain (340 cm) and Blade (39 cm) for cover.hlsl.
    grain_noise = mel.create_material_expression(mat, unreal.MaterialExpressionNoise, -820, 860)
    grain_noise.set_editor_property("scale", 1.0 / 340.0)
    grain_noise.set_editor_property("output_min", 0.0)
    grain_noise.set_editor_property("output_max", 1.0)
    _ue_connect(mel, wpos, "", grain_noise, "Position", errors, f"{mat_name}.grainPos")

    blade_noise = mel.create_material_expression(mat, unreal.MaterialExpressionNoise, -820, 1020)
    blade_noise.set_editor_property("scale", 1.0 / 39.0)
    blade_noise.set_editor_property("output_min", 0.0)
    blade_noise.set_editor_property("output_max", 1.0)
    _ue_connect(mel, wpos, "", blade_noise, "Position", errors, f"{mat_name}.bladePos")

    # Custom HLSL node from terrain/cover.hlsl
    custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -360, 140)
    custom.set_editor_property("description", "TerrainCoverHLSL")
    custom.set_editor_property("code", cover_code)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)

    in_names = ["Soil", "Cover", "Stone", "Moss", "Grain", "Blade", "Bank"]
    custom_inputs = []
    for in_name in in_names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", in_name)
        custom_inputs.append(ci)
    custom.set_editor_property("inputs", custom_inputs)

    custom_outputs = []
    for out_name in ("Roughness", "Specular", "Coat"):
        co = unreal.CustomOutput()
        co.set_editor_property("output_name", out_name)
        co.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        custom_outputs.append(co)
    custom.set_editor_property("additional_outputs", custom_outputs)

    _ue_connect(mel, soil_acc, "", custom, "Soil", errors, f"{mat_name}.inSoil")
    _ue_connect(mel, cover_node, "RGB", custom, "Cover", errors, f"{mat_name}.inCover")
    _ue_connect(mel, stone_expr, stone_pin, custom, "Stone", errors, f"{mat_name}.inStone")
    _ue_connect(mel, moss_expr, "", custom, "Moss", errors, f"{mat_name}.inMoss")
    _ue_connect(mel, grain_noise, "", custom, "Grain", errors, f"{mat_name}.inGrain")
    _ue_connect(mel, blade_noise, "", custom, "Blade", errors, f"{mat_name}.inBlade")
    _ue_connect(mel, bank_node, "R", custom, "Bank", errors, f"{mat_name}.inBank")

    _ue_connect_prop(mel, custom, "return", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{mat_name}.BaseColor")
    _ue_connect_prop(mel, custom, "Roughness", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{mat_name}.Roughness")
    _ue_connect_prop(mel, custom, "Specular", unreal.MaterialProperty.MP_SPECULAR, errors, f"{mat_name}.Specular")
    _ue_connect_prop(mel, custom, "Coat", unreal.MaterialProperty.MP_CUSTOM_DATA0, errors, f"{mat_name}.Coat")

    compile_errs = list(mel.recompile_material(mat) or [])
    if compile_errs:
        errors.extend([f"{mat_name}: {e}" for e in compile_errs])
    unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
    if not errors:
        state[obj_path] = sig
    return mat, True, errors


def ue_enable_terrain_collision(terrain_scene_json: pathlib.Path, dest_meshes: str) -> tuple[int, list[str]]:
    """Enables CTF_USE_COMPLEX_AS_SIMPLE on every useUCX terrain ground tile (matching terrain_install.py::enable_collision)."""
    if not IN_UNREAL or not terrain_scene_json.is_file():
        return 0, []
    doc = load_json(terrain_scene_json)
    enabled = 0
    errors: list[str] = []
    flag = unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
    for row in doc.get("instances", []):
        if not row.get("useUCX"):
            continue
        mesh_name = str(row.get("mesh", ""))
        if not mesh_name:
            continue
        asset = unreal.EditorAssetLibrary.load_asset(f"{dest_meshes}/{mesh_name}")
        if asset is None:
            errors.append(f"Terrain-Kollision: Mesh fehlt ({mesh_name})")
            continue
        body = asset.get_editor_property("body_setup")
        if body is None:
            errors.append(f"Terrain-Kollision: body_setup fehlt ({mesh_name})")
            continue
        if body.get_editor_property("collision_trace_flag") != flag:
            body.set_editor_property("collision_trace_flag", flag)
            if body.get_editor_property("collision_trace_flag") != flag:
                errors.append(f"Terrain-Kollision: CTF_USE_COMPLEX_AS_SIMPLE nicht uebernommen ({mesh_name})")
                continue
            unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
        enabled += 1
    return enabled, errors


def ue_ensure_beetle_material(
    dest_path: str,
    mat_name: str,
    diffuse_tex: Any,
    normal_tex: Any,
    ore_tex: Any,
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool, list[str]]:
    """Builds M_Beetle from T_Beetle_D, T_Beetle_N and T_Beetle_ORE (R=AO, G=Roughness, B*3.6*D=Emissive)."""
    obj_path = f"{dest_path}/{mat_name}"
    sig = f"{MASTER_GRAPH_VERSION}:beetle:{mat_name}"
    mel = unreal.MaterialEditingLibrary
    errors: list[str] = []

    existed = unreal.EditorAssetLibrary.does_asset_exist(obj_path)
    if existed and not force and state.get(obj_path) == sig:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        if mat is not None:
            mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
            compile_errs = list(mel.recompile_material(mat) or [])
            if compile_errs:
                errors.extend([f"{mat_name}: {e}" for e in compile_errs])
        return mat, False, errors

    if existed:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        mel.delete_all_material_expressions(mat)
    else:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        mat = asset_tools.create_asset(mat_name, dest_path, unreal.Material, unreal.MaterialFactoryNew())

    if mat is None:
        return None, False, [f"{mat_name}: Material konnte nicht erstellt werden"]

    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)

    d_node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -720, -260)
    d_node.set_editor_property("parameter_name", "DiffuseTex")
    d_node.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    if diffuse_tex is not None:
        d_node.set_editor_property("texture", diffuse_tex)
    _ue_connect_prop(mel, d_node, "RGB", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{mat_name}.BaseColor")

    if normal_tex is not None:
        n_node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -720, 40)
        n_node.set_editor_property("parameter_name", "NormalTex")
        n_node.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        n_node.set_editor_property("texture", normal_tex)
        _ue_connect_prop(mel, n_node, "RGB", unreal.MaterialProperty.MP_NORMAL, errors, f"{mat_name}.Normal")

    if ore_tex is not None:
        ore_node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -720, 320)
        ore_node.set_editor_property("parameter_name", "ORETex")
        ore_node.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        ore_node.set_editor_property("texture", ore_tex)
        _ue_connect_prop(mel, ore_node, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, errors, f"{mat_name}.AO")
        _ue_connect_prop(mel, ore_node, "G", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{mat_name}.Roughness")

        glow_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -420, 400)
        glow_mul.set_editor_property("const_b", 3.6)
        _ue_connect(mel, ore_node, "B", glow_mul, "A", errors, f"{mat_name}.GlowStrength")
        em_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 320)
        _ue_connect(mel, d_node, "RGB", em_mul, "A", errors, f"{mat_name}.EmColorA")
        _ue_connect(mel, glow_mul, "", em_mul, "B", errors, f"{mat_name}.EmColorB")
        _ue_connect_prop(mel, em_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{mat_name}.Emissive")

    compile_errs = list(mel.recompile_material(mat) or [])
    if compile_errs:
        errors.extend([f"{mat_name}: {e}" for e in compile_errs])
    unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
    if not errors:
        state[obj_path] = sig
    return mat, True, errors


CHAR_ORM_GRAPH_VERSION = "char-orm-v1"


def ue_ensure_pbr_orm_material(
    dest_path: str,
    mat_name: str,
    diffuse_tex: Any,
    normal_tex: Any,
    orm_tex: Any,
    state: dict[str, str],
    force: bool,
    tint_linear: tuple[float, float, float] | None = None,
    spare_finish_mask: bool = False,
    opacity_mask_threshold: tuple[str, float, float] | None = None,
) -> tuple[Any, bool, list[str]]:
    """Builds a true PBR ORM skeletal material (R=AO, G=Roughness, B=Metallic; NO emissive from B!).
    When spare_finish_mask=True, applies FinishMask vertex color tints (Ochre/Bronze/Skin/mixed/111 glow)
    and worn UV offset UV0 + Alpha * (0, -0.5) per art-source/soldiers/finish.py.
    When opacity_mask_threshold=(paramName, defaultVal, threshold) is set, sets BLEND_MASKED with (param > threshold)."""
    obj_path = f"{dest_path}/{mat_name}"
    sig = hashlib.sha256(
        json.dumps(
            {
                "v": CHAR_ORM_GRAPH_VERSION,
                "name": mat_name,
                "tint": list(tint_linear) if tint_linear else None,
                "spare_finish_mask": spare_finish_mask,
                "opacity_mask_threshold": list(opacity_mask_threshold) if opacity_mask_threshold else None,
                "has_d": diffuse_tex is not None,
                "has_n": normal_tex is not None,
                "has_orm": orm_tex is not None,
            },
            sort_keys=True,
        ).encode("utf-8")
    ).hexdigest()
    mel = unreal.MaterialEditingLibrary
    errors: list[str] = []

    existed = unreal.EditorAssetLibrary.does_asset_exist(obj_path)
    if existed and not force and state.get(obj_path) == sig:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        if mat is not None:
            mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
            compile_errs = list(mel.recompile_material(mat) or [])
            if compile_errs:
                errors.extend([f"{mat_name}: {e}" for e in compile_errs])
        return mat, False, errors

    if existed:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        mel.delete_all_material_expressions(mat)
    else:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        mat = asset_tools.create_asset(mat_name, dest_path, unreal.Material, unreal.MaterialFactoryNew())

    if mat is None:
        return None, False, [f"{mat_name}: Material konnte nicht erstellt werden"]

    mat.set_editor_property(
        "blend_mode",
        unreal.BlendMode.BLEND_MASKED if opacity_mask_threshold is not None else unreal.BlendMode.BLEND_OPAQUE,
    )
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)

    if opacity_mask_threshold is not None:
        param_nm, param_def, param_thr = opacity_mask_threshold
        sp = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -640, 560)
        sp.set_editor_property("parameter_name", param_nm)
        sp.set_editor_property("default_value", float(param_def))
        mc = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -360, 560)
        mc.set_editor_property("description", f"{param_nm}Mask")
        mc.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        mc.set_editor_property("code", f"return ({param_nm} > {float(param_thr):.4f}) ? 1.0 : 0.0;")
        ci_m = unreal.CustomInput()
        ci_m.set_editor_property("input_name", param_nm)
        mc.set_editor_property("inputs", [ci_m])
        _ue_connect(mel, sp, "", mc, param_nm, errors, f"{mat_name}.MaskParam")
        _ue_connect_prop(mel, mc, "", unreal.MaterialProperty.MP_OPACITY_MASK, errors, f"{mat_name}.OpacityMask")

    uv_expr = None
    vcol_expr = None
    if spare_finish_mask:
        uv0 = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1340, -120)
        vcol_expr = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -1340, -420)
        uv_wear = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -1080, -120)
        uv_wear.set_editor_property("description", "SpareWearUV")
        uv_wear.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        uv_wear.set_editor_property("code", "return UV + float2(0.0, -0.5) * WearA;")
        ci_u, ci_w = unreal.CustomInput(), unreal.CustomInput()
        ci_u.set_editor_property("input_name", "UV")
        ci_w.set_editor_property("input_name", "WearA")
        uv_wear.set_editor_property("inputs", [ci_u, ci_w])
        _ue_connect(mel, uv0, "", uv_wear, "UV", errors, f"{mat_name}.WearUV0")
        _ue_connect(mel, vcol_expr, "A", uv_wear, "WearA", errors, f"{mat_name}.WearA")
        uv_expr = uv_wear

    d_node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -760, -260)
    d_node.set_editor_property("parameter_name", "DiffuseTex")
    d_node.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    if diffuse_tex is not None:
        d_node.set_editor_property("texture", diffuse_tex)
    if uv_expr is not None:
        _ue_connect(mel, uv_expr, "", d_node, "UVs", errors, f"{mat_name}.DiffuseUV")

    if spare_finish_mask and vcol_expr is not None:
        tint_c = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -360, -320)
        tint_c.set_editor_property("description", "SpareFinishMaskTint")
        tint_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        tint_c.set_editor_property(
            "code",
            "float3 c = Raw;"
            "c = lerp(c, c * float3(0.94, 0.52, 0.085), Mask.r);"
            "c = lerp(c, c * float3(0.49, 0.32, 0.13), Mask.g);"
            "c = lerp(c, c * float3(2.54, 2.04, 1.74), Mask.b);"
            "if (distance(Mask, float3(1, 1, 0)) < 0.25) c = Raw * float3(0.875, 0.218, 0.061);"
            "if (distance(Mask, float3(1, 0, 1)) < 0.25) c = Raw * float3(0.049, 0.084, 0.183);"
            "if (distance(Mask, float3(0, 1, 1)) < 0.25) c = Raw * float3(0.114, 0.27, 0.68);"
            "if (distance(Mask, float3(1, 1, 1)) < 0.25) c = Raw * float3(1.0, 0.21, 0.023);"
            "return c;",
        )
        ci_r, ci_m = unreal.CustomInput(), unreal.CustomInput()
        ci_r.set_editor_property("input_name", "Raw")
        ci_m.set_editor_property("input_name", "Mask")
        tint_c.set_editor_property("inputs", [ci_r, ci_m])
        _ue_connect(mel, d_node, "RGB", tint_c, "Raw", errors, f"{mat_name}.TintRaw")
        _ue_connect(mel, vcol_expr, "RGB", tint_c, "Mask", errors, f"{mat_name}.TintMask")
        _ue_connect_prop(mel, tint_c, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{mat_name}.BaseColor")

        em_c = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -360, -100)
        em_c.set_editor_property("description", "SpareFinishMaskEmission")
        em_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        em_c.set_editor_property(
            "code",
            "return (distance(Mask, float3(1, 1, 1)) < 0.25) ? float3(2.05, 0.29, 0.021) : float3(0, 0, 0);",
        )
        ci_em = unreal.CustomInput()
        ci_em.set_editor_property("input_name", "Mask")
        em_c.set_editor_property("inputs", [ci_em])
        _ue_connect(mel, vcol_expr, "RGB", em_c, "Mask", errors, f"{mat_name}.EmMask")
        _ue_connect_prop(mel, em_c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{mat_name}.Emissive")
    elif tint_linear is not None:
        tint_vec = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -760, -480)
        tint_vec.set_editor_property("parameter_name", "TintLinear")
        tint_vec.set_editor_property(
            "default_value", unreal.LinearColor(float(tint_linear[0]), float(tint_linear[1]), float(tint_linear[2]), 1.0)
        )
        mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -420, -300)
        _ue_connect(mel, d_node, "RGB", mul, "A", errors, f"{mat_name}.TintA")
        _ue_connect(mel, tint_vec, "", mul, "B", errors, f"{mat_name}.TintB")
        _ue_connect_prop(mel, mul, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{mat_name}.BaseColor")
    else:
        _ue_connect_prop(mel, d_node, "RGB", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{mat_name}.BaseColor")

    if normal_tex is not None:
        n_node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -760, 40)
        n_node.set_editor_property("parameter_name", "NormalTex")
        n_node.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        n_node.set_editor_property("texture", normal_tex)
        if uv_expr is not None:
            _ue_connect(mel, uv_expr, "", n_node, "UVs", errors, f"{mat_name}.NormalUV")
        _ue_connect_prop(mel, n_node, "RGB", unreal.MaterialProperty.MP_NORMAL, errors, f"{mat_name}.Normal")

    if orm_tex is not None:
        orm_node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -760, 320)
        orm_node.set_editor_property("parameter_name", "ORMTex")
        orm_node.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        orm_node.set_editor_property("texture", orm_tex)
        if uv_expr is not None:
            _ue_connect(mel, uv_expr, "", orm_node, "UVs", errors, f"{mat_name}.ORMUV")
        _ue_connect_prop(mel, orm_node, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, errors, f"{mat_name}.AO")
        _ue_connect_prop(mel, orm_node, "G", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{mat_name}.Roughness")
        _ue_connect_prop(mel, orm_node, "B", unreal.MaterialProperty.MP_METALLIC, errors, f"{mat_name}.Metallic")

    mel.layout_material_expressions(mat)
    compile_errs = list(mel.recompile_material(mat) or [])
    if compile_errs:
        errors.extend([f"{mat_name}: {e}" for e in compile_errs])
    unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
    if not errors:
        state[obj_path] = sig
    return mat, True, errors


def ue_ensure_gauge_material(
    dest_path: str,
    mat_name: str,
    glow_rgb: tuple[float, float, float],
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool, list[str]]:
    """Builds a diegetic Health/Ammo gauge material with scalar parameter 'Fill' (0..1) per fieldkit.py::gauge."""
    obj_path = f"{dest_path}/{mat_name}"
    sig = hashlib.sha256(
        json.dumps({"v": CHAR_ORM_GRAPH_VERSION, "gauge": mat_name, "glow": list(glow_rgb)}, sort_keys=True).encode("utf-8")
    ).hexdigest()
    mel = unreal.MaterialEditingLibrary
    errors: list[str] = []

    existed = unreal.EditorAssetLibrary.does_asset_exist(obj_path)
    if existed and not force and state.get(obj_path) == sig:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        if mat is not None:
            mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
            compile_errs = list(mel.recompile_material(mat) or [])
            if compile_errs:
                errors.extend([f"{mat_name}: {e}" for e in compile_errs])
        return mat, False, errors

    if existed:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        mel.delete_all_material_expressions(mat)
    else:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        mat = asset_tools.create_asset(mat_name, dest_path, unreal.Material, unreal.MaterialFactoryNew())

    if mat is None:
        return None, False, [f"{mat_name}: Gauge-Material konnte nicht erstellt werden"]

    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)

    base_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -540, -200)
    base_c.set_editor_property("constant", unreal.LinearColor(0.009, 0.008, 0.009, 1.0))
    _ue_connect_prop(mel, base_c, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{mat_name}.BaseColor")

    rough_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -540, -40)
    rough_c.set_editor_property("r", 0.31)
    _ue_connect_prop(mel, rough_c, "", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{mat_name}.Roughness")

    uv0 = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -760, 140)
    fill_p = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -760, 260)
    fill_p.set_editor_property("parameter_name", "Fill")
    fill_p.set_editor_property("default_value", 1.0)
    glow_p = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -760, 380)
    glow_p.set_editor_property("parameter_name", "GlowColor")
    glow_p.set_editor_property(
        "default_value", unreal.LinearColor(float(glow_rgb[0]), float(glow_rgb[1]), float(glow_rgb[2]), 1.0)
    )

    em_c = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -360, 200)
    em_c.set_editor_property("description", "GaugeFillEmissive")
    em_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    em_c.set_editor_property(
        "code",
        "float lit = (UV.x < saturate(Fill)) ? 1.0 : 0.0;"
        "float wave = 0.78 + 0.44 * sin(UV.x * 19.0 + UV.y * 11.0);"
        "return Glow * (2.4 * wave * lit);",
    )
    in_g = []
    for nm in ("UV", "Fill", "Glow"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        in_g.append(ci)
    em_c.set_editor_property("inputs", in_g)
    _ue_connect(mel, uv0, "", em_c, "UV", errors, f"{mat_name}.UV")
    _ue_connect(mel, fill_p, "", em_c, "Fill", errors, f"{mat_name}.Fill")
    _ue_connect(mel, glow_p, "", em_c, "Glow", errors, f"{mat_name}.Glow")
    _ue_connect_prop(mel, em_c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{mat_name}.Emissive")

    mel.layout_material_expressions(mat)
    compile_errs = list(mel.recompile_material(mat) or [])
    if compile_errs:
        errors.extend([f"{mat_name}: {e}" for e in compile_errs])
    unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
    if not errors:
        state[obj_path] = sig
    return mat, True, errors


def ue_ensure_drone_sky_material(
    dest_path: str,
    mat_name: str,
    state: dict[str, str],
    force: bool,
) -> tuple[Any, bool, list[str]]:
    """Builds M_DCH_Sky for distant drone silhouettes: VertexColor RGB -> BaseColor, RGB*A*2.5 -> Emissive."""
    obj_path = f"{dest_path}/{mat_name}"
    sig = f"{CHAR_ORM_GRAPH_VERSION}:drone-sky:{mat_name}"
    mel = unreal.MaterialEditingLibrary
    errors: list[str] = []

    existed = unreal.EditorAssetLibrary.does_asset_exist(obj_path)
    if existed and not force and state.get(obj_path) == sig:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        if mat is not None:
            mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
            compile_errs = list(mel.recompile_material(mat) or [])
            if compile_errs:
                errors.extend([f"{mat_name}: {e}" for e in compile_errs])
        return mat, False, errors

    if existed:
        mat = unreal.EditorAssetLibrary.load_asset(obj_path)
        mel.delete_all_material_expressions(mat)
    else:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        mat = asset_tools.create_asset(mat_name, dest_path, unreal.Material, unreal.MaterialFactoryNew())

    if mat is None:
        return None, False, [f"{mat_name}: Material konnte nicht erstellt werden"]

    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    vcol = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -640, -160)
    _ue_connect_prop(mel, vcol, "RGB", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{mat_name}.BaseColor")

    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -640, 60)
    rough.set_editor_property("r", 0.55)
    _ue_connect_prop(mel, rough, "", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{mat_name}.Roughness")

    metal = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -640, 160)
    metal.set_editor_property("r", 0.15)
    _ue_connect_prop(mel, metal, "", unreal.MaterialProperty.MP_METALLIC, errors, f"{mat_name}.Metallic")

    em_mul_a = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, 260)
    _ue_connect(mel, vcol, "RGB", em_mul_a, "A", errors, f"{mat_name}.EmRGB")
    _ue_connect(mel, vcol, "A", em_mul_a, "B", errors, f"{mat_name}.EmA")
    em_gain = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 260)
    em_gain.set_editor_property("const_b", 2.5)
    _ue_connect(mel, em_mul_a, "", em_gain, "A", errors, f"{mat_name}.EmGain")
    _ue_connect_prop(mel, em_gain, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{mat_name}.Emissive")

    mel.layout_material_expressions(mat)
    compile_errs = list(mel.recompile_material(mat) or [])
    if compile_errs:
        errors.extend([f"{mat_name}: {e}" for e in compile_errs])
    unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
    if not errors:
        state[obj_path] = sig
    return mat, True, errors


def process_drone_sky_catalog_entry(
    entry: dict[str, Any],
    staging_root: pathlib.Path,
    project_content_dir: pathlib.Path,
    state: dict[str, str],
    force: bool,
) -> dict[str, Any]:
    """Imports distant drone silhouette meshes listed in himmel.json with shared M_DCH_Sky and no collision."""
    entry_id = entry["id"]
    src_dir = staging_root / entry_id / entry["sourceDir"]
    catalog_path = resolve_staged_file(staging_root, entry_id, entry["catalogJson"])
    catalog = load_json(catalog_path)
    dest = entry["destContentPath"]
    mat_name = str(catalog.get("material", entry.get("materialName", "M_DCH_Sky")))
    options = {**entry.get("importOptions", {}), "autoGenerateCollision": False, "vertexColorImport": "replace"}
    changed_count = 0
    mismatches: list[str] = []

    sky_mat = None
    if IN_UNREAL:
        sky_mat, m_changed, m_errs = ue_ensure_drone_sky_material(dest, mat_name, state, force)
        changed_count += int(m_changed)
        mismatches.extend(m_errs)

    mesh_rows: list[dict[str, Any]] = []
    for item in catalog.get("meshes", []):
        rel_mesh = str(item["mesh"])
        mfile = src_dir / rel_mesh
        asset_name = asset_name_from_file(mfile.name)
        expected_tris = int(item.get("triangles", 0))
        expected_bytes = int(item.get("bytes", 0))
        size_cm = item.get("size_cm", [0.0, 0.0, 0.0])
        height_cm = float(size_cm[2]) if len(size_cm) >= 3 else 0.0
        mrow: dict[str, Any] = {
            "asset": asset_name,
            "lods_soll": 1,
            "triangles_soll": expected_tris,
            "collision_soll": 0,
            "height_cm_soll": height_cm,
        }
        if not mfile.is_file():
            mrow["status"] = "MISSING_FILE"
            mismatches.append(f"Drohnen-Fernform fehlt: {rel_mesh}")
        else:
            actual_b, is_ptr = effective_file_size(mfile)
            if IN_UNREAL and is_ptr:
                mismatches.append(f"{rel_mesh} ist ein unaufgeloester Git-LFS-Pointer")
            elif expected_bytes > 0 and actual_b != expected_bytes:
                mismatches.append(f"Dateigroesse {rel_mesh}: Soll={expected_bytes} Ist={actual_b}")
            if IN_UNREAL:
                mesh, changed = ue_import_static_mesh(mfile, dest, options, state, force)
                changed_count += int(changed)
                if mesh is None:
                    mrow["status"] = "FAIL_IMPORT"
                    mismatches.append(f"Import fehlgeschlagen: {rel_mesh}")
                else:
                    if sky_mat is not None:
                        changed_count += int(ue_assign_mesh_materials(mesh, {mat_name: sky_mat}, sky_mat) > 0)
                    info = inspect_static_mesh(mesh, expected_tris, 1, 0, height_cm, 0)
                    mrow.update(info)
                    mrow["uasset_bytes"] = uasset_disk_bytes(project_content_dir, dest, asset_name)
                    if info["status"] != "OK":
                        mismatches.append(f"{asset_name}: {info['reason']}")
            else:
                mrow["status"] = "DRY_RUN_OK"
        mesh_rows.append(mrow)

    return {
        "id": entry_id,
        "label": entry["label"],
        "type": entry["type"],
        "source": f"{entry['sourceBranch']}@{entry['sourceCommit']}",
        "changed_assets": changed_count,
        "meshes": mesh_rows,
        "textures": [],
        "mismatches": mismatches,
        "status": "DRY_RUN_OK" if (not IN_UNREAL and not mismatches) else ("OK" if not mismatches else "MISMATCH"),
    }


def process_static_mesh_set_entry(
    entry: dict[str, Any],
    staging_root: pathlib.Path,
    project_content_dir: pathlib.Path,
    state: dict[str, str],
    force: bool,
) -> dict[str, Any]:
    """Imports a set of static meshes with optional _LOD1..N siblings from metadata JSON (e.g. BroodEgg02.json)."""
    entry_id = entry["id"]
    src_dir = staging_root / entry_id / entry["sourceDir"]
    meta_path = resolve_staged_file(staging_root, entry_id, entry["metadataJson"])
    meta = load_json(meta_path)
    dest = entry["destContentPath"]
    options = {**entry.get("importOptions", {}), "autoGenerateCollision": False}
    changed_count = 0
    mismatches: list[str] = []

    raw_meshes = meta.get("meshes", {})
    for fname, fmeta in sorted(raw_meshes.items()):
        fpath = src_dir / fname
        if not fpath.is_file():
            mismatches.append(f"StaticMesh-Datei fehlt: {fname}")
        else:
            actual_b, is_ptr = effective_file_size(fpath)
            expected_b = int(fmeta.get("bytes", 0))
            if IN_UNREAL and is_ptr:
                mismatches.append(f"{fname} ist ein unaufgeloester Git-LFS-Pointer")
            elif expected_b > 0 and actual_b != expected_b:
                mismatches.append(f"Dateigroesse {fname}: Soll={expected_b} Ist={actual_b}")

    mesh_rows: list[dict[str, Any]] = []
    for fname, fmeta in sorted(raw_meshes.items()):
        if "_LOD" in pathlib.Path(fname).stem:
            continue
        base_stem = pathlib.Path(fname).stem
        mfile = src_dir / fname
        lod_sibs = sorted(
            [src_dir / k for k in raw_meshes.keys() if pathlib.Path(k).stem.startswith(f"{base_stem}_LOD")]
        )
        expected_tris = int(fmeta.get("triangles", 0))
        expected_lods = 1 + len(lod_sibs)
        mrow: dict[str, Any] = {
            "asset": base_stem,
            "lods_soll": expected_lods,
            "triangles_soll": expected_tris,
            "collision_soll": 0,
            "height_cm_soll": 0.0,
        }
        if not mfile.is_file():
            mrow["status"] = "MISSING_FILE"
        elif IN_UNREAL:
            mesh, changed = ue_import_static_mesh(mfile, dest, options, state, force)
            changed_count += int(changed)
            if mesh is None:
                mrow["status"] = "FAIL_IMPORT"
                mismatches.append(f"Import fehlgeschlagen: {fname}")
            else:
                if lod_sibs:
                    sm_subsys = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
                    for lod_idx, lpath in enumerate(lod_sibs, start=1):
                        sm_subsys.import_lod(mesh, lod_idx, str(lpath))
                    unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
                info = inspect_static_mesh(mesh, expected_tris, expected_lods, 0, 0.0, 0)
                mrow.update(info)
                mrow["uasset_bytes"] = uasset_disk_bytes(project_content_dir, dest, base_stem)
                if info["status"] != "OK":
                    mismatches.append(f"{base_stem}: {info['reason']}")
        else:
            mrow["status"] = "DRY_RUN_OK"
        mesh_rows.append(mrow)

    return {
        "id": entry_id,
        "label": entry["label"],
        "type": entry["type"],
        "source": f"{entry['sourceBranch']}@{entry['sourceCommit']}",
        "changed_assets": changed_count,
        "meshes": mesh_rows,
        "textures": [],
        "mismatches": mismatches,
        "status": "DRY_RUN_OK" if (not IN_UNREAL and not mismatches) else ("OK" if not mismatches else "MISMATCH"),
    }


def ue_assign_skeletal_materials(sk_mesh: Any, material: Any) -> int:
    if sk_mesh is None or material is None:
        return 0
    slots = list(sk_mesh.get_editor_property("materials"))
    assigned = 0
    for slot in slots:
        if slot.get_editor_property("material_interface") != material:
            slot.set_editor_property("material_interface", material)
            assigned += 1
    if assigned > 0:
        sk_mesh.set_editor_property("materials", slots)
        unreal.EditorAssetLibrary.save_loaded_asset(sk_mesh, only_if_is_dirty=False)
    return assigned


def ue_assign_skeletal_materials_by_slot(
    sk_mesh: Any,
    materials_by_slot: dict[str, Any],
    default_material: Any = None,
) -> int:
    if sk_mesh is None:
        return 0
    slots = list(sk_mesh.get_editor_property("materials"))
    assigned = 0
    for slot in slots:
        slot_name = str(slot.get_editor_property("material_slot_name"))
        imported_name = str(slot.get_editor_property("imported_material_slot_name"))
        target = materials_by_slot.get(slot_name) or materials_by_slot.get(imported_name) or default_material
        if target is not None and slot.get_editor_property("material_interface") != target:
            slot.set_editor_property("material_interface", target)
            assigned += 1
    if assigned > 0:
        sk_mesh.set_editor_property("materials", slots)
        unreal.EditorAssetLibrary.save_loaded_asset(sk_mesh, only_if_is_dirty=False)
    return assigned


MATER_BUDGET_GRAPH_VERSION = "mater-budget-v1"


def _ue_make_mater_rim_expr(mel: Any, mat: Any, x: int, y: int, errors: list[str], label: str) -> Any:
    """Computes rim = 1 - pow(saturate(abs(dot(N, V))), 0.72) from MaterBudget.json."""
    n_ws = mel.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, x - 260, y - 40)
    v_ws = mel.create_material_expression(mat, unreal.MaterialExpressionCameraVector, x - 260, y + 60)
    custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    custom.set_editor_property("description", "MaterRim")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    custom.set_editor_property(
        "code",
        "return 1.0 - pow(saturate(abs(dot(normalize(N), normalize(V)))), 0.72);",
    )
    in_n = unreal.CustomInput()
    in_n.set_editor_property("input_name", "N")
    in_v = unreal.CustomInput()
    in_v.set_editor_property("input_name", "V")
    custom.set_editor_property("inputs", [in_n, in_v])
    _ue_connect(mel, n_ws, "", custom, "N", errors, f"{label}.rimN")
    _ue_connect(mel, v_ws, "", custom, "V", errors, f"{label}.rimV")
    return custom


def ue_ensure_mater_budget_materials(
    dest_path: str,
    budget_spec: dict[str, Any],
    textures_by_stem: dict[str, Any],
    state: dict[str, str],
    force: bool,
) -> tuple[dict[str, Any], int, list[str]]:
    """Builds the two economical Broodmother material sets (front + baked) from MaterBudget.json.
    Never builds the multi-layer translucent original set."""
    mel = unreal.MaterialEditingLibrary
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    errors: list[str] = []
    changed_count = 0
    built: dict[str, Any] = {}

    def open_or_create(mat_name: str, sig_payload: dict[str, Any]) -> tuple[Any, str, bool]:
        obj_path = f"{dest_path}/{mat_name}"
        sig = hashlib.sha256(
            json.dumps({"v": MATER_BUDGET_GRAPH_VERSION, "name": mat_name, **sig_payload}, sort_keys=True).encode("utf-8")
        ).hexdigest()
        existed = unreal.EditorAssetLibrary.does_asset_exist(obj_path)
        if existed and not force and state.get(obj_path) == sig:
            mat = unreal.EditorAssetLibrary.load_asset(obj_path)
            if mat is not None:
                mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
            return mat, sig, False
        if existed:
            mat = unreal.EditorAssetLibrary.load_asset(obj_path)
            mel.delete_all_material_expressions(mat)
        else:
            mat = asset_tools.create_asset(mat_name, dest_path, unreal.Material, unreal.MaterialFactoryNew())
        return mat, sig, True

    def finalize(mat: Any, mat_name: str, sig: str) -> None:
        nonlocal changed_count
        mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
        mel.layout_material_expressions(mat)
        compile_errs = list(mel.recompile_material(mat) or [])
        if compile_errs:
            errors.extend([f"{mat_name}: {e}" for e in compile_errs])
        else:
            unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
            state[f"{dest_path}/{mat_name}"] = sig
        changed_count += 1

    # 1. Seven opaque tiled organic silk materials (Ivory/Horn/Resin use _Solid names per MaterBudget overrides).
    silk_specs = [
        ("M_Silk_Ivory_Solid", "Ivory", "plate"),
        ("M_Silk_Horn_Solid", "Horn", "plate"),
        ("M_Silk_Membrane", "Membrane", "basic"),
        ("M_Silk_Amber", "Amber", "amber"),
        ("M_Silk_Eye", "Eye", "basic"),
        ("M_Silk_Pupil", "Pupil", "basic"),
        ("M_Silk_Resin_Solid", "Resin", "resin"),
    ]
    for mat_name, stock, mode in silk_specs:
        c_tex = textures_by_stem.get(f"T_Silk_{stock}_C")
        n_tex = textures_by_stem.get(f"T_Silk_{stock}_N")
        ore_tex = textures_by_stem.get(f"T_Silk_{stock}_ORE")
        mat, sig, dirty = open_or_create(mat_name, {"stock": stock, "mode": mode})
        if mat is None:
            errors.append(f"{mat_name}: Material konnte nicht erstellt werden")
            continue
        if dirty:
            mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
            mat.set_editor_property("two_sided", False)
            mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
            if c_tex is not None and ore_tex is not None:
                c_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, -240)
                c_smp.set_editor_property("texture", c_tex)
                c_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
                ore_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, 120)
                ore_smp.set_editor_property("texture", ore_tex)
                ore_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
                vcol = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -960, -520)

                base_hlsl = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -420, -260)
                base_hlsl.set_editor_property("description", f"Silk_{stock}_Base")
                base_hlsl.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                if mode == "plate":
                    code = (
                        "float3 b = C * WearRGB.r * AO;"
                        "b = lerp(b, b * float3(1.33, 1.40, 1.58), WearRGB.b);"
                        "b = lerp(b, b * float3(1.38, 1.21, 0.94), WearRGB.g);"
                        "b = lerp(b, b * float3(1.04, 0.79, 0.53), WearRGB.g);"
                        "return b;"
                    )
                elif mode == "resin":
                    code = (
                        "float3 b = C * WearRGB.r * AO;"
                        "return lerp(b, float3(1.0, 0.68, 0.18), WearA);"
                    )
                else:
                    code = "return C * WearRGB.r * AO;"
                base_hlsl.set_editor_property("code", code)
                in_specs = ["C", "WearRGB", "AO"] + (["WearA"] if mode == "resin" else [])
                cin_list = []
                for nm in in_specs:
                    ci = unreal.CustomInput()
                    ci.set_editor_property("input_name", nm)
                    cin_list.append(ci)
                base_hlsl.set_editor_property("inputs", cin_list)
                _ue_connect(mel, c_smp, "RGB", base_hlsl, "C", errors, f"{mat_name}.C")
                _ue_connect(mel, vcol, "RGB", base_hlsl, "WearRGB", errors, f"{mat_name}.WearRGB")
                _ue_connect(mel, ore_smp, "R", base_hlsl, "AO", errors, f"{mat_name}.AO")
                if mode == "resin":
                    _ue_connect(mel, vcol, "A", base_hlsl, "WearA", errors, f"{mat_name}.WearA")

                _ue_connect_prop(mel, base_hlsl, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{mat_name}.BaseColor")
                _ue_connect_prop(mel, ore_smp, "G", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{mat_name}.Roughness")
                _ue_connect_prop(mel, ore_smp, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, errors, f"{mat_name}.AOOut")
                if mode == "amber":
                    em = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -140, 140)
                    em.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                    em.set_editor_property("code", "return B * Glow * 0.84;")
                    ci_b, ci_g = unreal.CustomInput(), unreal.CustomInput()
                    ci_b.set_editor_property("input_name", "B")
                    ci_g.set_editor_property("input_name", "Glow")
                    em.set_editor_property("inputs", [ci_b, ci_g])
                    _ue_connect(mel, base_hlsl, "", em, "B", errors, f"{mat_name}.EmB")
                    _ue_connect(mel, ore_smp, "B", em, "Glow", errors, f"{mat_name}.EmG")
                    _ue_connect_prop(mel, em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{mat_name}.Emissive")
                elif mode == "resin":
                    em = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -140, 140)
                    em.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                    em.set_editor_property("code", "return B * (0.034 + 0.83 * WearA);")
                    ci_b, ci_a = unreal.CustomInput(), unreal.CustomInput()
                    ci_b.set_editor_property("input_name", "B")
                    ci_a.set_editor_property("input_name", "WearA")
                    em.set_editor_property("inputs", [ci_b, ci_a])
                    _ue_connect(mel, base_hlsl, "", em, "B", errors, f"{mat_name}.EmB")
                    _ue_connect(mel, vcol, "A", em, "WearA", errors, f"{mat_name}.EmA")
                    _ue_connect_prop(mel, em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{mat_name}.Emissive")
            if n_tex is not None:
                n_smp = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -640, 420)
                n_smp.set_editor_property("texture", n_tex)
                n_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
                _ue_connect_prop(mel, n_smp, "RGB", unreal.MaterialProperty.MP_NORMAL, errors, f"{mat_name}.Normal")
            finalize(mat, mat_name, sig)
        built[mat_name] = mat

    lace_tex = textures_by_stem.get("T_Mater_Lace")
    clutch_tex = textures_by_stem.get("T_Mater_Clutch")

    # 2. M_Mater_Capsule_Solid (Opaque, glowing egg capsules driven by Wear.a + rim)
    cap_mat, cap_sig, cap_dirty = open_or_create("M_Mater_Capsule_Solid", {"spec": budget_spec.get("M_Mater_Capsule_Solid", {})})
    if cap_mat is not None:
        if cap_dirty:
            cap_mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
            cap_mat.set_editor_property("two_sided", False)
            vcol = mel.create_material_expression(cap_mat, unreal.MaterialExpressionVertexColor, -920, -240)
            rim = _ue_make_mater_rim_expr(mel, cap_mat, -600, 60, errors, "M_Mater_Capsule_Solid")
            base_c = mel.create_material_expression(cap_mat, unreal.MaterialExpressionCustom, -280, -180)
            base_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
            base_c.set_editor_property(
                "code",
                "float3 body = lerp(float3(0.054, 0.014, 0.004), float3(1.0, 0.39, 0.009), WearA);"
                "return lerp(body, float3(0.52, 0.22, 0.053), Rim);",
            )
            ci_a, ci_r = unreal.CustomInput(), unreal.CustomInput()
            ci_a.set_editor_property("input_name", "WearA")
            ci_r.set_editor_property("input_name", "Rim")
            base_c.set_editor_property("inputs", [ci_a, ci_r])
            _ue_connect(mel, vcol, "A", base_c, "WearA", errors, "Capsule.WearA")
            _ue_connect(mel, rim, "", base_c, "Rim", errors, "Capsule.Rim")
            _ue_connect_prop(mel, base_c, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, "Capsule.BaseColor")

            em_c = mel.create_material_expression(cap_mat, unreal.MaterialExpressionCustom, -20, 40)
            em_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
            em_c.set_editor_property("code", "return Base * (0.42 + 1.21 * WearA);")
            ci_b, ci_a2 = unreal.CustomInput(), unreal.CustomInput()
            ci_b.set_editor_property("input_name", "Base")
            ci_a2.set_editor_property("input_name", "WearA")
            em_c.set_editor_property("inputs", [ci_b, ci_a2])
            _ue_connect(mel, base_c, "", em_c, "Base", errors, "Capsule.EmBase")
            _ue_connect(mel, vcol, "A", em_c, "WearA", errors, "Capsule.EmWearA")
            _ue_connect_prop(mel, em_c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, "Capsule.Emissive")

            if lace_tex is not None:
                l_smp = mel.create_material_expression(cap_mat, unreal.MaterialExpressionTextureSample, -620, 280)
                l_smp.set_editor_property("texture", lace_tex)
                l_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
                r_c = mel.create_material_expression(cap_mat, unreal.MaterialExpressionCustom, -240, 280)
                r_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
                r_c.set_editor_property("code", "return 0.108 + 0.19 * LaceG;")
                ci_lg = unreal.CustomInput()
                ci_lg.set_editor_property("input_name", "LaceG")
                r_c.set_editor_property("inputs", [ci_lg])
                _ue_connect(mel, l_smp, "G", r_c, "LaceG", errors, "Capsule.LaceG")
                _ue_connect_prop(mel, r_c, "", unreal.MaterialProperty.MP_ROUGHNESS, errors, "Capsule.Roughness")
            finalize(cap_mat, "M_Mater_Capsule_Solid", cap_sig)
        built["M_Mater_Capsule_Solid"] = cap_mat

    # 3. M_Mater_Veil_Front (Default preset: single-sided Translucent skin only)
    vf_mat, vf_sig, vf_dirty = open_or_create("M_Mater_Veil_Front", {"spec": budget_spec.get("M_Mater_Veil_Front", {})})
    if vf_mat is not None:
        if vf_dirty:
            vf_mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
            vf_mat.set_editor_property("two_sided", False)
            vf_mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
            rim = _ue_make_mater_rim_expr(mel, vf_mat, -560, 140, errors, "M_Mater_Veil_Front")
            if lace_tex is not None:
                l_smp = mel.create_material_expression(vf_mat, unreal.MaterialExpressionTextureSample, -920, -140)
                l_smp.set_editor_property("texture", lace_tex)
                l_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)

                base_c = mel.create_material_expression(vf_mat, unreal.MaterialExpressionCustom, -260, -200)
                base_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                base_c.set_editor_property("code", "return lerp(float3(0.118, 0.075, 0.043), float3(0.85, 0.77, 0.57), LaceR);")
                ci_lr = unreal.CustomInput()
                ci_lr.set_editor_property("input_name", "LaceR")
                base_c.set_editor_property("inputs", [ci_lr])
                _ue_connect(mel, l_smp, "R", base_c, "LaceR", errors, "VeilFront.BaseLaceR")
                _ue_connect_prop(mel, base_c, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, "VeilFront.BaseColor")

                r_c = mel.create_material_expression(vf_mat, unreal.MaterialExpressionCustom, -260, -40)
                r_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
                r_c.set_editor_property("code", "return 0.108 + 0.19 * LaceG;")
                ci_lg = unreal.CustomInput()
                ci_lg.set_editor_property("input_name", "LaceG")
                r_c.set_editor_property("inputs", [ci_lg])
                _ue_connect(mel, l_smp, "G", r_c, "LaceG", errors, "VeilFront.RoughLaceG")
                _ue_connect_prop(mel, r_c, "", unreal.MaterialProperty.MP_ROUGHNESS, errors, "VeilFront.Roughness")

                op_c = mel.create_material_expression(vf_mat, unreal.MaterialExpressionCustom, -260, 140)
                op_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
                op_c.set_editor_property("code", "return saturate(0.27 + 0.285 * LaceG + 0.59 * LaceR + 0.59 * Rim);")
                ci_r1, ci_g1, ci_rm = unreal.CustomInput(), unreal.CustomInput(), unreal.CustomInput()
                ci_r1.set_editor_property("input_name", "LaceR")
                ci_g1.set_editor_property("input_name", "LaceG")
                ci_rm.set_editor_property("input_name", "Rim")
                op_c.set_editor_property("inputs", [ci_r1, ci_g1, ci_rm])
                _ue_connect(mel, l_smp, "R", op_c, "LaceR", errors, "VeilFront.OpLaceR")
                _ue_connect(mel, l_smp, "G", op_c, "LaceG", errors, "VeilFront.OpLaceG")
                _ue_connect(mel, rim, "", op_c, "Rim", errors, "VeilFront.OpRim")
                _ue_connect_prop(mel, op_c, "", unreal.MaterialProperty.MP_OPACITY, errors, "VeilFront.Opacity")
            finalize(vf_mat, "M_Mater_Veil_Front", vf_sig)
        built["M_Mater_Veil_Front"] = vf_mat

    # 4. M_Mater_Veil_Baked (Opaque preset for low graphics / distance using T_Mater_Clutch.png)
    vb_spec = budget_spec.get("M_Mater_Veil_Baked", {})
    vb_mat, vb_sig, vb_dirty = open_or_create("M_Mater_Veil_Baked", {"spec": vb_spec})
    if vb_mat is not None:
        if vb_dirty:
            vb_mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
            vb_mat.set_editor_property("two_sided", False)
            rim = _ue_make_mater_rim_expr(mel, vb_mat, -640, 240, errors, "M_Mater_Veil_Baked")
            if lace_tex is not None and clutch_tex is not None:
                l_smp = mel.create_material_expression(vb_mat, unreal.MaterialExpressionTextureSample, -980, -180)
                l_smp.set_editor_property("texture", lace_tex)
                l_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)

                uv0 = mel.create_material_expression(vb_mat, unreal.MaterialExpressionTextureCoordinate, -1380, 120)
                uv_scale = float(vb_spec.get("ue_uv0_scale", 0.5))
                uv_add = vb_spec.get("ue_uv0_add", [-0.2012, 0.976])
                uv_xform = mel.create_material_expression(vb_mat, unreal.MaterialExpressionCustom, -1180, 120)
                uv_xform.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
                uv_xform.set_editor_property(
                    "code",
                    f"return UV * {uv_scale:.9f} + float2({float(uv_add[0]):.9f}, {float(uv_add[1]):.9f});",
                )
                ci_uv = unreal.CustomInput()
                ci_uv.set_editor_property("input_name", "UV")
                uv_xform.set_editor_property("inputs", [ci_uv])
                _ue_connect(mel, uv0, "", uv_xform, "UV", errors, "VeilBaked.UV")

                cl_smp = mel.create_material_expression(vb_mat, unreal.MaterialExpressionTextureSample, -940, 120)
                cl_smp.set_editor_property("texture", clutch_tex)
                cl_smp.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
                _ue_connect(mel, uv_xform, "", cl_smp, "UVs", errors, "VeilBaked.ClutchUV")

                base_c = mel.create_material_expression(vb_mat, unreal.MaterialExpressionCustom, -260, -160)
                base_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                base_c.set_editor_property(
                    "code",
                    "float op = saturate(0.27 + 0.285 * LaceG + 0.59 * LaceR + 0.59 * Rim);"
                    "float3 veilBase = lerp(float3(0.118, 0.075, 0.043), float3(0.85, 0.77, 0.57), LaceR);"
                    "float3 clutchCol = lerp(float3(0.038, 0.015, 0.008), float3(0.73, 0.21, 0.028), ClutchR);"
                    "return lerp(clutchCol, veilBase, op);",
                )
                in_b = []
                for nm in ("LaceR", "LaceG", "ClutchR", "Rim"):
                    ci = unreal.CustomInput()
                    ci.set_editor_property("input_name", nm)
                    in_b.append(ci)
                base_c.set_editor_property("inputs", in_b)
                _ue_connect(mel, l_smp, "R", base_c, "LaceR", errors, "VeilBaked.BLaceR")
                _ue_connect(mel, l_smp, "G", base_c, "LaceG", errors, "VeilBaked.BLaceG")
                _ue_connect(mel, cl_smp, "R", base_c, "ClutchR", errors, "VeilBaked.BClutchR")
                _ue_connect(mel, rim, "", base_c, "Rim", errors, "VeilBaked.BRim")
                _ue_connect_prop(mel, base_c, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, "VeilBaked.BaseColor")

                em_c = mel.create_material_expression(vb_mat, unreal.MaterialExpressionCustom, -260, 80)
                em_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                em_c.set_editor_property(
                    "code",
                    "float op = saturate(0.27 + 0.285 * LaceG + 0.59 * LaceR + 0.59 * Rim);"
                    "return float3(2.1, 0.71, 0.06) * ClutchR * (1.0 - op);",
                )
                in_e = []
                for nm in ("LaceR", "LaceG", "ClutchR", "Rim"):
                    ci = unreal.CustomInput()
                    ci.set_editor_property("input_name", nm)
                    in_e.append(ci)
                em_c.set_editor_property("inputs", in_e)
                _ue_connect(mel, l_smp, "R", em_c, "LaceR", errors, "VeilBaked.ELaceR")
                _ue_connect(mel, l_smp, "G", em_c, "LaceG", errors, "VeilBaked.ELaceG")
                _ue_connect(mel, cl_smp, "R", em_c, "ClutchR", errors, "VeilBaked.EClutchR")
                _ue_connect(mel, rim, "", em_c, "Rim", errors, "VeilBaked.ERim")
                _ue_connect_prop(mel, em_c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, "VeilBaked.Emissive")

                r_c = mel.create_material_expression(vb_mat, unreal.MaterialExpressionCustom, -260, 300)
                r_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
                r_c.set_editor_property("code", "return 0.108 + 0.19 * LaceG;")
                ci_lg = unreal.CustomInput()
                ci_lg.set_editor_property("input_name", "LaceG")
                r_c.set_editor_property("inputs", [ci_lg])
                _ue_connect(mel, l_smp, "G", r_c, "LaceG", errors, "VeilBaked.RLaceG")
                _ue_connect_prop(mel, r_c, "", unreal.MaterialProperty.MP_ROUGHNESS, errors, "VeilBaked.Roughness")
            finalize(vb_mat, "M_Mater_Veil_Baked", vb_sig)
        built["M_Mater_Veil_Baked"] = vb_mat

    # 5. Three opaque interior materials (Larva, Filament, Heart) per glaze.py
    simple_specs = [
        ("M_Mater_Larva", (0.047, 0.012, 0.004), 0.37, None),
        ("M_Mater_Filament", (0.79, 0.707, 0.524), 0.31, None),
        ("M_Mater_Heart", (0.74, 0.152, 0.004), 0.29, (1.82, 0.5824, 0.00364)),
    ]
    for mat_name, base_rgb, rough_val, em_rgb in simple_specs:
        mat, sig, dirty = open_or_create(mat_name, {"base": base_rgb, "rough": rough_val, "em": em_rgb})
        if mat is None:
            continue
        if dirty:
            mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
            mat.set_editor_property("two_sided", False)
            c3 = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -360, -120)
            c3.set_editor_property("constant", unreal.LinearColor(base_rgb[0], base_rgb[1], base_rgb[2], 1.0))
            _ue_connect_prop(mel, c3, "", unreal.MaterialProperty.MP_BASE_COLOR, errors, f"{mat_name}.BaseColor")
            rc = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -360, 40)
            rc.set_editor_property("r", rough_val)
            _ue_connect_prop(mel, rc, "", unreal.MaterialProperty.MP_ROUGHNESS, errors, f"{mat_name}.Roughness")
            if em_rgb is not None:
                ec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -360, 160)
                ec.set_editor_property("constant", unreal.LinearColor(em_rgb[0], em_rgb[1], em_rgb[2], 1.0))
                _ue_connect_prop(mel, ec, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, errors, f"{mat_name}.Emissive")
            finalize(mat, mat_name, sig)
        built[mat_name] = mat

    return built, changed_count, errors


def ue_count_unassigned_material_slots(mesh: Any) -> int:
    if mesh is None:
        return 0
    slots = list(mesh.get_editor_property("static_materials"))
    return sum(1 for s in slots if s.get_editor_property("material_interface") is None)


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
    soll_w, soll_h = read_png_size(src_file)
    if not IN_UNREAL or tex is None:
        return {
            "asset": asset_name_from_file(src_file.name),
            "role": role,
            "source_bytes": src_file.stat().st_size if src_file.is_file() else 0,
            "size_soll": [soll_w, soll_h],
            "expected_srgb": expected_srgb,
            "expected_flip_green": expected_flip,
            "status": "DRY_RUN" if not IN_UNREAL else "FAIL_MISSING",
        }
    actual_srgb = bool(tex.get_editor_property("srgb"))
    actual_flip = bool(tex.get_editor_property("flip_green_channel"))
    # Read real imported source size (blueprint_get_size_x can return 32 during async DDC streaming in commandlet mode).
    size_x = 0
    size_y = 0
    try:
        imp_size = tex.get_editor_property("imported_size")
        size_x = int(getattr(imp_size, "x", 0))
        size_y = int(getattr(imp_size, "y", 0))
    except Exception:
        pass
    if size_x <= 0 or size_y <= 0:
        size_x = int(tex.blueprint_get_size_x())
        size_y = int(tex.blueprint_get_size_y())
    size_ok = (size_x == soll_w and size_y == soll_h) if (soll_w > 0 and soll_h > 0) else (size_x > 0 and size_y > 0)
    ok = (actual_srgb == expected_srgb) and (role != "normal" or actual_flip == expected_flip) and size_ok
    return {
        "asset": asset_name_from_file(src_file.name),
        "role": role,
        "source_bytes": src_file.stat().st_size,
        "uasset_bytes": disk_bytes,
        "size_soll": [soll_w, soll_h],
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
    tex_by_role: dict[str, Any] = {}
    tex_by_stem: dict[str, Any] = {}
    tex_dest_dir = dest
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
            if tex is not None:
                tex_by_role[tspec["role"]] = tex
                tex_by_stem[asset_name_from_file(tfile.name)] = tex
                tex_dest_dir = tspec["destContentPath"]
        t_bytes = uasset_disk_bytes(project_content_dir, tspec["destContentPath"], asset_name_from_file(tfile.name)) if IN_UNREAL else 0
        tinfo = inspect_texture(tex, tspec, tfile, t_bytes)
        tex_results.append(tinfo)
        if tinfo["status"] not in ("OK", "DRY_RUN"):
            mismatches.append(f"Textur {tinfo['asset']}: {tinfo['status']}")

    char_material = None
    slot_materials: dict[str, Any] = {}
    mat_name = str(entry.get("materialName", "M_Beetle"))
    mat_profile = str(entry.get("materialProfile", "")).strip().lower()
    budget_rel = entry.get("materialBudgetJson")
    if budget_rel:
        budget_path = resolve_staged_file(staging_root, entry_id, budget_rel)
        if not budget_path.is_file():
            mismatches.append(f"Material-Budget fehlt: {budget_rel}")
        else:
            budget_spec = load_json(budget_path)
            preset = str(entry.get("materialBudgetPreset", "front"))
            overrides_map = budget_spec.get("overrides", {})
            for req_preset in ("front", "baked"):
                if req_preset not in overrides_map:
                    mismatches.append(f"Material-Budget {budget_rel} fehlt Preset '{req_preset}'")
            if IN_UNREAL and preset in overrides_map:
                built_mats, m_changed, m_errs = ue_ensure_mater_budget_materials(
                    tex_dest_dir, budget_spec, tex_by_stem, state, force
                )
                changed_count += int(m_changed)
                mismatches.extend(m_errs)
                preset_ov = overrides_map[preset]
                for slot_name in budget_spec.get("slots", []):
                    target_name = str(preset_ov.get(slot_name, slot_name))
                    if target_name in built_mats:
                        slot_materials[slot_name] = built_mats[target_name]
    elif mat_profile == "spare_orm":
        if IN_UNREAL and "diffuse" in tex_by_role:
            m_spare, ch1, er1 = ue_ensure_pbr_orm_material(
                tex_dest_dir,
                mat_name,
                tex_by_role.get("diffuse"),
                tex_by_role.get("normal"),
                tex_by_role.get("mask_linear"),
                state,
                force,
                spare_finish_mask=True,
            )
            m_health, ch2, er2 = ue_ensure_gauge_material(
                tex_dest_dir, "M_Health", (0.13, 0.74, 0.72), state, force
            )
            m_ochre, ch3, er3 = ue_ensure_pbr_orm_material(
                tex_dest_dir,
                "M_Spare_Ochre",
                tex_by_role.get("diffuse"),
                tex_by_role.get("normal"),
                tex_by_role.get("mask_linear"),
                state,
                force,
                tint_linear=(0.94, 0.52, 0.085),
            )
            m_bronze, ch4, er4 = ue_ensure_pbr_orm_material(
                tex_dest_dir,
                "M_Spare_Bronze",
                tex_by_role.get("diffuse"),
                tex_by_role.get("normal"),
                tex_by_role.get("mask_linear"),
                state,
                force,
                tint_linear=(0.49, 0.32, 0.13),
            )
            changed_count += int(ch1) + int(ch2) + int(ch3) + int(ch4)
            mismatches.extend(er1 + er2 + er3 + er4)
            for k, v in (
                (mat_name, m_spare),
                ("Spare", m_spare),
                ("M_Health", m_health),
                ("Health", m_health),
                ("Ochre", m_ochre),
                ("M_Ochre", m_ochre),
                ("Bronze", m_bronze),
                ("M_Bronze", m_bronze),
            ):
                if v is not None:
                    slot_materials[k] = v
    elif mat_profile == "field_orm":
        if IN_UNREAL and "diffuse" in tex_by_role:
            gauge_slot = str(entry.get("gaugeSlot", "M_Ammo_Rifle"))
            m_field, ch1, er1 = ue_ensure_pbr_orm_material(
                tex_dest_dir,
                mat_name,
                tex_by_role.get("diffuse"),
                tex_by_role.get("normal"),
                tex_by_role.get("mask_linear"),
                state,
                force,
            )
            m_ammo, ch2, er2 = ue_ensure_gauge_material(
                tex_dest_dir, gauge_slot, (1.0, 0.068, 0.012), state, force
            )
            m_ochre, ch3, er3 = ue_ensure_pbr_orm_material(
                tex_dest_dir,
                f"{mat_name}_Ochre",
                tex_by_role.get("diffuse"),
                tex_by_role.get("normal"),
                tex_by_role.get("mask_linear"),
                state,
                force,
                tint_linear=(0.94, 0.52, 0.085),
            )
            m_bronze, ch4, er4 = ue_ensure_pbr_orm_material(
                tex_dest_dir,
                f"{mat_name}_Bronze",
                tex_by_role.get("diffuse"),
                tex_by_role.get("normal"),
                tex_by_role.get("mask_linear"),
                state,
                force,
                tint_linear=(0.49, 0.32, 0.13),
            )
            changed_count += int(ch1) + int(ch2) + int(ch3) + int(ch4)
            mismatches.extend(er1 + er2 + er3 + er4)
            gauge_short = gauge_slot[2:] if gauge_slot.startswith("M_") else gauge_slot
            for k, v in (
                (mat_name, m_field),
                ("Field", m_field),
                (gauge_slot, m_ammo),
                (gauge_short, m_ammo),
                ("Ochre", m_ochre),
                ("M_Ochre", m_ochre),
                ("Bronze", m_bronze),
                ("M_Bronze", m_bronze),
            ):
                if v is not None:
                    slot_materials[k] = v
    elif mat_profile == "multi_orm":
        if IN_UNREAL:
            # Group shared stock textures by base slot name (e.g. T_Stock_Steel_C/N/ORM -> Steel, T_P2_Amber_C/N/ORM -> Amber).
            grouped: dict[str, dict[str, Any]] = {}
            for stem, tex in tex_by_stem.items():
                parts = stem.rsplit("_", 1)
                if len(parts) != 2:
                    continue
                prefix, chan = parts[0], parts[1].upper()
                slot_key = prefix.rsplit("_", 1)[-1]
                grouped.setdefault(slot_key, {})[chan] = tex
            for slot_key, maps in sorted(grouped.items()):
                if "C" not in maps:
                    continue
                m_slot, ch_s, er_s = ue_ensure_pbr_orm_material(
                    tex_dest_dir,
                    f"M_{entry_id}_{slot_key}",
                    maps.get("C"),
                    maps.get("N"),
                    maps.get("ORM"),
                    state,
                    force,
                )
                changed_count += int(ch_s)
                mismatches.extend(er_s)
                if m_slot is not None:
                    slot_materials[slot_key] = m_slot
                    slot_materials[f"M_{slot_key}"] = m_slot
            gauge_slot = str(entry.get("gaugeSlot", "")).strip()
            if gauge_slot:
                m_ammo, ch_g, er_g = ue_ensure_gauge_material(
                    tex_dest_dir, gauge_slot, (1.0, 0.068, 0.012), state, force
                )
                changed_count += int(ch_g)
                mismatches.extend(er_g)
                if m_ammo is not None:
                    gauge_short = gauge_slot[2:] if gauge_slot.startswith("M_") else gauge_slot
                    slot_materials[gauge_slot] = m_ammo
                    slot_materials[gauge_short] = m_ammo
            # Optional story-mark masked material (e.g. Patience M_Patience_Eighth visible at StoryMarks > 7.5)
            story_sw = meta.get("story_switch")
            if isinstance(story_sw, dict) and story_sw.get("material"):
                sw_mat_name = str(story_sw["material"])
                sw_param = str(story_sw.get("parameter", "StoryMarks"))
                sw_def = float(story_sw.get("default", 7.0))
                sw_surf = (meta.get("surface") or {}).get("materials", {}).get(sw_mat_name, {})
                sw_tile = str(sw_surf.get("tile", "Steel"))
                sw_tint_raw = sw_surf.get("tint")
                sw_tint = (
                    (float(sw_tint_raw[0]), float(sw_tint_raw[1]), float(sw_tint_raw[2]))
                    if isinstance(sw_tint_raw, list) and len(sw_tint_raw) >= 3
                    else None
                )
                sw_maps = grouped.get(sw_tile, {})
                m_story, ch_st, er_st = ue_ensure_pbr_orm_material(
                    tex_dest_dir,
                    sw_mat_name,
                    sw_maps.get("C"),
                    sw_maps.get("N"),
                    sw_maps.get("ORM"),
                    state,
                    force,
                    tint_linear=sw_tint,
                    opacity_mask_threshold=(sw_param, sw_def, 7.5),
                )
                changed_count += int(ch_st)
                mismatches.extend(er_st)
                if m_story is not None:
                    slot_materials[sw_mat_name] = m_story
    elif mat_profile == "beetle" or (not mat_profile and mat_name == "M_Beetle"):
        if IN_UNREAL and "diffuse" in tex_by_role:
            char_material, m_changed, m_errs = ue_ensure_beetle_material(
                tex_dest_dir,
                mat_name,
                tex_by_role.get("diffuse"),
                tex_by_role.get("normal"),
                tex_by_role.get("mask_linear"),
                state,
                force,
            )
            changed_count += int(m_changed)
            mismatches.extend(m_errs)

    # 2. Source byte verification from JSON files_bytes / fbx_bytes / bytes (e.g. Ovid.json)
    files_bytes: dict[str, Any] = {}
    if isinstance(meta.get("files_bytes"), dict):
        files_bytes.update(meta["files_bytes"])
    if isinstance(meta.get("fbx_bytes"), dict):
        files_bytes.update(meta["fbx_bytes"])
    if isinstance(meta.get("bytes"), dict):
        files_bytes.update(meta["bytes"])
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

    # 3. Skeletal Mesh + LODs (unified across Beetle_Runner, Porter_02, Rescue, Spare, Rifle, Pistol, Mater, Shepherd02)
    sk_file = src_dir / entry["skeletalMesh"]
    lod_files = [src_dir / lf for lf in entry.get("lodFiles", [])]
    if "bones" in meta:
        expected_bones = int(meta["bones"])
    elif isinstance(meta.get("hinges_cm"), dict):
        expected_bones = len(meta["hinges_cm"])
    else:
        expected_bones = 0
    expected_root = str(entry.get("expectedRootBone", "root"))
    expected_lods: dict[str, int] = {}
    skeletal_lod_part = str(entry.get("skeletalLodPart") or meta.get("leader") or "").strip()
    if isinstance(meta.get("total"), (int, float)) and "LOD0" not in meta.get("lods", {}):
        expected_lods["LOD0"] = int(meta["total"])
    elif isinstance(meta.get("triangles"), dict) and "LOD0" not in meta.get("lods", {}):
        expected_lods["LOD0"] = sum(int(tv) for tv in meta["triangles"].values() if isinstance(tv, (int, float)))
    for k, v in meta.get("lods", {}).items():
        lk = k if str(k).startswith("LOD") else f"LOD{k}"
        if isinstance(v, (int, float)):
            expected_lods[lk] = int(v)
        elif isinstance(v, dict):
            if skeletal_lod_part and isinstance(v.get("parts"), dict) and isinstance(v["parts"].get(skeletal_lod_part), dict):
                part_tris = v["parts"][skeletal_lod_part].get("triangles")
                if isinstance(part_tris, (int, float)):
                    expected_lods[lk] = int(part_tris)
                    continue
            if isinstance(v.get("total"), (int, float)):
                expected_lods[lk] = int(v["total"])
            elif isinstance(v.get("triangles"), (int, float)):
                expected_lods[lk] = int(v["triangles"])
            elif isinstance(v.get("triangles"), dict):
                expected_lods[lk] = sum(int(x) for x in v["triangles"].values() if isinstance(x, (int, float)))
            else:
                expected_lods[lk] = sum(int(tv) for tv in v.values() if isinstance(tv, (int, float)))

    expected_material_slots: list[str] = []
    raw_mslots = meta.get("material_slots")
    if isinstance(raw_mslots, dict):
        seen_ms: set[str] = set()
        for slot_vals in raw_mslots.values():
            if isinstance(slot_vals, list):
                for s in slot_vals:
                    ss = str(s)
                    if ss not in seen_ms:
                        seen_ms.add(ss)
                        expected_material_slots.append(ss)
    elif isinstance(raw_mslots, list):
        expected_material_slots = [str(s) for s in raw_mslots]

    sk_mesh = None
    skeleton = None
    bone_names: set[str] = set()
    sk_report: dict[str, Any] = {
        "asset": asset_name_from_file(sk_file.name),
        "bones_soll": expected_bones,
        "root_bone_soll": expected_root,
        "lods_soll": expected_lods,
        "material_slots_soll": expected_material_slots,
    }
    if IN_UNREAL:
        ext_skel = None
        ext_skel_path = str(entry.get("sharedSkeletonAsset", "")).strip()
        if ext_skel_path and unreal.EditorAssetLibrary.does_asset_exist(ext_skel_path):
            ext_skel = unreal.EditorAssetLibrary.load_asset(ext_skel_path)
        sk_mesh, changed = ue_import_skeletal_mesh(sk_file, lod_files, dest, options, state, force, shared_skeleton=ext_skel)
        changed_count += int(changed)
        if sk_mesh is None:
            mismatches.append(f"SkeletalMesh Import fehlgeschlagen: {sk_file.name}")
            sk_report["status"] = "FAIL_IMPORT"
        else:
            if slot_materials:
                changed_count += int(ue_assign_skeletal_materials_by_slot(sk_mesh, slot_materials, None) > 0)
            elif char_material is not None:
                changed_count += int(ue_assign_skeletal_materials(sk_mesh, char_material) > 0)
            if expected_material_slots:
                actual_slots = {
                    str(s.get_editor_property("material_slot_name"))
                    for s in list(sk_mesh.get_editor_property("materials"))
                } | {
                    str(s.get_editor_property("imported_material_slot_name"))
                    for s in list(sk_mesh.get_editor_property("materials"))
                }
                missing_slots = [ms for ms in expected_material_slots if ms not in actual_slots]
                if missing_slots:
                    mismatches.append(f"Fehlende Materialplaetze: {missing_slots}")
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
            check_ground = bool(entry.get("checkGroundContact", True))
            max_ground_gap_cm = float(entry.get("maxGroundOffsetCm", 5.0))
            if check_ground and abs(min_z_cm) > max_ground_gap_cm:
                mismatches.append(f"Bodenabstand min_z_cm={min_z_cm} (erwartet innerhalb +/-{max_ground_gap_cm} cm)")
            min_axis_cm = float(entry.get("minAxisSizeCm", 20.0))
            max_axis_dim_cm = float(entry.get("maxAxisDimCm", 1500.0))
            if any(dim < min_axis_cm or dim > max_axis_dim_cm for dim in size_cm):
                mismatches.append(f"Unplausible Masse size_cm={size_cm} (erwartet {min_axis_cm}..{max_axis_dim_cm:.0f} cm je Achse)")
            expected_size = meta.get("size_cm") or meta.get("dimensions_cm") or meta.get("rest_size_cm") or entry.get("expectedSizeCm")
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

    # 4. Animations (supports per-clip FBX OR single multi-take animBundleFile like AS_Shepherd02.fbx)
    anim_prefix = str(entry.get("animPrefix", "AS_"))
    anim_dest = str(entry.get("animDestContentPath") or f"{dest}/Animations")
    anim_bundle_name = str(entry.get("animBundleFile", ""))
    anim_bundle_file = (src_dir / anim_bundle_name) if anim_bundle_name else None
    expected_fps = int(entry.get("expectedAnimFps", 30))
    additive_masks: dict[str, list[str]] = meta.get("additive_local_frame_zero", {})
    anim_rows = []
    bundle_imported = False
    if anim_bundle_file is not None and not anim_bundle_file.is_file():
        mismatches.append(f"Animations-Buendel fehlt: {anim_bundle_file.name}")
    elif anim_bundle_file is not None and IN_UNREAL and skeleton is not None:
        _, changed = ue_import_animation(
            anim_bundle_file, skeleton, anim_dest, options, state, force, additive_local_frame_zero=False
        )
        changed_count += int(changed)
        bundle_imported = True

    for clip_name, cmeta in meta.get("clips", {}).items():
        if anim_bundle_file is not None:
            afile = anim_bundle_file
        elif isinstance(cmeta, dict) and cmeta.get("file"):
            afile = (src_dir / str(cmeta["file"])).resolve()
        else:
            afile = src_dir / f"{anim_prefix}{clip_name}.fbx"
        if isinstance(cmeta, dict):
            if "frames" in cmeta:
                expected_frames = int(cmeta["frames"])
            elif "last_frame" in cmeta:
                expected_frames = int(cmeta["last_frame"]) + 1
            else:
                expected_frames = 0
            speed_cm_s = float(cmeta.get("speed_cm_s", 0))
            is_loop = bool(cmeta.get("loop", False))
        else:
            expected_frames = int(cmeta)
            speed_cm_s = 0.0
            is_loop = False
        mask_bones = [str(b) for b in additive_masks.get(clip_name, [])]
        is_additive_f0 = clip_name in additive_masks
        arow: dict[str, Any] = {
            "clip": clip_name,
            "frames_soll": expected_frames,
            "fps_soll": expected_fps,
            "speed_cm_s_soll": speed_cm_s,
            "loop": is_loop,
            "additive_mask": mask_bones,
        }
        if not afile.is_file():
            arow["status"] = "MISSING_FILE"
            mismatches.append(f"Animation fehlt: {afile.name}")
        elif IN_UNREAL and skeleton is not None:
            if bundle_imported:
                # Multi-take FBX imports takes under anim_dest/<TakeName> or <Stem>_Anim_<TakeName>.
                # Normalize imported take asset name to exact {anim_dest}/{anim_prefix}{clip_name} expected by game JSONs.
                target_path = f"{anim_dest}/{anim_prefix}{clip_name}"
                cand_paths = [
                    target_path,
                    f"{anim_dest}/{clip_name}",
                    f"{anim_dest}/{asset_name_from_file(anim_bundle_file.name)}_{clip_name}",
                    f"{anim_dest}/{asset_name_from_file(anim_bundle_file.name)}_Anim_{clip_name}",
                ]
                found_path = next((p for p in cand_paths if unreal.EditorAssetLibrary.does_asset_exist(p)), None)
                if found_path and found_path != target_path:
                    if unreal.EditorAssetLibrary.rename_asset(found_path, target_path):
                        found_path = target_path
                        changed_count += 1
                anim = unreal.EditorAssetLibrary.load_asset(found_path) if found_path else None
            else:
                anim, changed = ue_import_animation(
                    afile, skeleton, anim_dest, options, state, force, additive_local_frame_zero=is_additive_f0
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
                        "uasset_bytes": uasset_disk_bytes(project_content_dir, anim_dest, f"{anim_prefix}{clip_name}"),
                        "status": "OK" if ok else "MISMATCH",
                    }
                )
        else:
            arow["status"] = "DRY_RUN_OK"
        anim_rows.append(arow)

    # 5. Broken parts / fragments (inline meta["parts"] OR separate fragmentsJson like Runner02/Spitter02)
    part_prefix = str(entry.get("partPrefix", "SM_"))
    parts_map: dict[str, Any] = dict(meta.get("parts", {}))
    frag_rel = entry.get("fragmentsJson")
    if frag_rel:
        frag_path = resolve_staged_file(staging_root, entry_id, frag_rel)
        if not frag_path.is_file():
            mismatches.append(f"Bruchstueck-Metadaten fehlen: {frag_rel}")
        else:
            frag_data = load_json(frag_path)
            if isinstance(frag_data, dict):
                parts_map.update(frag_data)
    part_rows = []
    for part_name, pmeta in parts_map.items():
        pfile = src_dir / str(pmeta.get("file") or f"{part_prefix}{part_name}.fbx")
        expected_tris = int(pmeta["triangles"])
        pivot_cm = pmeta.get("pivot_cm", [])
        prow: dict[str, Any] = {
            "part": part_name,
            "asset": asset_name_from_file(pfile.name),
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
                if char_material is not None:
                    changed_count += int(ue_assign_mesh_materials(pmesh, {}, default_material=char_material) > 0)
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

    # 6. Optional modular armor / drone follower meshes sharing the main character skeleton (supports per-module LODs)
    module_rows: list[dict[str, Any]] = []
    module_dest = str(entry.get("moduleDestContentPath", f"{dest}/Modules"))
    for mod_spec in entry.get("moduleMeshes", []):
        if isinstance(mod_spec, dict):
            rel_mod = str(mod_spec["file"])
            mod_lod_files = [src_dir / str(lf) for lf in mod_spec.get("lodFiles", [])]
        else:
            rel_mod = str(mod_spec)
            mod_lod_files = []
        mfile = src_dir / rel_mod
        mrow: dict[str, Any] = {"asset": asset_name_from_file(mfile.name), "source": rel_mod, "lods": len(mod_lod_files) + 1}
        missing_mod_lods = [lf.name for lf in mod_lod_files if not lf.is_file()]
        if not mfile.is_file():
            mrow["status"] = "MISSING_FILE"
            mismatches.append(f"Modul fehlt: {rel_mod}")
        elif missing_mod_lods:
            mrow["status"] = "MISSING_LOD"
            mismatches.append(f"Modul-LODs fehlen fuer {rel_mod}: {missing_mod_lods}")
        elif IN_UNREAL and skeleton is not None:
            mod_mesh, changed = ue_import_skeletal_mesh(mfile, mod_lod_files, module_dest, options, state, force, shared_skeleton=skeleton)
            changed_count += int(changed)
            if mod_mesh is None:
                mrow["status"] = "FAIL_IMPORT"
                mismatches.append(f"Modul Import fehlgeschlagen: {rel_mod}")
            else:
                if slot_materials:
                    changed_count += int(ue_assign_skeletal_materials_by_slot(mod_mesh, slot_materials, None) > 0)
                elif char_material is not None:
                    changed_count += int(ue_assign_skeletal_materials(mod_mesh, char_material) > 0)
                mrow["status"] = "OK"
                mrow["uasset_bytes"] = uasset_disk_bytes(project_content_dir, module_dest, asset_name_from_file(mfile.name))
        else:
            mrow["status"] = "DRY_RUN_OK"
        module_rows.append(mrow)

    # 7. Optional static far-silhouette mesh (e.g. Watchbill SM_WB_Sky.fbx, no collision)
    far_rel = str(entry.get("staticFarMesh", "")).strip()
    if far_rel:
        far_file = src_dir / far_rel
        frow: dict[str, Any] = {"asset": asset_name_from_file(far_file.name), "source": far_rel, "lods": 1}
        if not far_file.is_file():
            frow["status"] = "MISSING_FILE"
            mismatches.append(f"Fernform fehlt: {far_rel}")
        elif IN_UNREAL:
            far_opts = {**options, "autoGenerateCollision": False}
            far_mesh, changed = ue_import_static_mesh(far_file, dest, far_opts, state, force)
            changed_count += int(changed)
            if far_mesh is None:
                frow["status"] = "FAIL_IMPORT"
                mismatches.append(f"Fernform Import fehlgeschlagen: {far_rel}")
            else:
                frow["status"] = "OK"
                frow["uasset_bytes"] = uasset_disk_bytes(project_content_dir, dest, asset_name_from_file(far_file.name))
        else:
            frow["status"] = "DRY_RUN_OK"
        module_rows.append(frow)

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
        "modules": module_rows,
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
    """Merges per-kit material.json definitions without duplicates.

    Textured definitions ('base'+'control' or 'map') are authoritative and never inherit
    flat preview roughness/metallic overrides from landing/bastion/descent.
    """
    order = ["landing", "bastion", "descent", "cult", "lager", "quartier", "raeumer", "brut", "hochkultur"]
    ordered_kits = [k for k in order if k in kits] + [k for k in kits if k not in order]
    merged: dict[str, dict[str, Any]] = {}
    has_textured: set[str] = set()
    for kit in ordered_kits:
        mat_path = world_src_dir / kit / "material.json"
        if not mat_path.is_file():
            continue
        data = load_json(mat_path)
        for mname, props in data.items():
            is_tex = ("base" in props) or ("map" in props)
            if is_tex:
                clean: dict[str, Any] = {}
                for k, v in props.items():
                    if k == "bytes":
                        continue
                    if k in ("base", "control", "map", "normal", "orm", "mask"):
                        clean[k] = os.path.normpath(os.path.join(kit, str(v))).replace("\\", "/")
                    else:
                        clean[k] = v
                merged[mname] = clean
                has_textured.add(mname)
            elif mname not in has_textured:
                cur = merged.setdefault(mname, {})
                for k, v in props.items():
                    if k != "bytes":
                        cur[k] = v
    return merged


def collect_used_plant_species(world_data_dir: pathlib.Path, catalog: dict[str, Any]) -> list[str]:
    """Finds all modular plant species actually referenced in runtime world scene JSONs."""
    used: set[str] = set()
    if not world_data_dir.is_dir():
        return []
    for json_path in sorted(world_data_dir.rglob("*.json")):
        try:
            data = load_json(json_path)
        except (OSError, json.JSONDecodeError):
            continue
        if not isinstance(data, dict):
            continue
        for inst in data.get("instances", []):
            if isinstance(inst, dict):
                mesh_name = str(inst.get("mesh", ""))
                if mesh_name in catalog:
                    used.add(mesh_name)
    return sorted(used)


def ue_build_combined_plant_species(
    species_name: str,
    spec: dict[str, Any],
    dest_meshes_root: str,
    dest_species_path: str,
    wetland_mat: Any,
    project_content_dir: pathlib.Path,
    state: dict[str, str],
    force: bool,
) -> tuple[bool, int, list[str]]:
    """Merges a modular plant species (LOD0..2 + convex root collision + scaled far LOD3) into one StaticMesh."""
    obj_path = f"{dest_species_path}/{species_name}"
    sig = hashlib.sha256(
        json.dumps({"v": MASTER_GRAPH_VERSION, "species": species_name, "spec": spec}, sort_keys=True).encode("utf-8")
    ).hexdigest()
    if not force and state.get(obj_path) == sig and unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        disk_b = uasset_disk_bytes(project_content_dir, dest_species_path, species_name)
        if disk_b > 0:
            return False, disk_b, []

    errors: list[str] = []
    actor_subsys = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    sm_subsys = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    parts = spec.get("parts", [])
    if not parts:
        return False, 0, [f"Species {species_name}: keine Bausteine in plants.json"]

    spawned: list[Any] = []
    try:
        for p in parts:
            part_mesh_name = str(p["mesh"])
            part_mesh = unreal.EditorAssetLibrary.load_asset(f"{dest_meshes_root}/Parts/{part_mesh_name}")
            if part_mesh is None:
                errors.append(f"Species {species_name}: Baustein fehlt ({part_mesh_name})")
                continue
            cm = p.get("cm", [0.0, 0.0, 0.0])
            loc = unreal.Vector(float(cm[0]), float(cm[1]), float(cm[2]))
            rot = unreal.Rotator(float(p.get("roll", 0.0)), float(p.get("pitch", 0.0)), float(p.get("yaw", 0.0)))
            scale_raw = p.get("scale", 1.0)
            if isinstance(scale_raw, list) and len(scale_raw) == 3:
                sc = unreal.Vector(float(scale_raw[0]), float(scale_raw[1]), float(scale_raw[2]))
            else:
                sf = float(scale_raw)
                sc = unreal.Vector(sf, sf, sf)

            actor = actor_subsys.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot, True)
            if actor is None:
                errors.append(f"Species {species_name}: StaticMeshActor fuer {part_mesh_name} konnte nicht erstellt werden")
                continue
            comp = actor.static_mesh_component
            comp.set_mobility(unreal.ComponentMobility.MOVABLE)
            comp.set_static_mesh(part_mesh)
            actor.set_actor_scale3d(sc)
            spawned.append(actor)

        if not spawned:
            return False, 0, errors or [f"Species {species_name}: keine Bausteine gespawnt"]

        # UE 5.9 MergeStaticMeshActors prepends "SM_" to the asset name of base_package_name.
        # Strip a leading "SM_" so the created asset lands directly at obj_path (/.../SM_<Name>).
        merge_leaf = species_name[3:] if species_name.startswith("SM_") else species_name
        merge_base_pkg = f"{dest_species_path}/{merge_leaf}"

        merge_opts = unreal.MergeStaticMeshActorsOptions()
        merge_opts.set_editor_property("destroy_source_actors", False)
        merge_opts.set_editor_property("spawn_merged_actor", True)
        merge_opts.set_editor_property("base_package_name", merge_base_pkg)
        settings = merge_opts.get_editor_property("mesh_merging_settings")
        settings.set_editor_property("lod_selection_type", unreal.MeshLODSelectionType.ALL_LODS)
        settings.set_editor_property("merge_physics_data", True)
        settings.set_editor_property("merge_materials", False)
        settings.set_editor_property("bake_vertex_data_to_mesh", True)
        settings.set_editor_property("generate_light_map_uv", False)
        settings.set_editor_property("pivot_type", unreal.MeshMergePivotType.WORLD_ORIGIN)
        merge_opts.set_editor_property("mesh_merging_settings", settings)

        if unreal.EditorAssetLibrary.does_asset_exist(obj_path):
            unreal.EditorAssetLibrary.delete_asset(obj_path)

        # In UE 5.9 Python, MergeStaticMeshActors returns Optional[StaticMeshActor].
        # Using spawn_merged_actor=True returns the actor holding the newly created in-memory StaticMesh directly.
        merged_actor = sm_subsys.merge_static_mesh_actors(spawned, merge_opts)
        merged_mesh = merged_actor.static_mesh_component.static_mesh if merged_actor is not None else None
        if merged_actor is not None:
            actor_subsys.destroy_actor(merged_actor)
        if merged_mesh is None:
            merged_mesh = unreal.EditorAssetLibrary.load_asset(obj_path)
        if merged_mesh is None:
            return False, 0, [f"Species {species_name}: MergeStaticMeshActors fehlgeschlagen"]
        actual_pkg = merged_mesh.get_outer().get_name()
        if actual_pkg != obj_path:
            unreal.EditorAssetLibrary.rename_asset(actual_pkg, obj_path)
            merged_mesh = unreal.EditorAssetLibrary.load_asset(obj_path)
    finally:
        if spawned:
            actor_subsys.destroy_actors(spawned)

    # Attach scaled far mesh (SM_F_*, normalized to 100 cm) as LOD3 so near & far never overlap.
    far_name = str(spec.get("far", ""))
    height_cm = float(spec.get("height_cm", 100.0))
    if far_name:
        far_mesh = unreal.EditorAssetLibrary.load_asset(f"{dest_meshes_root}/Far/{far_name}")
        if far_mesh is not None:
            far_scale = max(0.1, height_cm / 100.0)
            tmp_far_path = f"{dest_species_path}/_TmpFar_{species_name}"
            far_actors: list[Any] = []
            try:
                far_actor = actor_subsys.spawn_actor_from_class(
                    unreal.StaticMeshActor, unreal.Vector(0.0, 0.0, 0.0), unreal.Rotator(0.0, 0.0, 0.0), True
                )
                if far_actor is not None:
                    far_actor.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
                    far_actor.static_mesh_component.set_static_mesh(far_mesh)
                    far_actor.set_actor_scale3d(unreal.Vector(far_scale, far_scale, far_scale))
                    far_actors.append(far_actor)
                    far_opts = unreal.MergeStaticMeshActorsOptions()
                    far_opts.set_editor_property("destroy_source_actors", False)
                    far_opts.set_editor_property("spawn_merged_actor", True)
                    far_opts.set_editor_property("base_package_name", tmp_far_path)
                    fsettings = far_opts.get_editor_property("mesh_merging_settings")
                    fsettings.set_editor_property("lod_selection_type", unreal.MeshLODSelectionType.SPECIFIC_LOD)
                    fsettings.set_editor_property("specific_lod", 0)
                    fsettings.set_editor_property("merge_physics_data", False)
                    fsettings.set_editor_property("merge_materials", False)
                    fsettings.set_editor_property("bake_vertex_data_to_mesh", True)
                    fsettings.set_editor_property("generate_light_map_uv", False)
                    fsettings.set_editor_property("pivot_type", unreal.MeshMergePivotType.WORLD_ORIGIN)
                    far_opts.set_editor_property("mesh_merging_settings", fsettings)
                    if unreal.EditorAssetLibrary.does_asset_exist(tmp_far_path):
                        unreal.EditorAssetLibrary.delete_asset(tmp_far_path)
                    merged_far_actor = sm_subsys.merge_static_mesh_actors(far_actors, far_opts)
                    scaled_far = merged_far_actor.static_mesh_component.static_mesh if merged_far_actor is not None else None
                    if merged_far_actor is not None:
                        actor_subsys.destroy_actor(merged_far_actor)
                    if scaled_far is None:
                        scaled_far = unreal.EditorAssetLibrary.load_asset(tmp_far_path)
                    if scaled_far is not None:
                        target_lod_idx = int(sm_subsys.get_lod_count(merged_mesh))
                        sm_subsys.set_lod_from_static_mesh(merged_mesh, target_lod_idx, scaled_far, 0, True)
            finally:
                if far_actors:
                    actor_subsys.destroy_actors(far_actors)
                if unreal.EditorAssetLibrary.does_asset_exist(tmp_far_path):
                    unreal.EditorAssetLibrary.delete_asset(tmp_far_path)

    if wetland_mat is not None:
        ue_assign_mesh_materials(merged_mesh, {}, default_material=wetland_mat)
    unreal.EditorAssetLibrary.save_loaded_asset(merged_mesh, only_if_is_dirty=False)

    disk_b = uasset_disk_bytes(project_content_dir, dest_species_path, species_name)
    if disk_b <= 0:
        errors.append(f"Species {species_name}: keine uasset-Datei auf Datentraeger geschrieben")
    if ue_count_unassigned_material_slots(merged_mesh) > 0:
        errors.append(f"Species {species_name}: unbelegter Materialplatz nach Merge")
    if not errors:
        state[obj_path] = sig
    return True, disk_b, errors


def resolve_external_python_cmd() -> list[str]:
    """Resolves a real Python 3 command for child scripts (never UnrealEditor-Cmd.exe).
    Prefers OUTPOST_PYTHON_EXE (passed by import.ps1 / --python-exe), then engine-bundled Python3, then PATH."""
    env_exe = os.environ.get("OUTPOST_PYTHON_EXE", "").strip()
    env_args = [a for a in os.environ.get("OUTPOST_PYTHON_ARGS", "").split() if a]
    if env_exe and pathlib.Path(env_exe).is_file() and "unreal" not in pathlib.Path(env_exe).name.lower():
        return [env_exe, *env_args]

    sys_exe = sys.executable or ""
    if sys_exe and pathlib.Path(sys_exe).is_file():
        sys_p = pathlib.Path(sys_exe)
        if "python" in sys_p.name.lower() and "unreal" not in sys_p.name.lower():
            return [str(sys_p)]
        # Inside Engine/Binaries/Win64/UnrealEditor-Cmd.exe -> probe Engine/Binaries/ThirdParty/Python3
        binaries_dir = sys_p.parent.parent
        for rel in (
            pathlib.Path("ThirdParty/Python3/3.13/Win64/python.exe"),
            pathlib.Path("ThirdParty/Python3/Win64/python.exe"),
        ):
            cand = binaries_dir / rel
            if cand.is_file():
                return [str(cand)]

    for name in ("python", "python3"):
        found = shutil.which(name)
        if found and "unreal" not in pathlib.Path(found).name.lower():
            return [found]
    return ["python"]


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
    baked_normals_by_rel: dict[str, Any] = {}
    baked_normals_dir = staging_root / "_BakedNormals"
    materials_by_name: dict[str, Any] = {}

    # 1. Shared world textures (deduplicated) + baked tangent-space TC_NORMALMAPs from height channels (no DDX/DDY).
    # hochkultur.md:21-22: the 5 T_*.png map files are linear (no sRGB), just like fotos/H_*.png control maps.
    # gelaende.md: terrain/H_Terrain_height.png is 16-bit for Python height sampling only; terrain masks use TA_CLAMP.
    for tdir in tex_dirs:
        full_dir = src_dir / tdir
        if not full_dir.is_dir():
            mismatches.append(f"Textur-Ordner fehlt: {tdir}")
            continue
        for png in sorted(full_dir.glob("*.png")):
            rel = f"{tdir}/{png.name}"
            if tdir == "terrain" and png.name == "H_Terrain_height.png":
                # 16-bit heightmap used only by terrain.py height queries, not imported as a GPU texture.
                continue
            is_terrain_mask = tdir == "terrain"
            is_direct_normal = png.name.startswith("N_") or png.name.endswith("_N.png")
            is_height_control = (not is_terrain_mask) and png.name.startswith("H_")
            is_hoch_map = tdir == "hochkultur" and png.name.startswith("T_")
            is_linear_mask = (
                is_terrain_mask
                or is_height_control
                or is_hoch_map
                or png.name.startswith("ORM_")
                or png.name.endswith("_ORM.png")
                or png.name.startswith("Mark")
                or png.name in ("Seep.png", "Wear.png")
            )
            role = "normal" if is_direct_normal else ("mask_linear" if is_linear_mask else "diffuse")
            obj_key = f"{dest_textures}/{asset_name_from_file(png.name)}"
            if obj_key in seen_assets:
                continue
            seen_assets.add(obj_key)
            tex = None
            if IN_UNREAL:
                tex, changed = ue_import_texture(
                    png, dest_textures, role, is_direct_normal, state, force, clamp_address=is_terrain_mask
                )
                changed_count += int(changed)
                if tex is not None:
                    textures_by_rel[rel] = tex
            disk_b = uasset_disk_bytes(project_content_dir, dest_textures, asset_name_from_file(png.name)) if IN_UNREAL else 0
            tinfo = inspect_texture(tex, {"role": role, "greenChannelAlreadyFlipped": is_direct_normal}, png, disk_b)
            if IN_UNREAL and disk_b <= 0:
                tinfo["status"] = "FAIL_NO_UASSET"
            tex_results.append(tinfo)
            if tinfo["status"] not in ("OK", "DRY_RUN"):
                mismatches.append(f"Textur {rel}: {tinfo['status']}")

            # Bake real tangent-space TC_NORMALMAP from height channel (fotos/H_*.png R=0, hochkultur/T_*.png B=2).
            if is_height_control or is_hoch_map:
                height_ch = 0 if is_height_control else 2
                norm_stem = f"N_from_{asset_name_from_file(png.name)}"
                norm_png = baked_normals_dir / f"{norm_stem}.png"
                norm_key = f"{dest_textures}/{norm_stem}"
                if norm_key not in seen_assets:
                    seen_assets.add(norm_key)
                    norm_tex = None
                    if IN_UNREAL:
                        bake_normal_png_from_height(png, height_ch, 6.0, norm_png)
                        norm_tex, n_changed = ue_import_texture(norm_png, dest_textures, "normal", True, state, force)
                        changed_count += int(n_changed)
                        if norm_tex is not None:
                            baked_normals_by_rel[rel] = norm_tex
                    n_bytes = uasset_disk_bytes(project_content_dir, dest_textures, norm_stem) if IN_UNREAL else 0
                    if IN_UNREAL:
                        ntinfo = inspect_texture(norm_tex, {"role": "normal", "greenChannelAlreadyFlipped": True}, norm_png, n_bytes)
                        if n_bytes <= 0:
                            ntinfo["status"] = "FAIL_NO_UASSET"
                        tex_results.append(ntinfo)
                        if ntinfo["status"] not in ("OK", "DRY_RUN"):
                            mismatches.append(f"Normalentextur {norm_stem}: {ntinfo['status']}")

    # 2. Merged shared materials
    merged_mats = merge_world_materials(src_dir, kits)
    if IN_UNREAL:
        default_color_tex = next(
            (t for rel, t in sorted(textures_by_rel.items()) if not (
                rel.startswith("terrain/")
                or pathlib.Path(rel).name.startswith(("H_", "N_", "ORM_", "Mark"))
                or pathlib.Path(rel).name.endswith(("_N.png", "_ORM.png"))
                or pathlib.Path(rel).name in ("Seep.png", "Wear.png")
                or rel.startswith("hochkultur/T_")
            )),
            None,
        )
        default_mask_tex = next(
            (t for rel, t in sorted(textures_by_rel.items()) if (
                pathlib.Path(rel).name.startswith(("H_", "ORM_"))
                or pathlib.Path(rel).name.endswith("_ORM.png")
                or rel.startswith("hochkultur/T_")
            )),
            None,
        )
        default_normal_tex = next(iter(baked_normals_by_rel.values()), None) or next(
            (t for rel, t in sorted(textures_by_rel.items()) if pathlib.Path(rel).name.startswith("N_") or pathlib.Path(rel).name.endswith("_N.png")),
            None,
        )
        default_tex_map = {"color": default_color_tex, "mask": default_mask_tex, "normal": default_normal_tex}
        masters: dict[str, Any] = {}
        for mkey, mname in (("flat", "M_World_Flat"), ("photo", "M_World_Photo"), ("map", "M_World_Map")):
            mat_asset, m_changed, m_errs = ue_ensure_world_master_material(
                dest_materials, mname, mkey, state, force, default_textures=default_tex_map
            )
            changed_count += int(m_changed)
            mismatches.extend(m_errs)
            if uasset_disk_bytes(project_content_dir, dest_materials, mname) <= 0:
                mismatches.append(f"Mastermaterial {mname}: keine uasset-Datei geschrieben")
            masters[mkey] = mat_asset

        # Build dedicated M_MireGround from terrain/cover.hlsl + H_Terrain_cover.png if terrain kit is present.
        terrain_dir = src_dir / "terrain"
        if "terrain" in kits and (terrain_dir / "cover.hlsl").is_file():
            tg_mat, tg_changed, tg_errs = ue_ensure_terrain_ground_material(
                dest_materials, "M_MireGround", terrain_dir, textures_by_rel, state, force
            )
            changed_count += int(tg_changed)
            mismatches.extend(tg_errs)
            if tg_mat is not None:
                materials_by_name["M_MireGround"] = tg_mat
                seen_assets.add(f"{dest_materials}/M_MireGround")

        for mname, mspec in sorted(merged_mats.items()):
            obj_key = f"{dest_materials}/{mname}"
            if obj_key in seen_assets:
                continue
            seen_assets.add(obj_key)
            inst, changed = ue_import_world_material_instance(
                mname, mspec, dest_materials, masters, textures_by_rel, baked_normals_by_rel, state, force
            )
            changed_count += int(changed)
            if inst is not None:
                materials_by_name[mname] = inst
                if uasset_disk_bytes(project_content_dir, dest_materials, mname) <= 0:
                    mismatches.append(f"Materialinstanz {mname}: keine uasset-Datei geschrieben")
            else:
                mismatches.append(f"Materialinstanz {mname}: Erstellung fehlgeschlagen")

    # 3. All 160 game FBX across the 9 kits (no graybox/, no duplicates), checked against messwerte-<kit>.json (including all 331 collision hulls)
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
            expected_col = int(meta_row.get("collision", -1))
            actual_bytes, is_lfs_ptr = effective_file_size(fbx)
            row: dict[str, Any] = {
                "asset": stem,
                "kit": kit,
                "source_bytes_soll": expected_bytes,
                "source_bytes_ist": actual_bytes,
                "lods_soll": len(expected_tris),
                "triangles_soll": expected_tris,
                "collision_soll": expected_col,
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
                disk_b = uasset_disk_bytes(project_content_dir, dest_meshes, stem)
                unassigned_slots = ue_count_unassigned_material_slots(mesh)
                row_mismatches: list[str] = []
                if expected_tris and lod_count != len(expected_tris):
                    row_mismatches.append(f"LODs Soll={len(expected_tris)} Ist={lod_count}")
                for idx, (s_t, a_t) in enumerate(zip(expected_tris, actual_tris)):
                    if s_t != a_t:
                        row_mismatches.append(f"LOD{idx} Dreiecke Soll={s_t} Ist={a_t}")
                if expected_col >= 0 and actual_col != expected_col:
                    row_mismatches.append(f"Kollision Soll={expected_col} Ist={actual_col}")
                if unassigned_slots > 0:
                    row_mismatches.append(f"{unassigned_slots} unbelegte Materialplaetze")
                if disk_b <= 0:
                    row_mismatches.append("keine uasset-Datei auf Datentraeger geschrieben")
                row.update(
                    {
                        "lods_ist": lod_count,
                        "triangles_ist": actual_tris,
                        "collision_ist": actual_col,
                        "uasset_bytes": disk_b,
                        "mismatches": row_mismatches,
                        "status": "OK" if not row_mismatches else "MISMATCH",
                    }
                )
                mismatches.extend([f"{stem}: {m}" for m in row_mismatches])
            mesh_rows.append(row)

    # 4. Enable CTF_USE_COMPLEX_AS_SIMPLE on all useUCX terrain ground tiles (gelaende.md / terrain_install.py).
    terrain_coll_count = 0
    if IN_UNREAL and "terrain" in kits:
        terrain_coll_count, terrain_coll_errs = ue_enable_terrain_collision(src_dir / "terrain" / "szene.json", dest_meshes)
        mismatches.extend(terrain_coll_errs)

    # 5. Run core_install.py from staged world commit to generate merged bastion/landing/fertig scenes & World/core.json.
    core_install_status = "SKIPPED"
    core_script_rel = str(entry.get("coreInstallScript", "")).strip()
    if core_script_rel:
        core_script_path = resolve_staged_file(staging_root, entry_id, core_script_rel)
        core_kits = [str(k) for k in entry.get("coreInstallKits", ["service", "altar", "passage", "outlook", "ringfall", "props"])]
        if not core_script_path.is_file():
            mismatches.append(f"core_install.py fehlt im Staging: {core_script_rel}")
            core_install_status = "MISSING"
        else:
            core_out_dir = staging_root / entry_id / "_core_install_out"
            if core_out_dir.exists():
                shutil.rmtree(core_out_dir)
            py_cmd = resolve_external_python_cmd()
            try:
                res = subprocess.run(
                    [*py_cmd, str(core_script_path), str(core_out_dir), *core_kits],
                    capture_output=True,
                    text=True,
                    check=True,
                )
                gen_core = core_out_dir / "World" / "core.json"
                if not gen_core.is_file():
                    mismatches.append("core_install.py erzeugte keine World/core.json")
                    core_install_status = "FAIL"
                else:
                    core_doc = load_json(gen_core)
                    if "h8_brood_release" not in (core_doc.get("events") or {}):
                        mismatches.append("World/core.json fehlt events.h8_brood_release")
                    if "props" not in core_doc:
                        mismatches.append("World/core.json fehlt props")
                    if IN_UNREAL:
                        # Copy generated merged scene JSONs and World/core.json into game/Content/Data.
                        data_root = project_content_dir / "Data"
                        for gen_file in core_out_dir.rglob("*.json"):
                            rel_out = gen_file.relative_to(core_out_dir)
                            dst_file = data_root / rel_out
                            dst_file.parent.mkdir(parents=True, exist_ok=True)
                            shutil.copy2(gen_file, dst_file)
                        if not (data_root / "World" / "core.json").is_file():
                            mismatches.append("World/core.json fehlt nach Installation in Content/Data/World/core.json")
                        core_install_status = "INSTALLED"
                    else:
                        core_install_status = "DRY_RUN_OK"
            except Exception as exc:
                mismatches.append(f"core_install.py fehlgeschlagen: {exc}")
                core_install_status = "ERROR"
            finally:
                if core_out_dir.exists():
                    shutil.rmtree(core_out_dir, ignore_errors=True)

    return {
        "id": entry_id,
        "label": entry["label"],
        "type": entry["type"],
        "source": f"{entry['sourceBranch']}@{entry['sourceCommit']}",
        "changed_assets": changed_count,
        "materials_count": len(merged_mats),
        "terrain_complex_collision_tiles": terrain_coll_count,
        "core_install_status": core_install_status,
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
    models_meta: dict[str, Any] = dict(load_json(resolve_staged_file(staging_root, entry_id, entry["metadataJson"])))
    for extra_meta_rel in entry.get("extraMetadataJsons", []):
        extra_path = resolve_staged_file(staging_root, entry_id, extra_meta_rel)
        if extra_path.is_file():
            extra_data = load_json(extra_path)
            if isinstance(extra_data, dict):
                models_meta.update(extra_data)

    dest_meshes_root = str(entry["destMeshPath"])
    dest_mat_path = str(entry["destMaterialPath"])
    dest_species_path = str(entry.get("destSpeciesPath", f"{dest_meshes_root}/Species"))
    options = entry.get("importOptions", {})

    changed_count = 0
    mismatches: list[str] = []
    tex_results: list[dict[str, Any]] = []
    mesh_rows: list[dict[str, Any]] = []
    wetland_tex = None
    wetland_norm_tex = None
    wetland_mat = None
    baked_normals_dir = staging_root / "_BakedNormals"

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
        if IN_UNREAL and disk_b <= 0:
            tinfo["status"] = "FAIL_NO_UASSET"
        tex_results.append(tinfo)
        if tinfo["status"] not in ("OK", "DRY_RUN"):
            mismatches.append(f"Textur {tinfo['asset']}: {tinfo['status']}")

        # Bake tangent-space vein normal map from T_Wetland alpha channel (no DDX/DDY).
        if tspec["role"] == "diffuse":
            norm_stem = f"N_from_{asset_name_from_file(tfile.name)}"
            norm_png = baked_normals_dir / f"{norm_stem}.png"
            norm_key = f"{tspec['destContentPath']}/{norm_stem}"
            seen_assets.add(norm_key)
            if IN_UNREAL:
                bake_normal_png_from_height(tfile, 3, 4.0, norm_png)
                wetland_norm_tex, n_changed = ue_import_texture(norm_png, tspec["destContentPath"], "normal", True, state, force)
                changed_count += int(n_changed)
                n_bytes = uasset_disk_bytes(project_content_dir, tspec["destContentPath"], norm_stem)
                ntinfo = inspect_texture(wetland_norm_tex, {"role": "normal", "greenChannelAlreadyFlipped": True}, norm_png, n_bytes)
                if n_bytes <= 0:
                    ntinfo["status"] = "FAIL_NO_UASSET"
                tex_results.append(ntinfo)
                if ntinfo["status"] not in ("OK", "DRY_RUN"):
                    mismatches.append(f"Normalentextur {norm_stem}: {ntinfo['status']}")

    if IN_UNREAL:
        plant_defaults = {"color": wetland_tex, "normal": wetland_norm_tex}
        master, m_changed, m_errs = ue_ensure_world_master_material(
            dest_mat_path, "M_Wetland_Master", "plant_wetland", state, force, default_textures=plant_defaults
        )
        changed_count += int(m_changed)
        mismatches.extend(m_errs)
        inst_path = f"{dest_mat_path}/M_Wetland"
        inst_sig = f"{MASTER_GRAPH_VERSION}:M_Wetland"
        if not force and state.get(inst_path) == inst_sig and unreal.EditorAssetLibrary.does_asset_exist(inst_path):
            wetland_mat = unreal.EditorAssetLibrary.load_asset(inst_path)
        else:
            if unreal.EditorAssetLibrary.does_asset_exist(inst_path):
                wetland_mat = unreal.EditorAssetLibrary.load_asset(inst_path)
            else:
                asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
                wetland_mat = asset_tools.create_asset("M_Wetland", dest_mat_path, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mel = unreal.MaterialEditingLibrary
            mel.set_material_instance_parent(wetland_mat, master)
            if wetland_tex is not None:
                mel.set_material_instance_texture_parameter_value(wetland_mat, "BaseTex", wetland_tex)
            if wetland_norm_tex is not None:
                mel.set_material_instance_texture_parameter_value(wetland_mat, "NormalTex", wetland_norm_tex)
            mel.set_material_instance_scalar_parameter_value(wetland_mat, "NormalStrength", 1.0)
            unreal.EditorAssetLibrary.save_loaded_asset(wetland_mat, only_if_is_dirty=False)
            state[inst_path] = inst_sig
            changed_count += 1
        if uasset_disk_bytes(project_content_dir, dest_mat_path, "M_Wetland") <= 0:
            mismatches.append("M_Wetland: keine uasset-Datei geschrieben")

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
                if IN_UNREAL and mesh is not None:
                    unassigned = ue_count_unassigned_material_slots(mesh)
                    if unassigned > 0:
                        mrow.setdefault("mismatches", []).append(f"{unassigned} unbelegte Materialplaetze")
                    if disk_b <= 0:
                        mrow.setdefault("mismatches", []).append("keine uasset-Datei geschrieben")
                    if mrow.get("mismatches"):
                        mrow["status"] = "MISMATCH"
                mismatches.extend([f"{stem}: {m}" for m in mrow.get("mismatches", [])])
                if mrow["status"] not in ("OK", "DRY_RUN_OK") and not mrow.get("mismatches"):
                    mismatches.append(f"{stem}: {mrow['status']}")
                mesh_rows.append(mrow)
            else:
                actual_b, is_ptr = effective_file_size(fbx)
                row_status = "FAIL_LFS_POINTER" if (IN_UNREAL and is_ptr) else ("DRY_RUN_OK" if not IN_UNREAL else ("OK" if mesh is not None and disk_b > 0 else "FAIL_IMPORT"))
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

    # Combine modular world plant species into one StaticMesh per species (LOD0..2 + root UCX + scaled far LOD3)
    # so OutpostScene can instance each whole plant as a single HISM entry with clean LOD switching.
    repo_root = project_content_dir.parent.parent
    species_catalog: dict[str, Any] = {}
    for cat_rel in entry.get("speciesCatalogJsons", []):
        repo_cat = repo_root / cat_rel
        cat_path = repo_cat if repo_cat.is_file() else resolve_staged_file(staging_root, entry_id, cat_rel)
        if cat_path.is_file() and read_lfs_pointer_size(cat_path) is None:
            cat_data = load_json(cat_path)
            if isinstance(cat_data, dict):
                species_catalog.update(cat_data)

    world_data_rel = entry.get("combineSpeciesFromWorldData", "")
    used_species = collect_used_plant_species(repo_root / world_data_rel, species_catalog) if (world_data_rel and species_catalog) else []
    for sp_name in used_species:
        spec = species_catalog[sp_name]
        if IN_UNREAL:
            sp_changed, sp_bytes, sp_errs = ue_build_combined_plant_species(
                sp_name, spec, dest_meshes_root, dest_species_path, wetland_mat, project_content_dir, state, force
            )
            changed_count += int(sp_changed)
            mismatches.extend(sp_errs)
            mesh_rows.append(
                {
                    "asset": sp_name,
                    "source_bytes_soll": 0,
                    "source_bytes_ist": 0,
                    "lods_soll": 4 if spec.get("far") else 3,
                    "triangles_soll": [],
                    "collision_soll": sum(int(models_meta.get(str(p["mesh"]), {}).get("collision", 0)) for p in spec.get("parts", [])),
                    "height_cm_soll": float(spec.get("height_cm", 0.0)),
                    "uasset_bytes": sp_bytes,
                    "status": "OK" if not sp_errs else "MISMATCH",
                }
            )
        else:
            missing_parts = sorted({str(p["mesh"]) for p in spec.get("parts", []) if not (src_dir / "parts" / f"{p['mesh']}.fbx").is_file()})
            far_name = str(spec.get("far", ""))
            if far_name and not (src_dir / "far" / f"{far_name}.fbx").is_file():
                missing_parts.append(far_name)
            if missing_parts:
                mismatches.append(f"Species {sp_name}: fehlende Bausteine {missing_parts}")
            mesh_rows.append(
                {
                    "asset": sp_name,
                    "source_bytes_soll": 0,
                    "source_bytes_ist": 0,
                    "lods_soll": 4 if far_name else 3,
                    "triangles_soll": [],
                    "collision_soll": sum(int(models_meta.get(str(p["mesh"]), {}).get("collision", 0)) for p in spec.get("parts", [])),
                    "height_cm_soll": float(spec.get("height_cm", 0.0)),
                    "status": "DRY_RUN_OK" if not missing_parts else "MISMATCH",
                }
            )

    return {
        "id": entry_id,
        "label": entry["label"],
        "type": entry["type"],
        "source": f"{entry['sourceBranch']}@{entry['sourceCommit']}",
        "changed_assets": changed_count,
        "combined_species_count": len(used_species),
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

        if r["type"] == "skeletal_character" and "skeletal" in r:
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
            lines.extend(["", "### Texturen", "", "| Datei | Rolle | sRGB Soll / Ist | FlipGreen Soll / Ist | Groesse Soll / Ist px | Status |", "| --- | --- | --- | --- | --- | --- |"])
            for t in r["textures"]:
                lines.append(
                    f"| `{t['asset']}` | `{t['role']}` | {t['expected_srgb']} / {t.get('actual_srgb', 'n/a')} | {t['expected_flip_green']} / {t.get('actual_flip_green', 'n/a')} | {t.get('size_soll', 'n/a')} / {t.get('size', 'n/a')} | {t['status']} |"
                )

        if r["mismatches"]:
            lines.extend(["", "### Abweichungen", ""])
            for m in r["mismatches"]:
                lines.append(f"- {m}")

    return "\n".join(lines) + "\n"


FORBIDDEN_LFS_DIR_PARTS = frozenset({"breach_ue", "4096"})
FORBIDDEN_LFS_SUFFIXES = (".blend", ".blend1")


def is_forbidden_lfs_path(repo_rel: str) -> bool:
    """Blocks heavy non-import source files (breach_ue, 4096 textures, .blend sources) to protect Git LFS bandwidth."""
    norm = repo_rel.replace("\\", "/").strip("/")
    low = norm.lower()
    if low.endswith(FORBIDDEN_LFS_SUFFIXES):
        return True
    parts = [p.lower() for p in norm.split("/") if p]
    if any(p in FORBIDDEN_LFS_DIR_PARTS for p in parts):
        return True
    return False


def assert_allowed_lfs_path(repo_rel: str) -> None:
    if is_forbidden_lfs_path(repo_rel):
        raise ValueError(f"Gesperrter LFS-Pfad (LFS-Schutz: kein breach_ue, kein 4096/, kein .blend): {repo_rel}")


def _export_git_file(repo_root: pathlib.Path, commit: str, repo_rel: str, dest: pathlib.Path, resolve_lfs: bool) -> None:
    assert_allowed_lfs_path(repo_rel)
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


def collect_entry_git_paths(entry: dict[str, Any], repo_root: pathlib.Path, staging_root: pathlib.Path) -> set[str]:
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
            if line and not is_forbidden_lfs_path(line):
                paths.add(line)
        if entry.get("metadataJson"):
            meta_dest = entry_dir / entry["metadataJson"]
            _export_git_file(repo_root, commit, entry["metadataJson"], meta_dest, resolve_lfs=False)
            meta_data = load_json(meta_dest)
            base_posix = pathlib.PurePosixPath(entry["sourceDir"])
            for cmeta in (meta_data.get("clips") or {}).values():
                if isinstance(cmeta, dict) and cmeta.get("file"):
                    joined = posixpath.normpath(str(base_posix / str(cmeta["file"])))
                    paths.add(joined)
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
                if line and not is_forbidden_lfs_path(line) and line.endswith((".fbx", "material.json", "cover.hlsl", "masks.json", "szene.json", "water.json")):
                    paths.add(line)
            if meta_dir:
                paths.add(f"{meta_dir}/messwerte-{kit}.json")
        if entry.get("coreInstallScript"):
            for helper_rel in (
                str(entry["coreInstallScript"]),
                "art-source/world/terrain_install.py",
                "art-source/world/terrain.py",
                f"{entry['sourceDir']}/graybox/graybox.json",
                f"{entry['sourceDir']}/zustaende/fertig.json",
                f"{entry['sourceDir']}/horizon/sun.json",
            ):
                paths.add(helper_rel)
        for tdir in tex_dirs:
            ls = subprocess.run(
                ["git", "-C", str(repo_root), "ls-tree", "-r", "--name-only", commit, f"{entry['sourceDir']}/{tdir}"],
                capture_output=True,
                text=True,
                check=True,
            )
            for line in ls.stdout.splitlines():
                line = line.strip()
                if line and not is_forbidden_lfs_path(line) and line.endswith(".png"):
                    paths.add(line)
    elif etype == "static_mesh_set":
        ls = subprocess.run(
            ["git", "-C", str(repo_root), "ls-tree", "-r", "--name-only", commit, entry["sourceDir"]],
            capture_output=True,
            text=True,
            check=True,
        )
        for line in ls.stdout.splitlines():
            line = line.strip()
            if line and not is_forbidden_lfs_path(line):
                paths.add(line)
    elif etype == "drone_sky_catalog":
        cat_dest = entry_dir / entry["catalogJson"]
        _export_git_file(repo_root, commit, entry["catalogJson"], cat_dest, resolve_lfs=False)
        cat_data = load_json(cat_dest)
        for item in cat_data.get("meshes", []):
            paths.add(f"{entry['sourceDir']}/{item['mesh']}")
    elif etype == "plant_library":
        for extra_rel in entry.get("extraMetadataJsons", []):
            paths.add(str(extra_rel))
        for cat_rel in entry.get("speciesCatalogJsons", []):
            # Skip repo-local JSONs already committed under game/Content/Data/
            if not (repo_root / str(cat_rel)).is_file():
                paths.add(str(cat_rel))
        for sub in entry.get("subfolders", []):
            ls = subprocess.run(
                ["git", "-C", str(repo_root), "ls-tree", "-r", "--name-only", commit, f"{entry['sourceDir']}/{sub['sourceSubdir']}"],
                capture_output=True,
                text=True,
                check=True,
            )
            for line in ls.stdout.splitlines():
                line = line.strip()
                if line and not is_forbidden_lfs_path(line) and line.endswith(".fbx"):
                    paths.add(line)

    for rel in paths:
        assert_allowed_lfs_path(rel)
    return paths


def stage_entry_from_git(entry: dict[str, Any], repo_root: pathlib.Path, staging_root: pathlib.Path, resolve_lfs: bool) -> int:
    commit = entry["sourceCommit"]
    entry_dir = staging_root / entry["id"]
    paths = collect_entry_git_paths(entry, repo_root, staging_root)
    for rel in sorted(paths):
        _export_git_file(repo_root, commit, rel, entry_dir / rel, resolve_lfs=resolve_lfs)
    return len(paths)


def print_selective_lfs_includes(entries: list[dict[str, Any]]) -> None:
    """Prints minimal directory-level git lfs pull --include patterns per branch/commit, excluding forbidden heavy folders."""
    by_ref: dict[tuple[str, str], set[str]] = {}
    for entry in entries:
        ref_key = (str(entry.get("sourceBranch", "")), str(entry.get("sourceCommit", "")))
        dirs = by_ref.setdefault(ref_key, set())
        etype = entry.get("type", "")
        src_dir = str(entry.get("sourceDir", "")).rstrip("/")
        if etype == "world_bundle":
            for k in entry.get("kits", []):
                dirs.add(f"{src_dir}/{k}/**")
            for d in entry.get("textureDirs", []):
                dirs.add(f"{src_dir}/{d}/**")
        elif etype == "plant_library":
            for sub in entry.get("subfolders", []):
                dirs.add(f"{src_dir}/{sub['sourceSubdir']}/**")
        elif etype == "drone_sky_catalog":
            dirs.add(f"{src_dir}/Sky/**")
        elif src_dir:
            dirs.add(f"{src_dir}/**")
        for tex in entry.get("textures", []):
            sf = str(tex.get("sourceFile", ""))
            if sf:
                assert_allowed_lfs_path(sf)
                dirs.add(sf)

    exclude_glob = "*.blend,*.blend1,**/4096/**,art-source/export/plants/breach_ue/**"
    print("# Selektive Git-LFS-Includes (niemals ganze Branches ziehen; ohne breach_ue, 4096/, .blend):")
    for (branch, commit), patterns in sorted(by_ref.items()):
        for p in patterns:
            assert_allowed_lfs_path(p)
        inc = ",".join(sorted(patterns))
        print(f"# {branch}@{commit} ({len(patterns)} Muster):")
        print(f'git lfs pull --include="{inc}" --exclude="{exclude_glob}"')


def _collect_expected_import_targets(
    manifest: dict[str, Any],
    results: list[dict[str, Any]],
) -> dict[str, list[str]]:
    """Builds a map of every /Game/... asset path produced by the import manifest & run results -> [entry_id, ...]."""
    targets: dict[str, list[str]] = {}
    entry_by_id = {e["id"]: e for e in manifest.get("entries", [])}

    def add(path: str, eid: str) -> None:
        clean = path.rstrip("/")
        if clean:
            targets.setdefault(clean, [])
            if eid not in targets[clean]:
                targets[clean].append(eid)

    for r in results:
        eid = r.get("id", "")
        e = entry_by_id.get(eid)
        if not e:
            continue
        etype = e.get("type", "")
        if etype == "skeletal_character":
            dest = str(e["destContentPath"]).rstrip("/")
            anim_dest = str(e.get("animDestContentPath") or f"{dest}/Animations").rstrip("/")
            mod_dest = str(e.get("moduleDestContentPath") or f"{dest}/Modules").rstrip("/")
            sk_name = asset_name_from_file(str(e["skeletalMesh"]))
            add(f"{dest}/{sk_name}", eid)
            add(f"{dest}/{sk_name}_Skeleton", eid)
            anim_prefix = str(e.get("animPrefix", "AS_"))
            for a in r.get("animations", []):
                add(f"{anim_dest}/{anim_prefix}{a['clip']}", eid)
            part_prefix = str(e.get("partPrefix", "SM_"))
            for p in r.get("parts", []):
                p_asset = str(p.get("asset") or f"{part_prefix}{p['part']}")
                add(f"{dest}/Parts/{p_asset}", eid)
            for mod_spec in e.get("moduleMeshes", []):
                rf = mod_spec["file"] if isinstance(mod_spec, dict) else str(mod_spec)
                add(f"{mod_dest}/{asset_name_from_file(pathlib.Path(rf).name)}", eid)
            if e.get("staticFarMesh"):
                add(f"{dest}/{asset_name_from_file(pathlib.Path(str(e['staticFarMesh'])).name)}", eid)
            # Materials created for this entry
            tex_dest_dir = dest
            for t in e.get("textures", []):
                tex_dest_dir = str(t["destContentPath"]).rstrip("/")
                add(f"{tex_dest_dir}/{asset_name_from_file(pathlib.Path(t['sourceFile']).name)}", eid)
            mat_profile = str(e.get("materialProfile", "")).strip().lower()
            mat_name = str(e.get("materialName", "M_Beetle"))
            if mat_profile == "beetle":
                add(f"{tex_dest_dir}/{mat_name}", eid)
            elif mat_profile == "spare_orm":
                for mn in (mat_name, "M_Health", "M_Spare_Ochre", "M_Spare_Bronze"):
                    add(f"{tex_dest_dir}/{mn}", eid)
            elif mat_profile == "field_orm":
                gslot = str(e.get("gaugeSlot", "M_Ammo_Rifle"))
                for mn in (mat_name, gslot, f"{mat_name}_Ochre", f"{mat_name}_Bronze"):
                    add(f"{tex_dest_dir}/{mn}", eid)
            elif mat_profile == "multi_orm":
                gslot = str(e.get("gaugeSlot", "")).strip()
                if gslot:
                    add(f"{tex_dest_dir}/{gslot}", eid)
        elif etype in ("drone_sky_catalog", "static_mesh_set", "static_mesh"):
            dest = str(e["destContentPath"]).rstrip("/")
            for m in r.get("meshes", []):
                add(f"{dest}/{m['asset']}", eid)
            if etype == "drone_sky_catalog":
                add(f"{dest}/{e.get('materialName', 'M_DCH_Sky')}", eid)
        elif etype == "world_bundle":
            dest_m = str(e["destMeshPath"]).rstrip("/")
            for m in r.get("meshes", []):
                add(f"{dest_m}/{m['asset']}", eid)
        elif etype == "plant_library":
            dest_m = str(e["destMeshPath"]).rstrip("/")
            sub_map = {str(s["sourceSubdir"]).lower(): str(s["destSubdir"]) for s in e.get("subfolders", [])}
            for m in r.get("meshes", []):
                asset_n = str(m["asset"])
                placed = False
                for sub_d in sub_map.values():
                    if sub_d == "Wahrzeichen" and asset_n == "SM_Totholz":
                        add(f"{dest_m}/{sub_d}/{asset_n}", eid)
                        placed = True
                if not placed:
                    add(f"{dest_m}/{asset_n}", eid)
                for sub_d in sub_map.values():
                    add(f"{dest_m}/{sub_d}/{asset_n}", eid)
            if e.get("destSpeciesPath"):
                add(f"{str(e['destSpeciesPath']).rstrip('/')}/__species__", eid)
        elif etype == "modular_kit":
            dest = str(e["destContentPath"]).rstrip("/")
            for m in r.get("meshes", []):
                add(f"{dest}/{m['asset']}", eid)
    return targets


def _record_game_ref(
    raw_ref: str,
    source_file: str,
    active_refs: dict[str, set[str]],
    fallback_refs: dict[str, set[str]],
    object_mismatches: dict[tuple[str, str, str, bool], set[str]],
    in_fallback: bool,
    prefix_refs: dict[str, set[str]] | None = None,
) -> None:
    """Splits '/Game/Path/Asset.Object', validates Object == Asset when present, and records the package path."""
    last_seg = raw_ref.rsplit("/", 1)[-1]
    pkg_path = raw_ref
    if "." in last_seg:
        pkg_path, obj_name = raw_ref.split(".", 1)
        expected_obj = pkg_path.rsplit("/", 1)[-1]
        # Ignore format placeholders or empty trailing dot (e.g. from C++ string fragments)
        if obj_name and "%" not in obj_name and expected_obj and obj_name != expected_obj:
            object_mismatches.setdefault((raw_ref, pkg_path, obj_name, in_fallback), set()).add(source_file)
    if prefix_refs is not None and (pkg_path.endswith("/") or pkg_path.endswith("_")):
        prefix_refs.setdefault(pkg_path, set()).add(source_file)
    else:
        bucket = fallback_refs if in_fallback else active_refs
        bucket.setdefault(pkg_path, set()).add(source_file)


def _extract_game_refs_from_json_obj(
    obj: Any,
    source_file: str,
    active_refs: dict[str, set[str]],
    fallback_refs: dict[str, set[str]],
    object_mismatches: dict[tuple[str, str, str, bool], set[str]],
    in_fallback: bool = False,
) -> None:
    if isinstance(obj, dict):
        for k, v in obj.items():
            is_fb = in_fallback or str(k).lower().startswith("fallback")
            _extract_game_refs_from_json_obj(v, source_file, active_refs, fallback_refs, object_mismatches, is_fb)
    elif isinstance(obj, list):
        for item in obj:
            _extract_game_refs_from_json_obj(item, source_file, active_refs, fallback_refs, object_mismatches, in_fallback)
    elif isinstance(obj, str) and obj.startswith("/Game/"):
        _record_game_ref(obj, source_file, active_refs, fallback_refs, object_mismatches, in_fallback)


def audit_game_asset_paths(
    repo_root: pathlib.Path,
    manifest: dict[str, Any],
    results: list[dict[str, Any]],
    git_refs: list[str] | None = None,
) -> dict[str, Any]:
    """Compares every /Game/... path referenced in game JSONs & C++ code against import manifest targets.
    Active references missing from import targets cause the run to fail (exit code != 0)."""
    targets = _collect_expected_import_targets(manifest, results)
    targets_lower = {k.lower(): (k, v) for k, v in targets.items()}

    # Collect source texts either from local checkout OR merged Git refs (later ref overrides earlier per changed file).
    file_texts: dict[str, str] = {}
    if git_refs:
        # Load base files from the first ref, then overlay files modified on subsequent refs relative to merge-base.
        base_ref = git_refs[0]
        ls_base = subprocess.run(
            ["git", "-C", str(repo_root), "ls-tree", "-r", "--name-only", base_ref, "game/Source/Outpost", "game/Content/Data"],
            capture_output=True,
            text=True,
            check=True,
        )
        for rel in ls_base.stdout.splitlines():
            rel = rel.strip()
            if not rel or "Tests/" in rel or not rel.endswith((".h", ".cpp", ".json")):
                continue
            res = subprocess.run(["git", "-C", str(repo_root), "show", f"{base_ref}:{rel}"], capture_output=True, check=True)
            file_texts[rel] = res.stdout.decode("utf-8", errors="replace")
        for extra_ref in git_refs[1:]:
            mb = subprocess.run(
                ["git", "-C", str(repo_root), "merge-base", base_ref, extra_ref],
                capture_output=True,
                text=True,
                check=True,
            ).stdout.strip()
            diff_files = subprocess.run(
                ["git", "-C", str(repo_root), "diff", "--name-only", f"{mb}..{extra_ref}", "--", "game/Source/Outpost", "game/Content/Data"],
                capture_output=True,
                text=True,
                check=True,
            ).stdout.splitlines()
            for rel in diff_files:
                rel = rel.strip()
                if not rel or "Tests/" in rel or not rel.endswith((".h", ".cpp", ".json")):
                    continue
                show = subprocess.run(["git", "-C", str(repo_root), "show", f"{extra_ref}:{rel}"], capture_output=True)
                if show.returncode == 0:
                    file_texts[rel] = show.stdout.decode("utf-8", errors="replace")
    else:
        for base_dir in (repo_root / "game" / "Source" / "Outpost", repo_root / "game" / "Content" / "Data"):
            if not base_dir.exists():
                continue
            for p in base_dir.rglob("*"):
                if not p.is_file():
                    continue
                rel = p.relative_to(repo_root).as_posix()
                if "Tests/" in rel or not rel.endswith((".h", ".cpp", ".json")):
                    continue
                file_texts[rel] = p.read_text(encoding="utf-8", errors="replace")

    active_refs: dict[str, set[str]] = {}
    fallback_refs: dict[str, set[str]] = {}
    prefix_refs: dict[str, set[str]] = {}
    raw_obj_mismatches: dict[tuple[str, str, str, bool], set[str]] = {}

    for rel, txt in sorted(file_texts.items()):
        if rel.endswith(".json"):
            try:
                doc = json.loads(txt)
                _extract_game_refs_from_json_obj(doc, rel, active_refs, fallback_refs, raw_obj_mismatches, False)
            except Exception:
                pass
        else:
            for m in re.finditer(r'(/Game/[A-Za-z0-9_/\-\.]+)', txt):
                _record_game_ref(m.group(1), rel, active_refs, fallback_refs, raw_obj_mismatches, False, prefix_refs)

    matched_target_lowers: set[str] = set()
    missing_active: list[dict[str, Any]] = []
    missing_fallback: list[dict[str, Any]] = []
    case_warnings: list[dict[str, Any]] = []

    for ref_path, srcs in sorted(active_refs.items()):
        rl = ref_path.lower()
        if rl in targets_lower:
            exact_t, _ = targets_lower[rl]
            matched_target_lowers.add(rl)
            if exact_t != ref_path:
                case_warnings.append({"ref": ref_path, "target": exact_t, "sources": sorted(srcs)})
        else:
            missing_active.append({"path": ref_path, "sources": sorted(srcs)})

    for ref_path, srcs in sorted(fallback_refs.items()):
        rl = ref_path.lower()
        if rl in targets_lower:
            matched_target_lowers.add(rl)
        else:
            missing_fallback.append({"path": ref_path, "sources": sorted(srcs)})

    # Prefix references (e.g. /Game/World/Meshes/, /Game/Characters/Spare/Modules/SK_Spare_) mark matching targets as used.
    for pref, srcs in sorted(prefix_refs.items()):
        pl = pref.lower()
        pref_hits = [tl for tl in targets_lower if tl.startswith(pl)]
        if pref_hits:
            matched_target_lowers.update(pref_hits)
        else:
            missing_active.append({"path": pref, "sources": sorted(srcs)})

    # Unused non-texture, non-skeleton primary assets (grouped by manifest entry for readability).
    unused_by_entry: dict[str, list[str]] = {}
    for tl, (exact_t, eids) in sorted(targets_lower.items()):
        if tl in matched_target_lowers:
            continue
        base_name = exact_t.rsplit("/", 1)[-1]
        if base_name.startswith(("T_", "M_", "MI_", "__")) or base_name.endswith("_Skeleton"):
            continue
        for eid in eids:
            unused_by_entry.setdefault(eid, []).append(exact_t)

    object_name_mismatches_active: list[dict[str, Any]] = []
    object_name_mismatches_fallback: list[dict[str, Any]] = []
    for (raw_ref, pkg_path, actual_obj, is_fb), srcs in sorted(raw_obj_mismatches.items()):
        item = {
            "raw": raw_ref,
            "package": pkg_path,
            "expected_object": pkg_path.rsplit("/", 1)[-1],
            "actual_object": actual_obj,
            "sources": sorted(srcs),
        }
        if is_fb:
            object_name_mismatches_fallback.append(item)
        else:
            object_name_mismatches_active.append(item)

    # Verify every /Game/<TopDir> referenced actively by C++ or JSON is covered by DirectoriesToAlwaysCook in DefaultGame.ini.
    missing_cook_dirs: list[str] = []
    default_game_ini = repo_root / "game" / "Config" / "DefaultGame.ini"
    if default_game_ini.is_file():
        ini_txt = default_game_ini.read_text(encoding="utf-8", errors="replace")
        cooked_dirs = {
            m.group(1).rstrip("/").lower()
            for m in re.finditer(r'DirectoriesToAlwaysCook=\(Path="([^"]+)"\)', ini_txt)
        }
        referenced_tops: set[str] = set()
        for ref_p in list(active_refs.keys()) + list(prefix_refs.keys()):
            parts = [seg for seg in ref_p.split("/") if seg]
            if len(parts) >= 2 and parts[0] == "Game" and not parts[1].startswith("."):
                referenced_tops.add(f"/Game/{parts[1]}")
        for top in sorted(referenced_tops):
            if top.lower() not in cooked_dirs:
                missing_cook_dirs.append(top)

    return {
        "audit_sources": git_refs if git_refs else ["working_tree"],
        "active_refs_count": len(active_refs),
        "prefix_refs_count": len(prefix_refs),
        "fallback_refs_count": len(fallback_refs),
        "import_targets_count": len(targets),
        "missing_active": missing_active,
        "missing_fallback": missing_fallback,
        "object_name_mismatches_active": object_name_mismatches_active,
        "object_name_mismatches_fallback": object_name_mismatches_fallback,
        "missing_cook_dirs": missing_cook_dirs,
        "case_warnings": case_warnings,
        "unused_by_entry": unused_by_entry,
    }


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
    parser.add_argument("--audit-paths", action="store_true", help="Verify all /Game/... references in game JSONs & C++ against import targets")
    parser.add_argument("--audit-git-refs", default="", help="Comma-separated Git refs (base,overlay,...) to audit /Game/... paths against")
    parser.add_argument("--print-lfs-includes", action="store_true", help="Print minimal selective git lfs pull --include commands and exit without pulling LFS")
    parser.add_argument("--python-exe", default=os.environ.get("OUTPOST_PYTHON_EXE", ""), help="Explicit Python 3 executable for child scripts (avoids UnrealEditor-Cmd.exe)")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.python_exe:
        os.environ["OUTPOST_PYTHON_EXE"] = args.python_exe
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

    if args.print_lfs_includes:
        print_selective_lfs_includes(entries)
        return 0

    staging_errors: dict[str, str] = {}
    if args.stage_from_git or args.stage_only:
        total_staged = 0
        for entry in entries:
            try:
                n = stage_entry_from_git(entry, repo_root, staging_root, resolve_lfs=args.resolve_lfs)
                total_staged += n
                print(f"Staged {entry['id']}: {n} files (resolve_lfs={args.resolve_lfs})")
            except Exception as exc:
                staging_errors[entry["id"]] = f"Staging-Fehler: {exc}"
                print(f"FEHLER beim Staging von {entry['id']}: {exc}", file=sys.stderr)
        if args.stage_only:
            print(f"Staging abgeschlossen: {total_staged} Dateien unter {staging_root} ({len(staging_errors)} Fehler)")
            return 1 if staging_errors else 0

    state = load_state(state_path)
    seen_assets: set[str] = set()
    results: list[dict[str, Any]] = []
    for entry in entries:
        eid = entry.get("id", "<unbekannt>")
        etype = entry.get("type", "<unbekannt>")
        if eid in staging_errors:
            results.append(
                {
                    "id": eid,
                    "label": entry.get("label", eid),
                    "type": etype,
                    "source": f"{entry.get('sourceBranch', '')}@{entry.get('sourceCommit', '')}",
                    "changed_assets": 0,
                    "mismatches": [staging_errors[eid]],
                    "status": "ERROR",
                }
            )
            continue
        try:
            if etype == "skeletal_character":
                results.append(process_skeletal_character(entry, staging_root, project_content_dir, state, args.force))
            elif etype == "static_mesh":
                results.append(process_static_mesh_entry(entry, staging_root, project_content_dir, state, args.force))
            elif etype == "modular_kit":
                results.append(process_modular_kit_entry(entry, staging_root, project_content_dir, state, args.force))
            elif etype == "world_bundle":
                results.append(process_world_bundle_entry(entry, staging_root, project_content_dir, state, seen_assets, args.force))
            elif etype == "static_mesh_set":
                results.append(process_static_mesh_set_entry(entry, staging_root, project_content_dir, state, args.force))
            elif etype == "drone_sky_catalog":
                results.append(process_drone_sky_catalog_entry(entry, staging_root, project_content_dir, state, args.force))
            elif etype == "plant_library":
                results.append(process_plant_library_entry(entry, staging_root, project_content_dir, state, seen_assets, args.force))
            else:
                results.append({"id": eid, "label": entry.get("label", eid), "type": etype, "source": "", "changed_assets": 0, "mismatches": [f"Unbekannter Typ: {etype}"], "status": "FAIL"})
        except Exception as exc:
            print(f"FEHLER bei Eintrag {eid}: {exc}", file=sys.stderr)
            results.append(
                {
                    "id": eid,
                    "label": entry.get("label", eid),
                    "type": etype,
                    "source": f"{entry.get('sourceBranch', '')}@{entry.get('sourceCommit', '')}",
                    "changed_assets": 0,
                    "mismatches": [f"Ausnahme bei {eid}: {type(exc).__name__}: {exc}"],
                    "status": "ERROR",
                }
            )

    if IN_UNREAL and not args.dry_run:
        save_state(state_path, state)

    path_audit: dict[str, Any] | None = None
    run_audit = args.audit_paths or bool(args.audit_git_refs) or (args.entry == "all")
    if run_audit:
        audit_refs = [r.strip() for r in args.audit_git_refs.split(",") if r.strip()] if args.audit_git_refs else None
        path_audit = audit_game_asset_paths(repo_root, manifest, results, git_refs=audit_refs)

    mode_label = "Unreal 5.9 Headless Import" if (IN_UNREAL and not args.dry_run) else "Dry-Run (ohne Unreal)"
    report_md = render_markdown_report(results, mode_label)
    if path_audit is not None:
        audit_lines = [
            "",
            "## Pfad-Abgleich Spiel (/Game/...) gegen Importziele",
            "",
            f"- Quellen: `{', '.join(path_audit['audit_sources'])}`",
            f"- Aktive Referenzen: **{path_audit['active_refs_count']}** (+ {path_audit['prefix_refs_count']} Praefixe, {path_audit['fallback_refs_count']} optionale Fallbacks)",
            f"- Importziele gesamt: **{path_audit['import_targets_count']}**",
            f"- Fehlende aktive Ziele: **{len(path_audit['missing_active'])}**",
            f"- Falsche Objektnamen hinter dem Punkt (aktiv): **{len(path_audit.get('object_name_mismatches_active', []))}**",
            f"- Fehlende Cook-Ordner in DefaultGame.ini: **{len(path_audit.get('missing_cook_dirs', []))}**",
            f"- Fehlende optionale Fallback-Ziele: **{len(path_audit['missing_fallback'])}**",
            f"- Gross-/Kleinschreibung-Hinweise: **{len(path_audit['case_warnings'])}**",
            f"- Nie benutzte Importziele (Eintraege): **{sum(len(v) for v in path_audit['unused_by_entry'].values())}**",
        ]
        if path_audit["missing_active"]:
            audit_lines.extend(["", "### Fehlende aktive Ziele (FEHLER)", ""])
            for item in path_audit["missing_active"]:
                audit_lines.append(f"- `{item['path']}` (referenziert in {', '.join(item['sources'])})")
        if path_audit.get("object_name_mismatches_active"):
            audit_lines.extend(["", "### Falsche Objektnamen hinter dem Punkt (FEHLER)", ""])
            for item in path_audit["object_name_mismatches_active"]:
                audit_lines.append(
                    f"- `{item['raw']}` (erwartet `.{item['expected_object']}`, ist `.{item['actual_object']}` in {', '.join(item['sources'])})"
                )
        if path_audit.get("missing_cook_dirs"):
            audit_lines.extend(["", "### Fehlende DirectoriesToAlwaysCook in DefaultGame.ini (FEHLER)", ""])
            for cdir in path_audit["missing_cook_dirs"]:
                audit_lines.append(f"- `{cdir}`")
        if path_audit["missing_fallback"]:
            audit_lines.extend(["", "### Fehlende optionale Fallback-Pfade", ""])
            for item in path_audit["missing_fallback"]:
                audit_lines.append(f"- `{item['path']}` (Fallback in {', '.join(item['sources'])})")
        if path_audit["unused_by_entry"]:
            audit_lines.extend(["", "### Nie benutzte Importziele", ""])
            for eid, paths_list in sorted(path_audit["unused_by_entry"].items()):
                preview = ", ".join(f"`{p}`" for p in paths_list[:5])
                suffix = f" (+{len(paths_list) - 5} weitere)" if len(paths_list) > 5 else ""
                audit_lines.append(f"- `{eid}` ({len(paths_list)}): {preview}{suffix}")
        report_md += "\n".join(audit_lines) + "\n"

    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(report_md, encoding="utf-8")
    report_json_path = report_path.with_suffix(".json")
    report_json_path.write_text(
        json.dumps({"mode": mode_label, "results": results, "path_audit": path_audit}, indent=2, ensure_ascii=False),
        encoding="utf-8",
    )

    total_mismatches = sum(len(r["mismatches"]) for r in results)
    missing_active_count = len(path_audit["missing_active"]) if path_audit else 0
    bad_obj_count = len(path_audit.get("object_name_mismatches_active", [])) if path_audit else 0
    missing_cook_count = len(path_audit.get("missing_cook_dirs", [])) if path_audit else 0
    total_changed = sum(int(r["changed_assets"]) for r in results)
    print(
        f"Importtest abgeschlossen ({mode_label}): {len(results)} Eintraege, {total_changed} geaenderte Assets, "
        f"{total_mismatches} Import-Abweichungen, {missing_active_count} fehlende Spiel-Pfade, "
        f"{bad_obj_count} falsche Objektnamen, {missing_cook_count} fehlende Cook-Ordner."
    )
    print(f"Bericht: {report_path}")
    return 1 if (total_mismatches > 0 or missing_active_count > 0 or bad_obj_count > 0 or missing_cook_count > 0) else 0


if __name__ == "__main__":
    raise SystemExit(main())
