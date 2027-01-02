"""Report actual source bytes and a separate block-compression model."""

import sys, json, zipfile, io
from pathlib import Path

root = Path(sys.argv[1])
pack = root / "Ovid"
mesh = pack / "SM_Ovid_Study.fbx"
sizing = {}
for size in [2048, 4096]:
    folder = pack / str(size)
    files = [mesh, *sorted(folder.iterdir())]
    assert len(files) == 6
    raw = sum(p.stat().st_size for p in files)
    buf = io.BytesIO()
    with zipfile.ZipFile(
        buf, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9
    ) as z:
        for p in files:
            z.write(p, p.relative_to(pack))
    blocks = sum(((max(1, size >> i) + 3) // 4) ** 2 for i in range(size.bit_length()))
    sizing[size] = dict(
        bytes={str(p.relative_to(pack)): p.stat().st_size for p in files},
        total=raw,
        source_deflate_zip=len(buf.getbuffer()),
        estimated_gpu_mip_bytes=blocks * (16 + 16 + 8 + 16),
    )
read = json.loads((root / "read.json").read_text())
for name, stats in read["slots"].items():
    stats["image_references_in_fbx"] = stats.pop("images")
    stats["mapped_resolutions"] = []
    for size in (2048, 4096):
        d = pack / str(size)
        config = json.loads((d / "Materials.json").read_text())
        slot = config["slots"][name]
        assert config["size"] == size and slot["texels_at_4096"] > 0
        assert (
            set(slot["maps"])
            == set(config["textures"])
            == {"Base", "Normal", "ORM", "CT"}
        )
        for file in slot["maps"].values():
            with (d / file).open("rb") as f:
                header = f.read(24)
            assert (
                header.startswith(b"\x89PNG")
                and header[16:24] == size.to_bytes(4, "big") * 2
            )
        stats["mapped_resolutions"].append(size)
read["surface_samples"] = json.loads((root / "texels.json").read_text())
read["parts_before_join"] = json.loads((root / "parts.json").read_text())
read["parts_columns"] = ["triangles", "degenerate_or_sliver_faces_removed"]
read["variants"] = sizing
read["estimate_basis"] = (
    "One atlas per dressed character. Spare in three armor sets counts as three complete variants. Base BC7, Normal BC5, ORM BC1, CT BC5 including mip tail. No engine package measurement."
)
read["projections"] = {}
for title, n2, n4 in [
    ("all_2048", 9, 0),
    ("all_4096", 0, 9),
    ("Ovid_4096", 8, 1),
    ("Ovid_and_Spare_4096", 5, 4),
]:
    read["projections"][title] = {
        key: n2 * sizing[2048][key] + n4 * sizing[4096][key]
        for key in ["total", "source_deflate_zip", "estimated_gpu_mip_bytes"]
    }
print(sizing, read["projections"])
(pack / "Checks.json").write_text(json.dumps(read, indent=2) + "\n")
