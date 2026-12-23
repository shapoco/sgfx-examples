#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// rig3d on the M5Stack CoreP4X, on the whole 480x480 panel

#include <cstddef>

// Options of the board layer (starter/m5corep4x/components/board/board.hpp):
// the frame loop does not sleep to the next tick after each frame
#define APP_CONFIG_NO_FRAME_YIELD 1

namespace app {

// Both cores draw, each with a render context of its own
constexpr int DRAW_CORES = 2;
// Rows per strip: 12 strips per frame
constexpr int STRIP_ROWS = 40;
// The demo's memory: the renderer's arena (64 KB), the field's vertices
// (9 KB), the cat's pose (4 KB)
constexpr size_t POOL_BYTES = 84 * 1024;

}  // namespace app

#endif
