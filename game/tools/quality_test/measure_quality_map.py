#!/usr/bin/env python3
"""Headless Unreal Engine 5.9 camera capture & performance measurement script for L_QualityTest.

Runs ONE matrix preset (QT_PRESET=lumen_on_nanite_on|lumen_on_nanite_off|lumen_off_nanite_on|lumen_off_nanite_off)
or aggregates all 4 JSON preset results into a Markdown comparison report (--aggregate).

Usage (outside UE, aggregation only):
  python measure_quality_map.py --aggregate --out-dir C:\\UE\\log\\vorschau-spiel\\qualitaet --report _bmad-output/technik/qualitaet-testbericht.md
"""

from __future__ import annotations

import argparse
import json
import os
import pathlib
import statistics
import time
from typing import Any

try:
    import unreal  # type: ignore

    IN_UNREAL = True
except ImportError:
    unreal = None
    IN_UNREAL = False


def aggregate_reports(manifest: dict[str, Any], out_dir: pathlib.Path, report_path: pathlib.Path) -> int:
    rows: list[dict[str, Any]] = []
    for preset in manifest.get("matrix", []):
        pid = str(preset["id"])
        mfile = out_dir / pid / "metrics.json"
        if mfile.is_file():
            rows.append(json.loads(mfile.read_text(encoding="utf-8")))
        else:
            rows.append({"preset": pid, "label": preset["label"], "status": "MISSING"})

    lines = [
        "# Testkarte Qualitaet: Lumen x Nanite Messbericht",
        "",
        f"Karte: `{manifest.get('mapPackage', '/Game/QualityTest/L_QualityTest')}`",
        "",
        "| Konfiguration | Lumen | Nanite | Schnitt ms | P95 ms | FPS (Schnitt) | Kamerabilder | Status |",
        "| --- | --- | --- | ---: | ---: | ---: | ---: | --- |",
    ]
    for r in rows:
        if r.get("status") == "MISSING":
            lines.append(f"| `{r['preset']}` ({r.get('label', '')}) | - | - | - | - | - | 0 | FEHLT |")
            continue
        avg_ms = float(r.get("avg_frame_ms", 0.0))
        p95_ms = float(r.get("p95_frame_ms", 0.0))
        fps = (1000.0 / avg_ms) if avg_ms > 0.0 else 0.0
        lines.append(
            f"| `{r['preset']}` ({r.get('label', '')}) | {'AN' if r.get('lumen') else 'AUS'} | "
            f"{'AN' if r.get('nanite') else 'AUS'} | {avg_ms:.2f} | {p95_ms:.2f} | {fps:.1f} | "
            f"{len(r.get('screenshots', []))} | **{r.get('status', 'OK')}** |"
        )

    lines.extend(["", "## Kameras", ""])
    for cam in manifest.get("cameras", []):
        lines.append(f"- `{cam['id']}`: {cam['label']} (Position `{cam['locationCm']}`, Ziel `{cam['lookAtCm']}`, FOV {cam['fovDeg']}°)")

    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Qualitaets-Messbericht geschrieben: {report_path}")
    return 0


def run_ue_preset_capture(manifest: dict[str, Any], preset_id: str, out_dir: pathlib.Path, res_x: int, res_y: int) -> int:
    preset = next((p for p in manifest.get("matrix", []) if p["id"] == preset_id), None)
    if preset is None:
        raise ValueError(f"Unbekanntes Matrix-Preset: {preset_id}")

    map_pkg = str(manifest.get("mapPackage", "/Game/QualityTest/L_QualityTest"))
    level_subsys = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsys = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsys.load_level(map_pkg):
        raise RuntimeError(f"Konnte Testkarte nicht laden: {map_pkg}")

    world = unreal.EditorLevelLibrary.get_editor_world()
    # Apply deterministic render CVars for this matrix cell
    for k, v in preset.get("cvars", {}).items():
        unreal.SystemLibrary.execute_console_command(world, f"{k} {v}")
    unreal.SystemLibrary.execute_console_command(world, "t.MaxFPS 0")
    unreal.SystemLibrary.execute_console_command(world, "r.VSync 0")
    unreal.SystemLibrary.execute_console_command(world, "r.ScreenPercentage 100")

    preset_dir = out_dir / preset_id
    preset_dir.mkdir(parents=True, exist_ok=True)

    # Locate all spawned CameraActors by label
    cams_by_label: dict[str, Any] = {}
    for actor in actor_subsys.get_all_level_actors():
        lbl = str(actor.get_actor_label())
        if lbl.startswith("QT_Cam_"):
            cams_by_label[lbl] = actor

    frame_samples_ms: list[float] = []
    captured: list[dict[str, Any]] = []
    per_cam_metrics: list[dict[str, Any]] = []

    for cam in manifest.get("cameras", []):
        cid = str(cam["id"])
        lbl = f"QT_Cam_{cid}"
        cam_actor = cams_by_label.get(lbl)
        if cam_actor is None:
            unreal.log_warning(f"[QualityTest] Kamera fehlt in Level: {lbl}")
            continue

        # Move editor viewport camera to exact CameraActor transform
        level_subsys.set_level_viewport_camera_info(cam_actor.get_actor_location(), cam_actor.get_actor_rotation())

        # Warmup + measure wall-clock tick/render step intervals for this viewpoint
        cam_samples: list[float] = []
        for i in range(24):
            t0 = time.perf_counter()
            unreal.EditorLevelLibrary.editor_invalidate_viewports()
            dt_ms = (time.perf_counter() - t0) * 1000.0
            if i >= 6:
                cam_samples.append(dt_ms)
                frame_samples_ms.append(dt_ms)

        shot_path = preset_dir / f"{cid}.png"
        task = unreal.AutomationLibrary.take_high_res_screenshot(res_x, res_y, str(shot_path), camera=cam_actor)
        captured.append({"camera": cid, "file": str(shot_path), "task_valid": task is not None})
        per_cam_metrics.append(
            {
                "camera": cid,
                "avg_ms": round(statistics.mean(cam_samples), 3) if cam_samples else 0.0,
                "max_ms": round(max(cam_samples), 3) if cam_samples else 0.0,
            }
        )

    sorted_s = sorted(frame_samples_ms)
    p95_idx = min(len(sorted_s) - 1, int(len(sorted_s) * 0.95)) if sorted_s else 0
    metrics = {
        "preset": preset_id,
        "label": preset["label"],
        "lumen": bool(preset["lumen"]),
        "nanite": bool(preset["nanite"]),
        "cvars": preset["cvars"],
        "resolution": [res_x, res_y],
        "sample_count": len(frame_samples_ms),
        "avg_frame_ms": round(statistics.mean(frame_samples_ms), 3) if frame_samples_ms else 0.0,
        "p95_frame_ms": round(sorted_s[p95_idx], 3) if sorted_s else 0.0,
        "max_frame_ms": round(max(frame_samples_ms), 3) if frame_samples_ms else 0.0,
        "per_camera": per_cam_metrics,
        "screenshots": captured,
        "status": "OK" if len(captured) == len(manifest.get("cameras", [])) else "PARTIAL",
    }
    (preset_dir / "metrics.json").write_text(json.dumps(metrics, indent=2, ensure_ascii=False), encoding="utf-8")
    unreal.log(f"[QualityTest] Preset {preset_id} abgeschlossen: {len(captured)} Kameras, avg={metrics['avg_frame_ms']} ms")
    return 0


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Measure and capture Quality Test Map presets")
    p.add_argument("--manifest", default=os.environ.get("QT_MANIFEST", ""))
    p.add_argument("--preset", default=os.environ.get("QT_PRESET", "lumen_on_nanite_on"))
    p.add_argument("--out-dir", default=os.environ.get("QT_OUT_DIR", r"C:\UE\log\vorschau-spiel\qualitaet"))
    p.add_argument("--report", default=os.environ.get("QT_REPORT", ""))
    p.add_argument("--res-x", type=int, default=int(os.environ.get("QT_RES_X", "1920")))
    p.add_argument("--res-y", type=int, default=int(os.environ.get("QT_RES_Y", "1080")))
    p.add_argument("--aggregate", action="store_true")
    return p.parse_args()


def main() -> int:
    args = parse_args()
    here = pathlib.Path(__file__).resolve().parent
    repo_root = here.parent.parent.parent
    manifest_path = pathlib.Path(args.manifest) if args.manifest else (here / "quality_manifest.json")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    out_dir = pathlib.Path(args.out_dir)

    if args.aggregate:
        report_path = pathlib.Path(args.report) if args.report else (repo_root / "_bmad-output" / "technik" / "qualitaet-testbericht.md")
        return aggregate_reports(manifest, out_dir, report_path)

    if not IN_UNREAL:
        raise SystemExit("Fuer Messungen bitte in UnrealEditor-Cmd.exe ausfuehren (oder --aggregate fuer die Auswertung nutzen).")
    return run_ue_preset_capture(manifest, args.preset, out_dir, args.res_x, args.res_y)


if __name__ == "__main__":
    raise SystemExit(main())
