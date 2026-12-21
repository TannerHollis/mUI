#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Draws resources/test_image.png, the image that the tests bake.

The image is made here, from math alone, so it has no outside source. It is an
egg of 116 x 150 pixels on a transparent background, with a fan of hues, petal
curves, and soft edges. Smooth gradients exercise scaling, blending, palettes,
and compression the way a photo does, and the soft edge gives the alpha
formats partly transparent pixels. It uses no random numbers, so every run
writes the same bytes.

Run it from the repository root:

    python tools/make_test_image.py [out.png]
"""

import math
import struct
import sys
import zlib

W, H = 116, 150


def hsv(h, s, v):
    """Returns 8-bit red, green, and blue for a hue in turns."""
    h = (h % 1.0) * 6.0
    i = int(h)
    f = h - i
    p, q, t = v * (1 - s), v * (1 - s * f), v * (1 - s * (1 - f))
    r, g, b = [(v, t, p), (q, v, p), (p, v, t), (p, q, v), (t, p, v), (v, p, q)][i % 6]
    return [min(255, max(0, round(c * 255))) for c in (r, g, b)]


def smooth(edge0, edge1, x):
    t = min(1.0, max(0.0, (x - edge0) / (edge1 - edge0)))
    return t * t * (3 - 2 * t)


def egg(x, y):
    """Returns how far inside the egg a point is, in pixels (negative outside)."""
    cx, cy = W / 2, H * 0.54
    ry = H * 0.47
    v = (y - cy) / ry
    rx = W * 0.47 * (1 - 0.18 * v)          # narrower at the top
    d = math.hypot((x - cx) / rx, v)
    return (1 - d) * min(rx, ry)


def pixel(x, y):
    inside = egg(x + 0.5, y + 0.5)
    alpha = smooth(-1.0, 1.5, inside)         # a soft edge, about 2 pixels wide
    if alpha <= 0:
        return [0, 0, 0, 0]
    # A fan of hues around a point below the center, turned by the petals.
    fx, fy = x - W * 0.42, y - H * 0.62
    angle = math.atan2(fy, fx)
    radius = math.hypot(fx, fy) / H
    petals = math.cos(5 * angle + 6 * radius)
    hue = angle / (2 * math.pi) + 0.08 * petals + 0.6 * radius
    # A rose curve as a soft, light band.
    rx, ry = x - W / 2, y - H * 0.5
    ra = math.atan2(ry, rx)
    rose = abs(math.hypot(rx, ry) - 38 * abs(math.cos(2 * ra)))
    band = math.exp(-(rose / 3.5) ** 2)
    sat = 0.95 - 0.55 * band
    val = 0.62 + 0.33 * (1 - y / H) + 0.25 * band
    shade = 0.75 + 0.25 * smooth(0, 14, inside)  # darker near the rim
    r, g, b = hsv(hue, sat, min(1.0, val * shade))
    return [r, g, b, round(alpha * 255)]


def png(path):
    rows = b"".join(b"\0" + bytes(c for x in range(W) for c in pixel(x, y)) for y in range(H))

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(rows, 9)))
        f.write(chunk(b"IEND", b""))


if __name__ == "__main__":
    png(sys.argv[1] if len(sys.argv) > 1 else "resources/test_image.png")
