#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// depth3d on the M5Stack CoreP4X, on the whole 480x480 panel

#include <cstddef>

// Options of the board layer (starter/m5corep4x/components/board/board.hpp):
// the frame loop does not sleep to the next tick after each frame
#define APP_CONFIG_NO_FRAME_YIELD 1

namespace app {

// Both cores draw, each with a render context of its own
constexpr int DRAW_CORES = 2;
// Rows per strip: 12 strips per frame, four buffers of 38.4 KB in internal RAM
constexpr int STRIP_ROWS = 40;
// The demo's memory in four blocks, asked of internal RAM but the last. The
// renderer's arena (88 KB) gets it; the shadow map (256 x 176, 88 KB) finds
// no piece left there and goes to PSRAM; the depth of field's working memory
// (12.5 KB per core, with the map's tiles) fits in one of the pieces (32 KB
// at most). The last, in PSRAM: the stones (44 KB) and per core the depth of
// a strip and 4 rows of picture above and below it (46 KB).
constexpr size_t POOL_BYTES = 88 * 1024;

}  // namespace app

#define DEPTH3D_FAST2_BYTES (88 * 1024)
#define DEPTH3D_POOL2_BYTES (144 * 1024)
#define DEPTH3D_ARENA_BYTES (88 * 1024)
#define DEPTH3D_DEPTH_ROWS 40
#define DEPTH3D_FAST3_BYTES (30 * 1024)

#endif
