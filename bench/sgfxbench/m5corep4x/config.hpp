#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// SgfxBench on the CoreP4X

// Where the renderer's code runs from, for the log
#define BENCH_CODE_IN "PSRAM"

namespace app {

constexpr const char *BOARD_NAME = "CoreP4X";
// Of the board layer, which shows the pictures and the table; the benchmark
// runs the other core itself (../port/)
constexpr int DRAW_CORES = 1;
constexpr int STRIP_ROWS = 16;

}  // namespace app

#endif
