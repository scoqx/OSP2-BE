"""Icons of the demo panel (cg_be_demoplayer.c): white on transparent, 32x32 TGA.

Drawn at 8x and scaled down, so the edges are smooth. Run from the repo root:
    python tools/make_demo_icons.py
Output: assets/gfx/be_ui/demo/*.tga
"""
import math
import os
import sys

from PIL import Image, ImageDraw

OUT = 32
S = 8               # supersampling
N = OUT * S         # drawing size
W = (255, 255, 255, 255)
LW = int(2.6 * S)   # line width of the outline icons


def px(v):
    """32-pixel grid units to drawing pixels"""
    return v * S


def new():
    img = Image.new("RGBA", (N, N), (255, 255, 255, 0))
    return img, ImageDraw.Draw(img)


def tri(d, pts):
    d.polygon([(px(x), px(y)) for x, y in pts], fill=W)


def bar(d, x0, y0, x1, y1):
    d.rounded_rectangle([px(x0), px(y0), px(x1), px(y1)], radius=px(0.8), fill=W)


def line(d, pts, width=LW):
    d.line([(px(x), px(y)) for x, y in pts], fill=W, width=width, joint="curve")
    r = width / 2
    for x, y in (pts[0], pts[-1]):
        d.ellipse([px(x) - r, px(y) - r, px(x) + r, px(y) + r], fill=W)


def play():
    img, d = new()
    tri(d, [(9, 6), (26, 16), (9, 26)])
    return img


def pause():
    img, d = new()
    bar(d, 8, 6, 13.5, 26)
    bar(d, 18.5, 6, 24, 26)
    return img


def start():
    img, d = new()
    bar(d, 5, 7, 8.5, 25)
    tri(d, [(17, 7), (17, 25), (9, 16)])
    tri(d, [(27, 7), (27, 25), (19, 16)])
    return img


def frame_back():
    img, d = new()
    tri(d, [(21, 7), (21, 25), (9, 16)])
    bar(d, 22.5, 7, 26, 25)
    return img


def frame_fwd():
    img, d = new()
    bar(d, 6, 7, 9.5, 25)
    tri(d, [(11, 7), (11, 25), (23, 16)])
    return img


def eye_shape(d):
    pts_top = [(4 + 24 * t, 16 - 9 * math.sin(math.pi * t)) for t in [i / 24 for i in range(25)]]
    pts_bot = [(4 + 24 * t, 16 + 9 * math.sin(math.pi * t)) for t in [i / 24 for i in range(25)]]
    line(d, pts_top)
    line(d, pts_bot)
    d.ellipse([px(12), px(12), px(20), px(20)], fill=W)


def view():
    img, d = new()
    eye_shape(d)
    return img


def camera():
    img, d = new()
    d.rounded_rectangle([px(3), px(9), px(21), px(23)], radius=px(2.5), outline=W, width=LW)
    tri(d, [(20, 13.5), (29, 9), (29, 23), (20, 18.5)])
    return img


def gear():
    img, d = new()
    cx = cy = px(16)
    teeth = 8
    pts = []
    for i in range(teeth * 4):
        a = (i / (teeth * 4)) * 2 * math.pi
        r = px(13) if (i % 4) in (1, 2) else px(10)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    d.polygon(pts, fill=W)
    hole = px(4.5)
    d.ellipse([cx - hole, cy - hole, cx + hole, cy + hole], fill=(255, 255, 255, 0))
    return img


def hide():
    img, d = new()
    line(d, [(8, 9), (16, 17), (24, 9)])
    bar(d, 6, 22, 26, 25)
    return img


def menu():
    img, d = new()
    for y in (8, 16, 24):
        line(d, [(6, y), (26, y)])
    return img


def close():
    img, d = new()
    line(d, [(8, 8), (24, 24)])
    line(d, [(24, 8), (8, 24)])
    return img


def speaker(d):
    bar(d, 3, 12, 9, 20)
    tri(d, [(8, 12), (16, 5.5), (16, 26.5), (8, 20)])


def wave(d, r):
    """an arc of a sound wave around the speaker's mouth"""
    box = [px(16 - r), px(16 - r), px(16 + r), px(16 + r)]
    d.arc(box, start=-48, end=48, fill=W, width=int(2.4 * S))


def volume():
    img, d = new()
    speaker(d)
    wave(d, 6)
    wave(d, 11.5)
    return img


def speaker_only():
    """muted: the speaker, the cross is volume_x drawn over it in red"""
    img, d = new()
    speaker(d)
    return img


def volume_x():
    img, d = new()
    line(d, [(20, 11.5), (28, 20.5)], width=int(2.4 * S))
    line(d, [(28, 11.5), (20, 20.5)], width=int(2.4 * S))
    return img


ICONS = {
    "play": play, "pause": pause, "start": start, "frame_back": frame_back, "frame_fwd": frame_fwd,
    "camera": camera, "view": view, "gear": gear, "hide": hide,
    "menu": menu, "exit": close, "volume": volume, "speaker": speaker_only, "volume_x": volume_x,
}


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out = os.path.join(root, "assets", "gfx", "be_ui", "demo")
    os.makedirs(out, exist_ok=True)
    for name, fn in ICONS.items():
        img = fn().resize((OUT, OUT), Image.LANCZOS)
        img.save(os.path.join(out, name + ".tga"), rle=False)
    print("%d icons in %s" % (len(ICONS), out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
