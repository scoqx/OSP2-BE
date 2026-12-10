#!/usr/bin/env python3
"""Rounded rectangle texture generator (RLE TGA, optional PNG preview).

Writes the same format as gfx/2d/hudres/rounded/*.tga:
TGA type 10 (RLE true-color), 32 bpp, 8 alpha bits, bottom-left origin.
White by default, so the game tints it with the draw color.

  python tools/gen_rounded_tga.py --width 1024 --height 512 --radius 10 \
      -o assets/gfx/2d/hudres/rounded/square21r10.tga --png

Outline only: add --border 4 (pixels).
--radius is a percent of the shorter side; --radius-px sets it in pixels.

Slices for any-size drawing (corners stay round, the centre stretches):
  --slice h   -> <name>_l, _c, _r   (fixed height, any width)
  --slice v   -> <name>_t, _m, _b   (fixed width, any height)
  --slice 9   -> <name>_tl _t _tr _l _c _r _bl _b _br
--cap sets the corner piece size in pixels (default: radius rounded up).

Icons instead of a rounded rect: --shape check|chevron_down|chevron_up|chevron_right|chevron_left|search
(--stroke sets the line width in pixels).
"""

import argparse
import math
import struct
import sys
import zlib


def inside_rr(x, y, x0, y0, x1, y1, r):
    """Point inside the rounded rect [x0,x1)x[y0,y1) with corner radius r."""
    if x < x0 or x >= x1 or y < y0 or y >= y1:
        return False
    cx = x0 + r if x < x0 + r else (x1 - r if x >= x1 - r else None)
    cy = y0 + r if y < y0 + r else (y1 - r if y >= y1 - r else None)
    if cx is None or cy is None or r <= 0:
        return True
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r


def coverage(px, py, w, h, r, ss, border):
    """Alpha 0..255 of pixel (px, py): filled rounded rect, or its outline
    of `border` px when border > 0."""
    edge = max(r, border) + 1
    if not (px < edge or py < edge or px >= w - edge or py >= h - edge):
        return 0 if border > 0 else 255
    inside = 0
    step = 1.0 / ss
    ri = max(0.0, r - border)
    for sy in range(ss):
        y = py + (sy + 0.5) * step
        for sx in range(ss):
            x = px + (sx + 0.5) * step
            if not inside_rr(x, y, 0, 0, w, h, r):
                continue
            if border > 0 and inside_rr(x, y, border, border, w - border, h - border, ri):
                continue
            inside += 1
    return (inside * 255 + (ss * ss) // 2) // (ss * ss)


def make_alpha(w, h, r, ss, border=0):
    rows = []
    for py in range(h):
        rows.append(bytes(coverage(px, py, w, h, r, ss, border) for px in range(w)))
    return rows  # top to bottom


def _seg_dist2(x, y, a, b):
    ax, ay = a
    bx, by = b
    dx, dy = bx - ax, by - ay
    l2 = dx * dx + dy * dy
    t = 0.0 if l2 == 0 else max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / l2))
    qx, qy = ax + t * dx - x, ay + t * dy - y
    return qx * qx + qy * qy


def make_stroke_alpha(w, h, segs, rings, thick, ss):
    """Antialiased strokes: segs = [((x0,y0),(x1,y1))] in 0..1 units of the
    image, rings = [(cx, cy, r)] in the same units. Round caps."""
    half = thick / 2.0
    h2 = half * half
    S = [((a[0] * w, a[1] * h), (b[0] * w, b[1] * h)) for a, b in segs]
    R = [(cx * w, cy * h, r * min(w, h)) for cx, cy, r in rings]
    step = 1.0 / ss
    rows = []
    for py in range(h):
        row = bytearray(w)
        for px in range(w):
            n = 0
            for sy in range(ss):
                y = py + (sy + 0.5) * step
                for sx in range(ss):
                    x = px + (sx + 0.5) * step
                    hit = any(_seg_dist2(x, y, a, b) <= h2 for a, b in S)
                    if not hit:
                        for cx, cy, r in R:
                            if abs(math.hypot(x - cx, y - cy) - r) <= half:
                                hit = True
                                break
                    n += hit
            row[px] = (n * 255 + (ss * ss) // 2) // (ss * ss)
        rows.append(bytes(row))
    return rows


SHAPES = {
    # segments, rings (0..1 image units)
    "check": ([((0.18, 0.52), (0.42, 0.76)), ((0.42, 0.76), (0.84, 0.28))], []),
    "chevron_down": ([((0.22, 0.36), (0.5, 0.64)), ((0.5, 0.64), (0.78, 0.36))], []),
    "chevron_up": ([((0.22, 0.64), (0.5, 0.36)), ((0.5, 0.36), (0.78, 0.64))], []),
    "chevron_right": ([((0.36, 0.22), (0.64, 0.5)), ((0.64, 0.5), (0.36, 0.78))], []),
    "chevron_left": ([((0.64, 0.22), (0.36, 0.5)), ((0.36, 0.5), (0.64, 0.78))], []),
    "close": ([((0.22, 0.22), (0.78, 0.78)), ((0.78, 0.22), (0.22, 0.78))], []),
    "search": ([((0.60, 0.60), (0.84, 0.84))], [(0.42, 0.42, 0.26)]),
}


def crop(rows, x0, y0, x1, y1):
    return [r[x0:x1] for r in rows[y0:y1]]


def slice_parts(rows, w, h, mode, cap):
    """name suffix -> (pw, ph, rows)."""
    xs = [(0, cap, "l"), (cap, w - cap, "c"), (w - cap, w, "r")]
    ys = [(0, cap, "t"), (cap, h - cap, "m"), (h - cap, h, "b")]
    out = {}
    if mode == "h":
        for x0, x1, n in xs:
            out[n] = (x1 - x0, h, crop(rows, x0, 0, x1, h))
    elif mode == "v":
        for y0, y1, n in ys:
            out[n] = (w, y1 - y0, crop(rows, 0, y0, w, y1))
    else:
        for y0, y1, ny in ys:
            for x0, x1, nx in xs:
                n = {"tc": "t", "bc": "b", "ml": "l", "mr": "r", "mc": "c"}.get(ny + nx, ny + nx)
                out[n] = (x1 - x0, y1 - y0, crop(rows, x0, y0, x1, y1))
    return out


def rle_row(pixels):
    """pixels: list of 4-byte BGRA bytes -> RLE packets for one scanline."""
    out = bytearray()
    i = 0
    n = len(pixels)
    while i < n:
        j = i + 1
        while j < n and j - i < 128 and pixels[j] == pixels[i]:
            j += 1
        if j - i >= 2:
            out.append(0x80 | (j - i - 1))
            out += pixels[i]
            i = j
            continue
        # raw packet until a run of 2+ starts
        j = i + 1
        while j < n and j - i < 128 and not (j + 1 < n and pixels[j] == pixels[j + 1]):
            j += 1
        out.append(j - i - 1)
        for p in pixels[i:j]:
            out += p
        i = j
    return out


def write_tga(path, w, h, rgb, alpha_rows):
    b, g, r = rgb[2], rgb[1], rgb[0]
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 10, 0, 0, 0, 0, 0, w, h, 32, 8)
    data = bytearray(header)
    for row in reversed(alpha_rows):  # bottom-left origin
        data += rle_row([bytes((b, g, r, a)) for a in row])
    data += b"\0" * 8 + b"TRUEVISION-XFILE.\0"
    with open(path, "wb") as f:
        f.write(data)


def read_tga_rle(path):
    with open(path, "rb") as f:
        d = f.read()
    idlen, _, typ = d[0], d[1], d[2]
    w, h, bpp, desc = struct.unpack("<HHBB", d[12:18])
    assert typ == 10 and bpp == 32, "expected RLE 32bpp"
    pos = 18 + idlen
    px = bytearray()
    need = w * h * 4
    while len(px) < need:
        c = d[pos]
        pos += 1
        cnt = (c & 0x7F) + 1
        if c & 0x80:
            px += d[pos:pos + 4] * cnt
            pos += 4
        else:
            px += d[pos:pos + 4 * cnt]
            pos += 4 * cnt
    rows = [px[y * w * 4:(y + 1) * w * 4] for y in range(h)]
    if not desc & 0x20:
        rows.reverse()
    return w, h, rows


def write_png(path, w, h, rgb, alpha_rows):
    raw = bytearray()
    for row in alpha_rows:
        raw.append(0)
        for a in row:
            raw += bytes((rgb[0], rgb[1], rgb[2], a))

    def chunk(tag, body):
        c = struct.pack(">I", len(body)) + tag + body
        return c + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--width", type=int, default=1024)
    ap.add_argument("--height", type=int, default=512)
    ap.add_argument("--radius", type=float, default=10.0, help="percent of the shorter side")
    ap.add_argument("--radius-px", type=float, help="corner radius in pixels (overrides --radius)")
    ap.add_argument("--color", default="FFFFFF", help="hex RGB, white = tinted in game")
    ap.add_argument("--border", type=float, default=0, help="outline width in pixels (0 = filled)")
    ap.add_argument("--ss", type=int, default=4, help="supersampling per axis (anti-aliasing)")
    ap.add_argument("--png", action="store_true", help="also write a .png preview next to the .tga")
    ap.add_argument("--selftest", action="store_true", help="decode the written TGA and compare")
    ap.add_argument("--slice", choices=("h", "v", "9"), help="write corner/centre slices instead of one image")
    ap.add_argument("--cap", type=int, help="slice corner size in pixels (default: ceil(radius))")
    ap.add_argument("--shape", choices=sorted(SHAPES), help="draw an icon instead of a rounded rect")
    ap.add_argument("--stroke", type=float, default=8.0, help="icon line width in pixels")
    ap.add_argument("-o", "--output", required=True)
    a = ap.parse_args()

    w, h = a.width, a.height
    r = a.radius_px if a.radius_px is not None else min(w, h) * a.radius / 100.0
    r = max(0.0, min(r, min(w, h) / 2.0))
    rgb = bytes.fromhex(a.color)

    if a.shape:
        segs, rings = SHAPES[a.shape]
        alpha = make_stroke_alpha(w, h, segs, rings, a.stroke, max(1, a.ss))
    else:
        alpha = make_alpha(w, h, r, max(1, a.ss), a.border)

    if a.slice:
        cap = a.cap if a.cap else int(math.ceil(max(r, a.border)))
        base = a.output.rsplit(".", 1)[0]
        parts = slice_parts(alpha, w, h, a.slice, cap)
        for n, (pw, ph, rows) in parts.items():
            write_tga("%s_%s.tga" % (base, n), pw, ph, rgb, rows)
        print("%s_*: %d slices, cap %dpx, radius %.1fpx" % (base, len(parts), cap, r))
        if a.png:
            write_png(base + ".png", w, h, rgb, alpha)
        if a.selftest:
            back = []
            if a.slice == "h":
                back = [b"".join(parts[n][2][y] for n in "lcr") for y in range(h)]
            elif a.slice == "v":
                back = [row for n in "tmb" for row in parts[n][2]]
            else:
                for band in (("tl", "t", "tr"), ("l", "c", "r"), ("bl", "b", "br")):
                    for y in range(parts[band[0]][1]):
                        back.append(b"".join(parts[n][2][y] for n in band))
            ok = back == alpha
            for n, (pw, ph, rows) in parts.items():
                tw, th, trows = read_tga_rle("%s_%s.tga" % (base, n))
                ok = ok and (tw, th) == (pw, ph) and all(trows[y][3::4] == rows[y] for y in range(ph))
            print("selftest:", "ok" if ok else "FAILED")
            return 0 if ok else 1
        return 0

    write_tga(a.output, w, h, rgb, alpha)
    print("%s: %dx%d radius %.1fpx" % (a.output, w, h, r))

    if a.png:
        png = a.output.rsplit(".", 1)[0] + ".png"
        write_png(png, w, h, rgb, alpha)
        print(png)

    if a.selftest:
        tw, th, rows = read_tga_rle(a.output)
        ok = (tw, th) == (w, h) and all(rows[y][3::4] == alpha[y] for y in range(h))
        print("selftest:", "ok" if ok else "FAILED")
        return 0 if ok else 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
