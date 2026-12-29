#ifndef PORT_HPP
#define PORT_HPP

// What the benchmark needs of the chip beyond app.hpp: a clock, the other
// core, memory of a given kind and the large texture in flash. Implemented
// by ../port/port_esp.cpp, port_rp2.cpp and port_host.cpp.

#include <cstddef>
#include <cstdint>

namespace port {

// Once, before anything below
void init();

const char *chipName();
uint32_t cpuHz();  // measured
uint64_t nowUs();

// fn(0) on this core and fn(1) on the other at the same time; returns when
// both are done. With one core only fn(0) runs.
int cores();
void onAllCores(void (*fn)(int core));

// Memory for the lifetime of the program, 64-byte aligned; nullptr when the
// chip has none of that kind or it does not fit. Never the other kind.
void *allocSram(size_t bytes);
void *allocPsram(size_t bytes);
bool hasPsram();
void freeSram(void *p);  // of allocSram() or sramArena(), or nullptr
// The arena of the renderer in SRAM: apart from allocSram() because it is the
// largest block and may have to be reserved before the heap is broken up
void *sramArena(size_t bytes);

// The 512 x 512 texture in RGB565_SWAPPED (../tools/make_texture.py), read
// from flash through the cache; nullptr when it is missing
const uint16_t *flashTexture();

// Wait until the panel's transfers of the last frame are over
void settle();

}  // namespace port

#endif
