// The shaders of depth3d (see shading.hpp). Every pixel of the scene passes
// through one of the two span shaders, so this file is what a board puts in
// RAM.

#include "shading.hpp"

#include <cstdint>
#include <algorithm>

namespace depth3d {

Lighting lighting;

namespace {

// --- Value noise of the ground -----------------------------------------------

inline uint32_t hash2(int32_t x, int32_t z) {
  uint32_t h = (uint32_t)x * 0x8DA6B343u ^ (uint32_t)z * 0xD8163841u;
  h ^= h >> 13;
  h *= 0x5BD1E995u;
  return h ^ (h >> 15);
}
inline float corner(int32_t x, int32_t z) { return (float)(hash2(x, z) & 0xFFFF) * (1.0f / 65535.0f); }
inline int32_t floorInt(float v) {
  const int32_t i = (int32_t)v;
  return v < (float)i ? i - 1 : i;
}
// Smooth noise 0..1 with features of 1 unit
float noise(float x, float z) {
  const int32_t ix = floorInt(x), iz = floorInt(z);
  float fx = x - (float)ix, fz = z - (float)iz;
  fx = fx * fx * (3 - 2 * fx);
  fz = fz * fz * (3 - 2 * fz);
  const float a = corner(ix, iz), b = corner(ix + 1, iz);
  const float c = corner(ix, iz + 1), d = corner(ix + 1, iz + 1);
  const float top = a + (b - a) * fx, bottom = c + (d - c) * fx;
  return top + (bottom - top) * fz;
}

inline float clamp255(float v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
inline int32_t fix16(float v) { return (int32_t)(clamp255(v) * 65536.0f); }

// Draw the n pixels of `part` with the colors c0 at the first and c1 at one
// past the last (0..255 each)
inline void drawRamp(const g3::SpanShaderContext &ctx, g3::SpanArgs &part, const float c0[3], const float c1[3]) {
  const int n = part.n;
  const int32_t r0 = fix16(c0[0]), g0 = fix16(c0[1]), b0 = fix16(c0[2]);
  part.r = r0, part.g = g0, part.b = b0;
  part.dr = (fix16(c1[0]) - r0) / n;
  part.dg = (fix16(c1[1]) - g0) / n;
  part.db = (fix16(c1[2]) - b0) / n;
  ctx.drawStandard(part);
}

// --- Stones ------------------------------------------------------------------

// The color of the stone (vertex color) and the sun on its surface in u
void stoneVertex(const g3::VertexShaderContext &ctx, const g3::VertexIn &in, uint16_t, g3::VertexOut &out) {
  const vec3f n = ctx.viewNormal(in.normal);
  const float ndl = -g3::dot(n, ctx.parallelLightDir());
  out.color = {g2::colorR(in.color) * (1.0f / 255), g2::colorG(in.color) * (1.0f / 255),
               g2::colorB(in.color) * (1.0f / 255)};
  out.uv = {ndl > 0 ? ndl : 0.0f, 0.0f};
}

void stoneSpan(const g3::SpanShaderContext &ctx, g3::SpanArgs &a) {
  const Lighting &L = *(const Lighting *)a.user;
  // The light at pixel i of the current run (lit: 0..16 of the sun)
  auto colorAt = [&](int i, int lit, float out[3]) {
    const float k = 1.0f / 65536.0f;
    const float sun = (float)(a.u + a.du * i) * k * (float)lit * (1.0f / g3::DepthMapWalker::LIT_MAX);
    out[0] = (float)(a.r + a.dr * i) * k * (L.sky.x + L.sun.x * sun);
    out[1] = (float)(a.g + a.dg * i) * k * (L.sky.y + L.sun.y * sun);
    out[2] = (float)(a.b + a.db * i) * k * (L.sky.z + L.sun.z * sun);
  };
  float c0[3], c1[3];
  if (!L.map) {
    colorAt(0, g3::DepthMapWalker::LIT_MAX, c0);
    colorAt(a.n, g3::DepthMapWalker::LIT_MAX, c1);
    drawRamp(ctx, a, c0, c1);
    return;
  }
  g3::DepthMapWalker w(*L.map, a, L.bias, L.filter);
  int lit;
  while (int k = w.next(lit)) {
    g3::SpanArgs part = a.first(k);
    colorAt(0, lit, c0);
    colorAt(k, lit, c1);
    drawRamp(ctx, part, c0, c1);
    a.advance(k);
  }
}

// --- Ground ------------------------------------------------------------------

// Pixels between evaluations of the ground's color (linear in between)
constexpr int STEP = 16;
constexpr int POINTS_MAX = 128;  // screens up to 2032 pixels wide

void groundSpan(const g3::SpanShaderContext &ctx, g3::SpanArgs &a) {
  const Lighting &L = *(const Lighting *)a.user;
  const int n = a.n;
  if (n > (POINTS_MAX - 1) * STEP) {
    ctx.drawStandard(a);
    return;
  }
  // The color of the ground every STEP pixels and at the end
  float alb[POINTS_MAX][3];
  const float *m = L.screenToWorld;
  const float sy = (float)a.screenY + 0.5f;
  const int count = (n + STEP - 1) / STEP;
  for (int k = 0; k <= count; k++) {
    const int i = k < count ? k * STEP : n;
    const float sx = (float)(a.screenX + i) + 0.5f;
    const float z = (float)(a.z + a.dz * i) * (1.0f / 16777216.0f);
    const float w = m[3] * sx + m[7] * sy + m[11] * z + m[15];
    const float iw = w != 0 ? 1.0f / w : 0.0f;
    const float wx = (m[0] * sx + m[4] * sy + m[8] * z + m[12]) * iw;
    const float wz = (m[2] * sx + m[6] * sy + m[10] * z + m[14]) * iw;
    groundAlbedo(wx, wz, alb[k]);
  }
  auto albedoAt = [&](int i, float out[3]) {
    const int k = i / STEP;
    if (k >= count) {
      for (int c = 0; c < 3; c++) out[c] = alb[count][c];
      return;
    }
    const int len = (k + 1 < count ? STEP : n - k * STEP);
    const float f = (float)(i - k * STEP) / (float)len;
    for (int c = 0; c < 3; c++) out[c] = alb[k][c] + (alb[k + 1][c] - alb[k][c]) * f;
  };
  // Pieces of a run that stay within one step of the colors
  auto drawRun = [&](int i0, int len, int lit) {
    const float sun = L.sunUp * (float)lit * (1.0f / g3::DepthMapWalker::LIT_MAX);
    const float light[3] = {L.sky.x + L.sun.x * sun, L.sky.y + L.sun.y * sun, L.sky.z + L.sun.z * sun};
    int i = i0;
    const int end = i0 + len;
    while (i < end) {
      const int e = std::min(end, (i / STEP + 1) * STEP);
      float c0[3], c1[3];
      albedoAt(i, c0);
      albedoAt(e, c1);
      for (int c = 0; c < 3; c++) c0[c] *= light[c], c1[c] *= light[c];
      g3::SpanArgs part = a;
      part.advance(i);
      part.n = e - i;
      drawRamp(ctx, part, c0, c1);
      i = e;
    }
  };
  if (!L.map) {
    drawRun(0, n, g3::DepthMapWalker::LIT_MAX);
    return;
  }
  g3::DepthMapWalker walker(*L.map, a, L.bias, L.filter);
  int lit, at = 0;
  while (int k = walker.next(lit)) {
    drawRun(at, k, lit);
    at += k;
  }
}

}  // namespace

void groundAlbedo(float x, float z, float out[3]) {
  // Patches of a few meters over larger ones of tens of meters
  const float big = noise(x * (1.0f / 23.0f) + 17.3f, z * (1.0f / 23.0f) - 4.1f);
  const float mid = noise(x * (1.0f / 5.5f), z * (1.0f / 5.5f));
  const float t = big * 0.65f + mid * 0.35f;
  // dark heath, olive grass, dry straw
  static const float HEATH[3] = {62, 58, 50}, GRASS[3] = {86, 92, 58}, STRAW[3] = {124, 116, 82};
  const float a = t < 0.5f ? t * 2 : 1.0f;
  const float b = t < 0.5f ? 0.0f : (t - 0.5f) * 2;
  for (int c = 0; c < 3; c++) {
    out[c] = t < 0.5f ? HEATH[c] + (GRASS[c] - HEATH[c]) * a : GRASS[c] + (STRAW[c] - GRASS[c]) * b;
  }
}

const g3::Shader STONE_SHADER = {stoneVertex, stoneSpan, &lighting, g3::ShaderFlags::UV};
const g3::Shader GROUND_SHADER = {nullptr, groundSpan, &lighting, 0};

}  // namespace depth3d
