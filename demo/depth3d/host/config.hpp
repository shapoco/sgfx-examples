#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// depth3d on the PC (preview) and in the browser

#include <cstddef>

namespace app {

constexpr int DRAW_CORES = 1;
// Rows per strip; 0: the whole screen at once (-s of the preview overrides)
constexpr int STRIP_ROWS = 0;
// The demo's memory: the renderer's arena (96 KB), the shadow map (88 KB),
// the stones (44 KB) and the depth of the rows drawn at once (grows with the
// width of the screen)
constexpr size_t POOL_BYTES = 640 * 1024;

}  // namespace app

#endif
