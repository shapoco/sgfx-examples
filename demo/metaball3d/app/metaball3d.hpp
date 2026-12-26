#ifndef METABALL3D_METABALL3D_HPP
#define METABALL3D_METABALL3D_HPP

// metaball3d: eight balls of different sizes that attract each other, gather
// loosely in the middle and flow together (Graphics3D::putMetaballs()). They
// can be grabbed and dragged. Sliders on the left change the parameters of
// the surface, the discs on the right its material and whether it is smooth
// or made of facets. Depends on ShapoGFX only, built with SHAPOGFX3D_SHADER=1.
//
//   Demo demo;
//   demo.addMemory(pool, poolBytes);  // in up to 4 blocks
//   demo.init(w, h, arenaBytes);
//   every frame:
//     demo.pointerDown / pointerMove / pointerUp as the input arrives
//     demo.update(seconds);
//     demo.draw(g, x, y);       // the part of the screen g's target holds
//
// Laid out for a screen of 320 x 240 pixels or more, at least as wide as high.

#include "common.hpp"
#include "materials.hpp"

namespace metaball3d {

// What the sliders change
enum class Param : uint8_t { RADIUS, STRENGTH, CELL, REACH };
constexpr int PARAM_COUNT = 4;

class Demo {
 public:
  static constexpr int BALL_COUNT = 8;

  // Memory to work in, before init(): the arena in one piece, and 48 KB more
  // at 320 x 240 (more the larger the screen)
  void addMemory(void *mem, size_t bytes) { pool_.add(mem, bytes); }
  // False when the memory is too small. arenaBytes: for the renderer; where
  // it holds fewer triangles than asked for the balls get coarser.
  // renderContexts: calls of draw() that may run at the same time.
  bool init(int width, int height, size_t arenaBytes, int renderContexts = 1);

  // One pointer, in pixels of the screen
  void pointerDown(int x, int y);
  void pointerMove(int x, int y);
  void pointerUp() {
    if (grabbed_ >= 0) controlsChanged_ = true;  // (the grabbed knob is larger)
    grabbed_ = grabbedBall_ = -1;
  }

  // Advance to time t (seconds, increasing) and build the scene
  void update(float t);
  // Draw the part of the screen that g's target holds: its first pixel is
  // the screen's (bandX, bandY). The target is RGB565_SWAPPED or RGB565.
  void draw(g2::Graphics2D &g, int bandX, int bandY, int renderContext = 0);
  // What can differ from the frame before, after update(): columns [left,
  // right) of rows [top, bottom), which come in as the whole screen. That is
  // where the balls are and were, unless a control or the frame rate changed.
  void frameRect(int &left, int &top, int &right, int &bottom);

  void select(MaterialId m);
  void setFlat(bool flat);
  void setParam(Param p, float value);
  // Hold the balls where they are t seconds after the start (when nobody
  // touches them; the same on every device); negative: let them go on
  void hold(float t);
  g3::Stats stats() const { return g3d_.getStats(); }
  float cellSize() const { return cellUsed_; }  // of the frame
  const char *frameRate() const { return rate_; }  // as it is shown
  size_t poolLeft() const { return pool_.left(); }

 private:
  // A button is a disc with a ring around it; the rest of its tile is
  // transparent
  struct Button {
    int x, y;  // center
    uint16_t *pixels;
  };
  static constexpr int BUTTON_COUNT = MATERIAL_COUNT + 2;  // and smooth, flat
  struct Box {
    int left, top, right, bottom;
  };

  void layout();
  bool makeTiles();
  void drawTile(int i);
  bool isSelected(int button) const;
  void setUpCamera(int w, int h, float halfHeight);
  void setUpMainCamera();
  void resetBalls();
  void stepBalls(float dt);
  void moveBalls(float dt);
  void followPointer(float dt);
  int ballAt(int x, int y) const;
  Box ballsOnScreen() const;
  void buildScene();
  void drawSlider(g2::Graphics2D &g, int i) const;
  void slide(int x);
  void countFrame(float t);

  Pool pool_;
  void *arena_ = nullptr;
  size_t arenaBytes_ = 0;
  int contexts_ = 1;
  g3::Graphics3D g3d_;
  Materials materials_;
  Backdrop backdrop_;

  int width_ = 0, height_ = 0;
  float focal_ = 0;                          // pixels
  float middleX_ = 0;                        // of the balls on the screen, pixels
  float roam_ = 0;                           // no part of a ball goes further from there, units
  int buttonR_ = 0, tileN_ = 0;              // the disc's radius, the tile's side
  int sliderX_ = 0, sliderW_ = 0, sliderPitch_ = 0, sliderTop_ = 0;
  uint32_t staleTiles_ = 0;  // a bit per tile to draw anew
  void *arena2d_ = nullptr;  // of the 2D context that draws the rings
  size_t arena2dBytes_ = 0;
  Button buttons_[BUTTON_COUNT] = {};

  MaterialId material_ = MaterialId::WATER;
  bool flat_ = false;
  float params_[PARAM_COUNT];
  float cellUsed_ = 0;
  // The balls: their places and speeds (units per second), from the middle
  vec3f place_[BALL_COUNT] = {}, speed_[BALL_COUNT] = {};
  float stirred_ = 0;  // seconds they have moved for
  g3::Metaball balls_[BALL_COUNT];  // as they are put

  int grabbed_ = -1;                 // the slider
  int grabbedBall_ = -1;
  int pointerX_ = 0, pointerY_ = 0;  // of the pointer that holds the ball
  float grabX_ = 0, grabY_ = 0;      // from it to the ball's center, pixels
  float time_ = 0;
  bool held_ = false;
  bool started_ = false, rendering_ = false;
  bool controlsChanged_ = true, rateChanged_ = false;
  Box box_ = {}, lastBox_ = {};  // frameRect()
  float countedFrom_ = 0;        // the frame rate: frames since then
  int frames_ = 0;
  char rate_[16] = "";  // as it is shown
};

}  // namespace metaball3d

#endif
