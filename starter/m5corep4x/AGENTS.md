# Working in this project (for coding agents)

A ShapoGFX application for the **M5Stack CoreP4X** (ESP32-P4, 480x480 touch panel,
32 MB PSRAM), ESP-IDF 6.1 (built and run with 6.1.1; see "ESP-IDF version" below). It started as a copy of `starter/m5corep4x` of
[sgfx-examples](https://github.com/shapoco/sgfx-examples), whose sample application
(a turning cube under a clock) is to be replaced. Once the project is something else,
rewrite `README.md` and the first paragraph of this file to describe it.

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
| `components/board/` | Panel output, touch, serial console, frame loop | No |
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
   and the time per frame every 5 seconds, plus what the app prints.

If no board is attached, stop after step 3 and say that the firmware was built but
not run.

The preview does not show what fails on the board alone: memory that does not fit or
lands in the wrong place (see "Things that go wrong" below), the frame rate, stack
overflows. After the first run on the board read the log: the `board:` lines say
what was allocated where and how much internal RAM is left.

## Rules of the application code

- `app::update()` runs once per frame; `app::draw()` runs once per **strip** (12 times
  per frame with 40 rows), each time clipped to other rows. Compute in `update()`,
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
  Internal RAM is the scarce one: about 300 KB are free when `setup()` runs with one
  drawing core and about 200 KB with two (measured with strips of 40 rows, without
  any network); PSRAM has 32 MB. The strip buffers are the largest part: two per
  drawing core of `480 x STRIP_ROWS x 2` bytes each, allocated first (38,400 bytes
  each at 40 rows, 154 KB with two cores; 20 rows halve that).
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
- Flash budget: a full-screen 480x480 picture in a 16-bit format is 460 KB. The app
  partition of this configuration is 1.5 MB (three such pictures); for more, add a
  `partitions.csv` with a larger factory partition (the flash is 16 MB) and select it
  in `sdkconfig.defaults`.
  Or keep pictures compressed: `img2cpp --compress` (typically a fifth to a half
  of the size) and `shapoco::gfx2d::decompress()` (`shapoco/gfx2d/compressed.hpp`)
  into memory from `platform::alloc(bytes, Memory::LARGE)` in `setup()`, or when the
  screen changes (a full-screen picture takes on the order of 0.1 s to expand).
- Input: this board has a touch panel (`Frame::pointer`) and no buttons
  (`Frame::buttons` is always 0).
- With `DRAW_CORES = 2` in `app/config.hpp`, `draw()` runs on both cores at once: per-core
  state must be indexed by `core`, and a `Graphics3D` needs
  `Config::renderContexts = 2`.

## Optional entry points (`app::hooks`) on this board

An application assigns them in `app::setup()`; `app.hpp` says what each is for.

- `command`: lines typed in `./monitor.sh` (the USB serial console) reach it, read
  without waiting once per frame before `update()`. When it is set the board installs
  the USB Serial/JTAG driver, and `printf` goes through the driver too: with no host
  reading, a print waits 50 ms once and is dropped from then on, the frame loop does
  not stop.
- `present`: with `DRAW_CORES = 2`, `update()` of the next frame runs on core 0 while
  core 1 already draws the current one; `present()` is called when no `draw()` runs.
- `frameRect`: only that rectangle is drawn and sent; the panel keeps the rest (narrower strips, transform translated by `(-left, -y)`).
- `beginStream` / `drawStream`: ignored (the panel output is not a `StripQueue`);
  `draw()` is always used.
- `platform::drawFrame()` works inside `setup()`: the panel is up by then.

`main/main.cpp` also passes two options of the board layer, which a `config.hpp`
turns on with `#define APP_CONFIG_NO_FRAME_YIELD 1` (no sleep to the next tick after
each frame: half a millisecond per frame, taken from the other tasks of core 0) and
`#define APP_CONFIG_CONTEXT_ARENAS_IN_PSRAM 1` (the scratch memory of the 2D
contexts, some 17 KB per drawing core, out of the internal RAM). See `board::App` in
`components/board/board.hpp`.

## Options of ShapoGFX

Options are set in two places that must agree: `sdkconfig.defaults` (board,
`CONFIG_SHAPOGFX...`, see `$SHAPOGFX_PATH/Kconfig`) and `host/CMakeLists.txt` (preview,
`set(SHAPOGFX... 1 CACHE STRING "" FORCE)` before `add_subdirectory`). For example,
custom shaders need `CONFIG_SHAPOGFX3D_SHADER=y` and `SHAPOGFX3D_SHADER` 1. Delete
`sdkconfig` after changing `sdkconfig.defaults`.

## Things that go wrong on this board

- **ESP-IDF version and chip revision.** This starter is built and run with ESP-IDF
  6.1.1, which builds for ESP32-P4 revisions v3.1 and later by default
  (`CONFIG_ESP32P4_REV_MIN_301` in the generated `sdkconfig`); the CoreP4X tested
  here has revision v3.2 (`esptool chip-id` prints it). An image built for
  revisions below v3 does not start on it: the screen stays dark and the USB serial
  port does not appear, so there is no log to read. Check
  `grep ESP32P4_REV_MIN sdkconfig` when a board shows nothing after flashing.
- **Internal RAM with a network.** The figures above are without one. Reported by an
  application with Ethernet, Wi-Fi through ESP-Hosted and TLS, two drawing cores and
  40-row strips: the strip buffers (38,400 bytes) no longer fit (largest free block
  31,744 bytes), and the board stopped with `strip buffer (38400 bytes) did not fit,
  largest block ...` and `board: panel output failed`. It ran after three changes:
  `STRIP_ROWS` 20, the 2D context arenas in PSRAM (`APP_CONFIG_CONTEXT_ARENAS_IN_PSRAM`)
  and strip buffers that fall back to PSRAM. The board does the last one itself now: a
  strip buffer that does not fit in internal RAM goes to PSRAM, with
  `board: strip buffer (...) in PSRAM, internal RAM largest block ...` in the log
  (slower: the PPA then reads it over the bus it writes the framebuffer on; measured
  with grassland3d, 40-row strips, all four buffers in PSRAM: about 3.7 ms more per
  frame, 93 -> 68 fps in a light view). The
  Ethernet driver's DMA buffers want internal RAM too: that application had to take
  16 KB for them before the strip buffers. Anything started
  before `board::run()` takes from what the strips need; anything started in
  `startServices()` gets what the board left. Print
  `heap_caps_get_free_size(MALLOC_CAP_INTERNAL)` and
  `heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)` before and
  after starting the network.
- **Stacks of your own tasks.** `xTaskCreate()` takes the stack from internal RAM
  only, and little may be left once the board and a network are up (the application
  above had 11 KB free in `startServices()`, so its 12 KB weather task was silently
  not created). Create service tasks with a stack in PSRAM,
  `xTaskCreatePinnedToCoreWithCaps(..., MALLOC_CAP_SPIRAM)` (`freertos/idf_additions.h`),
  and check that the call returns `pdPASS`. Such a stack must not be used while the
  cache is off, that is during flash writes (NVS, file systems): do those from a task
  with an internal stack.
- **The stack of a task that draws must not be in the LP SRAM** (addresses
  `0x5010xxxx`): ShapoGFX's SIMD kernels fault there (checked on this board: `Store
  access fault`, `MTVAL` `0x5010xxxx`). ESP-IDF hands out the LP SRAM as internal heap
  when the rest is used up (`CONFIG_ESP_SYSTEM_ALLOW_RTC_FAST_MEM_AS_HEAP`, on by
  default). The board's second drawing task (`draw1`, `DRAW_CORES = 2`) has a static
  stack in the internal SRAM for that reason (from the heap after `app::setup()` it
  landed there and the first frame faulted, as reported by the application above). A
  task of your own that draws: create it with a stack in PSRAM, which works for drawing
  (checked on this board), or add `CONFIG_ESP_SYSTEM_ALLOW_RTC_FAST_MEM_AS_HEAP=n` to
  `sdkconfig.defaults`.
- **`platform::alloc()` does not use the LP SRAM** for the same reason and because it is
  slow: 16 KB read at random took about 215 cycles per byte there, 9 in the internal SRAM
  and 9 in PSRAM (it fits in the data cache). What no longer fits in the SRAM goes to
  PSRAM, and the log says so. `heap_caps_malloc(MALLOC_CAP_INTERNAL)` of your own may
  still return it: check with `esp_ptr_in_dram()`.
- **`Store access fault` or `Load access fault` at a valid address**, mostly before
  `app_main()` and right after flashing, coming and going with unrelated changes: a
  hardware fault of the ESP32-P4 that ESP-IDF 6.1.1 runs into
  ([esp-idf issue 19369](https://github.com/espressif/esp-idf/issues/19369)).
  `fixCacheArbitration()` in `components/board/board.cpp` avoids it (one application on
  this board: 23 panics in 200 boots without, 0 in 200 with it; 1 to 2% fewer frames per
  second). Keep it in a board component of your own, until ESP-IDF has its fix.
- **Network:** the ESP32-P4 has no radio. The CoreP4X has Ethernet on board; Wi-Fi
  exists only with the optional Stamp-AddOn C6 module (sold separately, on SDIO),
  through `esp_wifi_remote` / `esp_hosted`. Ask which one the user has; default to
  Ethernet. M5Stack's page (https://docs.m5stack.com/en/core/CoreP4X) lists the pins
  of the Ethernet PHY (IP101, RMII) but, as of 2026-12-19, neither its address nor the
  SDIO pins of the Wi-Fi connector; do not reuse the Tab5's. No network code has been
  run with this starter: say that yours is untested unless it ran on the board.
- **M5GFX / M5Unified are pinned to 0.3.1** in `components/board/idf_component.yml`
  because the panel output reaches into M5GFX internals. Do not bump them casually.
- **Do not draw with `M5.Display`** once the frame loop runs: the panel belongs to the
  board component. Everything on screen goes through `app::draw()`.
- **The watchdog is off** and `update()` / `draw()` run on core 0 (and core 1 with two
  drawing cores). Long work (HTTP, JSON parsing, file access) belongs in its own
  FreeRTOS task, never in `update()` or `draw()`.
