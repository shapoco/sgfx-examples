// rig3d behind the interface of app.hpp: the demo itself is rig3d.cpp.
//
// Commands (app::hooks.command: -x of the preview, ?x= of the web page, the
// serial console of a board):
//   tap X Y, dtap X Y      a tap / a double tap at (X, Y) of the screen
//   go X Z [run]           send the cat to (X, Z) of the floor or of a box's top (m)
//   wander 0|1             the cat wanders about when left alone, or not
//   hold T                 stop the scene at T seconds (-1: run)
//   cam AZ EL              put the camera (degrees), as dragging does
//   stats                  print the renderer's statistics (of the next frame)

#include "app.hpp"

#include <cstdio>
#include <cstring>

#include "pointer_events.hpp"
#include "rig3d.hpp"

// Defaults of the board's config.hpp
#ifndef RIG3D_ARENA_BYTES
#define RIG3D_ARENA_BYTES (64 * 1024)
#endif
#ifndef RIG3D_SPAN_CAPACITY
#define RIG3D_SPAN_CAPACITY 128
#endif

namespace app {

namespace g2 = shapoco::gfx2d;

namespace {

rig3d::Demo demo;
bool ready = false;
PointerEvents pointerEvents;

void command(const char *line) {
  int n = 0, x = 0, y = 0;
  float t = 0, u = 0;
  char word[8] = "";
  if (std::sscanf(line, "tap %d %d", &x, &y) == 2) {
    demo.tap(x, y, false);
  } else if (std::sscanf(line, "dtap %d %d", &x, &y) == 2) {
    demo.tap(x, y, true);
  } else if ((n = std::sscanf(line, "go %f %f %7s", &t, &u, word)) >= 2) {
    demo.goTo(t, u, n == 3 && !std::strcmp(word, "run"));
  } else if (std::sscanf(line, "wander %d", &n) == 1) {
    demo.setWander(n != 0);
  } else if (std::sscanf(line, "cam %f %f", &t, &u) == 2) {
    demo.setCamera(t, u);
  } else if (std::sscanf(line, "hold %f", &t) == 1) {
    demo.hold(t);
  } else if (!std::strncmp(line, "stats", 5)) {
    demo.printStats();
  } else {
    std::printf("rig3d: unknown command: %s\n", line);
  }
}

}  // namespace

void setup(int width, int height) {
  void *pool = platform::alloc(POOL_BYTES, platform::Memory::FAST);
  if (pool) demo.addMemory(pool, POOL_BYTES);
#ifdef RIG3D_POOL2_BYTES
  // A second block, where the RAM is in pieces
  demo.addMemory(platform::alloc(RIG3D_POOL2_BYTES, platform::Memory::FAST), RIG3D_POOL2_BYTES);
#endif
  rig3d::Options opt;
  opt.arenaBytes = RIG3D_ARENA_BYTES;
  opt.spanCapacity = RIG3D_SPAN_CAPACITY;
  ready = pool && demo.init(width, height, DRAW_CORES, opt);
  if (!ready) {
    std::printf("rig3d: init failed (memory)\n");
    return;
  }
  std::printf("rig3d: pool left %u bytes\n", (unsigned)demo.poolLeft());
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
