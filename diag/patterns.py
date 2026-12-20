"""Side-by-side stereo test patterns for vp2-overlay.

Each eye's half spans +-HALF degrees; positions use tan() so marks sit at true angles from straight ahead.
Usage: patterns.py OUT_DIR  ->  maddox-r.png maddox-l.png target.png probe.png
"""
import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HALF = 10.0
N = 2048
PROBE_GRID = (-8, -4, 0, 4, 8)
FONT = ImageFont.load_default(size=28)


def px(deg):
    return N / 2 + math.tan(math.radians(deg)) / math.tan(math.radians(HALF)) * N / 2


def blank():
    return Image.new("RGB", (N, N), (0, 0, 0))


def ruler(img, color=(255, 255, 255)):
    """Scales through straight ahead: 0.25 deg ticks, labels every 1 deg (+ = right / up)."""
    d = ImageDraw.Draw(img)
    c = N / 2
    lim = 8.0
    d.line([(px(-lim), c), (px(lim), c)], fill=color, width=3)
    d.line([(c, px(-lim)), (c, px(lim))], fill=color, width=3)
    for i in range(-32, 33):
        a = i * 0.25
        major = i % 4 == 0
        half = 40 if major else (24 if i % 2 == 0 else 14)
        w = 4 if major else 3
        x, y = px(a), px(-a)
        d.line([(x, c - half), (x, c + half)], fill=color, width=w)
        d.line([(c - half, y), (c + half, y)], fill=color, width=w)
        if major and i != 0:
            d.text((x, c + 50), f"{a:+.0f}", fill=color, font=FONT, anchor="mt")
            d.text((c + 50, y), f"{a:+.0f}", fill=color, font=FONT, anchor="lm")
    return img


def dot(img, color=(255, 40, 40)):
    c, r = N / 2, 10
    ImageDraw.Draw(img).ellipse([(c - r, c - r), (c + r, c + r)], fill=color)
    return img


def target(img, color=(255, 255, 255)):
    ruler(img, color)
    d = ImageDraw.Draw(img)
    c = N / 2
    for a in (2.0, 5.0, 9.0):
        r = px(a) - c
        d.ellipse([(c - r, c - r), (c + r, c + r)], outline=color, width=3)
    return img


def probe(img, r=12):
    """Pure green dots (distortion's green channel) at PROBE_GRID directions."""
    d = ImageDraw.Draw(img)
    for ax in PROBE_GRID:
        for ay in PROBE_GRID:
            x, y = px(ax), px(-ay)
            d.ellipse([(x - r, y - r), (x + r, y + r)], fill=(0, 255, 0))
    return img


def sbs(left, right):
    out = Image.new("RGB", (2 * N, N))
    out.paste(left, (0, 0))
    out.paste(right, (N, 0))
    return out


def main():
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    sbs(ruler(blank()), dot(blank())).save(out / "maddox-r.png")
    sbs(dot(blank()), ruler(blank())).save(out / "maddox-l.png")
    sbs(target(blank()), target(blank())).save(out / "target.png")
    sbs(probe(blank()), probe(blank())).save(out / "probe.png")


if __name__ == "__main__":
    main()
