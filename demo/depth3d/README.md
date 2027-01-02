# depth3d

Live: <https://shapoco.github.io/sgfx-examples/depth3d/>

A ring of standing stones on a moor: twelve uprights and a fallen one, three
trilithons in a horseshoe, a leaning outlier and boulders in the grass. A low sun, 17
degrees high, casts long shadows over the ground; the camera circles the stones, rising
and sinking a little, nearing and receding (20 +- 3 m from the center: `ORBIT_R` and
`ORBIT_SWING` in `app/depth3d.cpp`). Haze swallows the distance, and the stones across the ring with it.

Dragging the scene turns the camera around the stones and lifts or lowers it (from just
above the grass to 70 degrees above the ring). The arrow in the upper right corner is the
sun's light seen from above, the top of the circle being away from the camera: drag
either end to move the sun (from 6 to 70 degrees high; the arrow is as long as the
circle's diameter when the light is level, shorter as the sun rises). The sun stays
where it is put; the camera stays where it is dragged for 5 seconds, then goes on
circling from there, gathering speed and going back to the height and distance of its
round. Three buttons in the lower right corner
switch the features of the renderer that make the picture, each built with an option
of ShapoGFX (1.28 or newer):

| Button | Feature | Option |
|---|---|---|
| FOG | Fog, exponential squared, in the color of the sky at the horizon | `SHAPOGFX3D_FOG=1` |
| SHADOW | A depth map drawn from the sun while the scene is built (a shadow map), read by the span shaders of the stones and the ground | `SHAPOGFX3D_DEPTH_MAP=1`, `SHAPOGFX3D_SHADER=1` |
| DOF | Depth of field: what lies away from the center of the ring blurred by `depthOfField()`, from the depth that `render()` writes along with the picture | `SHAPOGFX3D_DEPTH_OUTPUT=1` |

See [Fog](https://github.com/shapoco/shapo-gfx/blob/main/spec/09_scene_construction.md#fog-shapogfx3d_fog),
[Depth maps](https://github.com/shapoco/shapo-gfx/blob/main/spec/09_scene_construction.md#depth-maps-shapogfx3d_depth_map),
[reading them in shaders](https://github.com/shapoco/shapo-gfx/blob/main/spec/10_custom_shaders.md#fog-and-depth-maps) and
[Depth output](https://github.com/shapoco/shapo-gfx/blob/main/spec/12_rendering_pipeline.md#depth-output-shapogfx3d_depth_output) and
[Depth of field](https://github.com/shapoco/shapo-gfx/blob/main/spec/12_rendering_pipeline.md#depth-of-field-depthoffield)
in the specification of ShapoGFX, and the [user guide](https://shapoco.github.io/shapo-gfx/ug/en/gfx3d/depth.html).

The scene is built for any screen: 46 degrees from the top to the bottom of a wide one,
the same width on a narrow one, which shows more sky (the CoreP4X uses its whole square
panel).

How it is made:

- The stones are rough hexagonal prisms with flat faces, 28 of them, about 1100
  triangles, generated once at the start in world coordinates as packed vertices (44 KB).
  The vertex shader of the stones puts their color in the vertex color and the sun on the
  face (the cosine of its angle) in the texture coordinate u (`ShaderFlags::UV`).
- The ground is a square of 340 m around the eye, cut off in front of the near plane each
  frame (the renderer drops triangles that cross it). Its span shader computes the
  point of the ground of every 16th pixel from the screen position and the depth
  (`Lighting::screenToWorld`), its color from two octaves of value noise, and draws
  the colors linearly in between.
- The shadow map is an orthographic view along the sun's light over the stones (31 m
  wide, 17 m high with the sun 17 degrees high, taller as it rises; 256 x 176 texels on the CoreP4X, 192 x 128 on the CoreS3 and the RP2350, 128 x 96
  on the CYD). The ground is not drawn into it; the stones are drawn with
  `DepthMapFlags::CULL_FRONT`, by their faces turned away from the sun, so that a face
  in the sun never shadows itself ("second depth"). The span shaders walk each span
  with a `DepthMapWalker` (soft edges: `filter`) and draw each run of pixels with the
  sun or without. The map has tiles (`DepthMap::tiles`, the nearest and farthest depth
  of each 8 x 8 texels), which let the walker pass over open ground and the inside of
  shadows by 16 pixels at a time.
- The sky is a gradient drawn before the 3D picture (`disableClear()`): the color of the
  fog at the horizon, blue above.
- The fog is exponential squared, density 0.03: the stones across the ring, about 29 m from
  the camera, are more than half lost in it.
- The depth of field: each core renders its rows (a board's strip, in pieces of at most
  `DEPTH3D_DEPTH_ROWS`) straight into the strip with a `DepthOutput`, renders the rows
  the blur reads above and below them (`DepthOfField::readRows()`: every other one of
  4 rows above and below, 3 rows in all) into a buffer of their own, and blurs the piece
  in place by `depthOfField()` through row pointers. In focus at the center of the ring
  (the distance from the camera to it), sharp within 20% of it (the trilithons), the
  weight of the blur 3 x (|d - focus| / d - 0.2) beyond; the blur is a box of 8 pixels at half the
  resolution (`size = 2`). A coarse blur: what is in focus leaves a little of its color
  in the blurred background around it.

## Commands

Lines for `app::hooks.command`: `-x` of the preview, `?x=` of the web page, the serial
console of a board.

| Command | |
|---|---|
| `fog 0\|1`, `shadow 0\|1`, `dof 0\|1` | switch a feature, as the buttons do |
| `hold T` | stop the scene at T seconds (-1: let it run): the camera stays where it is |
| `cam AZ EL`, `sun AZ EL` | put the camera / the sun at an azimuth and elevation in degrees, as dragging does (the camera goes on circling 5 seconds later unless the scene is held) |
| `pcf 0\|1` | hard or soft edges of the shadows |
| `fogd D` | the fog's density (0.03) |
| `aperture A`, `zone Z`, `dofsize N` | the depth of field's aperture (3) and sharp zone (0.2), its blur (1, 2, 3: a box of 4, 8, 16 pixels, up to the initial `DEPTH3D_DOF_SIZE`, 2) |
| `stats` | prints the renderer's statistics of the next frame |

## Running it

Everything needs `SHAPOGFX_PATH`, the path of a ShapoGFX checkout (1.28 or newer).

| Target | Directory | Build |
|---|---|---|
| PC preview (PNG files) | `host/` | `./preview.sh -t 3 shot.png` (the options: [starter/common](../../starter/common/README.md)) |
| Browser (WebAssembly) | `web/` | `make -C web` writes `docs/depth3d/depth3d.wasm`, the page of the live demo; `make -C web check` runs it in Node |
| Waveshare RP2350-Touch-LCD-2 | `rp2350-touch-lcd-2/` | `./build.sh`, `./run.sh` (picotool), `./monitor.sh` (Pico SDK) |
| Cheap Yellow Display (ESP32-2432S028R) | `cyd/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 6.1) |
| M5Stack CoreS3 | `m5cores3/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 6.1) |
| M5Stack CoreP4X | `m5corep4x/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 6.1) |

The application is `app/` behind the interface of the [starters](../../starter/)
(`app::setup()`, `update()`, `draw()` and the optional `app::hooks`); a target is a
`config.hpp` and a build file, and takes its board layer and `main.cpp` from the
starter of its board. A target's `config.hpp` sets `POOL_BYTES`, the demo's memory,
and may give more blocks (`DEPTH3D_FAST2_BYTES` and `DEPTH3D_FAST3_BYTES` of the fast
memory, `DEPTH3D_POOL2_BYTES` of the large one), the size of the shadow map
(`DEPTH3D_MAP_W`, `DEPTH3D_MAP_H`), the renderer's arena (`DEPTH3D_ARENA_BYTES`, 96 KB),
the rows rendered at once with the depth of field (`DEPTH3D_DEPTH_ROWS`, a strip or a
core's turn at one) and its blur (`DEPTH3D_DOF_SIZE`). The blocks are filled in the order
given, the first with what is read the most: the arena, the shadow map, the depth of
field's working memory.

## Measured

Frames per second on 2026-12-25 (ShapoGFX 1.31.0), the scene held at 20 seconds
(`hold 20`), with nothing, each feature alone and all three:

| Board | Screen | None | Fog | Shadow | DOF | All |
|---|---|---|---|---|---|---|
| M5Stack CoreP4X | 480 x 480 | 31.2 | 24.6 | 17.7 | 23.0 | 12.6 |
| M5Stack CoreS3 | 320 x 240 | 22.4 | 20.6 | 14.2 | 19.1 | 10.7 |
| Cheap Yellow Display | 320 x 240 | 18.8 | 16.6 | 11.7 | 14.3 | 8.2 |
| RP2350-Touch-LCD-2 | 320 x 240 | 24.6 | 22.4 | 16.4 | 20.2 | 11.9 |

On the CoreP4X the depth of field's margins and depth output took 3 ms of a frame, its
filter 12 ms (2026-12-22). The boards with short strips pay more
for the margins (rendered twice: once more for the strip above or below).

The shadows cost in two places: `update()`, which draws the stones into the map on one
core (about 4 ms on the RP2350, 5 ms on the CoreP4X, 7 ms on the CYD, 9.5 ms on the
CoreS3, whose map is in PSRAM), and the span shaders, which walk the map. On the CoreS3 and the
CYD `update()` itself (the vertex stage of 1100 triangles) takes 14 ms of a frame.

## Waveshare RP2350-Touch-LCD-2

320 x 240 in landscape: two strips of 32 rows that take turns, both cores taking turns
at 16 rows of a strip (`APP_CONFIG_TURN_ROWS 16`: with the depth of field each turn
renders 3 more rows for the blur). The code of the renderer and of the shaders is in
RAM (`DEPTH3D_CODE_IN_RAM`, on by default; the depth of field's filter in RAM as well
made no difference). The demo takes 232 KB: the arena, a shadow map of 192 x 128, the
stones and the depth of field's memory (20 KB per core).

## Cheap Yellow Display

ESP32 at 240 MHz, no PSRAM, 320 x 240 in landscape, resistive touch (calibrated at the
first start). Strips of 32 rows, both cores taking turns at 12 rows of one. The demo's
memory is three blocks: 132 KB (an arena of 80 KB, a shadow map of 128 x 96 and the depth
of field's working memory), 10 KB and 48 KB (the stones and the rest of the depth of
field's, 17 KB per core in all). The shaders are in internal RAM (`cyd/main/linker.lf`;
the depth of field's filter there as well made no difference).

## M5Stack CoreS3

ESP32-S3 at 240 MHz, 320 x 240, touch. Both cores draw, in strips of 16 rows. The
renderer's arena is in internal RAM; the shadow map finds no room left there and goes
to PSRAM with the rest (the map in internal RAM and the arena in PSRAM was 3% slower),
but for the depth of field's working memory (12 KB in internal RAM).

## M5Stack CoreP4X

ESP32-P4 at 400 MHz, the whole 480 x 480 panel, touch. Both cores draw, in strips of 40
rows. The arena and the depth of field's working memory (30 KB) are in internal RAM;
the shadow map (256 x 176), the stones and the depth of the rows go to PSRAM, the
internal RAM having no larger piece for them after the strips (32 KB at most). The
working memory in internal RAM rather than PSRAM made no measurable difference.
