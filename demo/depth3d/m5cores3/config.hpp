#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// depth3d on the M5Stack CoreS3 (320x240)

#include <cstddef>

// Options of the board layer (starter/m5cores3/components/board/board.hpp):
// the frame loop does not sleep to the next tick after each frame
#define APP_CONFIG_NO_FRAME_YIELD 1

namespace app {

// Both cores draw, each with a render context of its own
constexpr int DRAW_CORES = 2;
// Rows per strip: 15 strips per frame, four buffers of 10 KB in internal RAM
constexpr int STRIP_ROWS = 16;
// The demo's memory in four blocks. The first, in internal RAM: the
// renderer's arena (96 KB). The second, for the shadow map (192 x 128, 48 KB,
// and its tiles), finds no room left there and goes to PSRAM (the map in
// internal RAM and the arena in PSRAM: 3% slower). The third, in internal
// RAM: the depth of field's working memory (5 KB per core). The fourth, in
// PSRAM: the stones (44 KB) and per core the depth of a strip and 4 rows of
// picture above and below it (15 KB).
constexpr size_t POOL_BYTES = 96 * 1024;

}  // namespace app

#define DEPTH3D_FAST2_BYTES (50 * 1024)
#define DEPTH3D_FAST3_BYTES (12 * 1024)
#define DEPTH3D_POOL2_BYTES (80 * 1024)
#define DEPTH3D_MAP_W 192
#define DEPTH3D_MAP_H 128
#define DEPTH3D_DEPTH_ROWS 16

#endif
