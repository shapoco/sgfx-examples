# rig3d

Live: <https://shapoco.github.io/sgfx-examples/rig3d/>

A low-poly cat on a square floor of 3 x 3 m with four boxes on it, 20 to 42 cm high. The
cat is a skinned mesh (284 triangles, 21 bones, a texture of 256 x 128) with seven
motions, made in Blender (`assets/cat/`) and converted to C++ by gltf2cpp
(`make_models.sh`). Each frame `gfx3d::rig::Instance` poses its skeleton from the
motions, mixed by weight, and the renderer bends the mesh by the joints in its vertex
stage (`SHAPOGFX3D_SKIN=1`, ShapoGFX 1.29 or newer).

Tap the floor or the top of a box to send the cat there, walking; double tap to make
it run. From the floor it jumps onto a box, from a box it jumps down to the floor (and
from one box to another by way of the floor). To a point of the floor beyond a box it
goes over the box: up onto it and down on the far side. It does not look for a way
around anything else. Dragging turns the camera around the cat and up or down.
Left alone for 10 seconds, the cat wanders about by itself, to places it can go
straight to.

See [3D skeletal animation](https://github.com/shapoco/shapo-gfx/blob/main/spec/13_3d_skeletal_animation.md)
in the specification of ShapoGFX and the [manual page](https://shapoco.github.io/shapo-gfx/ref/gfx3d/rig.html).

How it is made:

- The motions are idle, walk, run, jump, air, land and drop, all in place: the
  application moves the cat. `Instance::pose()` and `blend()` mix up to three at a
  time: idle, walk and run by how fast the cat goes, the leap's motions over them while
  it leaps. The gait goes by the way covered (0.23 m per cycle of the walk, 0.6 m of
  the run), so the feet keep their pace whatever the speed.
- The cat steers towards where it goes at a limited rate of turn (2.4 rad/s walking,
  3.2 running) while it goes on, slower into a sharp turn, so it goes round in a curve.
  Its spine, neck and head turn into the curve by `Instance::rotate()` about the
  world's up in each bone's own space (taken from the bind pose), by an amount that
  follows the rate of turn, and its tail follows the curve the other way; running, its
  hips lean into the turn. When the point 22 cm ahead of it would be in a box (or off
  the floor, or off the top it stands on) it stops and turns on the spot; facing its
  goal and still blocked, it gives up. Before it sets off across the floor, the
  straight way to its goal is tried against the boxes: the first box on it is where
  it leaps up, and from there the next leg is a drop towards the goal.
- A leap: the cat walks to a point in front of the side of the box that makes the way
  shortest (30 cm away to jump up, 13 cm inside the edge to jump down), turns to face
  it, and plays the jump (or drop) motion. It leaves the ground at frame 8 and flies a
  parabola (g = 9.8 m/s^2, 12 cm above the higher surface) straight ahead, with the air
  motion in flight and the landing from 2 frames before it touches down.
- The shadow is a dark ellipse under the cat on the surface below it, larger and fainter
  as the cat rises, cut to that surface (the floor or the top of a box), drawn
  translucent.
- The floor and the boxes are quads with a color per vertex, built once at the start.
- The camera looks at a point between the middle of the floor and the cat and follows
  it with a lag. A tap is turned into a ray by `screenToRay()` and tried against the
  boxes and the floor.

## Commands

Lines for `app::hooks.command`: `-x` of the preview, `?x=` of the web page, the serial
console of a board.

| Command | |
|---|---|
| `tap X Y`, `dtap X Y` | a tap / a double tap at (X, Y) of the screen |
| `go X Z [run]` | send the cat to (X, Z) of the floor, or of the top of the box there (m) |
| `wander 0\|1` | the cat wanders about when left alone, or not |
| `hold T` | stop the scene at T seconds (-1: let it run) |
| `cam AZ EL` | put the camera at an azimuth and elevation in degrees, as dragging does |
| `stats` | prints the renderer's statistics of the next frame |

## Running it

Everything needs `SHAPOGFX_PATH`, the path of a ShapoGFX checkout (1.29 or newer).

| Target | Directory | Build |
|---|---|---|
| PC preview (PNG files) | `host/` | `./preview.sh -t 3 shot.png` (the options: [starter/common](../../starter/common/README.md)) |
| Browser (WebAssembly) | `web/` | `make -C web` writes `docs/rig3d/rig3d.wasm`, the page of the live demo; `make -C web check` runs it in Node |
| Waveshare RP2350-Touch-LCD-2 | `rp2350-touch-lcd-2/` | `./build.sh`, `./run.sh` (picotool), `./monitor.sh` (Pico SDK) |
| Cheap Yellow Display (ESP32-2432S028R) | `cyd/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |
| M5Stack CoreS3 | `m5cores3/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |
| M5Stack CoreP4X | `m5corep4x/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |

The application is `app/` behind the interface of the [starters](../../starter/)
(`app::setup()`, `update()`, `draw()` and the optional `app::hooks`); a target is a
`config.hpp` and a build file, and takes its board layer and `main.cpp` from the
starter of its board. A target's `config.hpp` sets `POOL_BYTES`, the demo's memory (84
KB on the boards: the renderer's arena of 64 KB, the floor's and the boxes' vertices, 9
KB, and the cat's pose, 4 KB), and may change the arena (`RIG3D_ARENA_BYTES`) and the
spans it holds per row (`RIG3D_SPAN_CAPACITY`, 128). A scene takes about 49 KB of the
arena (394 triangles) and up to 94 spans in a row.

The model (`app/model/cat.hpp`, about 92 KB of constant data, most of it the texture)
is generated by `make_models.sh` from `assets/cat/cat.glb` with
`--vertex-format packed --max-influences 2`: 1750 of the motions' 4712 keys are kept.

## Measured

Frames per second on 2026-12-23 while the cat wanders about (the picture's load hardly
changes), and the time of a frame's `update()` (posing the cat and building the scene)
and of the drawing on each core (with the first version of the cat, 276 triangles):

| Board | Screen | fps | update | draw (per core) |
|---|---|---|---|---|
| M5Stack CoreP4X | 480 x 480 | 118 | 3.6 ms | 4.4 ms |
| M5Stack CoreS3 | 320 x 240 | 29 | 7.0 ms | 5.0 ms |
| Cheap Yellow Display | 320 x 240 | 28 | 7.0 ms | 3.7 / 8.4 ms |
| RP2350-Touch-LCD-2 | 320 x 240 | 43 | 4.7 ms | 18.4 ms |

The CoreS3 and the CYD are held at their panel's pace (an SPI panel of 320 x 240), not by
the drawing.

## Waveshare RP2350-Touch-LCD-2

320 x 240 in landscape, the board's ring of 8 strips of 8 rows, both cores drawing. The
cat's model is in RAM (`RIG3D_MODEL_IN_RAM`, on by default): the texture is read for
every pixel of the cat, through the 16 KB XIP cache the renderer's code also goes
through.

## Cheap Yellow Display

ESP32 at 240 MHz, no PSRAM, 320 x 240 in landscape, resistive touch (calibrated at the
first start). Two strips of 16 rows that take turns, both cores drawing.

## M5Stack CoreS3

ESP32-S3 at 240 MHz, 320 x 240, touch. Both cores draw, in strips of 16 rows.

## M5Stack CoreP4X

ESP32-P4 at 400 MHz, the whole 480 x 480 panel, touch. Both cores draw, in strips of 40
rows.
