#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// rig3d on the Waveshare RP2350-Touch-LCD-2

#include <cstddef>

namespace app {

// Both cores draw, each with a render context of its own
constexpr int DRAW_CORES = 2;
// Rows per strip (the board's ring of 8 strips)
constexpr int STRIP_ROWS = 8;
// The demo's memory: the renderer's arena (64 KB), the field's vertices
// (9 KB), the cat's pose (4 KB)
constexpr size_t POOL_BYTES = 84 * 1024;

}  // namespace app

// The 2D library's scratch memory per core (the text needs little)
#define APP_CONFIG_ARENA2D_BYTES 8192

#endif
