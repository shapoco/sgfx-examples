#include "metaball3d.hpp"

#include <algorithm>
#include <cstdio>

#include "shapoco/gfx2d/fonts.hpp"

namespace metaball3d {

namespace {

// The camera looks at the middle of the balls from far enough for a calm
// perspective; the 3D picture shows VIEW_HALF units up and down from there
constexpr float EYE = 8.0f, Z_NEAR = 5.0f, Z_FAR = 11.0f;
constexpr float VIEW_HALF = 1.45f;
const vec3f LIGHT = unit(vec3f{-0.62f, 0.62f, 0.55f});  // towards it

constexpr g2::Color BUTTON = g2::makeColor(112, 112, 116);
constexpr g2::Color RIM = g2::makeColor(188, 188, 192);
constexpr g2::Color GROOVE = g2::makeColor(44, 44, 48);
// What the tiles leave out: no shader gives this color
constexpr g2::Color KEY = g2::makeColor(255, 0, 255);

// The balls: their size, and the slow waves that stir them, one along each
// axis, whose periods have no common measure
struct Nature {
  float radius;
  float rate[3], phase[3];  // radians per second, radians
};
constexpr Nature NATURES[] = {
    {0.36f, {0.431f, 0.517f, 0.471f}, {0.3f, 1.9f, 4.4f}},
    {0.33f, {0.493f, 0.423f, 0.537f}, {2.6f, 0.2f, 1.1f}},
    {0.30f, {0.541f, 0.483f, 0.441f}, {4.9f, 3.5f, 2.7f}},
    {0.28f, {0.463f, 0.571f, 0.511f}, {1.4f, 5.2f, 0.5f}},
    {0.26f, {0.583f, 0.457f, 0.553f}, {3.7f, 2.4f, 5.6f}},
    {0.24f, {0.507f, 0.609f, 0.483f}, {5.8f, 4.3f, 3.2f}},
    {0.22f, {0.621f, 0.531f, 0.597f}, {0.9f, 0.9f, 1.8f}},
    {0.20f, {0.477f, 0.547f, 0.629f}, {3.1f, 1.2f, 0.4f}},
};
static_assert(sizeof(NATURES) / sizeof(NATURES[0]) == Demo::BALL_COUNT, "a line for each ball");

// What moves them, as accelerations in units per second^2. Two balls attract
// each other with the inverse square of their distance and repel each other
// with its inverse cube: the two are equal, ATTRACTION each, where the
// distance is SPACING times the sum of the radii.
constexpr float ATTRACTION = 1.00f, SPACING = 1.3f;
constexpr float CLOSEST = 0.5f;   // of that distance: nearer, the forces stay the same
constexpr float HOMING = 0.3f;    // towards the middle, per unit from it
constexpr float STIRRING = 0.22f;
constexpr float DRAG = 0.6f;      // the part of the speed lost per second
constexpr float SPEED_MAX = 4.0f;
constexpr float STEP = 1.0f / 60;

struct Slider {
  const char *name, *format;
  float low, high, start;
};
constexpr Slider SLIDERS[PARAM_COUNT] = {
    {"Radius", "x%.2f", 0.4f, 1.6f, 1.0f},
    {"Strength", "x%.2f", 0.2f, 3.0f, 1.0f},
    {"Cell", "%.3f", 0.06f, 0.30f, 0.12f},
    {"Reach", "%.2f", 1.2f, 3.5f, 2.0f},
};

}  // namespace

bool Demo::init(int width, int height, size_t arenaBytes, int renderContexts) {
  width_ = width, height_ = height, contexts_ = renderContexts;
  arenaBytes_ = arenaBytes;
  arena_ = pool_.take<uint8_t>(arenaBytes_);
  if (!arena_ || !materials_.init(pool_)) return false;
  for (int i = 0; i < PARAM_COUNT; i++) params_[i] = SLIDERS[i].start;
  backdrop_.cell = std::max(8, std::min(width, height) / 18);
  materials_.setLight(LIGHT);
  layout();
  if (!makeTiles()) return false;
  setUpMainCamera();
  started_ = rendering_ = false;
  controlsChanged_ = true;
  return true;
}

void Demo::layout() {
  // The sliders on the left, one below the other; the discs on the right, in
  // one column of ten where they are not too small in it, else in two. The
  // balls gather in the middle between them, but the 3D picture is the whole
  // screen: they may pass below the controls.
  const int columns = height_ / BUTTON_COUNT >= 40 ? 1 : 2, rows = BUTTON_COUNT / columns;
  const int pitch = std::min(height_ / rows, width_ * 2 / 13);
  const int gap = pitch / 24;
  buttonR_ = pitch * 41 / 100;
  for (int i = 0; i < BUTTON_COUNT; i++) {
    const int column = i / rows;
    buttons_[i].x = width_ - gap - pitch / 2 - (columns - 1 - column) * (pitch + gap);
    buttons_[i].y = height_ / 2 + (i % rows) * pitch - (rows - 1) * pitch / 2;
  }
  sliderX_ = std::max(8, width_ / 40);
  sliderW_ = std::max(68, width_ / 5);
  sliderPitch_ = std::min(height_ / 4, 72);
  sliderTop_ = (height_ - PARAM_COUNT * sliderPitch_) / 2;
  const float left = (float)(sliderX_ * 2 + sliderW_), right = (float)(width_ - columns * (pitch + gap));
  middleX_ = (left + right) / 2;
  const float unitPixels = height_ * 0.5f / VIEW_HALF;
  roam_ = 0.97f * std::min(height_ * 0.5f, std::min(middleX_, width_ - middleX_)) / unitPixels;
}

void Demo::setUpCamera(int w, int h, float halfHeight) {
  g3::Config cfg = g3::defaultConfig((int16_t)w, (int16_t)h, arena_, arenaBytes_);
  cfg.renderContexts = contexts_;
  cfg.spanCapacity = 160;
  g3d_.init(cfg);
  g3d_.disableClear();
  g3d_.setPerspectiveProjection(2 * std::atan(halfHeight / EYE), (float)w / h, Z_NEAR, Z_FAR);
  focal_ = h * 0.5f * EYE / halfHeight;
  materials_.setCamera(w, h, EYE, focal_, Z_NEAR, Z_FAR);
}

void Demo::setUpMainCamera() {
  setUpCamera(width_, height_, VIEW_HALF);
  materials_.setBackdrop(backdrop_, 0, 0);
}

// ---------------------------------------------------------------------------
// The pictures on the discs, drawn by the same renderer and materials at the
// start and again when a selection changes their rings

// The ring around a disc: thin, or thick when selected
static float thinRing(int r) { return larger(1.5f, r * 0.06f); }
static float thickRing(int r) { return larger(3.0f, r * 0.15f); }

bool Demo::isSelected(int i) const {
  return i < MATERIAL_COUNT ? i == (int)material_ : (i == MATERIAL_COUNT + 1) == flat_;
}

bool Demo::makeTiles() {
  // Room for the thick ring around the disc
  tileN_ = 2 * (buttonR_ + (int)std::ceil(thickRing(buttonR_) * 0.9f) + 1);
  // (without scratch memory the rings would be drawn as polygons)
  arena2dBytes_ = g2::Graphics2D::arenaBytes();
  arena2d_ = pool_.take<uint8_t>(arena2dBytes_);
  if (!arena2d_) return false;
  for (Button &b : buttons_) {
    b.pixels = pool_.take<uint16_t>((size_t)tileN_ * tileN_);
    if (!b.pixels) return false;
  }
  for (int i = 0; i < BUTTON_COUNT; i++) drawTile(i);
  staleTiles_ = 0;
  return true;
}

void Demo::drawTile(int i) {
  const Button &b = buttons_[i];
  const int n = tileN_, r = buttonR_;
  const g2::Surface s = {g2::PixelFormat::RGB565_SWAPPED, (int16_t)n, (int16_t)n, (uint32_t)n * 2, b.pixels};
  g2::Graphics2D g(s);
  g.init(arena2d_, arena2dBytes_);
  g.clear(BUTTON);

  // One ball that fills the disc
  constexpr float RADIUS = 0.42f;
  setUpCamera(n, n, RADIUS * n / (2.0f * r) * 0.98f);
  Backdrop squares;
  squares.cell = std::max(3, r * 2 / 5);
  materials_.setBackdrop(squares, r - n / 2, r - n / 2);
  materials_.setTime(0);
  const g3::Metaball ball = {{0, 0, 0}, RADIUS};
  materials_.setBalls(&ball, 1, 2);
  const bool facets = i == MATERIAL_COUNT + 1;
  g3::MetaballParams p;
  p.cellSize = facets ? 0.21f : 0.10f;
  p.flat = facets;
  g3d_.beginScene();
  g3d_.enableParallelLight(-LIGHT, {0.85f, 0.85f, 0.85f, 1});
  g3d_.enableEnvironmentLight({0.30f, 0.30f, 0.30f, 1});
  g3d_.translate(0, 0, -EYE);
  g3::Material gray = {{0.72f, 0.72f, 0.72f, 1}, {0.72f, 0.72f, 0.72f, 1}, nullptr, g3::BlendMode::NONE, 0, 0, 0, 0};
  g3d_.setMaterial(i < MATERIAL_COUNT ? materials_.get((MaterialId)i) : gray);
  g3d_.putMetaballs(&ball, 1, p);
  g3d_.endScene();
  g3d_.beginRender();
  g3d_.render(0, 0, (int16_t)n, (int16_t)n, s, 0, 0);
  g3d_.endRender();

  // The ring over the edge of the disc, and nothing outside of it. (Its
  // antialiased edge is blended with a gray between those of the squares.)
  const bool selected = isSelected(i);
  const float t = selected ? thickRing(r) : thinRing(r);
  const float outer = r + (selected ? t * 0.4f : 0.5f), middle = n * 0.5f;
  const uint16_t key = g2::bswap16(g2::colorToRgb565(KEY)), gray16 = g2::bswap16(g2::colorToRgb565(BUTTON));
  auto outside = [&](float radius, uint16_t value) {
    for (int y = 0; y < n; y++) {
      for (int x = 0; x < n; x++) {
        const float dx = x + 0.5f - middle, dy = y + 0.5f - middle;
        if (dx * dx + dy * dy > radius * radius) b.pixels[y * n + x] = value;
      }
    }
  };
  outside(outer - 1, gray16);
  g.setAntialias(true);
  g.fillCircleRing(vec2f{middle, middle}, outer, t, selected ? g2::makeColor(255, 255, 255) : RIM);
  outside(outer + 0.4f, key);
}

// ---------------------------------------------------------------------------
// Input

void Demo::select(MaterialId m) {
  if (m != material_) staleTiles_ |= 1u << (int)material_ | 1u << (int)m;
  material_ = m, controlsChanged_ = true;
}

void Demo::setFlat(bool flat) {
  if (flat != flat_) staleTiles_ |= 3u << MATERIAL_COUNT;
  flat_ = flat, controlsChanged_ = true;
}

void Demo::setParam(Param p, float value) {
  const Slider &s = SLIDERS[(int)p];
  params_[(int)p] = clampf(value, s.low, s.high);
  controlsChanged_ = true;
}

void Demo::slide(int x) {
  const Slider &s = SLIDERS[grabbed_];
  setParam((Param)grabbed_, s.low + (s.high - s.low) * clamp01((float)(x - sliderX_) / sliderW_));
}

void Demo::pointerDown(int x, int y) {
  for (int i = 0; i < BUTTON_COUNT; i++) {
    const int dx = x - buttons_[i].x, dy = y - buttons_[i].y, r = buttonR_ + buttonR_ / 8;
    if (dx * dx + dy * dy > r * r) continue;
    if (i < MATERIAL_COUNT) return select((MaterialId)i);
    return setFlat(i > MATERIAL_COUNT);
  }
  // (a slider takes the whole height of its place, with room for a finger)
  if (x < sliderX_ * 2 + sliderW_ && y >= sliderTop_ && y < sliderTop_ + PARAM_COUNT * sliderPitch_) {
    grabbed_ = (y - sliderTop_) / sliderPitch_;
    return slide(x);
  }
  grabbedBall_ = ballAt(x, y);
  if (grabbedBall_ >= 0) {
    // It stays where it was grabbed, below the finger
    const vec3f &c = balls_[grabbedBall_].center;
    const float k = focal_ / (EYE - c.z);
    grabX_ = width_ * 0.5f + c.x * k - x, grabY_ = height_ * 0.5f - c.y * k - y;
    pointerX_ = x, pointerY_ = y;
  }
}

void Demo::pointerMove(int x, int y) {
  if (grabbed_ >= 0) slide(x);
  pointerX_ = x, pointerY_ = y;
}

// The ball below a finger: the one whose center is nearest in terms of its
// radius. It may be a little beside the ball, where the surface bulges.
int Demo::ballAt(int x, int y) const {
  int best = -1;
  float nearest = 1.4f * 1.4f;
  for (int i = 0; i < BALL_COUNT; i++) {
    const g3::Metaball &b = balls_[i];
    const float k = focal_ / (EYE - b.center.z), r = larger(b.radius * k, height_ * 0.05f);
    const float dx = width_ * 0.5f + b.center.x * k - x, dy = height_ * 0.5f - b.center.y * k - y;
    const float d2 = (dx * dx + dy * dy) / (r * r);
    if (d2 < nearest) nearest = d2, best = i;
  }
  return best;
}

// ---------------------------------------------------------------------------
// Frame

// The frame rate, from the calls of update() in half a second
void Demo::countFrame(float t) {
  if (!started_) countedFrom_ = t, frames_ = 0;
  else frames_++;
  const float span = t - countedFrom_;
  if (span < 0.5f) return;
  std::snprintf(rate_, sizeof(rate_), "%.1f FPS", (double)(frames_ / span));
  rateChanged_ = true;
  countedFrom_ = t, frames_ = 0;
}

void Demo::resetBalls() {
  for (int i = 0; i < BALL_COUNT; i++) {
    const float *const phase = NATURES[i].phase;
    place_[i] = vec3f{std::sin(phase[0]), std::sin(phase[1]), std::sin(phase[2])} * 0.7f;
    speed_[i] = {0, 0, 0};
  }
  stirred_ = 0;
}

void Demo::hold(float t) {
  held_ = t >= 0;
  if (!held_) return;
  grabbedBall_ = -1;
  resetBalls();
  // (an hour of it is enough)
  for (int n = (int)(std::min(t, 3600.0f) / STEP); n > 0; n--) stepBalls(STEP);
}

// The forces and the way of dt seconds
void Demo::stepBalls(float dt) {
  const float size = params_[(int)Param::RADIUS];
  stirred_ += dt;
  vec3f push[BALL_COUNT];
  for (int i = 0; i < BALL_COUNT; i++) {
    const Nature &n = NATURES[i];
    auto wave = [&](int axis) { return std::sin(std::fmod(stirred_ * n.rate[axis], 2 * PI) + n.phase[axis]); };
    push[i] = vec3f{wave(0), wave(1), wave(2)} * STIRRING - place_[i] * HOMING;
  }
  for (int i = 0; i < BALL_COUNT; i++) {
    for (int j = i + 1; j < BALL_COUNT; j++) {
      const vec3f d = place_[j] - place_[i];
      const float balance = SPACING * size * (NATURES[i].radius + NATURES[j].radius);
      const float inv = inverse(larger(squareRoot(dot(d, d)), CLOSEST * balance)), q = balance * inv;
      const vec3f f = d * (inv * ATTRACTION * (q * q - q * q * q));
      push[i] = push[i] + f, push[j] = push[j] - f;
    }
  }
  for (int i = 0; i < BALL_COUNT; i++) {
    if (i == grabbedBall_) continue;  // (it follows the pointer)
    vec3f &p = place_[i], &v = speed_[i];
    v = (v + push[i] * dt) * (1 - DRAG * dt);
    p = p + v * dt;
    // Not off the screen: along the edge it goes on
    const float most = larger(roam_ - NATURES[i].radius * size, 0.2f), d2 = dot(p, p);
    if (d2 > most * most) {
      const vec3f out = p * inverseSqrt(d2);
      p = out * most;
      v = v - out * larger(dot(v, out), 0);
    }
  }
}

// The grabbed ball goes where the pointer is, at the depth it has, and takes
// on the speed of that, which it keeps when it is let go
void Demo::followPointer(float dt) {
  vec3f &p = place_[grabbedBall_], &v = speed_[grabbedBall_];
  const float k = (EYE - p.z) / focal_;
  vec3f to = {(pointerX_ + grabX_ - middleX_) * k, (height_ * 0.5f - pointerY_ - grabY_) * k, p.z};
  const float most = larger(roam_ - NATURES[grabbedBall_].radius * params_[(int)Param::RADIUS], 0.2f);
  const float d2 = dot(to, to);
  if (d2 > most * most) to = to * (most * inverseSqrt(d2));
  if (dt > 0) {
    // (the mean of about the last tenth of a second)
    const vec3f now = (to - p) * (1 / dt);
    v = v + (now - v) * std::min(1.0f, dt * 10);
    const float s2 = dot(v, v);
    if (s2 > SPEED_MAX * SPEED_MAX) v = v * (SPEED_MAX * inverseSqrt(s2));
  }
  p = to;
}

void Demo::moveBalls(float dt) {
  if (grabbedBall_ >= 0) followPointer(dt);
  if (!held_ && dt > 0) {
    const int steps = (int)std::ceil(dt / STEP);
    for (int n = 0; n < steps; n++) stepBalls(dt / steps);
  }
  // As they are put: the middle is not that of the screen
  const float x0 = (middleX_ - width_ * 0.5f) / focal_ * EYE;
  for (int i = 0; i < BALL_COUNT; i++) {
    balls_[i] = {place_[i] + vec3f{x0, 0, 0}, NATURES[i].radius * params_[(int)Param::RADIUS],
                 params_[(int)Param::STRENGTH]};
  }
}

// Where the balls can be on the screen. The surface runs where the fields
// add up to 1: not beyond the distance from every ball where its own is less
// than its share of the strength of all that reach there.
Demo::Box Demo::ballsOnScreen() const {
  const float reach = params_[(int)Param::REACH], q = 1 - 1 / (reach * reach);
  Box o = {width_, height_, 0, 0};
  for (const g3::Metaball &a : balls_) {
    if (a.strength <= 0) continue;
    const float ra = a.radius * reach;
    float sum = 0;
    for (const g3::Metaball &b : balls_) {
      const vec3f d = a.center - b.center;
      const float far = ra + b.radius * reach;
      if (b.strength > 0 && dot(d, d) < far * far) sum += b.strength;
    }
    const float inside = 1 - q / std::sqrt(sum);
    if (inside <= 0) continue;  // too weak to be seen
    // (the mesh leaves the surface by a part of a cell)
    const float r = ra * std::sqrt(inside) + 0.6f * cellUsed_, depth = EYE - a.center.z;
    const float k = focal_ / depth, rk = focal_ * r / std::sqrt(larger(0.1f, depth * depth - r * r)) + 2;
    const float x = width_ * 0.5f + a.center.x * k, y = height_ * 0.5f - a.center.y * k;
    o.left = std::min(o.left, (int)(x - rk)), o.right = std::max(o.right, (int)(x + rk) + 1);
    o.top = std::min(o.top, (int)(y - rk)), o.bottom = std::max(o.bottom, (int)(y + rk) + 1);
  }
  return {std::max(0, o.left), std::max(0, o.top), std::min(width_, o.right), std::min(height_, o.bottom)};
}

void Demo::frameRect(int &left, int &top, int &right, int &bottom) {
  const bool all = controlsChanged_, rate = rateChanged_;
  controlsChanged_ = rateChanged_ = false;
  const Box now = box_, before = lastBox_;
  lastBox_ = now;
  if (all) return;  // the whole screen
  Box o = {std::min(now.left, before.left), std::min(now.top, before.top), std::max(now.right, before.right),
           std::max(now.bottom, before.bottom)};
  if (rate) {
    // The frame rate, above the middle of the balls
    o.left = std::min(o.left, (int)middleX_ - 45), o.right = std::max(o.right, (int)middleX_ + 45);
    o.top = 0, o.bottom = std::max(o.bottom, 18);
  }
  if (o.left >= o.right || o.top >= o.bottom) o = {0, 0, 1, 1};  // no ball to be seen
  left = std::max(left, o.left), top = std::max(top, o.top);
  right = std::min(right, o.right), bottom = std::min(bottom, o.bottom);
}

void Demo::update(float t) {
  countFrame(t);
  if (staleTiles_) {
    // (the renderer draws the tiles too: the frame's scene goes)
    if (rendering_) g3d_.endRender();
    rendering_ = false;
    for (int i = 0; i < BUTTON_COUNT; i++) {
      if (staleTiles_ & 1u << i) drawTile(i);
    }
    staleTiles_ = 0;
    setUpMainCamera();
  }
  if (!started_) resetBalls();
  moveBalls(started_ ? clampf(t - time_, 0, 0.1f) : 0);
  time_ = t;
  started_ = true;
  buildScene();
}

void Demo::buildScene() {
  if (rendering_) g3d_.endRender();
  const float reach = params_[(int)Param::REACH];
  // (the shaders add it to coordinates: more than an hour of it would cost
  // them precision)
  materials_.setTime(std::fmod(time_, 3600.0f));
  materials_.setBalls(balls_, BALL_COUNT, reach);
  g3d_.beginScene();
  g3d_.enableParallelLight(-LIGHT, {0.85f, 0.85f, 0.85f, 1});
  g3d_.enableEnvironmentLight({0.30f, 0.30f, 0.30f, 1});
  g3d_.translate(0, 0, -EYE);
  g3d_.setMaterial(materials_.get(material_));
  g3::MetaballParams p;
  p.cellSize = params_[(int)Param::CELL];
  p.reach = reach;
  p.flat = flat_;
  const float used = g3d_.putMetaballs(balls_, BALL_COUNT, p);
  if (used != cellUsed_) controlsChanged_ = true;  // (it is shown)
  cellUsed_ = used;
  box_ = ballsOnScreen();
  g3d_.endScene();
  g3d_.beginRender();
  rendering_ = true;
}

// White text with a shadow
static void label(g2::Graphics2D &g, int x, int y, const char *text, g2::Color c = g2::makeColor(255, 255, 255)) {
  g.setTextColor(g2::makeColor(0, 0, 0));
  g.drawString(x + 1, y + 1, text);
  g.setTextColor(c);
  g.drawString(x, y, text);
}

// Without antialiasing: the frame rate of the boards pays for each drawing
void Demo::drawSlider(g2::Graphics2D &g, int i) const {
  const Slider &s = SLIDERS[i];
  const int top = sliderTop_ + i * sliderPitch_ + sliderPitch_ / 2 - 20;
  label(g, sliderX_, top, s.name);
  // The size of the cells is what the renderer had room for
  const bool coarser = i == (int)Param::CELL && cellUsed_ > params_[i] * 1.001f;
  char text[16];
  std::snprintf(text, sizeof(text), s.format, (double)(coarser ? cellUsed_ : params_[i]));
  label(g, sliderX_ + sliderW_ - g.textMetrics(text).width, top + (sliderW_ < 90 ? 27 : 0), text,
        coarser ? g2::makeColor(255, 210, 90) : g2::makeColor(255, 255, 255));
  const int y = top + 20, x = sliderX_ + (int)((params_[i] - s.low) / (s.high - s.low) * sliderW_ + 0.5f);
  g.fillRect(sliderX_ - 1, y - 2, sliderW_ + 2, 5, GROOVE);
  g.fillRect(sliderX_, y - 1, x - sliderX_, 3, RIM);
  const int r = grabbed_ == i ? 7 : 6;
  g.fillCircle(x, y, r, GROOVE);
  g.fillCircle(x, y, r - 1, g2::makeColor(255, 255, 255));
}

void Demo::draw(g2::Graphics2D &g, int bandX, int bandY, int renderContext) {
  const g2::Surface &target = g.target();
  g.resetClipRect();
  g.setAntialias(false);
  g.setTransform(g2::affine2f::translation((float)-bandX, (float)-bandY));
  const int endX = std::min(width_, bandX + target.width);
  const int endY = std::min(height_, bandY + target.height);

  const int cell = backdrop_.cell;
  const g2::Color gray[2] = {g2::makeColor(Backdrop::DARK, Backdrop::DARK, Backdrop::DARK),
                             g2::makeColor(Backdrop::LIGHT, Backdrop::LIGHT, Backdrop::LIGHT)};
  for (int y = bandY / cell * cell; y < endY; y += cell) {
    for (int x = bandX / cell * cell; x < endX; x += cell) g.fillRect(x, y, cell, cell, gray[backdrop_.isLight(x, y)]);
  }

  g3d_.render(renderContext, (int16_t)bandX, (int16_t)bandY, (int16_t)(endX - bandX), (int16_t)(endY - bandY), target,
              0, 0);

  g.setColorKey(KEY);
  const int half = tileN_ / 2;
  for (const Button &b : buttons_) {
    if (b.y + half <= bandY || b.y - half >= endY || b.x + half <= bandX || b.x - half >= endX) continue;
    const g2::Texture tile = {g2::PixelFormat::RGB565_SWAPPED, (int16_t)tileN_, (int16_t)tileN_, (uint32_t)tileN_ * 2,
                              b.pixels};
    g.drawImage(tile, b.x - half, b.y - half);
  }
  g.clearColorKey();

  g.setFont(&g2::ShapoSansP_s12c09a01w02);
  for (int i = 0; i < PARAM_COUNT; i++) {
    const int top = sliderTop_ + i * sliderPitch_;
    if (bandX < sliderX_ * 2 + sliderW_ && top < endY && top + sliderPitch_ > bandY) drawSlider(g, i);
  }
  // The frame rate at the top, the material below the balls
  if (bandY < 18) label(g, (int)middleX_ - g.textMetrics(rate_).width / 2, 2, rate_);
  const char *const name = materialName(material_);
  if (endY > height_ - 20) label(g, (int)middleX_ - g.textMetrics(name).width / 2, height_ - 18, name);
}

}  // namespace metaball3d
