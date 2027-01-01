"""Check the deliverable byte budget, filenames, probe coverage and FBX reports."""

import json, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

here = Path(__file__).resolve().parent
art = here.parent
ex = art / "export" / "enemies"
docs = art.parent / "_bmad-output" / "gegner-3d"
sheet = Image.new("RGB", (968, 236), "#171618")
draw = ImageDraw.Draw(sheet)
font = ImageFont.truetype("DejaVuSans.ttf", 18)
small = ImageFont.truetype("DejaVuSans.ttf", 15)
draw.text(
    (18, 10), "Kernwald   /   50 m   /   Originalpixel", fill="#ead4b5", font=small
)
files = set()
count = 0
for i, (kind, label, n, cap) in enumerate(
    [
        ("Shepherd", "Hirte", 9, 60000),
        ("Shooter", "Schütze", 10, 45000),
        ("Runner", "Läufer", 13, 20000),
        ("Spitter", "Spucker", 11, 25000),
    ]
):
    name = kind + "02"
    path = ex / name

    def read(stem):
        return json.loads((path / (stem + ".json")).read_text())

    m = read(name)
    assert m["lods"]["LOD0"] <= cap and len(m["clips"]) == n
    assert (here / (name + ".blend")).is_file()
    sizes = m["fbx_bytes"].copy()
    bug = kind in ("Runner", "Spitter")
    if bug:
        parts = read("fragments")
        assert len(parts) == 8
        sizes.update({p["file"]: p["bytes"] for p in parts.values()})
        assert set(read("pose_error_cm")) == set(m["clips"])
        assert max(read("pose_error_cm").values()) < 0.0002
    assert set(sizes) == {p.name for p in path.glob("*.fbx")}
    for f, b in sizes.items():
        assert (path / f).stat().st_size == b
        files.add(path / f)
    checks = read("checks")
    assert set(checks) == set(m["lods"])
    for lod, report in checks.items():
        if not bug:
            report = {"Base": report}
        for v in report.values():
            assert set(v) == set(m["clips"])
            for clip, c in v.items():
                assert (
                    not c["contacts"]
                    and c["samples"] == m["clips"][clip]["frames"] * 2 + 1
                )
                assert -0.05 < c["min_cm"] <= c["max_cm"] < 3.4
                count += c["samples"]
    stem = label.lower().replace("ü", "ue").replace("ä", "ae")
    assert (
        docs / (stem + ("-probe.webp" if kind == "Shepherd" else "-02-probe.webp"))
    ).is_file()
    im = Image.open(docs / (stem + "-02-kernwald.webp"))
    x = 8 + i * 240
    sheet.paste(im.crop((584, 336, 820, 487)), (x, 40))
    draw.text((x + 118, 211), label, font=font, fill="#f3e8d8", anchor="mm")
    print(kind, sum(sizes.values()), len(m["clips"]), m["lods"])
for stock, n in [("stock02", 13), ("husk02", 10)]:
    images = list((ex / stock).glob("*.png"))
    assert len(images) == n
    for p in images:
        Image.open(p).verify()
    files.update(images)
size = sum(p.stat().st_size for p in files)
assert size < 25000000
print(len(files), size, count)
if "--sheet" in sys.argv:
    sheet.save(docs / "kernwald-50m.webp", lossless=True)
