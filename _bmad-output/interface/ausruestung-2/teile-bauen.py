# Schneidet Rüstung, Vorrat und Kiste aus den gemalten Bögen und setzt sechs Waffen aus Einzelteilen zusammen.
# Die Waffen sind gerechnet, nicht erzeugt. Platzhalter, bis es 3D-Modelle gibt.
# Aufruf: uv run --no-project --with pillow --with numpy --with scipy python teile-bauen.py
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as nd
D = os.path.dirname(os.path.abspath(__file__)); R = D + '/bilder-roh/'; Z = D + '/teile/'
def frei(im, schwelle=15):
    a = np.asarray(im).max(2); w, h = im.size; fest = Image.fromarray(((a > schwelle) * 255).astype('uint8')).filter(ImageFilter.MaxFilter(5)); p = Image.new('L', (w + 2, h + 2), 0); p.paste(fest, (1, 1)); ImageDraw.floodfill(p, (0, 0), 128)
    al = Image.fromarray(((np.asarray(p) != 128) * 255).astype('uint8')).crop((1, 1, w + 1, h + 1)).filter(ImageFilter.MinFilter(5)).filter(ImageFilter.GaussianBlur(0.8)); o = im.convert('RGBA'); o.putalpha(al); return o
def bogen(datei, namen):
    im = Image.open(R + datei).convert('RGB'); al = np.asarray(frei(im).getchannel('A')) > 90; lab, n = nd.label(nd.binary_dilation(al, iterations=9)); c = im.width / 3; teil = {}
    for i, sl in enumerate(nd.find_objects(lab), 1):
        if (lab[sl] == i).sum() < 2500: continue
        cy, cx = nd.center_of_mass(lab == i); teil.setdefault((int(cy // c), int(cx // c)), []).append(i)
    f = frei(im)
    for k, name in enumerate(namen):
        m = np.isin(lab, teil[(k // 3, k % 3)]); a = np.asarray(f).copy(); a[~m, 3] = 0; o = Image.fromarray(a); o = o.crop(o.getbbox()); o.thumbnail((260, 260), Image.LANCZOS); o.save(Z + name + '.webp', quality=88, method=6)
bogen('ruestung.png', ['helm', 'helm-schweiss', 'helm-leicht', 'brust', 'brust-schwer', 'handschuhe', 'beine', 'stiefel', 'stiefel-leicht'])
bogen('vorrat.png', ['munition', 'verband', 'zahnraeder', 'federn', 'fett', 'stoff', 'erz', 'moos', 'pilz'])
k = frei(Image.open(R + 'kiste.png').convert('RGB')); k = k.resize((900, round(900 * k.height / k.width)), Image.LANCZOS); k.save(Z + 'kiste.webp', quality=86, method=6)
Image.open(R + 'buehne.png').convert('RGB').save(Z + 'buehne.webp', quality=86, method=6)

# ---------- Waffen ----------
S = 3; RNG = np.random.default_rng(7)
# Oberfläche wie mit dem Pinsel gemalt: kurze schräge Striche, dazu kleine Abplatzer an den Kanten
def stoff(W, H, ton, staerke):
    n = RNG.normal(size=(H, W)); a = nd.rotate(nd.gaussian_filter(nd.rotate(n, 24, reshape=True, order=1), (1.3, 13)), -24, reshape=False, order=1); y, x = (a.shape[0] - H) // 2, (a.shape[1] - W) // 2; a = a[y:y + H, x:x + W]; b = nd.gaussian_filter(RNG.normal(size=(H, W)), 26)
    return np.array(ton, float) * np.clip(1 + staerke * (a / a.std() * 0.55 + b / b.std() * 0.45), 0.6, 1.4)[..., None]
TON = dict(c=((200, 171, 132), .085), s=((74, 68, 62), .13), r=((134, 36, 27), .09), b=((176, 126, 54), .1), k=((34, 31, 29), .12), g=((255, 160, 48), .05))
def waffe(name, W, H, teile, naht=None, glut=()):
    W *= S; H *= S; bild = np.zeros((H, W, 3)); voll = np.zeros((H, W)); yy, xx = np.mgrid[0:H, 0:W]
    for art, form in teile:
        im = Image.new('L', (W, H), 0); d = ImageDraw.Draw(im)
        if form[0] == 'o': _, x, y, r = form; d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=255)
        else: d.polygon([(x * S, y * S) for x, y in form], fill=255)
        m = np.asarray(im.filter(ImageFilter.GaussianBlur(0.7))).astype(float) / 255; dist = nd.distance_transform_edt(m > 0.5); tief = 5.5 * S if art != 'g' else 2 * S
        hoehe = nd.gaussian_filter(np.sqrt(np.clip(dist, 0, tief) / tief), 1.6); gy, gx = np.gradient(hoehe); licht = (-gx * 0.5 - gy * 0.9) * tief * 0.62
        t = stoff(W, H, *TON[art])
        ys = np.where(m.max(1) > 0.5)[0]; v = (yy - ys.min()) / max(1, ys.max() - ys.min()); f = t * (1.16 - 0.52 * v)[..., None] * np.clip(1 + licht * 1.05, 0.42, 1.55)[..., None]
        chip = (nd.gaussian_filter(RNG.normal(size=(H, W)), 2.4) > 0.155) & (dist < 2.6 * S) & (m > 0.5); f[chip] = f[chip] * 0.45 + np.array([58, 40, 30]) * 0.5
        rand = np.clip(licht - 0.3, 0, 1); f += rand[..., None] * np.array([255, 190, 110]) * (0.5 if art != 'g' else 0)
        kante = np.clip(1 - dist / (1.15 * S), 0, 1) * (m > 0.5); f *= (1 - 0.72 * kante)[..., None]
        sch = nd.shift(nd.gaussian_filter(m, 2.2 * S), (2.2 * S, 1.2 * S)); bild *= (1 - 0.5 * np.clip(sch - m, 0, 1))[..., None]
        bild = bild * (1 - m[..., None]) + f * m[..., None]; voll = np.maximum(voll, m)
    if naht:
        im = Image.new('L', (W, H), 0); d = ImageDraw.Draw(im); d.line([(x * S, y * S) for x, y in naht], fill=255, width=round(1.7 * S), joint='curve'); n = np.asarray(im.filter(ImageFilter.GaussianBlur(0.8))).astype(float)[..., None] / 255; bild = bild * (1 - n) + np.array([255, 196, 74]) * n
    o = Image.fromarray(np.dstack([np.clip(bild, 0, 255), voll * 255]).astype('uint8')); o = o.crop(o.getbbox()); o.thumbnail((1080, 1080), Image.LANCZOS); o.save(Z + name + '.webp', quality=90, method=6); print(name, o.size)
B = lambda x, y, w, h, a=0, b=0, c=3: [(x + c + a, y), (x + w - c + b, y), (x + w + b, y + c), (x + w, y + h - c), (x + w - c, y + h), (x + c, y + h), (x, y + h - c), (x + a, y + c)]
waffe('karabiner', 360, 120, [('k', B(232, 34, 100, 12)), ('s', B(318, 28, 34, 24)), ('k', B(326, 35, 5, 10, c=1)), ('k', B(337, 35, 5, 10, c=1)), ('s', [(4, 40), (54, 30), (100, 30), (100, 52), (66, 54), (40, 76), (8, 80)]), ('c', [(10, 44), (52, 34), (74, 34), (70, 48), (36, 66), (12, 70)]), ('k', B(132, 62, 30, 44, -4, -2)), ('s', [(134, 60), (166, 60), (158, 112), (128, 112)]), ('k', [(96, 54), (118, 54), (106, 98), (84, 96)]), ('s', [(112, 56), (136, 56), (136, 64), (118, 66)]), ('s', B(88, 24, 156, 38)), ('c', [(94, 27), (172, 27), (182, 38), (172, 50), (94, 50)]), ('c', B(184, 26, 96, 30)), ('r', B(190, 47, 84, 7, c=2)), ('k', B(196, 32, 74, 12)), *[('g', B(200 + 17 * i, 34, 12, 8, c=1)) for i in range(4)], ('s', [(104, 26), (114, 8), (122, 8), (118, 26)]), ('s', [(176, 26), (168, 8), (176, 8), (188, 26)]), ('s', B(110, 5, 72, 8)), ('b', ('o', 104, 56, 4)), ('b', ('o', 240, 58, 3.5))])
waffe('patience', 430, 150, [('k', B(296, 42, 84, 10)), ('k', B(296, 56, 84, 10)), ('s', B(372, 30, 52, 46, c=7)), ('c', B(376, 34, 40, 38, c=6)), ('k', B(383, 40, 6, 26, c=1)), ('k', B(394, 40, 6, 26, c=1)), ('k', B(405, 40, 6, 26, c=1)), ('s', [(4, 36), (70, 34), (70, 66), (34, 74), (26, 96), (4, 98)]), ('c', [(10, 41), (60, 39), (56, 58), (28, 66), (20, 88), (10, 88)]), ('k', [(88, 76), (112, 76), (102, 122), (78, 120)]), ('s', B(64, 28, 130, 52)), ('c', B(150, 24, 158, 46, c=8)), ('r', [(178, 48), (196, 38), (286, 38), (296, 48), (286, 60), (190, 60)]), *[('k', [(206 + 24 * i, 28), (220 + 24 * i, 28), (226 + 24 * i, 35), (212 + 24 * i, 35)]) for i in range(3)], ('s', B(132, 76, 88, 62, c=6)), ('c', B(136, 82, 80, 52, c=5)), ('r', B(160, 88, 32, 40, c=3)), *[('b', B(118 + 8 * i, 66 + 3 * i, 7, 20, c=2)) for i in range(7)], ('s', [(96, 30), (110, 10), (196, 10), (206, 26), (192, 26), (186, 18), (116, 18), (110, 30)]), ('s', B(232, 68, 66, 16)), ('k', B(242, 82, 42, 12)), ('b', ('o', 84, 54, 9)), ('b', ('o', 84, 54, 5))], naht=[(262, 36), (256, 44), (264, 49), (250, 56), (244, 64), (236, 62)])
waffe('pistole', 190, 130, [('k', B(118, 30, 62, 12)), ('s', [(40, 50), (84, 50), (70, 118), (26, 116)]), ('c', [(46, 56), (74, 56), (63, 110), (36, 108)]), ('s', [(78, 52), (112, 52), (108, 72), (84, 76), (80, 66), (100, 62)]), ('s', B(22, 20, 142, 34, c=6)), ('c', B(62, 24, 92, 17, c=4)), ('k', B(108, 27, 32, 9, c=2)), ('r', B(66, 43, 88, 7, c=2)), *[('k', B(29 + 7 * i, 25, 3.5, 22, c=1)) for i in range(4)], ('b', ('o', 74, 60, 4))])
waffe('maschinenpistole', 300, 150, [('k', B(212, 40, 66, 12)), ('s', B(262, 34, 24, 24)), ('s', [(4, 44), (64, 40), (64, 50), (22, 54), (22, 84), (4, 84)]), ('s', [(132, 60), (160, 60), (152, 142), (122, 142)]), ('c', [(136, 76), (152, 76), (146, 132), (130, 132)]), ('k', [(84, 62), (108, 62), (96, 110), (72, 108)]), ('s', B(58, 28, 162, 40, c=6)), ('c', B(66, 32, 74, 26, c=4)), ('c', B(150, 32, 72, 28, c=5)), ('r', B(66, 50, 74, 8, c=2)), *[('k', B(160 + 13 * i, 38, 7, 16, c=2)) for i in range(4)], ('s', B(88, 18, 70, 9)), ('b', ('o', 74, 60, 4)), ('b', ('o', 204, 62, 3.5))])
waffe('scharfschuetze', 460, 120, [('k', B(262, 46, 168, 9)), ('s', B(414, 40, 38, 21)), ('k', B(424, 45, 5, 11, c=1)), ('k', B(435, 45, 5, 11, c=1)), ('s', [(4, 48), (82, 42), (120, 42), (118, 62), (86, 64), (40, 92), (6, 94)]), ('c', [(12, 52), (78, 47), (96, 47), (78, 58), (36, 82), (12, 84)]), ('k', [(118, 64), (138, 64), (126, 106), (104, 104)]), ('s', [(168, 62), (196, 62), (192, 92), (164, 92)]), ('s', B(104, 38, 136, 28)), ('c', B(188, 40, 128, 22, c=5)), ('r', B(196, 54, 112, 6, c=2)), ('s', B(134, 30, 10, 12, c=1)), ('s', B(196, 30, 10, 12, c=1)), ('b', B(112, 12, 112, 18, c=5)), ('b', B(216, 7, 28, 28, c=5)), ('b', B(100, 9, 20, 24, c=4)), ('g', B(240, 11, 4, 20, c=1)), ('k', B(160, 8, 14, 8, c=2)), ('k', [(286, 62), (294, 62), (312, 100), (304, 100)]), ('b', ('o', 118, 56, 4))])
waffe('schrotflinte', 340, 120, [('s', B(176, 28, 146, 17, c=4)), ('k', B(176, 48, 126, 13, c=4)), ('r', B(306, 24, 24, 26, c=4)), ('b', B(298, 26, 7, 38, c=2)), ('k', [(4, 46), (60, 38), (96, 40), (92, 62), (62, 64), (38, 92), (8, 94)]), ('r', [(2, 46), (13, 44), (16, 94), (6, 95)]), ('k', [(92, 62), (114, 62), (100, 102), (80, 98)]), ('s', B(78, 28, 108, 36, c=6)), ('c', B(86, 31, 72, 20, c=4)), ('c', B(206, 44, 76, 24, c=6)), *[('k', B(214 + 15 * i, 50, 6, 13, c=2)) for i in range(5)], ('b', ('o', 164, 50, 5)), ('b', ('o', 92, 57, 4))])
