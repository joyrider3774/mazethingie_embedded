"""The itch.io cover image of this game: metadata/itch_cover.png, 630x500, the size
itch.io recommends (it wants 315x250 at least, the same 1.26:1 shape). itch.io shows
it wherever it links to the project from elsewhere on the site.

The cart's box art (tools/make_boxart.py) laid out again for the wider picture, from
the same art: drawn at 158x125 in the game's own pixels, scaled up four times so every
pixel stays sharp, and a single output pixel trimmed off either side to make 630 wide.
No colour limit here: that is the CHGame menu's rule, not itch.io's.

    python tools/make_itch_cover.py            writes metadata/itch_cover.png

Needs Python 3 with Pillow, and the Impact font (Windows has it; elsewhere give it
with --font). Commit the PNG it writes: the release build does not run this."""
import argparse, math, os, random, sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_boxart as art
from make_boxart import INK, keyed, skin, frame, outlined

ROOT = art.ROOT
W, H = 158, 125             # the picture in the game's pixels
SCALE = 4                   # 632x500, trimmed to 630x500, itch.io's recommended size
OUT = (630, 500)
MIN_SIZE = (315, 250)       # itch.io's smallest
FONT = art.IMPACT


class Cover:
    """the box art's Poster at the cover's size: a background, the sprites over it
    and the title over everything"""
    def __init__(self, bg):
        self.bg = Image.new("RGB", (W, H), bg)
        self.d = ImageDraw.Draw(self.bg)
        self.sprites = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        self.d_sprites = ImageDraw.Draw(self.sprites)
        self.top = Image.new("RGBA", (W, H), (0, 0, 0, 0))

    def rays(self, cx, cy, c1, c2, n=16):
        self.d.rectangle((0, 0, W - 1, H - 1), fill=c1)
        for i in range(0, n, 2):
            a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
            self.d.polygon([(cx, cy), (cx + 400 * math.cos(a0), cy + 400 * math.sin(a0)),
                            (cx + 400 * math.cos(a1), cy + 400 * math.sin(a1))], fill=c2)

    def sprite(self, im, x, y, scale=1, outline=None):
        im = outlined(im, outline, scale) if outline else im.resize((im.width * scale, im.height * scale), Image.NEAREST)
        self.sprites.alpha_composite(im, (int(x), int(y)))

    def title(self, text, y, fill_top, fill_bottom, outline, shadow=None, width=150, max_size=40, x=None,
              bottom=None):
        """the title as on the box art, as wide as width at most and, given bottom,
        ending above that row; returns the row below it"""
        size = max_size
        while True:
            f = ImageFont.truetype(FONT, size)
            l, t, r, b = f.getbbox(text)
            low = y + (b - t) + 6 + (2 if shadow else 0)
            if (r - l <= width and (bottom is None or low <= bottom)) or size <= 8:
                break
            size -= 1
        w, h = r - l, b - t
        m = Image.new("L", (w + 8, h + 8), 0)
        dm = ImageDraw.Draw(m)
        dm.fontmode = "1"
        dm.text((4 - l, 4 - t), text, font=f, fill=255)
        x0 = (W - m.width) // 2 if x is None else x
        ring = m.filter(ImageFilter.MaxFilter(5))           # a 2-pixel outline
        if shadow:
            self.top.paste(Image.new("RGBA", m.size, shadow + (255,)), (x0 + 2, y + 2), ring)
        self.top.paste(Image.new("RGBA", m.size, outline + (255,)), (x0, y), ring)
        fill = Image.new("RGBA", m.size, fill_top + (255,))
        ImageDraw.Draw(fill).rectangle((0, 4 + h * 55 // 100, m.width, m.height), fill=fill_bottom + (255,))
        self.top.paste(fill, (x0, y), m)
        return y + h + 6 + (2 if shadow else 0)

    def render(self):
        im = self.bg.convert("RGBA")
        im.alpha_composite(self.sprites)
        im.alpha_composite(self.top)
        im = im.convert("RGB").resize((W * SCALE, H * SCALE), Image.NEAREST)
        dx, dy = (im.width - OUT[0]) // 2, (im.height - OUT[1]) // 2
        return im.crop((dx, dy, dx + OUT[0], dy + OUT[1]))


# ---------------------------------------------------------------- the picture

def cover():
    """the box art's maze with its solved route, wider, under the title on one line"""
    bg, wall, path, ink = (0, 0, 0), (40, 200, 255), (235, 40, 40), (0, 0, 0)
    p = Cover(bg)
    d = p.d
    # MAZE in yellow and THINGIE in white, side by side
    below = p.title("MAZE", 1, (255, 230, 0), (255, 140, 0), ink, None, width=60, max_size=26, x=14)
    maze_w = p.top.getbbox()[2]
    p.title("THINGIE", 1, (255, 255, 255), (40, 200, 255), ink, None, width=W - maze_w - 16, max_size=26,
            x=maze_w + 1)
    l, _, r, _ = p.top.getbbox()                          # the two words centred as one
    p.top = p.top.transform(p.top.size, Image.AFFINE, (1, 0, l - (W - (r - l)) // 2, 0, 1, 0))
    cw = 10
    cols = (W - 8) // cw
    ox = (W - cols * cw) // 2
    oy = below + 3
    rows = (H - 3 - oy) // cw
    random.seed(3774)
    walls = set()
    for c in range(cols):
        for r in range(rows):
            walls |= {((c, r), (c + 1, r)), ((c, r), (c, r + 1))}
    stack, parent, seen = [(0, 0)], {(0, 0): None}, {(0, 0)}
    while stack:
        c, r = stack[-1]
        nb = [(c + a, r + b) for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))
              if 0 <= c + a < cols and 0 <= r + b < rows and (c + a, r + b) not in seen]
        if not nb:
            stack.pop()
            continue
        n = random.choice(nb)
        walls.discard((min((c, r), n), max((c, r), n)))
        seen.add(n)
        parent[n] = (c, r)
        stack.append(n)
    route, q = [], (cols - 1, rows - 1)
    while q:
        route.append(q)
        q = parent[q]
    cen = lambda c, r: (ox + c * cw + cw // 2, oy + r * cw + cw // 2)
    d.rectangle((ox - 2, oy - 2, ox + cols * cw + 2, oy + rows * cw + 2), fill=(20, 60, 110))
    d.rectangle((ox, oy, ox + cols * cw, oy + rows * cw), fill=bg)
    d.line([cen(*q) for q in route], fill=path, width=3)
    for a, b in walls:
        (c, r), (c2, r2) = a, b
        if c2 > c:
            x = ox + (c + 1) * cw
            d.rectangle((x - 1, oy + r * cw - 1, x, oy + (r + 1) * cw), fill=wall)
        else:
            y = oy + (r + 1) * cw
            d.rectangle((ox + c * cw - 1, y - 1, ox + (c + 1) * cw, y), fill=wall)
    d.rectangle((ox - 1, oy - 1, ox + cols * cw, oy + rows * cw), outline=wall, width=2)
    d.rectangle((ox - 1, oy + 1, ox + 1, oy + cw - 2), fill=bg)
    x, y = cen(*route[-1])
    d.ellipse((x - 4, y - 4, x + 4, y + 4), fill=(255, 255, 255))
    x, y = cen(*route[0])
    d.rectangle((x - 3, y - 3, x + 3, y + 3), fill=(255, 230, 0))
    return p.render()


def main():
    global FONT
    ap = argparse.ArgumentParser(description="the itch.io cover image of this game")
    ap.add_argument("--font", default=FONT, help="Impact's TTF file (default %(default)s)")
    a = ap.parse_args()
    if not os.path.isfile(a.font):
        sys.exit("no font %s: give Impact's TTF file with --font" % a.font)
    FONT = a.font
    im = cover()
    if im.width < MIN_SIZE[0] or im.height < MIN_SIZE[1]:
        sys.exit("cover is %dx%d, itch.io wants %dx%d at least" % (im.size + MIN_SIZE))
    out = os.path.join(ROOT, "metadata", "itch_cover.png")
    im.save(out, optimize=True)
    print("%s: %dx%d" % (os.path.relpath(out, ROOT), im.width, im.height))


if __name__ == "__main__":
    main()
