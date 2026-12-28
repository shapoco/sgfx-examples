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

ShapoGFX 1.36.2, measured on 2026-12-29. One run per board; repeated runs
agree to about 1%.

### CoreP4X (Arena in SRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 94.4 | 184.3 | 1190.9 | 0.34 | 426 | 1851 | 1.76 |
| Gouraud | 63.2 | 123.5 | 71.5 | 5.60 | 330 | 1551 | 1.79 |
| Span shader | 27.3 | 53.3 | 17.8 | 22.50 | 239 | 761 | 1.86 |
| Texture S | 41.6 | 81.2 | 33.0 | 12.11 | 240 | 1150 | 1.81 |
| Texture L | 23.2 | 45.3 | 15.9 | 25.23 | 240 | 1228 | 1.31 |

### CoreP4X (Arena in PSRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 94.4 | 184.4 | 1183.8 | 0.34 | 428 | 1852 | 1.76 |
| Gouraud | 63.2 | 123.5 | 71.5 | 5.59 | 330 | 1551 | 1.79 |
| Span shader | 27.3 | 53.4 | 17.8 | 22.50 | 239 | 761 | 1.87 |
| Texture S | 41.5 | 81.0 | 33.0 | 12.12 | 240 | 1148 | 1.80 |
| Texture L | 21.6 | 42.1 | 15.9 | 25.19 | 240 | 1147 | 1.26 |

### CoreS3 (Arena in SRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 69.8 | 136.3 | 599.6 | 0.40 | 210 | 868 | 1.56 |
| Gouraud | 52.2 | 101.9 | 37.6 | 6.39 | 168 | 741 | 1.57 |
| Span shader | 28.5 | 55.6 | 10.4 | 23.07 | 119 | 431 | 1.64 |
| Texture S | 37.5 | 73.2 | 19.7 | 12.17 | 120 | 572 | 1.58 |
| Texture L | 30.1 | 58.8 | 11.5 | 20.88 | 119 | 574 | 1.43 |

### CoreS3 (Arena in PSRAM)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 69.6 | 135.9 | 599.6 | 0.40 | 210 | 868 | 1.55 |
| Gouraud | 52.0 | 101.5 | 37.6 | 6.39 | 168 | 741 | 1.57 |
| Span shader | 28.0 | 54.6 | 10.4 | 23.07 | 113 | 429 | 1.63 |
| Texture S | 36.6 | 71.5 | 19.7 | 12.17 | 114 | 569 | 1.57 |
| Texture L | 22.0 | 43.1 | 11.4 | 21.03 | 114 | 511 | 1.13 |

### Cheap Yellow Display (CYD)

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 51.2 | 100.0 | 311.0 | 0.77 | 188 | 726 | 1.35 |
| Gouraud | 38.9 | 76.0 | 36.0 | 6.66 | 151 | 640 | 1.33 |
| Span shader | 23.8 | 46.4 | 9.9 | 24.30 | 108 | 380 | 1.52 |
| Texture S | 30.5 | 59.7 | 19.7 | 12.20 | 109 | 533 | 1.37 |
| Texture L | 22.4 | 43.7 | 7.8 | 30.76 | 109 | 527 | 1.27 |

### RP2350-Touch-LCD-2

| Fill | Thru.<br>(ktri/s) | fps | Fill rate<br>(Mpix/s) | cyc/pix | Setup<br>(ktri/s) | Scan<br>(kspan/s) | Speedup |
|---|---|---|---|---|---|---|---|
| Flat | 77.3 | 150.9 | 203.4 | 1.23 | 242 | 1028 | 1.50 |
| Gouraud | 56.7 | 110.8 | 45.0 | 5.55 | 196 | 803 | 1.54 |
| Span shader | 31.2 | 60.9 | 12.1 | 20.65 | 160 | 445 | 1.63 |
| Texture S | 43.1 | 84.2 | 30.8 | 8.11 | 160 | 590 | 1.57 |
| Texture L | 23.3 | 45.6 | 6.5 | 38.67 | 160 | 601 | 1.27 |


What they show:

- **The arena in PSRAM costs little** as long as nothing else competes for the cache: up
  to 3% of the throughput. With the large texture in flash as well it is 7% on the
  CoreP4X and 27% on the CoreS3, whose flash and PSRAM share a cache and a bus.
- **A span shader can take the place of a large texture.** The wall costs 21 to 24 cycles
  per pixel on every board. Against the same picture in flash the throughput is 18%
  higher on the CoreP4X, 6% on the CYD and 34% on the RP2350, and it takes no flash. On
  the CoreS3 it is 5% lower with the arena in SRAM and 27% higher with it in PSRAM.
- **A small texture in SRAM is faster than this shader** on every board, where a picture
  that repeats will do.
- **The large texture costs 1.7 to 4.8 times as many cycles per pixel** as the small one,
  the most on the RP2350 with its cache of 16 KB.
