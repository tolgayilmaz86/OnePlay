"""Converts a .ttf font into a .gpb font bundle that OnePlay can load.

OnePlay has no font rasterizer. It draws text from an image of every letter
that is made ahead of time, and the .gpb bundle holds that image with the
width of each letter. gameplay3d made these files with gameplay-encoder; this
script replaces it for fonts. Pillow reads the .ttf through FreeType.

Convert:  python make_font.py fonts/Roboto-Regular.ttf ../ui/roboto.gpb
          [--id roboto] [--family Roboto] [--sizes 8,10,12]
Inspect:  python make_font.py --dump ../ui/arial.gpb <folder>
          prints the sizes and some glyphs, and saves each size's image as PNG.

The layout follows what Font::createFromBundle (ui/oneplay/ui/Font.cpp) reads,
and what gameplay-encoder wrote for arial.gpb:
- glyphs are ASCII 32-126 in order, because the engine finds one by `code - 32`;
- every glyph cell is exactly one line (`size` px) tall, with the baseline at
  the same height, because the engine draws each glyph `size` px tall;
- a glyph cell is as wide as the ink, and `bearingX` places it on the pen.
"""

import argparse
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

GPB_SIGNATURE = b"\xabGPB\xbb\r\n\x1a\n"
GPB_VERSION = (1, 5)  # 1.5 stores bearingX and advance per glyph
TYPE_FONT = 128
STYLE_PLAIN = 0
FORMAT_BITMAP = 0

FIRST_CODE = 32
LAST_CODE = 126
DEFAULT_SIZES = (8, 10, 12, 14, 16, 18, 22, 26, 28, 32, 34, 36, 38, 40)  # as arial.gpb
GLYPH_GAP = 4  # empty pixels between glyphs and rows, so mipmaps do not bleed
TEXTURE_SIDES = (64, 128, 256, 512, 1024, 2048)


# ---------------------------------------------------------------------------
# Rasterizing
# ---------------------------------------------------------------------------

def font_for_line_height(ttf_path, line_height):
    """Returns the largest FreeType size whose ascent + descent fits `line_height`."""
    pixel_size = line_height
    while pixel_size > 1:
        font = ImageFont.truetype(str(ttf_path), pixel_size)
        ascent, descent = font.getmetrics()
        if ascent + descent <= line_height:
            return font, ascent
        pixel_size -= 1
    raise ValueError(f"no pixel size fits a line height of {line_height}")


def render_glyphs(ttf_path, size):
    """Returns (code, image, bearing_x, advance) for every glyph at this size."""
    font, ascent = font_for_line_height(ttf_path, size)
    glyphs = []
    for code in range(FIRST_CODE, LAST_CODE + 1):
        char = chr(code)
        left, _, right, _ = font.getbbox(char, anchor="ls")
        width = max(0, right - left)
        cell = Image.new("L", (width, size), 0)
        if width > 0:
            ImageDraw.Draw(cell).text((-left, ascent), char, font=font, fill=255, anchor="ls")
        glyphs.append((code, cell, left, round(font.getlength(char))))
    return glyphs


def place_rows(glyphs, texture_width, size):
    """Places glyphs left to right in rows. Returns positions and used height."""
    positions = []
    x = y = 0
    for _, cell, _, _ in glyphs:
        if x + cell.width > texture_width:
            x = 0
            y += size + GLYPH_GAP
        positions.append((x, y))
        x += cell.width + GLYPH_GAP
    return positions, y + size


def pack(glyphs, size):
    """Chooses the smallest power-of-two texture that holds every glyph.

    Between two textures of the same area, the squarer one wins.
    """
    best = None
    for width in TEXTURE_SIDES:
        positions, used_height = place_rows(glyphs, width, size)
        height = next((h for h in TEXTURE_SIDES if h >= used_height), None)
        if height is None:
            continue
        cost = (width * height, max(width, height))
        if best is None or cost < best[0]:
            best = (cost, width, height, positions)
    if best is None:
        raise ValueError(f"size {size} does not fit a {TEXTURE_SIDES[-1]} px texture")
    return best[1:]


# ---------------------------------------------------------------------------
# Writing
# ---------------------------------------------------------------------------

def uint(value):
    return struct.pack("<I", value)


def string(text):
    data = text.encode("utf-8")
    return uint(len(data)) + data


def encode_size(ttf_path, size):
    glyphs = render_glyphs(ttf_path, size)
    width, height, positions = pack(glyphs, size)
    texture = Image.new("L", (width, height), 0)

    data = uint(size) + string("") + uint(len(glyphs))
    for (code, cell, bearing_x, advance), (x, y) in zip(glyphs, positions):
        texture.paste(cell, (x, y))
        uvs = (x / width, y / height, (x + cell.width) / width, (y + size) / height)
        data += struct.pack("<IIiI4f", code, cell.width, bearing_x, advance, *uvs)

    pixels = texture.tobytes()
    data += uint(width) + uint(height) + uint(len(pixels)) + pixels + uint(FORMAT_BITMAP)
    return data


def write_gpb(ttf_path, out_path, font_id, family, sizes):
    body = string(family) + uint(STYLE_PLAIN) + uint(len(sizes))
    for size in sizes:
        body += encode_size(ttf_path, size)

    header = GPB_SIGNATURE + bytes(GPB_VERSION) + uint(1)
    reference = string(font_id) + uint(TYPE_FONT)
    font_offset = len(header) + len(reference) + 4
    out_path.write_bytes(header + reference + uint(font_offset) + body)


# ---------------------------------------------------------------------------
# Dumping
# ---------------------------------------------------------------------------

class Reader:
    def __init__(self, data):
        self.data = data
        self.at = 0

    def take(self, count):
        chunk = self.data[self.at:self.at + count]
        self.at += count
        return chunk

    def uint(self):
        return struct.unpack("<I", self.take(4))[0]

    def string(self):
        return self.take(self.uint()).decode("utf-8")


def dump_gpb(gpb_path, out_folder):
    reader = Reader(gpb_path.read_bytes())
    if reader.take(9) != GPB_SIGNATURE:
        raise ValueError(f"{gpb_path} is not a .gpb bundle")
    major, minor = reader.take(2)
    print(f"version {major}.{minor}")

    references = [(reader.string(), reader.uint(), reader.uint()) for _ in range(reader.uint())]
    out_folder.mkdir(parents=True, exist_ok=True)
    for font_id, object_type, offset in references:
        if object_type != TYPE_FONT:
            continue
        reader.at = offset
        family = reader.string()
        style = reader.uint()
        size_count = reader.uint()
        print(f"font '{font_id}': family {family}, style {style}, {size_count} sizes")
        for _ in range(size_count):
            size = reader.uint()
            reader.string()  # charset, unused
            glyphs = []
            for _ in range(reader.uint()):
                glyphs.append(struct.unpack("<IIiI4f", reader.take(32)))
            width, height, byte_count = reader.uint(), reader.uint(), reader.uint()
            pixels = reader.take(byte_count)
            texture_format = reader.uint()
            print(f"  size {size:3}: {len(glyphs)} glyphs, {width}x{height}, format {texture_format}")
            for code, glyph_width, bearing_x, advance, *uvs in glyphs:
                if chr(code) in "AHagp":
                    cell = [round(uvs[0] * width), round(uvs[1] * height),
                            round(uvs[2] * width), round(uvs[3] * height)]
                    print(f"      '{chr(code)}' width {glyph_width:3} bearingX {bearing_x:3} "
                          f"advance {advance:3} cell {cell}")
            image = Image.frombytes("L", (width, height), pixels)
            image.save(out_folder / f"{gpb_path.stem}-{size}.png")


# ---------------------------------------------------------------------------

def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--dump", action="store_true", help="inspect an existing .gpb")
    parser.add_argument("source", type=Path, help=".ttf to convert, or .gpb with --dump")
    parser.add_argument("target", type=Path, help=".gpb to write, or folder with --dump")
    parser.add_argument("--id", help="object id in the bundle (default: target file name)")
    parser.add_argument("--family", help="family name (default: the font's own name)")
    parser.add_argument("--sizes", help="comma-separated line heights in px")
    args = parser.parse_args()

    if args.dump:
        dump_gpb(args.source, args.target)
        return

    sizes = [int(s) for s in args.sizes.split(",")] if args.sizes else list(DEFAULT_SIZES)
    family = args.family or ImageFont.truetype(str(args.source), 16).getname()[0]
    font_id = args.id or args.target.stem
    write_gpb(args.source, args.target, font_id, family, sizes)
    print(f"wrote {args.target} ({font_id}, {family}, sizes {sizes})")


if __name__ == "__main__":
    main()
