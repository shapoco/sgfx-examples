#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// SgfxBench on the CoreS3

#define BENCH_HOT __attribute__((section(".iram1.bench")))
// Where the renderer's code runs from, for the log
#define BENCH_CODE_IN "IRAM (loop) and flash"

namespace app {

constexpr const char *BOARD_NAME = "CoreS3";
// Of the board layer, which shows the pictures and the table; the benchmark
// runs the other core itself (../port/)
constexpr int DRAW_CORES = 1;
constexpr int STRIP_ROWS = 16;

}  // namespace app

#endif
