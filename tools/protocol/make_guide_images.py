"""Draws the pictures of the display used in user_guide.html.

Run from the sketch folder:

    python tools/protocol/make_guide_images.py

Each picture is what the display shows for a command: the text is laid out
the way VASD.ino lays it out (same fonts from fonts/, same font choice and
centring, the clock in the top right corner, the speed and the line below
it), then drawn as LEDs. Layout values come from config.h, so the pictures
follow the firmware. Writes PNG files to tools/protocol/images/. Needs Pillow.
"""
import re
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
SKETCH = HERE.parent.parent
OUT = HERE / "images"

W, H = 128, 96          # LEDs across and down (4 x 3 panels of 32 x 32)
CLOCK_TIME = "10:30:45"  # the time shown in the pictures

# How each colour code looks in the pictures.
LED_COLORS = {
    1: (255, 45, 35),    # red
    2: (40, 235, 70),    # green
    3: (255, 205, 0),    # yellow
    4: (45, 105, 255),   # blue
    5: (235, 55, 235),   # magenta
    6: (0, 225, 240),    # cyan
    7: (250, 250, 250),  # white
}


# ---------------------------------------------------------------- firmware

def read_defines(path):
    """#define NAME value lines of config.h: ints and "strings"."""
    values = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.match(r"\s*#define\s+(\w+)\s+(.+)", line)
        if not m:
            continue
        value = re.sub(r"//.*", "", m.group(2)).strip()
        if value.startswith('"'):
            values[m.group(1)] = value.split('"')[1]
        else:
            try:
                values[m.group(1)] = int(eval(value, {}))  # e.g. (5 * 3600 + 30 * 60)
            except Exception:
                pass
    return values


CFG = read_defines(SKETCH / "config.h")
CLOCK_AREA_HEIGHT = CFG["CLOCK_AREA_HEIGHT"]
SPEED_AREA_HEIGHT = CFG["SPEED_AREA_HEIGHT"]
NUMBER_AREA_HEIGHT = SPEED_AREA_HEIGHT - CLOCK_AREA_HEIGHT


class Font:
    """A DMD standard font array (same layout DMD_Standard_Font reads)."""

    def __init__(self, data):
        self.d = data
        self.h = data[3]
        self.first = data[4]
        self.count = data[5]
        self.mono = data[0] == 0 and data[1] == 0
        self.bytes = (self.h + 7) // 8
        self.ics = 1  # interCharSpace

    def has(self, c):
        return self.first <= ord(c) < self.first + self.count

    def char_width(self, c):
        if not self.has(c):
            return 0
        return self.d[2] if self.mono else self.d[6 + ord(c) - self.first]

    def bitmap_index(self, c):
        ci = ord(c) - self.first
        if self.mono:
            return ci * self.bytes * self.char_width(c) + 6
        return sum(self.d[6:6 + ci]) * self.bytes + self.count + 6

    def pixel(self, index, w, col, row):  # glyphPixel()
        if row < 0 or row >= self.h:
            return False
        i, bit = row // 8, row % 8
        if self.bytes > 1 and row >= (self.bytes - 1) * 8:
            i, bit = self.bytes - 1, row - (self.h - 8)
        return bool(self.d[index + col + i * w] & (1 << bit))


def load_fonts():
    """FONT_TABLE of VASD.ino: font code -> Font."""
    arrays = {}
    for path in (SKETCH / "fonts").glob("*.h"):
        text = path.read_text(encoding="utf-8", errors="replace")
        for name, body in re.findall(r"uint8_t\s+(\w+)\[\]\s*PROGMEM\s*=\s*\{(.*?)\};", text, re.S):
            body = re.sub(r"//[^\n]*|/\*.*?\*/", "", body, flags=re.S)
            arrays[name] = [int(t, 0) for t in re.findall(r"0x[0-9a-fA-F]+|\d+", body)]
    sketch = (SKETCH / "VASD.ino").read_text(encoding="utf-8", errors="replace")
    fonts = {}
    for code, name in re.findall(r"DMD_Standard_Font\s+font(\d+)\((\w+)\)", sketch):
        fonts[int(code)] = Font(arrays[name])
    return fonts


FONTS = load_fonts()
FONT_COUNT = max(FONTS) + 1


def ink_rows(font, text):  # textInkRows()
    h, nbytes = font.h, font.bytes
    top, bottom = h, -1
    for c in text:
        if not font.has(c):
            continue
        w, index = font.char_width(c), font.bitmap_index(c)
        for j in range(w):
            for i in range(nbytes):
                data = font.d[index + j + i * w]
                offset = h - 8 if (i == nbytes - 1 and nbytes > 1) else i * 8
                for k in range(8):
                    row = offset + k
                    if data & (1 << k) and i * 8 <= row <= h:
                        top, bottom = min(top, row), max(bottom, row)
    if bottom < top:
        return 0, h - 1
    return top, bottom


def space_width(font):
    w = font.char_width("n")
    return w if w > 0 else font.h // 4


def char_cell(font, c, digit_width=0):  # bandCharWidth()
    if digit_width > 0 and c.isdigit():
        return digit_width
    return space_width(font) if c == " " else font.char_width(c)


def text_width(font, text, digit_width=0):  # textWidth() / bandTextWidth()
    widths = [char_cell(font, c, digit_width) for c in text]
    widths = [w for w in widths if w > 0]
    return sum(widths) + font.ics * (len(widths) - 1) if widths else 0


def fit_font_from(start, text, area_height):  # fitFontFrom()
    for code in range(start, 0, -1):
        font = FONTS[code]
        if text_width(font, text) > W:
            continue
        top, bottom = ink_rows(font, text)
        if bottom - top + 1 <= area_height:
            return font, top, bottom
    top, bottom = ink_rows(FONTS[1], text)
    return FONTS[1], top, bottom


class Panel:
    def __init__(self):
        self.px = [[None] * W for _ in range(H)]

    def set(self, x, y, color):
        if 0 <= x < W and 0 <= y < H:
            self.px[y][x] = color

    def text(self, font, x, y, text, color, top=0, bottom=H - 1, digit_width=0):
        """Lights the text's pixels between rows top and bottom."""
        col = x
        for n, c in enumerate(text):
            cell = char_cell(font, c, digit_width)
            if cell <= 0:
                continue
            if n:
                col += font.ics
            w = 0 if c == " " else font.char_width(c)
            index = font.bitmap_index(c) if w else 0
            pad = (cell - w) // 2
            for j in range(cell):
                g = j - pad
                if 0 <= g < w:
                    for row in range(max(top, y), min(bottom, y + font.h - 1) + 1):
                        if font.pixel(index, w, g, row - y):
                            self.set(col + j, row, color)
            col += cell

    def clock(self, time_text=CLOCK_TIME):  # setupClock() + drawClock()
        font, top, _ = fit_font_from(CFG["CLOCK_FONT"], "00:00:00", CLOCK_AREA_HEIGHT)
        digit = max(font.char_width(d) for d in "0123456789")
        x = W - text_width(font, "00:00:00", digit)
        self.text(font, x, -top, time_text, CFG["CLOCK_COLOR"], 0, CLOCK_AREA_HEIGHT - 1, digit)

    def speed(self, speed, color, plate="", limit=None):  # buildSpeedFrame() + drawSpeedFrame()
        limit = CFG["DEFAULT_MAX_SPEED_LIMIT"] if limit is None else limit
        over = speed > limit
        number = str(speed)
        if over:
            number_color = line_color = CFG["DEFAULT_OVER_SPEED_COLOR"]
        else:
            number_color, line_color = color, CFG["DEFAULT_UNDER_LINE_COLOR"]
        line = plate or (CFG["OVER_SPEED_TEXT"] if over else CFG["UNDER_SPEED_TEXT"])

        font, top, bottom = fit_font_from(FONT_COUNT - 1, number, NUMBER_AREA_HEIGHT)
        x = (W - text_width(font, number)) // 2
        y = CLOCK_AREA_HEIGHT + (NUMBER_AREA_HEIGHT - (bottom - top + 1)) // 2 - top
        self.text(font, x, y, number, number_color, CLOCK_AREA_HEIGHT, SPEED_AREA_HEIGHT - 1)

        font, top, bottom = fit_font_from(CFG["DEFAULT_SPEED_LINE_FONT"], line, H - SPEED_AREA_HEIGHT)
        x = (W - text_width(font, line)) // 2
        y = SPEED_AREA_HEIGHT + (H - SPEED_AREA_HEIGHT - (bottom - top + 1)) // 2 - top
        self.text(font, x, y, line, line_color, SPEED_AREA_HEIGHT, H - 1)

    def auto_text(self, text, color):  # drawPanelText() in auto mode
        area = H - CLOCK_AREA_HEIGHT
        font, top, bottom = fit_font_from(FONT_COUNT - 1, text, area)
        x = (W - text_width(font, text)) // 2
        y = CLOCK_AREA_HEIGHT + (area - (bottom - top + 1)) // 2 - top
        self.text(font, x, y, text, color)

    def placed_text(self, x, y, text, color, font_code):  # drawPanelText() at x, y
        self.text(FONTS[font_code], x, y, text, color)


def splash_panel():
    """The power-on logo from splash.h, as RGB."""
    text = (SKETCH / "splash.h").read_text()
    body = text[text.index("{") + 1:text.rindex("}")]
    values = [int(t, 16) for t in re.findall(r"0x[0-9A-Fa-f]+", body)]
    panel = Panel()
    for i, v in enumerate(values[:W * H]):
        r, g, b = (v >> 12) & 15, (v >> 7) & 15, (v >> 1) & 15
        panel.px[i // W][i % W] = (r * 17, g * 17, b * 17)
    return panel


# ---------------------------------------------------------------- drawing

SCALE = 6        # image pixels per LED
SUPER = 3        # drawn this many times larger, then scaled down (smooth dots)
FRAME = 22       # casing around the LEDs, in image pixels


def rgb(color):
    return LED_COLORS[color] if isinstance(color, int) else color


def render(panel, path, glow=True):
    s = SCALE * SUPER
    size = (W * s, H * s)
    dots = Image.new("RGB", size, (12, 12, 14))
    lit = Image.new("RGB", size, (0, 0, 0))
    dd, ld = ImageDraw.Draw(dots), ImageDraw.Draw(lit)
    r = s * 0.37
    for y in range(H):
        for x in range(W):
            cx, cy = (x + 0.5) * s, (y + 0.5) * s
            color = panel.px[y][x]
            box = (cx - r, cy - r, cx + r, cy + r)
            if color is None:
                dd.ellipse(box, fill=(36, 36, 40))
            else:
                dd.ellipse(box, fill=rgb(color))
                ld.ellipse((cx - s * 0.6, cy - s * 0.6, cx + s * 0.6, cy + s * 0.6), fill=rgb(color))
    # The joins between the 32 x 32 panels.
    for k in range(1, W // 32):
        dd.line((k * 32 * s, 0, k * 32 * s, size[1]), fill=(4, 4, 5), width=SUPER * 2)
    for k in range(1, H // 32):
        dd.line((0, k * 32 * s, size[0], k * 32 * s), fill=(4, 4, 5), width=SUPER * 2)
    if glow:
        halo = lit.filter(ImageFilter.GaussianBlur(s * 0.9)).point(lambda v: int(v * 0.45))
        dots = ImageChops.add(dots, halo)
    leds = dots.resize((W * SCALE, H * SCALE), Image.LANCZOS)

    out = Image.new("RGBA", (W * SCALE + 2 * FRAME, H * SCALE + 2 * FRAME), (0, 0, 0, 0))
    od = ImageDraw.Draw(out)
    od.rounded_rectangle((0, 0, out.width - 1, out.height - 1), radius=14, fill=(58, 60, 64))
    od.rounded_rectangle((5, 5, out.width - 6, out.height - 6), radius=10, fill=(28, 29, 32))
    out.paste(leds, (FRAME, FRAME))
    out.save(path, optimize=True)
    return out


def led_xy(x, y):
    """Image position of LED x, y in a render() picture."""
    return FRAME + (x + 0.5) * SCALE, FRAME + (y + 0.5) * SCALE


def label_font(size, bold=True):
    for name in (("calibrib.ttf", "segoeuib.ttf", "arialbd.ttf") if bold else
                 ("calibri.ttf", "segoeui.ttf", "arial.ttf")):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def annotate(display, path, labels):
    """The display with labels on its right, each with a line to a LED."""
    gap, width = 60, 430
    out = Image.new("RGBA", (display.width + gap + width, display.height), (255, 255, 255, 0))
    out.paste(display, (0, 0), display)
    d = ImageDraw.Draw(out)
    big, small = label_font(34), label_font(25, bold=False)
    for (lx, ly), y, title, note in labels:
        px, py = led_xy(lx, ly)
        tx = display.width + gap
        d.line((px, py, tx - 14, y), fill=(31, 78, 154), width=4)
        d.ellipse((px - 8, py - 8, px + 8, py + 8), fill=(255, 255, 255), outline=(31, 78, 154), width=4)
        d.text((tx, y - 22), title, font=big, fill=(29, 29, 27))
        d.text((tx, y + 16), note, font=small, fill=(90, 90, 90))
    out.save(path, optimize=True)


def colour_chart(path):
    """Colour codes 1-7, each digit in its own colour."""
    panel = Panel()
    cell = W // 7
    for code in range(34, 0, -1):
        font = FONTS[code]
        if max(font.char_width(d) for d in "1234567") <= cell - 2:
            break
    top, bottom = ink_rows(font, "1234567")
    y = (H - (bottom - top + 1)) // 2 - top
    x0 = (W - 7 * cell) // 2
    for i, d in enumerate("1234567"):
        w = font.char_width(d)
        panel.text(font, x0 + i * cell + (cell - w) // 2, y, d, i + 1)
    render(panel, path)


def main():
    OUT.mkdir(exist_ok=True)

    render(splash_panel(), OUT / "power_on_logo.png", glow=False)

    p = Panel(); p.clock(); render(p, OUT / "clock_only.png")
    p = Panel(); p.clock("00:00:12"); render(p, OUT / "clock_counting.png")

    p = Panel(); p.clock(); p.speed(85, 2); render(p, OUT / "speed_85.png")
    p = Panel(); p.clock(); p.speed(85, 2, "MH12AB1234")
    parts = render(p, OUT / "speed_85_plate.png")
    p = Panel(); p.clock(); p.speed(120, 2, "MH12AB1234"); render(p, OUT / "speed_120_plate.png")
    p = Panel(); p.clock(); p.speed(120, 2); render(p, OUT / "speed_120.png")
    p = Panel(); p.clock(); p.speed(85, 2, limit=80); render(p, OUT / "speed_85_limit_80.png")

    p = Panel(); p.clock(); p.auto_text("SLOW DOWN", 3); render(p, OUT / "text_slow_down.png")
    p = Panel(); p.clock(); p.placed_text(10, 40, "HELLO", 2, 5); render(p, OUT / "text_hello.png")

    colour_chart(OUT / "colours.png")

    annotate(parts, OUT / "display_parts.png", [
        ((112, 7), 70, "Clock", "The time, always shown"),
        ((96, 46), 300, "Vehicle speed", "Green within the limit, red above it"),
        ((112, 88), 560, "Number plate", "Or UNDERSPEED / OVERSPEED"),
    ])

    for f in sorted(OUT.glob("*.png")):
        print(f.relative_to(SKETCH))


if __name__ == "__main__":
    main()
