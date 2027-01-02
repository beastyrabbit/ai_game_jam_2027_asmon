"""Bake the 06f continuous head charts into 2K DirectX (-Y) maps in MikkTSpace."""

from pathlib import Path
import cv2
import numpy as np
import ctypes
import sys
import json
import subprocess

from grid06f import read, faces
from relief05 import sat, unit, height, band

root = Path(sys.argv[1])
here = Path(__file__).resolve().parent
dest = here.parent / "export/enemies/RunnerHead06f"
dest.mkdir(exist_ok=True, parents=True)
cv2.setNumThreads(1)
N = 2048


def ensure_lib():
    so = root / "bake.so"
    if so.exists():
        return so
    cmd = [
        "g++",
        "-O3",
        "-shared",
        "-fPIC",
        "-fopenmp",
        str(here / "probe03.cpp"),
        str(here / "transfer06.cpp"),
        "-lembree4",
        "-o",
        str(so),
    ]
    subprocess.run(cmd, check=True)
    return so


def save(key, img):
    if img.ndim == 3:
        img = img[:, :, [2, 1, 0, 3] if img.shape[2] == 4 else [2, 1, 0]]
    assert np.isfinite(img).all()
    assert cv2.imwrite(
        str(dest / ("Head06f_" + key + ".png")),
        np.round(sat(img) * 255).astype("uint8")[::-1],
        [cv2.IMWRITE_PNG_COMPRESSION, 5],
    )


def detail():
    for label, source in [("Mineral", "coral_ground_02"), ("Hide", "Leather037")]:
        a = height(root.parent / "runner05", source)
        a = cv2.resize(a, (512, 512), interpolation=cv2.INTER_AREA)
        save(label, sat(0.5 + 0.18 * band(a, 0.38, 4)))


def ptr(a):
    assert a.flags.c_contiguous
    return ctypes.c_void_p(a.ctypes.data)


def dot(a, b):
    return (a * b).sum(-1)


def run():
    lib = ctypes.CDLL(str(ensure_lib()))
    data = dict(np.load(root / "basis.npz"))
    ids = np.full((N, N), -1, "i")
    weights = np.empty((N, N, 3), "f")
    st = data["st"]
    overlap = lib.raster(N, len(st), ptr(st), ptr(ids), ptr(weights))
    print("UV overlap", overlap, flush=True)
    assert overlap == 0
    valid = ids >= 0
    order = np.argsort(ids[valid])
    pixels = np.flatnonzero(valid)[order]
    ids = ids.ravel()[pixels]
    w = weights.reshape(-1, 3)[pixels]
    total = len(ids)
    pigment = np.zeros((total, 4), "f")
    ts = np.zeros((total, 3), "f")
    curve = np.zeros(total, "f")
    pos = np.zeros((total, 3), "f")
    direction = pos.copy()
    verts = []
    tri = []
    start = nv = 0
    for name, mat, p, c, holes, S in read(root):
        lf = faces(
            name,
            (
                (len(p) - 1) // S + 1 if not name.startswith("Tip") else 2,
                (p.shape[1] - 1) // S + 1,
            ),
            holes,
            1,
        )
        hf = faces(name, p.shape, holes, S)
        verts.append(p.reshape(-1, 3))
        tri.append(hf + nv)
        nv += p.size // 3
        sl = slice(*np.searchsorted(ids, [start, start + len(lf)]))
        fi = ids[sl]
        bary = w[sl]
        local = fi - start
        start += len(lf)
        if not len(fi):
            continue

        def interp(buf):
            return np.einsum("ijk,ij->ik", buf[fi], bary)

        n = unit(interp(data["n"]))
        t = interp(data["t"])
        t = unit(t - n * dot(n, t)[:, None])
        b = unit(np.cross(n, t)) * np.sign(dot(data["b"][fi], bary))[:, None]
        if name.startswith("Tip"):
            pigment[sl] = c[0].mean(0)
            ts[sl] = [0, 0, 1]
            pos[sl] = interp(data["pos"])
            direction[sl] = n
            curve[sl] = 0.5
            continue
        m = (p.shape[1] - 1) // S + 1
        xy = lf[local].copy()
        i, j = xy // m, xy % m
        if name in ("Beak", "ChinTip", "Throat", "JawBack"):
            pole = (i == 0) | (i == (len(p) - 1) // S)
            j = np.where(pole, (j * (~pole)).sum(1)[:, None] / 2, j)
        x = dot(bary, j) * S
        y = dot(bary, i) * S

        def sample(a):
            ix = np.clip(x.astype("i"), 0, a.shape[1] - 2)
            iy = np.clip(y.astype("i"), 0, len(a) - 2)
            dx = (x - ix).astype("f")[:, None]
            dy = (y - iy).astype("f")[:, None]
            return (1 - dy) * ((1 - dx) * a[iy, ix] + dx * a[iy, ix + 1]) + dy * (
                (1 - dx) * a[iy + 1, ix] + dx * a[iy + 1, ix + 1]
            )

        pigment[sl] = sample(c)
        pos[sl] = sample(p)
        normal = unit(np.cross(*np.gradient(p, axis=(0, 1))))
        if name.endswith("R") or name in ("Beak", "ChinTip", "Throat"):
            normal *= -1
        # Keep hard carapace pores, beak scratches, crust steps and tusk grooves crisp.
        blur_sigma = (
            0.42
            if mat in ("Carapace", "Tusk", "Tooth", "Fan")
            else 0.72
        )
        normal = unit(cv2.GaussianBlur(normal, (0, 0), blur_sigma))
        hn = unit(sample(normal))
        hn = np.where((dot(hn, hn) < 0.5)[:, None], n, hn)
        direction[sl] = hn
        div = dot(normal, cv2.GaussianBlur(p, (0, 0), 2.7) - p)
        curve[sl] = sat(0.5 - 3 * sample(div[..., None])[:, 0])
        # DirectX -Y tangent space (Unreal native: negate bitangent projection).
        ts[sl] = unit(
            np.stack([dot(t, hn), -dot(b, hn), np.maximum(0.17, dot(n, hn))], -1)
        )
    assert start == len(st)
    xyz = np.concatenate(verts)
    f = np.concatenate(tri)
    contact = np.zeros((total, 2), "f")
    print("Probe", len(f), total, flush=True)
    points = np.concatenate([pos, xyz])
    f += total
    assert (
        lib.probe_at(
            len(points),
            total,
            ptr(points),
            ptr(direction),
            len(f),
            ptr(f),
            ptr(contact),
        )
        == 0
    )
    print("AO", contact.mean(0), flush=True)

    def pack(key, samples):
        buf = np.zeros((N * N, samples.shape[1]), "f")
        buf[pixels] = samples
        buf = buf.reshape(N, N, -1)
        mask = valid.copy()
        for _ in range(6):
            nextmask = cv2.dilate(mask.astype("uint8"), None) > 0
            fill = nextmask & ~mask
            totals = cv2.boxFilter(buf, -1, (3, 3), normalize=False)
            den = cv2.boxFilter(mask.astype("f"), -1, (3, 3), normalize=False)
            buf[fill] = totals[fill] / den[fill, None]
            mask = nextmask
        save(key, buf)

    pack("Color", pigment[:, :3])
    pack("Normal", ts * 0.5 + 0.5)
    pack("ARCT", np.stack([contact[:, 0], pigment[:, 3], curve, contact[:, 1]], -1))
    (root / "atlas.json").write_text(
        json.dumps(
            dict(
                high_triangles=len(f),
                covered=total,
                overlap=overlap,
                normal_convention="DirectX -Y",
            )
        )
    )


detail()
if "detail" not in sys.argv:
    run()
