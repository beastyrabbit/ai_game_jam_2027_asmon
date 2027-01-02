"""Entwurf 05. Keep the original display, stock, three shrouds and box silhouette."""

import numpy as np
from mathutils import Matrix as M
import hardkit as h
import arsenal as a
from hardkit import STEEL as S, DARK as D, EDGE as E, GLASS as G

name = "Patience"
item = "patience"
number = 5
capacity = 75
rpm = 520
reload = 2.9
insert = 0.72
fire_steps = 3
heads = dict(
    root=(0, 0, 0),
    magazine=(19.4, 0, -3.3),
    bolt=(9, 0, 7.6),
    trigger=(3.1, 0, 0.8),
    sight=(0.5, 0, 13.89),
    jacket=(31, 0, 11.8),
    stock=(-17, 0, 6),
    brake=(65.48, 0, 6.84),
)
parts = dict(
    Hull="root",
    Feed="magazine",
    Carriage="bolt",
    Trigger="trigger",
    Sight="sight",
    Jacket="jacket",
    Stock="stock",
    Brake="brake",
)
angles = {"Foregrip_L": ("X", 32), "Stock": ("Z", -6)}
sockets = dict(
    Grip_R=("root", (0, 0, 0)),
    Foregrip_L=("root", (39.47, 1.3, -2.276)),
    Stock=("root", (-22.44, 3.38, 3.5)),
    Muzzle=("brake", (77.24, 0, 6.84)),
    Eject=("root", (8, -7.16, 8.05)),
    Sight=("root", (0.5, 0, 13.89)),
    Magazine=("magazine", (19.42, 0, -3.22)),
    MagTarget=("root", (19.42, 0, -18.14)),
    Charm=("stock", (-18.78, 4.87, 3.8)),
    Seal=("jacket", (45.32, 5.89, 5.13)),
    payload=("root", (1, 0, 14)),
)
extras = dict(
    story_marks=[7, 8],
    story_switch=dict(
        parameter="StoryMarks",
        default=7,
        material="M_Patience_Eighth",
        opacity_mask="StoryMarks > 7.5",
    ),
    payload=[1, 0, 14],
    drone_plate_cm=[16, 10, 4.1],
    drone_plate_center_cm=[1, 0, 15.75],
    spinup_interval_multipliers=[1.55, 1.30, 1.12],
)
events = {
    "Fire": {"shot": 0, "eject": 1 / 30, "reset": 0.1},
    "Reload": {
        "release": 0.435,
        "clear": 0.90,
        "exchange": 1.27,
        "insert": 2.088,
        "latch": 2.46,
        "ready": 2.9,
    },
}


def model():
    p = a.patience()
    for part in ["Sight", "Jacket", "Stock", "Brake"]:
        p.groups[part] = []
    for ob in list(p.body):
        q = np.array([v.co[:] for v in ob.data.vertices])
        x, y, z = q.min(0)
        u, d, v = q.max(0)
        key = None
        if x < -18.5 and u < 0:
            key = "Stock"
        if z > 12.75 and u < 5:
            key = "Sight"
        if x > 65 and x < 77.2:
            key = "Brake"
        if (
            x > 13
            and u < 55.1
            and z >= 2.86
            and v > 4.5
            and ob.name.split(".")[0] not in ("sleeve", "crown")
        ):
            key = "Jacket"
        if key:
            p.body.remove(ob)
            p.groups[key].append(ob)
    # The unmounted magazine and belt stay together. Separate moving plates have
    # their own bones so hiding a factory part never hides the receiver.
    p.group("Stock")
    p.box(-19.72, -11.46, 4.52, 9.42, 0.94, S, 4.78, 0.42, 0.11)
    plate = h.box("Memory", -19.43, -11.88, 4.84, 9.12, 0.28, D, 5.34, 0.27)
    for j in range(8):
        x = -18.96 + j * 0.864 + 0.044 * np.sin(43 * j)
        z = 5.85 + 0.09 * np.sin(2.4 * j)
        u = x + 0.39 + 0.11 * np.sin(17 * j)
        v = z + 2.12 + 0.16 * np.cos(j * 4)
        profile = [(x, z), (x + 0.21, z + 0.06), (u + 0.19, v - 0.07), (u, v)]
        if j < 7:
            h.cut(plate, h.prism("Cut", profile, 0.43, D, 5.55))
            p.add(h.prism("Inlay", profile, 0.042, a.BRASS, 5.384), 0)
        else:
            # Leave the substrate intact. There must be no empty groove at seven.
            p.add(h.prism("Eighth", profile, 0.038, a.LIGHT, 5.49), 0)
    p.add(plate, 0.021)
    p.bolts((-19.96, 6.62, 4.37, 0.27), (-12.2, 9.89, 4.44, 0.24))
    p.disc(-18.78, 3.8, 0.72, 0.56, a.BRASS, 4.51, 16)
    p.disc(-18.78, 3.8, 0.4, 0.12, G, 4.81, 14)
    # Worn rubber butt seams.
    for i in range(6):
        p.box(
            -22.29,
            -21.08,
            2.47 + i * 0.89,
            2.68 + i * 0.89,
            0.19,
            S,
            3.77,
            0.069,
            0.024,
        )
    p.group("Jacket")
    for x in (16.88, 32.5, 50.1):
        p.bolts((x, 11.46, 5.71, 0.245))
    p.box(42.89, 47.78, 4.04, 6.33, 0.23, S, 5.765, 0.38, 0.053)
    p.box(43.2, 47.47, 4.31, 6.06, 0.1, D, 5.84, 0.22, 0.025)
    for i in range(5):
        x = 18.1 + i * 2.88
        p.box(x, x + 0.112, 7.58, 7.96, 0.14, E, 6.072, 0.03, 0.015)
    # Raised access strip with stepped clamps on the otherwise smooth lid.
    p.box(13.45, 51.58, 12.76, 13.07, 5.87, S, cut=0.15, w=0.048)
    for x in (14.31, 29.52, 49.71):
        p.box(x, x + 0.54, 12.87, 13.27, 6.53, D, cut=0.07, w=0.043)
    for i in range(10):
        x = 33.17 + i * 1.52
        p.box(x, x + 0.68, 13.03, 13.12, 3.8, G, cut=0.03, w=0.014)
    p.group("Sight")
    p.box(-3.4, 4.28, 13.64, 14.01, 4.6, S, cut=0.15)
    p.box(-3.42, -3.34, 14.2, 15.11, 2.24, G, cut=0.01, w=0.017)
    p.box(-3.46, -3.39, 14.52, 14.84, 0.23, a.BRASS, cut=0.018, w=0.012)
    p.disc(1.8, 14.76, 0.49, 0.32, S, 1.78, 14)
    p.group("Carriage")
    p.box(6.41, 11.36, 7.09, 8.53, 0.145, G, 7, 0.28, 0.036)
    for j in range(4):
        p.box(
            10.24 + j * 0.44, 10.38 + j * 0.44, 7.14, 8.45, 0.12, S, 7.071, 0.041, 0.018
        )
    p.group("Feed")
    p.box(15.1, 23.91, -14.5, -13.1, 0.18, D, 6.512, 0.23, 0.033)
    p.bolts((15.64, -13.81, 6.61, 0.21), (23.28, -13.81, 6.61, 0.21))
    for j in range(6):
        x = 16.48 + j * 0.99
        p.box(x, x + 0.44, -14.03, -13.53, 0.12, E, 6.618, 0.03, 0.02)
    return p


def frame(t, clip):
    d = {k: M.Identity(4) for k in heads}
    if clip == "Fire":
        u = np.interp(t, [0, 1 / 30, 0.1], [0, 1, 0])
        pivot = M.Translation(heads["trigger"])
        d["trigger"] = pivot @ M.Rotation(0.23 * u, 4, "Y") @ pivot.inverted()
    else:
        u = np.interp(t, [0, 2.12, 2.46, 2.72], [0, 0, 1, 0])
        travel = np.interp(
            t, [0, 0.435, 0.9, 1.27, 1.6, 2.088], [0, 0, 0.65, 1, 0.65, 0]
        )
        travel = travel * travel * (3 - 2 * travel)
        d["magazine"] = M.Translation((0, 5 * travel**2, -26 * travel))
    d["bolt"] = M.Translation((-3.05 * u, 0, 0))
    return d
