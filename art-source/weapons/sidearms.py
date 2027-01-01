"""Assault rifle and service pistol: original game props, outside shape only.

Origin is the top of the grip, +X is the muzzle, units are centimetres.
Moving parts (magazine, bolt or slide, trigger) are separate objects.
"""
import hardkit as h
from hardkit import CREAM, DARK, GOLD, RED, RUST, STEEL

b = h.bevel


def chunky(parts, width, stock=1.0, front=1.0):
    """Widen the whole weapon and shorten stock and fore-end without touching grip or trigger."""
    for o in parts:
        for v in o.data.vertices:
            v.co.y *= width
            if v.co.x < -9:
                v.co.x = -9 + (v.co.x + 9) * stock
            elif v.co.x > 22:
                v.co.x = 22 + (v.co.x - 22) * front
        o.data.update()
    return parts


def rifle(mats):
    P = []
    # cream lower body, as on Spare's weapon in trupp-06
    P.append(b(h.prism("lower", [(-5, 0.2), (4, 0.2), (6, -1.6), (22, -1.6), (25, 1), (28, 1), (28, 6.2), (-3, 6.2), (-5, 4.6)], 5.4, CREAM), .35))
    P.append(b(h.prism("upper", [(-11, 5.6), (30, 5.6), (30, 9.2), (9, 9.2), (7, 10.2), (-7, 10.2), (-11, 8.2)], 4.3, STEEL), .3))
    # long shroud with an open side window and the rust-coloured guide inside
    sh = h.prism("shroud", [(9, 8.6), (50, 8.6), (53, 10), (53, 13.2), (50.5, 14.6), (15, 14.6), (9, 12.2)], 5.6, CREAM, taper=0.72)
    h.cut(sh, h.box("w", 16, 43, 9.9, 12.7, 20, DARK, cut=.8), h.box("t", 20, 40, 13.6, 16, 1.6, DARK), h.bar("fb", 51, 56, 11.6, 1.05, DARK, 12))
    P.append(b(sh, .32))
    P.append(h.box("window_core", 15, 44, 9.4, 13.1, 2.4, DARK))
    P += [b(h.box(f"guide{i}", x, x + 5.2, 10.0, 12.4, 3.1, RUST), .2) for i, x in enumerate((20, 28, 36))]
    # lower fore-end: cream blocks with painted bands between them
    P.append(h.box("fore_core", 27, 50, 1.4, 7.4, 4.0, DARK))
    for i, (x0, x1, m) in enumerate([(28.4, 33.4, RUST), (33.9, 43.4, CREAM), (43.9, 47, RED), (47.5, 52.5, CREAM)]):
        P.append(b(h.prism(f"fore{i}", [(x0, 1.9), (x0 + .5, .6), (x1 - .5, .6), (x1, 1.9), (x1, 7.9), (x0, 7.9)], 5.5, m), .28))
    # heavy square muzzle
    P.append(h.bar("barrel", 50, 60, 5.2, 1.75, STEEL, 8))
    P.append(b(h.bar("collar", 53, 55.2, 5.2, 2.5, DARK, 8), .2))
    mz = h.box("muzzle", 58, 69.5, 2.5, 7.9, 5.0, STEEL, cut=.9)
    h.cut(mz, h.box("vent", 60.5, 66, 3.9, 6.5, 20, DARK, cut=.5), h.bar("bore", 66.6, 72, 5.2, 1.3, DARK, 12))
    P.append(b(mz, .28))
    P.append(h.bar("muzzle_core", 59, 66.7, 5.2, 1.35, DARK, 12))
    # open stock: cream cheek bar, dark strut, broad butt plate
    P.append(b(h.prism("cheek", [(-33, 5.4), (-9, 5.8), (-9, 9.6), (-12, 10.6), (-30, 10.6), (-33, 9.8)], 4.8, CREAM, taper=.8), .32))
    P.append(b(h.prism("strut", [(-33, -4.4), (-30, -4.4), (-9, .6), (-4, .6), (-4, 3.2), (-10, 3.2), (-33, -1.6)], 3.0, STEEL), .25))
    P.append(b(h.prism("butt", [(-38, -7.6), (-33.6, -7), (-32.4, -5), (-32.4, 10.6), (-33.6, 11.8), (-37, 11.8), (-38.6, 9)], 5.0, STEEL), .35))
    P += [h.box(f"rib{i}", -39.0, -37.2, z, z + 1.5, 4.0, DARK) for i, z in enumerate((-5.4, -2.2, 1.0, 4.2, 7.4))]
    P.append(b(h.box("stock_band", -29, -26.4, 5.1, 10.9, 5.1, RED), .2))
    # grip, guard, magazine collar
    P.append(b(h.prism("grip", [(-4.4, .6), (1.9, .6), (.9, -4), (-1.2, -11.2), (-7.4, -11.2), (-5.6, -4)], 3.6, DARK), .5, 2))
    P.append(b(h.box("grip_cap", -7.9, -.8, -12.3, -11, 3.9, STEEL), .25))
    gd = h.prism("guard", [(.6, .4), (9.6, .4), (9.6, -3.6), (8.2, -4.9), (1.6, -4.9), (.2, -3.8)], 2.0, STEEL)
    h.cut(gd, h.prism("gh", [(1.5, .9), (8.8, .9), (8.8, -3.2), (7.8, -4.1), (2, -4.1), (1.2, -3.4)], 10, DARK))
    P.append(b(gd, .12))
    P.append(b(h.box("well", 9.2, 20.4, -3.6, -.6, 5.8, STEEL, cut=.5), .25))
    # sights and small hardware, a gold stud is the only ornament
    P.append(b(h.prism("rear_sight", [(10, 11.5), (15, 14), (15, 16.4), (13, 16.4), (10, 13)], 2.6, STEEL), .15))
    P.append(b(h.prism("front_sight", [(45, 14), (50, 14), (48.8, 16.6), (47.4, 16.6)], 1.2, STEEL), .12))
    for x, z in ((-1.5, 4.6), (8, 4.6), (24.5, 3.2)):
        for s in (1, -1):
            o = h.bar("stud", 0, .5, 0, .62, GOLD if x == 24.5 else STEEL, 10)
            o.data.transform(__import__("mathutils").Matrix(((0, -1, 0, x), (s, 0, 0, s * 2.55), (0, 0, 1, z), (0, 0, 0, 1))))
            P.append(o)
    body = h.finish("Rifle_Body", P, mats)
    M = [b(h.prism("mag", [(10.4, -1), (19.2, -1), (20.6, -15.4), (11.8, -16.2)], 3.7, STEEL), .3)]
    for i, (x, m) in enumerate(((11.0, CREAM), (13.9, RUST), (16.8, CREAM))):
        M.append(b(h.prism(f"mr{i}", [(x, -4.2), (x + 1.9, -4.2), (x + 3.1, -14.7), (x + 1.2, -14.9)], 4.4, m), .18))
    M.append(b(h.prism("mag_base", [(11.1, -15.2), (21.2, -14.3), (21.3, -16.6), (11.3, -17.5)], 4.9, STEEL), .3))
    mag = h.finish("Rifle_Magazine", M, mats)
    K = [b(h.box("bolt_cover", -3.4, 7.2, 6.5, 9.1, 1.0, CREAM, y=-2.3), .18), b(h.box("bolt_knob", 3.4, 5.4, 7.1, 8.6, 3.0, STEEL, y=-3.9), .3)]
    bolt = h.finish("Rifle_Bolt", K, mats)
    T = [b(h.prism("trig", [(3.6, .6), (5.4, .6), (5, -1.4), (5.8, -3.3), (4.9, -3.6), (3.8, -1.6)], .9, RED), .12)]
    return chunky([body, mag, bolt, h.finish("Rifle_Trigger", T, mats)], 1.38, 0.66, 0.86)


def pistol(mats):
    P = []
    P.append(b(h.prism("frame", [(-5, .4), (5, .4), (6, -.6), (17.4, -.6), (18.4, .6), (18.4, 3.2), (-5, 3.2)], 3.3, STEEL), .25))
    P.append(b(h.prism("grip", [(-5.6, 1.2), (1.6, 1.2), (1.0, -3), (-1.6, -11), (-8.4, -11), (-6.4, -3)], 2.9, DARK), .45, 2))
    for s in (1, -1):
        P.append(b(h.prism("panel", [(-4.9, -1.2), (.0, -1.2), (-.6, -4), (-2.6, -10), (-7.2, -10), (-5.6, -4)], .7, CREAM, y=1.55 * s), .25))
        P.append(b(h.box("paint", 11.4, 14.2, .1, 2.6, .5, RED, y=1.6 * s), .1))
    gd = h.prism("guard", [(.6, .6), (10, .6), (10, -3.8), (9, -4.8), (1, -4.8), (-.4, -3.6)], 1.7, STEEL)
    h.cut(gd, h.prism("gh", [(1.5, 1), (9, 1), (9, -3.4), (8.4, -4.0), (1.6, -4.0), (.9, -3.2)], 10, DARK))
    P.append(b(gd, .12))
    P.append(h.bar("barrel", 4, 19.6, 5.3, 1.05, DARK, 12))
    body = h.finish("Pistol_Body", P, mats)
    sl = h.prism("slide", [(-6, 3.4), (19, 3.4), (20.4, 4.6), (20.4, 7.4), (19, 8.5), (-4.4, 8.5), (-6.6, 6.8)], 3.7, CREAM, taper=.78)
    h.cut(sl, h.box("port", 4.5, 9.3, 6.2, 9.4, 3, DARK, y=-1.4), h.box("win", 11.6, 16.6, 5.0, 6.7, 20, DARK, cut=.4), h.bar("bore", 18.6, 23, 5.3, .85, DARK, 12),
          *[h.box(f"s{i}", -4.3 + i * 1.3, -3.7 + i * 1.3, 4, 7.9, .7, DARK, y=s * 1.85) for i in range(4) for s in (1, -1)])
    S = [b(sl, .2), h.box("slide_core", 2, 18, 4.4, 7.2, 2.2, DARK)]
    S.append(b(h.box("muzzle_band", 17.2, 18.6, 3.2, 8.7, 3.9, STEEL), .15))
    S.append(b(h.prism("rs", [(-4.6, 8.3), (-2, 8.3), (-2.4, 9.5), (-4.6, 9.5)], 2.2, STEEL), .12))
    S.append(b(h.prism("fs", [(15.2, 8.3), (17, 8.3), (16.6, 9.5), (16, 9.5)], .7, STEEL), .08))
    slide = h.finish("Pistol_Slide", S, mats)
    M = [b(h.prism("mag", [(-4.9, 0), (-.4, 0), (-2.9, -11), (-7.6, -11)], 1.9, STEEL), .15),
         b(h.prism("mag_base", [(-8.9, -10.9), (-1.2, -10.9), (-1.6, -12.4), (-9.1, -12.4)], 3.3, STEEL), .25),
         b(h.box("mag_tab", -4.6, -2.6, -12.1, -11.2, 3.5, RUST), .1)]
    mag = h.finish("Pistol_Magazine", M, mats)
    T = [b(h.prism("trig", [(3.4, .9), (5, .9), (4.7, -1.2), (5.4, -3), (4.6, -3.3), (3.5, -1.4)], .8, RED), .1)]
    return chunky([body, mag, slide, h.finish("Pistol_Trigger", T, mats)], 1.22)
