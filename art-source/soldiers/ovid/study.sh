#!/bin/bash
# Keep the fixture, camera comparison and transfer test outside the shipping model.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
here="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "${1:?output directory required}"/{old,quality}
out="$(cd "$1" && pwd)"
run_blender() {
    nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P "$@"
}
run_blender "$here/audit_uv.py" -- "$out/old"
run_blender "$here/build.py" -- "$out/old" study old
run_blender "$here/build.py" -- "$out/quality" study audit room
run_blender "$here/build.py" -- "$out/quality" study maps master
for type in old quality; do
    for path in "$out/$type"/*.png; do
        view="$(basename "$path" .png)"
        nice -n 15 cwebp -quiet -q 94 -metadata none "$path" -o "$out/spare-ovid-study-$type-$view.webp"
    done
done
