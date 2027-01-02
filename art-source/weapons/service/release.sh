#!/bin/bash
# Keep all build products outside the source tree until the previews are reviewed.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
here="$(cd "$(dirname "$0")" && pwd)"
slug="${1:?weapon name required}"
mkdir -p "${2:?output directory required}"
out="$(cd "$2" && pwd)"
run_blender() {
    nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P "$@"
}
run_blender "$here/build.py" -- "$slug" "$out"
run_blender "$here/../../lib/check_fbx.py" -- "$out/$slug"
run_blender "$here/check.py" -- "$slug" "$out"
run_blender "$here/show.py" -- "$slug" "$out"
views=(hero side detail change held player hands)
if [[ "$slug" == schleuse ]]; then views+=(pump); fi
if [[ "$slug" == patience ]]; then views+=(eighth); fi
for view in "${views[@]}"; do
    nice -n 15 cwebp -quiet -q 95 -metadata none "$out/$view.png" -o "$out/waffen-$slug-$view.webp"
done
