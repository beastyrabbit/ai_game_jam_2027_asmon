"""Generate variants recipe entries only. No new mesh, material or texture."""

import numpy as np
from pathlib import Path
import gzip


def reshape(spec, items):
    j = spec["variant"]
    n = spec["number"]
    a = (0, -0.32, 0.19, 0.38, -0.16, -0.45, 0.04, 0.32, -0.24, 0.11)[j]
    pivot = Z * (0.18 if n <= 11 else 0.06)
    tilt = Matrix.Rotation(a, 3, "Y")
    if n in (9, 21, 22, 23, 24, 25):
        tilt = Matrix.Identity(3)
    result = []
    for i, (key, p, r, k) in enumerate(items):
        if key in ("Stelze", "Spinne", "Brett") or (n == 9):
            result.append((key, p, r, k))
            continue
        if key in (
            "Schuppe",
            "Feder",
            "Lanze",
            "Segel",
            "Rohr",
            "Welle",
            "Schleier",
            "Kelch",
            "Pilz",
            "Knolle",
            "Polster",
            "Schlinge",
            "Blase",
        ):
            size = (1, 0.7, 1.35, 0.93, 1.22, 0.84, 1.4, 0.75, 1, 1.13)[j]
            k = k * V((size, size, 1 + 0.32 * sin(j * 2.7 + i * 0.26)))
        if n in (12, 14, 16, 17, 19) and key not in ("Glatt", "Ast"):
            r = r @ Matrix.Rotation((-0.39, 0.36, 0.15)[j % 3], 3, "Y")
        if n == 21 and key == "Schuppe":
            k *= 2.45 if j == 1 else 1.52
        if n == 25 and j == 2:
            k.z *= 2.6
        if n == 24 and j == 1 and key == "Loch":
            k.z *= 1.61
        if (
            n == 22
            and key in ("Tellerblatt", "Bart")
            and (r.to_euler().z > 1.51 if j == 1 else r.to_euler().z < -0.97)
        ):
            continue
        result.append((key, pivot + tilt @ (p - pivot), tilt @ r, k))
    if n in (3, 6, 7, 9, 12, 16, 19, 21, 22, 23, 24, 25) and j in (2, 3, 4, 5):
        # Young neighbouring shoots use the same modules.
        for h in range(1, 2 + (j == 3)):
            f = (0.42, 0.77, 0.56, 0.63)[j - 2]
            off = V(
                (
                    ((-1) ** (h + j)) * (0.21 if n == 3 else 0.62 if n != 9 else 1.21),
                    0.08 * h,
                    0,
                )
            )
            if n in (6, 7, 9, 21):
                off.x *= 0.58
            turn = Matrix.Rotation((0.37 if n in (9, 21) else 1.7) * h, 3, "Z")
            result.extend(
                [(key, off + turn @ p * f, turn @ r, k * f) for key, p, r, k in items]
            )
    return result


base = json.loads((src / "species.json").read_text())
records = json.loads((out / "plants.json").read_text())
source = {x["number"]: x for x in base if x["sheet"]}
variants = {}
counts = (7, 9, 4, 5, 9, 4, 4, 6, 6, 5, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 3, 2, 3)
work = Path(sys.argv[-1])
work.mkdir(exist_ok=True, parents=True)


def silhouette(name, items):
    shape = assemble(items, 1)
    xy = np.array([(p.x, p.z - 0.14 * p.y) for p in shape.points], dtype=np.float32)
    faces = np.array(
        [(face[0], a, b) for face in shape.faces for a, b in zip(face[1:], face[2:])],
        dtype=np.int32,
    )
    np.save(work / (name + ".npy"), xy[faces])


for s in base:
    silhouette("SM_" + s["id"], recipe(s))
for n, num in enumerate(counts, 1):
    for j in range(1, num + 1):
        a = source[n]
        spec = dict(
            a,
            variant=j,
            seed=a["seed"] + 91 * j,
            width=(0.83, 1.31, 1.05, 0.72, 1.48, 0.96, 1.18, 1.26, 0.78)[j - 1],
        )
        if n == 9:
            spec["width"] = (0.49, 1.31, 1.05, 0.72, 1.48, 1.87)[j - 1]
        if n == 1:
            spec.update(
                stem=("Bogen", "Knie", "Rueck")[j % 3],
                branches=("Gabel", "Etagen", "Kandelaber", "Bogen")[j % 4],
            )
        if n == 11:
            spec.update(
                stem=("Knie", "Rueck")[j % 2],
                branches=("Breit", "Schmal", "Gabel", "Bogen")[j - 1],
            )
        name = "SM_" + a["family"] + f"_V{j:02d}"
        items = recipe(spec)
        silhouette(name, items)
        r = records["SM_" + a["id"]].copy()
        r.update(
            parts=[transform(item) for item in items],
            height_cm=round(max(p.z for p in assemble(items, 0).points) * 100, 3),
        )
        variants[name] = r
print("New", len(variants), sum(r["number"] <= 10 for r in variants.values()))
blob = json.dumps(variants, separators=(",", ":"), ensure_ascii=False).encode()
(work / "variants.json").write_bytes(blob)
(out / "variants.json.gz").write_bytes(gzip.compress(blob, mtime=0))
print(len(blob), len(gzip.compress(blob, mtime=0)))
