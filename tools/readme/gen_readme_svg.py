"""Generate the README header banner and link buttons (docs/readme/*.svg).

Style follows the OSP2-BE ModDB theme (docs/moddb/osp2be-variant-a.css):
black background, Chakra Petch, square corners, grey accent #717984.

Text is converted to paths so GitHub renders the font without loading it.

Usage (needs fonttools, brotli, pillow):
  python gen_readme_svg.py <ChakraPetch-400.woff2> <ChakraPetch-600.woff2>
Fonts: the two woff2 URLs from the @font-face rules in osp2be-variant-a.css.
"""
import base64
import io
import os
import sys

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "docs", "readme")
ICON = os.path.join(ROOT, "assets", "gfx", "2d", "blender_180.png")

BG = "#000000"
LINE = "#242424"          # rgba(255,255,255,.14) over black
ACCENT = "#717984"
ACCENT_BG = "#1c1e21"     # rgba(113,121,132,.25) over black
TITLE = "#f0f2f5"
TEXT = "#eff4fa"
DIM = "#707580"


class Font:
    def __init__(self, path):
        self.f = TTFont(path)
        self.gs = self.f.getGlyphSet()
        self.cmap = self.f.getBestCmap()
        self.upm = self.f["head"].unitsPerEm

    def width(self, text, size, spacing=0.0):
        s = size / self.upm
        w = sum(self.gs[self.cmap[ord(c)]].width * s for c in text)
        return w + spacing * max(len(text) - 1, 0)

    def path(self, text, x, y, size, spacing=0.0):
        """SVG path data for text with its baseline at (x, y)."""
        s = size / self.upm
        out = []
        for c in text:
            g = self.gs[self.cmap[ord(c)]]
            pen = SVGPathPen(self.gs)
            g.draw(TransformPen(pen, (s, 0, 0, -s, x, y)))
            out.append(pen.getCommands())
            x += g.width * s + spacing
        return " ".join(p for p in out if p)


def fmt(v):
    return ("%.2f" % v).rstrip("0").rstrip(".")


def text_el(font, text, x, y, size, fill, spacing=0.0):
    return '<path fill="%s" d="%s"/>' % (fill, font.path(text, x, y, size, spacing))


def icon_data(px):
    im = Image.open(ICON).convert("RGBA")
    im = im.crop(im.getbbox())
    im.thumbnail((px, px), Image.LANCZOS)
    tile = Image.new("RGBA", (px, px), (0, 0, 0, 0))
    tile.paste(im, ((px - im.width) // 2, (px - im.height) // 2), im)
    buf = io.BytesIO()
    tile.save(buf, "PNG", optimize=True)
    return base64.b64encode(buf.getvalue()).decode()


def write(name, body, w, h, title):
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" '
           'viewBox="0 0 %d %d" role="img" aria-label="%s"><title>%s</title>%s</svg>\n'
           % (w, h, w, h, title, title, body))
    with open(os.path.join(OUT, name), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(svg)


def banner(reg, semi):
    w, h = 880, 220
    parts = [
        '<rect width="%d" height="%d" fill="%s"/>' % (w, h, BG),
        '<rect x="0.5" y="0.5" width="%d" height="%d" fill="none" stroke="%s"/>' % (w - 1, h - 1, LINE),
    ]
    # icon on a light tile, as on the website
    t, tx, ty = 132, 44, (h - 132) // 2
    parts.append('<rect x="%d" y="%d" width="%d" height="%d" fill="%s"/>' % (tx, ty, t, t, TITLE))
    parts.append('<image x="%d" y="%d" width="%d" height="%d" href="data:image/png;base64,%s"/>'
                 % (tx + 6, ty + 6, t - 12, t - 12, icon_data(2 * (t - 12))))
    # title block with the accent mark on the left, as a selected menu row
    bx = tx + t + 36
    parts.append('<rect x="%d" y="%d" width="2" height="%d" fill="%s"/>' % (bx, ty, t, ACCENT))
    x = bx + 22
    parts.append(text_el(semi, "OSP2-BE", x, ty + 62, 64, TITLE, 4))
    parts.append(text_el(reg, "QUAKE III ARENA MOD", x + 2, ty + 94, 17, DIM, 4))
    parts.append(text_el(reg, "Extended edition of OSP2 for OSP servers and other communities",
                         x + 2, ty + 126, 15, TEXT, 0.3))
    # corner ticks, a hint of the in-game frame
    for cx, cy, dx, dy in ((8, 8, 1, 1), (w - 8, 8, -1, 1), (8, h - 8, 1, -1), (w - 8, h - 8, -1, -1)):
        parts.append('<path fill="none" stroke="%s" d="M%d %dh%d M%d %dv%d"/>'
                     % (ACCENT, cx, cy, 14 * dx, cx, cy, 14 * dy))
    write("header.svg", "".join(parts), w, h, "OSP2-BE: Quake III Arena mod")


def button(reg, semi, name, label, primary=False):
    size, spacing, padx, h = 13, 1.6, 20, 38
    tw = semi.width(label, size, spacing)
    w = int(round(tw + 2 * padx))
    # primary keeps the accent stroke so its edge shows on GitHub's light theme
    fill, stroke, fg = (TITLE, ACCENT, BG) if primary else (ACCENT_BG, ACCENT, TITLE)
    body = ('<rect x="0.5" y="0.5" width="%d" height="%d" fill="%s" stroke="%s"/>'
            % (w - 1, h - 1, fill, stroke))
    body += text_el(semi, label, (w - tw) / 2, h / 2 + size * 0.36, size, fg, spacing)
    write(name, body, w, h, label.title())


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    reg, semi = Font(sys.argv[1]), Font(sys.argv[2])
    os.makedirs(OUT, exist_ok=True)
    banner(reg, semi)
    button(reg, semi, "btn-download.svg", "DOWNLOAD .PK3", primary=True)
    button(reg, semi, "btn-moddb.svg", "MODDB")
    button(reg, semi, "btn-website.svg", "WEBSITE")
    button(reg, semi, "btn-telegram.svg", "TELEGRAM")
    button(reg, semi, "btn-discord.svg", "DISCORD")
    for n in sorted(os.listdir(OUT)):
        print(n, os.path.getsize(os.path.join(OUT, n)))


if __name__ == "__main__":
    main()
