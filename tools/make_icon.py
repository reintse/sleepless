#!/usr/bin/env python3
"""Draws the sleepless home screen icon (512x512 PNG) with no extra packages.

Usage: python3 tools/make_icon.py app/sce_sys/icon0.png
"""
import struct
import sys
import zlib

W = H = 512
BG = (13, 26, 54)          # dark navy
DARK = (45, 91, 176)       # outer towers
LIGHT = (76, 141, 255)     # middle tower


def rounded_rect(px, x0, y0, x1, y1, r, color):
    for y in range(y0, y1):
        for x in range(x0, x1):
            dx = max(x0 + r - x - 0.5, 0, x - (x1 - r) + 0.5)
            dy = max(y0 + r - y - 0.5, 0, y - (y1 - r) + 0.5)
            if dx * dx + dy * dy <= r * r:
                px[y][x] = color


def main(path):
    px = [[BG] * W for _ in range(H)]
    # Three rounded towers, the sleepless logo, standing on a common baseline.
    base = 396
    rounded_rect(px, 136, 236, 196, base, 22, DARK)
    rounded_rect(px, 226, 116, 286, base, 22, LIGHT)
    rounded_rect(px, 316, 188, 376, base, 22, DARK)
    raw = b"".join(b"\x00" + bytes(c for p in row for c in p) for row in px)

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "icon0.png")
