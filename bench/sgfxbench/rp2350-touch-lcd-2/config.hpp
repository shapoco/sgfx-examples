#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// SgfxBench on the RP2350-Touch-LCD-2

// The ring of the table: 3 strips
#define APP_CONFIG_STRIPS 3
#define APP_CONFIG_ARENA2D_BYTES 4096
#define BENCH_HOT __attribute__((section(".time_critical.bench")))
// Where the renderer's code runs from, for the log
#define BENCH_CODE_IN "SRAM"

namespace app {

constexpr const char *BOARD_NAME = "RP2350-Touch-LCD-2";
// Of the board layer, which shows the pictures and the table; the benchmark
// runs the other core itself (../port/)
constexpr int DRAW_CORES = 1;
constexpr int STRIP_ROWS = 16;

}  // namespace app

#endif
