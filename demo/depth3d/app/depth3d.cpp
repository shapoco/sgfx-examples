#include "depth3d.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "shapoco/gfx2d/fonts.hpp"

namespace depth3d {

using g3::mat4f;

namespace {

constexpr float PI = 3.14159265358979f;

// --- The scene ---------------------------------------------------------------

// The camera circles the stones, slowly rising and sinking, nearing and
// receding: ORBIT_R +- ORBIT_SWING meters (horizontally) from the center
constexpr float ORBIT_R = 20.0f, ORBIT_SWING = 3.0f;
constexpr float ORBIT_SPEED = 0.045f;  // radians per second
constexpr float EYE_Y = 2.2f, EYE_SWING = 0.9f;
constexpr float LOOK_Y = 1.6f;
constexpr float Z_NEAR = 0.3f, Z_FAR = 400.0f;
constexpr float GROUND_HALF = 170.0f;  // of the square of the ground, around the eye
// What dragging allows: from just above the grass to high above the ring
constexpr float CAM_EL_MIN = -1.0f * PI / 180, CAM_EL_MAX = 70.0f * PI / 180;
constexpr float DRAG_TURN = 3.0f;  // radians over the width of the screen
// After the last drag the camera stays RESUME_AFTER seconds, then goes on
// circling, gathering speed over RESUME_RAMP seconds and going back to the
// height and the distance of its round over RESUME_EASE (a time constant)
constexpr float RESUME_AFTER = 5.0f, RESUME_RAMP = 2.0f, RESUME_EASE = 2.5f;

// The sun: low, where it stays until the arrow moves it
constexpr float SUN_ELEVATION = 17.0f * PI / 180, SUN_AZIMUTH = 1.6f;
// What the arrow allows
constexpr float SUN_EL_MIN = 6.0f * PI / 180, SUN_EL_MAX = 70.0f * PI / 180;
constexpr vec3f SUN = {1.30f, 1.08f, 0.80f};
constexpr vec3f SKY = {0.36f, 0.40f, 0.48f};

// The shadow map: an orthographic view along the sun's light, over every
// stone (they stand within 15 m of the center, 5 m high at most); its
// height follows the sun's elevation (see buildScene())
constexpr float MAP_HALF_W = 15.5f;
constexpr float MAP_DISTANCE = 60.0f, MAP_NEAR = 30.0f, MAP_FAR = 90.0f;
constexpr int MAP_BIAS = 48;  // 9 mm per unit over the 60 m of the map

// Haze: the color of the sky at the horizon; the stones across the ring
// (35 m away) more than half lost in it
constexpr g2::Color HORIZON = g2::makeColor(200, 190, 172);
constexpr g2::Color ZENITH = g2::makeColor(104, 136, 182);
constexpr float FOG_DENSITY = 0.03f;

// The depth of field: in focus at the center of the ring, sharp within
// ZONE of it (relative), the weight of the blur aperture x (|d - focus| / d -
// zone) beyond
constexpr float APERTURE = 3.0f, ZONE = 0.2f;
constexpr float DEPTH_SCALE = 256.0f;  // of the depth output: 1/256 m

// --- Stones ------------------------------------------------------------------

// Positions of the packed vertices: 1 unit = POS_UNIT meters, up to 40 m out
constexpr float POS_SCALE = 40.0f / 32767;

}  // namespace

struct Random {
  uint32_t s;
  float next() {  // 0..1
    s = s * 1664525u + 1013904223u;
    return (float)(s >> 8) * (1.0f / 16777216.0f);
  }
  float range(float a, float b) { return a + (b - a) * next(); }
};

// A rough hexagonal prism along its local +Y, from 0 to `length`, half `a` x
// `b` across, narrowing to `taper` at the top; placed by `m`. Flat faces: a
// quad of the side or the fan of a cap shares its vertices, with one normal.
// With `verts` nullptr it only counts.
struct PrismMaker {
  g3::PackedVertex *verts;
  uint16_t *indices;
  int vertCount, indexCount;
  vec3f color;  // of the stone, 0..255

  void vertex(const vec3f &p, const vec3f &n, Random &rnd) {
    // (the same random numbers whether counting or not)
    const float speck = rnd.range(0.9f, 1.1f);
    const float lichenDice = rnd.next();
    if (!verts) {
      vertCount++;
      return;
    }
    g3::PackedVertex &v = verts[vertCount++];
    v.position[0] = (int16_t)std::lround(p.x / POS_SCALE);
    v.position[1] = (int16_t)std::lround(p.y / POS_SCALE);
    v.position[2] = (int16_t)std::lround(p.z / POS_SCALE);
    v.uv[0] = v.uv[1] = 0;
    v.normal[0] = (int8_t)std::lround(n.x * 127);
    v.normal[1] = (int8_t)std::lround(n.y * 127);
    v.normal[2] = (int8_t)std::lround(n.z * 127);
    // Dark and damp at the foot, lichen here and there above
    const float foot = std::min(1.0f, std::max(0.0f, p.y / 0.9f));
    const float damp = 0.62f + 0.38f * foot * foot * (3 - 2 * foot);
    const float lichen = lichenDice < 0.15f * foot ? 1.0f : 0.0f;
    const float c[3] = {color.x * damp * speck + lichen * 22, color.y * damp * speck + lichen * 24,
                        color.z * damp * speck - lichen * 6};
    for (int i = 0; i < 3; i++) v.color[i] = (uint8_t)std::min(255.0f, std::max(0.0f, c[i]));
  }
  void triangle(int a, int b, int c) {
    if (verts) {
      indices[indexCount] = (uint16_t)a, indices[indexCount + 1] = (uint16_t)b;
      indices[indexCount + 2] = (uint16_t)c;
    }
    indexCount += 3;
  }
  // A face of n corners (convex, in order either way) facing away from
  // `inside`, as a fan
  void face(const vec3f *p, int n, const vec3f &inside, Random &rnd) {
    vec3f c = {0, 0, 0};
    for (int i = 0; i < n; i++) c = c + p[i];
    c = c * (1.0f / n);
    vec3f nrm = {0, 0, 0};
    for (int i = 0; i < n; i++) nrm = nrm + g3::cross(p[i] - c, p[(i + 1) % n] - c);
    const float len = g3::length(nrm);
    if (len < 1e-9f) return;
    nrm = nrm * (1 / len);
    const bool flip = g3::dot(nrm, c - inside) < 0;
    if (flip) nrm = -nrm;
    const int first = vertCount;
    for (int i = 0; i < n; i++) vertex(p[i], nrm, rnd);
    for (int i = 1; i + 1 < n; i++) {
      if (flip) triangle(first, first + i + 1, first + i);
      else triangle(first, first + i, first + i + 1);
    }
  }
  void prism(const mat4f &m, float a, float b, float length, float taper, bool bottomCap, Random &rnd) {
    constexpr int SIDES = 6, RINGS = 4;
    const float heights[RINGS] = {0.0f, 0.42f, 0.84f, 1.0f};
    const float scales[RINGS] = {1.0f, 0.5f + 0.5f * (1 + taper) * 0.5f, taper, taper * 0.72f};
    vec3f ring[RINGS][SIDES], axis[RINGS];
    for (int j = 0; j < RINGS; j++) {
      const float y = heights[j] * length * (j == RINGS - 1 ? rnd.range(0.97f, 1.0f) : 1.0f);
      axis[j] = m.transformPoint({0, y, 0});
      for (int k = 0; k < SIDES; k++) {
        const float t = (k + 0.5f) * 2 * PI / SIDES + rnd.range(-0.18f, 0.18f);
        const float s = scales[j] * rnd.range(0.86f, 1.1f);
        ring[j][k] = m.transformPoint({a * s * std::cos(t), y + rnd.range(-0.06f, 0.06f) * length * 0.1f,
                                       b * s * std::sin(t)});
      }
    }
    for (int j = 0; j + 1 < RINGS; j++) {
      const vec3f inside = (axis[j] + axis[j + 1]) * 0.5f;
      for (int k = 0; k < SIDES; k++) {
        const int k1 = (k + 1) % SIDES;
        const vec3f q[4] = {ring[j][k], ring[j][k1], ring[j + 1][k1], ring[j + 1][k]};
        face(q, 4, inside, rnd);
      }
    }
    // The top; the bottom of a stone that does not stand
    const vec3f middle = m.transformPoint({0, length * 0.5f, 0});
    face(ring[RINGS - 1], SIDES, middle, rnd);
    if (bottomCap) face(ring[0], SIDES, middle, rnd);
  }
};

namespace {

// From local coordinates of a stone to the world: at (x, z) on the ground,
// turned by yaw around +Y and leaning by `lean` towards its local +Z
mat4f placeStone(float x, float y, float z, float yaw, float lean) {
  return mat4f::translation(x, y, z) * mat4f::rotation(yaw, {0, 1, 0}) * mat4f::rotation(lean, {1, 0, 0});
}

}  // namespace

// ---------------------------------------------------------------------------

bool Demo::init(int width, int height, int renderContexts, const Options &opt) {
  width_ = width, height_ = height, opt_ = opt;
  contexts_ = std::max(1, std::min(4, renderContexts));
  sunAz_ = SUN_AZIMUTH, sunEl_ = SUN_ELEVATION;
  cam_ = CAM_ROUND;
  arena_ = pool_.take<uint8_t>(opt.arenaBytes);
  map_.pixels = pool_.take<uint16_t>((size_t)opt.mapWidth * opt.mapHeight);
  map_.width = (int16_t)opt.mapWidth, map_.height = (int16_t)opt.mapHeight;
  // (the nearest and farthest depth of each 8 x 8 texels: the shaders pass
  // over open ground and the inside of shadows quickly)
  map_.tiles = pool_.take<uint16_t>(map_.tileBytes() / 2);
  if (!arena_ || !map_.pixels || !map_.tiles) return false;

  dof_.size = opt.dofSize;
  dof_.scale = DEPTH_SCALE;
  dofMargin_ = dof_.margin();
  aperture_ = APERTURE, zone_ = ZONE;
  fogDensity_ = FOG_DENSITY;
  // (the working memory first: the filter goes over it the most)
  for (int i = 0; i < contexts_; i++) dofWork_[i] = pool_.take<uint8_t>(dof_.workBytes(width, opt.depthRows));
  for (int i = 0; i < contexts_; i++) {
    depth_[i] = pool_.take<uint16_t>((size_t)width * opt.depthRows);
    margins_[i] = pool_.take<uint16_t>((size_t)width * 2 * dofMargin_);
    if (!depth_[i] || !margins_[i] || !dofWork_[i]) return false;
  }
  if (!makeStones()) return false;

  g3::Config cfg = g3::defaultConfig((int16_t)width, (int16_t)height, arena_, opt.arenaBytes);
  cfg.renderContexts = contexts_;
  cfg.spanCapacity = opt.spanCapacity;
  g3d_.init(cfg);
  g3d_.disableClear();  // the sky is drawn first

  // The arrow of the sun in the upper right corner
  padR_ = (float)std::max(20, std::min(width, height) / 9);
  padX_ = width - padR_ - std::max(6.0f, padR_ * 0.3f);
  padY_ = padR_ + std::max(6.0f, padR_ * 0.3f);
  // The buttons in the lower right corner
  const int bw = std::max(54, width / 9), bh = std::max(22, height / 14);
  const int gap = std::max(4, bh / 4);
  for (int i = 0; i < FEATURE_COUNT; i++) {
    buttons_[i] = {width - gap - (FEATURE_COUNT - i) * (bw + gap) + gap, height - gap - bh, bw, bh};
  }
  started_ = rendering_ = false;
  return true;
}

bool Demo::makeStones() {
  // Twice: to count, then to build
  for (int pass = 0; pass < 2; pass++) {
    PrismMaker pm = {nullptr, nullptr, 0, 0, {}};
    if (pass == 1) {
      stoneVerts_ = pool_.take<g3::PackedVertex>((size_t)stoneVertCount_);
      stoneIndices_ = pool_.take<uint16_t>((size_t)stoneIndexCount_);
      if (!stoneVerts_ || !stoneIndices_) return false;
      pm.verts = stoneVerts_, pm.indices = stoneIndices_;
    }
    makeStones(pm);
    stoneVertCount_ = pm.vertCount, stoneIndexCount_ = pm.indexCount;
  }
  stoneBuffer_.vertexCount = (uint16_t)stoneVertCount_;
  stoneBuffer_.vertices = nullptr;
  stoneBuffer_.packed = stoneVerts_;
  stoneBuffer_.scale = {POS_SCALE, POS_SCALE, POS_SCALE};
  stoneBuffer_.bias = {0, 0, 0};
  return true;
}

void Demo::makeStones(PrismMaker &pm) {
  Random rnd = {12345};
  auto stoneColor = [&]() {
    const float v = rnd.range(112, 146), warm = rnd.range(-6, 10);
    pm.color = {v + warm, v + warm * 0.4f, v - warm * 0.6f};
  };
  // The outer ring: twelve uprights, a gap where the thirteenth has fallen
  constexpr int RING = 13;
  constexpr float RING_R = 9.0f;
  for (int i = 0; i < RING; i++) {
    const float angle = (i + rnd.range(-0.15f, 0.15f)) * 2 * PI / RING;
    const float x = RING_R * std::sin(angle), z = RING_R * std::cos(angle);
    stoneColor();
    if (i == 9) {
      // Fallen outwards, half sunk into the ground
      pm.prism(placeStone(x, 0.15f, z, angle, PI / 2 - 0.05f), 0.65f, 0.4f, 3.1f, 0.85f, true, rnd);
      continue;
    }
    const float h = rnd.range(2.5f, 3.5f);
    pm.prism(placeStone(x, -0.1f, z, angle + rnd.range(-0.2f, 0.2f), rnd.range(-0.07f, 0.07f)),
             rnd.range(0.55f, 0.8f), rnd.range(0.3f, 0.45f), h + 0.1f, rnd.range(0.75f, 0.9f), false, rnd);
  }
  // Three trilithons in a horseshoe, open towards +Z
  constexpr float INNER_R = 4.4f;
  for (int i = 0; i < 3; i++) {
    const float angle = PI + (i - 1) * 1.0f;
    const vec3f c = {INNER_R * std::sin(angle), 0, INNER_R * std::cos(angle)};
    const vec3f side = {std::cos(angle), 0, -std::sin(angle)};  // along the ring
    const float h = 4.0f + 0.3f * (i == 1);
    for (int s = -1; s <= 1; s += 2) {
      const vec3f p = c + side * (0.85f * s);
      stoneColor();
      pm.prism(placeStone(p.x, -0.1f, p.z, angle + rnd.range(-0.08f, 0.08f), rnd.range(-0.02f, 0.02f)), 0.6f,
               0.5f, h + 0.1f, 0.88f, false, rnd);
    }
    // The lintel across their tops, lying along `side`
    stoneColor();
    const vec3f end = c - side * 1.75f;
    const mat4f m = mat4f::translation(end.x, h - 0.05f + 0.32f, end.z) *
                    mat4f::rotation(angle, {0, 1, 0}) * mat4f::rotation(-PI / 2, {0, 0, 1});
    pm.prism(m, 0.34f, 0.45f, 3.5f, 0.95f, true, rnd);
  }
  // The heel stone, alone and leaning, and boulders in the grass
  stoneColor();
  pm.prism(placeStone(3.0f, -0.1f, 14.0f, 0.4f, 0.14f), 0.85f, 0.6f, 3.6f, 0.7f, false, rnd);
  const float boulders[][3] = {{-6.5f, 0, -12.0f}, {12.5f, 0, -3.0f}, {-13.0f, 0, 4.5f}, {6.0f, 0, 6.0f},
                               {-2.5f, 0, 12.0f}};
  for (const auto &b : boulders) {
    stoneColor();
    pm.prism(placeStone(b[0], -0.15f, b[2], rnd.range(0, PI), rnd.range(-0.3f, 0.3f)), rnd.range(0.4f, 0.6f),
             rnd.range(0.35f, 0.5f), rnd.range(0.5f, 0.8f), 0.6f, false, rnd);
  }
}

// ---------------------------------------------------------------------------

void Demo::pointerDown(int x, int y) {
  drag_ = DRAG_NONE;
  for (int i = 0; i < FEATURE_COUNT; i++) {
    const Button &b = buttons_[i];
    if (x >= b.x - 4 && x < b.x + b.w + 4 && y >= b.y - 4 && y < b.y + b.h + 4) {
      on_[i] = !on_[i];
      return;
    }
  }
  const float dx = x - padX_, dy = y - padY_;
  if (dx * dx + dy * dy <= padR_ * padR_ * 1.44f) {
    // The end nearer the finger follows it
    const float h = (x - headX_) * (x - headX_) + (y - headY_) * (y - headY_);
    const float t = (x - tailX_) * (x - tailX_) + (y - tailY_) * (y - tailY_);
    drag_ = h <= t ? DRAG_ARROW_HEAD : DRAG_ARROW_TAIL;
    dragSun(x, y);
    return;
  }
  drag_ = DRAG_CAMERA;  // (update() stops the camera)
  dragX_ = x, dragY_ = y;
}

void Demo::pointerMove(int x, int y) {
  if (drag_ == DRAG_CAMERA) {
    // The scene follows the finger: the camera goes the other way
    const float k = DRAG_TURN / (float)width_;
    camAz_ -= (x - dragX_) * k;
    camEl_ = std::min(CAM_EL_MAX, std::max(CAM_EL_MIN, camEl_ + (y - dragY_) * k));
    dragX_ = x, dragY_ = y;
  } else if (drag_ != DRAG_NONE) {
    dragSun(x, y);
  }
}

// The arrow is the light's direction seen from above, as long as the
// circle's diameter when the light is level: where the dragged end is
// gives the sun's azimuth and elevation
void Demo::dragSun(int x, int y) {
  float u = (x - padX_) / padR_, v = -(y - padY_) / padR_;  // right, away from the camera
  if (drag_ == DRAG_ARROW_TAIL) u = -u, v = -v;
  const float len = std::sqrt(u * u + v * v);
  const float level = std::min(std::cos(SUN_EL_MIN), std::max(std::cos(SUN_EL_MAX), len));
  sunEl_ = std::acos(level);
  if (len < 0.05f) return;  // (no direction: keep the azimuth)
  // The light's way over the ground, in the world, and the sun opposite it
  const float rx = std::cos(camAz_), rz = -std::sin(camAz_);   // the camera's right
  const float fx = -std::sin(camAz_), fz = -std::cos(camAz_);  // its forward
  const float lx = u * rx + v * fx, lz = u * rz + v * fz;
  sunAz_ = std::atan2(-lx, -lz);
}

void Demo::setCamera(float azimuthDeg, float elevationDeg) {
  camSet_ = true;
  camAz_ = azimuthDeg * PI / 180;
  camEl_ = std::min(CAM_EL_MAX, std::max(CAM_EL_MIN, elevationDeg * PI / 180));
  if (camDist_ <= 0) camDist_ = ORBIT_R;
}

void Demo::setSun(float azimuthDeg, float elevationDeg) {
  sunAz_ = azimuthDeg * PI / 180;
  sunEl_ = std::min(SUN_EL_MAX, std::max(SUN_EL_MIN, elevationDeg * PI / 180));
}

void Demo::update(float t) {
  // The frame rate, from the calls of update() in half a second
  if (!started_) countedFrom_ = t, frames_ = 0;
  else frames_++;
  if (t - countedFrom_ >= 0.5f) {
    std::snprintf(rate_, sizeof(rate_), "%.1f FPS", (double)(frames_ / (t - countedFrom_)));
    countedFrom_ = t, frames_ = 0;
  }
  // The camera: stopped while it is dragged (or put by setCamera()), going
  // again RESUME_AFTER seconds later. It moves by the clock of the scene,
  // which hold() stops; the wait is by the real one.
  if (drag_ == DRAG_CAMERA || camSet_) {
    cam_ = CAM_STOPPED;
    stoppedAt_ = t;
    camSet_ = false;
  } else if (cam_ == CAM_STOPPED && t - stoppedAt_ >= RESUME_AFTER) {
    cam_ = CAM_RESUMING;
  }
  const float sceneT = hold_ >= 0 ? hold_ : t;
  const float dt = started_ ? std::min(0.25f, std::max(0.0f, sceneT - sceneT_)) : 0.0f;
  sceneT_ = sceneT;
  started_ = true;
  moveCamera(sceneT, dt, t - stoppedAt_ - RESUME_AFTER);
  buildScene();
}

// Its round: the distance and the elevation at scene time t
void Demo::moveCamera(float t, float dt, float resumedFor) {
  const float r = ORBIT_R + ORBIT_SWING * std::sin(t * 0.031f);
  const float up = EYE_Y + EYE_SWING * std::sin(t * 0.073f) - LOOK_Y;
  const float el = std::atan2(up, r), dist = std::sqrt(r * r + up * up);
  if (cam_ == CAM_ROUND) {
    // (on its round from the start: where the scene's time puts it)
    camAz_ = 2.3f + t * ORBIT_SPEED;
    camEl_ = el, camDist_ = dist;
  } else if (cam_ == CAM_RESUMING) {
    // From where it was left, back to its round
    camAz_ += dt * ORBIT_SPEED * std::min(1.0f, resumedFor / RESUME_RAMP);
    const float k = 1 - std::exp(-dt / RESUME_EASE);
    camEl_ += (el - camEl_) * k;
    camDist_ += (dist - camDist_) * k;
  }
}

void Demo::buildScene() {
  if (rendering_) {
    g3d_.endRender();
    if (statsWanted_ && drawn_) {
      const g3::Stats st = g3d_.getStats();
      std::printf("depth3d: pool left %u, arena %u / %u, tris %d (map %d), spans %d / %d, dropped %d + %d\n",
                  (unsigned)pool_.left(), (unsigned)st.arenaUsed, (unsigned)st.arenaSize, st.triCount,
                  st.depthMapTriangles, st.spanPeak, st.spanCapacity, st.triDropped, st.spanDropped);
      statsWanted_ = false;
    }
  }
  const float w = (float)width_, h = (float)height_;
  const float aspect = w / h;
  // 46 degrees up and down on a wide screen, the same width on a narrow one
  const float tanHalf = std::tan(23.0f * PI / 180) * std::max(1.0f, (4.0f / 3) / aspect);
  const float fovY = 2 * std::atan(tanHalf);
  g3d_.setPerspectiveProjection(fovY, aspect, Z_NEAR, Z_FAR);

  const vec3f target = {0, LOOK_Y, 0};
  const float level = camDist_ * std::cos(camEl_);
  const vec3f eye = {target.x + level * std::sin(camAz_), target.y + camDist_ * std::sin(camEl_),
                     target.z + level * std::cos(camAz_)};
  // The horizon on the screen, for the sky
  const float focal = h * 0.5f / tanHalf;
  horizonY_ = h * 0.5f - focal * std::tan(camEl_);
  skyRows_ = std::max(h * 0.75f, 1.0f);

  // The sun (the way to it)
  const vec3f toSun = {std::cos(sunEl_) * std::sin(sunAz_), std::sin(sunEl_), std::cos(sunEl_) * std::cos(sunAz_)};
  {
    // The arrow: the light's way over the ground, relative to the camera
    const float lx = -toSun.x, lz = -toSun.z;
    const float u = lx * std::cos(camAz_) - lz * std::sin(camAz_);   // right
    const float v = -lx * std::sin(camAz_) - lz * std::cos(camAz_);  // away
    headX_ = padX_ + u * padR_, headY_ = padY_ - v * padR_;
    tailX_ = padX_ - u * padR_, tailY_ = padY_ + v * padR_;
  }

  lighting.sky = SKY;
  lighting.sun = SUN;
  lighting.sunUp = toSun.y;
  lighting.bias = MAP_BIAS;
  lighting.filter = filter_;
  lighting.map = on_[SHADOW] ? &map_ : nullptr;
  {
    // Screen (pixels, NDC depth) to NDC to the world
    const mat4f view = mat4f::lookAt(eye, target, {0, 1, 0});
    const mat4f proj = mat4f::perspective(fovY, aspect, Z_NEAR, Z_FAR);
    mat4f fromScreen = mat4f::identity();
    fromScreen.m[0] = 2.0f / w, fromScreen.m[12] = -1.0f;
    fromScreen.m[5] = -2.0f / h, fromScreen.m[13] = 1.0f;
    const mat4f s = (proj * view).inverse() * fromScreen;
    std::memcpy(lighting.screenToWorld, s.m, sizeof(s.m));
  }

  // The ground: the square around the eye, without what lies behind the
  // near plane (the renderer drops triangles that cross it)
  {
    const vec3f fwd = g3::normalize(target - eye);
    const float cut = Z_NEAR * 2;
    vec3f poly[GROUND_MAX];
    int n = 0;
    const vec3f square[4] = {{eye.x - GROUND_HALF, 0, eye.z - GROUND_HALF},
                             {eye.x - GROUND_HALF, 0, eye.z + GROUND_HALF},
                             {eye.x + GROUND_HALF, 0, eye.z + GROUND_HALF},
                             {eye.x + GROUND_HALF, 0, eye.z - GROUND_HALF}};
    for (int i = 0; i < 4; i++) {
      const vec3f &a = square[i], &b = square[(i + 1) % 4];
      const float da = g3::dot(a - eye, fwd) - cut, db = g3::dot(b - eye, fwd) - cut;
      if (da >= 0 && n < GROUND_MAX) poly[n++] = a;
      if ((da >= 0) != (db >= 0) && n < GROUND_MAX) poly[n++] = a + (b - a) * (da / (da - db));
    }
    groundCount_ = n;
    for (int i = 0; i < n; i++) {
      groundVerts_[i] = {poly[i], {0, 1, 0}, {0, 0}, g3::VERTEX_WHITE};
      groundIndices_[i] = (uint16_t)i;
    }
    groundBuffer_.vertexCount = (uint16_t)n;
    groundBuffer_.vertices = groundVerts_;
  }

  g3d_.beginScene();
  g3d_.loadIdentity();
  g3d_.lookAt(eye, target);
  g3d_.enableParallelLight(-toSun, {1, 1, 1, 1});
  g3d_.enableEnvironmentLight({0.3f, 0.3f, 0.3f, 1});
  if (on_[FOG]) {
    const g3::colorf fog = {g2::colorR(HORIZON) / 255.0f, g2::colorG(HORIZON) / 255.0f,
                            g2::colorB(HORIZON) / 255.0f, 1};
    g3d_.enableFogExp(fog, fogDensity_, true);
  } else {
    g3d_.disableFog();
  }
  if (on_[SHADOW]) {
    const vec3f center = {0, 1.5f, 0};
    const mat4f lightView = mat4f::lookAt(center + toSun * MAP_DISTANCE, center, {0, 1, 0});
    // (the stones across 30 m along the light rise steeply in the map when
    // the sun is high: 15 m either way times the sine, 3.6 m of their
    // height times the cosine, from the middle of the map)
    const float halfH = 15.0f * std::sin(sunEl_) + 3.6f * std::cos(sunEl_) + 0.5f;
    map_.matrix = mat4f::orthographic(-MAP_HALF_W, MAP_HALF_W, -halfH, halfH, MAP_NEAR, MAP_FAR) * lightView;
    g3d_.beginDepthMap(map_);
  }

  static const g3::Material GROUND = [] {
    g3::Material m = {{1, 1, 1, 1}, {1, 1, 1, 1}, nullptr, g3::BlendMode::NONE, 0, 0, 0,
                      g3::MaterialFlags::DOUBLE_SIDED};
    m.shader = &GROUND_SHADER;
    return m;
  }();
  static const g3::Material STONE = [] {
    g3::Material m = {{1, 1, 1, 1}, {1, 1, 1, 1}, nullptr, g3::BlendMode::NONE, 0, 0, 0, 0};
    m.shader = &STONE_SHADER;
    return m;
  }();

  // The ground receives shadows and casts none; the stones are drawn into
  // the map by their faces turned away from the sun ("second depth"), so
  // that a lit face never shadows itself
  if (groundCount_ >= 3) {
    g3d_.setDepthMapFlags(0);
    g3::Primitive p = {g3::PrimitiveType::TRIANGLE_FAN, 0, (uint16_t)groundCount_, &groundBuffer_, groundIndices_,
                       &GROUND};
    g3d_.putPrimitive(p);
  }
  g3d_.setDepthMapFlags(g3::DepthMapFlags::WRITE | g3::DepthMapFlags::CULL_FRONT);
  g3::Primitive p = {g3::PrimitiveType::TRIANGLES, 0, (uint16_t)stoneIndexCount_, &stoneBuffer_, stoneIndices_,
                     &STONE};
  g3d_.putPrimitive(p);
  g3d_.endScene();
  if (on_[DOF]) {
    // In focus at the center of the ring (along the view axis)
    dof_.focus = camDist_;
    dof_.aperture = aperture_;
    dof_.zone = zone_;
    dof_.prepare();
  }
  g3d_.beginRender();
  rendering_ = true;
  drawn_ = false;
}

// ---------------------------------------------------------------------------

g2::Color Demo::skyColor(int y) const {
  const int r0 = g2::colorR(HORIZON), g0 = g2::colorG(HORIZON), b0 = g2::colorB(HORIZON);
  const int r1 = g2::colorR(ZENITH), g1 = g2::colorG(ZENITH), b1 = g2::colorB(ZENITH);
  float t = (horizonY_ - (y + 0.5f)) / skyRows_;
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  t = std::sqrt(t);
  return g2::makeColor((uint8_t)(r0 + (r1 - r0) * t), (uint8_t)(g0 + (g1 - g0) * t),
                       (uint8_t)(b0 + (b1 - b0) * t));
}

void Demo::drawSky(g2::Graphics2D &g, int bandX, int y0, int y1) const {
  for (int y = y0; y < y1; y++) g.fillRect(bandX, y, width_, 1, skyColor(y));
}

void Demo::draw(g2::Graphics2D &g, int bandX, int bandY, int rows, int ctx) {
  if (!rendering_) return;
  drawn_ = true;
  const g2::Surface &target = g.target();
  g.resetClipRect();
  g.setTransform(g2::affine2f::translation((float)-bandX, (float)-bandY));
  const int endY = std::min(height_, bandY + rows);
  const int x0 = std::max(0, bandX), x1 = std::min(width_, bandX + target.width);
  const bool rgb565 =
      target.format == g2::PixelFormat::RGB565 || target.format == g2::PixelFormat::RGB565_SWAPPED;
  if (x0 < x1 && on_[DOF] && rgb565 && ctx < contexts_) {
    drawBlurred(g, bandX, bandY, x0, x1, endY, ctx);
  } else {
    drawSky(g, bandX, bandY, endY);
    if (x0 < x1) {
      g3d_.render(ctx, (int16_t)x0, (int16_t)bandY, (int16_t)(x1 - x0), (int16_t)(endY - bandY), target,
                  (int16_t)(x0 - bandX), 0);
    }
  }
  drawUi(g);
}

// The band, opt_.depthRows rows at a time (a board's strip at once): each
// piece is rendered into the target with its depth, the dofMargin_ rows
// above and below it (which the blur reads) into margins_, then blurred in
// place
void Demo::drawBlurred(g2::Graphics2D &g, int bandX, int bandY, int x0, int x1, int endY, int ctx) {
  const g2::Surface &target = g.target();
  const int m = dofMargin_, w = x1 - x0;
  uint16_t *const margins = margins_[ctx];  // m rows above, m rows below
  g2::Surface ms = {};
  ms.format = target.format;
  ms.width = (int16_t)w;
  ms.height = (int16_t)(2 * m);
  ms.stride = w * 2;
  ms.pixels = margins;
  const bool swapped = target.format == g2::PixelFormat::RGB565_SWAPPED;
  uint16_t *rows[2 * 8 + 256];
  drawSky(g, bandX, bandY, endY);
  for (int y = bandY; y < endY;) {
    const int n = std::min({opt_.depthRows, endY - y, 256});
    g3::DepthOutput out;
    out.pixels = depth_[ctx], out.stride = w;
    out.x = (int16_t)x0, out.y = (int16_t)y, out.rows = (int16_t)n;
    out.scale = DEPTH_SCALE;
    g3d_.render(ctx, (int16_t)x0, (int16_t)y, (int16_t)w, (int16_t)n, target, (int16_t)(x0 - bandX),
                (int16_t)(y - bandY), &out);
    // rows[i]: screen row y - m + i; the piece's in the target, the
    // margins' (i < m, i >= m + n) in margins_, of which the filter reads
    // the even ones below readRows() alone: only those are rendered
    auto marginRow = [&](int i) { return margins + (size_t)(i < m ? i : i - n) * w; };
    const int readRows = dof_.readRows(n);
    for (int i = 0; i < readRows; i += 2) {
      const int sy = y - m + i;
      if ((i >= m && i < m + n) || sy < 0 || sy >= height_) continue;
      const uint16_t c = (uint16_t)g2::colorToNative(target.format, skyColor(sy));
      g2::fill16(marginRow(i), w, swapped ? g2::bswap16(c) : c);
      g3d_.render(ctx, (int16_t)x0, (int16_t)sy, (int16_t)w, 1, ms, 0, (int16_t)(i < m ? i : i - n));
    }
    for (int i = 0; i < n + 2 * m; i++) {
      // Beyond the screen: the nearest row on it that is rendered
      int k = std::min(height_ - 1, std::max(0, y - m + i)) - (y - m);
      const bool margin = k < m || k >= m + n;
      if (margin && (k & 1)) k += k < m ? 1 : -1;
      if (k >= m + n && k >= readRows) k = std::max(m + n - 1, (readRows - 1) & ~1);
      rows[i] = (k >= m && k < m + n)
                    ? (uint16_t *)((uint8_t *)target.pixels + (size_t)(y - m + k - bandY) * target.stride) +
                          (x0 - bandX)
                    : marginRow(k);
    }
    g3::depthOfField(dof_, target.format, rows, 0, w, n, depth_[ctx], w, dofWork_[ctx]);
    y += n;
  }
}

void Demo::drawUi(g2::Graphics2D &g) const {
  static const char *const NAMES[FEATURE_COUNT] = {"FOG", "SHADOW", "DOF"};
  g.setFont(&g2::ShapoSansP_s12c09a01w02);
  g.setAntialias(true);
  g.setBlend(g2::BlendMode::ALPHA, 255);
  for (int i = 0; i < FEATURE_COUNT; i++) {
    const Button &b = buttons_[i];
    const bool on = on_[i];
    g.fillRoundRect(b.x, b.y, b.w, b.h, b.h / 3, on ? g2::makeColor(232, 196, 120) : g2::makeColor(70, 70, 76));
    g.setTextColor(on ? g2::makeColor(40, 32, 20) : g2::makeColor(190, 190, 196));
    const char *name = NAMES[i];
    g.drawString(b.x + (b.w - g.textMetrics(name).width) / 2, b.y + (b.h - 12) / 2, name);
  }
  const int y = buttons_[0].y + (buttons_[0].h - 12) / 2;
  g.setTextColor(g2::makeColor(0, 0, 0));
  g.drawString(9, y + 1, rate_);
  g.setTextColor(g2::makeColor(255, 255, 255));
  g.drawString(8, y, rate_);
  drawArrow(g);
}

void Demo::drawArrow(g2::Graphics2D &g) const {
  const g2::Color sun = g2::makeColor(255, 222, 150);
  g.setBlend(g2::BlendMode::ALPHA, 96);
  g.fillCircle(g2::vec2f{padX_, padY_}, padR_, g2::makeColor(24, 26, 32));
  g.setBlend(g2::BlendMode::ALPHA, 160);
  g.fillCircleRing(g2::vec2f{padX_, padY_}, padR_, 1.5f, g2::makeColor(240, 240, 240));
  g.setBlend(g2::BlendMode::ALPHA, 255);
  // From the sun at the tail to the head, a shaft and a head (both convex)
  const float dx = headX_ - tailX_, dy = headY_ - tailY_;
  const float len = std::sqrt(dx * dx + dy * dy);
  const float headLen = std::min(padR_ * 0.42f, len * 0.45f), half = std::max(1.5f, padR_ * 0.07f);
  if (len > 1) {
    const float ux = dx / len, uy = dy / len;
    const float bx = headX_ - ux * headLen, by = headY_ - uy * headLen;  // the head's base
    const g2::vec2f shaft[4] = {{tailX_ - uy * half, tailY_ + ux * half}, {bx - uy * half, by + ux * half},
                            {bx + uy * half, by - ux * half}, {tailX_ + uy * half, tailY_ - ux * half}};
    g.fillPolygon(shaft, 4, sun);
    const float w = headLen * 0.55f;
    g.fillTriangle(g2::vec2f{headX_, headY_}, g2::vec2f{bx - uy * w, by + ux * w}, g2::vec2f{bx + uy * w, by - ux * w}, sun);
  }
  g.fillCircle(g2::vec2f{tailX_, tailY_}, std::max(3.0f, padR_ * 0.2f), sun);
}

}  // namespace depth3d
