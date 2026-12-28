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

ShapoGFX 1.36.1, measured on 2026-12-29. One run per board; repeated runs
agree to about 1%.

### CoreP4X (Arena in SRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 81.8 | 159.7 | 1269.9 | 0.31 | 425 | 1540 | 1.79 |
| Gouraud | 39.0 | 76.2 | 23.3 | 17.14 | 331 | 1149 | 1.87 |
| Span shader | 23.7 | 46.4 | 17.8 | 22.52 | 239 | 594 | 1.88 |
| Texture S | 33.0 | 64.6 | 28.3 | 14.14 | 240 | 828 | 1.84 |
| Texture L | 20.5 | 40.0 | 14.7 | 27.12 | 240 | 865 | 1.41 |

### CoreP4X (Arena in PSRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 81.8 | 159.8 | 1271.3 | 0.31 | 425 | 1537 | 1.79 |
| Gouraud | 39.0 | 76.1 | 23.3 | 17.14 | 330 | 1146 | 1.87 |
| Span shader | 23.7 | 46.4 | 17.8 | 22.51 | 239 | 594 | 1.88 |
| Texture S | 33.0 | 64.5 | 28.3 | 14.15 | 240 | 826 | 1.84 |
| Texture L | 19.1 | 37.3 | 14.7 | 27.20 | 240 | 822 | 1.35 |

### CoreS3 (Arena in SRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 64.4 | 125.8 | 646.9 | 0.37 | 209 | 775 | 1.57 |
| Gouraud | 38.7 | 75.5 | 14.8 | 16.19 | 168 | 564 | 1.65 |
| Span shader | 26.1 | 50.9 | 10.4 | 23.08 | 119 | 369 | 1.66 |
| Texture S | 33.7 | 65.8 | 19.7 | 12.19 | 119 | 473 | 1.61 |
| Texture L | 27.9 | 54.5 | 11.5 | 20.89 | 119 | 475 | 1.48 |

### CoreS3 (Arena in PSRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 64.3 | 125.5 | 647.6 | 0.37 | 209 | 775 | 1.57 |
| Gouraud | 38.6 | 75.4 | 14.8 | 16.19 | 167 | 564 | 1.65 |
| Span shader | 25.5 | 49.8 | 10.4 | 23.08 | 109 | 369 | 1.64 |
| Texture S | 32.7 | 63.9 | 19.7 | 12.19 | 109 | 473 | 1.59 |
| Texture L | 20.5 | 40.1 | 11.3 | 21.17 | 109 | 431 | 1.17 |

### Cheap Yellow Display (CYD)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 44.2 | 86.3 | 310.9 | 0.77 | 188 | 664 | 1.25 |
| Gouraud | 32.1 | 62.7 | 14.8 | 16.21 | 151 | 489 | 1.52 |
| Span shader | 22.4 | 43.7 | 9.9 | 24.32 | 108 | 328 | 1.57 |
| Texture S | 28.1 | 54.8 | 19.7 | 12.21 | 108 | 427 | 1.46 |
| Texture L | 20.3 | 39.6 | 7.8 | 30.77 | 108 | 424 | 1.29 |

### RP2350-Touch-LCD-2

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 72.6 | 141.7 | 202.6 | 1.23 | 243 | 926 | 1.53 |
| Gouraud | 46.7 | 91.3 | 29.9 | 8.36 | 196 | 634 | 1.58 |
| Span shader | 29.2 | 56.9 | 12.1 | 20.66 | 160 | 395 | 1.65 |
| Texture S | 37.5 | 73.3 | 19.1 | 13.12 | 160 | 523 | 1.61 |
| Texture L | 21.7 | 42.4 | 5.8 | 42.84 | 160 | 527 | 1.31 |


What they show:

- **The arena in PSRAM costs little** as long as nothing else competes for the cache: up
  to 3% of the throughput. With the large texture in flash as well it is 7% on the
  CoreP4X and 26% on the CoreS3, whose flash and PSRAM share a cache and a bus.
- **A span shader can take the place of a large texture.** The wall costs 21 to 24 cycles
  per pixel on every board. Against the same picture in flash the throughput is 16%
  higher on the CoreP4X, 10% on the CYD and 34% on the RP2350, and it takes no flash. On
  the CoreS3 it is 7% lower with the arena in SRAM and 24% higher with it in PSRAM.
- **A small texture in SRAM is faster than this shader** on every board, where a picture
  that repeats will do.
- **The large texture costs 1.7 to 3.3 times as many cycles per pixel** as the small one,
  the most on the RP2350 with its cache of 16 KB.
