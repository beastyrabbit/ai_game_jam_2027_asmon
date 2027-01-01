#!/bin/sh
# One pass through the four actions, at their original frame rate.
set -eu
d="$1"
PYTHONDONTWRITEBYTECODE=1 nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P "$(dirname "$0")/show.py" -- "$d" movie
nice -n 15 ffmpeg -loglevel error -framerate 30 -i "$d/Hover/frame%04d.png" -framerate 30 -i "$d/Bank/frame%04d.png" -framerate 30 -i "$d/Land/frame%04d.png" -framerate 30 -i "$d/Serum/frame%04d.png" -filter_complex '[0:v][1:v][2:v][3:v]concat=n=4:v=1:a=0' -c:v libx264 -threads 4 -pix_fmt yuv420p -crf 16 -movflags +faststart -an -y "$d/rescue.mp4"
