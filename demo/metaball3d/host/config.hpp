#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// metaball3d on the PC (preview) and in the browser

#include <cstddef>

namespace app {

constexpr int DRAW_CORES = 1;
// Rows per strip; 0: the whole screen at once (-s of the preview overrides)
constexpr int STRIP_ROWS = 0;
// The renderer's arena, and the demo's memory: that and the pictures of the
// buttons, which grow with the screen (this is enough for 960x720)
constexpr size_t ARENA_BYTES = 256 * 1024;
constexpr size_t POOL_BYTES = ARENA_BYTES + 512 * 1024;

}  // namespace app

#endif
