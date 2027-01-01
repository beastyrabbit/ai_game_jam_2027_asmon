"""Frame the interaction at its actual position with nearby architecture and working fixtures."""

import json
from pathlib import Path

import bastion
import descent
import journey
import landing
from mathutils import Vector
from preview_kit import light
from scene import setup


def context(site, loc, target, zone, plants, prefix):
    journey.LIB.update(Landing=landing.KIT, Bastion=bastion.KIT, Descent=descent.KIT)
    indoor = zone == "raum4_innenhof"
    sources = ["zustaende/vorposten"] if indoor else ["bastion/szene", "landing/szene"]
    enclosed = zone.startswith(("raum2", "raum3", "raum4a", "raum4b", "nest"))
    if prefix in ("SM_Outlook_", "SM_Props_") and indoor:
        sources = ["zustaende/fertig"]
    if enclosed:
        sources = ["brut/hoehle"] if zone in ("nest5_wandbild", "nest6_hoehle") else []
    for file in sources:
        d = json.loads((journey.ROOT / (file + ".json")).read_text())
        if zone == "nest6_hoehle":
            for lamp in d["lights"]:
                if "aimCm" in lamp:
                    src = light(
                        "AREA",
                        journey.metres(lamp["cm"]),
                        journey.metres(lamp["aimCm"]),
                        lamp["colorLinear"],
                        lamp["powerW"],
                        lamp["diameterCm"] / 100,
                    )
                    src.data.use_custom_distance = True
                    src.data.cutoff_distance = lamp["rangeCm"] / 100
        for r in d["instances"]:
            if getattr(site, "remove_arcs", False) and r["mesh"] == "SM_Brut_Ringbruch":
                continue
            if r.get("hidden") or r["mesh"] == "SM_Cult_Horn":
                continue
            if prefix == "SM_Props_" and zone == "ferne":
                continue
            if (
                prefix == "SM_Props_"
                and zone == "nest6_hoehle"
                and r["mesh"] == "SM_Brut_Eigruppe"
                and r["cm"][0] > -1500
                and r["cm"][1] < 1000
            ):
                continue
            if (journey.metres(r["cm"]) - Vector(target)).length > 44 and r[
                "mesh"
            ] != "SM_Landing_Ufer":
                continue
            site.rows.append(r)
    if zone == "aussen_hof" and target[0] > 50:
        site.put("Cult_Geschuetzsockel", (61, 7, 1.2))
    site.load(Path(plants))
    print("World pieces", len(site.objects), flush=True)
    if enclosed:
        site.scene.view_settings.exposure = -1.58 if zone == "nest6_hoehle" else 1.15
    elif indoor:
        light("AREA", (0, -3, 19), (11, -13, 1), (1, 0.92, 0.78), 4100, 11)
        light("AREA", (10, -10, 5), target, (0.74, 0.86, 1), 204, 4)
    else:
        setup(site.scene, 16, 1440)
        site.scene.view_settings.exposure = (
            -1.72 if target[1] < -50 or zone == "aussen_dach" else -0.55
        )
