#!/bin/bash
# Run from the repository. Only the supplied empty output directory is written.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
here="$(cd "$(dirname "$0")" && pwd)"
rev=848855097bcd46f34335a6d7c681769dc06f9820
mkdir -p "${1:?output directory required}"
root="$(cd "$1" && pwd)"
stage="${2:-all}"
out="$root/animal"
run_blender() {
    nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 "$@"
}
world_file() {
    git show "$rev:art-source/$1" | git lfs smudge "art-source/$1" > "$root/$1"
}
if [[ "$stage" == world || "$stage" == all ]]; then
    git cat-file -e "$rev^{commit}"
    mkdir -p "$root/world" "$root/export/world/fotos" "$root/rocks"
    world_file world/brut.blend
    for f in {C,H}_{Beton,Erde,Stoff,Stahl}.png; do
        world_file "export/world/fotos/$f"
    done
    rock=art-source/export/world/brut/SM_Brut_Deckungsfels.fbx
    git show "$rev:$rock" | git lfs smudge "$rock" > "$root/rocks/SM_Brut_Deckungsfels.fbx"
    git show "$rev:art-source/export/world/brut/hoehle.json" > "$root/rocks/hoehle.json"
    run_blender "$root/world/brut.blend" -P "$here/chamber.py" -- "$root/room.npz"
fi
if [[ "$stage" == model || "$stage" == all ]]; then
    run_blender -P "$here/queen.py" -- "$out" export
    run_blender -P "$here/verify.py" -- "$out" "$root/room.npz"
    run_blender -P "$here/cover.py" -- "$out" "$root/rocks"
fi
if [[ "$stage" == images || "$stage" == all ]]; then
    run_blender -P "$here/queen.py" -- "$root/studio"
    run_blender "$root/world/brut.blend" -P "$here/within.py" -- "$root/studio"
    for view in profile frontal overhead whole hanging cave entrance; do
        nice -n 15 cwebp -quiet -q 95 -metadata none "$root/studio/$view.png" -o "$root/brutmutter-04-$view.webp"
    done
fi
if [[ "$stage" == film || "$stage" == all ]]; then
    run_blender "$root/world/brut.blend" -P "$here/within.py" -- "$out" film
    nice -n 15 ffmpeg -loglevel error -framerate 15 -i "$out/drop/%04d.png" -frames:v 36 -c:v libx264 -threads 4 -pix_fmt yuv420p -crf 15 -movflags +faststart -an -y "$root/brutmutter-04.mp4"
fi
if [[ "$stage" == budget ]]; then
    mkdir -p "$root/lite"
    cp "$here/Mater.blend" "$root/lite/"
    run_blender "$root/world/brut.blend" -P "$here/within.py" -- "$root/lite" budget
    run_blender -P "$here/check_budget.py" -- "$root/lite"
    for view in {entrance,cave}{original,front,baked}; do
        nice -n 15 cwebp -quiet -q 95 -metadata none "$root/lite/$view.png" -o "$root/brutmutter-04-$view.webp"
    done
fi
