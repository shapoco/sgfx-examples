# demo2d

Live: <https://shapoco.github.io/sgfx-examples/demo2d/>

Exercises the `Graphics2D` API only (no reference to
`gfx3d`): a scrolling ellipse pattern, filled and outlined polygon stars, ARGB4444
sprites with alpha and additive blending, GRAY1 bitmaps with and without a
background color, an RGB444 off-screen surface drawn with a second `Graphics2D` and
blitted (whole and partial), rounded rectangles, circles, ellipses, triangles, lines,
pixels, clipping and text in several fonts including measurement and text enlarged
by a transform, a pie chart (`fillSector`) and a progress ring (`fillCircleRingSector`),
a partial copy of the panel with its background keyed out (color key), and the
panel scaled, mirrored and rotated (with a frame and a caption turning with it,
under `pushState()`) next to a squashed, spinning sprite. It runs with an arena of
4 KB. `sceneInit(w, h)` picks one of two layouts: the 480 x 320 one, and a compact
one for 320 x 240 (smaller groups, no mirrored thumbnail, a few overlapping a
little). `sceneUpdate(t)` moves the balls and draws the off-screen panel once per
frame; `sceneDraw(g, bandY)` only reads the scene and draws any band of rows (the
band's translation is the base of the transform, and the clip rectangle of the
striped viewport moves with it), so two cores can draw one frame. The preview
takes the size and the rows per strip on the command line (`-z WxH`, `-s ROWS`).

## Running it

Everything needs `SHAPOGFX_PATH`, the path of a ShapoGFX checkout (1.26 or newer).

| Target | Directory | Build |
|---|---|---|
| PC preview (PNG files) | `host/` | `./preview.sh -t 3 shot.png` (the options: [starter/common](../../starter/common/README.md)) |
| Browser (WebAssembly) | `web/` | `make -C web` writes `docs/demo2d/demo2d.wasm`, the page of the live demo; `make -C web check` runs it in Node |
| Waveshare RP2350-Touch-LCD-2 | `rp2350-touch-lcd-2/` | `./build.sh`, `./run.sh` (picotool), `./monitor.sh` (Pico SDK) |

The application is `app/` behind the interface of the [starters](../../starter/)
(`app::setup()`, `update()`, `draw()` and the optional `app::hooks`); a target is a
`config.hpp` and a build file, and takes its board layer and `main.cpp` from the
starter of its board.

## Waveshare RP2350-Touch-LCD-2

320 x 240 in landscape, two strips of 60 rows that take turns, each split between the
two cores (`STRIP_ROWS 60`, `APP_CONFIG_STRIPS 2`); the touch panel is not used
(`APP_CONFIG_TOUCH 0`) and the frame rate is shown at the bottom left (`SHOW_FPS`).
All code runs from flash. Measured on 2026-12-25
(ShapoGFX 1.31.0): 42.4 fps.
