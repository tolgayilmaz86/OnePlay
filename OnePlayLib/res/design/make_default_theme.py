"""Draws the atlas image for res/ui/default.theme.yaml.

The look is flat and dark: gray surfaces, thin gray borders and green for
focus, press and selection.

Colours are painted into the pixels, so every `color` in default.theme.yaml stays
white. A theme colour multiplies the atlas, so it can only darken, and one
skin can need two colours (gray fill, green edge).

Run:    python make_default_theme.py
Output: ../ui/default-theme.png, and the region of every cell on stdout.
        Copy changed regions into default.theme.yaml by hand.
"""

from pathlib import Path

from PIL import Image, ImageDraw

OUTPUT_PATH = Path(__file__).resolve().parent.parent / "ui" / "default-theme.png"
ATLAS_SIZE = 256
SCALE = 4  # cells are drawn at 4x and box-filtered down, which smooths curves
GUTTER = 4  # empty pixels around each cell, so mipmaps do not bleed

# The theme's colours.
PRIMARY = (0x43, 0xBE, 0x64, 255)
PRIMARY_400 = (0x5F, 0xC8, 0x7B, 255)
PRIMARY_700 = (0x34, 0xAF, 0x52, 255)
PRIMARY_LIGHT = (0x86, 0xE0, 0x9D, 255)
PRIMARY_HALO = (0x43, 0xBE, 0x64, 51)  # primary at 20 %
GRAY_DARKEST = (0x12, 0x12, 0x12, 255)
GRAY_DARK = (0x1C, 0x1C, 0x1C, 255)
GRAY = (0x44, 0x44, 0x44, 255)
GRAY_HALF = (0x44, 0x44, 0x44, 128)
GRAY_LIGHT = (0x57, 0x57, 0x57, 255)
GRAY_LIGHTEST = (0x99, 0x99, 0x99, 255)
LABEL_GRAY = (0xBF, 0xBF, 0xBF, 255)
SCROLLBAR_HOVER = (0x6A, 0x6A, 0x6A, 255)
WHITE = (255, 255, 255, 255)


# ---------------------------------------------------------------------------
# Drawing helpers. Coordinates and sizes are in final atlas pixels; the
# helpers scale them to the 4x canvas.
# ---------------------------------------------------------------------------

def scaled(values):
    return [round(v * SCALE) for v in values]


def box(draw, x, y, w, h, radius, fill, corners=None):
    """Filled rounded rectangle whose outer edge is (x, y, w, h)."""
    if w <= 0 or h <= 0:
        return
    x0, y0, x1, y1 = scaled((x, y, x + w, y + h))
    draw.rounded_rectangle((x0, y0, x1 - 1, y1 - 1), radius=max(0, radius) * SCALE,
                           fill=fill, corners=corners)


def framed_box(draw, w, h, radius, edge_width, edge, fill, corners=None):
    """Rounded rectangle with an edge of `edge_width` pixels around a fill."""
    box(draw, 0, 0, w, h, radius, edge, corners)
    box(draw, edge_width, edge_width, w - 2 * edge_width, h - 2 * edge_width,
        radius - edge_width, fill, corners)


def outline_box(draw, x, y, w, h, radius, edge_width, edge):
    """Rounded rectangle outline with a transparent inside."""
    x0, y0, x1, y1 = scaled((x, y, x + w, y + h))
    draw.rounded_rectangle((x0, y0, x1 - 1, y1 - 1), radius=radius * SCALE,
                           outline=edge, width=edge_width * SCALE)


def circle(draw, cx, cy, diameter, fill):
    r = diameter / 2
    x0, y0, x1, y1 = scaled((cx - r, cy - r, cx + r, cy + r))
    draw.ellipse((x0, y0, x1 - 1, y1 - 1), fill=fill)


def ring(draw, cx, cy, diameter, edge_width, edge):
    r = diameter / 2
    x0, y0, x1, y1 = scaled((cx - r, cy - r, cx + r, cy + r))
    draw.ellipse((x0, y0, x1 - 1, y1 - 1), outline=edge, width=edge_width * SCALE)


# ---------------------------------------------------------------------------
# Cells. Each function draws one atlas cell of the given size.
# ---------------------------------------------------------------------------

PANEL_CELL = 32  # 9-slice border 8-10 on every side
BUTTON_CELL = 24  # 9-slice border 6 on every side
TOGGLE_CELL = 34  # CheckBox / RadioButton, scaled to the control height
TOGGLE_BOX = 24
MARKER_CELL = 27  # keeps the slider track height of the old atlas
SLIDER_STRIP = (80, 17)  # minCap 8 | track 64 | maxCap 8
SCROLLBAR_WIDTH = 10
SCROLLBAR_CAP = 6
CARET = (3, 22)


def form(draw, w, h):
    framed_box(draw, w, h, 6, 1, GRAY_LIGHT, GRAY_DARK)


def panel(draw, w, h):
    box(draw, 0, 0, w, h, 6, GRAY_HALF)


def text_box(underline, underline_width):
    top_corners = (True, True, False, False)

    def draw_cell(draw, w, h):
        box(draw, 0, 0, w, h, 4, GRAY_DARKEST, top_corners)
        box(draw, 0, h - underline_width, w, underline_width, 0, underline)
    return draw_cell


def button(fill, edge, edge_width, radius=4):
    def draw_cell(draw, w, h):
        framed_box(draw, w, h, radius, edge_width, edge, fill)
    return draw_cell


def check_box(edge=None, fill=None):
    offset = (TOGGLE_CELL - TOGGLE_BOX) / 2

    def draw_cell(draw, w, h):
        if fill is None:
            outline_box(draw, offset, offset, TOGGLE_BOX, TOGGLE_BOX, 4, 2, edge)
            return
        box(draw, offset, offset, TOGGLE_BOX, TOGGLE_BOX, 4, fill)
        tick = scaled((offset + 5.5, offset + 12.5, offset + 10, offset + 17,
                       offset + 18.5, offset + 7.5))
        draw.line(tick, fill=GRAY_DARKEST, width=3 * SCALE, joint="curve")
    return draw_cell


def radio_button(edge, dot=None):
    center = TOGGLE_CELL / 2

    def draw_cell(draw, w, h):
        ring(draw, center, center, TOGGLE_BOX, 2, edge)
        if dot is not None:
            circle(draw, center, center, 12, dot)
    return draw_cell


def slider_strip(draw, w, h):
    box(draw, 2, (h - 4) / 2, w - 4, 4, 2, GRAY_LIGHT)


def slider_marker(fill, halo=None):
    center = MARKER_CELL / 2

    def draw_cell(draw, w, h):
        if halo is not None:
            circle(draw, center, center, MARKER_CELL, halo)
        circle(draw, center, center, 18, fill)
    return draw_cell


def scrollbar(fill):
    def draw_cell(draw, w, h):
        box(draw, 0, 0, w, h, SCROLLBAR_WIDTH / 2, fill)
    return draw_cell


def solid(fill):
    def draw_cell(draw, w, h):
        box(draw, 0, 0, w, h, 0, fill)
    return draw_cell


# Each row is packed left to right. (name, width, height, draw function)
SCROLLBAR_LENGTH = 2 * SCROLLBAR_CAP + 2
ROWS = [
    [
        ("form", PANEL_CELL, PANEL_CELL, form),
        ("panel", PANEL_CELL, PANEL_CELL, panel),
        ("textBox", PANEL_CELL, PANEL_CELL, text_box(GRAY_LIGHTEST, 1)),
        ("textBoxHover", PANEL_CELL, PANEL_CELL, text_box(LABEL_GRAY, 1)),
        ("textBoxFocus", PANEL_CELL, PANEL_CELL, text_box(PRIMARY, 2)),
        ("white", 8, 8, solid(WHITE)),
    ],
    [
        ("button", BUTTON_CELL, BUTTON_CELL, button(GRAY, GRAY_LIGHT, 1)),
        ("buttonHover", BUTTON_CELL, BUTTON_CELL, button(GRAY_LIGHT, GRAY_LIGHT, 1)),
        ("buttonFocus", BUTTON_CELL, BUTTON_CELL, button(GRAY, PRIMARY, 2)),
        ("buttonActive", BUTTON_CELL, BUTTON_CELL, button(PRIMARY, PRIMARY, 1)),
        ("buttonPrimary", BUTTON_CELL, BUTTON_CELL, button(PRIMARY, PRIMARY, 1)),
        ("buttonPrimaryHover", BUTTON_CELL, BUTTON_CELL, button(PRIMARY_400, PRIMARY_400, 1)),
        ("buttonPrimaryFocus", BUTTON_CELL, BUTTON_CELL, button(PRIMARY, PRIMARY_LIGHT, 2)),
        ("buttonPrimaryActive", BUTTON_CELL, BUTTON_CELL, button(PRIMARY_700, PRIMARY_700, 1)),
    ],
    [
        ("unchecked", TOGGLE_CELL, TOGGLE_CELL, check_box(edge=GRAY_LIGHTEST)),
        ("uncheckedHover", TOGGLE_CELL, TOGGLE_CELL, check_box(edge=WHITE)),
        ("checked", TOGGLE_CELL, TOGGLE_CELL, check_box(fill=PRIMARY)),
        ("checkedHover", TOGGLE_CELL, TOGGLE_CELL, check_box(fill=PRIMARY_400)),
    ],
    [
        ("unselected", TOGGLE_CELL, TOGGLE_CELL, radio_button(GRAY_LIGHTEST)),
        ("unselectedHover", TOGGLE_CELL, TOGGLE_CELL, radio_button(WHITE)),
        ("selected", TOGGLE_CELL, TOGGLE_CELL, radio_button(PRIMARY, PRIMARY)),
    ],
    [
        ("sliderStrip", *SLIDER_STRIP, slider_strip),
        ("marker", MARKER_CELL, MARKER_CELL, slider_marker(PRIMARY)),
        ("markerHover", MARKER_CELL, MARKER_CELL, slider_marker(PRIMARY_400)),
        ("markerActive", MARKER_CELL, MARKER_CELL, slider_marker(PRIMARY, PRIMARY_HALO)),
        ("textCaret", *CARET, solid(PRIMARY)),
        ("verticalScrollBar", SCROLLBAR_WIDTH, SCROLLBAR_LENGTH, scrollbar(GRAY)),
        ("verticalScrollBarHover", SCROLLBAR_WIDTH, SCROLLBAR_LENGTH, scrollbar(SCROLLBAR_HOVER)),
        ("horizontalScrollBar", SCROLLBAR_LENGTH, SCROLLBAR_WIDTH, scrollbar(GRAY)),
        ("horizontalScrollBarHover", SCROLLBAR_LENGTH, SCROLLBAR_WIDTH, scrollbar(SCROLLBAR_HOVER)),
    ],
]


def draw_cell(draw_function, w, h):
    canvas = Image.new("RGBA", (w * SCALE, h * SCALE), (0, 0, 0, 0))
    draw_function(ImageDraw.Draw(canvas), w, h)
    return canvas.resize((w, h), Image.Resampling.BOX)


def pack(rows):
    """Places every cell and returns {name: (x, y, w, h)}."""
    regions = {}
    y = GUTTER
    for row in rows:
        x = GUTTER
        for name, w, h, _ in row:
            regions[name] = (x, y, w, h)
            x += w + GUTTER
        if x > ATLAS_SIZE:
            raise ValueError(f"row starting with '{row[0][0]}' is wider than the atlas")
        y += max(h for _, _, h, _ in row) + GUTTER
    if y > ATLAS_SIZE:
        raise ValueError("rows are taller than the atlas")
    return regions


def sub_regions(regions):
    """Splits the slider strip and scrollbar pills into the ids controls look up."""
    out = {}
    x, y, w, h = regions["sliderStrip"]
    cap = 8
    out["minCap"] = (x, y, cap, h)
    out["track"] = (x + cap, y, w - 2 * cap, h)
    out["maxCap"] = (x + w - cap, y, cap, h)

    for suffix in ("", "Hover"):
        x, y, w, h = regions["verticalScrollBar" + suffix]
        out["scrollBarTopCap" + suffix] = (x, y, w, SCROLLBAR_CAP)
        out["verticalScrollBar" + suffix] = (x, y + SCROLLBAR_CAP, w, h - 2 * SCROLLBAR_CAP)
        out["scrollBarBottomCap" + suffix] = (x, y + h - SCROLLBAR_CAP, w, SCROLLBAR_CAP)

        x, y, w, h = regions["horizontalScrollBar" + suffix]
        out["scrollBarLeftCap" + suffix] = (x, y, SCROLLBAR_CAP, h)
        out["horizontalScrollBar" + suffix] = (x + SCROLLBAR_CAP, y, w - 2 * SCROLLBAR_CAP, h)
        out["scrollBarRightCap" + suffix] = (x + w - SCROLLBAR_CAP, y, SCROLLBAR_CAP, h)
    return out


def main():
    regions = pack(ROWS)
    atlas = Image.new("RGBA", (ATLAS_SIZE, ATLAS_SIZE), (0, 0, 0, 0))
    for row in ROWS:
        for name, w, h, draw_function in row:
            x, y, _, _ = regions[name]
            atlas.paste(draw_cell(draw_function, w, h), (x, y))
    atlas.save(OUTPUT_PATH)

    printed = {k: v for k, v in regions.items() if k != "sliderStrip"}
    printed.update(sub_regions(regions))
    for name, (x, y, w, h) in printed.items():
        print(f"{name:28} region = {x}, {y}, {w}, {h}")
    print(f"wrote {OUTPUT_PATH}")


if __name__ == "__main__":
    main()
