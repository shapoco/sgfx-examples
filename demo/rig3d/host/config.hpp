#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// rig3d on the PC (preview) and in the browser

#include <cstddef>

namespace app {

constexpr int DRAW_CORES = 1;
// Rows per strip; 0: the whole screen at once (-s of the preview overrides)
constexpr int STRIP_ROWS = 0;
// The demo's memory: the renderer's arena (64 KB), the field's vertices
// (9 KB), the cat's pose (4 KB)
constexpr size_t POOL_BYTES = 96 * 1024;

}  // namespace app

#endif
