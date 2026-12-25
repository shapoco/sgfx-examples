#!/bin/bash
# Build the application for the PC and write frames as PNG files (no board
# needed). The arguments go to host/main.cpp:
#
#   ./preview.sh -x all table.png              # the table of the results
#   ./preview.sh -x all -z 480x480 table.png   # on another screen
#   ./preview.sh -x 'show 3' texture.png       # the picture of a condition
#
# The figures are those of the PC and say nothing about a board.
set -eu
cd "$(dirname "$0")"
: "${SHAPOGFX_PATH:?set SHAPOGFX_PATH to a clone of https://github.com/shapoco/shapo-gfx}"
cmake -S host -B build_host -DCMAKE_BUILD_TYPE=Release > build_host.log 2>&1 \
  && cmake --build build_host -j >> build_host.log 2>&1 \
  || { cat build_host.log >&2; exit 1; }
./build_host/preview "$@"
