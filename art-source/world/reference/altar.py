"""Wave handover. The weapon meshes stay in the character library."""

from math import cos, sin, tau

import cult
import quarters
from corekit import Layout, read
from forms import Part
from metal import block, pipe
from service import A, D, R, U, W, Y, Z, bolts, rod, seal

NAME = "altar"


def saddle(p):
    block(p, D, (-0.61, 0, 1.53), (0.17, 1.87, 0.194), radius=0.036)
    for s in (-1, 1):
        y = 0.464 * s
        block(p, A, (-0.735, y, 1.55), (0.41, 0.152, 0.456), radius=0.037)
        block(p, W, (-0.287, y, 1.42), (0.76, 0.114, 0.095))
        p.beam(R, (-0.595, y, 1.23), (-0.132, y, 1.395), 0.067)
        rod(p, A, (-0.577, y - 0.095, 1.55), (-0.577, y + 0.095, 1.55), 0.107)
        rod(p, Y, (-0.577, y - 0.109, 1.55), (-0.577, y + 0.109, 1.55), 0.073)
        p.box(U, (-0.241, y, 1.478), (0.512, 0.119, 0.037))
        p.box(A, (0.042, y, 1.53), (0.072, 0.127, 0.212), pitch=-12)
        bolts(p, 0.082, y, 1.53, 0.036, 0.054)
        for z in (1.21, 1.91):
            block(p, A, (-0.833, s * 0.828, z), (0.186, 0.114, 0.322))
            bolts(p, -0.738, s * 0.828, z, 0.034, 0.113)


def clasp(p):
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
    p.arc(Y, 0.162, 0.169, 0.085, 0.097, 0, 360, p.N * 3)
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
    rod(p, Y, (0.008, 0.231, 0.184), (0.008, 0.231, 0.21), 0.029)
    for i in range(4):
        p.box(W, (0, -0.238, 0.006 + 0.01 * i), (0.19, 0.132, 0.009), yaw=i * 2)


def rubble(p):
    # Fracture courses lean away from the hidden rifle, leaving a flat sole.
    for j, (cx, w, z, h) in enumerate(
        [
            (-0.24, 1.73, 0.218, 0.44),
            (-0.29, 1.41, 0.577, 0.295),
            (-0.411, 1.12, 0.789, 0.166),
        ]
    ):
        rows = []
        for t in (0, 0.16, 0.87, 1):
            ring = []
            for i in range(p.N + 4):
                a = tau * i / (p.N + 4)
                f = 0.86 + 0.113 * sin(t * 4) + 0.065 * cos(7 * a + j)
                ring.append(
                    (
                        cx + 0.327 * f * cos(a),
                        0.5 * w * f * sin(a),
                        z + (t - 0.5) * h + 0.027 * sin(a * 3 + j),
                    )
                )
            rows.append(ring)
        p.solid(rows, "Stone")
    for s in (-1, 1):
        for i in range(4 if not p.lod else 2):
            p.box(
                "Stone",
                (0.078 + i * 0.08, (0.267 + 0.095 * i) * s, 0.065),
                (0.207, 0.114, 0.115),
                i * 64,
                pitch=i * 8,
            )
    p.box("Stone", (0.221, 0, 0.031), (0.404, 0.329, 0.073), yaw=4, collision=True)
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


def preview_objects(bank):
    obj = {}
    for key, fn in [
        ("SM_Cult_Schrein", cult.shrine),
        ("SM_Quartier_Kerzen", quarters.votive),
        ("SM_Service_Siegel", seal),
    ]:
        p = Part(0)
        fn(p)
        palette = {
            "Panzerstahl": A,
            "Rostblech": R,
            "Schreinblech": W,
            "Segeltuch": D,
            "Blank": Z,
            "Glut": "Sodium",
            "Wachs": W,
            "Funke": "Sodium",
            "Gummi": U,
            "Oel": U,
            "Ocker": Y,
            "Altweiss": W,
            "Flicken": D,
        }
        mats = {m: bank[palette.get(m, m)] for m in set(p.slots)}
        obj[key] = p.object(key, mats)
        obj[key].hide_render = True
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
    for item in read("zustaende/fertig.json")["instances"]:
        if item["mesh"] not in ("SM_Cult_Schrein", "SM_Quartier_Kerzen"):
            continue
        w.rows.append(
            dict(
                item,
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
    root = w.put("Bettung", (14, -14, 0), 135)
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
        "centreCm": w.at(root, (-0.226, 0, 1.68))[:],
        "yaw": 135,
        "showUntil": "h7_take_patience",
        "supportWidthCm": 92.8,
    }
    from corekit import cm

    d["attachments"]["patience"]["centreCm"] = cm(
        d["attachments"]["patience"]["centreCm"]
    )
    w.zone = "aussen_hof"
    site = w.put("Stein", (-13, -57, 0), 90, useUCX=True)
    d["attachments"]["calder_rifle"] = {
        "stockCm": cm(w.at(site, (0.257, 0, 0.072))),
        "yaw": 90,
        "pitch": 73,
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
    "shrine": ((11.35, -10.51, 2.1), (14.16, -14.16, 1.54), 32, [], "raum4_innenhof"),
    "stone": ((-11.92, -55.21, 1.04), (-13, -57.12, 0.42), 48, [], "aussen_hof"),
}
