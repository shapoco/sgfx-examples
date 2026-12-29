#include "bench.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>

#include "app.hpp"
#include "port.hpp"
#include "shapoco/gfx3d/shader.hpp"

// Where the code of the span shader goes (config.hpp of a board): next to
// the renderer's
#ifndef BENCH_HOT
#define BENCH_HOT
#endif

namespace bench {

namespace g2 = shapoco::gfx2d;
namespace g3 = shapoco::gfx3d;

namespace {

constexpr int SMALL_SIZE = 64, LARGE_SIZE = 512;
// The picture of the shader and of the textures, a brick wall (in texels):
// bricks of 32 x 16 with 2 of mortar at their left and top, every other row
// shifted by half a brick. A brick has one of 16 colors by its number and
// every texel one of 4 shades (the grain). It repeats after 512 texels.
// ../tools/make_texture.py draws the same.
constexpr int BRICK_W_SHIFT = 5, BRICK_H_SHIFT = 4, MORTAR = 2;
constexpr int COLORS = 16, SHADES = 4;
constexpr uint16_t swapped(uint16_t v) { return (uint16_t)(v >> 8 | v << 8); }

// Timing: the median of BATCHES batches of BATCH_US or longer
constexpr int BATCHES = 5;
constexpr uint64_t BATCH_US = 40000;

constexpr int NARROW = 8;  // the narrow quad is 1 / NARROW of the screen
constexpr int BANDS = 4;   // of different colors, to see flat shading by
constexpr float DISTANCE = 4.0f, FOV_Y = 1.0f;

g3::Graphics3D g_gfx;
int g_w = 0, g_h = 0;
int g_cores = 1;
size_t g_arenaBytes[2] = {0, 0};
void *g_arena[2] = {nullptr, nullptr};  // in SRAM, in PSRAM
uint16_t *g_strip[2] = {nullptr, nullptr};
uint16_t *g_small = nullptr;
uint16_t g_shades[COLORS + 1][SHADES];  // of the bricks and of the mortar, in
                                        // SRAM: read for every pixel
g3::Texture g_texture[2];

// The meshes: rebuilt for a condition and for a grid, always in SRAM
int g_grid = MAIN;    // the grid they hold
int g_gridCount = 0;  // those before it have room in the meshes
g3::Vertex *g_gridVertices = nullptr;
uint16_t *g_gridIndices = nullptr;  // of one band: the others have the same
g3::Vertex g_quadVertices[4];
const uint16_t QUAD_INDICES[6] = {0, 1, 2, 2, 1, 3};
g3::VertexBuffer g_gridBuffer[BANDS], g_quadBuffer;
g3::Material g_material[BANDS];
Condition g_condition = {};

// ---------------------------------------------------------------------------
// Shaders

// The color of brick `column` of `row`
inline const uint16_t *brickShades(uint32_t row, uint32_t column) {
  return g_shades[((row * 16 + column) * 0x9E3779B1u) >> 28];
}
// The shade of texel (x, y), 0..511
inline uint32_t grain(uint32_t x, uint32_t y) {
  const uint32_t n = x + (y << 6);
  return (n * (n ^ 0x5A5Au)) >> 12 & (SHADES - 1);
}

// Pixels until a coordinate that moves by d per pixel leaves [0, size), at
// most n; `at` is in it now
inline int pixelsWithin(uint32_t at, uint32_t size, int32_t d, int n) {
  const uint32_t step = d < 0 ? 0u - (uint32_t)d : (uint32_t)d;
  const uint32_t room = d < 0 ? at : size - 1 - at;
  // (the multiplication is cheaper than the division, and enough for the last
  // brick of a span; a step is below 128 texels, a span below 512 pixels)
  if (step * (uint32_t)(n - 1) <= room) return n;
  return (int)(room / step) + 1;
}

// The wall computed from the texture coordinates. The span is cut where it
// enters another brick or the mortar, which is worked out once for each piece;
// the inner loop computes the grain of every pixel.
BENCH_HOT void brickSpan(const g3::SpanShaderContext &, g3::SpanArgs &a) {
  constexpr uint32_t ONE = 1u << 16;  // a texel
  constexpr int U_SHIFT = 16 + BRICK_W_SHIFT, V_SHIFT = 16 + BRICK_H_SHIFT;
  constexpr uint32_t U_MASK = (1u << U_SHIFT) - 1, V_MASK = (1u << V_SHIFT) - 1, GAP = MORTAR * ONE;
  uint16_t *p = (uint16_t *)a.row + a.x;
  uint32_t u = (uint32_t)a.u, v = (uint32_t)a.v;
  const int32_t du = a.du, dv = a.dv;
  for (int left = a.n; left > 0;) {
    const uint32_t row = v >> V_SHIFT;
    const uint32_t us = u + ((row & 1) << (U_SHIFT - 1));
    const uint32_t inU = us & U_MASK, inV = v & V_MASK;  // from the corner of the brick
    const uint16_t *shades = g_shades[COLORS];
    int n;
    if (inV < GAP) {
      n = pixelsWithin(inV, GAP, dv, left);
    } else {
      n = pixelsWithin(inV - GAP, V_MASK + 1 - GAP, dv, left);
      if (inU < GAP) {
        n = pixelsWithin(inU, GAP, du, n);
      } else {
        n = pixelsWithin(inU - GAP, U_MASK + 1 - GAP, du, n);
        shades = brickShades(row & 31, us >> U_SHIFT & 15);
      }
    }
    left -= n;
    do {
      *p++ = shades[grain(u >> 16 & 511, v >> 16 & 511)];
      u += (uint32_t)du;
      v += (uint32_t)dv;
    } while (--n);
  }
}
const g3::Shader BRICKS = {nullptr, brickSpan};

// A texel of the wall that repeats after `size` texels
uint16_t brickTexel(uint32_t x, uint32_t y, uint32_t size) {
  const uint32_t row = y >> BRICK_H_SHIFT;
  const uint32_t xs = x + ((row & 1) << (BRICK_W_SHIFT - 1));
  const bool mortar =
      (xs & ((1u << BRICK_W_SHIFT) - 1)) < MORTAR || (y & ((1u << BRICK_H_SHIFT) - 1)) < MORTAR;
  const uint32_t column = (xs >> BRICK_W_SHIFT) & ((size >> BRICK_W_SHIFT) - 1);
  return (mortar ? g_shades[COLORS] : brickShades(row, column))[grain(x, y)];
}

void makeShades() {
  for (int i = 0; i <= COLORS; i++) {
    int r = 128 + (i * 7 % 16) * 7, g = 56 + (i * 5 % 16) * 4, b = 44 + (i * 3 % 16) * 3;
    if (i == COLORS) r = 196, g = 188, b = 172;
    for (int k = 0; k < SHADES; k++) {
      const int m = 13 + k;
      g_shades[i][k] = swapped(g2::makeRgb565((r * m / 16) >> 3, (g * m / 16) >> 2, (b * m / 16) >> 3));
    }
  }
}

// Not timed: counts what the renderer hands out
int g_spans = 0, g_pixels = 0;
void countSpan(const g3::SpanShaderContext &, g3::SpanArgs &a) {
  g_spans++;
  g_pixels += a.n;
}
const g3::Shader COUNTER = {nullptr, countSpan};

// ---------------------------------------------------------------------------
// Scenes

// The vertex at (fx, fy), 0..1 from the top left of the screen. The texture is
// turned by 45 degrees, one texel per pixel.
g3::Vertex vertexAt(float fx, float fy, float textureSize) {
  const float halfH = DISTANCE * std::tan(FOV_Y * 0.5f), halfW = halfH * (float)g_w / (float)g_h;
  const float px = fx * (float)g_w, py = fy * (float)g_h;
  constexpr float C = 0.70710678f;
  g3::Vertex v = {};
  v.position = {(fx * 2 - 1) * halfW, (1 - fy * 2) * halfH, -DISTANCE};
  v.normal = {0, 0, 1};
  v.uv = {(px + py) * C / textureSize, (py - px) * C / textureSize};
  v.color = g2::makeColor((int)(fx * 255), (int)(fy * 255), (int)((1 - fx) * 255));
  return v;
}

void setMaterials(Fill fill, const g3::Shader *shader) {
  static const g3::colorf COLORS[BANDS] = {{0.9f, 0.3f, 0.3f, 1}, {0.3f, 0.8f, 0.3f, 1}, {0.3f, 0.4f, 0.9f, 1}, {0.9f, 0.8f, 0.3f, 1}};
  for (int i = 0; i < BANDS; i++) {
    g3::Material &m = g_material[i];
    m = {};
    m.blendMode = g2::BlendMode::NONE;
    m.diffuse = {1, 1, 1, 1};
    m.shader = shader;
    switch (fill) {
      case Fill::FLAT: m.diffuse = COLORS[i]; break;
      case Fill::GOURAUD: m.flags = g3::MaterialFlags::VERTEX_COLOR; break;
      // The shader reads no texture; with the large one it is handed the same
      // texture coordinates as the rasterizer
      case Fill::SHADER:
        if (!shader) m.shader = &BRICKS;
        [[fallthrough]];
      case Fill::TEX_SMALL:
      case Fill::TEX_LARGE:
        m.flags = g3::MaterialFlags::TEXTURE;
        m.texture = &g_texture[fill != Fill::TEX_SMALL];
        break;
    }
    m.ambient = m.diffuse;
  }
}

void beginScene() {
  g_gfx.beginScene();
  g_gfx.loadIdentity();
  g_gfx.setPerspectiveProjection(FOV_Y, (float)g_w / (float)g_h, 1.0f, 10.0f);
}

enum class Record : uint8_t { FLAT, SMOOTH, TEXTURED };
constexpr int RECORD_COUNT = 3;
Record recordOf(Fill f) {
  return f == Fill::FLAT ? Record::FLAT : f == Fill::GOURAUD ? Record::SMOOTH : Record::TEXTURED;
}
size_t g_recordBytes[RECORD_COUNT];  // of a triangle with its list entries

// The arena a grid takes: the triangles, the state of the renderer (about
// 6 KB), the span pools and the rows
int spanCapacity(int grid) { return std::max(64, GRIDS[grid] * 3); }  // (a row has 2 per cell)
size_t arenaBytes(int grid, Record record) {
  return triangles(grid) * g_recordBytes[(int)record] + 6656 +
         (size_t)g_cores * ((size_t)spanCapacity(grid) * sizeof(void *) * 6 + (size_t)g_h * 8);
}
bool gridFits(int grid) {
  return grid < g_gridCount && arenaBytes(grid, recordOf(g_condition.fill)) <= g_arenaBytes[g_condition.psramArena];
}

// The renderer and the meshes for a grid
bool setGrid(int grid) {
  g_grid = grid;
  g3::Config cfg = g3::defaultConfig((int16_t)g_w, (int16_t)g_h, g_arena[g_condition.psramArena],
                                     g_arenaBytes[g_condition.psramArena]);
  cfg.spanCapacity = spanCapacity(grid);
  cfg.renderContexts = g_cores;
  g_gfx.init(cfg);
  if (!g_gfx.isInitialized()) return false;
  // The grid leaves no gaps, and beside the narrow quad nothing may be spent
  g_gfx.disableClear();
  g_gfx.disableParallelLight();
  g_gfx.disableEnvironmentLight();

  const int cells = GRIDS[grid], stride = cells + 1;
  const float size = g_condition.fill == Fill::TEX_SMALL ? SMALL_SIZE : LARGE_SIZE;
  for (int k = 0; k < stride * stride; k++) {
    g_gridVertices[k] = vertexAt((float)(k % stride) / cells, (float)(k / stride) / cells, size);
  }
  const int bandRows = cells / BANDS;
  for (int i = 0; i < BANDS; i++) {
    g_gridBuffer[i] = {(uint16_t)((bandRows + 1) * stride), g_gridVertices + i * bandRows * stride};
  }
  uint16_t *p = g_gridIndices;
  for (int y = 0; y < bandRows; y++) {
    for (int x = 0; x < cells; x++) {
      const uint16_t a = (uint16_t)(y * stride + x), b = a + 1, c = a + stride, d = c + 1;
      for (uint16_t i : {a, c, b, b, c, d}) *p++ = i;
    }
  }
  return true;
}

void buildGrid() {
  beginScene();
  const int perBand = triangles(g_grid) * 3 / BANDS;
  for (int i = 0; i < BANDS; i++) {
    g_gfx.putPrimitive({g3::PrimitiveType::TRIANGLES, 0, (uint16_t)perBand, &g_gridBuffer[i], g_gridIndices,
                        &g_material[i]});
  }
  g_gfx.endScene();
  g_gfx.beginRender();
}

// Two triangles as high as the screen, over a part of its width
void buildQuad(float width) {
  const float size = g_condition.fill == Fill::TEX_SMALL ? SMALL_SIZE : LARGE_SIZE;
  for (int i = 0; i < 4; i++) g_quadVertices[i] = vertexAt((i & 2) ? width : 0.0f, (i & 1) ? 1.0f : 0.0f, size);
  g_quadBuffer = {4, g_quadVertices};
  beginScene();
  g_gfx.putPrimitive({g3::PrimitiveType::TRIANGLES, 0, 6, &g_quadBuffer, QUAD_INDICES, &g_material[0]});
  g_gfx.endScene();
  g_gfx.beginRender();
}

g3::Surface stripSurface(int core, int w, int rows) {
  return g2::makeSurface(g2::PixelFormat::RGB565_SWAPPED, w, rows, g_strip[core]);
}

// The screen on this core
void renderScreen() {
  const g3::Surface s = stripSurface(0, g_w, STRIP_ROWS);
  for (int y = 0; y < g_h; y += STRIP_ROWS) {
    g_gfx.render(0, 0, (int16_t)y, (int16_t)g_w, (int16_t)std::min(STRIP_ROWS, g_h - y), s);
  }
}

std::atomic<int> g_nextRow{0};
void renderShare(int core) {
  const g3::Surface s = stripSurface(core, g_w, STRIP_ROWS);
  for (int y; (y = g_nextRow.fetch_add(STRIP_ROWS)) < g_h;) {
    g_gfx.render(core, 0, (int16_t)y, (int16_t)g_w, (int16_t)std::min(STRIP_ROWS, g_h - y), s);
  }
}

// ---------------------------------------------------------------------------

template <typename F>
float timeUs(F f) {
  f();  // the caches as in a running application
  float t[BATCHES];
  for (float &b : t) {
    const uint64_t t0 = port::nowUs();
    uint64_t t1;
    int n = 0;
    do {
      f();
      n++;
      t1 = port::nowUs();
    } while (t1 - t0 < BATCH_US);
    b = (float)(t1 - t0) / (float)n;
  }
  std::sort(t, t + BATCHES);
  return t[BATCHES / 2];
}

uint32_t crcAdd(uint32_t crc, const uint8_t *p, size_t n) {
  for (; n; n--) {
    crc ^= *p++;
    for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0u);
  }
  return crc;
}

// The scene at hand, built by `build`: its spans and pixels, and whether it
// was complete
template <typename F>
bool count(F build, int w, int &spans, int &pixels) {
  setMaterials(g_condition.fill, &COUNTER);
  build();
  g_spans = g_pixels = 0;
  renderScreen();
  g_gfx.endRender();
  spans = g_spans;
  pixels = g_pixels;
  setMaterials(g_condition.fill, nullptr);
  const g3::Stats st = g_gfx.getStats();
  if (st.triDropped || st.spanDropped || st.badIndices || st.shadersDropped || pixels != w * g_h) {
    std::printf("bench: incomplete picture: %d of %d pixels, dropped %d triangles, %d spans\n", pixels, w * g_h,
                st.triDropped, st.spanDropped);
    return false;
  }
  return true;
}

bool failed(const char *what, size_t bytes) {
  std::printf("bench: no %s (%u bytes)\n", what, (unsigned)bytes);
  return false;
}

}  // namespace

const char *fillName(Fill f) {
  static const char *const NAMES[FILL_COUNT] = {"Flat", "Gouraud", "Texture S", "Texture L", "Span shader"};
  return NAMES[(int)f];
}

bool init(int width, int height) {
  g_w = width;
  g_h = height;
  g_cores = std::min(port::cores(), 2);

  // The meshes and the arena in SRAM, before the smaller blocks. The finest
  // grid does not fit into every board: the largest arena that does, but
  // always one for the MAIN grid with the largest records.
  for (int i = 0; i < RECORD_COUNT; i++) {
    // (before init() primitiveBytes() counts the list of one core)
    g_recordBytes[i] = g_gfx.primitiveBytes(true, i == (int)Record::SMOOTH, i == (int)Record::TEXTURED) +
                       2 * (size_t)(g_cores - 1);
  }
  struct Try {
    int meshes, arena;
    Record record;
  };
  constexpr int FINE = GRID_COUNT - 1;
  static const Try TRIES[] = {{FINE, FINE, Record::TEXTURED},
                              {FINE, FINE, Record::SMOOTH},
                              {FINE, FINE, Record::FLAT},
                              {FINE, MAIN, Record::TEXTURED},
                              {MAIN, MAIN, Record::TEXTURED}};
  for (const Try &t : TRIES) {
    if (t.meshes == FINE && t.arena == MAIN && !port::hasPsram()) continue;  // nothing to use the fine mesh with
    const size_t bytes = std::max(arenaBytes(t.arena, t.record), arenaBytes(MAIN, Record::TEXTURED));
    const size_t cells = GRIDS[t.meshes];
    g_arena[0] = port::sramArena(bytes);
    g_gridVertices = (g3::Vertex *)port::allocSram((cells + 1) * (cells + 1) * sizeof(g3::Vertex));
    g_gridIndices = (uint16_t *)port::allocSram(cells * cells * 6 / BANDS * sizeof(uint16_t));
    if (g_arena[0] && g_gridVertices && g_gridIndices) {
      g_arenaBytes[0] = bytes;
      g_gridCount = t.meshes + 1;
      break;
    }
    port::freeSram(g_gridIndices);
    port::freeSram(g_gridVertices);
    port::freeSram(g_arena[0]);
  }
  if (!g_gridCount) return failed("SRAM for the arena and the meshes", arenaBytes(MAIN, Record::TEXTURED));
  if (port::hasPsram()) {
    g_arenaBytes[1] = arenaBytes(FINE, Record::TEXTURED);
    g_arena[1] = port::allocPsram(g_arenaBytes[1]);
    if (!g_arena[1]) return failed("PSRAM for the arena", g_arenaBytes[1]);
  }

  const size_t stripBytes = (size_t)width * STRIP_ROWS * 2;
  for (int i = 0; i < g_cores; i++) {
    if (!(g_strip[i] = (uint16_t *)port::allocSram(stripBytes))) return failed("SRAM for a strip", stripBytes);
  }

  makeShades();
  constexpr size_t SMALL_BYTES = SMALL_SIZE * SMALL_SIZE * 2;
  if (!(g_small = (uint16_t *)port::allocSram(SMALL_BYTES))) return failed("SRAM for the texture", SMALL_BYTES);
  for (int i = 0; i < SMALL_SIZE * SMALL_SIZE; i++) {
    g_small[i] = brickTexel(i % SMALL_SIZE, i / SMALL_SIZE, SMALL_SIZE);
  }
  const uint16_t *large = port::flashTexture();
  if (!large) return failed("texture in flash", LARGE_SIZE * LARGE_SIZE * 2);
  g_texture[0] = g2::makeTexture(g2::PixelFormat::RGB565_SWAPPED, SMALL_SIZE, SMALL_SIZE, g_small);
  g_texture[1] = g2::makeTexture(g2::PixelFormat::RGB565_SWAPPED, LARGE_SIZE, LARGE_SIZE, large);

  std::printf("bench: arena in SRAM %u bytes: %p, in PSRAM %u: %p, strips %p %p, textures %p %p\n",
              (unsigned)g_arenaBytes[0], g_arena[0], (unsigned)g_arenaBytes[1], g_arena[1], (void *)g_strip[0],
              (void *)g_strip[1], (void *)g_small, (const void *)large);
  return true;
}

int conditionCount() { return FILL_COUNT * (g_arena[1] ? 2 : 1); }

Condition condition(int i) { return {(Fill)(i % FILL_COUNT), i >= FILL_COUNT}; }

bool prepare(int i) {
  g_condition = condition(i);
  if (!setGrid(MAIN)) return false;
  setMaterials(g_condition.fill, nullptr);
  buildGrid();
  return true;
}

void render(const g3::Surface &dst, int x, int y, int rows) {
  if (g_gfx.isInitialized()) g_gfx.render((int16_t)x, (int16_t)y, dst.width, (int16_t)rows, dst);
}

void measure(int step, Result &r) {
  switch (step) {
    case 0: {
      r = {};
      int spans;
      r.ok = count(buildGrid, g_w, r.spans, r.pixels);
      r.ok &= count([] { buildQuad(1.0f); }, g_w, spans, r.widePixels);
      r.ok &= count([] { buildQuad(1.0f / NARROW); }, g_w / NARROW, spans, r.narrowPixels);
      buildGrid();
      const g3::Surface s = stripSurface(0, g_w, STRIP_ROWS);
      uint32_t crc = ~0u;
      for (int y = 0; y < g_h; y += STRIP_ROWS) {
        const int rows = std::min(STRIP_ROWS, g_h - y);
        g_gfx.render(0, (int16_t)y, (int16_t)g_w, (int16_t)rows, s);
        crc = crcAdd(crc, (const uint8_t *)g_strip[0], (size_t)g_w * rows * 2);
      }
      r.crc = ~crc;
      break;
    }
    case 1: r.buildUs = timeUs(buildGrid); break;
    case 2: r.renderUs = timeUs(renderScreen); break;
    // (both quads have the same rows and spans, and render() the same region:
    // the difference is the pixels alone)
    case 3:
      buildQuad(1.0f);
      r.wideUs = timeUs(renderScreen);
      break;
    case 4:
      buildQuad(1.0f / NARROW);
      r.narrowUs = timeUs(renderScreen);
      break;
    default: {
      const int grid = step - 5;
      if (gridFits(grid)) {
        int spans, pixels;
        r.ok &= setGrid(grid) && count(buildGrid, g_w, spans, pixels);
        r.frameUs[grid] = timeUs([] {
          buildGrid();
          g_nextRow.store(0);
          port::onAllCores(renderShare);
        });
      }
      r.done = step == STEPS - 1;
      if (g_grid != MAIN) setGrid(MAIN);
      break;
    }
  }
  buildGrid();
}

}  // namespace bench
