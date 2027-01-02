#!/bin/bash
# Keep the sampled poses and raw renders in a separate directory.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
here="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "${1:?output directory required}/ovid"
out="$(cd "$1" && pwd)"
probe="$here/../../characters/ovid"
nice -n 15 ffmpeg -y -loglevel error -i "$probe/Jacquard.png" -vf scale=512:512:flags=lanczos -pix_fmt rgb24 -compression_level 9 "$out/ovid/Jacquard.png"
cp "$probe/Galloon.png" "$out/ovid/"
run_blender() {
    nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P "$@"
}
run_blender "$here/build.py" -- "$out" release shots movie
run_blender "$here/../../lib/check_fbx.py" -- "$out/ovid"
run_blender "$here/check.py" -- "$out"
nice -n 15 ffmpeg -y -loglevel error -framerate 10 -i "$out/frames/%04d.png" -an -map_metadata -1 -c:v libx264 -threads 4 -crf 16 -pix_fmt yuv420p -movflags +faststart "$out/spare-ovid-moves.mp4"
for view in Idle10 Walk22 Bless38 Seal26 Seal49 Offer52 close; do
    nice -n 15 cwebp -quiet -q 95 -metadata none "$out/$view.png" -o "$out/spare-ovid-$view.webp"
done
