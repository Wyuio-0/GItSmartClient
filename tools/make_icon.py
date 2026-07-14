"""Generate app icon (app.ico + app.png) for SmartGit Client.

Style: rounded-square with a blue->teal gradient (matching the app's
highlight blue #2F6FED and the teal in the header logo) plus a white
git-branch glyph (commit nodes + branch line).

Run:  python tools/make_icon.py
"""
from PIL import Image, ImageDraw

SS = 4  # supersample factor for smooth anti-aliasing
BASE = 256
S = BASE * SS

# --- palette -------------------------------------------------------------
BLUE = (47, 111, 237)    # #2F6FED
TEAL = (34, 193, 166)    # #22C1A6
WHITE = (255, 255, 255)


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def rounded_mask(size, radius):
    m = Image.new("L", (size, size), 0)
    d = ImageDraw.Draw(m)
    d.rounded_rectangle([0, 0, size - 1, size - 1], radius=radius, fill=255)
    return m


def gradient(size, c0, c1):
    """Diagonal (top-left -> bottom-right) gradient, built cheaply by
    resizing a tiny 2x2 image up to full size (bilinear)."""
    small = Image.new("RGB", (2, 2))
    small.putpixel((0, 0), c0)
    small.putpixel((1, 0), lerp(c0, c1, 0.5))
    small.putpixel((0, 1), lerp(c0, c1, 0.5))
    small.putpixel((1, 1), c1)
    return small.resize((size, size), Image.BILINEAR)


def draw_git_glyph(draw, s):
    """White git-branch glyph: a vertical trunk with two commit nodes and
    a branch curving off to a third node (classic git fork shape)."""
    lw = int(s * 0.052)          # line width
    r = int(s * 0.058)           # node radius
    cx = int(s * 0.37)           # trunk x
    top = int(s * 0.24)
    bot = int(s * 0.76)
    bx = int(s * 0.63)           # branch node x
    by = int(s * 0.36)           # branch node y

    # trunk (bottom node -> top node)
    draw.line([(cx, top), (cx, bot)], fill=WHITE, width=lw)
    # branch: curve out from trunk up to the branch node
    fork_y = int(s * 0.5)
    draw.line([(cx, fork_y), (bx, fork_y)], fill=WHITE, width=lw)
    draw.line([(bx, fork_y), (bx, by + r)], fill=WHITE, width=lw)
    # round the elbow
    draw.ellipse([cx - lw // 2, fork_y - lw // 2,
                  cx + lw // 2, fork_y + lw // 2], fill=WHITE)
    draw.ellipse([bx - lw // 2, fork_y - lw // 2,
                  bx + lw // 2, fork_y + lw // 2], fill=WHITE)

    def node(x, y):
        draw.ellipse([x - r, y - r, x + r, y + r], fill=WHITE)

    node(cx, top)   # top commit
    node(cx, bot)   # bottom commit
    node(bx, by)    # branch commit


def build():
    # background gradient clipped to a rounded square
    grad = gradient(S, BLUE, TEAL).convert("RGBA")
    mask = rounded_mask(S, radius=int(S * 0.22))
    canvas = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    canvas.paste(grad, (0, 0), mask)

    draw = ImageDraw.Draw(canvas)
    draw_git_glyph(draw, S)

    icon = canvas.resize((BASE, BASE), Image.LANCZOS)
    icon.save("app.png")
    sizes = [(16, 16), (24, 24), (32, 32), (48, 48),
             (64, 64), (128, 128), (256, 256)]
    icon.save("app.ico", format="ICO", sizes=sizes)
    print("wrote app.png and app.ico")


if __name__ == "__main__":
    build()
