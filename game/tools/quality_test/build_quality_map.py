#!/usr/bin/env python3
"""Headless Unreal Engine 5.9 map builder for the separate 'Qualitaet' test map (/Game/QualityTest/L_QualityTest).

Creates a clean studio level with:
  - 3 identical matte grey pedestals side by side (Stand A: game placeholder, Stand B: RunnerUE03, Stand C: Ovid 2048)
  - Rear LOD0..LOD3 comparison row for RunnerUE03 (6 m distance per laeufer-ue.md)
  - Identical 2-sun + SkyLight + SkyAtmosphere + fixed-exposure PostProcessVolume rig
  - 8 fixed CameraActors matching quality_manifest.json

Does NOT touch any game map, game C++ code, or project config.
"""

from __future__ import annotations

import json
import math
import os
import pathlib
import sys
from typing import Any

try:
    import unreal  # type: ignore
except ImportError as exc:  # pragma: no cover
    raise SystemExit(f"Dieses Skript laeuft nur in UnrealEditor-Cmd.exe (-ExecutePythonScript): {exc}")


def _vec(xyz: list[float]) -> unreal.Vector:
    return unreal.Vector(float(xyz[0]), float(xyz[1]), float(xyz[2]))


def _rot(rpy: list[float]) -> unreal.Rotator:
    # Input format in manifest: [roll, pitch, yaw]
    return unreal.Rotator(float(rpy[0]), float(rpy[1]), float(rpy[2]))


def _look_at_rotator(loc: list[float], target: list[float]) -> unreal.Rotator:
    dx = float(target[0]) - float(loc[0])
    dy = float(target[1]) - float(loc[1])
    dz = float(target[2]) - float(loc[2])
    horiz = max(1e-4, math.hypot(dx, dy))
    yaw = math.degrees(math.atan2(dy, dx))
    pitch = math.degrees(math.atan2(dz, horiz))
    return unreal.Rotator(0.0, pitch, yaw)


def _ensure_studio_material(dest_path: str, name: str, rgb: tuple[float, float, float], roughness: float) -> Any:
    obj_path = f"{dest_path}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(obj_path):
        return unreal.EditorAssetLibrary.load_asset(obj_path)
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    mel = unreal.MaterialEditingLibrary
    mat = asset_tools.create_asset(name, dest_path, unreal.Material, unreal.MaterialFactoryNew())
    c3 = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, -100)
    c3.set_editor_property("constant", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    mel.connect_material_property(c3, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 80)
    r_c.set_editor_property("r", float(roughness))
    mel.connect_material_property(r_c, "", unreal.MaterialProperty.MP_ROUGHNESS)
    m_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 180)
    m_c.set_editor_property("r", 0.0)
    mel.connect_material_property(m_c, "", unreal.MaterialProperty.MP_METALLIC)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False)
    return mat


def _spawn_box(
    actor_subsys: Any,
    label: str,
    location: unreal.Vector,
    scale: unreal.Vector,
    material: Any,
) -> Any:
    cube_mesh = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube")
    actor = actor_subsys.spawn_actor_from_class(unreal.StaticMeshActor, location, unreal.Rotator(0.0, 0.0, 0.0))
    actor.set_actor_label(label)
    comp = actor.static_mesh_component
    if cube_mesh is not None:
        comp.set_static_mesh(cube_mesh)
    if material is not None:
        comp.set_material(0, material)
    actor.set_actor_scale3d(scale)
    return actor


def build_quality_map(manifest: dict[str, Any]) -> None:
    map_pkg = str(manifest.get("mapPackage", "/Game/QualityTest/L_QualityTest"))
    level_subsys = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsys = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level_subsys.new_level(map_pkg):
        raise RuntimeError(f"Konnte Testkarte nicht anlegen: {map_pkg}")

    studio_floor_mat = _ensure_studio_material("/Game/QualityTest/Studio", "M_QT_StudioFloor", (0.18, 0.18, 0.18), 0.85)
    pedestal_mat = _ensure_studio_material("/Game/QualityTest/Studio", "M_QT_Pedestal", (0.24, 0.24, 0.24), 0.80)
    wall_mat = _ensure_studio_material("/Game/QualityTest/Studio", "M_QT_Backdrop", (0.14, 0.14, 0.15), 0.90)

    # Neutral studio floor & bounce wall (makes Lumen GI bounce clearly visible vs Lumen OFF)
    _spawn_box(actor_subsys, "QT_StudioFloor", unreal.Vector(0.0, 0.0, -50.0), unreal.Vector(36.0, 36.0, 1.0), studio_floor_mat)
    _spawn_box(actor_subsys, "QT_StudioBackdrop", unreal.Vector(-750.0, 0.0, 300.0), unreal.Vector(0.5, 28.0, 7.0), wall_mat)

    # Identical lighting rig (2 suns + SkyLight + SkyAtmosphere + fixed exposure PostProcessVolume)
    lcfg = manifest["lighting"]
    for sun_key in ("keySun", "fillSun"):
        sc = lcfg[sun_key]
        sun = actor_subsys.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 600.0), _rot(sc["rotationDeg"]))
        sun.set_actor_label(str(sc["name"]))
        lc = sun.light_component
        lc.set_intensity(float(sc["intensityLux"]))
        lc.set_use_temperature(True)
        lc.set_temperature(float(sc["temperatureK"]))
        lc.set_cast_shadows(bool(sc["castShadows"]))
        lc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)

    sky_cfg = lcfg["skyLight"]
    sky = actor_subsys.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0.0, 0.0, 700.0), unreal.Rotator(0.0, 0.0, 0.0))
    sky.set_actor_label(str(sky_cfg["name"]))
    sky.light_component.set_intensity(float(sky_cfg["intensity"]))
    sky.light_component.set_editor_property("real_time_capture", bool(sky_cfg.get("realTimeCapture", True)))
    sky.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)

    atmo = actor_subsys.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0), unreal.Rotator(0.0, 0.0, 0.0))
    atmo.set_actor_label("QT_SkyAtmosphere")

    ppv = actor_subsys.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0.0, 0.0, 0.0), unreal.Rotator(0.0, 0.0, 0.0))
    ppv.set_actor_label("QT_FixedExposurePPV")
    ppv.set_editor_property("unbound", True)
    exp_cfg = lcfg.get("exposure", {})
    settings = ppv.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_method", True)
    settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", float(exp_cfg.get("manualEv100", 0.0)))
    settings.set_editor_property("override_bloom_intensity", True)
    settings.set_editor_property("bloom_intensity", float(exp_cfg.get("bloomIntensity", 0.15)))
    ppv.set_editor_property("settings", settings)

    # 3 stands side by side
    for stand in manifest.get("stands", []):
        ped = stand["pedestalCm"]
        # Flush pedestal slab (top at Z=0 so characters stand cleanly on Z=0)
        _spawn_box(
            actor_subsys,
            f"QT_Pedestal_{stand['id']}",
            unreal.Vector(float(ped[0]), float(ped[1]), -5.0),
            unreal.Vector(2.8, 2.8, 0.1),
            pedestal_mat,
        )
        for act in stand.get("actors", []):
            asset_path = str(act["assetPath"])
            if not unreal.EditorAssetLibrary.does_asset_exist(asset_path):
                unreal.log_warning(f"[QualityTest] Asset noch nicht importiert, ueberspringe {act['name']}: {asset_path}")
                continue
            asset = unreal.EditorAssetLibrary.load_asset(asset_path)
            loc = _vec(act["locationCm"])
            rot = _rot(act.get("rotationDeg", [0.0, 0.0, 0.0]))
            if act["kind"] == "skeletal":
                spawned = actor_subsys.spawn_actor_from_class(unreal.SkeletalMeshActor, loc, rot)
                spawned.set_actor_label(str(act["name"]))
                skc = spawned.skeletal_mesh_component
                skc.set_skinned_asset_and_update(asset)
                anim_path = str(act.get("animPath", ""))
                if anim_path and unreal.EditorAssetLibrary.does_asset_exist(anim_path):
                    anim = unreal.EditorAssetLibrary.load_asset(anim_path)
                    skc.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
                    skc.set_animation(anim)
                    skc.play(True)
            else:
                spawned = actor_subsys.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
                spawned.set_actor_label(str(act["name"]))
                spawned.static_mesh_component.set_static_mesh(asset)

    # Rear RunnerUE03 LOD0..LOD3 comparison row
    lod_row = manifest.get("lodComparisonRow", {})
    lod_asset_path = str(lod_row.get("assetPath", ""))
    if lod_asset_path and unreal.EditorAssetLibrary.does_asset_exist(lod_asset_path):
        lod_mesh = unreal.EditorAssetLibrary.load_asset(lod_asset_path)
        lod_anim_path = str(lod_row.get("animPath", ""))
        lod_anim = unreal.EditorAssetLibrary.load_asset(lod_anim_path) if (lod_anim_path and unreal.EditorAssetLibrary.does_asset_exist(lod_anim_path)) else None
        for idx, y_cm in enumerate(lod_row.get("yPositionsCm", [])):
            loc = unreal.Vector(float(lod_row.get("xCm", -360.0)), float(y_cm), 0.0)
            rot = _rot(lod_row.get("rotationDeg", [0.0, 0.0, 0.0]))
            spawned = actor_subsys.spawn_actor_from_class(unreal.SkeletalMeshActor, loc, rot)
            spawned.set_actor_label(f"QT_RunnerUE03_LOD{idx}")
            skc = spawned.skeletal_mesh_component
            skc.set_skinned_asset_and_update(lod_mesh)
            # UE ForcedLodModel is 1-based (1 = LOD0, 2 = LOD1, 3 = LOD2, 4 = LOD3)
            skc.set_editor_property("forced_lod_model", idx + 1)
            if lod_anim is not None:
                skc.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
                skc.set_animation(lod_anim)
                skc.play(True)

    # Fixed CameraActors
    for cam in manifest.get("cameras", []):
        loc = _vec(cam["locationCm"])
        rot = _look_at_rotator(cam["locationCm"], cam["lookAtCm"])
        cam_actor = actor_subsys.spawn_actor_from_class(unreal.CameraActor, loc, rot)
        cam_actor.set_actor_label(f"QT_Cam_{cam['id']}")
        cc = cam_actor.get_editor_property("camera_component")
        cc.set_field_of_view(float(cam.get("fovDeg", 50.0)))
        cc.set_aspect_ratio(16.0 / 9.0)

    if not level_subsys.save_current_level():
        raise RuntimeError(f"Konnte Testkarte nicht speichern: {map_pkg}")
    unreal.log(f"[QualityTest] Testkarte gespeichert: {map_pkg}")


def main() -> int:
    here = pathlib.Path(__file__).resolve().parent
    manifest_path = pathlib.Path(os.environ.get("QT_MANIFEST", str(here / "quality_manifest.json")))
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    build_quality_map(manifest)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
