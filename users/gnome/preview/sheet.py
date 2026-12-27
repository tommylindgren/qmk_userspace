# SPDX-License-Identifier: GPL-2.0-or-later
# Turns the frames gnome_preview prints into one PNG contact sheet, scaled up, with the standard library only.
import sys, zlib, struct

def read(path):
    scenes, cur = [], None
    for line in open(path):
        line = line.rstrip("\n")
        if line.startswith("@"):
            cur = [line[1:], []]
            scenes.append(cur)
        elif cur is not None and line:
            cur[1].append(line)
    return scenes

def png(rows, w, h, path):
    raw = b"".join(b"\x00" + bytes(r) for r in rows)
    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)) +
                           chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

def main():
    src, out = sys.argv[1], sys.argv[2]
    first = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    count = int(sys.argv[4]) if len(sys.argv) > 4 else 99
    y0 = int(sys.argv[5]) if len(sys.argv) > 5 else 0      # the rows to show, to look closer at a part
    y1 = int(sys.argv[6]) if len(sys.argv) > 6 else 128
    scale = int(sys.argv[7]) if len(sys.argv) > 7 else 4
    gap = 3
    scenes = read(src)[first:first + count]
    cols = len(scenes)
    sw, sh = 32, y1 - y0
    width = cols * (sw * scale + gap * scale) + gap * scale
    height = sh * scale + 2 * gap * scale
    rows = [[40] * width for _ in range(height)]  # a mid-dark grey frame, so the screens' black shows
    for i, (_, lines) in enumerate(scenes):
        ox = gap * scale + i * (sw * scale + gap * scale)
        oy = gap * scale
        for y, line in enumerate(lines[y0:y1]):
            for x, ch in enumerate(line):
                v = 255 if ch == "#" else 0
                for dy in range(scale):
                    row = rows[oy + y * scale + dy]
                    for dx in range(scale):
                        row[ox + x * scale + dx] = v
    png(rows, width, height, out)
    print("wrote", out, [n for n, _ in scenes])

main()
