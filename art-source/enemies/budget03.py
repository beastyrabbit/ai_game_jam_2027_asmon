"""Reproducible source-file projection. No estimate of cooked Unreal package size."""

import json
from pathlib import Path
import subprocess

repo = Path(__file__).resolve().parents[2]
base = repo / "art-source/export/enemies"
here = base / "RunnerUE03"
meta = json.loads((here / "RunnerUE03.json").read_text())
materials = json.loads((here / "materials.json").read_text())
tests = json.loads((here / "checks.json").read_text())
assert len(meta["clips"]) == 13 and meta["bones"] == 51
assert (here / meta["animation"]).is_file() and not list(here.glob("AS*.fbx"))
assert (here / "SK_RunnerUE03.fbx").read_bytes() == (
    base / "Runner03/SK_Runner03.fbx"
).read_bytes()
assert {
    file for rec in materials["slots"].values() for file in rec["images"].values()
} == {p.name for p in here.glob("*.png")}
for label, entry in meta["files"].items():
    assert (here / entry["file"]).stat().st_size == entry["bytes"]
    contacts = json.loads((here / ("face-check-" + label + ".json")).read_text())
    assert len(contacts["pairs"]) == (4 if label == "LOD3" else 16)
    checks = tests[label]["Base"]
    assert set(checks) == set(meta["clips"]) == set(contacts["clips"])
    assert sum(c["samples"] for c in checks.values()) == 801
    for clip, spec in checks.items():
        face = contacts["clips"][clip]
        assert (
            spec["samples"] == face["samples"] == 2 * meta["clips"][clip]["frames"] + 1
        )
        assert spec["min_cm"] >= 0 and not spec["contacts"] and not face["contacts"]


def size(directory, pattern):
    files = list(directory.glob(pattern))
    assert files, (directory, pattern)
    return sum(f.stat().st_size for f in files)


# Read the published LFS pointer sizes without downloading any boss assets.
revision = "ce823c74404b1d88df16e26df6e1e40ad47488de"


def boss(directory):
    def git(*args):
        return subprocess.check_output(["git", *args], cwd=repo)

    files = (
        git("ls-tree", "-r", "--name-only", revision, "art-source/export/" + directory)
        .decode()
        .splitlines()
    )
    amount = 0
    for path in files:
        if path.endswith(".fbx"):
            data = git("show", revision + ":" + path)
            amount += (
                int(data.split()[-1])
                if data.startswith(b"version https://git-lfs")
                else len(data)
            )
    assert amount > 0
    return amount


plate = size(here, "Runner_Plate_*.png")
body = size(here, "Runner_Body_*.png")
extra = size(here, "*.png") - plate - body
large = size(base / "Runner03", "Runner_Plate_*.png")
skin = body - size(here, "Runner_Body_Color.png")
mesh = size(here, "*.fbx")
king = boss("porter02-full")
queen = boss("mater")


def motion(name):
    return size(base / (name + "02"), "AS*.fbx")


# One position delta (XYZ float32) per vertex per extra shape as a planning allowance.
vertices = sum(json.loads((here / "transitions.json").read_text())["vertices"])


def adult(name):
    old = base / (name + "02")
    variants = json.loads((old / (name + "02.json")).read_text())["variants"]
    return (
        mesh + motion(name) + size(old, "SM*.fbx") + 12 * vertices * (len(variants) - 1)
    )


# Shape-specific normal and ARCT maps remain unique. Reuse body colour on
# matching beetle parts and allow one 1024 colour patch for the acid sac.
rows = [
    ("runner", adult("Runner"), plate + body + extra),
    (
        "spitter",
        adult("Spitter"),
        plate + skin + size(here, "Runner_Body_Color.png") // 4,
    ),
    ("shepherd", mesh + motion("Shepherd"), plate + body + extra),
    ("shooter", mesh + motion("Shooter"), plate),
    (
        "brood",
        size(base / "BroodEgg02", "*.fbx") + size(base / "Hatchling02", "*.fbx"),
        body,
    ),
    ("porter", king, large + body),
    ("broodmother", queen, large + body),
]
fbx = sum(row[1] for row in rows)
png = sum(row[2] for row in rows)
# Additional body atlases, independent detail sets, and a second 4K set per boss.
reserve = (
    body
    + (body - skin - size(here, "Runner_Body_Color.png") // 4)
    + 4 * extra
    + 2 * (large - body)
)
result = dict(
    unit="bytes",
    boss_revision=revision,
    measured_runner=dict(
        mesh=mesh,
        plate=plate,
        body=body,
        detail_and_moss=extra,
        total=mesh + plate + body + extra,
    ),
    projection={key: dict(fbx=m, png=c, total=m + c) for key, m, c in rows},
    projected_bytes=dict(
        fbx=fbx,
        png=png,
        total=fbx + png,
        independent_full_boss_sets=fbx + png + reserve,
    ),
)
print(json.dumps(result, indent=2))
(repo / "_bmad-output/gegner-3d/kernkosten-03.json").write_text(
    json.dumps(result, indent=2) + "\n"
)
