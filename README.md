# sgfx-examples

Starters, demos and examples for [ShapoGFX](https://github.com/shapoco/shapo-gfx), a
2D/3D graphics library for embedded systems.

Live demos in the browser: [Graphics2D](https://shapoco.github.io/sgfx-examples/demo2d/),
[2D Rig](https://shapoco.github.io/sgfx-examples/demorig/),
[Graphics3D](https://shapoco.github.io/sgfx-examples/demo3d/),
[Shaders](https://shapoco.github.io/sgfx-examples/shader3d/),
[Depth](https://shapoco.github.io/sgfx-examples/depth3d/),
[3D Rig](https://shapoco.github.io/sgfx-examples/rig3d/),
[Metaballs](https://shapoco.github.io/sgfx-examples/metaball3d/),
[Grassland3D](https://shapoco.github.io/sgfx-examples/grassland3d/).

## Starters

A starter is a self-contained project for one board: the panel output, the frame
loop, the build files, a small application to replace, and a preview that runs the
application on the PC and writes PNG files (and, with Emscripten, builds it as a web
page). Copy the directory and write your application in its `app/`.

| Starter | Board | Framework | Screen and input | Run on the board |
|---|---|---|---|---|
| [starter/m5corep4x](starter/m5corep4x/) | M5Stack CoreP4X (ESP32-P4) | ESP-IDF 5.5 | 480x480, touch | yes |
| [starter/m5tab5](starter/m5tab5/) | M5Stack Tab5 (ESP32-P4) | ESP-IDF 5.5 | 640x360 scaled x2 to the 1280x720 panel, touch | built only |
| [starter/m5cores3](starter/m5cores3/) | M5Stack CoreS3 (ESP32-S3) | ESP-IDF 5.5 | 320x240, touch | yes |
| [starter/cyd](starter/cyd/) | Cheap Yellow Display, ESP32-2432S028R (ESP32) | ESP-IDF 5.5 | 320x240, resistive touch | built only |
| [starter/rp2350-touch-lcd-2](starter/rp2350-touch-lcd-2/) | Waveshare RP2350-Touch-LCD-2 (RP2350) | Pico SDK | 320x240, touch | yes |
| [starter/picosystem](starter/picosystem/) | Pimoroni PicoSystem (RP2040) | Pico SDK | 240x240, D-pad and four buttons | built only |

All of them refer to the library through the environment variable `SHAPOGFX_PATH`,
which points at a clone of https://github.com/shapoco/shapo-gfx (version 1.26 or
newer). The ESP-IDF starters are built and run with ESP-IDF 5.5.4 (`IDF_PATH`); with
5.5.1 the assembler was reported to reject the ESP32-P4's SIMD instructions that
ShapoGFX uses, and an ESP32-P4 image built for chip revisions below v3 does not start
on the CoreP4X.

The preview on the PC shows the picture, not the board's limits: whether the buffers
fit the internal RAM (next to a network stack, for instance), which memory a task's
stack lands in, the frame rate. Each starter's `AGENTS.md` lists what goes wrong on
its board; read the board's log after the first run.

The application interface, the sample application, the preview and the web build are
the same files in every starter; their master copies are in
[starter/common](starter/common/), and `starter/sync.sh` copies them into the starters
and the demos.

## Demos

The demos of the library: what its live demos and its measurements run. Each is an
application behind the same interface as a starter's (`demo/<name>/app/`), with a
preview on the PC (`host/`), a web build (`web/`, published from [docs/](docs/)) and
projects for boards (`demo/<name>/<board>/`), which use the board layer of the
starter of that board in place.

| Demo | What | Boards |
|---|---|---|
| [demo/demo2d](demo/demo2d/) | The Graphics2D API: shapes, images, blending, text | RP2350-Touch-LCD-2 |
| [demo/demorig](demo/demorig/) | A character animated with a 2D rig, zoom and scroll | CoreS3, Tab5, RP2350-Touch-LCD-2 |
| [demo/demo3d](demo/demo3d/) | Four 3D scenes shown in turn | CoreP4X, CoreS3, CYD, RP2350-Touch-LCD-2, PicoSystem |
| [demo/shader3d](demo/shader3d/) | Custom shaders on a cube, a sphere and a torus | CoreP4X, CoreS3, CYD, RP2350-Touch-LCD-2 |
| [demo/depth3d](demo/depth3d/) | Standing stones in haze and long shadows: fog, shadow map, depth of field | CoreP4X, CoreS3, CYD, RP2350-Touch-LCD-2 |
| [demo/rig3d](demo/rig3d/) | A cat that walks, runs and jumps onto boxes where you tap: skinning and glTF animations | CoreP4X, CoreS3, CYD, RP2350-Touch-LCD-2 |
| [demo/metaball3d](demo/metaball3d/) | Metaballs of water, liquid metal, clay and more that flow together | CoreP4X, CoreS3, CYD, RP2350-Touch-LCD-2 |
| [demo/grassland3d](demo/grassland3d/) | A grassland under a summer sky | CoreP4X, CoreS3 |

```sh
cd demo/demo3d
./preview.sh -t 5 shot.png        # a frame as a PNG, on the PC
make -C web                       # the web page's .wasm into docs/demo3d/ (needs Emscripten)
cd cyd && ./build.sh              # a board project
```

`demo/cover/` renders the cover animation of the library's README.

## Examples

Finished applications.

| Example | Board | What |
|---|---|---|
| [example/meow-m5cores3](example/meow-m5cores3/) | M5Stack CoreS3 (ESP32-S3) | A kitten animated with a 2D rig (DragonBones) |

`example/assets/` holds their source assets.

## Benchmark

[bench/sgfxbench](bench/sgfxbench/) (SgfxBench) measures the 3D renderer on a board: triangle throughput by the size of the triangles, fill rate, setup and scan conversion rates, by kind of shading and by where the arena and the texture are. It runs on the CoreP4X, CoreS3, CYD and RP2350-Touch-LCD-2: `./run.sh bench sgfxbench cyd`. Its README has the results.

## Tools

`tools/ports.py` (Linux and WSL, Python 3 alone) tells which board is on which serial port, from the USB IDs and serial numbers in sysfs, without opening a port:

```bash
tools/ports.py list                              # every USB serial port: kind, board, serial number
tools/ports.py add m5cores3 --port /dev/ttyACM0  # remember the board on that port as "m5cores3"
idf.py -p "$(tools/ports.py find m5cores3)" flash
```

`find` takes a board you added or a kind (`esp`, `pico`, `pico2`, `ch340`) and fails unless exactly one port matches. The boards you add are kept in `tools/ports.local.json`, which git ignores.

`./run.sh` builds a target and flashes it to the port `tools/ports.py` finds for its board: `./run.sh shader3d m5corep4x` (demo/shader3d/m5corep4x), `./run.sh starter cyd`, `./run.sh example meow-m5cores3`. It looks the board up by the name of its directory (`m5cores3`, ...) and otherwise by its kind (`esp` for the M5Stack boards, `ch340` for the CYD); a third argument names the port instead. The RP2350 and PicoSystem targets load with picotool, which finds the board itself.

## For coding agents

See [AGENTS.md](AGENTS.md).

## License

[MIT License](LICENSE). Each starter has a copy of it, which covers the starter's files in a project made from it. The WebAssembly modules in `docs/` also contain third-party code: see [docs/THIRD_PARTY_NOTICES.txt](docs/THIRD_PARTY_NOTICES.txt).
