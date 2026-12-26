#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// metaball3d on the M5Stack CoreS3 (320x240)

#include <cstddef>

// Options of the board layer (starter/m5cores3/components/board/board.hpp):
// the frame loop does not sleep to the next tick after each frame
#define APP_CONFIG_NO_FRAME_YIELD 1

namespace app {

// Both cores draw, each with a render context of its own
constexpr int DRAW_CORES = 2;
// Rows per strip: 15 strips per frame, four buffers of 10 KB in internal RAM
constexpr int STRIP_ROWS = 16;
// The renderer's arena, and the demo's memory in two blocks: the first with
// the arena and the noise goes to internal RAM, the second with the pictures
// of the buttons to PSRAM
constexpr size_t ARENA_BYTES = 128 * 1024;
constexpr size_t POOL_BYTES = 134 * 1024;

}  // namespace app

#define METABALL3D_POOL2_BYTES (64 * 1024)

#endif
