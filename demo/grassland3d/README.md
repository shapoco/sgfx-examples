# grassland3d

Live: <https://shapoco.github.io/sgfx-examples/grassland3d/>

A grassland
under a summer sky, made for the M5Stack CoreP4X (480 x 480) and the browser. The
world is procedural (`world.cpp`: value noise for the hills, the flower patches and
the cloud cover; seeded placement of the trees and rocks).

#### Terrain

The terrain (`terrain.cpp`) is four rings of quads around the camera (cells of 0.5, 2, 8 and
32 m, each ring snapped to its grid so the mesh does not crawl; the innermost ring
is that fine because triangles crossing the near plane are dropped, not clipped),
whose heights, normals and sand are cached per ring and rebuilt only when the
snapped center moves. The edge of the cloud shadows is set by `SHADOW_BEGIN` and
`SHADOW_FULL` (`world.hpp`).

#### Grass

All rings are drawn with the grass (`grass.cpp`): a span
shader that follows the ray of a pixel from the top of the grass (up to about 0.3 m
over the mesh) down to the mesh, in 2 to 20 layers by the height of the grass on the
screen, until it meets a blade of a height map (a tile of 1 m, 128 x 128 texels with
mip levels, drawn blade by blade at startup; there is no picture of grass), and colors
it by the height and the tint from a table per light and haze. The tints run from deep
green over bright to yellow green, in patches of three sizes of noise (2, 8 and 47 m),
and turn to yellow green within 4 m over a lake (`patchOf()`). A march starts a
little above where the ones to the left and in the row above ended, and two pixels share
one, so it reads about 1.5 texels per pixel. The vertices carry no color but
what the shader needs: the light (slope and cloud shadow), how steeply the ray meets
the ground, and the sand. Everything else (position, the grass' height, patches of
color, the warp of the map that hides its tile, the gusts of wind that shear the march)
is evaluated every 32 pixels (64 near the camera).

#### Lakes

The lakes (`water.cpp`): the hollows under the water level (`World::waterLevel()`, a
tenth of the way up the range of heights over the fields) are water. The terrain
mesh is cut at that plane: cells under it are left out and the triangles the
shore crosses are clipped to it on the CPU (the crossing points go after the
ring's grid vertices), so the surface's plate meets the ground along the mesh's
own shoreline; without the cut, the renderer would have to sort the plate against
ground dipping under it, which it does per overlapping span interval, and the far
shore would be jagged by whole spans. The surface is a plate at that height (a fan
of rings around the camera, the sectors behind it left out) in the scene, so that
what stands in the water (rocks) is sorted against it span by span and sinks.
It is painted by a span shader (see [Custom shaders](https://github.com/shapoco/shapo-gfx/blob/main/spec/10_custom_shaders.md); the sample is built with
`SHAPOGFX3D_SHADER=1` and needs it: without it the ground shows the values meant for its
shader).

The slope of the surface is a sum of 16 sines of 0.2 to 20 m, each going its own way at the speed of a
deep-water wave of its length, so nothing repeats; a row shows the 8 its resolution
fits. Because the camera never rolls, the point of the surface moves evenly along a
row and the phase of every wave is linear in the column; the slope is evaluated every
8 pixels and linear in between, the three longest waves shift the phases of the
others, and patches of wind scale it. The color is looked up in a ramp by the elevation
the surface reflects (the row's, plus the slope): the sky (`Sky::rowColor`) over the
water's own color by a Fresnel-like share, one ramp per step of the haze. On top come
the mirror images of the hills and trees beyond the water (silhouettes: the row they
reach down to, per 8 columns, from a march over the mesh's heights, up to two stretches
of land behind one another; clouds, rocks and cubes are not mirrored), the glitter of
the sun (where the slope is near the one that mirrors it), and in the shallows the
sand, by the depth from a 256 x 256 map of it (4 m per texel, made at startup).
`GRASSLAND3D_WATER_DETAIL` (`water.hpp`) leaves out the glitter (1) or the mirror images
too (0); only the rows the march found water on are prepared. The cubes' environment
map traces the lakes itself.

#### Beaches

The beaches: ground up to about 0.2 m over the water is sand, wet at the edge, and
gives way to grass up to about 0.5 m, both limits varying along the shore
(`World::sandiness`, `SAND_FULL` / `SAND_END` in `world.hpp`). The
grass' shader shows sand up to a height of the map that rises with the sandiness, so the
tallest blades go last; the triangles of the coarse rings are cut once more where the
sand ends.

Trees do not grow in the water nor flowers under 1 m over it (where sand may show), rocks wholly under it are
left out, butterflies and the camera stay above it (the director's ground is the
water where the ground is under it, and lake shots prefer viewpoints on the
shore), and the sun's image in the surface gets a lens flare when it lies on water
in view (`Water::sunImage`).

#### Trees and rocks

Trees and rocks (`flora.cpp`) are
billboards from pictures of their meshes drawn at startup (a tree's billboard is
two cards, the trunk's narrow strip and the crown's wide one, measured from the
painted texels, so that little of the transparent picture is scanned), and the
meshes themselves when near, lit by the renderer, with the cloud shadow and the haze
put over that by a vertex shader (one value of each per object). Half of the trees are shrubs: the upper half of a
crown standing on the ground, no trunk (far, one card of the picture's crown down to its
middle).

Trees are 4 to 12 m, the largest three times the smallest. They gather loosely
on the low ground (hollows, valleys, the lake shores) and are rare on the heights:
each jittered 32 m grid cell keeps its tree with a chance that is a logistic
curve of how much of the ground 60 and 120 m around lies higher (`World::lowness`:
0 on a hilltop, 1 in a hollow, about a half on a slope, where the chance is even).

A broadleaf tree is a
trunk with three roots running out of its foot into the ground (three-sided
pyramids in the bark's color) and forking into four limbs under a
crown (`crown.cpp`) of 42 balls of leaves (two shapes). A ray meets four shells around
each ball, the outer ones with few leaves from a map of them, the innermost closed; the
hit is lit by the normals of the ball and of the whole crown, darker in the crevices.
Tracing that takes about 500 cycles per ray on an ESP32-P4, so near crowns are traced
into pictures (64 to 256 texels square by their size on the screen, brightness only, up
to ten trees) of which 4096 texels are renewed per frame: each tree shows one picture
while its other one is traced, once the view of it is off by about a pixel. A picture
stands in the scene facing the eye it was traced for; a span shader puts the colors,
haze and cloud shadow in (about 21 cycles per pixel), and the middle without holes
is drawn as an opaque piece, so that nothing is drawn behind it. The far trees' picture
is painted with the same crown.

A rock is a ball of 320 triangles cut
by 13 planes and roughened by noise (three shapes), with normals between the smooth and
the flat ones, moss on top and occlusion in the vertex colors and a 128 x 128 texture of
stone with cracks and lichen made at startup. Towards the ground a vertex shader turns
its color into that of the lit grass or sand around it (`Grass::averageColor`), by the
height over the ground's plane with an uneven edge, so it seems to grow out of the
ground; the far ones' picture is painted the same way. The feet of the cards
stand on the ground as the terrain mesh draws it (`Terrain::heightAt` follows the
mesh's triangles), not on the heightfield, so the far ones do not float where the
coarse rings cut across a slope.

#### Flowers

The flowers are at most one per 1 m cell within
48 m, everywhere but thicker in the patches of the density map, visited by 4 m
blocks (density and view test per block, nearest first), leaning their own way by up
to 20 degrees (so the switch between the levels does not show) and swaying in the wind, in three levels of detail by the size of the head on the
screen: geometry above about 18 pixels (five six-cornered petals, white at the
root and colored towards the tip, bending up into a bowl, on a stem that is a
thin triangle facing the camera; 21 triangles), a card above 4 pixels (a picture of
that geometry seen from the side a little above, tinted by the vertex color, with
a line for a stem up to 60% of the card distance) and a point beyond (2 pixels,
then 1); the cards collected in a frame go out as one primitive per material.

#### Sky

The sky (`sky.cpp`): the gradient is a plate behind the scene, in a layer without depth, that
a span shader paints one color per row (from the camera's pitch and
field of view); it covers the frame, so the clear is disabled; the clouds are alpha-textured quads cropped to their picture; the
sun is a glow with a lens flare whose strength follows the cloud cover in its
direction, and a smaller flare appears at the sun's image in each cube face turned
towards the camera: a face is a plane mirror, so the image is where the sun's
direction mirrored in the face, cast from the eye, meets the face's plane; the
flare is there while the image lies within the face and no nearer cube stands
between the eye and it (the slab test of the segment to the image against the
other seven cubes), and gone as soon as it leaves it.

#### Butterflies

The butterflies (`butterflies.cpp`) are flapping white wings shedding additive 1-pixel
points (each wing a fan over its outline: six corners at a distance, ten within
6 m of the camera), `POINTS` of the scene like everything else.

#### Mirror cubes

The cubes (`cubes.cpp`) are eight mirror
cubes of 88 m floating 200 m up, a block that turns slowly while one cube at a time
rolls a quarter turn: at startup the world around them is traced from the block's
center into a 1024 x 256 environment map for the renderer's `ENV_MAP` (`envmap.cpp`: above the
horizon each texel is the sky's gradient, the glow and the disc of the sun and the
pictures of the clouds, below it the terrain marched along the ray, shaded by its slope, the
flowers and the cloud shadows and hazed by the distance, the lakes where the ray
meets the water first, and the trees' crowns and the rocks as ellipsoids blended
in by the share of the texel's cone they cover, so that even those smaller than a
texel leave their color). That takes seconds on a device; a callback
(`Demo::setProgress()`) lets it show a gauge (`Demo::drawGauge()`) meanwhile. The renderer interpolates the map's coordinates
linearly between vertices, which a face filling the screen cannot hide (a straight
edge of the world is a curve in the map): the faces turned towards the camera are put as grids of
up to 6 x 6 quads, finer the nearer the cube, and the faces turned away are not put
at all. The lens flare of the sun is withheld while a cube hides it.

#### Director

The director (`director.cpp`) cuts every 20 seconds to a new shot (the cubes, a tree, a rock,
flowers, butterflies or the landscape, framed off center and panning, dollying,
zooming, tilting, orbiting or rising, with a lens of 36 to 55 degrees; a viewpoint
inside a tree, a shrub or a rock is never taken, one right beside them avoided,
and a travelling move is shortened until its far end is clear, by
`World::insideObject`), fading to
white and back; a tap or a click fades out at once while the move goes on, so the
camera never jumps. The frame rate is drawn faintly in the top right corner.

#### Frame pipelining and command line

`Demo::drawBand()` draws any band of rows, so two cores can share a frame; given a
second renderer arena, `Demo` keeps two frames (scene, sky and water row
colors, overlay), so `update()` can build the next one on one
core while other cores still draw the one `present()` made current, and
`stageUs()` reports the time of each stage of the update for the device's log.

The browser page takes `?screen=WxH` (default 480 x 320); the preview takes the
time, the size, a frame count and the interval between frames on the command line.

## Commands

Lines for `app::hooks.command`: `-x` of the preview, `?x=` of the web page, the serial
console of a board.

| Command | |
|---|---|
| `subject N` | every shot is of one subject: 0 cubes, 1 tree, 2 rock, 3 flowers, 4 butterflies, 5 landscape, 6 lake |
| `camera X,Y,Z,YAW,PITCH` | holds the camera there (meters, degrees) |
| `tree3d D` | trees nearer than D times their scale are drawn as geometry |
| `stats` | prints the frame rate, the detail of the grass and the triangle and span counts |

## Running it

Everything needs `SHAPOGFX_PATH`, the path of a ShapoGFX checkout (1.32 or newer).

| Target | Directory | Build |
|---|---|---|
| PC preview (PNG files) | `host/` | `./preview.sh -t 3 shot.png` (the options: [starter/common](../../starter/common/README.md)) |
| Browser (WebAssembly) | `web/` | `make -C web` writes `docs/grassland3d/grassland3d.wasm`, the page of the live demo; `make -C web check` runs it in Node |
| M5Stack CoreP4X | `m5corep4x/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |
| M5Stack CoreS3 | `m5cores3/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |

The application is `app/` behind the interface of the [starters](../../starter/)
(`app::setup()`, `update()`, `draw()` and the optional `app::hooks`); a target is a
`config.hpp` and a build file, and takes its board layer and `main.cpp` from the
starter of its board.

A target's `config.hpp` also sets `TWO_SCENES` (the scene in two copies, so that
`update()` of the next frame overlaps the drawing: `app::hooks.present`),
`ARENA_BYTES`, `ARENA_FAST`, `FRAME_BUDGET` and `LOG_SECONDS`. `host/` builds the
two-copy path with `-DGRASSLAND3D_TWO_SCENES=1`, for checking that it draws the same
picture.

## M5Stack CoreP4X

ESP32-P4 at 400 MHz, 480 x 480 MIPI-DSI panel, touch. The update is pipelined
with the drawing: the scene is kept in two copies (two renderer arenas), core 1
draws the frame presented while core 0 builds the next one and then joins the
drawing; the frame is drawn in strips of 40 rows taken by whichever core is free
(one render context each), each core into one of its own two buffers in internal
RAM, a strip pushed into the DSI framebuffer by the PPA while the next one is
drawn. The demo's pool and arenas are in PSRAM (through the 256 KB L2 cache they
cost the same as internal RAM here), the code runs from flash (QIO, 80 MHz) and
PSRAM (XIP), and the number of layers of the grass adapts to a budget of 1/20 s.
The serial console gets, every 2 seconds, the frame rate, the detail of the grass and
the triangle and span counts, and every 5 seconds the board's times per frame.
Measured on 2026-12-25 (ShapoGFX 1.31.0) over one shot of each subject (`subject N`):
18 to 26 fps where grass or trees fill the picture, 30 to 45 fps in the open views.

## M5Stack CoreS3

ESP32-S3 at 240 MHz, quad PSRAM, 320 x 240 SPI panel, touch. Strips of 16 rows go
out by SPI DMA at 40 MHz. The pool and the scene's state are in PSRAM; the two arenas
(96 KB each), the shader of the grass and the rasterization side of the renderer
(`SHAPOGFX3D_HOT_ATTR`) are in internal RAM. The arenas are taken before the strip
buffers (`APP_CONFIG_RESERVED_BYTES`, `APP_CONFIG_RESERVED_BLOCKS`): after them the
second one no longer fits in internal RAM, and in PSRAM it cost 1 to 2 fps. To leave
room for the rest, FreeRTOS, the heap and the ring buffers run from flash and there is no
separate DMA pool (`sdkconfig.defaults`; about 1 % of the frame rate): 40 KB of internal
RAM are free when the frame loop starts, 27 KB of them in one piece. The terrain
has a quarter of the triangles (`GRASSLAND3D_TERRAIN_CELLS=8`): small ones cut the rows
of the grass into short spans, whose preparation outweighed the marching. Measured on
2026-12-25 (ShapoGFX 1.31.0) over one shot of each subject (`subject N`): 22 to 28 fps
with grass or trees filling the picture, 30 to 32 fps in the open views; about 7 s to
start.
