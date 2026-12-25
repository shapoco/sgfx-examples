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

ShapoGFX 1.30.1, measured on 2026-12-25. Two runs agreed to about 1%.

### CoreP4X (Arena in SRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 61.6 | 120.3 | 1409.3 | 0.28 | 250 | 1251 | 1.72 |
| Gouraud | 33.6 | 65.5 | 23.4 | 17.09 | 198 | 1000 | 1.80 |
| Span shader | 21.5 | 42.0 | 17.8 | 22.47 | 163 | 545 | 1.84 |
| Texture S | 29.0 | 56.7 | 28.4 | 14.10 | 167 | 737 | 1.80 |
| Texture L | 18.8 | 36.7 | 14.7 | 27.13 | 163 | 766 | 1.41 |

### CoreP4X (Arena in PSRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 61.6 | 120.2 | 1409.2 | 0.28 | 251 | 1249 | 1.72 |
| Gouraud | 33.6 | 65.7 | 23.4 | 17.09 | 197 | 1001 | 1.81 |
| Span shader | 21.5 | 42.0 | 17.8 | 22.48 | 163 | 545 | 1.84 |
| Texture S | 29.0 | 56.7 | 28.3 | 14.11 | 167 | 735 | 1.80 |
| Texture L | 17.7 | 34.6 | 14.7 | 27.25 | 164 | 736 | 1.36 |

### CoreS3 (Arena in SRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 44.7 | 87.3 | 783.0 | 0.31 | 123 | 577 | 1.53 |
| Gouraud | 29.8 | 58.2 | 14.9 | 16.13 | 99 | 452 | 1.59 |
| Span shader | 21.8 | 42.7 | 10.4 | 23.02 | 81 | 318 | 1.61 |
| Texture S | 27.0 | 52.7 | 19.8 | 12.12 | 82 | 391 | 1.57 |
| Texture L | 23.0 | 44.9 | 11.5 | 20.82 | 81 | 393 | 1.46 |

### CoreS3 (Arena in PSRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 44.5 | 86.9 | 783.2 | 0.31 | 123 | 577 | 1.53 |
| Gouraud | 29.7 | 58.1 | 14.9 | 16.13 | 99 | 452 | 1.59 |
| Span shader | 21.5 | 41.9 | 10.4 | 23.02 | 77 | 317 | 1.60 |
| Texture S | 26.4 | 51.6 | 19.8 | 12.12 | 79 | 390 | 1.55 |
| Texture L | 18.3 | 35.7 | 11.3 | 21.20 | 78 | 365 | 1.23 |

### Cheap Yellow Display (CYD)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 30.0 | 58.6 | 348.8 | 0.69 | 111 | 478 | 1.23 |
| Gouraud | 24.0 | 46.9 | 14.9 | 16.13 | 89 | 382 | 1.45 |
| Span shader | 18.2 | 35.6 | 9.9 | 24.23 | 73 | 276 | 1.52 |
| Texture S | 22.4 | 43.7 | 19.8 | 12.13 | 74 | 342 | 1.45 |
| Texture L | 16.5 | 32.3 | 7.8 | 30.69 | 73 | 340 | 1.27 |

### RP2350-Touch-LCD-2

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 54.3 | 106.0 | 215.9 | 1.16 | 158 | 727 | 1.50 |
| Gouraud | 37.5 | 73.3 | 30.2 | 8.28 | 127 | 534 | 1.53 |
| Span shader | 25.1 | 49.0 | 12.1 | 20.59 | 107 | 354 | 1.61 |
| Texture S | 31.2 | 61.0 | 19.1 | 13.11 | 110 | 454 | 1.56 |
| Texture L | 19.7 | 38.5 | 5.8 | 42.78 | 107 | 457 | 1.34 |


What they show:

- **The arena in PSRAM costs little** as long as nothing else competes for the cache: up
  to 2% of the throughput. With the large texture in flash as well it is 6% on the
  CoreP4X and 20% on the CoreS3, whose flash and PSRAM share a cache and a bus.
- **A span shader can take the place of a large texture.** The wall costs 21 to 24 cycles
  per pixel on every board. Against the same picture in flash the throughput is 15%
  higher on the CoreP4X, 10% on the CYD and 28% on the RP2350, and it takes no flash. On
  the CoreS3 it is 5% lower with the arena in SRAM and 17% higher with it in PSRAM.
- **A small texture in SRAM is faster than this shader** on every board, where a picture
  that repeats will do.
- **The large texture costs 1.7 to 3.3 times as many cycles per pixel** as the small one,
  the most on the RP2350 with its cache of 16 KB.
