#!/bin/sh
# Run one world script with low priority on half the cores: art-source/world/run.sh build_graybox.py [args]
here=$(dirname "$0")
script=$1
shift
cores=$(($(nproc) / 2))
exec nice -n 19 taskset -c "0-$((cores - 1))" blender -b --factory-startup -t "$cores" --python-exit-code 1 -P "$here/$script" -- "$@"
