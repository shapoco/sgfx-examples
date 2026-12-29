#ifndef BENCH_HPP
#define BENCH_HPP

// The measurement (see ../README.md for what the figures mean)

#include <cstdint>

#include "shapoco/gfx3d/gfx3d.hpp"

namespace bench {

// What the triangles are filled with, in the order of the tables
enum class Fill : uint8_t { FLAT, GOURAUD, TEX_SMALL, TEX_LARGE, SHADER };
constexpr int FILL_COUNT = 5;
const char *fillName(Fill f);

struct Condition {
  Fill fill;
  bool psramArena;
};

// The grids: GRIDS[i] x GRIDS[i] cells of 2 triangles. The throughput is
// measured with each, everything else with the MAIN one.
constexpr int GRID_COUNT = 3;
constexpr int GRIDS[GRID_COUNT] = {8, 16, 32};
constexpr int MAIN = 1;
constexpr int triangles(int grid) { return GRIDS[grid] * GRIDS[grid] * 2; }
constexpr int TRIANGLES = triangles(MAIN);
// Rows a core renders per call of render()
constexpr int STRIP_ROWS = 16;

struct Result {
  bool done;
  bool ok;  // the pictures were complete: no triangle or span was dropped and
            // every pixel was drawn once
  // Measured, microseconds; "the grid" is the MAIN one
  float buildUs;   // the grid: beginScene() .. beginRender(), one core
  float renderUs;  // the grid: render() of the screen, one core
  float wideUs;    // 2 triangles over the whole screen: render(), one core
  float narrowUs;  // 2 triangles over 1/8 of its width: the same
  float frameUs[GRID_COUNT];  // each grid: building, then render() on all
                              // cores; 0 when the arena is too small for it
  int spans, pixels;  // of the grid
  int widePixels, narrowPixels;
  uint32_t crc;       // of the picture

  // Derived
  float pixelUs() const { return (wideUs - narrowUs) / (float)(widePixels - narrowPixels); }
  // triangles/s, 0 when not measured
  float triangleThroughput(int grid) const {
    return frameUs[grid] > 0 ? (float)triangles(grid) / frameUs[grid] * 1e6f : 0.0f;
  }
  float fps() const { return 1e6f / frameUs[MAIN]; }
  float fillRate() const { return 1e6f / pixelUs(); }                         // pixels/s
  float setupRate() const { return (float)TRIANGLES / buildUs * 1e6f; }       // triangles/s
  float scanUs() const { return renderUs - pixelUs() * (float)pixels; }
  float scanRate() const { return (float)spans / scanUs() * 1e6f; }           // spans/s
  // One core and all of them, the whole frame
  float speedup() const { return (buildUs + renderUs) / frameUs[MAIN]; }
};

// False (with a message on the console) when there is no memory for it
bool init(int width, int height);

int conditionCount();
Condition condition(int i);

// Build the MAIN grid of a condition, for render() below
bool prepare(int i);
// The rows [y, y + rows) of the picture prepared
void render(const shapoco::gfx3d::Surface &dst, int x, int y, int rows);

// The measurement of the condition prepared, in steps that take a fraction
// of a second each; the picture is in place again after every step
constexpr int STEPS = 5 + GRID_COUNT;
void measure(int step, Result &r);

}  // namespace bench

#endif
