# SgfxBench

Measures the 3D renderer of ShapoGFX on a board. The screen is divided into 16 x 16
cells of two triangles, 512 in all, which cover it exactly once; the time it takes is
split into the parts of the work.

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
| Triangle throughput (`Thru.`) | triangles/s | All cores: 512 / the time of a frame, from `beginScene()` to the last pixel in the strip buffers. The figure of the device. `fps` is the same as frames per second, without the transfer to the panel. |
| Fill rate (`Fill`) | pixels/s | One core: what a pixel costs once a span has started |
| Setup rate (`Setup`) | triangles/s | One core: `beginScene()` to `beginRender()`, that is vertices, triangle setup and sorting |
| Scan conversion rate (`Scan`) | spans/s | One core: `render()` without the cost of the pixels, that is the lists of triangles, making the spans and starting to draw each |
| `speedup` (log only) | | A frame on one core / on all. The scene is built on one core, so it stays below 2. |

The throughput depends on the size of the screen: the CoreP4X fills three times as many
pixels as the others. The other three figures are properties of a core.

### How they are measured

Nothing is timed inside `render()`: a span of this grid is 10 to 15 pixels long, and
reading a clock around each would cost as much as drawing it. The fill rate comes from
two pictures instead, each of two triangles as high as the screen, one over its whole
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
| Span shader | A brick wall computed from the texture coordinates: 512 bricks of random colors, mortar, and a grain that differs from texel to texel |
| Texture S | A brick wall from a texture of 64 x 64 pixels (8 KB) in SRAM: 8 bricks that repeat |
| Texture L | The wall of the span shader from a texture of 512 x 512 pixels (512 KB) in flash, larger than any of the caches |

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

ShapoGFX 1.31.0, measured on 2026-12-25. Two runs agreed to about 1%.

### CoreP4X (Arena in SRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 72.0 | 140.6 | 1261.3 | 0.32 | 251 | 1535 | 1.70 |
| Gouraud | 36.4 | 71.0 | 23.3 | 17.14 | 197 | 1166 | 1.80 |
| Span shader | 22.7 | 44.3 | 17.8 | 22.52 | 163 | 596 | 1.84 |
| Texture S | 31.1 | 60.7 | 28.3 | 14.15 | 166 | 823 | 1.79 |
| Texture L | 19.6 | 38.4 | 14.8 | 27.09 | 163 | 860 | 1.39 |

### CoreP4X (Arena in PSRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 72.1 | 140.8 | 1258.4 | 0.32 | 250 | 1534 | 1.70 |
| Gouraud | 36.3 | 71.0 | 23.3 | 17.14 | 197 | 1166 | 1.81 |
| Span shader | 22.7 | 44.3 | 17.8 | 22.52 | 163 | 596 | 1.84 |
| Texture S | 31.1 | 60.6 | 28.3 | 14.15 | 167 | 823 | 1.79 |
| Texture L | 18.4 | 36.0 | 14.7 | 27.23 | 163 | 821 | 1.34 |

### CoreS3 (Arena in SRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 52.9 | 103.4 | 646.9 | 0.37 | 123 | 775 | 1.47 |
| Gouraud | 33.3 | 65.0 | 14.8 | 16.19 | 98 | 565 | 1.56 |
| Span shader | 23.6 | 46.1 | 10.4 | 23.08 | 81 | 369 | 1.59 |
| Texture S | 29.8 | 58.2 | 19.7 | 12.19 | 82 | 472 | 1.54 |
| Texture L | 25.0 | 48.8 | 11.5 | 20.89 | 81 | 474 | 1.43 |

### CoreS3 (Arena in PSRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 52.8 | 103.2 | 647.6 | 0.37 | 123 | 775 | 1.46 |
| Gouraud | 33.2 | 64.9 | 14.8 | 16.19 | 98 | 565 | 1.56 |
| Span shader | 23.1 | 45.2 | 10.4 | 23.08 | 77 | 367 | 1.58 |
| Texture S | 29.1 | 56.9 | 19.7 | 12.19 | 79 | 470 | 1.52 |
| Texture L | 19.7 | 38.4 | 11.3 | 21.16 | 77 | 433 | 1.20 |

### Cheap Yellow Display (CYD)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 37.7 | 73.6 | 310.2 | 0.77 | 110 | 659 | 1.22 |
| Gouraud | 27.8 | 54.3 | 14.8 | 16.21 | 88 | 486 | 1.45 |
| Span shader | 20.3 | 39.6 | 9.9 | 24.32 | 72 | 326 | 1.52 |
| Texture S | 24.9 | 48.7 | 19.6 | 12.21 | 74 | 424 | 1.41 |
| Texture L | 18.8 | 36.8 | 7.8 | 30.77 | 72 | 421 | 1.29 |

### RP2350-Touch-LCD-2

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 62.2 | 121.4 | 202.7 | 1.23 | 156 | 926 | 1.45 |
| Gouraud | 41.4 | 80.9 | 29.9 | 8.36 | 126 | 636 | 1.51 |
| Span shader | 26.7 | 52.1 | 12.1 | 20.70 | 107 | 395 | 1.59 |
| Texture S | 33.8 | 66.0 | 19.0 | 13.18 | 109 | 523 | 1.55 |
| Texture L | 20.4 | 39.8 | 5.8 | 42.86 | 107 | 527 | 1.29 |


What they show:

- **The arena in PSRAM costs little** as long as nothing else competes for the cache: up
  to 2% of the throughput. With the large texture in flash as well it is 6% on the
  CoreP4X and 21% on the CoreS3, whose flash and PSRAM share a cache and a bus.
- **A span shader can take the place of a large texture.** The wall costs 21 to 24 cycles
  per pixel on every board. Against the same picture in flash the throughput is 16%
  higher on the CoreP4X, 7% on the CYD and 31% on the RP2350, and it takes no flash. On
  the CoreS3 it is 6% lower with the arena in SRAM and 18% higher with it in PSRAM.
- **A small texture in SRAM is faster than this shader** on every board, where a picture
  that repeats will do.
- **The large texture costs 1.7 to 3.3 times as many cycles per pixel** as the small one,
  the most on the RP2350 with its cache of 16 KB.
