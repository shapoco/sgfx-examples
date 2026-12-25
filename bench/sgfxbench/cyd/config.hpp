#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// SgfxBench on the CYD

// Two strips of 16 rows: the rest of the RAM is the benchmark's
#define APP_CONFIG_STRIPS 2
#define APP_CONFIG_ARENA2D_BYTES 4096
#define BENCH_HOT __attribute__((section(".iram1.bench")))
// Where the renderer's code runs from, for the log
#define BENCH_CODE_IN "IRAM"

namespace app {

constexpr const char *BOARD_NAME = "CYD";
// Of the board layer, which shows the pictures and the table; the benchmark
// runs the other core itself (../port/)
constexpr int DRAW_CORES = 1;
constexpr int STRIP_ROWS = 16;

}  // namespace app

#endif
