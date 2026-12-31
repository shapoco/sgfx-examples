# ShapoGFX starter: Cheap Yellow Display

A minimal [ShapoGFX](https://github.com/shapoco/shapo-gfx) application for the
Cheap Yellow Display (ESP32-2432S028R: ESP32-WROOM-32E without PSRAM, 320x240 SPI
panel in landscape, resistive touch XPT2046), ESP-IDF 6.1. Copy this directory and
write your application in `app/`.

The sample application shows a turning cube and torus (3D) under a clock in outlined
text (2D), drawn in strips of 8 rows that the SPI driver sends to the panel by DMA
from a ring of 8 strips (41 KB). The panel driver, the touch calibration and the
frame loop are ported from `example/cyd` of ShapoGFX 1.26.0, which runs on the board; **this
starter itself has been built and previewed on the PC but not yet run on a board**
(2026-12-19), so there is no measured frame rate. The SPI clock of 40 MHz alone
bounds a full frame at about 32 per second.

```sh
export SHAPOGFX_PATH=/path/to/shapo-gfx   # a clone of the library

./preview.sh -t 3 out.png   # the frame at 3 seconds as a PNG, on the PC (no board)
./preview.sh -h             # see host/main.cpp for the options (-n, -i, -g, -a, -p, -b, -c, -s, -z, -x, -o)
./build.sh                  # the firmware (ESP-IDF from $IDF_PATH, default ~/esp/esp-idf)
./run.sh [PORT]             # build and flash (the CH340 is /dev/ttyUSB0 on most Linux machines)
./monitor.sh [PORT]         # serial log: frame rate and time per frame
```

The first start asks to calibrate the screen and the touch panel (orientation, three
crosses to tap, color order: these differ between units of this board) and keeps the
result in NVS. Keep a finger on the screen during a reset to calibrate again.

| Path | What |
|---|---|
| `app/` | The application (`setup`, `update`, `draw`); ShapoGFX and standard C++ only |
| `main/` | Entry point on the board; Wi-Fi and other board services go here |
| `host/` | Entry point of the PC preview, which writes PNG files |
| `web/` | The same application for a browser: `make -C web` (Emscripten) writes a page into `web/site/` |
| `components/board/` | Panel (SPI, strip ring), touch and its calibration, frame loop (with the optional hooks of `app.hpp`: console commands, `present`, `frameRect`, stream rendering) |

[AGENTS.md](AGENTS.md) has the rules of the application code and the pitfalls of the
board, written for coding agents and useful to people as well.
