#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// depth3d on the Cheap Yellow Display (ESP32, 320 x 240 in landscape)

#include <cstddef>

namespace app {

// Both cores draw
constexpr int DRAW_CORES = 2;
// Strips of 32 rows: one is drawn while the other goes to the panel
constexpr int STRIP_ROWS = 32;
// The demo's memory in three blocks, from pieces of the ESP32's RAM: the
// renderer's arena (80 KB), the shadow map (128 x 96, 24 KB), per core the
// depth of field's depth of 12 rows, 4 rows of picture above and below them
// and its working memory (17 KB), and the stones (44 KB).
constexpr size_t POOL_BYTES = 132 * 1024;

}  // namespace app

#define DEPTH3D_FAST3_BYTES (10 * 1024)
#define DEPTH3D_POOL2_BYTES (48 * 1024)
#define DEPTH3D_ARENA_BYTES (80 * 1024)
#define DEPTH3D_SPAN_CAPACITY 160
#define DEPTH3D_MAP_W 128
#define DEPTH3D_MAP_H 96
#define DEPTH3D_DEPTH_ROWS 12

// Options of the starter's board layer (starter/cyd/main/main.cpp,
// components/board/board.hpp)
// Two strips, each drawn by both cores taking turns at 12 rows of it (with
// the depth of field each turn draws 3 more rows for the blur)
#define APP_CONFIG_STRIPS 2
#define APP_CONFIG_TURN_ROWS 12
// Per core: the 2D context's state stack and scratch memory
#define APP_CONFIG_ARENA2D_BYTES 8192
// Nothing else runs on this board: no tick of sleep between frames
#define APP_CONFIG_NO_FRAME_YIELD 1

#endif
