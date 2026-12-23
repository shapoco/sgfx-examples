#include "rig3d.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "model/cat.hpp"
#include "shapoco/gfx2d/fonts.hpp"

namespace rig3d {

namespace rig = g3::rig;

namespace {

constexpr float PI = 3.14159265358979f;

// --- The cat -----------------------------------------------------------------

// Its gaits: the speed (m/s), the way covered by one cycle of the motion (m)
// and how fast it can turn (rad/s); it turns towards where it goes at
// TURN_GAIN rad/s per radian off, at most that
constexpr float WALK_SPEED = 0.34f, WALK_STRIDE = 0.23f, WALK_TURN = 2.4f;
constexpr float RUN_SPEED = 1.15f, RUN_STRIDE = 0.6f, RUN_TURN = 3.2f;
constexpr float TURN_GAIN = 4.0f;
constexpr float ACCEL_WALK = 1.0f, ACCEL_RUN = 2.5f, DECEL = 3.0f;  // m/s^2
constexpr float ARRIVE = 0.04f;  // there, within this (m)
// What it keeps clear of: the point AHEAD of its middle stays on its surface
// (inside a top by TOP_MARGIN, inside the floor by EDGE_MARGIN, out of the
// boxes by BOX_MARGIN)
constexpr float AHEAD = 0.22f;
constexpr float TOP_MARGIN = 0.03f, EDGE_MARGIN = 0.06f, BOX_MARGIN = 0.05f;
// Where it stands to be at a goal: this far inside a top or the floor
constexpr float GOAL_IN_TOP = 0.12f, GOAL_IN_FLOOR = 0.16f;

// Leaps. Onto a box: from JUMP_GAP in front of a side to JUMP_IN inside it.
// Down: from DROP_IN inside the edge (the paws over it) to DROP_OUT beyond.
// The points on a side stay CORNER from its ends.
constexpr float JUMP_GAP = 0.3f, JUMP_IN = 0.22f;
constexpr float DROP_IN = 0.13f, DROP_OUT = 0.34f;
constexpr float CORNER = 0.16f;
constexpr float GRAVITY = 9.8f;
// Above the higher of the two surfaces at the top of the arc (m)
constexpr float JUMP_CLEAR = 0.12f, DROP_CLEAR = 0.05f;
// The motions' frames (24 per second): jump and drop leave the ground at
// frame 8, land touches it at frame 2
constexpr float PUSH_OFF = 8 / 24.0f, TOUCH = 2 / 24.0f;

// The bend of a turn: the front of the body (spine to head) turns into it by
// BEND_GAIN x the rate of the turn (at most BEND_MAX, radians), in shares
// along the chain, and the tail follows the curve
constexpr float BEND_GAIN = 0.22f, BEND_MAX = 0.55f, BEND_TIME = 0.15f;
constexpr float LEAN_GAIN = 0.08f, LEAN_MAX = 0.2f;  // the roll into a fast turn
constexpr uint16_t BEND_NODES[9] = {
    cat_model::NODE_SPINE, cat_model::NODE_CHEST, cat_model::NODE_NECK,  cat_model::NODE_HEAD,
    cat_model::NODE_TAIL1, cat_model::NODE_TAIL2, cat_model::NODE_TAIL3, cat_model::NODE_TAIL4,
    cat_model::NODE_HIPS};
constexpr float BEND_SHARES[8] = {0.2f, 0.25f, 0.25f, 0.3f, -0.35f, -0.3f, -0.25f, -0.2f};

// Wandering: after WANDER_AFTER seconds without a touch, a new goal every
// few seconds of standing
constexpr float WANDER_AFTER = 10.0f;

// --- The scene ---------------------------------------------------------------

constexpr float CAM_DIST = 2.8f, CAM_EL = 36.0f * PI / 180, CAM_AZ = 0.65f;
constexpr float CAM_EL_MIN = 10.0f * PI / 180, CAM_EL_MAX = 75.0f * PI / 180;
constexpr float CAM_FOLLOW = 0.6f;  // how far the camera follows the cat from the center
constexpr float CAM_TIME = 0.7f;    // its time constant (s)
constexpr float DRAG_TURN = 3.0f;   // radians over the width of the screen
constexpr int TAP_SLOP = 10;        // pixels a tap may move
constexpr float DOUBLE_TAP = 0.4f;  // seconds between the taps of a double tap
constexpr int DOUBLE_TAP_SLOP = 40;
constexpr float Z_NEAR = 0.1f, Z_FAR = 30.0f;

constexpr g2::Color BACKGROUND = g2::makeColor(70, 78, 92);
constexpr g2::Color TILE_A = g2::makeColor(228, 216, 192), TILE_B = g2::makeColor(206, 192, 166);
constexpr g2::Color FLOOR_SIDE = g2::makeColor(150, 132, 108);

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
float smooth(float t) {
  t = clampf(t, 0, 1);
  return t * t * (3 - 2 * t);
}
float wrapAngle(float a) {
  while (a > PI) a -= 2 * PI;
  while (a <= -PI) a += 2 * PI;
  return a;
}
// Towards `to` with time constant tc
float follow(float v, float to, float dt, float tc) { return v + (to - v) * (1 - std::exp(-dt / tc)); }
// Towards `to` at `rate` per second
float approach(float v, float to, float rate, float dt) {
  return v < to ? std::min(to, v + rate * dt) : std::max(to, v - rate * dt);
}
vec3f heading(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }
float flatLength(const vec3f &v) { return std::sqrt(v.x * v.x + v.z * v.z); }

const rig::Animation &anim(int i) { return *cat_model::animations[i]; }

// Poses mixed by weights that add up to 1: each blended in by its share of
// what is mixed so far
struct Mixer {
  rig::Instance &cat;
  float sum = 0;
  void add(int a, float seconds, float weight, bool loop) {
    if (weight < 0.002f) return;
    sum += weight;
    if (sum == weight) cat.pose(anim(a), seconds, loop);
    else cat.blend(anim(a), seconds, weight / sum, loop);
  }
};

}  // namespace

const Demo::Box Demo::BOXES[BOX_COUNT] = {
    {-1.0f, -0.75f, -0.3f, -0.15f, 0.32f, g2::makeColor(196, 150, 104)},
    {0.4f, 0.15f, 1.0f, 0.95f, 0.24f, g2::makeColor(112, 150, 192)},
    {0.275f, -1.0f, 0.825f, -0.5f, 0.42f, g2::makeColor(204, 112, 100)},
    {-0.95f, 0.625f, -0.15f, 1.075f, 0.2f, g2::makeColor(132, 176, 112)},
};

// ---------------------------------------------------------------------------

bool Demo::init(int width, int height, int renderContexts, const Options &opt) {
  width_ = width, height_ = height, opt_ = opt;
  contexts_ = std::max(1, std::min(4, renderContexts));
  arena_ = pool_.take<uint8_t>(opt.arenaBytes);
  const size_t catBytes = rig::Instance::bytes(cat_model::scene);
  void *catMemory = pool_.take<uint8_t>(catBytes);
  if (!arena_ || !catMemory || !makeField()) return false;
  if (!cat_.init(cat_model::scene, catMemory, catBytes)) return false;
  // The axes of the bend: the world's up (and the hips' forward) in each
  // node's own space, in the bind pose (rows of the rotation)
  for (int i = 0; i < 9; i++) {
    const mat4f m = cat_.world(BEND_NODES[i]);
    bendAxis_[i] = {m.m[1], m.m[5], m.m[9]};
    if (i == 8) rollAxis_ = {m.m[2], m.m[6], m.m[10]};
  }

  g3::Config cfg = g3::defaultConfig((int16_t)width, (int16_t)height, arena_, opt.arenaBytes);
  cfg.renderContexts = contexts_;
  cfg.spanCapacity = opt.spanCapacity;
  g3d_.init(cfg);
  g3d_.setClearColor({g2::colorR(BACKGROUND) / 255.0f, g2::colorG(BACKGROUND) / 255.0f,
                      g2::colorB(BACKGROUND) / 255.0f, 1});

  shadowBuffer_.vertices = shadowVerts_;
  ringBuffer_.vertices = ringVerts_;
  for (int i = 0; i < SHADOW_MAX; i++) shadowIndices_[i] = (uint16_t)i;
  for (int i = 0; i < RING_SIDES * 2 + 2; i++) ringIndices_[i] = (uint16_t)i;

  pos_ = {0, 0, 0.1f};
  yaw_ = CAM_AZ + 2.3f;  // three quarters towards the camera
  surface_ = -1;
  phase_ = STAND;
  camAz_ = CAM_AZ, camEl_ = CAM_EL, camDist_ = CAM_DIST;
  camAt_ = camTarget();
  aimCamera();  // (for taps before the first frame)
  alone_ = WANDER_AFTER - 1.5f;  // the cat sets off by itself
  started_ = rendering_ = false;
  return true;
}

// The floor (a slab of tiles) and the boxes on it: quads of one color each
bool Demo::makeField() {
  constexpr int TILES = 6;
  constexpr float THICK = 0.08f;
  const int quads = TILES * TILES + 4 + BOX_COUNT * 5;
  fieldVerts_ = pool_.take<g3::Vertex>((size_t)quads * 4);
  fieldIndices_ = pool_.take<uint16_t>((size_t)quads * 6);
  if (!fieldVerts_ || !fieldIndices_) return false;
  int nv = 0, ni = 0;
  // a, b, c, d around the quad either way; it faces n
  auto quad = [&](vec3f a, vec3f b, vec3f c, vec3f d, const vec3f &n, g2::Color color) {
    if (g3::dot(g3::cross(b - a, c - a), n) < 0) std::swap(b, d);
    const vec3f p[4] = {a, b, c, d};
    for (int i = 0; i < 4; i++) fieldVerts_[nv + i] = {p[i], n, {0, 0}, color};
    static const int ORDER[6] = {0, 1, 2, 0, 2, 3};
    for (int i : ORDER) fieldIndices_[ni++] = (uint16_t)(nv + i);
    nv += 4;
  };
  const float f = FLOOR_HALF, tile = 2 * f / TILES;
  for (int j = 0; j < TILES; j++) {
    for (int i = 0; i < TILES; i++) {
      const float x0 = -f + i * tile, z0 = -f + j * tile, x1 = x0 + tile, z1 = z0 + tile;
      quad({x0, 0, z0}, {x0, 0, z1}, {x1, 0, z1}, {x1, 0, z0}, {0, 1, 0}, ((i + j) & 1) ? TILE_B : TILE_A);
    }
  }
  quad({-f, 0, -f}, {f, 0, -f}, {f, -THICK, -f}, {-f, -THICK, -f}, {0, 0, -1}, FLOOR_SIDE);
  quad({-f, 0, f}, {f, 0, f}, {f, -THICK, f}, {-f, -THICK, f}, {0, 0, 1}, FLOOR_SIDE);
  quad({-f, 0, -f}, {-f, 0, f}, {-f, -THICK, f}, {-f, -THICK, -f}, {-1, 0, 0}, FLOOR_SIDE);
  quad({f, 0, -f}, {f, 0, f}, {f, -THICK, f}, {f, -THICK, -f}, {1, 0, 0}, FLOOR_SIDE);
  for (const Box &b : BOXES) {
    const float h = b.h;
    quad({b.x0, h, b.z0}, {b.x0, h, b.z1}, {b.x1, h, b.z1}, {b.x1, h, b.z0}, {0, 1, 0}, b.color);
    quad({b.x0, 0, b.z0}, {b.x0, 0, b.z1}, {b.x0, h, b.z1}, {b.x0, h, b.z0}, {-1, 0, 0}, b.color);
    quad({b.x1, 0, b.z0}, {b.x1, 0, b.z1}, {b.x1, h, b.z1}, {b.x1, h, b.z0}, {1, 0, 0}, b.color);
    quad({b.x0, 0, b.z0}, {b.x1, 0, b.z0}, {b.x1, h, b.z0}, {b.x0, h, b.z0}, {0, 0, -1}, b.color);
    quad({b.x0, 0, b.z1}, {b.x1, 0, b.z1}, {b.x1, h, b.z1}, {b.x0, h, b.z1}, {0, 0, 1}, b.color);
  }
  fieldVertCount_ = nv, fieldIndexCount_ = ni;
  fieldBuffer_.vertexCount = (uint16_t)nv;
  fieldBuffer_.vertices = fieldVerts_;
  return true;
}

// --- Where the cat may go ------------------------------------------------------

namespace {

bool inside(const Demo::Box &b, const vec3f &q, float grow) {
  return q.x >= b.x0 - grow && q.x <= b.x1 + grow && q.z >= b.z0 - grow && q.z <= b.z1 + grow;
}

// Side k of box b (0: -X, 1: +X, 2: -Z, 3: +Z): the point of it nearest to q,
// CORNER from its ends, and the side's outward normal
void sideOf(const Demo::Box &b, int k, const vec3f &q, vec3f &e, vec3f &n) {
  auto along = [](float v, float lo, float hi) {
    lo += CORNER, hi -= CORNER;
    return lo > hi ? (lo + hi) * 0.5f : clampf(v, lo, hi);
  };
  switch (k) {
    case 0: e = {b.x0, 0, along(q.z, b.z0, b.z1)}, n = {-1, 0, 0}; break;
    case 1: e = {b.x1, 0, along(q.z, b.z0, b.z1)}, n = {1, 0, 0}; break;
    case 2: e = {along(q.x, b.x0, b.x1), 0, b.z0}, n = {0, 0, -1}; break;
    default: e = {along(q.x, b.x0, b.x1), 0, b.z1}, n = {0, 0, 1}; break;
  }
}

// q pulled `in` inside the rectangle (x0, z0) - (x1, z1)
vec3f clampInto(vec3f q, float x0, float z0, float x1, float z1, float in) {
  q.x = clampf(q.x, std::min(x0 + in, (x0 + x1) * 0.5f), std::max(x1 - in, (x0 + x1) * 0.5f));
  q.z = clampf(q.z, std::min(z0 + in, (z0 + z1) * 0.5f), std::max(z1 - in, (z0 + z1) * 0.5f));
  return q;
}

}  // namespace

// Whether the cat's point q (x, z) is on `surface` and clear of the boxes
bool Demo::walkable(const vec3f &q, int surface) const {
  if (surface >= 0) return inside(BOXES[surface], q, -TOP_MARGIN);
  const float f = FLOOR_HALF - EDGE_MARGIN;
  if (q.x < -f || q.x > f || q.z < -f || q.z > f) return false;
  for (const Box &b : BOXES) {
    if (inside(b, q, BOX_MARGIN)) return false;
  }
  return true;
}

// The box whose footprint holds (x, z), -1 for the floor
int Demo::surfaceAt(float x, float z) const {
  for (int i = 0; i < BOX_COUNT; i++) {
    if (inside(BOXES[i], {x, 0, z}, 0)) return i;
  }
  return -1;
}

// What a tap at (x, y) of the screen points at: the floor or a box (its top
// or a side), and where
bool Demo::pick(int x, int y, int &surface, vec3f &at) const {
  vec3f o = {0, 0, 0}, d = {0, 0, 0};
  if (!g3::screenToRay(viewProj_, x + 0.5f, y + 0.5f, width_, height_, o, d)) return false;
  float best = 1e9f;
  int hit = -2;
  for (int i = 0; i < BOX_COUNT; i++) {
    const Box &b = BOXES[i];
    const float lo[3] = {b.x0, 0, b.z0}, hi[3] = {b.x1, b.h, b.z1};
    const float oo[3] = {o.x, o.y, o.z}, dd[3] = {d.x, d.y, d.z};
    float t0 = 0, t1 = 1e9f;
    bool miss = false;
    for (int k = 0; k < 3 && !miss; k++) {
      if (std::fabs(dd[k]) < 1e-9f) {
        miss = oo[k] < lo[k] || oo[k] > hi[k];
        continue;
      }
      float ta = (lo[k] - oo[k]) / dd[k], tb = (hi[k] - oo[k]) / dd[k];
      if (ta > tb) std::swap(ta, tb);
      t0 = std::max(t0, ta), t1 = std::min(t1, tb);
      miss = t0 > t1;
    }
    if (!miss && t0 < best) best = t0, hit = i;
  }
  if (d.y < -1e-6f) {
    const float t = -o.y / d.y;
    const vec3f q = o + d * t;
    if (t < best && std::fabs(q.x) <= FLOOR_HALF && std::fabs(q.z) <= FLOOR_HALF) best = t, hit = -1;
  }
  if (hit < -1) return false;
  surface = hit;
  at = o + d * best;
  return true;
}

// --- Goals and legs ----------------------------------------------------------

void Demo::tap(int x, int y, bool run) {
  int surface = -1;
  vec3f at;
  if (!pick(x, y, surface, at)) return;
  alone_ = 0;
  goTo(at.x, at.z, run);
  ringAge_ = 0;
}

void Demo::goTo(float x, float z, bool run) {
  const int s = surfaceAt(x, z);
  vec3f at = {x, surfaceY(s), z};
  if (s >= 0) {
    const Box &b = BOXES[s];
    at = clampInto(at, b.x0, b.z0, b.x1, b.z1, GOAL_IN_TOP);
  } else {
    at = clampInto(at, -FLOOR_HALF, -FLOOR_HALF, FLOOR_HALF, FLOOR_HALF, GOAL_IN_FLOOR);
  }
  hasGoal_ = true;
  goalSurface_ = s;
  goal_ = at;
  run_ = run;
  ringSurface_ = s, ringAt_ = at;
  if (phase_ != LEAP) plan();
}

// The next leg towards the goal: straight to it on the same surface, else to
// where the cat leaps from (the side of the box that makes the way shortest).
// Across the floor with a box in the way, over the box: up onto it, and the
// next leg is down on the far side.
void Demo::plan() {
  legLeaps_ = false;
  phase_ = STAND;
  if (!hasGoal_) return;
  bool ok = true;
  const int over = (goalSurface_ < 0 && surface_ < 0) ? boxInWay(pos_, goal_) : -1;
  if (over >= 0) {
    ok = planJumpUp(over);
  } else if (goalSurface_ == surface_) {
    legTo_ = goal_;
  } else if (surface_ < 0) {
    ok = planJumpUp(goalSurface_);
  } else if (goalSurface_ < 0) {
    ok = planDrop(goal_);
  } else {
    // To another box: down on the side towards it first (then up)
    const Box &b = BOXES[goalSurface_];
    ok = planDrop({(b.x0 + b.x1) * 0.5f, 0, (b.z0 + b.z1) * 0.5f});
  }
  if (!ok) {
    hasGoal_ = false;
    return;
  }
  phase_ = MOVE;
}

bool Demo::planJumpUp(int box) {
  const Box &b = BOXES[box];
  float best = 1e9f;
  for (int k = 0; k < 4; k++) {
    vec3f e, n;
    sideOf(b, k, pos_, e, n);
    const vec3f from = e + n * JUMP_GAP;
    if (!walkable(from, -1)) continue;
    vec3f to = clampInto(e - n * JUMP_IN, b.x0, b.z0, b.x1, b.z1, GOAL_IN_TOP);
    const float cost = flatLength(from - pos_) + flatLength(goal_ - to);
    if (cost >= best) continue;
    best = cost;
    legTo_ = from;
    legFace_ = std::atan2(-n.x, -n.z);
    to.y = b.h;
    leap_ = {from, to, box, true, 0, 0};
  }
  legLeaps_ = best < 1e9f;
  return legLeaps_;
}

bool Demo::planDrop(const vec3f &toward) {
  const Box &b = BOXES[surface_];
  float best = 1e9f;
  for (int k = 0; k < 4; k++) {
    vec3f e, n;
    sideOf(b, k, toward, e, n);
    const vec3f to = e + n * DROP_OUT;
    if (!walkable(to, -1)) continue;
    vec3f from = e - n * DROP_IN;
    const float cost = flatLength(from - pos_) + flatLength(toward - to);
    if (cost >= best) continue;
    best = cost;
    from.y = b.h;
    legTo_ = from;
    legFace_ = std::atan2(n.x, n.z);
    leap_ = {from, to, -1, false, 0, 0};
  }
  legLeaps_ = best < 1e9f;
  return legLeaps_;
}

// --- The cat moving ----------------------------------------------------------

void Demo::simulate(float dt) {
  wanderOn(dt);
  switch (phase_) {
    case STAND:
      speed_ = approach(speed_, 0, DECEL, dt);
      turnRate_ = 0;
      pos_ = pos_ + heading(yaw_) * (speed_ * dt);
      break;
    case MOVE: steer(dt); break;
    case FACE: {
      // Turn on the spot to the way of the leap, then leap
      const float off = wrapAngle(legFace_ - yaw_);
      turnRate_ = clampf(off * TURN_GAIN * 1.5f, -WALK_TURN, WALK_TURN);
      yaw_ = wrapAngle(yaw_ + turnRate_ * dt);
      speed_ = approach(speed_, 0, DECEL, dt);
      pos_ = pos_ + heading(yaw_) * (speed_ * dt);
      if (std::fabs(off) < 0.05f && speed_ < 0.05f) startLeap();
      break;
    }
    case LEAP: leap(dt); break;
  }
}

// Towards legTo_ in a curve: turning at a limited rate while going on, slower
// into a sharp turn; on the spot when the curve would run into something
void Demo::steer(float dt) {
  vec3f d = legTo_ - pos_;
  d.y = 0;
  const float dist = flatLength(d);
  if (dist < ARRIVE) {
    if (legLeaps_) {
      phase_ = FACE;
    } else {
      hasGoal_ = false;
      phase_ = STAND;
    }
    return;
  }
  const float off = wrapAngle(std::atan2(d.x, d.z) - yaw_);
  const float vmax = run_ ? RUN_SPEED : WALK_SPEED, wmax = run_ ? RUN_TURN : WALK_TURN;
  float v = vmax * clampf(0.5f + 0.5f * std::cos(off), 0.2f, 1);
  v = std::min(v, std::max(0.08f, 1.6f * dist));  // slowing down to stop there
  // never wider than the arc that ends there (it would circle around it)
  const float s = std::fabs(std::sin(off));
  if (s > 1e-3f) v = std::min(v, wmax * dist / (2 * s));
  speed_ = v > speed_ ? std::min(v, speed_ + (run_ ? ACCEL_RUN : ACCEL_WALK) * dt) : std::max(v, speed_ - DECEL * dt);
  turnRate_ = clampf(off * TURN_GAIN, -wmax, wmax);
  const float yaw = wrapAngle(yaw_ + turnRate_ * dt);
  // (what lies beyond the end of the leg does not matter)
  if (dist > AHEAD && !walkable(pos_ + heading(yaw) * AHEAD, surface_)) {
    speed_ = 0;
    if (std::fabs(off) < 0.12f) {
      // Facing the way there, and it is blocked: give up
      hasGoal_ = false;
      phase_ = STAND;
      turnRate_ = 0;
      return;
    }
  }
  yaw_ = yaw;
  pos_ = pos_ + heading(yaw_) * (speed_ * dt);
}

void Demo::startLeap() {
  phase_ = LEAP;
  leapT_ = 0;
  speed_ = turnRate_ = 0;
  // Straight ahead, as far as planned
  const vec3f h = heading(yaw_);
  const float y0 = surfaceY(surface_), y1 = leap_.to.y;
  const float reach = g3::dot(leap_.to - pos_, h);
  leap_.from = {pos_.x, y0, pos_.z};
  leap_.to = {pos_.x + h.x * reach, y1, pos_.z + h.z * reach};
  const float apex = std::max(y0, y1) + (leap_.up ? JUMP_CLEAR : DROP_CLEAR);
  leap_.vy = std::sqrt(2 * GRAVITY * (apex - y0));
  leap_.flight = leap_.vy / GRAVITY + std::sqrt(2 * (apex - y1) / GRAVITY);
}

void Demo::leap(float dt) {
  leapT_ += dt;
  const float u = leapT_ - PUSH_OFF;
  if (u < 0) {
    pos_ = leap_.from;  // crouching
  } else if (u < leap_.flight) {
    const float k = u / leap_.flight;
    pos_ = leap_.from + (leap_.to - leap_.from) * k;
    pos_.y = leap_.from.y + leap_.vy * u - 0.5f * GRAVITY * u * u;
  } else {
    pos_ = leap_.to;
    surface_ = leap_.surface;
    // On its feet again once the landing is nearly over
    const float landed = u - leap_.flight + TOUCH;
    if (landed >= rig::durationOf(anim(cat_model::ANIM_LAND)) - 0.12f) plan();
  }
}

void Demo::wanderOn(float dt) {
  alone_ += dt;
  standing_ = (phase_ == STAND && !hasGoal_) ? standing_ + dt : 0;
  if (!wander_ || alone_ < WANDER_AFTER) return;
  auto next = [this]() {
    random_ = random_ * 1664525u + 1013904223u;
    return (float)(random_ >> 8) * (1.0f / 16777216.0f);
  };
  // A pause of 1 to 3 seconds, then somewhere else
  if (standing_ < 1.0f + 2.0f * (float)((random_ >> 4) & 255) / 255.0f) return;
  standing_ = 0;
  // Somewhere the cat can go straight to: a box to jump onto (another one,
  // when on one) or a point of the floor
  for (int tries = 0; tries < 20; tries++) {
    const bool run = next() < 0.3f;
    const float r = next();
    vec3f q;
    if ((surface_ < 0 && r < 0.4f) || (surface_ >= 0 && r < 0.25f)) {
      int box = (int)(next() * BOX_COUNT) % BOX_COUNT;
      if (box == surface_) box = (box + 1) % BOX_COUNT;
      const Box &b = BOXES[box];
      q = {b.x0 + (b.x1 - b.x0) * next(), 0, b.z0 + (b.z1 - b.z0) * next()};
    } else {
      const float lim = FLOOR_HALF - GOAL_IN_FLOOR;
      q = {(next() * 2 - 1) * lim, 0, (next() * 2 - 1) * lim};
      if (!walkable(q, -1) || flatLength(q - pos_) < 0.6f) continue;
    }
    goTo(q.x, q.z, run);
    if (phase_ == MOVE && clearWay(pos_, legTo_, surface_)) return;
    hasGoal_ = false;
    phase_ = STAND;
  }
}

// The first box on the floor's straight way from a to b, -1 if none
int Demo::boxInWay(const vec3f &a, const vec3f &b) const {
  const int steps = 1 + (int)(flatLength(b - a) / 0.04f);
  for (int i = 1; i <= steps; i++) {
    const vec3f q = a + (b - a) * ((float)i / steps);
    for (int k = 0; k < BOX_COUNT; k++) {
      if (inside(BOXES[k], q, BOX_MARGIN)) return k;
    }
  }
  return -1;
}

// Whether the cat can walk straight from a to b on `surface`
bool Demo::clearWay(const vec3f &a, const vec3f &b, int surface) const {
  const int steps = 1 + (int)(flatLength(b - a) / 0.08f);
  for (int i = 1; i <= steps; i++) {
    if (!walkable(a + (b - a) * ((float)i / steps), surface)) return false;
  }
  return true;
}

// --- The cat's pose ----------------------------------------------------------

void Demo::poseCat(float dt) {
  // How much the cat moves and runs: the weights of the gaits against idle
  const bool going = (phase_ == MOVE || phase_ == FACE) && (speed_ > 0.01f || std::fabs(turnRate_) > 0.15f);
  moving_ = approach(moving_, going ? 1.0f : 0.0f, going ? 5.0f : 3.3f, dt);
  running_ = approach(running_, clampf((speed_ - 0.45f) / 0.45f, 0, 1), 5.0f, dt);
  // The gait goes by the way covered (stepping on the spot while turning)
  const float stride = WALK_STRIDE + (RUN_STRIDE - WALK_STRIDE) * running_;
  gait_ += dt * std::max(speed_ / stride, going ? std::fabs(turnRate_) * 0.45f : 0.0f);
  gait_ -= std::floor(gait_);
  idleT_ += dt;
  // The leap over everything while it lasts
  const bool leaping = phase_ == LEAP;
  leaping_ = approach(leaping_, leaping ? 1.0f : 0.0f, leaping ? 8.0f : 6.0f, dt);
  if (!leaping && leaping_ > 0) leapT_ += dt;

  const float walkT = gait_ * rig::durationOf(anim(cat_model::ANIM_WALK));
  const float runT = gait_ * rig::durationOf(anim(cat_model::ANIM_RUN));
  const float w = leaping_;
  const float landStart = PUSH_OFF + leap_.flight - TOUCH;
  const float air = smooth((leapT_ - PUSH_OFF - 0.18f) / 0.12f);
  const float land = smooth((leapT_ - landStart + 0.08f) / 0.08f);
  Mixer mix = {cat_};
  mix.add(cat_model::ANIM_IDLE, idleT_, (1 - w) * (1 - moving_), true);
  mix.add(cat_model::ANIM_WALK, walkT, (1 - w) * moving_ * (1 - running_), true);
  mix.add(cat_model::ANIM_RUN, runT, (1 - w) * moving_ * running_, true);
  mix.add(leap_.up ? cat_model::ANIM_JUMP : cat_model::ANIM_DROP, leapT_, w * (1 - air) * (1 - land), false);
  mix.add(cat_model::ANIM_AIR, leapT_ - PUSH_OFF, w * air * (1 - land), true);
  mix.add(cat_model::ANIM_LAND, std::max(0.0f, leapT_ - landStart), w * land, false);
  if (mix.sum == 0) cat_.poseBind();

  // The body bent into the turn, and leaning into it when fast
  const float bendTo = leaping ? 0.0f : clampf(turnRate_ * BEND_GAIN, -BEND_MAX, BEND_MAX);
  bend_ = follow(bend_, bendTo, dt, BEND_TIME);
  for (int i = 0; i < 8; i++) cat_.rotate(BEND_NODES[i], bend_ * BEND_SHARES[i], bendAxis_[i]);
  const float lean = clampf(-turnRate_ * speed_ * LEAN_GAIN, -LEAN_MAX, LEAN_MAX);
  if (!leaping) cat_.rotate(cat_model::NODE_HIPS, lean, rollAxis_);
  cat_.update();
}

// --- Input -------------------------------------------------------------------

void Demo::pointerDown(int x, int y) {
  down_ = true;
  dragging_ = false;
  downX_ = lastX_ = x, downY_ = y, lastY_ = y;
  alone_ = 0;
}

void Demo::pointerMove(int x, int y) {
  if (!down_) return;
  if (!dragging_ && std::abs(x - downX_) + std::abs(y - downY_) > TAP_SLOP) dragging_ = true;
  if (dragging_) {
    const float k = DRAG_TURN / (float)std::max(width_, height_);
    camAz_ -= (x - lastX_) * k;
    camEl_ = clampf(camEl_ + (y - lastY_) * k, CAM_EL_MIN, CAM_EL_MAX);
  }
  lastX_ = x, lastY_ = y;
  alone_ = 0;
}

void Demo::pointerUp() {
  if (!down_) return;
  down_ = false;
  if (dragging_) return;
  const bool twice = lastTapT_ >= 0 && now_ - lastTapT_ < DOUBLE_TAP &&
                     std::abs(downX_ - lastTapX_) + std::abs(downY_ - lastTapY_) < DOUBLE_TAP_SLOP;
  tap(downX_, downY_, twice);
  lastTapT_ = twice ? -1 : now_;
  lastTapX_ = downX_, lastTapY_ = downY_;
}

void Demo::setCamera(float azimuthDeg, float elevationDeg) {
  camAz_ = azimuthDeg * PI / 180;
  camEl_ = clampf(elevationDeg * PI / 180, CAM_EL_MIN, CAM_EL_MAX);
}

// --- Frames ------------------------------------------------------------------

void Demo::update(float t) {
  // The frame rate, from the calls of update() in half a second
  if (!started_) countedFrom_ = t, frames_ = 0;
  else frames_++;
  if (t - countedFrom_ >= 0.5f) {
    std::snprintf(rate_, sizeof(rate_), "%.1f FPS", (double)(frames_ / (t - countedFrom_)));
    countedFrom_ = t, frames_ = 0;
  }
  now_ = t;
  const float sceneT = hold_ >= 0 ? std::min(hold_, t) : t;
  const float dt = started_ ? std::min(0.1f, std::max(0.0f, sceneT - sceneT_)) : 0.0f;
  sceneT_ = sceneT;
  simulate(dt);
  poseCat(dt);
  const vec3f at = camTarget();
  camAt_ = {follow(camAt_.x, at.x, dt, CAM_TIME), follow(camAt_.y, at.y, dt, CAM_TIME),
            follow(camAt_.z, at.z, dt, CAM_TIME)};
  ringAge_ += dt;
  started_ = true;
  buildScene();
}

// What the camera looks at: a point between the middle of the floor and the cat
vec3f Demo::camTarget() const {
  return {pos_.x * CAM_FOLLOW, 0.12f + pos_.y * 0.6f, pos_.z * CAM_FOLLOW};
}

// The camera's eye, its field of view and viewProj_ (for picking)
vec3f Demo::aimCamera() {
  const float aspect = (float)width_ / height_;
  // 42 degrees up and down on a 4:3 screen, the same width on a narrower one
  const float tanHalf = std::tan(21.0f * PI / 180) * std::max(1.0f, (4.0f / 3) / aspect);
  fovY_ = 2 * std::atan(tanHalf);
  const float level = camDist_ * std::cos(camEl_);
  const vec3f eye = {camAt_.x + level * std::sin(camAz_), camAt_.y + camDist_ * std::sin(camEl_),
                     camAt_.z + level * std::cos(camAz_)};
  viewProj_ = mat4f::perspective(fovY_, aspect, Z_NEAR, Z_FAR) * mat4f::lookAt(eye, camAt_, {0, 1, 0});
  return eye;
}

void Demo::buildScene() {
  if (rendering_) {
    g3d_.endRender();
    if (statsWanted_ && drawn_) {
      const g3::Stats st = g3d_.getStats();
      std::printf("rig3d: pool left %u, arena %u / %u, tris %d, spans %d / %d, dropped %d + %d\n",
                  (unsigned)pool_.left(), (unsigned)st.arenaUsed, (unsigned)st.arenaSize, st.triCount,
                  st.spanPeak, st.spanCapacity, st.triDropped, st.spanDropped);
      statsWanted_ = false;
    }
  }
  const vec3f eye = aimCamera();
  g3d_.beginScene();
  g3d_.setPerspectiveProjection(fovY_, (float)width_ / height_, Z_NEAR, Z_FAR);
  g3d_.loadIdentity();
  g3d_.lookAt(eye, camAt_);
  g3d_.enableParallelLight(g3::normalize(vec3f{-0.45f, -1.0f, -0.3f}), {0.72f, 0.70f, 0.66f, 1});
  g3d_.enableEnvironmentLight({0.42f, 0.44f, 0.48f, 1});

  static const g3::Material FIELD = {{1, 1, 1, 1}, {1, 1, 1, 1}, nullptr, g3::BlendMode::NONE, 0, 0, 0,
                                     g3::MaterialFlags::VERTEX_COLOR};
  const g3::Primitive field = {g3::PrimitiveType::TRIANGLES, 0, (uint16_t)fieldIndexCount_, &fieldBuffer_,
                               fieldIndices_, &FIELD};
  g3d_.putPrimitive(field);
  putShadow();
  putMarker();

  // The cat, where it stands and facing its way (it faces +Z in its file)
  g3d_.pushState();
  g3d_.translate(pos_);
  g3d_.rotate(yaw_, 0, 1, 0);
  cat_.put(g3d_);
  g3d_.popState();

  g3d_.endScene();
  g3d_.beginRender();
  rendering_ = true;
  drawn_ = false;
}

// A soft dark blob under the cat on the surface below it, larger and fainter
// as the cat leaps, cut to that surface
void Demo::putShadow() {
  const vec3f h = heading(yaw_), side = {h.z, 0, -h.x};
  const vec3f c = pos_ + h * -0.02f;
  int s = -1;
  float top = 0;
  for (int i = 0; i < BOX_COUNT; i++) {
    const Box &b = BOXES[i];
    if (inside(b, c, 0) && b.h <= pos_.y + 0.01f && b.h > top) s = i, top = b.h;
  }
  const float above = std::max(0.0f, pos_.y - top);
  const float grow = 1 + above * 1.2f;
  // The ellipse, then cut by the four sides of the surface
  vec3f poly[2][SHADOW_MAX];
  int n = SHADOW_SIDES;
  for (int i = 0; i < n; i++) {
    const float a = 2 * PI * i / n;
    poly[0][i] = c + h * (std::cos(a) * 0.22f * grow) + side * (std::sin(a) * 0.11f * grow);
  }
  float lo[2] = {-FLOOR_HALF, -FLOOR_HALF}, hi[2] = {FLOOR_HALF, FLOOR_HALF};
  if (s >= 0) lo[0] = BOXES[s].x0, lo[1] = BOXES[s].z0, hi[0] = BOXES[s].x1, hi[1] = BOXES[s].z1;
  int cur = 0;
  for (int k = 0; k < 4 && n > 0; k++) {
    const int axis = k & 1;
    const float limit = k < 2 ? lo[axis] : hi[axis], sign = k < 2 ? 1.0f : -1.0f;
    auto dist = [&](const vec3f &p) { return ((axis ? p.z : p.x) - limit) * sign; };
    int m = 0;
    for (int i = 0; i < n && m < SHADOW_MAX - 1; i++) {
      const vec3f &a = poly[cur][i], &b = poly[cur][(i + 1) % n];
      const float da = dist(a), db = dist(b);
      if (da >= 0) poly[1 - cur][m++] = a;
      if ((da >= 0) != (db >= 0)) poly[1 - cur][m++] = a + (b - a) * (da / (da - db));
    }
    n = m, cur = 1 - cur;
  }
  shadowCount_ = n;
  if (n < 3) return;
  for (int i = 0; i < n; i++) {
    shadowVerts_[i] = {{poly[cur][i].x, top + 0.004f, poly[cur][i].z}, {0, 1, 0}, {0, 0}, g3::VERTEX_WHITE};
  }
  shadowBuffer_.vertexCount = (uint16_t)n;
  static g3::Material material = {{0, 0, 0, 0.4f}, {0, 0, 0, 1}, nullptr, g3::BlendMode::ALPHA, 0, 0, 0,
                                  g3::MaterialFlags::DOUBLE_SIDED};
  material.diffuse.a = 0.42f / (1 + above * 4);
  const g3::Primitive p = {g3::PrimitiveType::TRIANGLE_FAN, 0, (uint16_t)n, &shadowBuffer_, shadowIndices_,
                           &material};
  g3d_.putPrimitive(p);
}

// A ring spreading and fading where a tap sent the cat
void Demo::putMarker() {
  constexpr float LIFE = 0.6f;
  if (ringAge_ >= LIFE) return;
  const float k = ringAge_ / LIFE;
  const float r0 = 0.03f + 0.09f * k, r1 = r0 + 0.035f;
  const float y = surfaceY(ringSurface_) + 0.006f;
  for (int i = 0; i <= RING_SIDES; i++) {
    const float a = 2 * PI * i / RING_SIDES, ca = std::cos(a), sa = std::sin(a);
    ringVerts_[i * 2] = {{ringAt_.x + ca * r0, y, ringAt_.z + sa * r0}, {0, 1, 0}, {0, 0}, g3::VERTEX_WHITE};
    ringVerts_[i * 2 + 1] = {{ringAt_.x + ca * r1, y, ringAt_.z + sa * r1}, {0, 1, 0}, {0, 0}, g3::VERTEX_WHITE};
  }
  ringBuffer_.vertexCount = RING_SIDES * 2 + 2;
  static g3::Material material = {{1, 1, 1, 1}, {1, 1, 1, 1}, nullptr, g3::BlendMode::ALPHA, 0, 0, 0,
                                  g3::MaterialFlags::DOUBLE_SIDED};
  material.diffuse.a = 0.9f * (1 - k);
  const g3::Primitive p = {g3::PrimitiveType::TRIANGLE_STRIP, 0, RING_SIDES * 2 + 2, &ringBuffer_,
                           ringIndices_, &material};
  g3d_.putPrimitive(p);
}

void Demo::draw(g2::Graphics2D &g, int bandX, int bandY, int rows, int ctx) {
  if (!rendering_) return;
  drawn_ = true;
  const g2::Surface &target = g.target();
  g.resetClipRect();
  g.setTransform(g2::affine2f::translation((float)-bandX, (float)-bandY));
  const int endY = std::min(height_, bandY + rows);
  const int x0 = std::max(0, bandX), x1 = std::min(width_, bandX + target.width);
  if (x0 < x1 && ctx < contexts_) {
    g3d_.render(ctx, (int16_t)x0, (int16_t)bandY, (int16_t)(x1 - x0), (int16_t)(endY - bandY), target,
                (int16_t)(x0 - bandX), 0);
  }
  drawUi(g);
}

void Demo::drawUi(g2::Graphics2D &g) const {
  g.setFont(&g2::ShapoSansP_s12c09a01w02);
  g.setAntialias(true);
  g.setBlend(g2::BlendMode::ALPHA, 255);
  auto text = [&](int x, int y, const char *s) {
    g.setTextColor(g2::makeColor(0, 0, 0));
    g.drawString(x + 1, y + 1, s);
    g.setTextColor(g2::makeColor(255, 255, 255));
    g.drawString(x, y, s);
  };
  const int margin = std::max(6, std::min(width_, height_) / 40);
  text(margin, height_ - margin - 12, rate_);
  if (ringAge_ > 1e8f) {  // (until the first tap)
    text(margin, margin, "Tap: walk there");
    text(margin, margin + 15, "Double tap: run");
  }
}

}  // namespace rig3d
