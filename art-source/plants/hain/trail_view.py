"""Walking-height references for the jungle trails and military roads."""

from math import atan2

exec((src / "hain/trails.py").read_text())
name = sys.argv[sys.argv.index("trail") + 1]
route = read(dest / "Wege.json")[1 if name == "Wild" else 4 if name == "Dienst" else 3][
    0
]
length, line = route_frame(route)
s = dict(
    Wild=112,
    Dienst=30,
    Zufahrt=0,
    Kolonne=0,
    Platten=24,
    Lehm=99,
    Bohlen=148,
    Wurzeln=226,
)[name]


def path_eye(at, h, x):
    p, d = line(at)
    a, b = p.x - d.y * x, p.y + d.x * x
    return V((a, b, terrain.height(a, b) + h)) * 100


eye = path_eye(s, 1.43, -0.68)
target = path_eye(s + 6, 0.22, 0.46)
if name == "Wild":
    eye = path_eye(s, 1.48, 0.1)
    target = path_eye(s + 4.4, 0.35, -0.22)
if name in ("Zufahrt", "Kolonne"):
    eye = V((-3490, 15050, terrain.height(-34.9, 150.5) * 100 + 154))
    target = V((-3750, 13100, terrain.height(-37.5, 131) * 100 + 242))
cam.location = eye
cam.rotation_euler = (target - eye).to_track_quat("-Z", "Y").to_euler()
cam.data.lens = 25
