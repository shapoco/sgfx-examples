#!/usr/bin/env python3
"""Write the large texture: 512 x 512 RGB565 pixels, high byte first, the
brick wall of app/bench.cpp (brickTexel() there explains it; the two must
agree, which the equal checksums of the span shader and Texture L show). Run by
the builds.

  make_texture.py OUT.bin
"""
import sys

SIZE = 512
MORTAR = 16  # its index after the 16 colors of bricks


def shades(i):
    r, g, b = 128 + i * 7 % 16 * 7, 56 + i * 5 % 16 * 4, 44 + i * 3 % 16 * 3
    if i == MORTAR:
        r, g, b = 196, 188, 172
    return [
        ((r * m // 16 >> 3) << 11 | (g * m // 16 >> 2) << 5 | b * m // 16 >> 3).to_bytes(2, "big")
        for m in range(13, 17)
    ]


COLORS = [shades(i) for i in range(MORTAR + 1)]


def texel(x, y):
    row = y >> 4
    xs = x + ((row & 1) << 4)
    if xs & 31 < 2 or y & 15 < 2:
        color = MORTAR
    else:
        color = ((row * 16 + (xs >> 5 & 15)) * 0x9E3779B1 & 0xFFFFFFFF) >> 28
    n = x + y * 64
    return COLORS[color][(n * (n ^ 0x5A5A) & 0xFFFFFFFF) >> 12 & 3]


with open(sys.argv[1], "wb") as f:
    f.write(b"".join(texel(x, y) for y in range(SIZE) for x in range(SIZE)))
