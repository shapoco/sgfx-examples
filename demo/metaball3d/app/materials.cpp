#include "materials.hpp"

#include <algorithm>

#include "shapoco/gfx2d/noise.hpp"

namespace metaball3d {

// ---------------------------------------------------------------------------
// Noise (that of shader3d)

bool Field::init(Pool &pool) {
  v_ = pool.take<int8_t>(N * N * N);
  if (!v_) return false;
  g2::Rng rng(20261214);
  for (int i = 0; i < N * N * N; i++) v_[i] = (int8_t)(rng.below(255) - 127);
  return true;
}

// Random values at the integer points, blended by 3 f^2 - 2 f^3 along each
// axis, so that the slope has no steps either. In integers, which is the
// faster way on a small core.
float Field::at(const vec3f &p, vec3f &slope) const {
  // Coordinates in 20.12; the bias keeps them positive (floor() would be a call)
  constexpr float BIAS = 1024;
  const int xi = (int)((p.x + BIAS) * 4096), yi = (int)((p.y + BIAS) * 4096), zi = (int)((p.z + BIAS) * 4096);
  const int fx = xi & 4095, fy = yi & 4095, fz = zi & 4095;
  auto ease = [](int f) { return ((f * f >> 12) * (3 * 4096 - 2 * f)) >> 12; };
  const int sx = ease(fx), sy = ease(fy), sz = ease(fz);
  constexpr int M = N - 1;
  const int x0 = (xi >> 12) & M, x1 = (x0 + 1) & M;
  const int y0 = ((yi >> 12) & M) * N, y1 = (y0 + N) & (M * N);
  const int z0 = ((zi >> 12) & M) * N * N, z1 = (z0 + N * N) & (M * N * N);
  const int8_t *near = v_ + z0, *far = v_ + z1;
  // Along x, then y, then z; values in 8.8
  const int a = near[y0 + x0], b = near[y0 + x1] - a, c = near[y1 + x0], d = near[y1 + x1] - c;
  const int e = far[y0 + x0], f = far[y0 + x1] - e, g = far[y1 + x0], h = far[y1 + x1] - g;
  const int ab = a * 256 + (b * sx >> 4), cd = c * 256 + (d * sx >> 4);
  const int ef = e * 256 + (f * sx >> 4), gh = g * 256 + (h * sx >> 4);
  const int dy0 = cd - ab, dy1 = gh - ef;
  const int front = ab + (dy0 * sy >> 12), back = ef + (dy1 * sy >> 12);
  const int dx0 = b * 256 + ((d - b) * sy >> 4), dx1 = f * 256 + ((h - f) * sy >> 4);
  const int dx = dx0 + ((dx1 - dx0) * sz >> 12), dy = dy0 + ((dy1 - dy0) * sz >> 12), dz = back - front;
  constexpr float UNIT = 1.0f / (127 * 256), SLOPE = 6 * UNIT / 4096;
  slope.x = (float)dx * (float)(fx * (4096 - fx) >> 12) * SLOPE;
  slope.y = (float)dy * (float)(fy * (4096 - fy) >> 12) * SLOPE;
  slope.z = (float)dz * (float)(fz * (4096 - fz) >> 12) * SLOPE;
  return (float)(front + (dz * sz >> 12)) * UNIT;
}

namespace {

// ---------------------------------------------------------------------------
// Vertex shaders

// The normal goes where the color would, 128 + 127 n
void passNormal(const g3::VertexShaderContext &, const g3::VertexIn &in, uint16_t, g3::VertexOut &out) {
  using g3::scalar;
  constexpr scalar SCALE = scalar(127.0f / 255), ZERO = scalar(128.0f / 255);
  out.color = {in.normal.x * SCALE + ZERO, in.normal.y * SCALE + ZERO, in.normal.z * SCALE + ZERO};
}

// Positions within the balls, -LOCAL_MAX..LOCAL_MAX, as colors
constexpr float LOCAL_MAX = 1.6f;

// The position within the balls goes where the color would, x and y of the
// normal where the texture coordinates would (what is seen faces the viewer,
// so its z is known)
void passLocal(const g3::VertexShaderContext &ctx, const g3::VertexIn &in, uint16_t, g3::VertexOut &out) {
  const Uniforms &u = *(const Uniforms *)ctx.user;
  const vec3f p = {(float)in.position.x, (float)in.position.y, (float)in.position.z};
  vec3f sum = {0, 0, 0};
  float weights = 0;
  for (int i = 0; i < u.ballCount; i++) {
    const g3::Metaball &b = u.balls[i];
    if (b.radius <= 0 || b.strength <= 0) continue;
    const vec3f d = p - b.center;
    const float r = b.radius * u.reach, t = 1 - dot(d, d) * inverse(r * r);
    if (t <= 0) continue;
    const float w = b.strength * t * t;
    sum = sum + d * w;
    weights += w;
  }
  const vec3f at = weights > 0 ? sum * (inverse(weights) * (0.5f / LOCAL_MAX)) : sum;
  out.color = {g3::toScalar(at.x + 0.5f), g3::toScalar(at.y + 0.5f), g3::toScalar(at.z + 0.5f)};
  out.uv = {in.normal.x, in.normal.y};
}

// ---------------------------------------------------------------------------
// From the span to its pixels

struct Pixel {
  int x, y;   // in the 3D picture
  vec3f p;    // the point: in space, or within the balls (passLocal())
  vec3f n;    // its normal, unit length or nearly so
  vec3f eye;  // the way the line of sight runs, the same
};

// A color, 0..1 per channel and beyond
using Rgb = vec3f;
constexpr Rgb WHITE = {1, 1, 1};

// The height of the 3D picture from which eachPixel() shades every other pixel
constexpr int SPARSE_FROM_HEIGHT = 400;

// To 16 bits, with an ordered dither against bands
inline uint16_t toRgb565(const Rgb &c, int x, int y) {
  static constexpr uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  const int d = BAYER[(y & 3) * 4 + (x & 3)];
  auto quantize = [d](float v, int max) {
    // (16ths of a step)
    const int q = ((int)(v * (max * 16)) + d) >> 4;
    return q < 0 ? 0 : (q > max ? max : q);
  };
  return (uint16_t)(quantize(c.x, 31) << 11 | quantize(c.y, 63) << 5 | quantize(c.z, 31));
}

// Call `shade(pixel, slow, color)` for the pixels of the span and write the
// colors. The point, the normal and the line of sight are exact every RUN
// pixels and linear in between, and so are the N values of `slow`, which
// `prepare(pixel, slow)` computes there: the place for noise that is large on
// the screen. In a large picture (Uniforms::sparse) only every other pixel is
// shaded. LOCAL: the attributes are those of passLocal().
template <int N, bool LOCAL, class P, class F>
inline void eachPixel(const g3::SpanArgs &a, const Uniforms &u, P prepare, F shade) {
  constexpr int RUN = N > 0 ? 4 : 8, SLOTS = N > 0 ? N : 1;
  static constexpr float INVERSE[9] = {0, 1, 1.0f / 2, 1.0f / 3, 1.0f / 4, 1.0f / 5, 1.0f / 6, 1.0f / 7, 1.0f / 8};
  const float vy = (u.centerY - (a.screenY + 0.5f)) * u.invFocal;
  auto knot = [&](int i, Pixel &o, float *slow) {
    const float vx = (a.screenX + i + 0.5f - u.centerX) * u.invFocal;
    const vec3f sight = {vx, vy, -1};
    o.eye = unit(sight);
    const float r = (float)g3::SpanArgs::step(a.r, a.dr, i), g = (float)g3::SpanArgs::step(a.g, a.dg, i),
                b = (float)g3::SpanArgs::step(a.b, a.db, i);
    if (LOCAL) {
      constexpr float UNIT = 2 * LOCAL_MAX / (255 * 65536.0f);
      o.p = {r * UNIT - LOCAL_MAX, g * UNIT - LOCAL_MAX, b * UNIT - LOCAL_MAX};
      const float x = (float)g3::SpanArgs::step(a.u, a.du, i) * (1.0f / 65536),
                  y = (float)g3::SpanArgs::step(a.v, a.dv, i) * (1.0f / 65536);
      o.n = unit(vec3f{x, y, squareRoot(larger(0.0025f, 1 - x * x - y * y))});
    } else {
      const float depth = inverse(u.invDepth0 - (float)g3::SpanArgs::step(a.z, a.dz, i) * u.invDepthZ);
      o.p = sight * depth + vec3f{0, 0, u.eye};
      constexpr float UNIT = 1.0f / (127 * 65536.0f), ZERO = 128.0f / 127;
      o.n = unit(vec3f{r * UNIT - ZERO, g * UNIT - ZERO, b * UNIT - ZERO});
    }
    if (N > 0) prepare((const Pixel &)o, slow);
  };
  uint16_t *out = (uint16_t *)a.row + a.x;
  const bool swapped = a.format == g3::PixelFormat::RGB565_SWAPPED;
  Pixel q, end;
  float slow[SLOTS] = {}, slowEnd[SLOTS] = {}, slowStep[SLOTS] = {};
  knot(0, q, slow);
  q.x = a.screenX, q.y = a.screenY;
  if (u.sparse) {
    // Colors at the even pixels of a run and at the first of the next one
    // (which that run takes over), the odd ones the mean of their neighbors
    Rgb cs[RUN / 2 + 1];
    shade((const Pixel &)q, (const float *)slow, cs[0]);
    for (int i = 0; i < a.n; i += RUN) {
      const int n = std::min(RUN, a.n - i);
      knot(i + n, end, slowEnd);
      const float k = INVERSE[n];
      const vec3f dp = (end.p - q.p) * k, dn = (end.n - q.n) * k, de = (end.eye - q.eye) * k;
      for (int m = 0; m < N; m++) slowStep[m] = (slowEnd[m] - slow[m]) * k;
      for (int j = 2; j < n; j += 2) {
        const float t = (float)j;
        Pixel r;
        r.x = q.x + j, r.y = q.y;
        r.p = q.p + dp * t, r.n = q.n + dn * t, r.eye = q.eye + de * t;
        float s[SLOTS];
        for (int m = 0; m < N; m++) s[m] = slow[m] + slowStep[m] * t;
        shade((const Pixel &)r, (const float *)s, cs[j / 2]);
      }
      const int last = (n + 1) / 2;
      end.x = q.x + n, end.y = q.y;
      shade((const Pixel &)end, (const float *)slowEnd, cs[last]);
      for (int j = 0; j < n; j++, out++) {
        const int l = j / 2, r = (j & 1) == 0 ? l : (j + 1 < n ? l + 1 : last);
        const uint16_t v = toRgb565((cs[l] + cs[r]) * 0.5f, q.x + j, q.y);
        *out = swapped ? g2::bswap16(v) : v;
      }
      q = end;
      for (int m = 0; m < N; m++) slow[m] = slowEnd[m];
      cs[0] = cs[last];
    }
    return;
  }
  for (int i = 0; i < a.n; i += RUN) {
    const int n = std::min(RUN, a.n - i);
    knot(i + n, end, slowEnd);
    const float k = INVERSE[n];
    const vec3f dp = (end.p - q.p) * k, dn = (end.n - q.n) * k, de = (end.eye - q.eye) * k;
    for (int m = 0; m < N; m++) slowStep[m] = (slowEnd[m] - slow[m]) * k;
    for (int j = 0; j < n; j++) {
      Rgb c;
      shade((const Pixel &)q, (const float *)slow, c);
      const uint16_t v = toRgb565(c, q.x, q.y);
      *out++ = swapped ? g2::bswap16(v) : v;
      q.x++;
      q.p = q.p + dp, q.n = q.n + dn, q.eye = q.eye + de;
      for (int m = 0; m < N; m++) slow[m] += slowStep[m];
    }
    q.p = end.p, q.n = end.n, q.eye = end.eye;
    for (int m = 0; m < N; m++) slow[m] = slowEnd[m];
  }
}

const Uniforms &uniformsOf(const g3::SpanArgs &a) { return *(const Uniforms *)a.user; }

// ---------------------------------------------------------------------------
// Light

// The parallel light on a surface, 0..1
inline float diffuse(const Uniforms &u, const vec3f &n) { return larger(0.0f, dot(n, u.light)); }
// With what comes from all around, a little more from above
inline float lit(const Uniforms &u, const vec3f &n) { return 0.27f + 0.07f * n.y + 0.78f * diffuse(u, n); }
// x^(2^LOG2)
template <int LOG2>
inline float power(float x) {
  for (int i = 0; i < LOG2; i++) x *= x;
  return x;
}
// The highlight: how near the mirrored line of sight comes to the light
template <int LOG2>
inline float highlight(const Uniforms &u, const vec3f &mirrored) {
  return power<LOG2>(larger(0.0f, dot(mirrored, u.light)));
}
// The share of light a smooth surface mirrors (Schlick); c = cosine of the
// angle of incidence
inline float fresnel(float c, float atFront) {
  const float x = 1.0f - clamp01(c);
  return atFront + (1.0f - atFront) * x * x * x * x * x;
}
// The normal n tilted against the slope of a relief
inline vec3f bumped(const vec3f &n, const vec3f &slope, float depth) {
  return unit(n - (slope - n * dot(n, slope)) * depth);
}
// The cosine of `turns` (>= -64) by table
inline float cosineOf(const Uniforms &u, float turns) { return u.cosine[(int)((turns + 64) * 256) & 255]; }

// ---------------------------------------------------------------------------
// Mercury: a mirror in a studio, a bright ceiling with two lamps, a dark
// floor and a sharp horizon

Rgb studioTowards(const vec3f &view) {
  if (view.y < 0) {
    // Dark at the far end, with the glow of the lamps on it nearby
    const float near = clamp01(view.y * -1.5f), x = std::fabs(view.x + 0.1f);
    const float glow = larger(0.0f, 1 - x * 1.6f);
    return lerp(Rgb{0.13f, 0.14f, 0.17f}, Rgb{0.62f, 0.62f, 0.64f}, near * (0.45f + 0.75f * glow * glow));
  }
  const Rgb wall = lerp(Rgb{0.88f, 0.91f, 0.95f}, Rgb{0.26f, 0.31f, 0.41f}, squareRoot(clamp01(view.y * 1.1f)));
  // The lamps are long boxes on both sides
  const float x = std::fabs(view.x), edge = 0.10f - std::fabs(x - 0.52f);
  const float lamp = clamp01(edge * 22) * clamp01((view.y - 0.22f) * 14) * clamp01((0.88f - view.y) * 14);
  return lerp(wall, {1.2f, 1.2f, 1.18f}, lamp);
}

void mercury(const g3::SpanShaderContext &, g3::SpanArgs &a) {
  const Uniforms &u = uniformsOf(a);
  eachPixel<0, false>(
      a, u, [](const Pixel &, float *) {},
      [&u](const Pixel &q, const float *, Rgb &c) {
        const vec3f mirrored = g3::reflect(q.eye, q.n);
        // (the studio is not infinitely large: what is mirrored changes with
        // the place)
        const vec3f way = unit(mirrored + q.p * 0.30f);
        c = studioTowards(way) * (0.86f + 0.14f * diffuse(u, q.n));
        c = c + WHITE * (highlight<6>(u, mirrored) * 1.1f);
      });
}

// ---------------------------------------------------------------------------
// Water: the backdrop shows where the bent line of sight meets it, through
// ripples that are only in the normal, and the sky is mirrored at the edges

struct Wave {
  vec3f k;      // turns per unit of length
  float speed;  // turns per second
  float slope;
};
constexpr Wave WAVES[] = {
    {{0.83f, -0.79f, 0.27f}, 0.33f, 0.085f},
    {{-0.60f, -1.34f, 0.46f}, 0.45f, 0.075f},
    {{1.71f, 0.63f, -0.79f}, 0.58f, 0.055f},
    {{-1.32f, 1.72f, 1.06f}, 0.70f, 0.045f},
};

Rgb skyTowards(const vec3f &view) {
  constexpr Rgb HORIZON = {0.78f, 0.89f, 0.95f};
  if (view.y < 0) return lerp(HORIZON, Rgb{0.04f, 0.20f, 0.28f}, squareRoot(clamp01(view.y * -1.3f)));
  return lerp(HORIZON, Rgb{0.16f, 0.40f, 0.78f}, squareRoot(view.y));
}

void water(const g3::SpanShaderContext &, g3::SpanArgs &a) {
  const Uniforms &u = uniformsOf(a);
  eachPixel<4, false>(
      a, u,
      [&u](const Pixel &q, float *slow) {
        vec3f slope = {0, 0, 0};
        const float bend = 0.40f * u.field->at(q.p * 1.4f + vec3f{0, u.time * -0.12f, u.time * 0.09f});
        for (const Wave &w : WAVES) slope = slope + w.k * (cosineOf(u, dot(w.k, q.p) + w.speed * u.time + bend) * w.slope);
        slow[0] = slope.x, slow[1] = slope.y, slow[2] = slope.z;
        // The net of light the ripples focus, drifting
        const vec3f at = q.p * 2.6f + q.eye * 0.5f + vec3f{bend, u.time * 0.22f, bend};
        slow[3] = power<2>(1 - std::fabs(u.field->at(at))) * (1 - 0.7f * std::fabs(u.field->at(at * 1.9f)));
      },
      [&u](const Pixel &q, const float *slow, Rgb &c) {
        const vec3f slope = {slow[0], slow[1], slow[2]};
        const vec3f n = bumped(q.n, slope, 0.55f);
        const float front = larger(0.02f, -dot(q.eye, n));
        const vec3f mirrored = g3::reflect(q.eye, n);
        // Snell's law, for the normal with calmer ripples: the squares behind
        // are to be recognized
        const vec3f calm = bumped(q.n, slope, 0.25f);
        const float in = larger(0.02f, -dot(q.eye, calm));
        constexpr float ETA = 1 / 1.33f;
        const vec3f bent = q.eye * ETA + calm * (ETA * in - squareRoot(1 - ETA * ETA * (1 - in * in)));
        const vec3f shift = bent * inverse(larger(0.2f, dot(bent, q.eye))) - q.eye;
        const float k = u.focal * 0.14f;
        const float light = u.backdrop.softAt(q.x + u.originX + 0.5f + shift.x * k,
                                              q.y + u.originY + 0.5f - shift.y * k, 0.12f);
        const float l = 0.70f + 0.36f * diffuse(u, n);
        c = Rgb{0.60f, 0.90f, 1.0f} * ((0.32f + 0.58f * light) * l + 0.18f * slow[3] * l);
        c = lerp(c, skyTowards(mirrored), fresnel(front, 0.05f));
        c = c + WHITE * (highlight<7>(u, mirrored) * 1.5f + highlight<3>(u, mirrored) * 0.12f);
      });
}

// ---------------------------------------------------------------------------
// Soap bubble: hardly there from the front, a rim of colors that depend on the
// thickness of the film (interference) and drift with it

void bubble(const g3::SpanShaderContext &, g3::SpanArgs &a) {
  const Uniforms &u = uniformsOf(a);
  eachPixel<1, false>(
      a, u,
      [&u](const Pixel &q, float *slow) {
        // The film runs down and swirls
        const float swirl = u.field->at(q.p * 1.2f + vec3f{u.time * 0.10f, u.time * 0.16f, 0});
        slow[0] = 1.5f - 0.55f * q.p.y + 0.75f * swirl + 0.25f * u.field->at(q.p * 2.9f + vec3f{swirl, 0, u.time * 0.12f});
      },
      [&u](const Pixel &q, const float *slow, Rgb &c) {
        const float front = clamp01(-dot(q.eye, q.n)), rim = 1 - front;
        const float light = u.backdrop.isLight(q.x + u.originX, q.y + u.originY) ? Backdrop::LIGHT / 255.0f
                                                                                 : Backdrop::DARK / 255.0f;
        // The way through the film, in wavelengths of red, green and blue
        const float way = slow[0] * (0.55f + 0.45f * front) + 1;
        const Rgb film = {0.5f - 0.5f * cosineOf(u, way), 0.5f - 0.5f * cosineOf(u, way * 1.23f),
                          0.5f - 0.5f * cosineOf(u, way * 1.47f)};
        const vec3f mirrored = g3::reflect(q.eye, q.n);
        const float share = 0.13f + 0.80f * rim * rim;
        c = WHITE * (light * (1 - 0.75f * share)) + film * (share * (0.75f + 0.45f * larger(0.0f, mirrored.y)));
        // The lamp on the near side, and upside down on the far one
        const vec3f far = {-mirrored.x, -mirrored.y, mirrored.z};
        c = c + WHITE * (highlight<7>(u, mirrored) * 1.3f + highlight<6>(u, far) * 0.45f);
      });
}

// ---------------------------------------------------------------------------
// Lava: a crust that the light falls on, open where a slowly changing noise
// passes through zero. What is seen there glows, whatever the light.

void lava(const g3::SpanShaderContext &, g3::SpanArgs &a) {
  const Uniforms &u = uniformsOf(a);
  eachPixel<6, true>(
      a, u,
      [&u](const Pixel &q, float *slow) {
        const Field &f = *u.field;
        const float t = u.time;
        vec3f s2, s3;
        const float warp = f.at(q.p * 3.4f + vec3f{0, t * 0.20f, 0});
        slow[3] = f.at(q.p * 2.9f + vec3f{warp * 0.30f, t * -0.10f, warp * 0.22f}, s2);
        slow[4] = f.at(q.p * 6.1f + vec3f{t * 0.12f, warp * 0.4f, 3}, s3);
        slow[5] = 0.80f + 0.35f * f.at(q.p + vec3f{0, t * 1.1f, 6});  // it pulses
        const vec3f s = s2 * 0.32f + s3 * 0.18f;
        slow[0] = s.x, slow[1] = s.y, slow[2] = s.z;
      },
      [&u](const Pixel &q, const float *slow, Rgb &c) {
        vec3f s4;
        const float grain = u.field->at(q.p * 26.0f, s4);
        const float river = clamp01(1 - std::fabs(slow[3]) * 4.6f), vein = clamp01(1 - std::fabs(slow[4]) * 4.25f);
        // (squared: hot in the middle only)
        const float heat = clamp01((river * river + vein * vein * 0.42f) * slow[5] - 0.05f + grain * 0.05f);
        const vec3f n = bumped(q.n, vec3f{slow[0], slow[1], slow[2]} + s4 * 0.20f, 1.0f);
        const Rgb crust = Rgb{0.23f, 0.20f, 0.20f} * ((0.85f + 0.4f * grain) * (1 - heat) * lit(u, n) * 1.15f);
        // Black body, roughly: red comes first, then green, then blue
        c = crust + Rgb{clamp01(heat * 3.0f), clamp01(heat * 1.75f - 0.38f), clamp01(heat * 2.4f - 1.55f)};
      });
}

// ---------------------------------------------------------------------------
// Wood: every ball is turned from a trunk of its own, whose rings run around
// an axis at a slant, and lacquered

void wood(const g3::SpanShaderContext &, g3::SpanArgs &a) {
  const Uniforms &u = uniformsOf(a);
  // Into the trunk: x along it, y and z across
  auto inTrunk = [](const vec3f &p) {
    return vec3f{p.x * 0.80f + p.y * 0.60f, p.y * 0.80f - p.x * 0.60f + 0.10f, p.z + 0.12f};
  };
  eachPixel<1, true>(
      a, u,
      [&u, inTrunk](const Pixel &q, float *slow) {
        const vec3f t = inTrunk(q.p);
        slow[0] = 8 + 1.0f * u.field->at({t.x * 1.6f, t.y * 2.6f, t.z * 2.6f}) +
                  0.16f * u.field->at({t.x * 4.0f, t.y * 8.0f + 3, t.z * 8.0f});
      },
      [&u, inTrunk](const Pixel &q, const float *slow, Rgb &c) {
        const vec3f t = inTrunk(q.p);
        const float rings = squareRoot(t.y * t.y + t.z * t.z) * 17.0f + slow[0];
        const float ring = rings - (int)rings;
        // Darker and darker through the year, then sharply bright again
        const float late = ring * ring * (1 - clamp01((ring - 0.88f) * 8));
        const float fiber = u.field->at({t.x * 2.4f, t.y * 32.0f, t.z * 32.0f});
        Rgb color = lerp(Rgb{0.88f, 0.62f, 0.35f}, Rgb{0.49f, 0.25f, 0.11f}, clamp01(late * 0.92f + fiber * 0.13f));
        const vec3f mirrored = g3::reflect(q.eye, q.n);
        c = color * lit(u, q.n) + WHITE * (highlight<6>(u, mirrored) * 0.45f + fresnel(-dot(q.eye, q.n), 0.02f) * 0.25f);
      });
}

// ---------------------------------------------------------------------------
// Bricks: every ball a round tower, its courses one above the other

// The angle of (x, z) seen from above, 0 at the front, in turns -0.5..0.5
inline float turnsOf(float x, float z) {
  const float ax = std::fabs(x), az = std::fabs(z);
  const float low = ax < az ? ax : az, high = ax < az ? az : ax;
  const float r = low * inverse(larger(high, 1e-6f)), r2 = r * r;
  float t = r * (0.15859f + r2 * (-0.04915f + r2 * 0.01564f));
  if (ax > az) t = 0.25f - t;
  if (z < 0) t = 0.5f - t;
  return x < 0 ? -t : t;
}

void brick(const g3::SpanShaderContext &, g3::SpanArgs &a) {
  const Uniforms &u = uniformsOf(a);
  constexpr float COURSE = 0.088f, AROUND = 10;  // the height of a course, bricks around
  eachPixel<0, true>(
      a, u, [](const Pixel &, float *) {},
      [&u](const Pixel &q, const float *, Rgb &c) {
        vec3f grain;
        const float g = u.field->at(q.p * 38.0f, grain);
        const float up = q.p.y * (1 / COURSE) + 64.5f + g * 0.05f;
        const int course = (int)up;
        const float along = turnsOf(q.p.x, q.p.z) * AROUND + 16 + (course & 1) * 0.5f + g * 0.03f;
        const int number = (int)along;
        const uint32_t dice = g2::hash32(number, course, 5u);
        // From the middle of the brick, -0.5..0.5
        const float x = along - number - 0.5f, y = up - course - 0.5f;
        // How far inside its edges, in heights of a course: the joints get
        // wider towards the poles, where the bricks are narrow
        const float width = 2.2f * squareRoot(q.p.x * q.p.x + q.p.z * q.p.z) * (6.2832f / (AROUND * COURSE * 2.2f));
        const float ex = (0.5f - std::fabs(x)) * width, ey = 0.5f - std::fabs(y);
        const float inside = ex < ey ? ex : ey;
        const float face = clamp01((inside - 0.055f) * 14);
        // Rounded edges
        const float tilt = clamp01(1 - (inside - 0.05f) * 7) * face * 0.75f;
        const vec3f side = unit(vec3f{q.p.z, 0.0005f, -q.p.x});
        vec3f n = q.n + (ex < ey ? side * (x < 0 ? -tilt : tilt) : vec3f{0, y < 0 ? -tilt : tilt, 0});
        n = bumped(unit(n), grain, 0.16f);
        const float tone = (dice & 255) * (1.0f / 255), warm = ((dice >> 8) & 255) * (1.0f / 255);
        const Rgb clay = lerp(Rgb{0.46f, 0.17f, 0.12f}, Rgb{0.80f, 0.40f, 0.26f}, tone * 0.75f + warm * 0.25f);
        const Rgb mortar = {0.66f, 0.64f, 0.60f};
        c = lerp(mortar * 0.80f, clay * (0.95f + 0.05f * warm), face) * ((1 + 0.16f * g) * lit(u, n));
      });
}

// ---------------------------------------------------------------------------
// Cow: the black patches of a Holstein on short white hair

void cow(const g3::SpanShaderContext &, g3::SpanArgs &a) {
  const Uniforms &u = uniformsOf(a);
  eachPixel<1, true>(
      a, u,
      [&u](const Pixel &q, float *slow) {
        const vec3f at = q.p * 2.7f;
        slow[0] = u.field->at(at + vec3f{3.3f, 5.1f, 1.7f}) + 0.28f * u.field->at(at * 2.7f) - 0.07f;
      },
      [&u](const Pixel &q, const float *slow, Rgb &c) {
        // Hair, combed downwards
        vec3f slope;
        const float hair = u.field->at({q.p.x * 46.0f, q.p.y * 11.0f, q.p.z * 46.0f}, slope);
        const float black = clamp01((slow[0] + hair * 0.07f) * 14 + 0.5f);
        const vec3f n = bumped(q.n, slope, 0.10f);
        const Rgb white = {0.96f, 0.94f, 0.90f}, dark = {0.085f, 0.075f, 0.075f};
        c = lerp(white, dark, black) * ((1 + 0.10f * hair) * lit(u, n));
        // Light catches in the hair at the edges
        const float rim = 1 - clamp01(-dot(q.eye, q.n));
        c = c + WHITE * (rim * rim * rim * 0.22f + highlight<3>(u, g3::reflect(q.eye, n)) * 0.07f * black);
      });
}

}  // namespace

// ---------------------------------------------------------------------------

const char *materialName(MaterialId id) {
  static const char *const NAMES[MATERIAL_COUNT] = {"Clay", "Mercury", "Water", "Bubble", "Lava", "Wood", "Brick", "Cow"};
  return NAMES[(int)id];
}

bool Materials::init(Pool &pool) {
  auto *cosine = pool.take<float>(256);
  if (!field_.init(pool) || !cosine) return false;
  for (int i = 0; i < 256; i++) cosine[i] = std::cos(i * (2 * PI / 256));
  uniforms_.field = &field_;
  uniforms_.cosine = cosine;
  return true;
}

void Materials::setCamera(int width, int height, float eye, float focal, float zNear, float zFar) {
  uniforms_.eye = eye, uniforms_.focal = focal, uniforms_.invFocal = 1 / focal;
  uniforms_.centerX = width * 0.5f, uniforms_.centerY = height * 0.5f;
  // Where the picture is large its details are several pixels wide: every
  // other pixel is shaded, the ones between are the mean of their neighbors
  uniforms_.sparse = height >= SPARSE_FROM_HEIGHT;
  const float k = 1.0f / (2 * zNear * zFar);
  uniforms_.invDepth0 = (zFar + zNear) * k;
  uniforms_.invDepthZ = (zFar - zNear) * k * (1.0f / 16777216.0f);
}

void Materials::setBackdrop(const Backdrop &b, int originX, int originY) {
  uniforms_.backdrop = b, uniforms_.originX = originX, uniforms_.originY = originY;
}

const g3::Material &Materials::get(MaterialId id) {
  // Clay: a plain color, lit by the renderer
  mat_ = {{0.93f, 0.45f, 0.33f, 1}, {0.93f, 0.45f, 0.33f, 1}, nullptr, g3::BlendMode::NONE, 0, 0, 0, 0};
  static constexpr g3::SpanShader SPANS[MATERIAL_COUNT] = {nullptr, mercury, water, bubble, lava, wood, brick, cow};
  if (SPANS[(int)id]) {
    const bool local = id >= MaterialId::LAVA;
    shader_ = {local ? passLocal : passNormal, SPANS[(int)id], &uniforms_, local ? g3::ShaderFlags::UV : 0};
    mat_.shader = &shader_;
  }
  return mat_;
}

}  // namespace metaball3d
