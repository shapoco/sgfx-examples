#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// depth3d on the Waveshare RP2350-Touch-LCD-2: the screen in landscape
// (320x240), both cores with a render context each.

#include <cstddef>

namespace app {

constexpr int DRAW_CORES = 2;
// Two buffers of 32 rows that take turns (15 KB each)
constexpr int STRIP_ROWS = 32;
// The demo's memory: the renderer's arena (96 KB), the shadow map (192 x
// 128, 48 KB), the stones (44 KB) and per core the depth of field's depth of
// 16 rows, 4 rows of picture above and below them and its working memory
// (20 KB)
constexpr size_t POOL_BYTES = 232 * 1024;

}  // namespace app

#define DEPTH3D_MAP_W 192
#define DEPTH3D_MAP_H 128
#define DEPTH3D_DEPTH_ROWS 16

// Board options (starter/rp2350-touch-lcd-2/board/board.hpp)
#define APP_CONFIG_STRIPS 2
// The cores take 16 rows of a strip at a time (with the depth of field each
// turn draws 3 more rows for the blur)
#define APP_CONFIG_TURN_ROWS 16
// Each core's 2D arena: the state stack and scratch memory
#define APP_CONFIG_ARENA2D_BYTES 8192

#endif
