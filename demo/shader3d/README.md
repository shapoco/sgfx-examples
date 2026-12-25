# shader3d

Live: <https://shapoco.github.io/sgfx-examples/shader3d/>

Custom shaders (see [Custom
shaders](https://github.com/shapoco/shapo-gfx/blob/main/spec/10_custom_shaders.md); built with `SHAPOGFX3D_SHADER=1`) on a cube, a sphere or a torus that turns
before a checkerboard: none, water, ice, rock, metal, grass, scales, lava, toon and
wood, without any picture. The screen is used in landscape: buttons choose the
model (a column on the left) and the shader (on the right, in two columns of five, or
in one of ten where that leaves the model more room, as on a square screen), the
model is between them over the whole height, the frame rate at its top. The pictures
of the buttons are drawn by the same renderer and shaders, into tiles that hold the
squares around the disc and the ring too: a frame copies them, and a selection draws
the two tiles whose rings change anew (drawing the antialiased rings with every frame
took 26 ms of a frame on the RP2350). From one frame to the next only the model
changes, so the boards draw and send only a square around it (`hooks.frameRect`): the
same square for every model at any angle, the ball the corners of the cube under grass
reach, as the camera sees it. The whole screen is drawn after a selection or a move of
the light, and the rows above the square when the frame rate shown changes. A drag on the
model turns it, which stops its own turning until 3 seconds after the release; a drag on
the arrow moves the parallel light over the half sphere on the viewer's side, so that the
arrow never hides behind the model. The browser page takes `?screen=WxH` (default
480 x 360; landscape, at least 320 x 240).
The vertex shader sends the normal in place of the color. The span shader
recovers the point in model space from the screen position and the depth, exactly every
4 or 8 pixels and linearly in between (`eachPixel()`), so patterns are functions of the point,
made of one 16^3 table of smooth noise that also returns its slope (`Field`, in integers), and need no
texture coordinates. Noise that is large on the screen is computed every 4 pixels only
and interpolated along with the point. Grass and scales ask a formula of the model instead
(`models.hpp`: normal, height over the surface, coordinates on it, rows of scales).
Ice computes the color of the checkerboard where the refracted line of sight meets it, so
it reads no pixels and works in bands. Grass blows the mesh up by the height of the blades
and follows the line of sight through a 128 x 128 height map of blades; pixels that
miss are left out (`BlendMode::ALPHA`), which gives the outline blades too. The outline of
toon is the model blown up by a vertex shader, inside out and in one color. The sphere
mesh is a cube of 8 x 8 quads per face (6 x 6 on screens under 300 pixels) pushed out to
the sphere, so it has no poles; only the chosen model has a mesh in memory.
The demo takes 80 KB for the arena of the renderer and, at 320 x 240, 93 KB for the rest
(tiles, mesh, tables), in up to four blocks (`Demo::addMemory()`; a target gives a
second one with `#define SHADER3D_POOL2_BYTES` in its `config.hpp`).

## Commands

Lines for `app::hooks.command`: `-x` of the preview, `?x=` of the web page, the serial
console of a board.

| Command | |
|---|---|
| `model N` | 0 cube, 1 sphere, 2 torus |
| `shader N` | 0 to 9, in the order of the buttons |
| `light X,Y,Z` | the direction of the light |
| `stats` | prints the renderer's statistics |

## Running it

Everything needs `SHAPOGFX_PATH`, the path of a ShapoGFX checkout (1.26 or newer).

| Target | Directory | Build |
|---|---|---|
| PC preview (PNG files) | `host/` | `./preview.sh -t 3 shot.png` (the options: [starter/common](../../starter/common/README.md)) |
| Browser (WebAssembly) | `web/` | `make -C web` writes `docs/shader3d/shader3d.wasm`, the page of the live demo; `make -C web check` runs it in Node |
| Waveshare RP2350-Touch-LCD-2 | `rp2350-touch-lcd-2/` | `./build.sh`, `./run.sh` (picotool), `./monitor.sh` (Pico SDK) |
| Cheap Yellow Display (ESP32-2432S028R) | `cyd/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |
| M5Stack CoreS3 | `m5cores3/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |
| M5Stack CoreP4X | `m5corep4x/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |

The application is `app/` behind the interface of the [starters](../../starter/)
(`app::setup()`, `update()`, `draw()` and the optional `app::hooks`); a target is a
`config.hpp` and a build file, and takes its board layer and `main.cpp` from the
starter of its board.

A target's `config.hpp` sets `POOL_BYTES`, the memory of the demo (the renderer's
arena and the pool of the models).

## Waveshare RP2350-Touch-LCD-2

320 x 240 in landscape: two strips of 32 rows that take turns, both cores taking turns
at 4 rows of a strip (`APP_CONFIG_TURN_ROWS 4`). The code of the renderer and of the
shaders is in RAM (`SHADER3D_CODE_IN_RAM`, on by default). Measured on 2026-12-25
(ShapoGFX 1.31.0): 31.4 fps with the model and the shader it starts with (sphere,
water), 20.1 fps on the slowest, grass on the torus. On 2026-12-20 these were 33.2 and
20.8 fps, and 24.1 and 17.0 fps with the whole screen in every frame.

## Cheap Yellow Display

ESP32 at 240 MHz, no PSRAM, 240 x 320 SPI panel used in landscape (320 x 240),
resistive touch. Orientation, touch and colors differ between units, so the first start
(or one with a finger on the screen) asks for a calibration, kept in NVS. Strips of 32
rows go out by SPI DMA at 40 MHz while the next one is drawn, both cores taking turns at
4 rows of it. The FPU of the ESP32 has no division or root, only first approximations of
them, which `inverse()` and `inverseSqrt()` refine (`app/common.hpp`). The demo's memory
is two blocks, 132 KB (what the largest piece of RAM that the strips leave takes) and
52 KB. Measured on 2026-12-25 (ShapoGFX 1.31.0): 26.7 fps with the model and the shader
it starts with (sphere, water), 15.7 fps on the slowest, grass on the torus. On
2026-12-20 these were 27.2 and 16.3 fps, and 20.1 and 13.6 fps with the whole screen in
every frame. The
noise and the tables of the shaders are kept in internal RAM (`cyd/main/linker.lf`):
in flash they can push a shader out of the cache at every pixel, which made a frame
ten times as long.

## M5Stack CoreS3

ESP32-S3 at 240 MHz, 320 x 240 SPI panel, touch. Both cores draw with a render context
each, in strips of 16 rows. The demo's memory is two blocks: 112 KB in internal RAM
(the arena, the mesh and the noise) and 64 KB, which goes to PSRAM (the tiles of the
buttons); all in PSRAM, the frame took 2% longer. The noise and the tables are in
internal RAM as on the CYD (`m5cores3/main/linker.lf`: 2 to 8% faster), and so is the
renderer's scanline loop. Measured on 2026-12-25 (ShapoGFX 1.31.0) on the
sphere: none 81.2, water 27.9, ice 25.6, rock 34.7, metal 39.1, grass 22.0, scales 35.0,
lava 34.7, toon 55.2, wood 37.5 fps; grass on the torus 16.3 fps. With the whole screen
in every frame (sending it over SPI caps that at about 30 fps) water was 21.8 fps
instead of 28.2, and grass on the torus 13.9 instead of 16.7 (measured back to back on
2026-12-20).

## M5Stack CoreP4X

ESP32-P4 at 400 MHz, the whole 480 x 480 panel, touch; the shaders are on the right
in one column. Both cores draw with a render context each, in strips of 40 rows. The
demo's memory (192 KB) goes to PSRAM, the internal RAM having no piece that large after
the strips; in internal RAM (with strips of 8 rows) a frame took as long. The model is
about 4.5 times as many pixels as at 320 x 240, and the frame rate is that of the
shaders' work per pixel (water: about 1300 cycles a pixel). `shaders.cpp` is compiled
with `-ffast-math` here (`m5corep4x/main/CMakeLists.txt`): nothing in it looks at NaN,
infinity or errno, its comparisons and clamps become `fmax.s` / `fmin.s` instead of
branches, and a few pixels of a picture change by a step (water and grass 9 to 11%
faster). A faster 1 / sqrt (from the bits of the number and two steps of Newton: 22
cycles instead of 49 alone) made no difference: in the shaders the root of the FPU runs
while the instructions after it go on. The picture being 400 rows or more, the span
shaders shade every other pixel and take the mean of the two neighbors for the pixels
between (`Uniforms::sparse`, on any platform, the browser too): 10 to 35% faster, with
edges and blades of grass a little softer across; toon shades every pixel, being too
cheap to gain. Measured on 2026-12-25 (ShapoGFX 1.31.0) on the sphere: none 98, water
15.4, ice 14.3, rock 19.2, metal 23.2, grass 11.3, scales 21.4, lava 18.8, toon 46.0,
wood 20.6 fps; grass on the torus 8.5 fps (on 2026-12-20 with every pixel shaded: water
13.6, grass 8.5, torus 6.3; before the square of the model and `-ffast-math` too: none 81, water 12.6, grass 7.8,
toon 38.5, grass on the torus 5.3 fps).
