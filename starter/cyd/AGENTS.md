# Working in this project (for coding agents)

A ShapoGFX application for the **Cheap Yellow Display** (ESP32-2432S028R:
ESP32-WROOM-32E, 4 MB flash, **no PSRAM**, 320x240 SPI panel in landscape, resistive
touch XPT2046), ESP-IDF 6.1 (built and run with 6.1.1). It started as a copy of `starter/cyd` of
[sgfx-examples](https://github.com/shapoco/sgfx-examples), whose sample application
(a turning cube under a clock) is to be replaced. Once the project is something else,
rewrite `README.md` and the first paragraph of this file to describe it.

The panel driver, the touch calibration and the frame loop were ported from
`example/cyd` of ShapoGFX 1.26.0, which runs on this board. The starter itself has been built
and previewed, but as of 2026-12-19 **not run on a board**: the RAM figures below are
derived from the build, not measured, and there is no measured frame rate. The log
prints the real figures (`board: ... RAM free N, largest block M`); trust those.

Read `$SHAPOGFX_PATH/AGENTS.md` first: what the library can and cannot do, where its
documentation is, and recipes. `SHAPOGFX_PATH` must point at a clone of
https://github.com/shapoco/shapo-gfx.

## Layout

| Path | What | Edit? |
|---|---|---|
| `app/` | The application: everything that is drawn. ShapoGFX and standard C++ only. Every `.cpp` here is built for the board and for the preview. | **Yes, this is the work** |
| `app/app.hpp` | The three entry points (`setup`, `update`, `draw`) and what the app may ask of the platform | Extend as needed |
| `app/config.hpp` | `DRAW_CORES` and `STRIP_ROWS` | To tune |
| `main/main.cpp` | Entry point on the board. Board-only services (Wi-Fi, HTTP, time, sensors) start here. | When the app needs such services |
| `host/main.cpp` | Entry point of the preview on the PC | When `app.hpp` gains platform functions or inputs |
| `web/` | The same application for a browser (`make -C web`, needs Emscripten): `web/site/` is a page that runs it. `make -C web check` runs it in Node. | No (`web/Makefile` for ShapoGFX options) |
| `components/board/` | Panel output (SPI, strip ring), touch and its calibration, frame loop, serial console, the linker fragment that puts the 3D renderer in IRAM | No |
| `sdkconfig.defaults`, `host/CMakeLists.txt` | Build options, kept in step with each other | For ShapoGFX options |

## Loop

1. Write the application in `app/`.
2. `./preview.sh -t 5 out.png` builds it for the PC and writes the frame at 5 seconds.
   **Open the PNG and look at it.** `./preview.sh -n 4 -i 2 out.png` writes four frames
   2 seconds apart (`-g 2` puts them on one sheet, two per row; `-a` makes one animated PNG); `-p X,Y` holds a touch down, `-b LA` buttons; `-c 2026-12-19T21:00` sets the clock. `-z WxH` sets another screen size, `-x 'LINE'` sends a line to `app::hooks.command`, `-o X,Y` is a mouse hovering.
   Repeat until the picture is right. When the screen depends on data (weather, sensor
   values), add options to `host/main.cpp` that feed sample data, and look at each case.
3. `./build.sh` builds the firmware (ESP-IDF from `$IDF_PATH`, default `~/esp/esp-idf`).
   Use the script, not plain `idf.py build`: it reconfigures first, without which a
   newly added source file is silently left out.
4. `./run.sh [PORT]` flashes, `./monitor.sh [PORT]` shows the log: frames per second
   and the time per frame every 5 seconds, plus what the app prints. The very first
   start (and a start with a finger on the screen) shows a calibration screen that a
   person has to tap through before the application appears; see below.

If no board is attached, stop after step 3 and say that the firmware was built but
not run.

The preview does not show what fails on the board alone: whether everything fits the
internal RAM (this board has no PSRAM, see "Things that go wrong" below), the frame
rate, stack overflows. After the first run on the board read the log.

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
  `platform::alloc()`: `Memory::FAST` for renderer arenas, `Memory::LARGE` for big
  buffers (off-screen surfaces, decoded pictures).
  This board has **no PSRAM**: both kinds come from the same internal RAM, and that is
  all there is. Estimated from the build (not measured): about 315 KB of heap at
  boot, in pieces of about 180, 111, 15 and 6 KB; about 230 KB free when `setup()`
  runs with one drawing core and strips of 8 rows (the strip ring takes 41 KB, a 2D
  context 18 KB, the system's tasks about 20 KB), about 205 KB with two. The sample
  application then takes 48 KB for its 3D arena. One block cannot be larger than the
  largest free piece (on the order of 100 KB), so a full-screen off-screen surface
  (320x240 in 16 bits: 150 KB) does not fit: draw directly, keep pictures in flash
  (`static const`), and allocate the largest block first.
- Keep `app/` free of ESP-IDF and M5 headers, or the preview stops building. What the
  app needs from the board (weather data, sensor values, settings) goes through
  functions declared in `app.hpp`: the app declares e.g.
  `void app::setWeather(const Weather &)`, `main/` calls it from a task when new data
  arrived, and `host/main.cpp` calls it with sample data so that the preview shows the
  same screens. Copy the data under a lock or swap a pointer; `draw()` may be running.
- Wall-clock time: `platform::localTime()`, not `std::time()`. It is false until the
  clock is set, so draw something sensible for that case. On the board, `main/` sets the
  clock (SNTP or the RTC) and the time zone (`setenv("TZ", "JST-9", 1); tzset();`); in
  the preview, `-c` chooses the moment.
- Board services start in `startServices()` of `main/main.cpp`, which runs after the
  board is up (`board::run()` never returns, so code after it never runs).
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
- Flash budget: a full-screen 320x240 picture in a 16-bit format is 150 KB. The app
  partition of this configuration is 1500 KB, of which the sample application uses
  355 KB (room for seven such pictures); for more, add a `partitions.csv` with a
  larger factory partition (the flash is 4 MB) and select it in `sdkconfig.defaults`.
  Keep its `nvs` partition, which holds the touch calibration.
- Input: this board has a resistive touch panel (`Frame::pointer`: one point, in
  screen pixels through the stored calibration, no multi-touch; a release is
  reported 80 ms late because the panel loses a finger for moments) and no buttons
  that the application sees (`Frame::buttons` is always 0). Make touch targets large.
- With `DRAW_CORES = 2` in `app/config.hpp`, `draw()` runs on both cores at once: per-core
  state must be indexed by `core`, and a `Graphics3D` needs
  `Config::renderContexts = 2`. The second core costs about 26 KB of RAM (its 2D
  context and the stack of its task).

## What the board layer does with `app::hooks`

All five optional entry points of `app.hpp` are implemented (`components/board/board.hpp`
has the details); with none set the frame loop is the plain one.

- `command`: lines typed on the serial console (UART0, where the log goes;
  `./monitor.sh`). The receiver is polled once per frame without a driver, so what
  arrives during one frame must fit the UART's FIFO of 128 bytes: send a line at a time.
- `present`: with `DRAW_CORES = 2`, `update()` of the next frame runs on core 0 while
  core 1 already draws the current one; otherwise `update()`, `present()`, then draw.
- `frameRect`: only the rectangle asked for is drawn and sent (narrower strips, transform translated by `(-left, -y)`).
- `beginStream` / `drawStream`: the panel is fed by a `StripQueue`, so stream rendering
  works (`drawStream()` runs on every drawing core).
- `platform::drawFrame()` works from inside `app::setup()` (on one core).

`main/main.cpp` passes a few more choices to the board when `app/config.hpp` defines
them as macros (none is needed; `board::App` in `board.hpp` describes each):
`APP_CONFIG_PORTRAIT 1` (240x320 upright), `APP_CONFIG_STRIPS n` (strips of the
ring), `APP_CONFIG_TURN_ROWS n` (both cores draw every strip together, n rows at a
time: for a ring of two tall strips), `APP_CONFIG_ARENA2D_BYTES n` (the 2D arena per
core; -1: none), `APP_CONFIG_NO_FRAME_YIELD 1` (no tick of sleep after each frame: up to
1 ms per frame faster, but tasks of priority 0 and 1 on core 0 hardly run).
`demo/demo3d/cyd` and `demo/shader3d/cyd` of sgfx-examples use these.

## Options of ShapoGFX

Options are set in two places that must agree: `sdkconfig.defaults` (board,
`CONFIG_SHAPOGFX...`, see `$SHAPOGFX_PATH/Kconfig`) and `host/CMakeLists.txt` (preview,
`set(SHAPOGFX... 1 CACHE STRING "" FORCE)` before `add_subdirectory`). For example,
custom shaders need `CONFIG_SHAPOGFX3D_SHADER=y` and `SHAPOGFX3D_SHADER` 1. Delete
`sdkconfig` after changing `sdkconfig.defaults`.

## Things that go wrong on this board

- **There is one kind of RAM and little of it.** `Memory::FAST` and `Memory::LARGE`
  are the same internal RAM (see the figures above). Everything competes for it: the
  strip ring, the 2D contexts, the application's arenas, task stacks, and the network
  stack. Print `heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)` and
  `heap_caps_get_largest_free_block()` of the same when in doubt.
- **`MALLOC_CAP_INTERNAL` alone is a trap** in your own `heap_caps_malloc()` calls in
  `main/`: on the ESP32 it may return memory of the IRAM heap, where a write of a
  byte panics. Always add `MALLOC_CAP_8BIT` (or use `platform::alloc()` / `malloc()`).
- **Wi-Fi is built in (plain `esp_wifi`, no extra hardware) but expensive.** Measured
  from a build of this starter with station mode, SNTP and `esp_http_client` linked
  in (not run on a board): +23 KB of static RAM (`.data` + `.bss` 16.8 -> 40.0 KB),
  +43 KB of IRAM with the SDK's defaults, and app.bin grows from 355 KB to 1002 KB of
  the 1500 KB partition. What Wi-Fi takes from the heap at run time (its buffers, its
  tasks, lwIP, TLS) is **unmeasured** here; expect tens of KB, and more for a TLS
  connection (unverified). Budget for it before sizing arenas: print the free RAM
  (see above) with the network up and connected.
- **Check that your tasks were created.** `xTaskCreate()` returns `pdPASS` or not;
  with the RAM taken by the renderer and Wi-Fi, a service task whose stack does not
  fit is simply not created, and nothing in the log says so.
- **IRAM is nearly full once Wi-Fi is linked.** `components/board/linker.lf` puts
  ShapoGFX's 3D renderer in IRAM (36 KB; from flash it competes with textures for the
  32 KB flash cache). Without Wi-Fi 35 KB of IRAM remain. With Wi-Fi and the SDK's
  defaults the link fails (`.iram0.text` some 7 KB over); `sdkconfig.defaults` therefore
  sets `CONFIG_ESP_WIFI_IRAM_OPT=n` and `CONFIG_ESP_WIFI_RX_IRAM_OPT=n`, with which
  about 18 KB remain. If the link still reports an IRAM overflow (more SDK components, or
  your own `IRAM_ATTR` code), change `gfx3d (noflash)` to `gfx3d (default)` in
  `linker.lf` and accept the slower renderer. Bluetooth has not been tried.
- **The first start blocks on a calibration screen** (orientation, three crosses,
  color order) until a person has tapped through it; `app::setup()` runs only
  afterwards, and so do the services of `main/`. The result is kept in NVS
  (namespace `cyd`, key `calib`); a start with a finger on the screen calibrates
  again. `idf.py flash` (`./run.sh`) keeps it; `idf.py erase-flash`, or flashing one
  merged image from address 0, erases it. Units of this board differ in panel
  orientation, color order and inversion, which is why this cannot be a constant.
- **Stacks are small**: the main task (`setup()`, `update()`, `draw()` on core 0)
  has 8 KB (`CONFIG_ESP_MAIN_TASK_STACK_SIZE`), the task that draws on core 1 has
  8 KB (`WORKER_STACK_BYTES` in `components/board/board.cpp`). No large arrays on the
  stack in `update()` / `draw()`; a stack overflow shows as a panic or as garbage.
- **The frame rate is bounded by the SPI bus**: a full frame is 30.7 ms on the wire
  at 40 MHz (about 32 frames per second at most, by arithmetic), however fast the
  drawing is. `idf.py -DBOARD_LCD_HZ=80000000 build` doubles the clock, which the
  pins allow; whether every panel variant takes it is unverified.
- **Serial log at 115200 baud** (the default here). Reading this board's CH340 at
  460800 corrupts the text; flashing at 460800 is fine.
- **The panel belongs to the board component.** Do not add an LCD driver or use
  SPI2_HOST / SPI3_HOST (panel and touch) for anything else. Everything on screen
  goes through `app::draw()`. GPIO 4, 16, 17 are the RGB LED (on when low, switched
  off at start); GPIO 21 is the backlight (on / off only in this starter).
- **The watchdog is off** and `update()` / `draw()` run on core 0 (and core 1 with two
  drawing cores). Long work (HTTP, JSON parsing, file access) belongs in its own
  FreeRTOS task, never in `update()` or `draw()`. Wi-Fi's own tasks run on core 0,
  next to the drawing.
- **No SD card, speaker or light sensor support** in this starter, although the
  board has them; their pins are not in `components/board/pins.hpp` and are
  unverified here.
