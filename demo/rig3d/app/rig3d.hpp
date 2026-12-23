#ifndef RIG3D_RIG3D_HPP
#define RIG3D_RIG3D_HPP

// rig3d: a cat on a square floor with a few boxes on it. The cat is a
// skinned mesh posed by shapoco::gfx3d::rig from the motions of its glTF
// file (idle, walk, run, jump, air, land, drop), crossfaded into each other,
// with its spine and tail bent by code where it turns. Depends on ShapoGFX
// only, built with SHAPOGFX3D_SKIN=1.
//
//   Demo demo;
//   demo.addMemory(pool, poolBytes);  // in up to 4 blocks
//   demo.init(w, h, contexts);
//   every frame:
//     demo.pointerDown(x, y) / pointerMove(x, y) / pointerUp() as the
//     screen is touched, dragged and released
//     demo.update(seconds);
//     demo.draw(g, bandX, bandY, rows, context);  // per band of rows
//
// A tap on the floor or on the top of a box sends the cat there, walking; a
// double tap, running. A box is jumped onto from the floor, the floor
// reached from a box by jumping down. Something in the way stops the cat
// (it does not look for a way around). Dragging turns the camera around the
// cat and up or down. Left alone, the cat wanders about by itself.
//
// Any screen of 240 x 180 pixels or more, upright or wide.

#include <cstddef>
#include <cstdint>

#include "shapoco/gfx2d/graphics2d.hpp"
#include "shapoco/gfx3d/gfx3d.hpp"
#include "shapoco/gfx3d/rig.hpp"

namespace rig3d {

namespace g2 = shapoco::gfx2d;
namespace g3 = shapoco::gfx3d;
using g3::mat4f;
using g3::vec3f;

class Pool {
 public:
  static constexpr int BLOCKS = 4;
  void add(void *mem, size_t bytes) {
    if (!mem || count_ == BLOCKS) return;
    uint8_t *const end = (uint8_t *)mem + bytes;
    blocks_[count_++] = {(uint8_t *)(((uintptr_t)mem + 15) & ~(uintptr_t)15), end};
  }
  // From the first block it fits into; nullptr when there is none
  template <class T>
  T *take(size_t count) {
    const size_t bytes = (sizeof(T) * count + 15) & ~(size_t)15;
    for (int i = 0; i < count_; i++) {
      Block &b = blocks_[i];
      if (b.left() < bytes) continue;
      T *p = (T *)b.next;
      b.next += bytes;
      return p;
    }
    return nullptr;
  }
  size_t left() const {
    size_t sum = 0;
    for (int i = 0; i < count_; i++) sum += blocks_[i].left();
    return sum;
  }

 private:
  struct Block {
    uint8_t *next, *end;
    size_t left() const { return next < end ? (size_t)(end - next) : 0; }
  };
  Block blocks_[BLOCKS] = {};
  int count_ = 0;
};

struct Options {
  size_t arenaBytes = 64 * 1024;  // the renderer's
  int spanCapacity = 128;         // (up to 66 are used at 480 x 480)
};

class Demo {
 public:
  // Memory, before init(): the blocks are filled in the order given, the
  // first with what is read the most (the renderer's arena)
  void addMemory(void *mem, size_t bytes) { pool_.add(mem, bytes); }
  bool init(int width, int height, int renderContexts, const Options &opt = Options());

  void pointerDown(int x, int y);
  void pointerMove(int x, int y);
  void pointerUp();
  void update(float t);
  // Draw screen rows [bandY, bandY + rows) into g's target, whose first
  // pixel is the screen's (bandX, bandY)
  void draw(g2::Graphics2D &g, int bandX, int bandY, int rows, int renderContext);

  // As a tap at (x, y) of the screen; run: as a double tap
  void tap(int x, int y, bool run);
  // Send the cat to (x, z) of the floor, or of the top of the box there
  void goTo(float x, float z, bool run);
  // The cat wanders about when it has been left alone for a while (on by
  // default)
  void setWander(bool on) { wander_ = on; }
  // Stop the clock of the scene at t seconds (negative: let it run)
  void hold(float t) { hold_ = t; }
  // Put the camera at an azimuth and elevation (degrees, seen from the cat)
  void setCamera(float azimuthDeg, float elevationDeg);

  // Print the renderer's statistics of the frame being drawn, once it is
  void printStats() { statsWanted_ = true; }
  size_t poolLeft() const { return pool_.left(); }

  // The floor: a square of FLOOR_HALF * 2 meters around the origin, y = 0
  static constexpr float FLOOR_HALF = 1.5f;
  struct Box {
    float x0, z0, x1, z1, h;  // its footprint and its height (m)
    g2::Color color;
  };
  static constexpr int BOX_COUNT = 4;

 private:
  // What the cat is doing
  enum Phase : uint8_t {
    STAND,  // nothing to do
    MOVE,   // walking or running to legTo_
    FACE,   // turning on the spot to legFace_, then a leap
    LEAP,   // jumping up or down: crouch, flight, landing
  };
  // A leap from where the cat stands to `to` on `surface`
  struct Leap {
    vec3f from, to;     // (y: of the surfaces)
    int surface;        // -1: the floor
    bool up;            // jump (up) or drop (down)
    float vy, flight;   // the vertical speed at the push-off (m/s), the time in the air
  };

  bool makeField();
  void buildScene();
  vec3f camTarget() const;
  vec3f aimCamera();
  void drawUi(g2::Graphics2D &g) const;

  // The cat
  void simulate(float dt);
  void plan();
  void steer(float dt);
  void leap(float dt);
  void startLeap();
  void poseCat(float dt);
  bool walkable(const vec3f &q, int surface) const;
  bool clearWay(const vec3f &a, const vec3f &b, int surface) const;
  int boxInWay(const vec3f &a, const vec3f &b) const;
  int surfaceAt(float x, float z) const;
  float surfaceY(int surface) const { return surface < 0 ? 0 : BOXES[surface].h; }
  bool planJumpUp(int box);
  bool planDrop(const vec3f &toward);
  void wanderOn(float dt);
  bool pick(int x, int y, int &surface, vec3f &at) const;
  void putShadow();
  void putMarker();

  static const Box BOXES[BOX_COUNT];

  Pool pool_;
  g3::Graphics3D g3d_;
  Options opt_;
  void *arena_ = nullptr;
  int width_ = 0, height_ = 0, contexts_ = 1;
  bool rendering_ = false, started_ = false;

  // The floor and the boxes, in the world's coordinates
  g3::Vertex *fieldVerts_ = nullptr;
  uint16_t *fieldIndices_ = nullptr;
  int fieldVertCount_ = 0, fieldIndexCount_ = 0;
  g3::VertexBuffer fieldBuffer_ = {};
  // The cat's shadow (a blob, cut to the surface it falls on) and the ring
  // where a tap sent the cat
  static constexpr int SHADOW_SIDES = 16, SHADOW_MAX = SHADOW_SIDES + 8;
  g3::Vertex shadowVerts_[SHADOW_MAX] = {};
  uint16_t shadowIndices_[SHADOW_MAX] = {};
  int shadowCount_ = 0;
  g3::VertexBuffer shadowBuffer_ = {};
  static constexpr int RING_SIDES = 20;
  g3::Vertex ringVerts_[RING_SIDES * 2 + 2] = {};
  uint16_t ringIndices_[RING_SIDES * 2 + 2] = {};
  g3::VertexBuffer ringBuffer_ = {};
  float ringAge_ = 1e9f;  // seconds since the tap
  int ringSurface_ = -1;
  vec3f ringAt_ = {0, 0, 0};

  // The cat: where it stands (x, z on its surface; y while it leaps), where
  // it faces (yaw, radians, 0: +Z) and how fast it goes and turns
  g3::rig::Instance cat_;
  vec3f pos_ = {0, 0, 0};
  float yaw_ = 0, speed_ = 0, turnRate_ = 0;
  int surface_ = -1;  // -1: the floor, else a box
  Phase phase_ = STAND;
  // Where it was sent (by a tap or by wandering), and how
  bool hasGoal_ = false, run_ = false;
  int goalSurface_ = -1;
  vec3f goal_ = {0, 0, 0};
  // The leg under way: walking to legTo_, then turning to legFace_ and
  // leaping (legLeaps_, the leap in leap_) or not
  vec3f legTo_ = {0, 0, 0};
  float legFace_ = 0;
  bool legLeaps_ = false;
  Leap leap_ = {};
  float leapT_ = 0;  // seconds since the leap began
  // The motions: the phase of the gait (cycles), the clock of the idle
  // motion, how much the cat moves (0: idle, 1: walking or running), how
  // much of that is running, how much of the pose is the leap's, how far
  // the body bends
  float gait_ = 0, idleT_ = 0, moving_ = 0, running_ = 0, leaping_ = 0, bend_ = 0;
  // The bend's axis in the spine's and the tail's own spaces: the world's up
  // in the bind pose; the roll's axis of the hips
  vec3f bendAxis_[9] = {};
  vec3f rollAxis_ = {0, 0, 1};
  // Wandering: seconds since anyone touched the screen, a random generator
  bool wander_ = true;
  float alone_ = 0, standing_ = 0;
  uint32_t random_ = 12345;

  // The camera: around a point that follows the cat
  float camAz_ = 0, camEl_ = 0, camDist_ = 0;
  vec3f camAt_ = {0, 0, 0};
  float fovY_ = 1;
  mat4f viewProj_ = mat4f::identity();
  float hold_ = -1, sceneT_ = 0, now_ = 0;

  // The pointer: a tap is a touch that hardly moves; a drag turns the camera
  bool down_ = false, dragging_ = false;
  int downX_ = 0, downY_ = 0, lastX_ = 0, lastY_ = 0;
  float lastTapT_ = -1;
  int lastTapX_ = 0, lastTapY_ = 0;

  bool statsWanted_ = false, drawn_ = false;
  float countedFrom_ = 0;
  int frames_ = 0;
  char rate_[16] = "";
};

}  // namespace rig3d

#endif
