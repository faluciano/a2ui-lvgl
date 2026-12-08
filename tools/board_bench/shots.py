#!/usr/bin/env python3
"""Turn the bench's console log into PNG files and a summary.

usage: shots.py <console.log> <out_dir>

Each SHOT-BEGIN <name> <w> <h> <bytes> ... SHOT-END block holds run-length
encoded RGB565 pixels ((count, pixel) pairs of little-endian uint16) in
base64 lines prefixed with "S:". Needs only the standard library.
"""
import base64
import os
import struct
import sys
import zlib


def write_png(path, w, h, rgb):
    raw = b"".join(b"\x00" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(kind, data):
        c = struct.pack(">I", len(data)) + kind + data
        return c + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        f.write(chunk(b"IEND", b""))


def decode(name, w, h, size, lines):
    data = base64.b64decode("".join(lines))
    if len(data) != size:
        raise ValueError(f"{name}: {len(data)} bytes, expected {size}")
    out = bytearray()
    for i in range(0, len(data), 4):
        n, px = struct.unpack_from("<HH", data, i)
        r = (px >> 11) & 0x1F
        g = (px >> 5) & 0x3F
        b = px & 0x1F
        out += bytes(((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))) * n
    if len(out) != w * h * 3:
        raise ValueError(f"{name}: {len(out) // 3} pixels, expected {w * h}")
    return bytes(out)


def main():
    log, out_dir = sys.argv[1], sys.argv[2]
    os.makedirs(out_dir, exist_ok=True)
    shot = None
    for line in open(log, errors="replace"):
        line = line.rstrip("\r\n")
        if line.startswith("SHOT-BEGIN "):
            _, name, w, h, size = line.split()
            shot = (name, int(w), int(h), int(size), [])
        elif line.startswith("S:") and shot:
            shot[4].append(line[2:])
        elif line.startswith("SHOT-END") and shot:
            name, w, h, size, lines = shot
            try:
                write_png(os.path.join(out_dir, name + ".png"), w, h, decode(name, w, h, size, lines))
                print("wrote", name + ".png")
            except ValueError as e:
                print("skipped", e)
            shot = None
        elif line.startswith(("BENCH-", "PROBE-")):
            print(line)


if __name__ == "__main__":
    main()
