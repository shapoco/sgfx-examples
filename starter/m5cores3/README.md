# ShapoGFX starter: M5Stack CoreS3

A minimal [ShapoGFX](https://github.com/shapoco/shapo-gfx) application for the
M5Stack CoreS3 (ESP32-S3, 320x240 SPI touch panel), ESP-IDF 6.1. Copy this
directory and write your application in `app/`.

The sample application shows a turning cube and torus (3D) under a clock in outlined
text (2D), drawn in strips of 20 rows that go out to the panel by SPI DMA, with one
drawing core or two (`DRAW_CORES` in `app/config.hpp`). Run on the board on
2026-12-19 with one drawing core: 28.5 frames per second (the SPI bus caps it near
32). The panel output is that of ShapoGFX 1.26.0's `example/m5cores3/grassland3d`.

```sh
export SHAPOGFX_PATH=/path/to/shapo-gfx   # a clone of the library

./preview.sh -t 3 out.png   # the frame at 3 seconds as a PNG, on the PC (no board)
./preview.sh -h             # see host/main.cpp for the options (-n, -i, -g, -a, -p, -b, -c, -s, -z, -x, -o)
./build.sh                  # the firmware (ESP-IDF from $IDF_PATH, default ~/esp/esp-idf)
./run.sh [PORT]             # build and flash
./monitor.sh [PORT]         # serial log: frame rate and time per frame
```

| Path | What |
|---|---|
| `app/` | The application (`setup`, `update`, `draw`); ShapoGFX and standard C++ only |
| `main/` | Entry point on the board; Wi-Fi and other board services go here |
| `host/` | Entry point of the PC preview, which writes PNG files |
| `web/` | The same application for a browser: `make -C web` (Emscripten) writes a page into `web/site/` |
| `components/board/` | M5Unified bring-up, touch, frame loop, panel output, console lines for `app::hooks.command` |

[AGENTS.md](AGENTS.md) has the rules of the application code and the pitfalls of the
board, written for coding agents and useful to people as well.
