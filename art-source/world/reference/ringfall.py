"""Segment the existing arcs. A fixed sequence starts at claw release, in UE cm."""

import itertools
from functools import partial
from math import atan2, degrees

import brood
import finish
import fixtures
import kit
from corekit import Layout, cm, meters, read
from forms import Part, chamfer, polar
from mathutils import Vector
from metal import pipe

NAME = "ringfall"
CENTER = Vector((-22, -18, -26))
ZONE = "nest6_hoehle"
NAMES = ("West", "Mitte", "Ost")
ARC = [Vector(polar(7.16, -28 + 9.33 * (2 * j + 1), 0)) for j in range(3)]
# Keep the east/west access and the three sheltered sectors clear.
LANDINGS = ((23, 32, 55), (99, 111, 144), (214, 239, 250), (277, 300, 326))


def section(p, index):
    # Classify whole solids, preserving every shared edge from the intact part.
    src = Part(p.lod)
    runs = []
    solid = src.solid

    def capture(rows, mat, collision=False):
        runs.append((len(src.v), len(src.f)))
        solid(rows, mat, collision)

    src.solid = capture
    brood.ring(src)
    runs.append((len(src.v), len(src.f)))
    for (a, i), (b, k) in itertools.pairwise(runs):
        if src.slots[i] == brood.H:
            continue
        mid = sum(map(Vector, src.v[a:b]), Vector()) / (b - a)
        angle = degrees(atan2(mid.y, mid.x))
        if (0 if angle < -9.34 else 2 if angle > 9.32 else 1) != index:
            continue
        base = len(p.v) - a
        p.v.extend(Vector(v) - ARC[index] for v in src.v[a:b])
        p.f.extend([[base + v for v in face] for face in src.f[i:k]])
        p.slots.extend("Altmetall" if m == "Restlicht" else m for m in src.slots[i:k])
    assert max(Vector(v).length for v in p.v) < 2.05


def hanging(p):
    for i in range(3):
        x = 0.17 * i
        p.box(
            "Bruchkern", (x, 0.45 * i - 0.5, 0.16 * i), (0.47, 0.35, 0.32), pitch=23 * i
        )
        pipe(
            p,
            "Altmetall",
            [
                (x + 0.12, 0.45 * i - 0.5, 0.16 * i),
                (-0.49, 0.47 * i - 0.52, -0.46),
                (-0.59 + i * 0.1, 0.59 * i - 0.64, -1.21 - 0.28 * i),
            ],
            0.041,
            6,
        )
    brood.resin(p, (0, -0.81, 0.14), (-0.56, 0.74, -0.45), 1.3, 445)


def rubble(p):
    from random import Random

    rng = Random(112)
    for j in range((12, 8, 4)[p.lod]):
        a = j * 137.5
        x, y, _ = polar(0.21 * j**0.5, a, 0)
        size = 0.31 if j < 3 else rng.uniform(0.066, 0.184)
        shape = chamfer(size, size * 0.64, 0.02)
        pts = [
            (x + u * rng.uniform(0.8, 1.14), y + v * rng.uniform(0.85, 1.08))
            for u, v in shape
        ]
        p.solid(
            [
                [(u, v, -0.035) for u, v in pts],
                [(u, v, size * rng.uniform(0.38, 0.99)) for u, v in pts],
            ],
            "Bruchkern",
        )
        p.slots[-1] = "Elfenbein" if j % 3 != 1 else "Altmetall"


KIT = {name: partial(section, index=i) for i, name in enumerate(NAMES)}
KIT.update(Rest=hanging, Schutt=rubble)


def materials(bank, specs, root):
    source = kit.materials(brood.PALETTE)
    finish.apply(source)
    bank.update(source)
    specs.update(read("brut/material.json"))


def layout():
    w = Layout(NAME)
    w.zone = ZONE
    cave = read("brut/hoehle.json")
    indices = [
        i for i, r in enumerate(cave["instances"]) if r["mesh"] == "SM_Brut_Ringbruch"
    ]
    assert indices == [133, 134, 135, 136]
    tracks = []
    for group, i in enumerate(indices):
        r = cave["instances"][i]
        for j, name in enumerate(NAMES):
            start = meters(fixtures.world_cm(r, ARC[j]))
            a = LANDINGS[group][j]
            end = CENTER + Vector(polar(15.15 + 0.46 * (j % 2), a, 0))
            idx = w.put(
                name,
                start,
                -r["yaw"],
                pitch=r["pitch"],
                roll=r["roll"],
                state="ring_falling",
                visible=False,
            )
            duration = 1.542 + 0.012 * j + 0.008 * group
            keys = []
            for n in range(17):
                t = n / 16
                point = start.lerp(end, t)
                point.z = start.z - (start.z - end.z - 0.64) * t * t
                if i == 135 and j == 0:
                    # An initial downward impulse clears the hind leg before frame 34.
                    point.z -= 1.65 * (4 * t * (1 - t))
                keys.append(
                    {
                        "timeSec": round(duration * t, 5),
                        "cm": cm(point),
                        "yaw": round(r["yaw"] + (93 + 17 * j) * t, 4),
                        "pitch": round(
                            r["pitch"] + (-1) ** group * (57 + j * 21) * t, 4
                        ),
                        "roll": round(
                            r["roll"] + (-1) ** j * (146 - 10 * group) * t, 4
                        ),
                    }
                )
            w.put("Schutt", end, a + 31 * j, state="ring_ground", visible=False)
            tracks.append(
                {
                    "sourceIndex": i,
                    "instanceIndex": idx,
                    "groundIndex": idx + 1,
                    "keys": keys,
                }
            )
        a = (59, 138, 220, 305)[group]
        w.put(
            "Rest",
            CENTER + Vector(polar(19.2, a, 10.64)),
            a,
            state="ring_torn",
            visible=False,
        )
    w.data["sequence"] = {
        "timeOrigin": "claws_released",
        "releaseClipSec": 0.4,
        "bodyContactClipSec": 58 / 30,
        "clipEndSec": 2.4,
        "bodyBoundsCm": [[-3694.6, 1149.3], [-1332.0, 2452.4]],
        "onTrackEnd": "swapToGroundIndex",
        "scene": "brut/hoehle",
        "caveIndices": indices,
        "caveLightIndices": [
            i for i, l in enumerate(cave["lights"]) if l.get("ownerIndex") in indices
        ],
        "collision": False,
        "damage": 0,
        "physics": False,
        "interpolation": "linear",
        "tracks": tracks,
        "durationSec": max(k["keys"][-1]["timeSec"] for k in tracks),
        "reset": {
            "intact": True,
            "show": [],
            "hide": ["ring_falling", "ring_ground", "ring_torn"],
        },
        "release": {
            "intact": False,
            "show": ["ring_falling", "ring_torn"],
            "hide": ["ring_ground"],
        },
        "after": {
            "intact": False,
            "show": ["ring_ground", "ring_torn"],
            "hide": ["ring_falling"],
        },
    }
    return w


def tune(data):
    # Nested event includes three complete snapshots instead of a toggle.
    data["events"]["h8_brood_release"] = data.pop("sequence")


def preview_frame(layout, keys, site):
    event = layout.data["events"]["h8_brood_release"]
    from ring_state import sample

    state = sample(event, 0.98 if "ring_falling" in keys else 2 if keys else -1)
    site.remove_arcs = not state["intact"]
    for index, pose in state["poses"].items():
        layout.rows[index].update(pose)


shot = ((-36, -18, -24.3), (-22, -18, -17.2), 16)
views = {
    "arc": (*shot, [], ZONE),
    "drop": (*shot, ["ring_falling", "ring_torn"], ZONE),
    "after": (*shot, ["ring_ground", "ring_torn"], ZONE),
    "ground": (
        (-16.7, -9.6, -24.48),
        (-13.25, -5.52, -25.72),
        30,
        ["ring_ground", "ring_torn"],
        ZONE,
    ),
}
