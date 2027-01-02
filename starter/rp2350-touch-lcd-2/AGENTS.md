# Working in this project (for coding agents)

A ShapoGFX application for the **Waveshare RP2350-Touch-LCD-2** (RP2350A: two
Cortex-M33 cores with FPU, 520 KB RAM, 16 MB flash; 2-inch ST7789T3 panel on SPI used
in landscape as 320x240; CST816D touch), Pico SDK 2.3. It started as a copy of
`starter/rp2350-touch-lcd-2` of [sgfx-examples](https://github.com/shapoco/sgfx-examples),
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
| `main/main.cpp` | Entry point on the board. Board-only services (timers, sensors on the I2C bus, setting the clock) start here. | When the app needs such services |
| `host/main.cpp` | Entry point of the preview on the PC | When `app.hpp` gains platform functions or inputs |
| `web/` | The same application for a browser (`make -C web`, needs Emscripten): `web/site/` is a page that runs it. `make -C web check` runs it in Node. | No (`web/Makefile` for ShapoGFX options) |
| `board/` | Clocks, panel output, touch, post-mortem diagnostics, frame loop, the board header with the pins | No |
| `CMakeLists.txt`, `host/CMakeLists.txt` | Build files; the options of ShapoGFX, kept in step with each other | For ShapoGFX options, SDK libraries |

## Loop

1. Write the application in `app/`.
2. `./preview.sh -t 5 out.png` builds it for the PC and writes the frame at 5 seconds.
   **Open the PNG and look at it.** `./preview.sh -n 4 -i 2 out.png` writes four frames
   2 seconds apart (`-g 2` puts them on one sheet, two per row; `-a` makes one animated PNG); `-p X,Y` holds a touch down, `-b LA` buttons; `-c 2026-12-19T21:00` sets the clock. `-z WxH` sets another screen size, `-x 'LINE'` sends a line to `app::hooks.command`, `-o X,Y` is a mouse hovering.
   Repeat until the picture is right. When the screen depends on data (weather, sensor
   values), add options to `host/main.cpp` that feed sample data, and look at each case.
3. `./build.sh` builds the firmware, `build/app.uf2` and `build/app.elf` (Pico SDK from
   `$PICO_SDK_PATH`, default `~/pico/pico-sdk`; `arm-none-eabi-gcc` and Ninja from the
   PATH). Use the script, not plain `cmake --build build`: it configures first, which is
   what picks a newly added source file up. Arguments go to cmake (`./build.sh -DBOARD_LCD_FLIP=ON`).
4. `./run.sh` builds and flashes with `picotool load -f -x` (it reboots the running
   program into BOOTSEL by itself; otherwise hold BOOT while plugging the cable in, or
   copy `build/app.uf2` to the RPI-RP2 drive). `./monitor.sh [PORT] [SECONDS]` shows the
   log over USB: frames per second and the time per frame every 5 seconds, plus what the
   app prints.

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
  RAM budget (from the linker map of this starter, not measured on the board): of the
  520 KB, the program's data and the code kept in RAM take 79 KB (55 KB of it the 3D
  renderer's code, see `BOARD_CODE_IN_RAM` in `board/CMakeLists.txt`) and core 0's stack
  8 KB, which leaves a heap of 433 KB. The board takes 40 KB of it for the strips (8 strips
  of 8 rows) and 37 KB for the two 2D contexts, so about 355 KB are free when
  `setup()` runs; the sample's 3D arena takes 48 KB of that. A full-screen off-screen
  surface in a 16-bit format is 154 KB.
- Keep `app/` free of Pico SDK headers, or the preview stops building. What the
  app needs from the board (sensor values, settings) goes through
  functions declared in `app.hpp`: the app declares e.g.
  `void app::setWeather(const Weather &)`, `main/` calls it when new data
  arrived, and `host/main.cpp` calls it with sample data so that the preview shows the
  same screens. Copy the data with interrupts off or swap a pointer; `draw()` may be running.
- Wall-clock time: `platform::localTime()`, not `std::time()`. It is false until the
  clock is set, so draw something sensible for that case. This starter has no clock
  source (no network, and nothing sets the clock at power-up): the C library's
  clock counts from 1970 at power-up, and `localTime()` stays false unless `main/` sets
  the clock with `settimeofday()` (from a time the user enters, or one sent by a PC)
  and the time zone (`setenv("TZ", "JST-9", 1); tzset();`); in the preview, `-c`
  chooses the moment (`-c unset` shows the screen without a clock).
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
- Flash budget: a full-screen 320x240 picture in a 16-bit format is 154 KB. The flash
  is 16 MB (`board/boards/waveshare_rp2350_touch_lcd_2.h`) and has no partition table:
  the program may use all of it. This starter's image is 322 KB. Data in flash is read
  through a 16 KB cache; see "Things that go wrong" for textures.
- Input: this board has a touch panel (`Frame::pointer`, one point) and no buttons
  (`Frame::buttons` is always 0).
- With `DRAW_CORES = 2` in `app/config.hpp` (the default here: the frame loop of this
  board is built for two cores), `draw()` runs on both cores at once: per-core
  state must be indexed by `core`, and a `Graphics3D` needs
  `Config::renderContexts = 2`. `DRAW_CORES = 1` leaves core 1 to the application.

## What the board layer does with `app::hooks` and `config.hpp`

- `hooks.command`: lines typed on the USB console (typed into `monitor.sh`, which
  sends them to the board) are read without blocking, between
  frames, and passed without their line end (255 characters at most). Read only when
  the hook is set.
- `hooks.present`: called right after `update()`. The frame loop does not run
  `update()` while the other core draws, so the hook gains nothing here.
- `hooks.frameRect`: only the rectangle it returns is drawn and sent (one window of the
  panel per frame; narrower strips, transform translated by `(-left, -y)`).
- `hooks.beginStream` / `drawStream`: used with the ring of strips (the default); when
  `beginStream()` returns true each drawing core calls `drawStream()` once instead of
  `draw()` per strip.
- `platform::drawFrame()` draws and sends a frame on core 0 from inside `setup()`.
- Board options, as `#define`s in `app/config.hpp` (read by `main/main.cpp`, described
  at `board::App` in `board/board.hpp`); none is needed:
  `APP_CONFIG_STRIPS` (default 0: the ring of 8 strips; 3 to 32: a ring of that many;
  2: two buffers of `STRIP_ROWS` rows that take turns, each strip drawn by both cores at
  once, for pictures that are faster in tall strips: use e.g. `STRIP_ROWS = 60`),
  `APP_CONFIG_TURN_ROWS` (with 2 strips: the cores take this many rows at a time instead
  of half a strip each), `APP_CONFIG_PORTRAIT 1` (the screen upright, 240x320: also
  change `SCREEN_W` / `SCREEN_H` in `host/CMakeLists.txt`), `APP_CONFIG_TOUCH 0` (the
  touch controller is not read), `APP_CONFIG_ARENA2D_BYTES n` (the size of each core's
  2D arena instead of the state stack plus 16 KB of scratch memory; negative: none).
- `board/CMakeLists.txt` keeps more code or constant data of the application in RAM
  when the project sets `BOARD_CODE_IN_RAM_FILES` / `BOARD_RODATA_IN_RAM_FILES` before
  `board_setup()` (patterns such as `*app/shaders.cpp.o`).

## Options of ShapoGFX

Options are set in two places that must agree: `CMakeLists.txt` (board) and
`host/CMakeLists.txt` (preview), both as
`set(SHAPOGFX... 1 CACHE STRING "" FORCE)` before `add_subdirectory` (the names are in
`$SHAPOGFX_PATH/CMakeLists.txt` and in "Compile-time options" of
`$SHAPOGFX_PATH/docsrc/en/intro/getting_started.rst`). For example, custom shaders need
`set(SHAPOGFX3D_SHADER 1 CACHE STRING "" FORCE)` in both. Never pass `-D` through
`CMAKE_CXX_FLAGS`: on the Pico SDK that replaces the CPU flags. Delete `build/` and
`build_host/` if a changed option does not seem to arrive.

## Things that go wrong on this board

- **Flashing from WSL:** `run.sh` reboots the board into BOOTSEL, where it is another
  USB device that usbipd may not hand to WSL by itself: picotool then reports "no
  accessible RP-series devices in BOOTSEL mode". Attach the "RP2350 Boot" device
  (`usbipd.exe attach --wsl --busid ...`) and run `run.sh` again.
- **Nothing here was run on the board from this starter** as of 2026-12-19: it builds,
  and `board/` is the panel, touch, clock and frame loop code of ShapoGFX 1.26.0's
  `example/rp2common/`, whose demos ran on this board. Say that yours is untested
  unless it ran on the board.
- **No network.** The board has no radio and no Ethernet.
- **The log is USB CDC and needs DTR**: `cat /dev/ttyACM0` shows nothing; `monitor.sh`
  opens the port with pyserial and DTR set. The port disappears and comes back after a
  flash (the script retries), its number may change, and the first lines after a
  reset are lost unless a reader is already attached. If `picotool` leaves the board
  in BOOTSEL, run `./run.sh` again. `./build.sh -DBOARD_STDIO_UART=ON` logs to UART0
  (GP0 / GP1) instead.
- **A watchdog reboots the board when no frame was drawn for 3 seconds**, and a
  HardFault reboots it too. The next run prints `*** previous run: ...` with where each
  core was (and for a fault the PC: `arm-none-eabi-addr2line -Cfpe build/app.elf 0x...`).
  So `update()` and `draw()` must not block (no `sleep_ms()` of seconds, no waiting for
  input); spread long work over frames or do it in `setup()`, which runs before the
  watchdog is armed. A board that restarts every few seconds is this.
- **Out of memory is quiet**: `platform::alloc()` returns `nullptr` and prints
  `board: N bytes did not fit`; check the result.
  If the board's own buffers do not fit, it prints `board: ... did not fit` every 2
  seconds and draws nothing.
- **The stacks are 8 KB per core** (`board/board.cpp`). No large local arrays in
  `update()` / `draw()`, no deep recursion.
- **The board glue owns** SPI0 and GP15..20 (panel, backlight PWM), I2C0 on GP12 / GP13
  (touch; the board header says the QMI8658 IMU is on the same bus, which this starter
  does not use), one DMA channel with `DMA_IRQ_0`, the multicore FIFO (with two drawing
  cores) and the watchdog. ShapoGFX uses the SIO interpolators (`interp0` / `interp1`)
  of the core it draws on: do not use them in an interrupt handler.
- **The clocks are raised**: 250 MHz at 1.20 V, `clk_peri` 125 MHz, the flash at
  clk_sys / 3 (`board/clocks.hpp`). `set_sys_clock_khz()` moves `clk_peri` to the 48 MHz
  USB PLL (the board code puts it back): do not change the system clock again. The
  settings are options of `board/CMakeLists.txt` (`./build.sh -DBOARD_FLASH_CLKDIV=4` if
  the flash does not keep up).
- **Code and data in flash go through a 16 KB cache** shared by both cores. The 3D
  renderer's code is in RAM for that reason. Textures that are read for every pixel are
  faster in RAM as well (copy small ones in `setup()`); in the library's demo3d a 64 KB
  texture read from flash cost a quarter of the frame. `$SHAPOGFX_PATH/docsrc/en/performance_tuning.rst`
  has the measurements.
- **About 50 frames per second is the ceiling**: sending 320x240 pixels at 62.5 MHz
  takes 19.7 ms. The panel's tearing-effect output is not wired to the RP2350, so the
  frames are not synchronized with its refresh.
- **Tall strips buy nothing here**: the ring of 8 strips of 8 rows was as fast as two
  80-row buffers (100 KB) in the library's measurements. `STRIP_ROWS` above 16 mostly
  costs RAM; the queue's limit is 255.
