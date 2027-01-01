#!/bin/bash
# Run from the repository root. Read only the ten historical near exports and their materials.
set -euo pipefail
out="${1:?output directory required}"
if [[ "${2:-}" != "--pack-only" ]]; then
    mkdir -p "$out/old/modules"
    git show 6f23a2a:art-source/soldiers/wardrobe.blend | git lfs smudge > "$out/old/wardrobe.blend"
    git show 6f23a2a:art-source/export/spare/modules/sizes.json > "$out/old/modules/sizes.json"
    for file in SK_Spare_A{01,05}_{Helmet,Chest,Gloves,Legs,Boots}_LOD1.fbx; do
        git show "6f23a2a:art-source/export/spare/modules/$file" | git lfs smudge > "$out/old/modules/$file"
    done
    PYTHONDONTWRITEBYTECODE=1 blender -t 5 -b --factory-startup --python-exit-code 1 \
        -P art-source/soldiers/show_kit_compare.py -- "$out/old" "$out/view"
fi
mkdir -p "$out/images"
for mode in old near; do
    for suit in A01 A05; do
        cwebp -quiet -q 94 -metadata none "$out/view/$mode/$suit-3m.png" \
            -o "$out/images/spare-3m-$suit-$mode.webp"
        for slot in Helmet Chest Gloves Legs Boots; do
            key="${suit}_$slot"
            test -f "$out/view/$mode/$key-11.png"
            ffmpeg -nostdin -loglevel error -y -threads 2 -i "$out/view/$mode/$key-%02d.png" \
                -filter_threads 2 -vf 'tile=4x3' -frames:v 1 -threads 2 "$out/sheet.png"
            cwebp -quiet -q 90 -metadata none "$out/sheet.png" -o "$out/images/spare-turn-$key-$mode.webp"
        done
    done
done
