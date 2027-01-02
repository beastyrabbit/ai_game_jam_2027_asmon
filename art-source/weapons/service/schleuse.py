"""Entwurf 04. Shell loops remain a separate exterior accessory on the stock."""

import numpy as np
from mathutils import Matrix as M
import arsenal as a
from hardkit import STEEL as S, DARK as D, GLASS as G, RED as R

name = "Schleuse"
item = "schrotflinte"
number = 4
capacity = 6
rpm = 95
reload = 2.4
insert = 0.65
fire_steps = 18
heads = dict(
    root=(0, 0, 0),
    magazine=(10.04, 0, -0.55),
    bolt=(25, 0, 1.3),
    trigger=(3.1, 0, 0.8),
    sight=(2.65, 0, 9.92),
    loops=(-18, 0, 4),
    stock=(-9, 0, 4.4),
    bells=(42, 0, 5.88),
)
parts = dict(
    Hull="root",
    Feed="magazine",
    Carriage="bolt",
    Trigger="trigger",
    Sight="sight",
    Loops="loops",
    Stock="stock",
    Bells="bells",
)
angles = {"Stock": ("Z", -7)}
sockets = dict(
    Grip_R=("root", (0, 0, 0)),
    Foregrip_L=("bolt", (26.25, -2.44, -2.02)),
    Stock=("root", (-33.54, 2.38, -4.25)),
    Muzzle=("bells", (51, 0, 5.88)),
    Muzzle_L=("bells", (51, 2.44, 5.88)),
    Muzzle_R=("bells", (51, -2.44, 5.88)),
    Eject=("root", (10, -4.45, 6.51)),
    Sight=("root", (2.65, 0, 9.92)),
    Magazine=("magazine", (10.04, 2.84, -0.83)),
    MagTarget=("root", (10.04, 0, -2.66)),
    Charm=("stock", (-28.13, 3.18, -1.34)),
    Seal=("root", (8.3, 4.45, 6.25)),
    ShellLoop=("stock", (-18.5, 2.75, 4)),
)
extras = dict(
    reserve_loop_mesh="Schleuse_Loops",
    pump_travel_cm=3.35,
    shell_loop_item="magazin-schlaufe",
)
events = {
    "Fire": {
        "shot": 0,
        "kick": 0.0666666667,
        "draw": 0.17,
        "eject": 0.30,
        "open": 0.34,
        "lock": 0.52,
        "reset": 0.60,
    },
    "Reload": {
        "release": 0.36,
        "clear": 0.66,
        "exchange": 0.96,
        "insert": 1.56,
        "draw": 1.74,
        "open": 1.98,
        "lock": 2.25,
        "ready": 2.4,
    },
}


def model():
    p = a.lock()
    p.groups["Loops"] = p.groups.pop("Feed")
    for group in ("Feed", "Sight", "Stock", "Bells"):
        p.groups[group] = []
    for ob in list(p.body):
        q = np.array([v.co[:] for v in ob.data.vertices])
        x, y, z = q.min(0)
        u, d, v = q.max(0)
        key = None
        if x < -9 and v > 0:
            key = "Stock"
        if x > 41 and v < 8.65 and z > 2.91:
            key = "Bells"
        if x > 45 and z > 8:
            key = "Sight"
        if key:
            p.body.remove(ob)
            p.groups[key].append(ob)
    # Only the shoe is visible when seated. The upper cassette emerges on reload.
    p.group("Feed")
    p.box(8.39, 11.69, -1.85, 5.98, 5.68, S, cut=0.35, w=0.11)
    p.box(8.33, 11.75, 5.28, 6.29, 5.86, D, cut=0.18, w=0.075)
    for x in (8.85, 10.1):
        p.box(x, x + 1.07, 0.43, 5.24, 0.18, D, 2.86, 0.27, 0.052)
        p.box(x + 0.17, x + 0.9, 0.67, 4.93, 0.11, R, 2.96, 0.21, 0.04)
        p.box(x + 0.12, x + 0.95, 4.19, 4.99, 0.14, a.BRASS, 2.98, 0.12, 0.036)
    p.box(8.32, 11.76, -2.66, -1.39, 6.26, D, cut=0.26, w=0.11)
    p.box(8.59, 11.4, -2.22, -1.74, 0.19, a.BRASS, 3.12, 0.12, 0.028)
    for i in range(6):
        x = 8.72 + i * 0.432
        p.box(x, x + 0.206, -1.34, -0.6, 0.15, R, 2.88, 0.085, 0.031)
    p.group("Stock")
    p.disc(-28.13, -1.34, 0.66, 0.54, a.BRASS, 2.84, 16)
    p.disc(-28.13, -1.34, 0.39, 0.18, G, 3.09, 16)
    p.bolts((-28.95, 3.7, 2.58, 0.31), (-8.99, 4.66, 2.52, 0.23))
    for j in range(7):
        x = -33.12 + 0.128 * j
        p.box(
            x, x + 1.79, -4.94 + 1.46 * j, -4.68 + 1.46 * j, 0.18, S, 2.995, 0.09, 0.033
        )
    p.group("Loops")
    for i in range(5):
        x = -23.61 + i * 2.56
        p.panel(
            [(x - 0.44, 4.91), (x + 0.46, 4.91), (x + 0.51, 5.17), (x - 0.39, 5.17)],
            0.17,
            D,
            4.834,
            0.022,
        )
        p.disc(x, 2.97, 0.238, 0.137, a.BRASS, 5.16, 12)
        p.disc(x, 2.97, 0.102, 0.069, G, 5.24, 10)
    # A raised shoe remains behind if the iron sights are hidden.
    p.group()
    p.box(-2.51, 7.88, 9.14, 9.92, 3.18, D, cut=0.22, w=0.085)
    p.box(5.41, 10.96, 5.43, 7.09, 0.24, a.BRASS, 4.227, 0.25, 0.072)
    p.box(5.79, 10.46, 5.65, 6.87, 0.13, S, 4.385, 0.23, 0.053)
    p.bolts((4.41, 6.17, 4.23, 0.23), (11.02, 3.49, 4.2, 0.19))
    p.group("Sight")
    p.box(-1.91, 3.77, 9.83, 10.42, 3.71, S, cut=0.17, w=0.065)
    p.box(-1.69, -0.21, 10.13, 11.06, 0.87, D, 1.29, 0.19, 0.072)
    p.box(-1.76, -1.69, 10.48, 10.84, 0.49, a.BRASS, 1.29, 0.021, 0.015)
    p.box(46.43, 48.56, 9.43, 10.7, 0.58, D, cut=0.23, w=0.072)
    p.box(46.36, 46.56, 10.11, 10.51, 0.38, a.BRASS, cut=0.06, w=0.023)
    p.group("Bells")
    for side in (-1, 1):
        for i in range(3):
            p.pipe(
                44.77 + i * 0.84, 45.12 + i * 0.84, 5.88, 2.497, S, 2.44 * side, n=20
            )
    p.group("Carriage")
    p.bolts((16.74, 1.03, 3.84, 0.22), (33.75, 1.43, 4, 0.27))
    return p


def frame(t, clip):
    d = {k: M.Identity(4) for k in heads}
    if clip == "Fire":
        u = np.interp(t, [0, 0.17, 0.34, 0.52], [0, 0, 1, 0])
        pivot = M.Translation(heads["trigger"])
        pull = np.interp(t, [0, 2 / 30, 0.17], [0, 1, 0])
        d["trigger"] = pivot @ M.Rotation(0.23 * pull, 4, "Y") @ pivot.inverted()
    else:
        u = np.interp(t, [0, 1.74, 1.98, 2.25], [0, 0, 1, 0])
        travel = np.interp(
            t, [0, 0.36, 0.66, 0.96, 1.26, 1.56], [0, 0, 0.52, 1, 0.54, 0]
        )
        travel = travel * travel * (3 - 2 * travel)
        side = max(0, 2 * travel - 1)
        d["magazine"] = M.Translation((0, 5.6 * side**2, -16.2 * travel))
    d["bolt"] = M.Translation((-extras["pump_travel_cm"] * u * u * (3 - 2 * u), 0, 0))
    return d
