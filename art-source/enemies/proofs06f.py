"""Publish paired 06f High vs Game renders, verify package & measure detailed geometry loss."""

import json
from pathlib import Path
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

src = Path(sys.argv[1])
repo = Path(__file__).resolve().parents[2]
dst = repo / "_bmad-output/gegner-3d"
package = repo / "art-source/export/enemies/RunnerHead06f"
check = json.loads((package / "check.json").read_text())
materials = json.loads((package / "materials.json").read_text())
atlas = json.loads((src / "atlas.json").read_text())
assert check["triangles"] <= 80000 and not atlas["overlap"]
assert (
    check["uv_min_px2"] > 0
    and abs(check["uv_coverage"] - atlas["covered"] / 2048**2) < 0.001
)
assert all(
    check[k] == 0
    for k in ("unexpected_open", "flipped", "nonmanifold", "intersections")
)
assert {"Head06f_" + s for s in check["slots"]} == set(materials["slots"])
assert (package / materials["mesh"]).read_bytes().startswith(b"Kaydara FBX Binary")
files = {materials["mesh"], *materials.get("lods", [])}
for lod_name in materials.get("lods", []):
    assert (package / lod_name).read_bytes().startswith(b"Kaydara FBX Binary")
for slot, item in materials["slots"].items():
    for key, name in item["images"].items():
        with Image.open(package / name) as image:
            assert image.size == (2048, 2048)
            assert image.mode == ("RGBA" if key == "ARCT" else "RGB")
            image.verify()
        files.add(name)
    if item["detail"]:
        name = item["detail"]["map"]
        with Image.open(package / name) as image:
            assert image.size == (512, 512) and image.mode == "L"
            image.verify()
        files.add(name)
assert files == {p.name for p in package.iterdir() if p.suffix in (".png", ".fbx")}
size = {k: (package / k).stat().st_size for k in sorted(files)}
print("Bytes excluding JSON", sum(size.values()), size)

with np.load(src / "basis.npz") as basis:
    pos, st = basis["pos"], basis["st"]
assert len(pos) == check["triangles"]
e3 = pos[:, 1:] - pos[:, :1]
edge = st[:, 1:] - st[:, :1]
area = np.linalg.norm(np.cross(e3[:, 0], e3[:, 1]), axis=1)
sv = np.linalg.svd(np.linalg.inv(edge) @ e3, compute_uv=False)
ratio = sv[:, 0] / sv[:, 1]
worst = int(np.argmax(ratio))


def triangle_distance(p, a, b, c):
    """Minimum squared distance to face interior or its three edges."""

    def dot(x, y):
        return np.einsum("...i,...i->...", x, y)

    normal = np.cross(b - a, c - a)
    inside = True
    minimum = np.inf
    for start, end in ((a, b), (b, c), (c, a)):
        d = end - start
        off = p - start
        inside = inside & (dot(np.cross(d, off), normal) >= 0)
        t = np.clip(dot(d, off) / np.maximum(dot(d, d), 1.0e-14), 0, 1)
        diff = off - d * t[..., None]
        minimum = np.minimum(minimum, dot(diff, diff))
    return np.where(
        inside,
        dot(p - a, normal) ** 2 / np.maximum(dot(normal, normal), 1.0e-18),
        minimum,
    )


def profile_loss():
    """Upper bound on high-to-game distance (mm) per region, including TuskSheath."""
    from grid06f import read

    results = {}
    for name, _, points, _, holes, step in read(src):
        if name.startswith("Tip") or name in ("Throat", "JawBack"):
            continue
        low = points[::step, ::step]
        i, j = np.indices(points.shape[:2], dtype=np.int32)
        i = np.minimum(i // step, len(low) - 2)
        j = np.minimum(j // step, low.shape[1] - 2)
        delta = np.sqrt(
            np.minimum(
                triangle_distance(points, low[i, j], low[i + 1, j], low[i + 1, j + 1]),
                triangle_distance(points, low[i, j], low[i + 1, j + 1], low[i, j + 1]),
            )
        )
        assert delta[::step, ::step].max() < 0.0001
        live = np.ones((len(low) - 1, low.shape[1] - 1), dtype=bool)
        for a, b, c, d in holes:
            live[a:b, c:d] = False
        delta[~live[i, j]] = np.nan
        select = delta > 0.19
        best = delta[select] ** 2
        start_i, start_j = i[select], j[select]
        probe = points[select]
        for x in range(-2, 3):
            for y in range(-2, 3):
                ii = np.clip(start_i + x, 0, live.shape[0] - 1)
                jj = np.clip(start_j + y, 0, live.shape[1] - 1)
                a, b, c, d = (
                    low[ii, jj],
                    low[ii + 1, jj],
                    low[ii + 1, jj + 1],
                    low[ii, jj + 1],
                )
                dist = np.minimum(
                    triangle_distance(probe, a, b, c), triangle_distance(probe, a, c, d)
                )
                best = np.where(live[ii, jj], np.minimum(best, dist), best)
        delta[select] = np.sqrt(best)
        base_label = (
            name if name in ("Beak", "ChinTip") else name[:-1].rstrip("0123456789")
        )
        results.setdefault(base_label, []).append(delta[np.isfinite(delta)])
        if base_label == "Tusk":
            # Measure the thick folded tusk sheath (first 11 coarse rings) separately.
            sheath_d = delta[: 11 * step]
            results.setdefault("TuskSheath", []).append(sheath_d[np.isfinite(sheath_d)])
    return {
        label: np.percentile(np.concatenate(values) * 10, [50, 95, 100])
        .round(3)
        .tolist()
        for label, values in sorted(results.items())
    }


loss_table = profile_loss()
print("Surface loss mm [p50, p95, max]:", json.dumps(loss_table, indent=2), flush=True)
check.update(
    closing_arc={
        "pivot_cm": [67.88, 0, 41.88],
        "pitch_degrees": [0, -6.5],
        "xy_window_cm": [[72, 112], [-20, 20]],
        "rigid_dental_rows_only": True,
        "bounds": json.loads((src / "bite.json").read_text()),
    },
    surface_distance_upper_bound_mm_p50_p95_max=loss_table,
    atlas=atlas,
    uv_outliers={
        "above_3": int(sum(ratio > 3)),
        "area_fraction_above_3": float(area[ratio > 3].sum() / area.sum()),
        "max": float(ratio[worst]),
        "center_cm": pos[worst].mean(axis=0).astype(float).round(4).tolist(),
    },
    bytes_without_metadata=sum(size.values()),
    file_bytes=size,
)
(package / "check.json").write_text(json.dumps(check, indent=2) + "\n")

font = ImageFont.truetype("DejaVuSans.ttf", 28)
labels = {
    "high": "06f   /   Hochmodell (11,43 Mio.)",
    "game": "06f   /   Spielfassung (79.916 · 2K DX-Y)",
}


def board(fname_fn, distances, title_map, out_name):
    out = Image.new("RGB", (1296 * 2, 928 * len(distances)), "#182326")
    dr = ImageDraw.Draw(out)
    for row, cm in enumerate(distances):
        for col, version in enumerate(("high", "game")):
            fpath = src / fname_fn(version, cm)
            im = Image.open(fpath).convert("RGB")
            assert im.size == (1296, 864), fpath
            x, y = col * 1296, row * 928
            out.paste(im, (x, y + 64))
            dr.text(
                (x + 22, y + 10),
                labels[version] + "   ·   " + title_map[cm],
                font=font,
                fill="#fde6ac" if version == "game" else "#d3dddb",
            )
    out_path = dst / ("laeufer-06f-" + out_name + ".webp")
    out.save(out_path, format="WEBP", quality=92, method=4)
    print("Saved board", out_path.name, out.size, out_path.stat().st_size, flush=True)


# Paired High vs Game comparison boards (50 cm & 2 m, raking color + gray; plus 52 cm snout & 90 cm).
board(
    lambda v, cm: f"{v}-raking-color{cm}.png",
    [50],
    {50: "50 cm · Seitenlicht"},
    "vergleich-50-seitenlicht",
)
board(
    lambda v, cm: f"{v}-raking-gray{cm}.png",
    [50],
    {50: "50 cm · Grau (ohne Karten)"},
    "vergleich-50-grau",
)
board(
    lambda v, cm: f"{v}-raking-color{cm}.png",
    [200],
    {200: "2 m · Seitenlicht"},
    "vergleich-200-seitenlicht",
)
board(
    lambda v, cm: f"{v}-raking-gray{cm}.png",
    [200],
    {200: "2 m · Grau (ohne Karten)"},
    "vergleich-200-grau",
)
board(
    lambda v, cm: f"{v}-raking-color{cm}.png",
    [52],
    {52: "52 cm Stirn & Schnabel · Seitenlicht"},
    "vergleich-stirn-52",
)
board(
    lambda v, cm: f"{v}-color{cm}.png",
    [90],
    {90: "90 cm schräg vorn · Seitenlicht"},
    "vergleich-90-seitenlicht",
)

# Standalone full-res views of the reimported game mesh (including wireframe).
for fname, out_name in [
    ("game-raking-color200.png", "game-kopf-200"),
    ("game-raking-color50.png", "game-auge-50"),
    ("game-raking-color52.png", "game-stirn-52"),
    ("game-raking-color60.png", "game-maul-60"),
    ("game-wire200.png", "game-netz-200"),
]:
    im = Image.open(src / fname).convert("RGB")
    assert im.size == (1296, 864)
    p_out = dst / ("laeufer-06f-" + out_name + ".webp")
    im.save(p_out, format="WEBP", quality=92, method=4)
    print("Saved view", p_out.name, im.size, p_out.stat().st_size, flush=True)
