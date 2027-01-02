"""Gegnergröße in drei Fällen. Aufruf: gegner.py <Arbeitskopie jam/gegner-3d>

Karten als BC1/BC5/BC3 mit allen Mips, Netze als kompakte Puffer, beides mit
Deflate. Quelldatenprobe, kein Unreal-Cook.
"""
import hashlib, io, json, subprocess, sys, types, zlib
from pathlib import Path
import numpy as np
from PIL import Image

addon = types.ModuleType("fbx")
addon.__path__ = ["/usr/share/blender/5.3/scripts/addons_core/io_scene_fbx"]
sys.modules["fbx"] = addon
from fbx.parse_fbx import parse

repo = Path(sys.argv[1])
base = repo / "art-source/export/enemies"
Image.MAX_IMAGE_PIXELS = None


def z(data):
    return len(zlib.compress(bytes(data))) - 6


def pack(path, side=None):
    key = path.stem.split("_")[-1]
    fmt = {"Color": "DXT1", "Relief": "DXT1", "Hide": "BC5", "Mineral": "BC5", "ARCT": "DXT5", "Normal": "BC5", "Detail": "BC5"}[key]
    im = Image.open(path).convert("RGBA" if fmt == "DXT5" else "RGB")
    if side and im.width > side:
        im = im.resize((side, side), Image.Resampling.BOX)
    out = bytearray()
    while True:
        b = io.BytesIO()
        im.save(b, format="DDS", pixel_format=fmt)
        n = ((im.width + 3) // 4) * ((im.height + 3) // 4) * (8 if fmt == "DXT1" else 16)
        out += b.getvalue()[-n:]
        if im.size == (1, 1):
            return z(out)
        im = im.resize((max(1, im.width // 2), max(1, im.height // 2)), Image.Resampling.BOX)


def kids(node, name):
    return [e for e in node.elems if e.id == name]


def corner(layer, values, index, width, order, poly):
    data = np.array(kids(layer, values)[0].props[0]).reshape(-1, width)
    how = kids(layer, b"MappingInformationType")[0].props[0]
    ref = kids(layer, index)
    pick = order if how.startswith(b"ByVert") else np.arange(len(order))
    if ref:
        pick = np.array(ref[0].props[0])[pick]
    return data[pick]


def mesh(blob_path):
    """Return (triangles, packed bytes) of one FBX as compact render buffers."""
    objs = next(x for x in parse(str(blob_path))[0].elems if x.id == b"Objects")
    tris = size = 0
    skinned = any(m.id == b"Deformer" and m.props[2] == b"Skin" for m in objs.elems)
    for g in kids(objs, b"Geometry"):
        if not kids(g, b"PolygonVertexIndex"):
            continue
        raw = np.array(kids(g, b"PolygonVertexIndex")[0].props[0])
        pos = np.array(kids(g, b"Vertices")[0].props[0], dtype=np.float32).reshape(-1, 3)
        end = raw < 0
        order = np.where(end, -raw - 1, raw)
        poly = np.concatenate([[0], np.cumsum(end)[:-1]])
        nrm = corner(kids(g, b"LayerElementNormal")[0], b"Normals", b"NormalsIndex", 3, order, poly)
        uvl = kids(g, b"LayerElementUV")
        uv = corner(uvl[0], b"UV", b"UVIndex", 2, order, poly) if uvl else np.zeros((len(order), 2))
        rec = np.zeros(len(order), dtype=[("p", "<i4"), ("n", "i1", 4), ("u", "<f2", 2)])
        rec["p"] = order
        rec["n"][:, :3] = np.round(nrm * 127)
        rec["u"] = uv
        _, first, inv = np.unique(rec, return_index=True, return_inverse=True)
        seen = np.argsort(np.argsort(first))
        inv = seen[inv.ravel()]
        first = np.sort(first)
        r = rec[first]
        tangent = np.roll(r["n"][:, :3], 1, 1)
        idx = []
        start = 0
        for stop in np.flatnonzero(end):
            for k in range(start + 1, stop):
                idx += [inv[start], inv[k], inv[k + 1]]
            start = stop + 1
        buf = [pos[r["p"]].tobytes(), r["n"].tobytes(), tangent.tobytes(), r["u"].tobytes(),
               np.array(idx, dtype="<u2" if len(r) < 65536 else "<u4").tobytes()]
        if skinned:
            w = np.zeros((len(pos), 4, 2))
            clusters = [d for d in kids(objs, b"Deformer") if d.props[2] == b"Cluster"]
            for c, d in enumerate(clusters):
                if not kids(d, b"Indexes"):
                    continue
                for i, v in zip(kids(d, b"Indexes")[0].props[0], kids(d, b"Weights")[0].props[0]):
                    s = w[i, :, 1].argmin()
                    if v > w[i, s, 1]:
                        w[i, s] = c, v
            buf += [w[r["p"], :, 0].astype("u1").tobytes(), np.round(w[r["p"], :, 1] * 255).astype("u1").tobytes()]
        tris += len(idx) // 3
        size += sum(z(b) for b in buf)
    return tris, size


def group(files):
    out = {"dreiecke": 0, "netz": 0, "bewegung": 0}
    for f, name in files:
        if name.startswith("AS"):
            out["bewegung"] += z(f.read_bytes())
        else:
            t, s = mesh(f)
            out["dreiecke"] += t
            out["netz"] += s
    return out


def boss(folder):
    git = lambda *a: subprocess.check_output(["git", "-C", str(repo), *a]).decode().strip()
    store = Path(git("rev-parse", "--path-format=absolute", "--git-common-dir")) / "lfs/objects"
    files = []
    for f in git("ls-tree", "-r", "--name-only", "ce823c74", "art-source/export/" + folder).splitlines():
        if f.endswith(".fbx"):
            oid = git("show", "ce823c74:" + f).split("sha256:")[1].split()[0]
            files.append((store / oid[:2] / oid[2:4] / oid, Path(f).name))
    return group(files)


local = lambda d, pat="*.fbx": [(f, f.name) for f in sorted((base / d).glob(pat))]
nets = {}
for label, old in (("runner", "Runner02"), ("spitter", "Spitter02"), ("shepherd", "Shepherd02"), ("shooter", "Shooter02")):
    nets[label] = group(local("RunnerUE03") + local(old, "AS*.fbx") + local(old, "SM*.fbx"))
nets["brood"] = group(local("Hatchling02") + local("BroodEgg02"))
nets["porter"] = boss("porter02-full")
nets["broodmother"] = boss("mater")
t, s = mesh(base / "RunnerHead06/SM_RunnerHead06.fbx")
result = {"netze": nets, "kopf06": {"dreiecke": t, "netz": s}, "karten": {}}
for name, files in (("ue03", base / "RunnerUE03"), ("kopf06", base / "RunnerHead06"), ("boss", base / "Runner03")):
    for f in sorted(files.glob("Runner_Plate_*.png" if name == "boss" else "*.png")):
        w = Image.open(f).width
        for side in [w] if name == "boss" else [s for s in (2048, 1024, 512) if s <= w]:
            result["karten"][f"{name}/{f.stem}/{side}"] = pack(f, side)
Path(__file__).with_name("gegner.json").write_text(json.dumps(result, indent=1) + "\n")
print(json.dumps(result, indent=1))
