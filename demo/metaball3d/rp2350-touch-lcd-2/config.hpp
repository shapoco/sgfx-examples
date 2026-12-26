#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// metaball3d on the Waveshare RP2350-Touch-LCD-2: the screen in landscape
// (320x240), both cores with a render context each.

#include <cstddef>

namespace app {

constexpr int DRAW_CORES = 2;
// Two buffers of 32 rows that take turns (15 KB each)
constexpr int STRIP_ROWS = 32;
// The renderer's arena, and the demo's memory: that, the noise and the
// pictures of the buttons
constexpr size_t ARENA_BYTES = 192 * 1024;
constexpr size_t POOL_BYTES = ARENA_BYTES + 56 * 1024;

}  // namespace app

// Board options (starter/rp2350-touch-lcd-2/board/board.hpp)
#define APP_CONFIG_STRIPS 2
// The cores take 4 rows of a strip at a time: the model fills some rows of
// a strip more than others
#define APP_CONFIG_TURN_ROWS 4
// Each core's 2D arena: the state stack and scratch memory
#define APP_CONFIG_ARENA2D_BYTES 8192

#endif
