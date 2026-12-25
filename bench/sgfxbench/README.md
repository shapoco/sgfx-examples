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

ShapoGFX 1.31.1, measured on 2026-12-25. Two runs agreed to about 1%.

### CoreP4X (Arena in SRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 75.5 | 147.4 | 1311.1 | 0.31 | 292 | 1546 | 1.72 |
| Gouraud | 37.1 | 72.5 | 23.4 | 17.13 | 219 | 1172 | 1.82 |
| Span shader | 23.2 | 45.4 | 17.8 | 22.50 | 191 | 597 | 1.86 |
| Texture S | 32.0 | 62.4 | 28.3 | 14.15 | 192 | 828 | 1.81 |
| Texture L | 20.1 | 39.2 | 14.8 | 27.10 | 192 | 864 | 1.40 |

### CoreP4X (Arena in PSRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 75.6 | 147.7 | 1262.9 | 0.32 | 293 | 1549 | 1.73 |
| Gouraud | 37.2 | 72.6 | 23.4 | 17.12 | 219 | 1174 | 1.82 |
| Span shader | 23.3 | 45.4 | 17.8 | 22.50 | 191 | 597 | 1.86 |
| Texture S | 32.0 | 62.4 | 28.3 | 14.13 | 193 | 827 | 1.81 |
| Texture L | 18.8 | 36.7 | 14.7 | 27.16 | 192 | 823 | 1.34 |

### CoreS3 (Arena in SRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 55.5 | 108.4 | 647.7 | 0.37 | 138 | 775 | 1.49 |
| Gouraud | 34.2 | 66.8 | 14.8 | 16.19 | 107 | 565 | 1.57 |
| Span shader | 24.6 | 47.9 | 10.4 | 23.08 | 93 | 370 | 1.62 |
| Texture S | 31.2 | 60.9 | 19.7 | 12.18 | 93 | 474 | 1.56 |
| Texture L | 26.2 | 51.1 | 11.5 | 20.89 | 93 | 476 | 1.45 |

### CoreS3 (Arena in PSRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 55.4 | 108.2 | 647.6 | 0.37 | 138 | 775 | 1.49 |
| Gouraud | 34.1 | 66.6 | 14.8 | 16.19 | 106 | 565 | 1.57 |
| Span shader | 24.0 | 46.8 | 10.4 | 23.08 | 86 | 370 | 1.60 |
| Texture S | 30.3 | 59.2 | 19.7 | 12.18 | 86 | 474 | 1.54 |
| Texture L | 19.5 | 38.1 | 11.3 | 21.16 | 86 | 432 | 1.16 |

### Cheap Yellow Display (CYD)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 39.5 | 77.1 | 310.3 | 0.77 | 125 | 663 | 1.23 |
| Gouraud | 28.7 | 56.0 | 14.8 | 16.22 | 97 | 489 | 1.47 |
| Span shader | 21.1 | 41.3 | 9.9 | 24.32 | 84 | 329 | 1.54 |
| Texture S | 26.0 | 50.8 | 19.7 | 12.21 | 84 | 427 | 1.42 |
| Texture L | 19.5 | 38.0 | 7.8 | 30.77 | 84 | 424 | 1.29 |

### RP2350-Touch-LCD-2

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 66.5 | 129.8 | 203.3 | 1.23 | 181 | 941 | 1.48 |
| Gouraud | 43.1 | 84.2 | 29.9 | 8.35 | 140 | 642 | 1.53 |
| Span shader | 27.9 | 54.5 | 12.1 | 20.69 | 128 | 398 | 1.62 |
| Texture S | 35.6 | 69.6 | 19.0 | 13.18 | 128 | 528 | 1.57 |
| Texture L | 21.1 | 41.3 | 5.8 | 42.86 | 128 | 533 | 1.30 |


What they show:

- **The arena in PSRAM costs little** as long as nothing else competes for the cache: up
  to 3% of the throughput. With the large texture in flash as well it is 6% on the
  CoreP4X and 26% on the CoreS3, whose flash and PSRAM share a cache and a bus.
- **A span shader can take the place of a large texture.** The wall costs 21 to 24 cycles
  per pixel on every board. Against the same picture in flash the throughput is 16%
  higher on the CoreP4X, 9% on the CYD and 32% on the RP2350, and it takes no flash. On
  the CoreS3 it is 6% lower with the arena in SRAM and 23% higher with it in PSRAM.
- **A small texture in SRAM is faster than this shader** on every board, where a picture
  that repeats will do.
- **The large texture costs 1.7 to 3.3 times as many cycles per pixel** as the small one,
  the most on the RP2350 with its cache of 16 KB.
