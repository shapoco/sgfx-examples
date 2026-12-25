#ifndef BENCH_HPP
#define BENCH_HPP

// The measurement (see ../README.md for what the figures mean)

#include <cstdint>

#include "shapoco/gfx3d/gfx3d.hpp"

namespace bench {

// What the triangles are filled with
enum class Fill : uint8_t { FLAT, GOURAUD, SHADER, TEX_SMALL, TEX_LARGE };
constexpr int FILL_COUNT = 5;
const char *fillName(Fill f);

struct Condition {
  Fill fill;
  bool psramArena;
};

// The grid: 16 x 16 cells of 2 triangles
constexpr int GRID = 16;
constexpr int TRIANGLES = GRID * GRID * 2;
// Rows a core renders per call of render()
constexpr int STRIP_ROWS = 16;

struct Result {
  bool done;
  bool ok;  // the picture was complete: no triangle or span was dropped and
            // every pixel was drawn once
  // Measured, microseconds
  float buildUs;   // the grid: beginScene() .. beginRender(), one core
  float renderUs;  // the grid: render() of the screen, one core
  float wideUs;    // 2 triangles over the whole screen: render(), one core
  float narrowUs;  // 2 triangles over 1/8 of its width: the same
  float frameUs;   // the grid: building, then render() on all cores
  int spans, pixels;  // of the grid
  int widePixels, narrowPixels;
  uint32_t crc;       // of the picture

  // Derived
  float pixelUs() const { return (wideUs - narrowUs) / (float)(widePixels - narrowPixels); }
  float triangleThroughput() const { return (float)TRIANGLES / frameUs * 1e6f; }  // triangles/s
  float fps() const { return 1e6f / frameUs; }
  float fillRate() const { return 1e6f / pixelUs(); }                         // pixels/s
  float setupRate() const { return (float)TRIANGLES / buildUs * 1e6f; }       // triangles/s
  float scanUs() const { return renderUs - pixelUs() * (float)pixels; }
  float scanRate() const { return (float)spans / scanUs() * 1e6f; }           // spans/s
  // One core and all of them, the whole frame
  float speedup() const { return (buildUs + renderUs) / frameUs; }
};

// False (with a message on the console) when there is no memory for it
bool init(int width, int height);

int conditionCount();
Condition condition(int i);

// Build the grid of a condition, for render() below
bool prepare(int i);
// The rows [y, y + rows) of the picture prepared
void render(const shapoco::gfx3d::Surface &dst, int x, int y, int rows);

// The measurement of the condition prepared, in steps that take a fraction
// of a second each; the picture is in place again after every step
constexpr int STEPS = 6;
void measure(int step, Result &r);

}  // namespace bench

#endif
