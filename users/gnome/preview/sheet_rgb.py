# SPDX-License-Identifier: GPL-2.0-or-later
# Turns the pictures tft_check writes (135 x 240, RGB565 with the bytes swapped) into one PNG contact sheet, scaled up, standard library only.
import struct, sys, zlib

W, H = 135, 240

def png(rows, w, h, path):
    raw = b"".join(b"\x00" + bytes(r) for r in rows)
    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                           chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

def main():
    src, out = sys.argv[1], sys.argv[2]
    first = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    count = int(sys.argv[4]) if len(sys.argv) > 4 else 99
    y0 = int(sys.argv[5]) if len(sys.argv) > 5 else 0
    y1 = int(sys.argv[6]) if len(sys.argv) > 6 else H
    scale = int(sys.argv[7]) if len(sys.argv) > 7 else 2
    x0 = int(sys.argv[8]) if len(sys.argv) > 8 else 0        # the columns to show
    x1 = int(sys.argv[9]) if len(sys.argv) > 9 else W
    per_row = int(sys.argv[10]) if len(sys.argv) > 10 else 1000
    data = open(src, "rb").read()
    n = len(data) // (W * H * 2)
    pics = list(range(n))[first:first + count]
    gap = 6
    cw, ch = (x1 - x0) * scale, (y1 - y0) * scale
    ncols = min(len(pics), per_row)
    nrows = (len(pics) + per_row - 1) // per_row
    width = ncols * (cw + gap) + gap
    height = nrows * (ch + gap) + gap
    rows = [[40, 40, 40] * width for _ in range(height)]
    for k, i in enumerate(pics):
        base = i * W * H * 2
        ox = gap + (k % per_row) * (cw + gap)
        oy = gap + (k // per_row) * (ch + gap)
        for y in range(y0, y1):
            line = bytearray()
            for x in range(x0, x1):
                o = base + (y * W + x) * 2
                v = (data[o] << 8) | data[o + 1]  # the swapped bytes: first byte is the high one
                r = ((v >> 11) & 31) << 3; g = ((v >> 5) & 63) << 2; b = (v & 31) << 3
                line += bytes([r, g, b]) * scale
            for dy in range(scale):
                rows[oy + (y - y0) * scale + dy][ox * 3:(ox + cw) * 3] = list(line)
    png(rows, width, height, out)
    print("wrote", out, "with", len(pics), "of", n, "pictures")

main()
