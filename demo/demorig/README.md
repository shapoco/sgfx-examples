# demorig

Live: <https://shapoco.github.io/sgfx-examples/demorig/>

A DragonBones character, pop stars from an animated SVG
(`assets/pop_star.svg` converted by svg2cpp: two `rig::Instance`s restarted in
turn every second at a random place, size and angle behind the character), and
an (AA) button at the bottom left that turns antialiasing on for everything
`Graphics2D` antialiases (the pictures and the area fills)
(`app/model/rgb_chan.hpp`, generated with
`dbones2cpp --scale 0.4 --fit-rotate --out-format auto` from `assets/rgb_chan/`, whose images
are drawn at twice the size they show at so that the turned parts are
resampled from something finer, by `./make_models.sh`: 33 bones, 42 slots, the
trimmed and turned parts with their hulls, 9 in a 128 x 103 ARGB4444 atlas and 33
keyed RGB565_SWAPPED ones in a 256 x 524 `atlasKeyed`, about 303 KB; `model/rgb_chan_sep.hpp` is the same with `--atlas-width 0`, one texture
per image, 221 KB, which `scene.cpp` includes when a build defines
`DEMORIG_MODEL_HEADER` to it) posed by a `rig::Instance`
from its 24 fps animation (`frameAt()` every frame) and bobbing up and down in a
ring of additive rectangles that turns around it. The ring's back half is drawn
first, then the character up to its left arm (`draw(g, 0, k)` with
`k = drawIndexOf(slotIndex("l_arm"))`), the ring's front half, and the rest of
the character, so the arm reaches out in front of the ring. Behind it, colorful
stars (outlined and filled polygons, like those of demo2d) turn and fall
diagonally over a scrolling checkerboard. The part of the character under the
pointer (a finger down, or the mouse hovering) lights up: every frame the scene
maps the pointer into the armature's space and, from the last drawn slot
backwards, into each image attachment's pixels (`armatureToAttachment()`), and
the first slot with an opaque pixel there (`texturePixel()`, the color key
transparent) is the one hit, so only the front-most part lights up; that slot
gets custom paint (`setCustomPaint()`, the previous one loses it) and a
`rig::SlotPainter` draws it as a pink silhouette with `drawSilhouette()` (the
polygon overload, with the attachment's hull) in place of its image.

The scene, the view and the overlay are `app/` (ShapoGFX
only), shared with the M5Stack builds. The scene is laid out in world pixels of
the screen size and scaled with the height (320 being the reference: the ring,
the character, the stars' size and speed, the checkerboard's squares). A view
zooms it about the screen center (1/4 to 16 times, in powers of two, animated in
log2) and scrolls it by dragging, the view center kept within the scene; the
background color fills the whole screen and the rest is clipped to the scene's
rectangle. (+) / (-) buttons at the bottom of the right edge and the frame rate
and zoom in the top left corner are drawn over it. `Demo::draw(g, bandY)` draws
any band of rows and is const, so two cores can draw two bands of one frame at
once; what a band does not show (stars, the ring's rectangles, rows of the
checkerboard) is skipped by boxes computed once per frame, which keeps the cost
of drawing a 320 x 240 frame in 8 bands 6% above drawing it at once. The browser
page takes the screen size from `?screen=WxH` (default 480 x 320) and the mouse or
touch through `viewer.js` (a mouse hovering, with no button down, is
`app::Pointer::hover`); the preview takes the time, the size, the rows per strip, a
pointer or hover position and the commands below on the command line.

## Commands

Lines for `app::hooks.command`: `-x` of the preview, `?x=` of the web page, the serial
console of a board.

| Command | |
|---|---|
| `view ZOOM [CX CY]` | the zoom, and the point of the scene at the center of the screen |
| `aa 0` / `aa 1` | antialiasing off / on |

## Running it

Everything needs `SHAPOGFX_PATH`, the path of a ShapoGFX checkout (1.26 or newer).

| Target | Directory | Build |
|---|---|---|
| PC preview (PNG files) | `host/` | `./preview.sh -t 3 shot.png` (the options: [starter/common](../../starter/common/README.md)) |
| Browser (WebAssembly) | `web/` | `make -C web` writes `docs/demorig/demorig.wasm`, the page of the live demo; `make -C web check` runs it in Node |
| Waveshare RP2350-Touch-LCD-2 | `rp2350-touch-lcd-2/` | `./build.sh`, `./run.sh` (picotool), `./monitor.sh` (Pico SDK) |
| M5Stack CoreS3 | `m5cores3/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |
| M5Stack Tab5 | `m5tab5/` | `./build.sh`, `./run.sh PORT`, `./monitor.sh PORT` (ESP-IDF 5.5) |

The application is `app/` behind the interface of the [starters](../../starter/)
(`app::setup()`, `update()`, `draw()` and the optional `app::hooks`); a target is a
`config.hpp` and a build file, and takes its board layer and `main.cpp` from the
starter of its board.

`./make_models.sh` regenerates `app/model/` from `assets/` with dbones2cpp and svg2cpp
of ShapoGFX.

## Waveshare RP2350-Touch-LCD-2

320 x 240 in landscape, two strips of 60 rows that take turns, each split between the
two cores. It draws from the atlas (`rgb_chan.hpp`), whose power-of-two stride lets the
turned parts take the interpolator path (a little faster than the per-image textures
there, 28.6 against 28.0 fps; `./build.sh -DDEMORIG_ATLAS=OFF` builds it from
`rgb_chan_sep.hpp` instead). Measured on 2026-12-25 (ShapoGFX
1.31.0): 25.4 to 26.6 fps.

## M5Stack CoreS3 and Tab5

The CoreS3 (320 x 240, touch) and the Tab5 (a 640 x 360 frame scaled twice by the PPA,
touch). A frame is drawn in strips of 30 rows, each taken whole by whichever core is
free, into buffers in internal RAM: a strip is drawn while the previous one goes out by
SPI DMA (the CoreS3) or the PPA (the Tab5). They draw from the per-image textures
(`rgb_chan_sep.hpp`): the parts come from flash through the cache, and the padding of
the atlas rows would cost a third more cache lines per frame (rgb_chan: 5133 lines of
64 bytes against 3464). Measured on 2026-12-25 on the CoreS3 (ShapoGFX 1.31.0): 30.6 to 31.1 fps (the
port in ShapoGFX 1.26.0, strips of 60 rows split between the cores: 29.4 to 32.2). The
Tab5 project was built but not run.
