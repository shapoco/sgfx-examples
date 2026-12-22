// depth3d behind the interface of app.hpp: the demo itself is depth3d.cpp.
//
// Commands (app::hooks.command: -x of the preview, ?x= of the web page, the
// serial console of a board):
//   fog 0|1, shadow 0|1, dof 0|1  switch a feature, as the buttons do
//   hold T                        stop the scene at T seconds (-1: run)
//   cam AZ EL, sun AZ EL          put the camera / the sun (degrees), as dragging does
//   pcf 0|1                       hard or soft edges of the shadows
//   fogd D                        the fog's density
//   aperture A, zone Z            the depth of field's aperture and sharp zone
//   dofsize N                     its blur: 1, 2, 3 for 4, 8, 16 pixels (up to the initial one)
//   stats                         print the renderer's statistics (of the next frame)

#include "app.hpp"

#include <cstdio>
#include <cstring>

#include "depth3d.hpp"
#include "pointer_events.hpp"

// Defaults of the board's config.hpp
#ifndef DEPTH3D_MAP_W
#define DEPTH3D_MAP_W 256
#endif
#ifndef DEPTH3D_MAP_H
#define DEPTH3D_MAP_H 176
#endif
#ifndef DEPTH3D_DEPTH_ROWS
#define DEPTH3D_DEPTH_ROWS 32
#endif
#ifndef DEPTH3D_DOF_SIZE
#define DEPTH3D_DOF_SIZE 2
#endif
#ifndef DEPTH3D_ARENA_BYTES
#define DEPTH3D_ARENA_BYTES (96 * 1024)
#endif
#ifndef DEPTH3D_SPAN_CAPACITY
#define DEPTH3D_SPAN_CAPACITY 192
#endif

namespace app {

namespace g2 = shapoco::gfx2d;

namespace {

depth3d::Demo demo;
bool ready = false;
PointerEvents pointerEvents;

void command(const char *line) {
  int n = 0;
  float t = 0, u = 0;
  static const char *const NAMES[] = {"fog %d", "shadow %d", "dof %d"};
  for (int i = 0; i < depth3d::Demo::FEATURE_COUNT; i++) {
    if (std::sscanf(line, NAMES[i], &n) == 1) {
      demo.enable((depth3d::Demo::Feature)i, n != 0);
      return;
    }
  }
  if (std::sscanf(line, "pcf %d", &n) == 1) {
    demo.setShadowFilter(n != 0);
  } else if (std::sscanf(line, "fogd %f", &t) == 1) {
    demo.setFogDensity(t);
  } else if (std::sscanf(line, "aperture %f", &t) == 1) {
    demo.setAperture(t);
  } else if (std::sscanf(line, "dofsize %d", &n) == 1) {
    demo.setDofSize(n);
  } else if (std::sscanf(line, "zone %f", &t) == 1) {
    demo.setZone(t);
  } else if (std::sscanf(line, "cam %f %f", &t, &u) == 2) {
    demo.setCamera(t, u);
  } else if (std::sscanf(line, "sun %f %f", &t, &u) == 2) {
    demo.setSun(t, u);
  } else if (std::sscanf(line, "hold %f", &t) == 1) {
    demo.hold(t);
  } else if (!std::strncmp(line, "stats", 5)) {
    demo.printStats();
  } else {
    std::printf("depth3d: unknown command: %s\n", line);
  }
}

}  // namespace

void setup(int width, int height) {
  void *pool = platform::alloc(POOL_BYTES, platform::Memory::FAST);
  if (pool) demo.addMemory(pool, POOL_BYTES);
#ifdef DEPTH3D_FAST2_BYTES
  // A second block of the fast memory, where it is in pieces
  demo.addMemory(platform::alloc(DEPTH3D_FAST2_BYTES, platform::Memory::FAST), DEPTH3D_FAST2_BYTES);
#endif
#ifdef DEPTH3D_FAST3_BYTES
  // And a third (a small piece: the depth of field's working memory)
  demo.addMemory(platform::alloc(DEPTH3D_FAST3_BYTES, platform::Memory::FAST), DEPTH3D_FAST3_BYTES);
#endif
#ifdef DEPTH3D_POOL2_BYTES
  // A second block, where the RAM is in pieces (or slower)
  demo.addMemory(platform::alloc(DEPTH3D_POOL2_BYTES, platform::Memory::LARGE), DEPTH3D_POOL2_BYTES);
#endif
  depth3d::Options opt;
  opt.mapWidth = DEPTH3D_MAP_W, opt.mapHeight = DEPTH3D_MAP_H;
  opt.depthRows = DEPTH3D_DEPTH_ROWS;
  opt.dofSize = DEPTH3D_DOF_SIZE;
  opt.arenaBytes = DEPTH3D_ARENA_BYTES;
  opt.spanCapacity = DEPTH3D_SPAN_CAPACITY;
  ready = pool && demo.init(width, height, DRAW_CORES, opt);
  if (!ready) {
    std::printf("depth3d: init failed (memory)\n");
    return;
  }
  std::printf("depth3d: pool left %u bytes\n", (unsigned)demo.poolLeft());
  hooks.command = command;
}

void update(const Frame &frame) {
  if (!ready) return;
  const Pointer &p = frame.pointer;
  switch (pointerEvents.next(p)) {
    case PointerEvents::DOWN: demo.pointerDown(p.x, p.y); break;
    case PointerEvents::MOVE: demo.pointerMove(p.x, p.y); break;
    case PointerEvents::UP: demo.pointerUp(); break;
    default: break;
  }
  demo.update(frame.time);
}

void draw(g2::Graphics2D &g, int y, int rows, int core) {
  if (!ready) return;
  // (the transform translates by the strip's first pixel)
  const int x = (int)-g.transform().tx;
  g.resetTransform();
  demo.draw(g, x, y, rows, core);
}

}  // namespace app
