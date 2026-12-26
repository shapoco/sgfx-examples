# metaball3d as a web page: `make` writes ../../../docs/metaball3d/metaball3d.wasm
# (needs Emscripten), `make check` runs it in Node.js. See web.mk.
WEB_SCREEN := 480x360
WEB_NAME := metaball3d
WEB_OUT_DIR := ../../../docs/metaball3d
WEB_CONFIG_DIR := ../host
WEB_FLAGS := -DSHAPOGFX3D_SHADER=1 -DWEB_MIN_W=320 -DWEB_MIN_H=240 -DWEB_MAX_W=960 -DWEB_MAX_H=720 -DWEB_LANDSCAPE_ONLY=1
WEB_PAGE := no
include web.mk
