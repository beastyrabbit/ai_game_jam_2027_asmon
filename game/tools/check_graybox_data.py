#!/usr/bin/env python3
"""Prueft game/Content/Data/graybox.json gegen das erwartete Format fuer Auftrag 2.

Geprueft wird:
- Vollstaendigkeit und Datentypen aller Felder (units, outside, lift, boxes, markers)
- Vollstaendigkeit und Benennung aller herausnehmbaren Sperren und Tore
- Lage aller Spieler-Startplaetze und Gegner-Marker ausserhalb von Kloetzen
"""

from __future__ import annotations

import json
import math
import pathlib
import sys
from typing import Any

KNOWN_BOX_KINDS = {
    "floor",
    "wall",
    "ceiling",
    "ramp",
    "cover",
    "door",
    "rail",
    "machine",
    "egg",
}

STATIC_DOOR_ZONES = {"wandbild"}

EXPLICIT_GATE_ZONES = {
    "bodenplatte_porter",
    "letzte_tuer",
    "tuer_rueckweg",
    "nest_letzte_eier",
    "nest_sperre",
    "porter_sperre",
    "nest_einstieg",
    "nest_ausstieg",
}

GATE_PREFIXES = ("sperre_", "schleusentor_")

# Kapselmasse aus OutpostCharacter.cpp (R=36, HH=92) und OutpostEnemy.cpp (R=48, HH=60)
PLAYER_RADIUS = 36.0
PLAYER_HEIGHT = 184.0
ENEMY_RADIUS = 48.0
ENEMY_HEIGHT = 120.0


def is_finite_number(value: Any) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(value)


def is_vec3(value: Any, *, positive: bool = False) -> bool:
    if not isinstance(value, list) or len(value) != 3:
        return False
    for v in value:
        if not is_finite_number(v):
            return False
        if positive and v <= 0.0:
            return False
    return True


def is_str_list(value: Any) -> bool:
    return isinstance(value, list) and all(isinstance(item, str) and bool(item.strip()) for item in value)


def world_to_box_local(point: list[float], box: dict[str, Any]) -> tuple[float, float, float]:
    """Transformiert einen Weltpunkt in das lokale Koordinatensystem eines Klotzes (UE FRotator)."""
    cx, cy, cz = box["center"]
    dx, dy, dz = point[0] - cx, point[1] - cy, point[2] - cz

    yaw = math.radians(box["yaw"])
    pitch = math.radians(box["pitch"])
    cy_v, sy_v = math.cos(yaw), math.sin(yaw)
    cp_v, sp_v = math.cos(pitch), math.sin(pitch)

    # Rueckdrehung: erst -Yaw um Z, dann -Pitch um Y (in UE hebt +Pitch das lokale +X nach +Z).
    x1 = dx * cy_v + dy * sy_v
    y1 = -dx * sy_v + dy * cy_v
    z1 = dz

    lx = x1 * cp_v + z1 * sp_v
    ly = y1
    lz = -x1 * sp_v + z1 * cp_v
    return lx, ly, lz


def distance_to_box(point: list[float], box: dict[str, Any]) -> float:
    lx, ly, lz = world_to_box_local(point, box)
    hx, hy, hz = (s * 0.5 for s in box["size"])
    qx = max(abs(lx) - hx, 0.0)
    qy = max(abs(ly) - hy, 0.0)
    qz = max(abs(lz) - hz, 0.0)
    return math.sqrt(qx * qx + qy * qy + qz * qz)


def point_strictly_inside_box(point: list[float], box: dict[str, Any], eps: float = 0.5) -> bool:
    lx, ly, lz = world_to_box_local(point, box)
    hx, hy, hz = (s * 0.5 for s in box["size"])
    return abs(lx) < hx - eps and abs(ly) < hy - eps and abs(lz) < hz - eps


def is_gate_zone(zone: str, outside: dict[str, Any], lift: dict[str, Any]) -> bool:
    if zone in EXPLICIT_GATE_ZONES or zone.startswith(GATE_PREFIXES):
        return True
    if zone in outside.get("arrivalOpen", []):
        return True
    if zone in outside.get("openAfterH2", []):
        return True
    if zone in outside.get("outerGates", []):
        return True
    if zone == outside.get("roofGate"):
        return True
    if zone in lift.get("openAtBottom", []):
        return True
    if zone in lift.get("openAtTop", []):
        return True
    return False


def validate_graybox(path: pathlib.Path) -> tuple[list[str], dict[str, int]]:
    errors: list[str] = []
    stats: dict[str, int] = {}

    if not path.is_file():
        return [f"Datei nicht gefunden: {path}"], stats

    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        return [f"JSON konnte nicht gelesen werden: {exc}"], stats

    if not isinstance(data, dict):
        return ["Wurzelobjekt muss ein JSON-Objekt sein."], stats

    # 1. Top-Level-Felder pruefen
    for key in ("units", "outside", "lift", "boxes", "markers"):
        if key not in data:
            errors.append(f"Pflichtfeld auf oberster Ebene fehlt: '{key}'")

    if "units" in data and (not isinstance(data["units"], str) or not data["units"].strip()):
        errors.append("Feld 'units' muss ein nicht-leerer Text sein.")

    outside = data.get("outside")
    if not isinstance(outside, dict):
        errors.append("Feld 'outside' muss ein Objekt sein.")
        outside = {}
    else:
        for key in ("arrivalOpen", "openAfterH2", "outerGates"):
            if key not in outside or not is_str_list(outside[key]):
                errors.append(f"Feld 'outside.{key}' fehlt oder ist keine Liste nicht-leerer Namen.")
        if "roofGate" not in outside or not isinstance(outside["roofGate"], str) or not outside["roofGate"].strip():
            errors.append("Feld 'outside.roofGate' fehlt oder ist leer.")
        ladder = outside.get("ladder")
        if not isinstance(ladder, list) or len(ladder) != 2 or not all(is_vec3(p) for p in ladder):
            errors.append("Feld 'outside.ladder' muss genau zwei 3D-Punkte enthalten.")

    lift = data.get("lift")
    if not isinstance(lift, dict):
        errors.append("Feld 'lift' muss ein Objekt sein.")
        lift = {}
    else:
        if "activate" not in lift or not isinstance(lift["activate"], str) or not lift["activate"].strip():
            errors.append("Feld 'lift.activate' fehlt oder ist leer.")
        for key in ("movingZones", "openAtBottom", "openAtTop"):
            if key not in lift or not is_str_list(lift[key]):
                errors.append(f"Feld 'lift.{key}' fehlt oder ist keine Liste nicht-leerer Namen.")
        lift_path = lift.get("path")
        if not isinstance(lift_path, list) or len(lift_path) < 2 or not all(is_vec3(p) for p in lift_path):
            errors.append("Feld 'lift.path' muss mindestens zwei 3D-Punkte enthalten.")

    # 2. Kloetze pruefen
    raw_boxes = data.get("boxes")
    valid_boxes: list[dict[str, Any]] = []
    zones_present: set[str] = set()
    door_zones: set[str] = set()

    if not isinstance(raw_boxes, list) or not raw_boxes:
        errors.append("Feld 'boxes' fehlt oder ist leer.")
    else:
        for idx, box in enumerate(raw_boxes):
            if not isinstance(box, dict):
                errors.append(f"boxes[{idx}]: Eintrag ist kein Objekt.")
                continue
            ok = True
            zone = box.get("zone")
            kind = box.get("kind")
            if not isinstance(zone, str) or not zone.strip():
                errors.append(f"boxes[{idx}]: Feld 'zone' fehlt oder ist leer.")
                ok = False
            if not isinstance(kind, str) or kind not in KNOWN_BOX_KINDS:
                errors.append(f"boxes[{idx}]: Unbekanntes oder fehlendes Feld 'kind': {kind!r}")
                ok = False
            if not is_vec3(box.get("center")):
                errors.append(f"boxes[{idx}] ({zone}): Feld 'center' ist kein gueltiger 3D-Vektor.")
                ok = False
            if not is_vec3(box.get("size"), positive=True):
                errors.append(f"boxes[{idx}] ({zone}): Feld 'size' muss drei positive Zahlen enthalten.")
                ok = False
            if not is_finite_number(box.get("yaw")):
                errors.append(f"boxes[{idx}] ({zone}): Feld 'yaw' fehlt oder ist keine gueltige Zahl.")
                ok = False
            if not is_finite_number(box.get("pitch")):
                errors.append(f"boxes[{idx}] ({zone}): Feld 'pitch' fehlt oder ist keine gueltige Zahl.")
                ok = False
            if ok:
                valid_boxes.append(box)
                zones_present.add(zone)
                if kind == "door":
                    door_zones.add(zone)

    # 3. Sperren und Tore vollstaendig benannt und in boxes vorhanden
    named_references: list[tuple[str, str]] = []
    for field in ("arrivalOpen", "openAfterH2", "outerGates"):
        for zone in outside.get(field, []) if isinstance(outside.get(field), list) else []:
            named_references.append((f"outside.{field}", zone))
    if isinstance(outside.get("roofGate"), str) and outside["roofGate"].strip():
        named_references.append(("outside.roofGate", outside["roofGate"]))
    for field in ("movingZones", "openAtBottom", "openAtTop"):
        for zone in lift.get(field, []) if isinstance(lift.get(field), list) else []:
            named_references.append((f"lift.{field}", zone))
    for zone in sorted(EXPLICIT_GATE_ZONES):
        named_references.append(("auftrag2", zone))

    for source, zone in named_references:
        if zone not in zones_present:
            errors.append(f"Benannte Sperre/Zone '{zone}' aus {source} kommt in 'boxes' nicht vor.")

    for zone in sorted(door_zones):
        if zone in STATIC_DOOR_ZONES:
            continue
        if not is_gate_zone(zone, outside, lift):
            errors.append(f"Tuer-Zone '{zone}' (kind='door') ist weder als Sperre/Tor noch als festes Teil benannt.")

    gate_zones = sorted({b["zone"] for b in valid_boxes if is_gate_zone(b["zone"], outside, lift)})
    gate_box_count = sum(1 for b in valid_boxes if b["zone"] in gate_zones)

    # 4. Marker pruefen
    raw_markers = data.get("markers")
    valid_markers: list[tuple[int, dict[str, Any]]] = []
    player_markers: list[tuple[int, dict[str, Any]]] = []
    enemy_markers: list[tuple[int, dict[str, Any]]] = []
    light_markers: list[tuple[int, dict[str, Any]]] = []

    if not isinstance(raw_markers, list) or not raw_markers:
        errors.append("Feld 'markers' fehlt oder ist leer.")
    else:
        for idx, marker in enumerate(raw_markers):
            if not isinstance(marker, dict):
                errors.append(f"markers[{idx}]: Eintrag ist kein Objekt.")
                continue
            ok = True
            kind = marker.get("kind")
            name = marker.get("name")
            if not isinstance(kind, str) or not kind.strip():
                errors.append(f"markers[{idx}]: Feld 'kind' fehlt oder ist leer.")
                ok = False
            if not isinstance(name, str) or not name.strip():
                errors.append(f"markers[{idx}]: Feld 'name' fehlt oder ist leer.")
                ok = False
            if not is_vec3(marker.get("pos")):
                errors.append(f"markers[{idx}] ({name}): Feld 'pos' ist kein gueltiger 3D-Vektor.")
                ok = False
            if "yaw" in marker and not is_finite_number(marker["yaw"]):
                errors.append(f"markers[{idx}] ({name}): Feld 'yaw' ist keine gueltige Zahl.")
                ok = False
            if kind == "player" and not is_finite_number(marker.get("yaw")):
                errors.append(f"markers[{idx}] ({name}): Spieler-Startplatz hat kein gueltiges 'yaw'.")
                ok = False
            if ok:
                valid_markers.append((idx, marker))
                if kind == "player":
                    player_markers.append((idx, marker))
                elif kind == "enemy":
                    enemy_markers.append((idx, marker))
                elif kind == "light":
                    light_markers.append((idx, marker))

    if not player_markers:
        errors.append("Kein Spieler-Startplatz (kind='player') in 'markers' vorhanden.")
    elif not any(m["name"] == "Soft Landing" for _, m in player_markers):
        errors.append("Erwarteter Haupt-Startplatz 'Soft Landing' fehlt in 'markers'.")
    if not enemy_markers:
        errors.append("Keine Gegner-Marker (kind='enemy') in 'markers' vorhanden.")
    if not light_markers:
        errors.append("Keine Licht-Marker (kind='light') in 'markers' vorhanden.")

    # 5. Startplaetze und Gegner ausserhalb von Kloetzen pruefen
    obstacle_boxes = [b for b in valid_boxes if b["kind"] not in ("floor", "ramp")]
    for kind_label, group, radius, heights in (
        ("player", player_markers, PLAYER_RADIUS, (50.0, PLAYER_HEIGHT * 0.5, PLAYER_HEIGHT - PLAYER_RADIUS)),
        ("enemy", enemy_markers, ENEMY_RADIUS, (ENEMY_RADIUS + 4.0, ENEMY_HEIGHT - ENEMY_RADIUS)),
    ):
        for idx, marker in group:
            pos = marker["pos"]
            name = marker["name"]

            # Pruefung A: Fusspunkt selbst darf nicht im Inneren eines Klotzes liegen.
            for box in valid_boxes:
                if point_strictly_inside_box(pos, box, eps=1.0):
                    errors.append(
                        f"markers[{idx}] ({kind_label} '{name}' @ {pos}): "
                        f"Fusspunkt liegt innerhalb von Klotz '{box['zone']}' ({box['kind']}) "
                        f"center={box['center']} size={box['size']}."
                    )
                    break

            # Pruefung B: Koerperkapsel ueber dem Boden darf keinen soliden Klotz schneiden.
            for box in obstacle_boxes:
                for h in heights:
                    probe = [pos[0], pos[1], pos[2] + h]
                    dist = distance_to_box(probe, box)
                    if dist < radius - 1.0:
                        errors.append(
                            f"markers[{idx}] ({kind_label} '{name}' @ {pos}): "
                            f"Kapsel (R={radius:.0f} cm, z+{h:.0f} cm) schneidet Klotz "
                            f"'{box['zone']}' ({box['kind']}) center={box['center']} size={box['size']} "
                            f"(Abstand {dist:.1f} cm)."
                        )
                        break

    stats = {
        "boxes": len(valid_boxes),
        "static_boxes": len(valid_boxes) - gate_box_count,
        "gate_zones": len(gate_zones),
        "gate_boxes": gate_box_count,
        "markers": len(valid_markers),
        "player_spawns": len(player_markers),
        "enemy_spawns": len(enemy_markers),
        "lights": len(light_markers),
    }
    return errors, stats


def main() -> int:
    default_path = pathlib.Path(__file__).resolve().parents[1] / "Content" / "Data" / "graybox.json"
    target = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else default_path

    errors, stats = validate_graybox(target)
    if stats:
        print(
            f"Pruefung {target}: {stats['boxes']} Kloetze "
            f"({stats['static_boxes']} fest, {stats['gate_boxes']} in {stats['gate_zones']} Sperren), "
            f"{stats['player_spawns']} Startplaetze, {stats['enemy_spawns']} Gegner, {stats['lights']} Lichter."
        )

    if errors:
        print(f"FEHLER ({len(errors)}):", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    print("OK: graybox.json entspricht dem erwarteten Format.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
