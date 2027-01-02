# Working in this project (for coding agents)

A ShapoGFX application for the **Pimoroni PicoSystem** (RP2040: two Cortex-M0+ cores
without FPU, 264 KB RAM, 16 MB flash; 240x240 ST7789 panel on SPI; D-pad and A / B / X / Y
buttons; no touch), Pico SDK 2.3 (the PicoSystem SDK is not used). It started as a copy
of `starter/picosystem` of [sgfx-examples](https://github.com/shapoco/sgfx-examples),
whose sample application (a turning cube under a clock) is to be replaced. Once the
project is something else, rewrite `README.md` and the first paragraph of this file to
describe it.

Read `$SHAPOGFX_PATH/AGENTS.md` first: what the library can and cannot do, where its
documentation is, and recipes. `SHAPOGFX_PATH` must point at a clone of
https://github.com/shapoco/shapo-gfx.

## Layout

| Path | What | Edit? |
|---|---|---|
| `app/` | The application: everything that is drawn. ShapoGFX and standard C++ only. Every `.cpp` here is built for the board and for the preview. | **Yes, this is the work** |
| `app/app.hpp` | The three entry points (`setup`, `update`, `draw`), the optional ones (`app::hooks`) and what the app may ask of the platform | Extend as needed |
| `app/config.hpp` | `DRAW_CORES` and `STRIP_ROWS`; optionally the board options below | To tune |
| `main/main.cpp` | Entry point on the board. Board-only services (timers, the piezo, the LED, setting the clock) start here. | When the app needs such services |
| `host/main.cpp` | Entry point of the preview on the PC | When `app.hpp` gains platform functions or inputs |
| `web/` | The same application for a browser (`make -C web`, needs Emscripten): `web/site/` is a page that runs it. `make -C web check` runs it in Node. | No (`web/Makefile` for ShapoGFX options) |
| `board/` | Clock, panel output, buttons, frame loop | No |
| `CMakeLists.txt`, `host/CMakeLists.txt` | Build files; the options of ShapoGFX, kept in step with each other | For ShapoGFX options, SDK libraries |

## Loop

1. Write the application in `app/`.
2. `./preview.sh -t 5 out.png` builds it for the PC and writes the frame at 5 seconds.
   **Open the PNG and look at it.** `./preview.sh -n 4 -i 2 out.png` writes four frames
   2 seconds apart (`-g 2` puts them on one sheet, two per row; `-a` makes one animated PNG); `-p X,Y` holds a touch down, `-b LA` buttons; `-c 2026-12-19T21:00` sets the clock. `-z WxH` sets another screen size, `-x 'LINE'` sends a line to `app::hooks.command`, `-o X,Y` is a mouse hovering.
   Repeat until the picture is right. When the screen depends on data (weather, sensor
   values), add options to `host/main.cpp` that feed sample data, and look at each case.
   The preview is built with the board's fixed-point 3D options, so it shows the
   board's pixels.
3. `./build.sh` builds the firmware, `build/app.uf2` and `build/app.elf` (Pico SDK from
   `$PICO_SDK_PATH`, default `~/pico/pico-sdk`; `arm-none-eabi-gcc` and Ninja from the
   PATH). Use the script, not plain `cmake --build build`: it configures first, which is
   what picks a newly added source file up. Arguments go to cmake (`./build.sh -DBOARD_BACKLIGHT=100`).
4. `./run.sh` builds and writes `build/app.elf` through a CMSIS-DAP debug probe
   (Debugprobe) on the SWD pins with OpenOCD. `./monitor.sh [SECONDS]` shows the log
   (SEGGER RTT through the same probe): frames per second and the time per frame every
   5 seconds, plus what the app prints. Without a probe: hold X while switching the
   PicoSystem on and copy `build/app.uf2` to the drive that appears; there is then no
   log (the firmware has no stdio over USB).

If no board is attached, stop after step 3 and say that the firmware was built but
not run.

The preview does not show what fails on the board alone: whether the heap holds the
strip buffers and arenas (the figures under "Rules of the application code"), the frame rate, what
runs from flash and what from RAM. After the first run on the board read the log.

## Rules of the application code

- `app::update()` runs once per frame; `app::draw()` runs once per **strip** (30 times
  per frame with 8 rows), each time clipped to other rows. Compute in `update()`,
  only read in `draw()`. Drawing calls take screen coordinates.
  Whatever `draw()` does costs once per strip: skip groups of calls whose bounding
  box misses the rows `[y, y + rows)`, and draw a panel that rarely changes (text,
  icons, translucent boxes) into an off-screen `ARGB4444` surface when it changes,
  then `drawImage()` that in `draw()`. Clear such a surface to the panel's color with
  alpha 0, not to `TRANSPARENT`, or its translucent parts come out darkened
  (`$SHAPOGFX_PATH/docsrc/en/gfx2d/surface.rst`, "Caching a translucent overlay").
- No `malloc` / `new` per frame. Take memory once in `app::setup()` with
  `platform::alloc()`. This board has one kind of RAM: `Memory::FAST` and
  `Memory::LARGE` come from the same heap, and there is no PSRAM for big buffers.
  **RAM is the scarce resource.** Budget (from the linker map of this starter, not
  measured on the board): of the 264 KB, the program's data and the code kept in RAM
  take 76 KB (48 KB of it the 3D renderer's code, see `BOARD_CODE_IN_RAM` in
  `board/CMakeLists.txt`) and the two stacks 8 KB, which leaves a heap of 180 KB. The
  board takes 23 KB of it for the strips (6 strips of 8 rows) and 37 KB for the two 2D
  contexts, so about 120 KB are free when `setup()` runs; the sample's 3D arena takes
  48 KB of that (it uses about 26 KB of the arena in the preview: the statistics it
  prints tell). A
  full-screen off-screen surface in a 16-bit format is 115 KB: there is room for one at
  most, and none beside a 3D scene.
- Keep `app/` free of Pico SDK headers, or the preview stops building. What the
  app needs from the board (sensor values, settings) goes through
  functions declared in `app.hpp`: the app declares e.g.
  `void app::setBattery(const Battery &)`, `main/` calls it when new data
  arrived, and `host/main.cpp` calls it with sample data so that the preview shows the
  same screens. Copy the data with interrupts off or swap a pointer; `draw()` may be running.
- Wall-clock time: `platform::localTime()`, not `std::time()`. It is false until the
  clock is set, so draw something sensible for that case. This starter has no clock
  source (no network, and nothing sets the clock at power-up): the C library's
  clock counts from 1970 at power-up, and `localTime()` stays false unless `main/` sets
  the clock with `settimeofday()` (from a time the user enters with the buttons) and
  the time zone (`setenv("TZ", "JST-9", 1); tzset();`); in the preview, `-c` chooses
  the moment (`-c unset` shows the screen without a clock).
- Board services start in `startServices()` of `main/main.cpp`, which runs after the
  board is up (`board::run()` never returns, so code after it never runs). There is no
  operating system and no tasks: use the SDK's timers and interrupts, and return at once.
- Assets are converted at build time with the tools in `$SHAPOGFX_PATH/bin`
  (`img2cpp`, `gltf2cpp`, `svg2cpp`). Put sources and a script that regenerates the
  headers in `assets/`, and the generated files in `app/gen/`. A generated header
  defines its data (`static const`): include each from exactly one `.cpp`
  (an `assets.cpp` that exposes pointers), or the data is in flash once per includer.
- Both builds compile every `.cpp` directly in `app/` (not in subdirectories), so
  generated headers in `app/gen/` are only compiled where they are included.
- Fonts: `$SHAPOGFX_PATH/bin/font2cpp --size 18 --size 32 --name Jp --chars-from
  'app/*.cpp' Font.ttf app/gen/font_jp.hpp` converts a TTF for exactly the characters
  the sources contain (plus ASCII); include the header wherever text is drawn and
  `g.setFont(&fonts::Jp32)`. It needs Node.js (it runs `lv_font_conv` through `npx`).
  Run it again when the strings change; text that arrives at run time needs its
  characters named with `--chars` or `--range`, and a full CJK range is megabytes.
- Placing text: `g.setTextAlign(TextAlign::CENTER)` or `RIGHT` makes `drawString(x, y,
  ...)` center each line on `x` or end it there. The line box of a font is taller
  than its letters; to center vertically or to fit a box, use the ink box of
  `g.textMetrics(str)` (`inkX`, `inkY`, `inkWidth`, `inkHeight`).
- Flash budget: a full-screen 240x240 picture in a 16-bit format is 115 KB. The flash
  is 16 MB (the SDK's board definition, `pimoroni_picosystem.h`) and has no partition
  table: the program may use all of it. This starter's image is 229 KB. Data in flash
  is read through a 16 KB cache; see "Things that go wrong" for textures.
- Input: this board has buttons and no touch panel (`Frame::pointer.down` is always
  false). `Frame::buttons` has `BUTTON_UP`, `BUTTON_DOWN`, `BUTTON_LEFT`,
  `BUTTON_RIGHT`, `BUTTON_A`, `BUTTON_B`, `BUTTON_X` and `BUTTON_Y` while they are held,
  read once per frame and not debounced: keep the previous value to find presses.
- With `DRAW_CORES = 2` in `app/config.hpp` (the default here: the frame loop of this
  board is built for two cores), `draw()` runs on both cores at once: per-core
  state must be indexed by `core`, and a `Graphics3D` needs
  `Config::renderContexts = 2`. `DRAW_CORES = 1` leaves core 1 to the application.

## What the board layer does with `app::hooks` and `config.hpp`

- `hooks.command`: lines typed into `monitor.sh` (they reach the board through the
  probe as RTT input; there is no other console) are read without blocking, between
  frames, and passed without their line end (255 characters at most). Read only when
  the hook is set. Not tried on the board as of 2026-12-19.
- `hooks.present`: called right after `update()`. The frame loop does not run
  `update()` while the other core draws, so the hook gains nothing here.
- `hooks.frameRect`: only the rectangle it returns is drawn and sent (narrower strips, transform translated by `(-left, -y)`).
- `hooks.beginStream` / `drawStream`: when `beginStream()` returns true each drawing
  core calls `drawStream()` once instead of `draw()` per strip
  (`Graphics3D::beginStream()` on the board's `StripQueue`).
- `platform::drawFrame()` draws and sends a frame on core 0 from inside `setup()`.
- `#define APP_CONFIG_BUTTONS_TAP 1` in `app/config.hpp` (read by `main/main.cpp`):
  while any button is held, `Frame::pointer` is down at the center of the screen, for
  applications written for a touch panel that only need a tap.
- `#define APP_CONFIG_ARENA2D_BYTES n` in `app/config.hpp`: the size of each core's 2D
  arena (default: the state stack plus 16 KB of scratch memory, as in the preview:
  37 KB for two cores). A smaller one, or a negative number for none, frees RAM; text,
  rectangles and images still draw, polygons with many edges and rotated rounded
  rectangles fall back to slower or coarser code, and without an arena `pushState()`
  does nothing.

## Options of ShapoGFX

Options are set in two places that must agree: `CMakeLists.txt` (board) and
`host/CMakeLists.txt` (preview), both as
`set(SHAPOGFX... 1 CACHE STRING "" FORCE)` before `add_subdirectory` (the names are in
`$SHAPOGFX_PATH/CMakeLists.txt` and in "Compile-time options" of
`$SHAPOGFX_PATH/docsrc/en/intro/getting_started.rst`). For example, custom shaders need
`set(SHAPOGFX3D_SHADER 1 CACHE STRING "" FORCE)` in both. Never pass `-D` through
`CMAKE_CXX_FLAGS`: on the Pico SDK that replaces the CPU flags. Delete `build/` and
`build_host/` if a changed option does not seem to arrive.

This starter sets `SHAPOGFX3D_FIXED_POINT=1` (the vertex stage and the triangle setup
in integers, because the core has no FPU), `SHAPOGFX3D_COMPACT_RECORDS=2` (smaller
triangle records, so the arena holds more) and `SHAPOGFX2D_FIXED_POINT=1` (the setup of
transformed images in integers; the library's default without an FPU, written out for
the preview). The API stays float; only the numbers of a
custom vertex shader become `scalar` (16.16 fixed point, see
`$SHAPOGFX_PATH/docsrc/en/gfx3d/shader.rst`).

## Things that go wrong on this board

- **Nothing here was run on the board from this starter** as of 2026-12-19: it builds,
  and `board/` is the panel, button and frame loop code of ShapoGFX 1.26.0's
  `example/picosystem/demo3d/`, which ran on this board. Say that yours is untested
  unless it ran on the board.
- **No network**, and no USB in the firmware: the log (and the console input of
  `hooks.command`) exists only through a debug probe (RTT). `monitor.sh` gives OpenOCD 3 seconds to find the RTT block before it
  reads.
- **No FPU.** Every float operation is a call into the ROM. The 3D renderer and the 2D
  image setup work in integers here, but what the application computes in float per
  frame (`sinf`, matrices, per-vertex work) is slow: keep it small, and use tables or
  integers for more. Never compute in float per pixel or per row in `draw()`.
- **Expect far lower frame rates than on the other boards**: the scenes of the
  library's demo3d ran at 11 to 16 frames per second on this board with both cores.
  Budget triangles and overdraw accordingly.
- **Out of memory is quiet**: `platform::alloc()` returns `nullptr` and prints
  `board: N bytes did not fit`; check the result. If the board's own buffers do not
  fit, it prints `board: ... did not fit` every 2 seconds and the screen stays black.
  To make room: `STRIP_ROWS = 4` (12 KB less), `DRAW_CORES = 1` (one 2D context of
  18 KB less), a smaller 3D arena, or `./build.sh -DBOARD_CODE_IN_RAM=` (48 KB more
  heap; the renderer's scene build then runs from flash, which took twice as long in
  the library's demo3d).
- **The stacks are 4 KB per core** (`PICO_STACK_SIZE` in `board/CMakeLists.txt`). No
  local arrays beyond a few hundred bytes in `update()` / `draw()`, no deep
  recursion. Whether the sample's 2D text effects stay within them was not checked on
  the board.
- **There is no watchdog and no fault report**: a crash or an endless loop freezes the
  picture. The log's last line and a debugger on the probe are what there is.
- **The board glue owns** SPI0 with GP4..7 and GP9 (panel), the PWM slice of GP12 (backlight),
  GP16..23 (buttons), one DMA channel with `DMA_IRQ_0` and the multicore FIFO (with two
  drawing cores). It drives the RGB LED (GP13..15) and the piezo (GP11) low at start;
  `main/` may take them over. ShapoGFX uses the SIO interpolators (`interp0` /
  `interp1`) of the core it draws on: do not use them in an interrupt handler.
- **The clock is raised** to 250 MHz at 1.20 V, as the PicoSystem SDK runs the board,
  with `clk_peri` at the same frequency. `set_sys_clock_khz()` moves `clk_peri` to the
  48 MHz USB PLL (the board code puts it back): do not change the system clock again.
- **Code and data in flash go through a 16 KB cache** shared by both cores. The 3D
  renderer's code is in RAM for that reason. Textures in flash compete with code for
  that cache: copy small ones that are used a lot to RAM in `setup()`.
  `$SHAPOGFX_PATH/docsrc/en/performance_tuning.rst` has the measurements.
- **The backlight is at the PicoSystem SDK's default level** (75 of 100, on 45% of the
  time): fully on, black is visibly grey. `./build.sh -DBOARD_BACKLIGHT=100` changes it.
