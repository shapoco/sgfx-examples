# metaball3d

Live: <https://shapoco.github.io/sgfx-examples/metaball3d/>

Eight metaballs that gather loosely before a checkerboard and flow together, made into
triangles anew in every frame by `Graphics3D::putMetaballs()` (see
[Metaballs](https://shapoco.github.io/shapo-gfx/ref/gfx3d/shapes.html) in the manual).
Their radii differ a little (0.20 to 0.36), their strengths are all the same.

The screen is used in landscape: four sliders on the left, the discs of the materials and
of the shading on the right (in two columns of five, or in one of ten on a square
screen), the frame rate at the top, the name of the material at the bottom. The browser
page takes `?screen=WxH` (default 480 x 360; landscape, at least 320 x 240).

## How the balls move

Each ball has a place and a speed, changed by these forces in steps of at most 1/60 s
(`Demo::stepBalls()`; their sizes are the constants at the top of `app/metaball3d.cpp`):

- Two balls attract each other with the inverse square of their distance and repel each
  other with its inverse cube. The two are equal at 1.3 times the sum of the radii, so
  the balls gather without falling into one.
- A weak force draws every ball to the middle, in proportion to its distance from there.
- A weak force in slow waves, different ones for each ball, keeps them from coming to rest,
  and a drag takes the speed away that a throw gave them.

No ball gets further from the middle than keeps all of it on the screen.

A ball can be grabbed and dragged. It stays at its depth, the others are drawn after it,
and it keeps its speed when it is let go. The controls come before the balls that lie
below them.

## Sliders

| Slider | Range (start) | |
|---|---|---|
| Radius | x0.4 to x1.6 (x1) | factor of the radii |
| Strength | x0.2 to x3 (x1) | strength of all balls |
| Cell | 0.06 to 0.30 (0.12) | size of the cells the surface is made in: smaller is finer |
| Reach | 1.2 to 3.5 (2) | how far the field of a ball goes, in radii |

Where the free part of the triangle buffer is too small for the cells asked for, the
renderer makes them larger. The slider then shows the size used, in yellow.

## Materials

| Material | |
|---|---|
| Clay | one color, lit by the renderer: no shader |
| Mercury | liquid metal that mirrors a room |
| Water | clear, refracts the checkerboard behind it |
| Bubble | a film with the colors of a soap bubble |
| Lava | glowing cracks in a dark crust |
| Wood, Brick, Cow | anything but liquid |

All but clay are custom shaders (`app/materials.cpp`, built with `SHAPOGFX3D_SHADER=1`).
Water works out the color of the checkerboard where the refracted line of sight meets it,
so it reads no pixels and works in strips.

The mesh is a new one in every frame and has no texture coordinates. For the last four,
the vertex shader therefore works out where a vertex lies within the balls around it: the
mean of its positions relative to their centers, weighed by their fields. The pattern
moves with the balls, and where two of them merge their patterns are pulled into each
other.

The last two discs choose smooth or flat shading.

## What is drawn

From one frame to the next only the balls change, so the boards draw and send only a
rectangle around where they can be now and were in the frame before
(`hooks.frameRect`). The whole screen is drawn after a change of a control. The pictures
of the discs are drawn once by the same renderer and materials, and again when a
selection changes their rings.

`putMetaballs()` is the first and only thing in the scene, so it has the whole triangle
buffer to work in.

## Commands

Lines for `app::hooks.command`: `-x` of the preview, `?x=` of the web page, the serial
console of a board.

| Command | |
|---|---|
| `material N` | 0 to 7, in the order of the table (wood 5, brick 6, cow 7) |
| `flat N` | 0 smooth, 1 flat |
| `radius X`, `strength X`, `cell X`, `reach X` | the sliders |
| `hold T` | the balls start anew and stay where they are after T seconds, the same places on every board with the same shape of screen; negative: they move again |
| `stats` | prints the frame rate, the cell size used and the renderer's statistics |

## Running it

Everything needs `SHAPOGFX_PATH`, the path of a ShapoGFX checkout (1.33 or newer).

| Target | Directory | Build |
|---|---|---|
| PC preview (PNG files) | `host/` | `./preview.sh -t 3 shot.png` (the options: [starter/common](../../starter/common/README.md)) |
| Browser (WebAssembly) | `web/` | `make -C web` writes `docs/metaball3d/metaball3d.wasm`, the page of the live demo; `make -C web check` runs it in Node |
| Waveshare RP2350-Touch-LCD-2 | `rp2350-touch-lcd-2/` | `./build.sh`, `./run.sh` (picotool), `./monitor.sh` (Pico SDK) |
| Cheap Yellow Display (ESP32-2432S028R) | `cyd/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |
| M5Stack CoreS3 | `m5cores3/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |
| M5Stack CoreP4X | `m5corep4x/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |

The application is `app/` behind the interface of the [starters](../../starter/); a
target is a `config.hpp` and a build file, and takes its board layer and `main.cpp` from
the starter of its board. `config.hpp` sets the sizes of the renderer's arena and of the
demo's memory, which can be two blocks (`METABALL3D_POOL2_BYTES`).

## Measured

On 2026-12-27 (ShapoGFX 1.33.0) with the balls of `hold 9` and the controls as they start
(cells of 0.12, smooth), in fps. Both cores draw; the mesh is made by one of them.

| | RP2350-Touch-LCD-2 | CYD | CoreS3 | CoreP4X |
|---|---|---|---|---|
| Screen | 320 x 240 | 320 x 240 | 320 x 240 | 480 x 480 |
| Arena | 192 KB | 126 KB | 128 KB | 256 KB (PSRAM) |
| Clay | 45.3 | 31.5 | 35.2 | 73.0 |
| Mercury | 31.9 | 23.2 | 27.2 | 28.5 |
| Water | 19.0 | 15.3 | 17.7 | 14.9 |
| Bubble | 26.8 | 20.0 | 23.5 | 22.1 |
| Lava | 18.4 | 16.3 (*) | 19.1 (*) | 14.3 |
| Wood | 21.5 | 18.5 (*) | 21.8 (*) | 17.7 |
| Brick | 21.5 | 20.2 (*) | 23.1 (*) | 19.0 |
| Cow | 21.2 | 18.6 (*) | 22.1 (*) | 17.4 |
| Clay, flat | 41.7 | 28.5 | 31.3 | 73.7 |
| Update with water | 11.1 ms | 18.0 ms | 17.3 ms | 8.5 ms |
| Finest cells that fit, clay | 0.085 | 0.120 | 0.120 | 0.071 |

(*) with cells of 0.143: the coordinates these materials need make the triangles larger in
memory, and the arena does not hold them at 0.12.

The figures of the RP2350-Touch-LCD-2 and the CoreP4X were taken with a weaker attraction
between the balls (`ATTRACTION` 0.35 instead of 1), so with the balls in other places.

On the CoreP4X the picture is 480 rows, so the shaders shade every other pixel and take
the mean of the neighbors for the ones between.
