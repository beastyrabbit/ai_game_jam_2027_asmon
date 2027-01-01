"""Blender headless staging only. No changes inside game/ or existing target folders."""

from pathlib import Path
import argparse, gzip, json, sys, tempfile
from math import radians, cos, sin

exec((Path(__file__).parent / "hain/geometry.py").read_text(encoding="utf-8"))
parser = argparse.ArgumentParser()
parser.add_argument("destination", nargs="?", type=Path)
parser.add_argument("--world", type=Path, default=src.parent / "world")
parser.add_argument("--dry-run", action="store_true")
parser.add_argument("--tier", type=int, choices=(0, 1, 2), default=1)
parser.add_argument("--camera", choices=("wald", "dach_sued"), default="wald")
args = parser.parse_args(sys.argv[sys.argv.index("--") + 1 :])
if args.dry_run:
    temp = tempfile.TemporaryDirectory()
    out = Path(temp.name) / "test"
elif args.destination:
    out = args.destination.resolve()
else:
    parser.error("Pass a new output directory or --dry-run")
sys.path.insert(0, str(args.world.resolve()))
import terrain

data = json.loads(gzip.decompress((dest / "Kernflecken.json.gz").read_bytes()))
catalog = read(base / "plants.json")
layout = read(base / "kern-hain.json")
for idx, factor in read(dest / "Hoehenanpassung.json").items():
    obj = layout["instances"][int(idx)]
    obj["scale"] = [v * factor for v in obj["scale"]]
for idx, (x_cm, y_cm, factor) in read(dest / "Gruppen.json").items():
    obj = layout["instances"][int(idx)]
    obj["cm"][:2] = [x_cm, y_cm]
    obj["scale"] = [v * factor for v in obj["scale"]]
forms = read(dest / "Formen.json")
terrain.sample(0, 0)
out.mkdir(parents=True, exist_ok=False)
exec((src / "hain/stage_assets.py").read_text(encoding="utf-8"))
exec((src / "hain/stage_scene.py").read_text(encoding="utf-8"))
if args.dry_run:
    temp.cleanup()
