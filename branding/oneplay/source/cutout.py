"""Cut the OnePlay logo out of its white JPEG background and clean it up."""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

SRC = Path(sys.argv[1])
OUT = Path(sys.argv[2])
OUT.mkdir(parents=True, exist_ok=True)

NAVY = np.array([51, 63, 74], float)
GREEN = np.array([80, 158, 132], float)
PALETTE = np.stack([NAVY, GREEN])
WHITE = np.array([255, 255, 255], float)
ON_DARK = np.array([245, 247, 250], float)  # replaces navy on dark backgrounds


def smoothstep(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def cutout(path, scale):
    """Return (rgba_normal, rgba_on_dark) at `scale` x the source size."""
    src = Image.open(path).convert("RGB")
    ss = scale * 2  # work at 2x the output size, then downsample for clean edges
    big = src.resize((src.width * ss, src.height * ss), Image.BICUBIC)
    big = big.filter(ImageFilter.GaussianBlur(ss * 0.45))  # smooth JPEG blocks
    p = np.asarray(big).astype(float)

    # Background is not pure white; measure it from the corners.
    bg = np.median(np.concatenate([p[:8, :8], p[-8:, -8:], p[:8, -8:], p[-8:, :8]]).reshape(-1, 3), 0)

    # Treat each pixel as a mix of background and one brand colour.
    d = bg - p
    alphas, resid = [], []
    for f in PALETTE:
        v = bg - f
        t = np.clip((d @ v) / (v @ v), 0, 1)
        alphas.append(t)
        resid.append(np.linalg.norm(d - t[..., None] * v, axis=-1))
    label = np.argmin(np.stack(resid), 0)
    alpha = np.where(label == 0, alphas[0], alphas[1])
    # Edge pixels are too faint to tell navy from green by colour alone, and shaded
    # green edges can pass for navy. Give each one the colour of the nearest solid pixel.
    solid = alpha > 0.85
    _, (iy, ix) = ndimage.distance_transform_edt(~solid, return_indices=True)
    label = label[iy, ix]
    alpha = np.where(label == 0, alphas[0], alphas[1])
    alpha = smoothstep(0.12, 0.88, alpha)  # drop background noise, firm up edges

    # Solid areas keep their original shading; edge pixels take the pure brand colour.
    pure = PALETTE[label]
    keep = smoothstep(0.75, 0.97, alpha)[..., None]
    rgb = pure * (1 - keep) + np.clip(p, 0, 255) * keep

    def pack(rgb):
        rgba = np.dstack([rgb, alpha * 255]).round().clip(0, 255).astype(np.uint8)
        im = Image.fromarray(rgba, "RGBA")
        # Downsample in premultiplied space so edges stay free of halos.
        return im.convert("RGBa").resize((src.width * scale, src.height * scale), Image.LANCZOS).convert("RGBA")

    dark_rgb = np.where((label == 0)[..., None], ON_DARK + (rgb - NAVY) * 0.25, rgb)
    return pack(rgb), pack(np.clip(dark_rgb, 0, 255))


def trim(im, pad_ratio):
    box = im.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
    im = im.crop(box)
    pad = round(max(im.size) * pad_ratio)
    out = Image.new("RGBA", (im.width + 2 * pad, im.height + 2 * pad), (0, 0, 0, 0))
    out.paste(im, (pad, pad))
    return out


def square(im, size, fill=0.9):
    """Centre `im` on a transparent size x size canvas, filling `fill` of it."""
    k = size * fill / max(im.size)
    im = im.convert("RGBa").resize((round(im.width * k), round(im.height * k)), Image.LANCZOS).convert("RGBA")
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    out.paste(im, ((size - im.width) // 2, (size - im.height) // 2))
    return out


def save(im, name):
    im.save(OUT / name, optimize=True)
    print(name, im.size)


# Horizontal logo (3.jpg): mark + wordmark.
h, h_dark = cutout(SRC / "oneplay-logo-horizontal-original.jpg", 2)
save(trim(h, 0.02), "oneplay-logo-horizontal.png")
save(trim(h_dark, 0.02), "oneplay-logo-horizontal-on-dark.png")

# Square logo (1.jpg): same lockup centred on a square canvas.
s, s_dark = cutout(SRC / "oneplay-logo-square-original.jpg", 2)
save(square(trim(s, 0), 2048, 0.9), "oneplay-logo-square.png")
save(square(trim(s_dark, 0), 2048, 0.9), "oneplay-logo-square-on-dark.png")

# Icon (2.jpg): mark only.
i, i_dark = cutout(SRC / "oneplay-icon-original.jpg", 4)
icon = trim(i, 0)
icon_dark = trim(i_dark, 0)
save(square(icon, 1024, 0.92), "oneplay-icon-1024.png")
save(square(icon_dark, 1024, 0.92), "oneplay-icon-on-dark-1024.png")
for n in (512, 256, 128, 64, 32, 16):
    save(square(icon, n, 0.92 if n > 32 else 1.0), f"oneplay-icon-{n}.png")
square(icon, 256, 0.92).save(OUT / "oneplay-icon.ico", sizes=[(16, 16), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
print("oneplay-icon.ico")
