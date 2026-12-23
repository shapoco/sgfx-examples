#!/bin/bash
# Regenerates app/model/cat.hpp from assets/cat/cat.glb (the mesh, the skin,
# the texture and the seven motions). The result is kept in the repository;
# this is for after a change of the converter or of the cat (export cat.glb
# from cat.blend first: see assets/cat/README.md).
set -eu
cd "$(dirname "$0")"
: "${SHAPOGFX_PATH:?set SHAPOGFX_PATH to a clone of https://github.com/shapoco/shapo-gfx}"
PYTHON=${PYTHON:-python3}
"$PYTHON" "$SHAPOGFX_PATH/bin/gltf2cpp" --vertex-format packed --max-influences 2 --namespace cat_model \
  assets/cat/cat.glb app/model/cat.hpp
