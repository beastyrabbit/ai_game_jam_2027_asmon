"""Look down four playable sections of the southern route at walking height."""

from math import atan2

exec((src / "hain/trails.py").read_text())
route = read(dest / "Wege.json")[3][0]
length, line = route_frame(route)
name = sys.argv[sys.argv.index("trail") + 1]
s = dict(Platten=24, Lehm=99, Bohlen=148, Wurzeln=226)[name]


def path_eye(at, h, x):
    p, d = line(at)
    a, b = p.x - d.y * x, p.y + d.x * x
    return V((a, b, terrain.height(a, b) + h)) * 100


eye = path_eye(s, 1.43, -0.68)
target = path_eye(s + 6, 0.22, 0.46)
cam.location = eye
cam.rotation_euler = (target - eye).to_track_quat("-Z", "Y").to_euler()
cam.data.lens = 25
