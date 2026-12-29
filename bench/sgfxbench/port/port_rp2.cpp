// Pico SDK: RP2350-Touch-LCD-2

#include <cstdio>
#include <cstdlib>

#include "hardware/clocks.h"
#include "hardware/sync.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "port.hpp"

extern "C" const uint16_t bench_texture[];  // texture.S, in flash

namespace port {

namespace {

uint32_t g_stack[8192 / 4];
void (*volatile g_job)(int core) = nullptr;

void __not_in_flash_func(core1Main)() {
  for (;;) {
    (void)multicore_fifo_pop_blocking();
    __dmb();
    g_job(1);
    __dmb();
    multicore_fifo_push_blocking(0);
  }
}

}  // namespace

// (config.hpp gives the board layer one core to draw with, so core 1 is free)
void init() { multicore_launch_core1_with_stack(core1Main, g_stack, sizeof(g_stack)); }

const char *chipName() { return "RP2350"; }
uint32_t cpuHz() { return clock_get_hz(clk_sys); }
uint64_t nowUs() { return time_us_64(); }
int cores() { return 2; }

void onAllCores(void (*fn)(int core)) {
  g_job = fn;
  __dmb();
  multicore_fifo_push_blocking(0);
  fn(0);
  (void)multicore_fifo_pop_blocking();
  __dmb();
}

void *allocSram(size_t bytes) {
  // (the block itself is kept in front of it, for freeSram())
  void *block = std::malloc(bytes + 63 + sizeof(void *));
  if (!block) return nullptr;
  void **p = (void **)(((uintptr_t)block + sizeof(void *) + 63) & ~(uintptr_t)63);
  p[-1] = block;
  return p;
}
void freeSram(void *p) {
  if (p) std::free(((void **)p)[-1]);
}
void *sramArena(size_t bytes) { return allocSram(bytes); }
bool hasPsram() { return false; }
void *allocPsram(size_t) { return nullptr; }

const uint16_t *flashTexture() { return bench_texture; }

void settle() { sleep_ms(20); }

}  // namespace port
