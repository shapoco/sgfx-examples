# demo3d

Live: <https://shapoco.github.io/sgfx-examples/demo3d/>

The scenes are built with `SHAPOGFX3D_SHADER=1`. The screen is used
in landscape (480 x 320 in the browser, `?screen=WxH` for another size that is wider
than high), or square on the CoreP4X. `demo3d::Demo` shows its scenes for 20 seconds each, one after the other; a
showing fades in from white and out to white (0.6 s each), and a click or a touch
starts the fade to the next one at once. Each round of the scenes shows another
camera move ("take") of each. The frame rate stands at the bottom left in
letters about a tenth of the screen's height, and at the bottom right, in letters
half as high, two lines of the renderer's statistics (arena in use and its size;
triangles and the most spans on a row), white with a translucent dark outline of one
pixel (`setTextOutline()`, `OutlineShape::CROSS`). The logo (`assets/watermark_dark_100.png`,
`model/watermark.hpp`) is added to the picture at the top left. Any band of rows can be
drawn, with a render context per core. The renderer's arena is 128 KB
(`Demo::ARENA_BYTES`), with room for 256 spans per row.

A scene is a class (`scene.hpp`: `start(width, height, take)` and `build(renderer,
t)`) with a model of its own: a glTF file and its textures, written by a Python script
in `assets/<scene>/` and converted with `gltf2cpp --vertex-format packed` into
`app/model/<scene>.hpp` (`./make_models.sh`), so
that meshes and textures are constant data that a device keeps in flash. What a
picture would be large for is painted by span shaders instead. Only the scene shown
is alive: the scenes share one block of static storage, and each is constructed anew
there when it is shown (all of them at once left the RP2350 too little heap for its
strips).

#### Plant by the window

An umbrella plant in a terracotta pot on the sill of a white wooden window, between
lace curtains that a breeze moves, the garden beyond out of focus, drops of water
glittering on the leaves; the camera pans slowly (three takes). About 580 triangles
and lines, 40 KB of constant data (11 KB of it the lace) and 56 KB of the arena.

- Garden: a 64 x 32 texture on three large quads, enlarged by a span shader that
  blends the texels every 8 pixels and dithers; spots of light out of focus are
  additive hexagons, in the same depth-sorted layer as the room, so that the garden
  costs nothing where the room hides it.
- Sill: the sun and the shadows of the frame's bars, of the pot (a capsule) and of the
  groups of leaves (round blots that move with them) are formulas of the place on the
  sill, which the texture coordinates carry (`ShaderFlags::UV`); evaluated every 8
  pixels in fixed columns, and for every pixel where that crosses the edge of a shadow.
- Pot: the vertex shader sends the light and the texture coordinates as the three
  channels of the color, so its triangles are stored as plain shaded ones, and the
  span shader looks the clay up.
- Leaves: lit from both sides by a vertex shader alone (the sun on the lit side, the
  light that comes through on the other, a ramp of greens, a gloss for the sun's and
  the sky's image), one strip of four triangles per leaflet, drawn by the standard
  spans: there are many and they are small. The midrib is a line per leaflet (three
  segments, unlit), in one of 16 materials chosen by the light the scene computes for
  the leaflet's middle. The breeze is 1/f noise (five octaves of value noise of equal
  amplitude, periods of 16 s to 1 s); it reaches each stalk at its own time and pushes
  it by the square of its speed, and the stalks swing and the leaflets flutter more the
  stronger they are pushed.
- Drops: one leaflet in three or so has one or two, each a billboard over the leaflet
  (`VertexOut::viewOffset`, brought forward by its radius so that its own leaflet does not
  cut it) drawn with `BlendMode::ADD` by a span shader (`ShaderFlags::UV`): a small glass
  ball, coarsely, with a ring that is lightest at the edge, the sun's image up and to the
  right with a glow around it, moved by the half vector that the vertex shader sends in
  the color, and the light gathered opposite; the rest of the square lets the leaf
  through. Two in five drops glint now and then: additive four-pointed
  stars that face the viewer (`VertexOut::viewOffset`), put in the last layer above
  everything (the scene makes the leaflets' matrices itself to know where).
- Lace: two sheets of 3 x 4 quads that a vertex shader blows into the room, in a layer
  without depth after everything else. The span shader blends white over what is
  behind by the density of a 128 x 128 picture of the lace times a table of the
  pleats, and reads the picture from a copy of 64 or 32 texels where the cloth is
  far away. The picture is no texture but an array of 4 bits a texel that the shader
  reads by the coordinates of an untextured material (`ShaderFlags::UV`): 11 KB for
  the three, where an ARGB4444 texture took 64 KB, and on the CYD a fifth less time.
- Wall and frame are the model's own materials (wallpaper texture, vertex colors);
  dust in the sunlight is additive points.

#### Snowy mountain

Standing on a glacier in a wide U-shaped valley that winds away out of sight, under a
deep blue sky; beyond the clouds over the valley's far end rises a range of snowy
peaks, and diamond dust glitters in the air. The camera pans or closes in on the main
peak (three takes). The world is in kilometers. About 700 to 830 triangles, 19 KB of
constant data and 90 to 110 KB of the arena.

- Ground: one field of heights (1025 x 1025 points over 72 x 42 km, made by the asset
  script: peaks of 4 to 7 km with ridged noise for their ribs and gullies, their
  slopes limited to 40 degrees, and a trough cut along a winding line for the valley)
  made into a mesh of right triangles that are split where the mesh would differ from
  the field as seen from the camera: in its outline, its light or its snow, more for
  what is near and what is seen edge on. Where the ground faces the camera, is flat or
  is hidden from where the takes stand, the triangles stay large; the hidden ones are
  left out. The vertices carry their light (the sun's, with the shadows the ground
  casts) and how well the snow lies there: on gentle slopes and in hollows, not on
  steep faces or on ridges that stand out of what is around them, more higher up;
  from 192 on, the glacier. Both are averages over as much of the field as the
  vertex's triangles cover. The mesh is two nodes: the range behind the far clouds,
  whose texture coordinates are the place across and the height, and the valley
  before them, whose coordinates are the place along the valley and across it.
- One span shader paints both: rock or snow by noise (64 x 64 values of 4 bits that
  repeat, read at two sizes, drawn out along v, down the slopes, and coarser where it
  would be finer than the pixels) against the vertices' snow, the rock lighter or
  darker by the finer noise; ice on the glacier, its edge broken into the snow by the
  noise, with light blue crevasses across it, bowed into arcs and wider towards its
  edges, by formula from the place, drawn however far away (they run together into a
  light blue sheen). The colors, by the light and the haze, are worked out every 8
  pixels; snow and ice turn white where the sun is on them (the snow #FFFFFF). The
  vertex shader adds the haze, white, by the distance, less high up where the air is
  clear.
- Sky: a quad behind everything in a layer without depth; one color per row, by the
  height above the horizon that the row looks at (worked out per frame from the
  camera), from a table of 64, with a dither.
- Clouds: two upright banks of 16 quads, one over the foot of the range in a layer
  without depth between the range and the valley, the other in the valley's bend among
  the valley's triangles. Their density is the noise at two sizes that drift at their
  own speeds against a vertical profile (a vertex color), with the places shifted by
  the dither to blur the texels; lit from above (lighter where the noise above is
  thinner).
- Diamond dust: 40 additive points that drift in a box of air before the camera and
  flash now and then; the brightest a size larger.

#### Nightmare city

A big city at night, seen from a narrow back street between low, black buildings, in
bluish greys with a little warm light here and there: far down the street, towers rise
into an overcast sky that the city lights from below. Street lamps, lit windows and a
few signs and vending machines glow in the dark; some of the lights flicker. A light
drizzle falls, seen only in the light of the lamps, signs and windows, and the water in
the street's sunken middle mirrors the towers and the lights. The far end of the street
fades into the haze. The camera walks down the street, looks down at the water and up
to the towers, or crosses the street (three takes). About 460 to 780 triangles (some of
them lines and points), 38 KB of constant data and 54 to 84 KB of the arena.

- Two depth ranges: the overcast and the towers are drawn with a projection of 40 m
  to 40 km, in layers before those of the street, which has one of 0.3 m to 2 km
  (the projection is applied as the primitives are added, so each layer can have its
  own).
- Buildings: black, one quad a face, without a shader (black vertex colors, drawn
  flat). The front faces of the nearest buildings are made each frame from a table and
  cut at the near plane, so that they are not lost as the camera passes them. Only the
  lit windows are drawn: additive quads, a lit rectangle in a soft glow, and shop
  windows in panes at street level.
- Clutter: what the street has, told by its outline rather than a texture: poles with
  their arms and transformers, wires that sag between them and across the street
  (lines) and, on the roofs, railings, water tanks on legs, machine rooms, antennas and
  the frames of signboards. Flat, dark quads whose colors carry the haze as seen from
  about where the camera goes, drawn without a shader. Against the black walls they
  would not show, so the asset script keeps only what stands out against something
  brighter (the sky, the towers, the road away from the walls) as seen from the takes,
  by casting rays past it: an upright quad from the lowest height where it does (the
  foot of a pole is left out), anything else whole or not at all. What is beyond 70 m is
  a mesh of its own.
- Towers: about 40 boxes turned this way and that, the tallest in the middle of the
  view: one quad for each face that can be seen from the takes, from the height where
  the street's buildings stop hiding it (the lower part, never seen, would still cost
  the renderer its spans on every row it crosses). The span shader draws the floors
  with a dark line between them (bands of floors far away, so that a band is at least
  3 pixels high, the line's coverage worked out per run of 16 pixels), the windows of a
  floor lit or dark four bays at a time by a hash, a floor dark now and then, the crown
  lit or dark; one color for the lit windows and one for the dark. The color carries the
  distance, and the haze is a table of the distance and the height. Every tower has red
  warning lights at the corners of its top (one on a narrow one) that slowly fade in and
  out, and three aircraft (a white light with a blinking red one below) fly slowly round
  and past them.
- Overcast: a grid of 20 quads at 650 m whose vertex color is the glow of the city
  below; the span shader draws noise of two sizes that drift, worked out every other
  pixel with the places shifted by the dither, and hazes it towards the horizon.
- Street: a few quads (exact for a flat ground, the texture coordinates being exact at
  both ends of a span), its place in meters in the texture coordinates. Where the water
  stands is the level along the street (smooth noise) against the ground, raised to the
  sides and by noise of two sizes, so the shore is ragged; both are worked out at the
  ends of each run of pixels (16 near, 8 further) and interpolated between. The water
  mirrors a 128 x 64 picture of 4 bits a texel (the towers and the overcast as seen from
  the street, blurred, made by the asset script), cut by the outline of the buildings
  beside the street (a table of their heights, mirrored black), wavering by noise; it
  mirrors more at a glance than looking down. The wet asphalt is grey grain (a 64 x 64 table of white noise of
  two sizes, a stone now and then; coarser and fainter further away, none far away) in
  four shades with a sheen of the same picture, stronger by the water and darker by the
  walls. Where the asphalt is surely dry, a run is filled from its five colors without
  the dither, which the grain hides. The lights are mirrored as streaks: from each lamp,
  sign and vending machine, a vertical streak on the rows below it, sharp in the water
  and dim and wide on the wet ground.
- Lights: each lamp is an additive halo and core facing the viewer, drawn over
  everything (so that walls never cut it) and, within 45 m, a pool of light on the
  ground and a splash on the wall, all one span shader that solves for the part of the
  span inside the circle. Signs are lit panels standing out of the walls, with a glow
  around them and a halo over everything; vending machines are dark boxes with a lit
  front, a pool of light before them and a halo.
- Rain: seen only in the light. Each frame the lights within 35 m in front of the
  camera are taken nearest first (lamps, signs, vending machines and the lit windows on
  the street, a table made by the asset script), and drops fall round each, up to 64:
  additive lines 0.68 m long falling at 15 m/s down a column through the light, each
  placed by a hash, out from the wall, in the light's color, brightest by it and fading
  with the distance from it (at each end of the line).

#### Arowana tank

A dark square pillar in a dark room, its middle a tank with glass all round and its
whole ceiling lit: sand that rises to the back, three rocks with moss, water plants
that sway, bubbles, caustics drifting over the sand, the rocks and the fish, and an
arowana that swims slowly round; the rows of lights in the ceiling of the room behind
the camera are mirrored on the front glass. The camera looks from the front and closes in, looks up
at the tank from low to one side and zooms in slowly, or circles before it without
ever seeing the pillar's back (three takes, mirrored left to right every other round).
About 630 to 750 triangles (some of them lines), 123 KB of constant data (64 KB of it
the fish's skin) and 66 to 81 KB of the arena.

- No camera goes behind the tank, so the asset script drops every face that faces
  away from all of them (the back faces of the pillar, the rocks, the sand's edges)
  and the parts of the rocks under the sand.
- Glass 16 mm thick: the water, the sand and the ceiling light end that far inside the
  pillar's faces, and bands of the pillar's grey close the gaps above and below the
  glass. Each corner has two upright lines in a dark light blue, at its outer and its
  inner corner, with the ends of the panes between them.
- Sand and rocks: one span shader. The vertices carry, in the color, the light from
  above, the kind (sand, rock, moss) and how much of the caustics reaches the face,
  and in the texture coordinates the place where the caustics fall. The caustics are
  the lesser of two 64 x 64 tiles that drift apart, and the sand has a grain of its
  own (a 64 x 64 tile).
- Water: the back and side walls are the water before the dark room, a table by the
  height with shafts of light. The surface seen from below mirrors the dark water at a
  glance and lets more of the lit ceiling through the steeper the eye looks up at it
  (the vertex shader works out how steep, so it is brighter nearer the camera); the
  span shader tilts that by the slope of the waves, from three layers of one 64 x 64
  tile of slopes at sizes that do not divide each other (0.44, 0.24 and 0.13 m, the
  last turned a quarter), each drifting its own way, so that the pattern does not show
  where it repeats.
- Fish: the model of its own (`assets/arowana/`, about 240 triangles, the normal
  map and tangents from gltf2cpp). The vertex shader bends it along a spine of 17
  points that follows its way round (a stadium) and beats the paired fins, turns
  the normal and the tangent with the spine, and sends the half vector between the
  light and the eye in the tangent space (red and green) and the light (blue). The
  skin is 256 x 128 texels of 16 bits: the normal's x and y in 5 bits each and the
  color as an index into a palette of 64, with a copy of half the size for where more
  than a texel and a half pass a pixel (the scales would flicker). The span shader
  lights the bumps against the flat skin, adds the caustics and a gloss from a table
  that runs from violet over green to gold, which makes the scales shimmer as they
  turn.
- Plants: stems with pairs of round leaves at the sides, and in the middle rosettes
  of long, pointed leaves (like sword plants), the young ones standing up and the old
  ones leaning out and drooping at their tips, each leaf a strip of 7 triangles whose
  edges' normals turn out a little, as if folded along the midrib. Swayed by a vertex
  shader (the height above the root and a phase in the texture coordinates); the
  stems are lines moved on the CPU.
- Bubbles and the mirrored lights: additive quads facing the viewer; the lights are
  the room's lamps (a grid of 3 rows of 4 panels in its ceiling, apart so that their
  images do not touch) mirrored in the plane of the front glass and clipped to it, in
  a layer without depth after the rest.

## Commands

Lines for `app::hooks.command`: `-x` of the preview, `?x=` of the web page, the serial
console of a board.

| Command | |
|---|---|
| `show INDEX [TAKE]` | holds scene INDEX (0 to 3) at its camera move TAKE (default 0) |
| `run` | back to showing the scenes in turn, from the first |
| `stats` | prints the scene, the frame rate, the arena and the triangle and span counts |

## Running it

Everything needs `SHAPOGFX_PATH`, the path of a ShapoGFX checkout (1.26 or newer).

| Target | Directory | Build |
|---|---|---|
| PC preview (PNG files) | `host/` | `./preview.sh -t 3 shot.png` (the options: [starter/common](../../starter/common/README.md)) |
| Browser (WebAssembly) | `web/` | `make -C web` writes `docs/demo3d/demo3d.wasm`, the page of the live demo; `make -C web check` runs it in Node |
| Waveshare RP2350-Touch-LCD-2 | `rp2350-touch-lcd-2/` | `./build.sh`, `./run.sh` (picotool), `./monitor.sh` (Pico SDK) |
| Cheap Yellow Display (ESP32-2432S028R) | `cyd/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |
| Pimoroni PicoSystem | `picosystem/` | `./build.sh`, `./run.sh` (OpenOCD, CMSIS-DAP), `./monitor.sh` (RTT) |
| M5Stack CoreS3 | `m5cores3/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |
| M5Stack CoreP4X | `m5corep4x/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |

The application is `app/` behind the interface of the [starters](../../starter/)
(`app::setup()`, `update()`, `draw()` and the optional `app::hooks`); a target is a
`config.hpp` and a build file, and takes its board layer and `main.cpp` from the
starter of its board.

`./make_models.sh` regenerates `app/model/` from `assets/` (the scripts that make the
`.glb` files, then gltf2cpp and img2cpp of ShapoGFX). `host/` builds the stream path
with `-DDEMO3D_STREAM=1`. A target short of RAM names a smaller arena than the demo's
104 KB with `#define DEMO3D_ARENA_BYTES` in its `config.hpp`.

## Waveshare RP2350-Touch-LCD-2

320 x 240 in landscape, both cores with a render context each, through the board's
ring of 8 strips of 8 rows (`APP_CONFIG_STRIPS 8`; 40 KB, where two strips of 80 rows
took 100 KB and left the heap about 4 KB). Each core takes the next strip with a free
buffer and draws it with `app::draw()`. In RAM are both the code of the renderer and of
the scenes (`DEMO3D_CODE_IN_RAM`) and the models of three scenes
(`DEMO3D_MODELS_IN_RAM`: read through the 16 KB XIP cache for every pixel, the lace,
then a texture, took a quarter of the frame); the arowana tank's code runs from RAM but
its 115 KB of constant data stays in flash (in RAM it left the heap 40 KB, too little
for two 80-row strips, and the board reset over and over). Measured on
2026-12-25 (ShapoGFX 1.31.0), each scene held at its first take (`show N`): 35.7 to
36.9 fps (plant by the window), 36.1 to 37.1 (snowy mountain), 32.3 to 33.9 (nightmare
city), 35.7 (arowana tank).

## Cheap Yellow Display

ESP32 at 240 MHz, no PSRAM, 240 x 320 SPI panel, resistive touch, used in landscape
(320 x 240). The
picture is sent as a stream of short strips
([`StripQueue`](https://github.com/shapoco/shapo-gfx/blob/main/spec/03_basic_types.md#strip-queue-strip_queuehpp-optional),
`app::hooks.beginStream` / `drawStream` over `Graphics3D::beginStream()` /
`finishStream()`): a ring of 8 strips of 8 rows, each core taking the next strip,
drawing the scene and, in the overlay hook, the fade and the display into it. In RAM
are the renderer's arena (104 KB) and the ring (41 KB, where two 80-row strips took
102 KB); the scenes' meshes and textures are read from flash. The
code of the renderer and of the scenes runs from IRAM
(`cyd/main/linker.lf`, about 70 KB of the IRAM that is
otherwise unused, all but 3 KB; what the nightmare city calls once a showing or once a
frame, `start()`, `build()` and `lights()`, stays in flash): from flash it shared the
32 KB cache with the textures, and a frame took half as long again (13 to 18 fps; the
scene's build 24 ms instead of 10).
Measured on 2026-12-25 (ShapoGFX 1.31.0), each scene held at its first take: 20.9 to
21.9 fps (plant by the window), 21.8 to 22.4 (snowy mountain), 19.9 to 20.9 (nightmare
city), 26.3 to 26.5 (arowana tank, whose code stays in flash: the IRAM is full); no triangle or
span dropped. On
2026-12-18 (the port in ShapoGFX 1.26.0) 111 KB of the heap were left (about 48 KB with the two
80-row strips, at the same frame rates within 3%).

## Pimoroni PicoSystem

RP2040 (two Cortex-M0+ cores, no FPU, 264 KB of
RAM; 240 x 240 ST7789 on SPI), a Pico SDK project that does not use the PicoSystem
SDK (whose frame buffer takes 115 KB). The library is built with
`SHAPOGFX3D_FIXED_POINT=1` and `SHAPOGFX3D_COMPACT_RECORDS=2`; the scenes' shaders
compute in `scalar` ([Custom shaders](https://github.com/shapoco/shapo-gfx/blob/main/spec/10_custom_shaders.md#the-numbers-of-a-vertex-shader-scalarhpp)),
so the vertex stage and the shaders call no float routine. Both cores draw with a
render context each into a ring of 6 strips of 8 rows
([`StripQueue`](https://github.com/shapoco/shapo-gfx/blob/main/spec/03_basic_types.md#strip-queue-strip_queuehpp-optional)), sent by DMA
at 62.5 MHz; the arena is 80 KB (`DEMO3D_ARENA_BYTES`; the scenes use up to 70 KB). All of the renderer's
code is in RAM (the board's `BOARD_CODE_IN_RAM`), the scenes' code, meshes and textures in
flash; the SDK's float routines are in RAM too (`PICO_FLOAT_IN_RAM=1`) for what the
scenes compute in float per frame. The clock is 250 MHz at 1.20 V. The panel is
brought up as the PicoSystem SDK does, with 16 bits per pixel, and the backlight is
driven by PWM at the SDK's default level (0..100 with gamma
2.8; 75, on 45% of the time). Any button goes on to the next scene (`APP_CONFIG_BUTTONS_TAP`); the log goes
out by SEGGER RTT. Measured on 2026-12-18 (the port in ShapoGFX 1.26.0, before it moved here; this project was built but not run): 11.5 to 13.4 fps (plant by the window),
13.1 to 14.7 (snowy mountain), 11.3 to 14.0 (nightmare city), 12.6 to 16.2 (arowana
tank).

## M5Stack CoreS3

ESP32-S3 at 240 MHz, 320 x 240 SPI panel, touch. Both cores draw with a render
context each, in strips of 16 rows through `app::draw()` (the board takes its strips
from buffers of its own: no stream); the arena (104 KB) is in internal RAM, the
meshes and textures are read from flash, the renderer's scanline loop runs from
internal RAM. Measured on 2026-12-25 (ShapoGFX 1.31.0), each scene held at its first
take (`show N`): 24.2 to 24.7 fps (plant by the window), 24.0 to 24.6 (snowy mountain),
23.2 to 24.4 (nightmare city), 24.9 (arowana tank); no triangle or span dropped.

## M5Stack CoreP4X

ESP32-P4 at 400 MHz, the whole 480 x 480 panel (the scenes take the screen's aspect
as it is), touch. Both cores draw with a render context each, in strips of 40 rows
through `app::draw()`. Measured on 2026-12-25 (ShapoGFX 1.31.0), each scene held at its
first take: 27.9 to 29.2 fps (plant by the window), 25.8 to 26.5 (snowy mountain), 23.9
to 24.7 (nightmare city), 30.6 to 31.0 (arowana tank); no triangle or span dropped.
