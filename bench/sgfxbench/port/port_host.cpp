// The preview on the PC: to look at the pictures and at the table. Its
// figures say nothing about a board.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "port.hpp"

namespace port {

void init() {}
const char *chipName() { return "PC"; }
uint32_t cpuHz() { return 1000000000u; }  // (cycles in the log are nanoseconds)
uint64_t nowUs() {
  using namespace std::chrono;
  return (uint64_t)duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}
int cores() { return 2; }
void onAllCores(void (*fn)(int core)) {
  std::thread other(fn, 1);
  fn(0);
  other.join();
}
void *allocSram(size_t bytes) { return std::aligned_alloc(64, (bytes + 63) & ~(size_t)63); }
void *allocPsram(size_t bytes) { return allocSram(bytes); }
void freeSram(void *p) { std::free(p); }
bool hasPsram() { return true; }
void *sramArena(size_t bytes) { return allocSram(bytes); }

const uint16_t *flashTexture() {
  constexpr size_t BYTES = 512 * 512 * 2;
  static uint16_t pixels[BYTES / 2];
  std::FILE *f = std::fopen(BENCH_TEXTURE_FILE, "rb");
  if (!f) return nullptr;
  const size_t n = std::fread(pixels, 1, BYTES, f);
  std::fclose(f);
  return n == BYTES ? pixels : nullptr;
}

void settle() {}

}  // namespace port
