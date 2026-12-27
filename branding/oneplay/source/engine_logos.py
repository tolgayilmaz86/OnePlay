"""Build the engine's logo and icon textures in OnePlayLib/res from the OnePlay cutouts.

Run after cutout.py:  python engine_logos.py <branding/oneplay> <OnePlayLib/res>
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage

BRAND = Path(sys.argv[1])
RES = Path(sys.argv[2])

SIZE = 1024  # the samples draw the splash as a 512 x 512 sprite from this texture
NAVY = (51, 63, 74, 255)
LIGHT = (201, 209, 217, 255)  # "POWERED BY" on dark backgrounds
FONT = RES / "design" / "fonts" / "Roboto-Medium.ttf"


def load(name):
    return Image.open(BRAND / name).convert("RGBA")


def trim(im):
    return im.crop(im.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox())


def resize(im, width=None, height=None):
    k = width / im.width if width else height / im.height
    size = (round(im.width * k), round(im.height * k))
    return im.convert("RGBa").resize(size, Image.LANCZOS).convert("RGBA")


def wordmark(horizontal):
    """Return the 'OnePlay' text from a horizontal logo, without the icon."""
    alpha = np.asarray(horizontal.getchannel("A"))
    empty = np.flatnonzero(alpha.max(0) <= 8)
    # The widest run of empty columns separates the icon from the text.
    runs = np.split(empty, np.flatnonzero(np.diff(empty) > 1) + 1)
    gap = max((r for r in runs if 0 < r[0] and r[-1] < alpha.shape[1] - 1), key=len)
    return trim(horizontal.crop((gap[-1] + 1, 0, horizontal.width, horizontal.height)))


def text(label, color, height):
    font = ImageFont.truetype(str(FONT), height)
    spacing = round(height * 0.35)
    widths = [font.getbbox(c)[2] for c in label]
    im = Image.new("RGBA", (sum(widths) + spacing * (len(label) - 1), height * 2), (0, 0, 0, 0))
    draw = ImageDraw.Draw(im)
    x = 0
    for c, w in zip(label, widths):
        draw.text((x, 0), c, font=font, fill=color)
        x += w + spacing
    return trim(im)


def stack(parts, gaps):
    """Centre `parts` on one transparent SIZE x SIZE canvas, top to bottom."""
    height = sum(p.height for p in parts) + sum(gaps)
    out = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    y = (SIZE - height) // 2
    for i, p in enumerate(parts):
        out.alpha_composite(p, ((SIZE - p.width) // 2, y))
        y += p.height + (gaps[i] if i < len(gaps) else 0)
    return out


def bleed(im):
    """Copy the nearest edge colour into transparent pixels.

    The engine blends with straight alpha and filters textures linearly, so black
    in the transparent pixels would show as a dark fringe around the logo.
    """
    a = np.asarray(im).copy()
    solid = a[..., 3] > 128
    _, (iy, ix) = ndimage.distance_transform_edt(~solid, return_indices=True)
    clear = a[..., 3] == 0
    a[clear, :3] = a[iy, ix][clear, :3]
    return Image.fromarray(a, "RGBA")


def save(im, name):
    bleed(im).save(RES / name, optimize=True)
    print(name, im.size)


def logo(icon_name, horizontal_name, powered_color=None):
    icon = resize(trim(load(icon_name)), height=430)
    word = resize(wordmark(load(horizontal_name)), width=760)
    if powered_color is None:
        return stack([icon, word], [56])
    return stack([text("POWERED BY", powered_color, 40), icon, word], [48, 56])


save(logo("oneplay-icon-1024.png", "oneplay-logo-horizontal.png"), "logo_black.png")
save(logo("oneplay-icon-on-dark-1024.png", "oneplay-logo-horizontal-on-dark.png"), "logo_white.png")
save(logo("oneplay-icon-1024.png", "oneplay-logo-horizontal.png", NAVY), "logo_powered_black.png")
save(logo("oneplay-icon-on-dark-1024.png", "oneplay-logo-horizontal-on-dark.png", LIGHT), "logo_powered_white.png")
save(load("oneplay-icon-1024.png"), "icon.png")


def icon_at(size):
    """The icon on a transparent size x size canvas; small sizes drop the margin to stay legible."""
    mark = trim(load("oneplay-icon-1024.png"))
    fill = 1.0 if size <= 48 else 0.94
    mark = resize(mark, height=round(size * fill)) if mark.height >= mark.width else resize(mark, width=round(size * fill))
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    out.alpha_composite(mark, ((size - mark.width) // 2, (size - mark.height) // 2))
    return out


# Windows icon embedded in the samples by res/icon.rc, with every size Windows asks for.
ICO_SIZES = [256, 128, 96, 64, 48, 40, 32, 24, 20, 16]
icons = [icon_at(n) for n in ICO_SIZES]
icons[0].save(RES / "icon.ico", sizes=[(n, n) for n in ICO_SIZES], append_images=icons[1:])
print("icon.ico", ICO_SIZES)
for n in (16, 32, 64, 128):
    icon_at(n).save(RES / "design" / f"icon_{n}.ico", sizes=[(n, n)])
    print(f"design/icon_{n}.ico")
