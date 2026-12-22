#ifndef DEPTH3D_DEPTH3D_HPP
#define DEPTH3D_DEPTH3D_HPP

// depth3d: a ring of standing stones on a moor, a low sun that wanders
// around the sky and the long shadows it casts, haze over the distance. Three
// buttons switch the features of the renderer that make it: the fog, the
// shadow map (a depth map drawn from the sun) and the depth of field (a
// post-process of the depth the renderer writes along with the picture).
// Depends on ShapoGFX only, built with SHAPOGFX3D_SHADER=1, SHAPOGFX3D_FOG=1,
// SHAPOGFX3D_DEPTH_OUTPUT=1 and SHAPOGFX3D_DEPTH_MAP=1.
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
// Dragging the scene turns the camera around the stones and up or down (it
// goes on circling 5 seconds after); dragging the arrow in the upper right
// corner (the sun's light seen from above, the screen's up being away from
// the camera) moves the sun, which stays where it is put.
//
// Any screen of 240 x 240 pixels or more; the scene is framed for a wide one
// and shows more of the sky on a narrow one.

#include <cstddef>
#include <cstdint>

#include "shapoco/gfx2d/graphics2d.hpp"
#include "shapoco/gfx3d/gfx3d.hpp"

#include "shading.hpp"

namespace depth3d {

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
  int mapWidth = 256, mapHeight = 176;  // texels of the shadow map
  // With the depth of field: rows of the picture drawn at once, at most 256
  // (a board's strip: the margins of the blur, 2^dofSize rows above and
  // below, are drawn twice), and the blur's size (DepthOfField::size: 1, 2
  // or 3 for a box of 4, 8 or 16 pixels)
  int depthRows = 32;
  int dofSize = 2;
  size_t arenaBytes = 96 * 1024;  // the renderer's
  int spanCapacity = 192;         // (up to 152 are used at 480 x 480)
};

struct PrismMaker;

class Demo {
 public:
  // Memory, before init(): the blocks are filled in the order given, the
  // first with what is read the most (the renderer's arena, the shadow map)
  void addMemory(void *mem, size_t bytes) { pool_.add(mem, bytes); }
  bool init(int width, int height, int renderContexts, const Options &opt = Options());

  void pointerDown(int x, int y);
  void pointerMove(int x, int y);
  void pointerUp() { drag_ = DRAG_NONE; }
  void update(float t);
  // Draw screen rows [bandY, bandY + rows) into g's target, whose first
  // pixel is the screen's (bandX, bandY)
  void draw(g2::Graphics2D &g, int bandX, int bandY, int rows, int renderContext);

  // The features: fog, shadows, depth of field
  enum Feature { FOG, SHADOW, DOF, FEATURE_COUNT };
  bool enabled(Feature f) const { return on_[f]; }
  void enable(Feature f, bool on) { on_[f] = on; }
  // Settings for tuning: the filter of the shadows' edges, the fog's
  // density, the aperture and the sharp zone of the depth of field
  void setShadowFilter(bool on) { filter_ = on; }
  void setFogDensity(float d) { fogDensity_ = d; }
  void setAperture(float a) { aperture_ = a; }
  void setZone(float z) { zone_ = z; }
  // The blur's size, up to the initial one (Options::dofSize)
  void setDofSize(int size) {
    dof_.size = size < 1 ? 1 : (size > opt_.dofSize ? opt_.dofSize : size);
    dofMargin_ = dof_.margin();
  }
  // Stop the clock of the scene at t seconds (negative: let it run): the
  // camera stays where it is
  void hold(float t) { hold_ = t; }
  // Put the camera / the sun at an azimuth and elevation (degrees, seen
  // from the center; limited as dragging limits them); the camera goes on
  // circling from there 5 seconds later, unless the scene is held
  void setCamera(float azimuthDeg, float elevationDeg);
  void setSun(float azimuthDeg, float elevationDeg);

  // Print the renderer's statistics of the frame being drawn, once it is
  void printStats() { statsWanted_ = true; }
  size_t poolLeft() const { return pool_.left(); }

 private:
  struct Button {
    int x, y, w, h;
  };
  enum Drag { DRAG_NONE, DRAG_CAMERA, DRAG_ARROW_HEAD, DRAG_ARROW_TAIL };
  bool makeStones();
  void makeStones(PrismMaker &pm);
  void moveCamera(float t, float dt, float resumedFor);
  void buildScene();
  g2::Color skyColor(int y) const;
  void drawSky(g2::Graphics2D &g, int bandX, int y0, int y1) const;
  void drawBlurred(g2::Graphics2D &g, int bandX, int bandY, int x0, int x1, int endY, int ctx);
  void drawUi(g2::Graphics2D &g) const;
  void drawArrow(g2::Graphics2D &g) const;
  void dragSun(int x, int y);

  Pool pool_;
  g3::Graphics3D g3d_;
  Options opt_;
  void *arena_ = nullptr;
  int width_ = 0, height_ = 0, contexts_ = 1;
  bool rendering_ = false, started_ = false;

  // The stones, in the world's coordinates
  g3::PackedVertex *stoneVerts_ = nullptr;
  uint16_t *stoneIndices_ = nullptr;
  int stoneVertCount_ = 0, stoneIndexCount_ = 0;
  g3::VertexBuffer stoneBuffer_ = {};
  // The ground: a large square around the eye, cut off in front of it
  static constexpr int GROUND_MAX = 10;
  g3::Vertex groundVerts_[GROUND_MAX] = {};
  uint16_t groundIndices_[GROUND_MAX] = {};
  int groundCount_ = 0;
  g3::VertexBuffer groundBuffer_ = {};

  g3::DepthMap map_;
  // The depth of field, per render context: the depth of opt_.depthRows
  // rows, the picture of the margins above and below them, the filter's
  // working memory
  g3::DepthOfField dof_;
  int dofMargin_ = 0;
  uint16_t *depth_[4] = {}, *margins_[4] = {};
  void *dofWork_[4] = {};
  float aperture_ = 0, zone_ = 0;
  float fogDensity_ = 0;
  bool filter_ = true;

  bool on_[FEATURE_COUNT] = {true, true, true};
  float hold_ = -1;
  bool statsWanted_ = false, drawn_ = false;
  float horizonY_ = 0;   // the row of the horizon
  float skyRows_ = 1;    // rows from the horizon to the deepest blue

  // The camera and the sun: angles seen from the center, radians. The
  // camera is on its round (where the scene's time puts it) until it is
  // dragged, stopped then, and resuming its round from where it was left
  // RESUME_AFTER seconds after.
  enum CameraState { CAM_ROUND, CAM_STOPPED, CAM_RESUMING };
  CameraState cam_ = CAM_ROUND;
  bool camSet_ = false;
  float stoppedAt_ = 0, sceneT_ = 0;
  float camAz_ = 0, camEl_ = 0, camDist_ = 0;
  float sunAz_ = 0, sunEl_ = 0;
  Drag drag_ = DRAG_NONE;
  int dragX_ = 0, dragY_ = 0;
  // The arrow: its circle, and its ends on the screen (the light goes from
  // the tail to the head)
  float padX_ = 0, padY_ = 0, padR_ = 1;
  float tailX_ = 0, tailY_ = 0, headX_ = 0, headY_ = 0;

  Button buttons_[FEATURE_COUNT] = {};
  float countedFrom_ = 0;
  int frames_ = 0;
  char rate_[16] = "";
};

}  // namespace depth3d

#endif
