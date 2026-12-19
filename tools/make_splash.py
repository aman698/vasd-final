"""Makes splash.h, the logo the panel shows at power-on, from artistic.jpeg.

Run it from the sketch folder after changing the logo:

    python tools/make_splash.py [preview.png]

It writes splash.h and, if a path is given, a preview of how the panel will
look (enlarged, one dot per LED).

How the logo is fitted to the 128 x 96 panel:
  * The bird and "Artistic Infratech" are scaled down to fill the panel
    above the tagline, on a white background like the original.
  * The tagline would be about 4 rows tall at that scale, too small to read
    once scaled, so it is drawn again in a 3 x 5 pixel font, pixel-sharp.
  * Colours: the panel's LEDs give out light in proportion to the value
    drawn, while the JPEG's values are gamma-encoded for a monitor. Drawn as
    they are, the logo's light green and brown come out washed out, almost
    white. They are converted to linear light, which makes them as deep on
    the panel as they look on a screen. The panel keeps 4 bits per colour.
"""
import sys

import numpy as np
from PIL import Image

SOURCE = "artistic.jpeg"
OUTPUT = "splash.h"

WIDTH, HEIGHT = 128, 96
LOGO_ROWS = 89          # rows 0-88: the bird and "Artistic Infratech"
TAGLINE_TOP = 90        # rows 90-94: the tagline
TAGLINE = "CONNECTING INNOVATION WORLDWIDE"
LEVELS = 15             # 4 bits per colour

# 3 x 5 pixel font for the tagline ('#' = lit). I is one column wide, N and W
# wider, so that the tagline fits in 128 columns and stays readable.
GLYPHS = {
    "A": ["010", "101", "111", "101", "101"],
    "C": ["011", "100", "100", "100", "011"],
    "D": ["110", "101", "101", "101", "110"],
    "E": ["111", "100", "110", "100", "111"],
    "G": ["011", "100", "101", "101", "011"],
    "I": ["1", "1", "1", "1", "1"],
    "L": ["100", "100", "100", "100", "111"],
    "N": ["1001", "1101", "1011", "1001", "1001"],
    "O": ["010", "101", "101", "101", "010"],
    "R": ["110", "101", "110", "101", "101"],
    "T": ["111", "010", "010", "010", "010"],
    "V": ["101", "101", "101", "101", "010"],
    "W": ["10001", "10001", "10101", "10101", "01010"],
}
LETTER_GAP = 1
WORD_GAP = 3


def srgb_to_linear(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def linear_to_srgb(c):
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1 / 2.4) - 0.055)


def content_bands(img):
    """Row ranges of the source that hold any of the logo (not white)."""
    rows = (img.min(axis=2) < 0.8).any(axis=1)
    bands, start = [], None
    for y, inked in enumerate(list(rows) + [False]):
        if inked and start is None:
            start = y
        if not inked and start is not None:
            bands.append((start, y - 1))
            start = None
    return bands


def resize(img, size):
    """Area-averaged resize of a float RGB image, channel by channel."""
    channels = [
        np.asarray(Image.fromarray(img[:, :, c].astype(np.float32), "F").resize(size, Image.BOX))
        for c in range(3)
    ]
    return np.stack(channels, axis=2)


def tagline_width(text):
    width = 0
    for i, ch in enumerate(text):
        if ch == " ":
            width += WORD_GAP
            continue
        width += len(GLYPHS[ch][0])
        if i + 1 < len(text) and text[i + 1] != " ":
            width += LETTER_GAP
    return width


def draw_tagline(canvas, text, top, colour):
    x = (WIDTH - tagline_width(text)) // 2
    for i, ch in enumerate(text):
        if ch == " ":
            x += WORD_GAP
            continue
        glyph = GLYPHS[ch]
        for row, bits in enumerate(glyph):
            for col, bit in enumerate(bits):
                if bit == "1":
                    canvas[top + row, x + col] = colour
        x += len(glyph[0])
        if i + 1 < len(text) and text[i + 1] != " ":
            x += LETTER_GAP


def main():
    src = np.asarray(Image.open(SOURCE).convert("RGB"), dtype=np.float64) / 255
    bands = content_bands(src)
    # The last band is the tagline; everything above it is the bird and name.
    logo_top, logo_bottom = bands[0][0], bands[-2][1]
    logo_rows = src[logo_top:logo_bottom + 1]
    cols = np.nonzero((logo_rows.min(axis=2) < 0.8).any(axis=0))[0]
    logo = srgb_to_linear(logo_rows[:, cols[0]:cols[-1] + 1])

    # The tagline's colour: the logo's green (the bird's most common colour).
    tagline_rows = src[bands[-1][0]:bands[-1][1] + 1].reshape(-1, 3)
    inked = tagline_rows[tagline_rows.max(axis=1) - tagline_rows.min(axis=1) > 0.15]
    green = srgb_to_linear(np.median(inked, axis=0))

    scale = min(WIDTH / logo.shape[1], LOGO_ROWS / logo.shape[0])
    size = (round(logo.shape[1] * scale), round(logo.shape[0] * scale))
    small = resize(logo, size)

    canvas = np.ones((HEIGHT, WIDTH, 3))
    x0 = (WIDTH - size[0]) // 2
    y0 = (LOGO_ROWS - size[1]) // 2
    canvas[y0:y0 + size[1], x0:x0 + size[0]] = small
    # The tagline's thin strokes need a deeper green than the bird's areas.
    draw_tagline(canvas, TAGLINE, TAGLINE_TOP, green * 0.6)

    levels = np.rint(np.clip(canvas, 0, 1) * LEVELS).astype(int)
    # RGB565 laid out so that the panel library's extractColors() gets back
    # exactly these 4 bits per colour (it keeps the top 4 bits of each).
    rgb565 = (levels[:, :, 0] << 12) | (levels[:, :, 1] << 7) | (levels[:, :, 2] << 1)

    with open(OUTPUT, "w", newline="\n") as f:
        f.write("// Generated by tools/make_splash.py from artistic.jpeg - do not edit by hand.\n")
        f.write("// The logo shown at power-on: SPLASH_HEIGHT rows of SPLASH_WIDTH pixels,\n")
        f.write("// RGB565 as the panel's drawPixel() takes it (4 bits per colour are used).\n")
        f.write("#pragma once\n#include <inttypes.h>\n#include <avr/pgmspace.h>\n\n")
        f.write(f"#define SPLASH_WIDTH  {WIDTH}\n#define SPLASH_HEIGHT {HEIGHT}\n\n")
        f.write("static const uint16_t SPLASH_IMAGE[SPLASH_WIDTH * SPLASH_HEIGHT] PROGMEM = {\n")
        for row in rgb565:
            f.write("  " + ",".join(f"0x{v:04X}" for v in row) + ",\n")
        f.write("};\n")

    lit = levels.sum(axis=2).mean() / (3 * LEVELS)
    print(f"{OUTPUT}: logo {size[0]}x{size[1]} at ({x0},{y0}), tagline {tagline_width(TAGLINE)} px wide;"
          f" LEDs on average at {lit:.0%} of full white")

    if len(sys.argv) > 1:
        dot = 6
        shown = linear_to_srgb(levels / LEVELS)
        big = np.zeros((HEIGHT * dot, WIDTH * dot, 3))
        for y in range(HEIGHT):
            for x in range(WIDTH):
                big[y * dot:y * dot + dot - 1, x * dot:x * dot + dot - 1] = shown[y, x]
        Image.fromarray((big * 255).astype(np.uint8)).save(sys.argv[1])
        print("preview:", sys.argv[1])


if __name__ == "__main__":
    main()
