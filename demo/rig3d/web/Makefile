# rig3d as a web page: `make` writes ../../../docs/rig3d/rig3d.wasm
# (needs Emscripten), `make check` runs it in Node.js. See web.mk.
WEB_SCREEN := 480x270
WEB_NAME := rig3d
WEB_OUT_DIR := ../../../docs/rig3d
WEB_CONFIG_DIR := ../host
WEB_FLAGS := -DSHAPOGFX3D_SKIN=1 -DWEB_MIN_W=240 -DWEB_MIN_H=180 -DWEB_MAX_W=960 -DWEB_MAX_H=720
WEB_PAGE := no
include web.mk
