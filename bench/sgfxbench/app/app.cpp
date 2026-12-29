// SgfxBench: runs the conditions of bench.cpp one after the other, showing the
// picture of each while it is measured, and then the table of the results.
//
// Commands (serial console, -x of the preview):
//   run      measure again (as a tap on the screen does)
//   print    print the results again
//   all      run everything before the next frame (for the preview)
//   show N   hold the picture of condition N (0 ..)

#include "app.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "bench.hpp"
#include "port.hpp"
#include "shapoco/gfx2d/fonts.hpp"
#include "shapoco/gfx2d/version.hpp"

// How the code is placed (config.hpp of a board), for the log
#ifndef BENCH_CODE_IN
#define BENCH_CODE_IN "-"
#endif

namespace {

namespace g2 = shapoco::gfx2d;

constexpr float SHOW_SECONDS = 0.5f;    // a picture before it is measured
constexpr float PRINT_SECONDS = 20.0f;  // the results are printed again

enum class State : uint8_t { FAILED, SHOW, MEASURE, HOLD, DONE };
State g_state = State::FAILED;
int g_w = 0, g_h = 0;
int g_index = 0, g_step = 0;
float g_time = 0, g_since = 0;
bool g_wasDown = false;
uint32_t g_hz = 0;
bench::Result g_results[bench::FILL_COUNT * 2];

const char *arenaName(int i) { return bench::condition(i).psramArena ? "PSRAM" : "SRAM"; }

void start(int i) {
  g_index = i;
  g_step = 0;
  g_since = g_time;
  g_state = bench::prepare(i) ? State::SHOW : State::FAILED;
}

double pixelsPerTriangle(int grid) { return (double)(g_w * g_h) / bench::triangles(grid); }

// A throughput in ktri/s; "-" when the triangles did not fit into the arena
const char *throughputText(char (&s)[16], const bench::Result &r, int grid) {
  const double v = r.triangleThroughput(grid) * 1e-3;
  std::snprintf(s, sizeof(s), v > 0 ? "%.1f" : "-", v);
  return s;
}

void printResults() {
  const int n = bench::conditionCount();
  std::printf("\nSgfxBench: ShapoGFX %s, %s, %s at %u MHz, %d core(s), %dx%d RGB565, strips of %d rows, renderer "
              "code in %s\n",
              SHAPOGFX_VERSION_STRING, app::BOARD_NAME, port::chipName(), (unsigned)((g_hz + 500000) / 1000000),
              port::cores(), g_w, g_h, bench::STRIP_ROWS, BENCH_CODE_IN);
  std::printf("Throughput by the size of the triangles, all cores, without the transfer to the panel. The rest: one "
              "core, %d triangles of %.0f pixels.\n",
              bench::TRIANGLES, pixelsPerTriangle(bench::MAIN));
  std::printf("%-6s %-12s |", "arena", "fill");
  for (int k = 0; k < bench::GRID_COUNT; k++) std::printf(" %4.0f px/tri", pixelsPerTriangle(k));
  std::printf(" | %9s %7s | %8s %9s\n", "fill rate", "cycles", "setup", "scan");
  std::printf("%-6s %-12s |", "", "");
  for (int k = 0; k < bench::GRID_COUNT; k++) std::printf(" %11s", "ktri/s");
  std::printf(" | %9s %7s | %8s %9s\n", "Mpixel/s", "/pixel", "ktri/s", "kspan/s");
  const double mhz = g_hz * 1e-6;
  for (int i = 0; i < n; i++) {
    const bench::Result &r = g_results[i];
    if (!r.done) continue;
    char t[16];
    std::printf("%-6s %-12s |", arenaName(i), bench::fillName(bench::condition(i).fill));
    for (int k = 0; k < bench::GRID_COUNT; k++) std::printf(" %11s", throughputText(t, r, k));
    std::printf(" | %9.2f %7.2f | %8.1f %9.1f%s\n", r.fillRate() * 1e-6, r.pixelUs() * mhz, r.setupRate() * 1e-3,
                r.scanRate() * 1e-3, r.ok ? "" : "  INCOMPLETE");
  }
  std::printf("csv,board,chip,mhz,cores,width,height,version,code,arena,fill,throughput_tri_s,fill_rate_px_s,"
              "setup_rate_tri_s,scan_rate_span_s,build_us,render_us,wide_us,narrow_us,frame_us,spans,crc,ok");
  for (int k = 0; k < bench::GRID_COUNT; k++) std::printf(",frame_us_%d_tri", bench::triangles(k));
  std::printf("\n");
  for (int i = 0; i < n; i++) {
    const bench::Result &r = g_results[i];
    if (!r.done) continue;
    std::printf("csv,%s,%s,%.1f,%d,%d,%d,%s,%s,%s,%s,%.0f,%.0f,%.0f,%.0f,%.1f,%.1f,%.1f,%.1f,%.1f,%d,%08x,%d",
                app::BOARD_NAME, port::chipName(), mhz, port::cores(), g_w, g_h, SHAPOGFX_VERSION_STRING,
                BENCH_CODE_IN, arenaName(i), bench::fillName(bench::condition(i).fill),
                r.triangleThroughput(bench::MAIN), r.fillRate(), r.setupRate(), r.scanRate(), r.buildUs, r.renderUs,
                r.wideUs, r.narrowUs, r.frameUs[bench::MAIN], r.spans, (unsigned)r.crc, r.ok);
    for (int k = 0; k < bench::GRID_COUNT; k++) std::printf(",%.1f", r.frameUs[k]);
    std::printf("\n");
  }
}

void step() {
  port::settle();
  bench::measure(g_step, g_results[g_index]);
  if (++g_step < bench::STEPS) return;
  if (g_index + 1 < bench::conditionCount()) {
    start(g_index + 1);
    return;
  }
  g_state = State::DONE;
  g_since = g_time;
  printResults();
}

void restart() {
  for (bench::Result &r : g_results) r = {};
  start(0);
}

void command(const char *line) {
  if (g_state == State::FAILED) return;
  if (!std::strcmp(line, "run")) {
    restart();
  } else if (!std::strcmp(line, "print")) {
    printResults();
  } else if (!std::strcmp(line, "all")) {
    restart();
    while (g_state == State::SHOW) step();
  } else if (!std::strncmp(line, "show ", 5)) {
    const int i = std::atoi(line + 5);
    if (i < 0 || i >= bench::conditionCount()) return;
    start(i);
    if (g_state == State::SHOW) g_state = State::HOLD;
  }
}

// ---------------------------------------------------------------------------

constexpr g2::Color BACK = g2::makeColor(16, 20, 32), HEAD = g2::makeColor(130, 190, 255),
                    DIM = g2::makeColor(140, 150, 170), TEXT = g2::makeColor(255, 255, 255),
                    BAD = g2::makeColor(255, 90, 90);

void text(g2::Graphics2D &g, int x, int y, g2::Color c, const char *s, bool right = false) {
  g.setTextColor(c);
  g.drawString(right ? x - g.textMetrics(s).width : x, y, s);
}

void drawTable(g2::Graphics2D &g) {
  g.clear(BACK);
  const int n = bench::conditionCount();
  const int lines = 3 + n + n / bench::FILL_COUNT;
  const int pitch = std::min(g_h / lines, 24);
  int y = (g_h - pitch * lines) / 2;
  constexpr int COLUMNS = bench::GRID_COUNT + 1;  // the throughputs, the fill rate
  const auto column = [](int k) { return g_w - 4 - (COLUMNS - 1 - k) * (g_w * 9 / 50); };  // right edge of column k
  char s[80];
  std::snprintf(s, sizeof(s), "SgfxBench %s  %s %u MHz x%d", SHAPOGFX_VERSION_STRING, port::chipName(),
                (unsigned)((g_hz + 500000) / 1000000), port::cores());
  text(g, 4, y, HEAD, s);
  y += pitch;
  text(g, 4, y, DIM, "Triangles of");
  for (int k = 0; k < COLUMNS; k++) {
    const bool rate = k == COLUMNS - 1;
    std::snprintf(s, sizeof(s), rate ? "Fill rate" : "%.0f px", rate ? 0.0 : pixelsPerTriangle(k));
    text(g, column(k), y, DIM, s, true);
    text(g, column(k), y + pitch, DIM, rate ? "Mpx/s" : "ktri/s", true);
  }
  y += pitch * 2;
  for (int i = 0; i < n; i++) {
    if (i % bench::FILL_COUNT == 0) {
      std::snprintf(s, sizeof(s), "Arena in %s", arenaName(i));
      text(g, 4, y, HEAD, s);
      g.fillRect(g.textMetrics(s).width + 10, y + pitch / 2 - 1, g_w, 1, DIM);
      y += pitch;
    }
    const bench::Result &r = g_results[i];
    text(g, 4, y, r.ok ? TEXT : BAD, bench::fillName(bench::condition(i).fill));
    char t[16];
    for (int k = 0; k < bench::GRID_COUNT && r.done; k++) text(g, column(k), y, TEXT, throughputText(t, r, k), true);
    if (r.done) {
      std::snprintf(t, sizeof(t), "%.1f", r.fillRate() * 1e-6);
      text(g, column(COLUMNS - 1), y, TEXT, t, true);
    }
    y += pitch;
  }
}

}  // namespace

void app::setup(int width, int height) {
  g_w = width;
  g_h = height;
  app::hooks.command = command;
  port::init();
  g_hz = port::cpuHz();
  if (bench::init(width, height)) start(0);
}

void app::update(const Frame &frame) {
  g_time = frame.time;
  switch (g_state) {
    case State::SHOW:
      if (g_time - g_since >= SHOW_SECONDS) g_state = State::MEASURE;
      break;
    case State::MEASURE: step(); break;
    case State::DONE:
      if (frame.pointer.down && !g_wasDown) {
        restart();
      } else if (g_time - g_since >= PRINT_SECONDS) {
        // (for a terminal that is opened later)
        g_since = g_time;
        printResults();
      }
      break;
    case State::HOLD: break;
    case State::FAILED:
      if (g_time - g_since >= 2.0f) {
        g_since = g_time;
        std::printf("bench: failed to start, see above\n");
      }
      break;
  }
  g_wasDown = frame.pointer.down;
}

void app::draw(g2::Graphics2D &g, int y, int rows, int) {
  g.setFont(&g2::ShapoSansP_s12c09a01w02);
  if (g_state == State::DONE) {
    drawTable(g);
    return;
  }
  if (g_state == State::FAILED) {
    g.clear(BACK);
    text(g, 8, 8, BAD, "SgfxBench failed to start: see the serial log");
    return;
  }
  bench::render(g.target(), 0, y, rows);
  char s[64];
  std::snprintf(s, sizeof(s), "%d/%d  %s, arena in %s", g_index + 1, bench::conditionCount(),
                bench::fillName(bench::condition(g_index).fill), arenaName(g_index));
  g.fillRect(0, 0, g.textMetrics(s).width + 12, 22, BACK);
  text(g, 6, 5, TEXT, s);
}
