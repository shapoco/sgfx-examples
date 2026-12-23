#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// rig3d on the Cheap Yellow Display (ESP32-2432S028R)

#include <cstddef>

namespace app {

// Both cores draw, each with a render context of its own
constexpr int DRAW_CORES = 2;
// Rows per strip
constexpr int STRIP_ROWS = 16;
// The demo's memory: the renderer's arena (64 KB), the field's vertices
// (9 KB), the cat's pose (4 KB)
constexpr size_t POOL_BYTES = 84 * 1024;

}  // namespace app

// Options of the board layer (starter/cyd/main/main.cpp): two strips that
// take turns, the 2D arena of each core (for the text), and the frame loop
// does not sleep to the next tick after each frame
#define APP_CONFIG_STRIPS 2
#define APP_CONFIG_ARENA2D_BYTES 8192
#define APP_CONFIG_NO_FRAME_YIELD 1

#endif
