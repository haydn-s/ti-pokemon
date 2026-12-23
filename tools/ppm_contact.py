#!/usr/bin/env python3
"""Convert the render-preview PPMs into one PNG contact sheet, stdlib only."""
import glob
import os
import struct
import sys
import zlib


def read_ppm(path):
    with open(path, "rb") as fh:
        data = fh.read()
    # P6\n<w> <h>\n255\n
    parts, idx = [], 0
    while len(parts) < 4:
        while data[idx:idx + 1].isspace():
            idx += 1
        if data[idx:idx + 1] == b"#":
            while data[idx:idx + 1] not in (b"\n", b""):
                idx += 1
            continue
        start = idx
        while not data[idx:idx + 1].isspace():
            idx += 1
        parts.append(data[start:idx])
    idx += 1
    w, h = int(parts[1]), int(parts[2])
    return w, h, data[idx:idx + w * h * 3]


def write_png(path, w, h, rgb):
    raw = b"".join(b"\x00" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(tag, payload):
        return (struct.pack(">I", len(payload)) + tag + payload
                + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF))

    with open(path, "wb") as fh:
        fh.write(b"\x89PNG\r\n\x1a\n")
        fh.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)))
        fh.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        fh.write(chunk(b"IEND", b""))


def main():
    files = sorted(glob.glob("build/preview/*.ppm"))
    if not files:
        print("no PPMs found", file=sys.stderr)
        return 1

    tiles = [read_ppm(p) for p in files]
    tw, th = tiles[0][0], tiles[0][1]
    cols = 2
    rows = (len(tiles) + cols - 1) // cols
    gap = 6
    W = cols * tw + (cols + 1) * gap
    H = rows * th + (rows + 1) * gap

    canvas = bytearray(b"\x20" * (W * H * 3))
    for i, (w, h, rgb) in enumerate(tiles):
        cx = gap + (i % cols) * (tw + gap)
        cy = gap + (i // cols) * (th + gap)
        for y in range(h):
            dst = ((cy + y) * W + cx) * 3
            canvas[dst:dst + w * 3] = rgb[y * w * 3:(y + 1) * w * 3]

    out = "build/preview/contact.png"
    write_png(out, W, H, bytes(canvas))
    print(f"{out}  {W}x{H}  ({len(tiles)} frames)")
    for i, p in enumerate(files):
        print(f"  [{i // cols},{i % cols}] {os.path.basename(p)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
