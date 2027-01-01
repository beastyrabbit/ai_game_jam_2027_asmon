"""Wave handover. The weapon meshes stay in the character library."""

from math import cos, sin, tau

import cult
import field_stock
import quarters
import service
from corekit import Layout, cm, read
from forms import Part
from metal import block, pipe
from service import A, D, R, U, W, Y, Z, bolts, rod, seam

NAME = "altar"
MILL = True
SHIFT = (132, -132, 0)


def saddle(p):
    block(p, D, (-0.61, 0, 1.53), (0.17, 1.87, 0.194), radius=0.036)
    block(p, "Locker", (-0.877, 0, 1.73), (0.073, 1.542, 1.41), radius=0.03)
    for s in (-1, 1):
        block(p, "Brass", (-0.834, 0, 1.73 + s * 0.661), (0.031, 1.48, 0.023))
        block(p, "Brass", (-0.834, 0.724 * s, 1.73), (0.031, 0.024, 1.298))
        for j in range(7):
            rod(
                p,
                "Bright",
                (-0.837, s * 0.726, 1.131 + j * 0.197),
                (-0.806, s * 0.726, 1.131 + j * 0.197),
                0.015,
                6,
            )
        for j in range(4):
            p.box(
                "Parker",
                (-0.828, 0, 1.73 + s * (0.348 + j * 0.057)),
                (0.039, 0.652, 0.023),
            )
        y = 0.464 * s
        block(p, A, (-0.735, y, 1.55), (0.41, 0.152, 0.456), radius=0.037)
        block(p, W, (-0.287, y, 1.42), (0.76, 0.114, 0.095))
        p.beam(R, (-0.595, y, 1.23), (-0.132, y, 1.395), 0.067)
        rod(p, A, (-0.577, y - 0.095, 1.55), (-0.577, y + 0.095, 1.55), 0.107)
        rod(p, "Brass", (-0.577, y - 0.109, 1.55), (-0.577, y + 0.109, 1.55), 0.073)
        p.box(U, (-0.241, y, 1.478), (0.512, 0.119, 0.037))
        p.box(A, (0.042, y, 1.53), (0.072, 0.127, 0.212), pitch=-12)
        seam(p, (-0.454, y - 0.05, 1.374), (-0.148, y - 0.05, 1.374))
        for i in range(7 if not p.lod else 3):
            p.box(D, (-0.436 + 0.063 * i, y, 1.496), (0.021, 0.116, 0.011))
        bolts(p, 0.082, y, 1.53, 0.036, 0.054)
        for z in (1.21, 1.91):
            block(p, A, (-0.833, s * 0.828, z), (0.186, 0.114, 0.322))
            bolts(p, -0.738, s * 0.828, z, 0.034, 0.113)


def clasp(p):
    for s in (-1, 1):
        rod(p, "Grease", (0, s * 0.084, 0), (0, s * 0.116, 0), 0.073, 24)
        rod(p, "Brass", (0, s * 0.113, 0), (0, s * 0.128, 0), 0.05, 16)
        rod(p, Z, (0, s * 0.125, 0), (0, s * 0.135, 0), 0.026, 6)
    block(p, U, (0.053, 0, 0.136), (0.107, 0.112, 0.037), pitch=-20)
    rod(p, Z, (0, -0.093, 0), (0, 0.093, 0), 0.059)
    block(p, R, (0.035, 0, 0.105), (0.081, 0.103, 0.288), pitch=-20)
    p.box(Y, (0.074, 0, 0.211), (0.116, 0.144, 0.062))


def votive(p):
    # Shallow spun offering bowl, used fuses, oil flask and folded slip.
    p.lathe(
        A,
        [
            (0.025, 0.001),
            (0.122, 0.003),
            (0.16, 0.063),
            (0.164, 0.099),
            (0.149, 0.105),
            (0.134, 0.065),
            (0.113, 0.023),
            (0.025, 0.022),
        ],
        0,
        360,
        p.N * 3,
    )
    p.arc("Brass", 0.162, 0.169, 0.085, 0.097, 0, 360, p.N * 3)
    for i in range(7 if p.lod < 2 else 3):
        a = i * 2.39
        x, y = 0.084 * cos(a), 0.084 * sin(a)
        rod(p, Z, (x, y, 0.021), (x, y, 0.046 + 0.008 * i), 0.027, 8)
        rod(p, U, (x, y, 0.045 + 0.008 * i), (x, y, 0.052 + 0.008 * i), 0.016, 6)
    pipe(
        p,
        R,
        [(0.008, 0.231, z) for z in (0.001, 0.022, 0.126, 0.159, 0.186)],
        [0.051, 0.062, 0.059, 0.028, 0.023],
        p.N + 3,
    )
    rod(p, "Brass", (0.008, 0.231, 0.184), (0.008, 0.231, 0.21), 0.029)
    for z in (0.032, 0.104):
        rod(p, "Brass", (0.008, 0.231, z), (0.008, 0.231, z + 0.013), 0.061, 22)
    for i in range(4):
        p.box(
            "Order" if i == 3 else W,
            (0, -0.238, 0.006 + 0.01 * i),
            (0.19, 0.132, 0.009),
            yaw=i * 2,
        )


def materials(bank, specs, root):
    import bpy
    import common

    for name, tint in [("Slate", (0.26, 0.281, 0.276)), ("Break", (0.49, 0.42, 0.336))]:
        m = bank[name] = common.material("Ref_" + name, tint, 0.93)
        spec = specs[m.name] = {
            "base": "../fotos/C_Beton.png",
            "control": "../fotos/H_Beton.png",
            "tintLinear": list(tint),
            "roughness": 0.92,
            "metallic": 0,
            "repeatM": 4,
            "bumpM": 0.006,
            "bumpStrength": 0.47,
        }
        nd = m.node_tree.nodes
        link = m.node_tree.links.new
        bs = next(n for n in nd if n.type == "BSDF_PRINCIPLED")
        col = nd.new("ShaderNodeTexImage")
        col.image = bpy.data.images.load(
            str(root / "altar" / spec["base"]), check_existing=True
        )
        mix = nd.new("ShaderNodeMixRGB")
        mix.blend_type = "MULTIPLY"
        mix.inputs[0].default_value = 1
        mix.inputs[2].default_value = (*tint, 1)
        link(col.outputs[0], mix.inputs[1])
        link(mix.outputs[0], bs.inputs["Base Color"])
        h = nd.new("ShaderNodeTexImage")
        h.image = bpy.data.images.load(
            str(root / "altar" / spec["control"]), check_existing=True
        )
        h.image.colorspace_settings.name = "Non-Color"
        n = nd.new("ShaderNodeSeparateColor")
        link(h.outputs[0], n.inputs[0])
        b = nd.new("ShaderNodeBump")
        b.inputs["Strength"].default_value = 0.47
        b.inputs["Distance"].default_value = 0.006
        link(n.outputs[0], b.inputs["Height"])
        link(b.outputs[0], bs.inputs["Normal"])


def rubble(p):
    # Fracture courses lean away from the hidden rifle, leaving a flat sole.
    for j, (cx, w, z, h) in enumerate(
        [
            (-0.24, 1.73, 0.218, 0.44),
            (-0.29, 1.41, 0.535, 0.353),
            (-0.411, 1.12, 0.734, 0.204),
        ]
    ):
        rows = []
        for t in (0, 0.08, 0.68, 0.91, 1):
            ring = []
            for i in range(3 * p.N + 2):
                a = tau * i / (3 * p.N + 2)
                f = (
                    0.91
                    + 0.112 * sin(t * 4)
                    + 0.04 * cos(9 * a + j)
                    + 0.09 * sin(13 * a + j + t * 3)
                    + 0.022 * sin(73 * a)
                )
                ring.append(
                    (
                        cx + 0.327 * f * cos(a),
                        0.5 * w * f * sin(a),
                        z
                        + (t - 0.5) * h
                        + 0.023 * sin(a * 3 + j)
                        + 0.012 * sin(a * 11 + t),
                    )
                )
            rows.append(ring)
        p.solid(rows, ["Slate", "Slate", "Break"][j])
    from random import Random

    rng = Random(83)
    for i in range((78, 31, 9)[p.lod]):
        a = rng.uniform(-1.6, 1.6)
        r = rng.uniform(0.44, 1.06)
        x, y = r * 0.64 * cos(a), r * sin(a)
        if abs(y) < 0.21:
            continue
        size = rng.uniform(0.03, 0.147) if i < 18 else rng.uniform(0.017, 0.05)
        rim = [
            (
                size * rng.uniform(0.57, 1.13) * cos(t * tau / 7),
                size * rng.uniform(0.57, 1.13) * sin(t * tau / 7),
            )
            for t in range(7)
        ]
        p.solid(
            [
                [
                    (x + dx * f, y + dy * f, z * size + dx * 0.22 - dy * 0.182)
                    for dx, dy in rim
                ]
                for f, z in ((0.93, -0.34), (1, 0.126), (0.58, 0.55))
            ],
            "Slate" if i % 3 else "Break",
        )
    p.box("Slate", (0.221, 0, 0.031), (0.404, 0.329, 0.073), yaw=4, collision=True)
    # Broken end cap fitted over the old stone. One chipped edge and a low stock stop.
    p.box("Locker", (-0.41, 0, 0.812), (0.502, 0.976, 0.078), yaw=-2)
    for side in (-1, 1):
        block(
            p,
            "Parker",
            (-0.229, 0.385 * side, 0.739),
            (0.237, 0.133, 0.252),
            pitch=-16,
            radius=0.016,
        )
        bolts(p, -0.102, 0.385 * side, 0.741, 0.034, 0.054)
        p.box("Stripe", (-0.099, 0.385 * side, 0.757), (0.017, 0.097, 0.024))
        p.box("Locker", (-0.06, 0.39 * side, 0.537), (0.166, 0.094, 0.29), pitch=-18)
        for z in (0.47, 0.534, 0.601):
            rod(p, "Brass", (0.012, 0.39 * side, z), (0.041, 0.39 * side, z), 0.023, 8)
    p.box("Boot", (0.285, 0, 0.077), (0.167, 0.165, 0.025))
    p.box("Parker", (0.377, 0, 0.091), (0.032, 0.191, 0.069))
    cult.hull(p, (-0.51, -0.607, 0), (-0.045, 0.607, 0.708))


def tray(p):
    block(p, A, (0, 0, 0.024), (0.213, 0.361, 0.048))
    for s in (-1, 1):
        p.box(Y, (0, s * 0.175, 0.049), (0.203, 0.018, 0.031))
    for j in range(4):
        rod(
            p,
            R,
            (-0.053, -0.119 + j * 0.074, 0.047),
            (-0.053, -0.119 + j * 0.074, 0.069),
            0.033,
        )


def preview_objects(bank, site, layout):
    obj = {}
    for key, fn in [
        ("SM_Cult_Schrein", cult.shrine),
        ("SM_Quartier_Kerzen", quarters.votive),
    ]:
        import journey
        import kit

        mats = site.mats if site else kit.materials(journey.PALETTE)
        p = Part(0)
        fn(p)
        obj[key] = p.object(key, mats)
        obj[key].hide_render = True
    horn = service.layout()
    for row in horn.rows:
        if (
            row["zone"] == "raum4_innenhof"
            and row.get("switch", "").startswith("h2b_speaker_shrine")
            or row["zone"] == "raum4_innenhof"
            and row["mesh"] == "SM_Service_Mast"
        ):
            if row.get("switch", "").endswith("_off"):
                continue
            row.pop("parentIndex", None)
            row.pop("switch", None)
            row.pop("hidden", None)
            layout.rows.append(row)
    layout.sockets = horn.sockets
    layout.finish()
    for part in ("Siegel", "Trichter", "Mast", "Fahne", "Leuchte", "Hebel"):
        p = Part(0)
        field_stock.capture(p)
        service.KIT[part](p)
        key = "SM_Service_" + part
        ob = obj[key] = p.object(key, bank)
        field_stock.project(p, ob.data)
        ob.hide_render = True
    return obj


KIT = {
    "Bettung": saddle,
    "Riegel": clasp,
    "Gaben": votive,
    "Stein": rubble,
    "Schale": tray,
}


def layout():
    w = Layout(NAME)
    d = w.data
    w.zone = "raum4_innenhof"
    d["relocate"] = []
    for item in read("zustaende/fertig.json")["instances"]:
        if item["mesh"] == "SM_Lager_Feldlicht" and item["cm"] in (
            [1548.987, 1299.096, 0],
            [1299.096, 1548.987, 0],
        ):
            d["relocate"].append(
                {"mesh": item["mesh"], "cm": item["cm"], "delta": SHIFT}
            )
        if item["mesh"] not in ("SM_Cult_Schrein", "SM_Quartier_Kerzen"):
            continue
        d["relocate"].append({"mesh": item["mesh"], "cm": item["cm"], "delta": SHIFT})
        w.rows.append(
            dict(
                item,
                cm=[round(a + b, 3) for a, b in zip(item["cm"], SHIFT, strict=True)],
                zone=w.zone,
                useUCX=item["mesh"] == "SM_Cult_Schrein",
                switch="early_shrine",
                hidden=False,
            )
        )
    d["phases"] = {
        "vorposten": {"show": ["early_shrine"], "hide": []},
        "fertig": {"show": [], "hide": ["early_shrine"]},
    }
    root = w.put("Bettung", (15.32, -12.68, 0), 135)
    for s in (-1, 1):
        for occupied in (True, False):
            w.child(
                root,
                "Riegel",
                (0.042, 0.464 * s, 1.6),
                pitch=0 if occupied else -118,
                state="loaded" if occupied else "empty",
                visible=occupied,
            )
        for i in range(4):
            w.child(
                root,
                "SM_Service_Siegel",
                (
                    -0.732,
                    s * 0.828,
                    1.947 - 0.103 * i if i < 2 else 1.262 - 0.103 * (i - 2),
                ),
            )
    w.child(root, "Gaben", (0.144, 0, 0.842))
    w.child(root, "Schale", (-0.354, 0, 0.842))
    w.child(root, "SM_Service_Siegel", (-0.314, 0, 0.894), pitch=90, state="loose_seal")
    w.pair("h7_take_patience", "loaded", "empty")
    d["attachments"]["patience"] = {
        "anchorCm": w.rows[root]["cm"],
        "centreCm": cm(w.at(root, (-0.226, 0, 1.68))),
        "yaw": 135,
        "showUntil": "h7_take_patience",
        "supportWidthCm": 92.8,
    }
    w.zone = "aussen_hof"
    site = w.put("Stein", (-13, -57, 0), 90, useUCX=True)
    d["attachments"]["calder_rifle"] = {
        "stockCm": cm(w.at(site, (0.257, 0, 0.09))),
        "yaw": 90,
        "pitch": 68,
        "showAfter": "h7_hold_south_wall",
        "hideAfter": "calder_rifle",
        "marksBefore": 7,
        "marksAfter": 8,
    }
    d["attachments"]["blessing"] = {
        "mesh": "SM_Service_Siegel",
        "target": "calder_rifle",
        "socket": "Stock",
        "after": "h7_bring_calder_rifle",
        "normalLocal": [1, 0, 0],
    }
    d["events"]["h7_bring_calder_rifle"] = {"show": [], "hide": ["loose_seal"]}
    return w


views = {
    "shrine": (
        (11.35, -8.13, 1.88),
        (14.55, -13.21, 1.61),
        31,
        ["loaded", "empty"],
        "raum4_innenhof",
    ),
    "gifts": ((13.86, -11.16, 1.67), (15.48, -12.84, 1.21), 52, [], "raum4_innenhof"),
    "stone": ((-11.97, -54.49, 1.39), (-13, -57.12, 0.42), 39, [], "aussen_hof"),
}
