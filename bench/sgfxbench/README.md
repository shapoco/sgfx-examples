# SgfxBench

Measures the 3D renderer of ShapoGFX on a board. The screen is divided into cells of two
triangles which cover it exactly once: 8 x 8, 16 x 16 and 32 x 32 cells for the triangle
throughput by the size of the triangles, and 16 x 16 (512 triangles) to split the time
into the parts of the work.

| Board | Screen | Memory of the arena |
|---|---|---|
| `m5corep4x/` M5Stack CoreP4X (ESP32-P4, 400 MHz) | 480 x 480 | SRAM, PSRAM |
| `m5cores3/` M5Stack CoreS3 (ESP32-S3, 240 MHz) | 320 x 240 | SRAM, PSRAM |
| `cyd/` Cheap Yellow Display (ESP32, 240 MHz) | 320 x 240 | SRAM |
| `rp2350-touch-lcd-2/` Waveshare RP2350-Touch-LCD-2 (250 MHz) | 320 x 240 | SRAM |

```sh
./run.sh bench sgfxbench m5cores3             # from the root: build and flash
bench/sgfxbench/m5cores3/monitor.sh [PORT]    # the results as a table and as CSV
bench/sgfxbench/preview.sh -x all table.png   # the program on the PC (the figures are the PC's)
```

The results appear on the screen and on the serial console, there again every 20
seconds. A tap on the screen or the command `run` measures again; `print` prints the
results, `show N` holds the picture of a condition.

## Figures

| Figure | Unit | What |
|---|---|---|
| Triangle throughput | triangles/s | All cores: the triangles / the time of a frame, from `beginScene()` to the last pixel in the strip buffers, without the transfer to the panel. The figure of the device. |
| Fill rate | pixels/s | One core: what a pixel costs once a span has started |
| Setup rate (log only) | triangles/s | One core: `beginScene()` to `beginRender()`, that is vertices, triangle setup and sorting. The scene is built on one core, so the throughput stays below this however small the triangles are. |
| Scan conversion rate (log only) | spans/s | One core: `render()` without the cost of the pixels, that is the lists of triangles, making the spans and starting to draw each |

The throughput depends on the size of the screen: with the same number of triangles the
CoreP4X fills three times as many pixels as the others. The other three figures are
properties of a core.

### Comparing with other figures

"Triangles per second" says little without the conditions. Before comparing it with that
of another renderer or another program, look for

- **the size of the triangles** (pixels per triangle). It matters most: see the results.
  Take the column that comes closest.
- **which triangles are counted**: here all of them are visible. Counting those that are
  culled or hidden, as in a closed model, gives higher figures.
- **what a frame includes**: here the vertices, the setup and every pixel of the screen,
  but no lights, no clearing (nothing is left to clear) and no transfer to the panel.
- **the number of cores and the clock**, the resolution, and the memory used.
- **whether the picture is complete**: a renderer may drop triangles when a buffer is full.

The surest comparison is the time of a frame for the same model, camera and resolution.

### How they are measured

Nothing is timed inside `render()`: a span of the grid of 512 triangles is 10 to 15
pixels long, and reading a clock around each would cost as much as drawing it. The fill
rate comes from two pictures instead, each of two triangles as high as the screen, one over its whole
width and one over 1/8 of it. They have the same rows and about the same spans, so the
difference of their times is that of their pixels. The scan conversion rate is the time
of `render()` for the grid less its pixels at that rate.

Every time is the median of five runs of 40 ms or more. The panel receives nothing
meanwhile (the CoreP4X goes on refreshing its panel from PSRAM). Before each condition
the program counts spans and pixels, and marks the result `INCOMPLETE` unless every
pixel was drawn exactly once.

## Conditions

| Name | What |
|---|---|
| Flat | One color per triangle |
| Gouraud | Interpolated vertex colors |
| Texture S | A brick wall from a texture of 64 x 64 pixels (8 KB) in SRAM: 8 bricks that repeat |
| Texture L | A brick wall from a texture of 512 x 512 pixels (512 KB) in flash, larger than any of the caches: 512 bricks of random colors, mortar, and a grain that differs from texel to texel |
| Span shader | The wall of texture L computed from the texture coordinates |

- The scene has no lights. The textures are therefore drawn as they are, which the
  renderer does by copying texels; a lit texture costs more per pixel.
- The textures are turned by 45 degrees at one texel per pixel. Read along its rows, a
  texture in flash would look better than it does in a 3D scene.
- Texture S and L differ in size and in memory: they are a favorable and an unfavorable
  case, not a comparison of memories.
- The span shader stands for what would otherwise take the large texture. It is given
  the same texture coordinates and draws the same picture (the checksums in the CSV are
  equal), so the two differ by computing a pixel or reading it.
- The shader cuts a span where it enters another brick or the mortar and works the color
  out once per piece; the grain takes a multiplication and a table of 136 bytes per pixel.
- Strips of 16 rows, one per core, always in SRAM. RGB565, high byte first. Meshes in SRAM.
- The code is where the demos have it: IRAM on the CYD, the scanline loop in IRAM and the
  rest in flash on the CoreS3, PSRAM on the CoreP4X, SRAM on the RP2350.
- On the CoreP4X, constants of the program are copied to PSRAM at the start
  (`CONFIG_SPIRAM_XIP_FROM_PSRAM`). The large texture has a partition of its own
  (`partitions.csv`) so that it is really read from flash.

## Results

ShapoGFX 1.36.2, measured on 2026-12-29 (the ESP32 boards with ESP-IDF 5.5.4; with 6.1.1
the frame times are 1 to 7% shorter). One run per board; repeated runs of a program
agree to about 1%, another build of it can differ by some percent more.

The first three columns are the triangle throughput with 128, 512 and 2048 triangles per
frame, which cover the same screen: the more there are, the smaller they are. It is that
of all (two) cores, without the transfer to the panel. "–": the 2048 triangles do not fit
into the SRAM that is left (the arena takes 150 to 250 KB for them). For the other
figures see the log.

### CoreP4X

#### Arena in SRAM

| Fill | 128 tri<br>(1800 px/tri)<br>\[ktri/s\] | 512 tri<br>(450 px/tri)<br>\[ktri/s\] | 2048 tri<br>(113 px/tri)<br>\[ktri/s\] | Fill rate<br>\[Mpix/s\] |
|---|---|---|---|---|
| Flat | 47.1 | 93.0 | 158.6 | 1161.1 |
| Gouraud | 27.7 | 63.0 | 115.7 | 71.4 |
| Texture S | 17.0 | 41.4 | – | 33.0 |
| Texture L | 7.5 | 23.3 | – | 15.9 |
| Span shader | 10.4 | 27.2 | – | 17.8 |

#### Arena in PSRAM

| Fill | 128 tri<br>(1800 px/tri)<br>\[ktri/s\] | 512 tri<br>(450 px/tri)<br>\[ktri/s\] | 2048 tri<br>(113 px/tri)<br>\[ktri/s\] | Fill rate<br>\[Mpix/s\] |
|---|---|---|---|---|
| Flat | 47.2 | 93.1 | 158.3 | 1162.5 |
| Gouraud | 27.7 | 63.0 | 115.6 | 71.4 |
| Texture S | 17.0 | 41.3 | 80.4 | 33.0 |
| Texture L | 7.3 | 21.5 | 50.1 | 15.8 |
| Span shader | 10.4 | 27.2 | 58.4 | 17.8 |

### CoreS3

#### Arena in SRAM

| Fill | 128 tri<br>(600 px/tri)<br>\[ktri/s\] | 512 tri<br>(150 px/tri)<br>\[ktri/s\] | 2048 tri<br>(38 px/tri)<br>\[ktri/s\] | Fill rate<br>\[Mpix/s\] |
|---|---|---|---|---|
| Flat | 40.5 | 69.8 | 103.0 | 599.4 |
| Gouraud | 27.1 | 52.2 | – | 37.6 |
| Texture S | 18.8 | 37.5 | – | 19.7 |
| Texture L | 12.5 | 30.2 | – | 11.5 |
| Span shader | 12.9 | 28.5 | – | 10.4 |

#### Arena in PSRAM

| Fill | 128 tri<br>(600 px/tri)<br>\[ktri/s\] | 512 tri<br>(150 px/tri)<br>\[ktri/s\] | 2048 tri<br>(38 px/tri)<br>\[ktri/s\] | Fill rate<br>\[Mpix/s\] |
|---|---|---|---|---|
| Flat | 40.4 | 69.6 | 51.7 | 599.6 |
| Gouraud | 27.0 | 52.1 | 41.9 | 37.6 |
| Texture S | 18.7 | 36.4 | 33.1 | 19.7 |
| Texture L | 10.4 | 22.7 | 25.8 | 11.4 |
| Span shader | 12.9 | 27.8 | 30.1 | 10.4 |

### Cheap Yellow Display (CYD)

| Fill | 128 tri<br>(600 px/tri)<br>\[ktri/s\] | 512 tri<br>(150 px/tri)<br>\[ktri/s\] | 2048 tri<br>(38 px/tri)<br>\[ktri/s\] | Fill rate<br>\[Mpix/s\] |
|---|---|---|---|---|
| Flat | 29.2 | 51.3 | – | 310.7 |
| Gouraud | 19.8 | 38.9 | – | 36.0 |
| Texture S | 15.5 | 30.5 | – | 19.7 |
| Texture L | 8.5 | 22.4 | – | 7.8 |
| Span shader | 10.8 | 23.8 | – | 9.9 |

### RP2350-Touch-LCD-2

| Fill | 128 tri<br>(600 px/tri)<br>\[ktri/s\] | 512 tri<br>(150 px/tri)<br>\[ktri/s\] | 2048 tri<br>(38 px/tri)<br>\[ktri/s\] | Fill rate<br>\[Mpix/s\] |
|---|---|---|---|---|
| Flat | 44.5 | 78.9 | 118.8 | 203.5 |
| Gouraud | 29.9 | 57.8 | 92.0 | 45.2 |
| Texture S | 22.1 | 43.7 | 71.6 | 30.8 |
| Texture L | 7.7 | 23.8 | 54.9 | 6.5 |
| Span shader | 14.1 | 31.6 | 57.9 | 12.1 |

### What they show

- **The size of the triangles decides the triangles per second.** From 600 to 38 pixels
  the throughput of flat triangles grows 2.5 to 2.7 times, of the large texture 7 times
  on the RP2350.
- **The arena in PSRAM costs little while the scene is small**: with 512 triangles up to
  3% of the throughput. With the large texture in flash as well it is 8% on the
  CoreP4X and 25% on the CoreS3, whose flash and PSRAM share a cache and a bus.
- **On the CoreS3 it costs half with 2048 flat triangles** (103 to 52 ktri/s): the arena
  is then larger than the data cache of 64 KB. On the CoreP4X with its cache of 256 KB
  it makes no difference.
- **A span shader can take the place of a large texture.** The wall costs 21 to 24 cycles
  per pixel on every board. Against the same picture in flash the throughput with 512
  triangles is 17% higher on the CoreP4X, 6% on the CYD and 33% on the RP2350, and it
  takes no flash. On the CoreS3 it is 6% lower with the arena in SRAM and 22% higher
  with it in PSRAM.
- **A small texture in SRAM is faster than this shader** on every board, where a picture
  that repeats will do.
- **The large texture costs 1.7 to 4.7 times as many cycles per pixel** as the small one,
  the most on the RP2350 with its cache of 16 KB.
