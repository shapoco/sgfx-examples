// metaball3d behind the interface of app.hpp: the demo itself is
// metaball3d.cpp.
//
// Commands (app::hooks.command: -x of the preview, ?x= of the web page, the
// serial console of a board):
//   material N   0 to 7, as on the buttons
//   flat N       1: facets, 0: smooth
//   radius X, strength X, cell X, reach X   as the sliders
//   hold T       hold the balls where they are T seconds after the start;
//                negative: let them go on
//   stats        print the renderer's statistics

#include "app.hpp"

#include <cstdio>
#include <cstring>

#include "metaball3d.hpp"
#include "pointer_events.hpp"

namespace app {

namespace g2 = shapoco::gfx2d;

namespace {

metaball3d::Demo demo;
bool ready = false;
PointerEvents pointerEvents;

void command(const char *line) {
  using metaball3d::Param;
  int n = 0;
  float x = 0;
  if (std::sscanf(line, "material %d", &n) == 1 && n >= 0 && n < metaball3d::MATERIAL_COUNT) {
    demo.select((metaball3d::MaterialId)n);
  } else if (std::sscanf(line, "flat %d", &n) == 1) {
    demo.setFlat(n != 0);
  } else if (std::sscanf(line, "radius %f", &x) == 1) {
    demo.setParam(Param::RADIUS, x);
  } else if (std::sscanf(line, "strength %f", &x) == 1) {
    demo.setParam(Param::STRENGTH, x);
  } else if (std::sscanf(line, "cell %f", &x) == 1) {
    demo.setParam(Param::CELL, x);
  } else if (std::sscanf(line, "reach %f", &x) == 1) {
    demo.setParam(Param::REACH, x);
  } else if (std::sscanf(line, "hold %f", &x) == 1) {
    demo.hold(x);
  } else if (!std::strncmp(line, "stats", 5)) {
    const auto st = demo.stats();
    std::printf("metaball3d: %s, cell %.3f, triangles %d (%u of %u bytes), spans %d / %d, dropped %d + %d, pool left %u\n",
                demo.frameRate(), (double)demo.cellSize(), st.triCount, (unsigned)st.triBytes, (unsigned)st.triBytesTotal, st.spanPeak,
                st.spanCapacity, st.triDropped, st.spanDropped, (unsigned)demo.poolLeft());
  } else {
    std::printf("metaball3d: unknown command: %s\n", line);
  }
}

// Only where the balls are changes with every frame
void frameRect(int &left, int &top, int &right, int &bottom) {
  if (ready) demo.frameRect(left, top, right, bottom);
}

}  // namespace

void setup(int width, int height) {
  void *pool = platform::alloc(POOL_BYTES, platform::Memory::FAST);
  if (pool) demo.addMemory(pool, POOL_BYTES);
#ifdef METABALL3D_POOL2_BYTES
  // A second block, where the RAM is in pieces
  demo.addMemory(platform::alloc(METABALL3D_POOL2_BYTES, platform::Memory::FAST), METABALL3D_POOL2_BYTES);
#endif
  ready = pool && demo.init(width, height, ARENA_BYTES, DRAW_CORES);
  if (!ready) {
    std::printf("metaball3d: init failed (memory)\n");
    return;
  }
  std::printf("metaball3d: pool left %u bytes\n", (unsigned)demo.poolLeft());
  hooks.command = command;
  hooks.frameRect = frameRect;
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
  (void)rows;
  if (!ready) return;
  // (the transform translates by the strip's first pixel; the demo places
  // itself by that)
  const int x = (int)-g.transform().tx;
  g.resetTransform();
  demo.draw(g, x, y, core);
}

}  // namespace app
