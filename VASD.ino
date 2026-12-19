#include <SPI.h>
#include <EEPROM.h>
#include <Ethernet.h>
#include "config.h"
#include "splash.h"
#include "DMD_RGB.h"

#include "fonts/FONT8.h"
#include "fonts/FONT10.h"
#include "fonts/FONT12.h"
#include "fonts/FONT14.h"
#include "fonts/FONT16.h"
#include "fonts/FONT18.h"
#include "fonts/FONT20.h"
#include "fonts/FONT22.h"
#include "fonts/FONT24.h"
#include "fonts/FONT26.h"
#include "fonts/FONT28.h"
#include "fonts/FONT30.h"
#include "fonts/FONT32.h"
#include "fonts/FONT34.h"
#include "fonts/FONT36.h"
#include "fonts/FONT38.h"
#include "fonts/FONT40.h"
#include "fonts/FONT42.h"
#include "fonts/FONT44.h"
#include "fonts/FONT46.h"
#include "fonts/FONT48.h"
#include "fonts/FONT50.h"
#include "fonts/FONT52.h"
#include "fonts/FONT54.h"
#include "fonts/FONT56.h"
#include "fonts/FONT58.h"
#include "fonts/FONT60.h"
#include "fonts/FONT62.h"
#include "fonts/FONT64.h"
#include "fonts/FONT66.h"
#include "fonts/FONT68.h"
#include "fonts/FONT70.h"
#include "fonts/FONT95.h"
#include "fonts/Microsoft_Sans_Serif84_033_126.h"

EthernetClient client;
EthernetServer server = EthernetServer(SERVER_PORT);

DMD_RGB <PANELTYPE, PANELCOLORMODE> PANEL(
  addressMuxList,
  PIN_nOE,
  PIN_SCLK,
  RGBPinsList,
  DISPLAYS_ACROSS,
  DISPLAYS_DOWN,
  ENABLE_DUAL_BUFFER);

DMD_Standard_Font font1(FONT8);
DMD_Standard_Font font2(FONT10);
DMD_Standard_Font font3(FONT12);
DMD_Standard_Font font4(FONT14);
DMD_Standard_Font font5(FONT16);
DMD_Standard_Font font6(FONT18);
DMD_Standard_Font font7(FONT20);
DMD_Standard_Font font8(FONT22);
DMD_Standard_Font font9(FONT24);
DMD_Standard_Font font10(FONT26);
DMD_Standard_Font font11(FONT28);
DMD_Standard_Font font12(FONT30);
DMD_Standard_Font font13(FONT32);
DMD_Standard_Font font14(FONT34);
DMD_Standard_Font font15(FONT36);
DMD_Standard_Font font16(FONT38);
DMD_Standard_Font font17(FONT40);
DMD_Standard_Font font18(FONT42);
DMD_Standard_Font font19(FONT44);
DMD_Standard_Font font20(FONT46);
DMD_Standard_Font font21(FONT48);
DMD_Standard_Font font22(FONT50);
DMD_Standard_Font font23(FONT52);
DMD_Standard_Font font24(FONT54);
DMD_Standard_Font font25(FONT56);
DMD_Standard_Font font26(FONT58);
DMD_Standard_Font font27(FONT60);
DMD_Standard_Font font28(FONT62);
DMD_Standard_Font font29(FONT64);
DMD_Standard_Font font30(FONT66);
DMD_Standard_Font font31(FONT68);
DMD_Standard_Font font32(FONT70);
DMD_Standard_Font font33(Microsoft_Sans_Serif84_033_126);
DMD_Standard_Font font34(FONT95);

// <font> codes of the |T| / |C| commands. FONT_TABLE[code] is that font.
// Codes 1-32 are Arial Bold, 8px to 70px tall; 33 is Microsoft Sans Serif
// 84px; 34 is Arial Bold 95px. Codes go up in size, which autoFitFont()
// relies on.
DMD_Standard_Font* const FONT_TABLE[] = {
  nullptr,  // 0 - not a valid code
  &font1,  &font2,  &font3,  &font4,  &font5,  &font6,  &font7,  &font8,
  &font9,  &font10, &font11, &font12, &font13, &font14, &font15, &font16,
  &font17, &font18, &font19, &font20, &font21, &font22, &font23, &font24,
  &font25, &font26, &font27, &font28, &font29, &font30, &font31, &font32,
  &font33, &font34
};
const int FONT_COUNT = sizeof(FONT_TABLE) / sizeof(FONT_TABLE[0]);

// Longest <text> a |T| / |C| command may carry.
#define MAX_TEXT_LEN 32

// Longest vehicle number plate a speed |T| command may carry, spaces not
// counted, e.g. "MH12AB1234" (10).
#define MAX_PLATE_LEN 15

// How long HARDRST must stay at GND before the EEPROM is erased.
#define HARD_RESET_HOLD_MS 3000UL

// A received command line longer than this is dropped (the longest valid
// |T| line is about 60 characters).
#define RX_MAX_LINE 128

// A command line ends at '\n'. One that arrives without it is handled once
// nothing more has come in for this long.
#define RX_IDLE_FLUSH_MS 100UL

// The board reboots if loop() stalls for this long (RP2040 max is ~8.3 s).
#define WATCHDOG_MS 8000

// Speed mode types (see SPEED MODE below). They are defined up here because
// the Arduino build puts a prototype of every function above the first
// function in this file, and prototypes taking these types need them.

// Colours (colour codes 1-7) and fonts (FONT_TABLE codes) of speed mode.
struct SpeedStyle {
  uint8_t underLineColor;   // UNDERSPEED line (the number uses the |T| <color>)
  uint8_t overColor;        // overspeed number and OVERSPEED line
  uint8_t numberFont;   // 0 = biggest font that fits
  uint8_t lineFont;
};

// Where and how one speed is drawn. Worked out once per speed, so the blink
// and the erase draw exactly the same pixels even if the limit, colours or
// fonts change in between.
struct SpeedFrame {
  char number[4];
  DMD_Standard_Font* numberFont;
  int numberX, numberY;
  char line[MAX_PLATE_LEN + 1];   // the number plate, or the status text
  DMD_Standard_Font* lineFont;
  int lineX, lineY;
  uint16_t numberColor;
  uint16_t lineColor;
  bool over;
};

void HeartBeat();
void checkHardReset();
void pollEthernet();
int parseCommand(String str);
bool isValidOctet(const String &s);
void parsePanelCommand(const String &line);
void updateSpeedBlink();

// <color> codes of the |T| command. Unknown codes fall back to WHITE so the
// text is always visible.
uint16_t colorFromCode(int code) {
  switch (code) {
    case 1: return RED;
    case 2: return GREEN;
    case 3: return YELLOW;
    case 4: return BLUE;
    case 5: return MAGENTA;
    case 6: return CYAN;
    case 7: return WHITE;
    default: return WHITE;
  }
}

// A large red glyph lights a lot of red LEDs at once, which this panel
// chain's wiring can't fully power - it shows up as a red wash across the
// whole display. Lowering brightness only for red draws keeps the current
// draw (and the bleed) contained.
void setBrightnessFor(uint16_t color) {
  PANEL.setBrightness(color == RED ? (MaxPanelBrightness / 2) : MaxPanelBrightness);
}

// Finds the first and last pixel rows that are actually lit when `text` is
// drawn in `font`, relative to the text's top edge. Font cells are taller
// than the glyphs (FONT48 digits only use rows 3-37 of a 49-row cell), so
// auto-placed text is centred on what is visible, not on the cell. Mirrors
// the bit layout DMD::drawChar() uses for standard fonts. Returns false (and
// the whole cell) if no pixel of the text is lit.
bool textInkRows(DMD_Standard_Font* font, const char* text, int &top, int &bottom) {
  int h = font->get_height();
  int bytes = (h + 7) / 8;
  top = h;
  bottom = -1;

  for (const char* p = text; *p; p++) {
    unsigned char c = *p;
    if (!font->is_char_in(c))
      continue;

    int w = font->get_char_width(c);
    uint16_t index = font->get_bitmap_index(c);

    for (int j = 0; j < w; j++) {
      for (int i = 0; i < bytes; i++) {
        uint8_t data = pgm_read_byte(font->font_ptr + index + j + (i * w));
        int offset = (i == bytes - 1 && bytes > 1) ? h - 8 : i * 8;
        for (int k = 0; k < 8; k++) {
          int row = offset + k;
          if ((data & (1 << k)) && row >= i * 8 && row <= h) {
            if (row < top) top = row;
            if (row > bottom) bottom = row;
          }
        }
      }
    }
  }

  if (bottom < top) {
    top = 0;
    bottom = h - 1;
    return false;
  }
  return true;
}

// None of the fonts has a glyph for ' ' (they all start at '!'), so the
// library alone would draw "SLOW DOWN" as "SLOWDOWN". Here a space is a gap
// as wide as the font's 'n'.
int spaceWidth(DMD_Standard_Font* font) {
  int w = font->get_char_width('n');
  return w > 0 ? w : font->get_height() / 4;
}

// Width of `text` in `font`, spaces included. Same sum as DMD::stringWidth():
// each character's width plus interCharSpace between characters.
int textWidth(DMD_Standard_Font* font, const char* text) {
  int width = 0;
  for (const char* p = text; *p; p++) {
    int w = (*p == ' ') ? spaceWidth(font) : font->get_char_width(*p);
    if (w > 0)
      width += w + font->interCharSpace;
  }
  return width > 0 ? width - font->interCharSpace : 0;
}

// Draws `text` in the selected `font` one word at a time with the library,
// and fills the gap for each space with the background colour - just as the
// library fills the cell around each glyph - so it also covers whatever was
// drawn there before.
void drawTextWithSpaces(DMD_Standard_Font* font, int x, int y, const char* text, uint16_t color) {
  char word[MAX_TEXT_LEN + 1];
  const char* p = text;

  while (*p) {
    if (*p == ' ') {
      int gap = spaceWidth(font) + font->interCharSpace;
      PANEL.drawFilledBox(x, y, x + gap - 1, y + font->get_height() - 1, BLACK);
      x += gap;
      p++;
      continue;
    }

    int len = 0;
    while (p[len] && p[len] != ' ' && len < MAX_TEXT_LEN) {
      word[len] = p[len];
      len++;
    }
    word[len] = '\0';

    PANEL.drawStringX(x, y, word, color, 0);
    x += textWidth(font, word) + font->interCharSpace;
    p += len;
  }
}

// True if row `row`, column `col` of a glyph is lit. `index` and `w` are the
// glyph's get_bitmap_index() and width. Same bit layout as DMD::drawChar()
// and textInkRows(): a byte per 8 rows, the last byte holding the cell's
// bottom 8 rows.
bool glyphPixel(DMD_Standard_Font* font, uint16_t index, int w, int col, int row) {
  int h = font->get_height();
  int bytes = (h + 7) / 8;
  if (row < 0 || row >= h)
    return false;

  int i = row / 8;
  int bit = row % 8;
  if (bytes > 1 && row >= (bytes - 1) * 8) {
    i = bytes - 1;
    bit = row - (h - 8);
  }
  return pgm_read_byte(font->font_ptr + index + col + i * w) & (1 << bit);
}

// The width drawTextInBand() gives character c: its glyph's width, a space's
// gap, or - when digitWidth > 0 - digitWidth for a digit. 0 if c is not in
// the font.
int bandCharWidth(DMD_Standard_Font* font, char c, int digitWidth) {
  if (digitWidth > 0 && isDigit(c))
    return digitWidth;
  return (c == ' ') ? spaceWidth(font) : font->get_char_width(c);
}

// The width of `text` as drawTextInBand() lays it out. With digitWidth 0 it
// is textWidth().
int bandTextWidth(DMD_Standard_Font* font, const char* text, int digitWidth) {
  int width = 0;
  for (const char* p = text; *p; p++) {
    int w = bandCharWidth(font, *p, digitWidth);
    if (w > 0)
      width += w + font->interCharSpace;
  }
  return width > 0 ? width - font->interCharSpace : 0;
}

// Draws `text` like drawTextWithSpaces(), but touches only rows top..bottom,
// and all of them: the text's lit pixels in `color`, the rest of the band
// BLACK (so BLACK blanks the band). The library fills a character's whole
// cell, which is taller than its glyph, so the clock, the speed number and
// the line below it would blank parts of each other. The band is written
// over in place, never blanked first, so the clock does not flicker.
// digitWidth > 0 centres every digit in a cell that wide, so a clock whose
// digits change keeps its place (in these fonts a '1' is narrower than a '4').
void drawTextInBand(DMD_Standard_Font* font, int x, int y, const char* text,
                    uint16_t color, int top, int bottom, int digitWidth) {
  int right = x + bandTextWidth(font, text, digitWidth);   // the first column after the text
  if (x > 0)
    PANEL.drawFilledBox(0, top, x - 1, bottom, BLACK);
  if (right < PANEL.width())
    PANEL.drawFilledBox(right > 0 ? right : 0, top, PANEL.width() - 1, bottom, BLACK);

  int col = x;
  bool first = true;
  for (const char* p = text; *p; p++) {
    int cell = bandCharWidth(font, *p, digitWidth);
    if (cell <= 0)
      continue;   // not in the font; bandTextWidth() leaves it out too

    if (!first) {   // the gap between two characters
      PANEL.drawFilledBox(col, top, col + font->interCharSpace - 1, bottom, BLACK);
      col += font->interCharSpace;
    }
    first = false;

    int w = (*p == ' ') ? 0 : font->get_char_width(*p);   // the glyph; a space has none
    uint16_t index = (w > 0) ? font->get_bitmap_index(*p) : 0;
    int pad = (cell - w) / 2;   // a glyph narrower than its cell is centred in it
    for (int j = 0; j < cell; j++, col++) {
      if (col < 0 || col >= PANEL.width())
        continue;
      int glyphCol = j - pad;
      for (int row = top; row <= bottom; row++) {
        bool lit = glyphCol >= 0 && glyphCol < w && glyphPixel(font, index, w, glyphCol, row - y);
        PANEL.drawPixel(col, row, lit ? color : BLACK);
      }
    }
  }
}

// Picks the biggest font, from FONT_TABLE[startCode] down, in which `text`
// fits an area as wide as the panel and `areaHeight` rows tall - its width
// within PANEL.width() and its lit rows within areaHeight - and returns it
// with those lit rows. Falls back to the smallest font if none fits.
DMD_Standard_Font* fitFontFrom(int startCode, const char* text, int areaHeight, int &inkTop, int &inkBottom) {
  for (int code = startCode; code >= 1; code--) {
    DMD_Standard_Font* font = FONT_TABLE[code];
    if (textWidth(font, text) > PANEL.width())
      continue;

    textInkRows(font, text, inkTop, inkBottom);
    if (inkBottom - inkTop + 1 <= areaHeight)
      return font;
  }

  textInkRows(FONT_TABLE[1], text, inkTop, inkBottom);
  return FONT_TABLE[1];
}

// The biggest of all the fonts that fits (see fitFontFrom()).
DMD_Standard_Font* autoFitFont(const char* text, int areaHeight, int &inkTop, int &inkBottom) {
  return fitFontFrom(FONT_COUNT - 1, text, areaHeight, inkTop, inkBottom);
}

// Draws `text` in `color` (BLACK erases it again).
// x = y = 0 is auto mode: the biggest font that fits the panel below the
// clock, centred there, and fontCode is ignored. Otherwise the top-left
// corner of the text is (x, y) in FONT_TABLE[fontCode].
void drawPanelText(int x, int y, const char* text, uint16_t color, int fontCode) {
  DMD_Standard_Font* font;

  if (x == 0 && y == 0) {
    int inkTop, inkBottom;
    int areaHeight = PANEL.height() - CLOCK_AREA_HEIGHT;
    font = autoFitFont(text, areaHeight, inkTop, inkBottom);
    x = (PANEL.width() - textWidth(font, text)) / 2;
    y = CLOCK_AREA_HEIGHT + (areaHeight - (inkBottom - inkTop + 1)) / 2 - inkTop;
  }
  else {
    font = FONT_TABLE[fontCode];
  }

  PANEL.selectFont(font);
  PANEL.setTextColor(color, BLACK);
  drawTextWithSpaces(font, x, y, text, color);
  PANEL.swapBuffers(true);
}

// Parses "<x>-<y>", both plain decimal numbers inside the panel.
bool parsePosition(const String &s, int &x, int &y) {
  int dash = s.indexOf('-');
  if (dash < 0)
    return false;

  String xs = s.substring(0, dash);
  String ys = s.substring(dash + 1);
  if (xs.length() == 0 || xs.length() > 3 || ys.length() == 0 || ys.length() > 3)
    return false;

  for (unsigned int i = 0; i < xs.length(); i++)
    if (!isDigit(xs[i])) return false;
  for (unsigned int i = 0; i < ys.length(); i++)
    if (!isDigit(ys[i])) return false;

  x = xs.toInt();
  y = ys.toInt();
  return x < PANEL.width() && y < PANEL.height();
}

// Parses `s` as a plain decimal number of 1-3 digits in [minValue, maxValue].
// Anything else is rejected, since String::toInt() silently turns garbage
// into 0.
bool parseNumber(const String &s, int minValue, int maxValue, int &value) {
  if (s.length() == 0 || s.length() > 3)
    return false;

  for (unsigned int i = 0; i < s.length(); i++)
    if (!isDigit(s[i])) return false;

  value = s.toInt();
  return value >= minValue && value <= maxValue;
}

/*--------------------------------------------------------------------------
  SPEED MODE (see config.h)
  |T|0-0|<0-999>|... shows a vehicle speed: the number in the rows between
  the clock and SPEED_AREA_HEIGHT, UNDER_SPEED_TEXT / OVER_SPEED_TEXT in the
  rows below. Above maxSpeedLimit both are drawn in the over colour and blink.
  |T|0-0|<0-999>|<color>|<font>|<effect>|<reserve>|<number plate>| shows the
  vehicle's number plate on that line instead of the status text.
--------------------------------------------------------------------------*/

static_assert(CLOCK_AREA_HEIGHT >= 1 && CLOCK_AREA_HEIGHT < SPEED_AREA_HEIGHT,
              "the clock must end above the speed number");
#define NUMBER_AREA_HEIGHT (SPEED_AREA_HEIGHT - CLOCK_AREA_HEIGHT)

static_assert(sizeof(UNDER_SPEED_TEXT) <= MAX_PLATE_LEN + 1 &&
              sizeof(OVER_SPEED_TEXT) <= MAX_PLATE_LEN + 1,
              "UNDER_SPEED_TEXT / OVER_SPEED_TEXT must be at most MAX_PLATE_LEN characters");

static_assert(DEFAULT_MAX_SPEED_LIMIT >= 1 && DEFAULT_MAX_SPEED_LIMIT <= 999,
              "DEFAULT_MAX_SPEED_LIMIT must be 1-999");
static_assert(DEFAULT_UNDER_LINE_COLOR >= 1 && DEFAULT_UNDER_LINE_COLOR <= 7 &&
              DEFAULT_OVER_SPEED_COLOR >= 1 && DEFAULT_OVER_SPEED_COLOR <= 7,
              "speed colours must be colour codes 1-7");
static_assert(DEFAULT_SPEED_NUMBER_FONT >= 0 && DEFAULT_SPEED_NUMBER_FONT < FONT_COUNT &&
              DEFAULT_SPEED_LINE_FONT >= 1 && DEFAULT_SPEED_LINE_FONT < FONT_COUNT,
              "speed fonts must be font codes (number 0-34, line 1-34)");

int maxSpeedLimit = DEFAULT_MAX_SPEED_LIMIT;

SpeedStyle speedStyle = {
  DEFAULT_UNDER_LINE_COLOR, DEFAULT_OVER_SPEED_COLOR,
  DEFAULT_SPEED_NUMBER_FONT, DEFAULT_SPEED_LINE_FONT
};

// True if both status texts fit the line below the speed area in
// FONT_TABLE[code]: their width within the panel and their lit rows within
// PANEL.height() - SPEED_AREA_HEIGHT.
bool lineFontFits(int code) {
  if (code < 1 || code >= FONT_COUNT)
    return false;

  const char* texts[] = { UNDER_SPEED_TEXT, OVER_SPEED_TEXT };
  for (const char* text : texts) {
    int top, bottom;
    textInkRows(FONT_TABLE[code], text, top, bottom);
    if (textWidth(FONT_TABLE[code], text) > PANEL.width() ||
        bottom - top + 1 > PANEL.height() - SPEED_AREA_HEIGHT)
      return false;
  }
  return true;
}

// A number plate: 1-MAX_PLATE_LEN letters, digits and '-' (spaces already removed).
bool isValidPlate(const String &s) {
  if (s.length() == 0 || s.length() > MAX_PLATE_LEN)
    return false;

  for (unsigned int i = 0; i < s.length(); i++)
    if (!isAlphaNumeric(s[i]) && s[i] != '-')
      return false;
  return true;
}

bool isValidSpeedStyle(const SpeedStyle &style) {
  return style.underLineColor >= 1 && style.underLineColor <= 7 &&
         style.overColor >= 1 && style.overColor <= 7 &&
         style.numberFont < FONT_COUNT &&
         lineFontFits(style.lineFont);
}

// The max speed limit saved by MAXLIMIT, if EEPROM holds a valid one.
bool loadMaxSpeedLimit(int &limit) {
  if (EEPROM.read(EEPROM_MAX_SPEED_VALID_ADDR) != EEPROM_MAX_SPEED_VALID_MARK)
    return false;

  EEPROM.get(EEPROM_MAX_SPEED_ADDR, limit);
  return limit >= 1 && limit <= 999;
}

// Saves `limit`. Skips the write when it is already saved: on the RP2040
// every EEPROM.commit() erases a flash sector.
void saveMaxSpeedLimit(int limit) {
  int saved;
  if (loadMaxSpeedLimit(saved) && saved == limit)
    return;

  EEPROM.put(EEPROM_MAX_SPEED_ADDR, limit);
  EEPROM.write(EEPROM_MAX_SPEED_VALID_ADDR, EEPROM_MAX_SPEED_VALID_MARK);
  EEPROM.commit();
}

// The colours/fonts saved by SPEEDCOLOR / SPEEDFONT, if EEPROM holds valid ones.
bool loadSpeedStyle(SpeedStyle &style) {
  if (EEPROM.read(EEPROM_SPEED_STYLE_VALID_ADDR) != EEPROM_SPEED_STYLE_VALID_MARK)
    return false;

  EEPROM.get(EEPROM_SPEED_STYLE_ADDR, style);
  return isValidSpeedStyle(style);
}

// Saves `style`, skipping the write when it is already saved.
void saveSpeedStyle(const SpeedStyle &style) {
  SpeedStyle saved;
  if (loadSpeedStyle(saved) && memcmp(&saved, &style, sizeof(style)) == 0)
    return;

  EEPROM.put(EEPROM_SPEED_STYLE_ADDR, style);
  EEPROM.write(EEPROM_SPEED_STYLE_VALID_ADDR, EEPROM_SPEED_STYLE_VALID_MARK);
  EEPROM.commit();
}

// At boot: the saved limit, or DEFAULT_MAX_SPEED_LIMIT (which is then saved);
// the saved colours/fonts, or config.h's defaults.
void loadSpeedSettings() {
  int limit;
  if (loadMaxSpeedLimit(limit)) {
    maxSpeedLimit = limit;
    Serial.print("Max speed limit from EEPROM: ");
  }
  else {
    maxSpeedLimit = DEFAULT_MAX_SPEED_LIMIT;
    saveMaxSpeedLimit(maxSpeedLimit);
    Serial.print("No saved max speed limit, saved the default: ");
  }
  Serial.println(maxSpeedLimit);

  SpeedStyle saved;
  if (loadSpeedStyle(saved)) {
    speedStyle = saved;
    Serial.println("Speed colours/fonts from EEPROM.");
  }
  else {
    Serial.println("Speed colours/fonts: config.h defaults.");
    if (!lineFontFits(speedStyle.lineFont))
      Serial.println("Warning: the status line does not fit DEFAULT_SPEED_LINE_FONT.");
  }
}

SpeedFrame shownSpeed;       // the speed on the panel, if speedOnScreen
bool speedOnScreen = false;

bool blinkActive = false;
bool blinkVisible = true;
int blinksDone = 0;
unsigned long blinkLastToggle = 0;

// `commandColor` is the |T| command's <color>: the number's colour while the
// speed is within the limit. Above it, number and line take the over colour.
// `plate` is the number plate to show on the line, or "" for the status text.
void buildSpeedFrame(int speed, uint16_t commandColor, const char* plate, SpeedFrame &f) {
  f.over = speed > maxSpeedLimit;
  snprintf(f.number, sizeof(f.number), "%d", speed);
  if (f.over) {
    f.numberColor = colorFromCode(speedStyle.overColor);
    f.lineColor = f.numberColor;
  }
  else {
    f.numberColor = commandColor;
    f.lineColor = colorFromCode(speedStyle.underLineColor);
  }
  const char* line = plate[0] ? plate : (f.over ? OVER_SPEED_TEXT : UNDER_SPEED_TEXT);
  snprintf(f.line, sizeof(f.line), "%s", line);

  // The number: SPEEDFONT's number font if the number fits the number area
  // in it, otherwise the biggest font that does. Centred in that area.
  int inkTop, inkBottom;
  DMD_Standard_Font* font = nullptr;
  if (speedStyle.numberFont >= 1) {
    font = FONT_TABLE[speedStyle.numberFont];
    textInkRows(font, f.number, inkTop, inkBottom);
    if (textWidth(font, f.number) > PANEL.width() ||
        inkBottom - inkTop + 1 > NUMBER_AREA_HEIGHT)
      font = nullptr;
  }
  if (font == nullptr)
    font = autoFitFont(f.number, NUMBER_AREA_HEIGHT, inkTop, inkBottom);

  f.numberFont = font;
  f.numberX = (PANEL.width() - textWidth(font, f.number)) / 2;
  f.numberY = CLOCK_AREA_HEIGHT + (NUMBER_AREA_HEIGHT - (inkBottom - inkTop + 1)) / 2 - inkTop;

  // The plate / status line, centred in the rows below the speed area:
  // SPEEDFONT's line font if it fits there (always true for the status
  // texts), otherwise the biggest smaller font that does.
  f.lineFont = fitFontFrom(speedStyle.lineFont, f.line,
                           PANEL.height() - SPEED_AREA_HEIGHT, inkTop, inkBottom);
  f.lineX = (PANEL.width() - textWidth(f.lineFont, f.line)) / 2;
  f.lineY = SPEED_AREA_HEIGHT +
            (PANEL.height() - SPEED_AREA_HEIGHT - (inkBottom - inkTop + 1)) / 2 - inkTop;
}

// Draws the speed, or erases it (visible = false blanks its rows). The
// number and the line are each drawn only into their own rows (see
// drawTextInBand()), so they and the clock above never blank each other.
void drawSpeedFrame(const SpeedFrame &f, bool visible) {
  drawTextInBand(f.numberFont, f.numberX, f.numberY, f.number,
                 visible ? f.numberColor : BLACK, CLOCK_AREA_HEIGHT, SPEED_AREA_HEIGHT - 1, 0);
  drawTextInBand(f.lineFont, f.lineX, f.lineY, f.line,
                 visible ? f.lineColor : BLACK, SPEED_AREA_HEIGHT, PANEL.height() - 1, 0);
  PANEL.swapBuffers(true);
}

// |T|0-0|<speed>|<color>|: clears the panel, draws number and plate / status
// line and, for an overspeed, starts the blink (a new speed always restarts it).
void showSpeed(int speed, uint16_t commandColor, const char* plate) {
  blinkActive = false;
  buildSpeedFrame(speed, commandColor, plate, shownSpeed);

  PANEL.clearScreen(true);
  // The big number decides: the red-brightness limit is about large red glyphs.
  setBrightnessFor(shownSpeed.numberColor);
  drawSpeedFrame(shownSpeed, true);
  speedOnScreen = true;

  if (shownSpeed.over) {
    blinkActive = true;
    blinkVisible = true;
    blinksDone = 0;
    blinkLastToggle = millis();
  }
}

// |C|0-0|<speed>|: removes the speed on the panel, number and plate / status line.
void eraseSpeed() {
  blinkActive = false;
  if (speedOnScreen)
    drawSpeedFrame(shownSpeed, false);
  speedOnScreen = false;
}

// Ends a blink early because another command is about to change the panel,
// leaving the speed shown.
void stopSpeedBlink() {
  if (!blinkActive)
    return;

  blinkActive = false;
  if (!blinkVisible)
    drawSpeedFrame(shownSpeed, true);
}

// Runs the overspeed blink from loop(): OVERSPEED_BLINK_MS off, then
// OVERSPEED_BLINK_MS on, is one blink. After OVERSPEED_BLINKS the speed stays
// on. No delay(), so commands keep being handled during the blink.
void updateSpeedBlink() {
  if (!blinkActive || millis() - blinkLastToggle < OVERSPEED_BLINK_MS)
    return;

  blinkLastToggle = millis();
  blinkVisible = !blinkVisible;
  drawSpeedFrame(shownSpeed, blinkVisible);

  if (blinkVisible && ++blinksDone >= OVERSPEED_BLINKS)
    blinkActive = false;
}

/*--------------------------------------------------------------------------
  CLOCK (see config.h)
  The top right corner shows HH:MM:SS, in the top CLOCK_AREA_HEIGHT rows.
  It counts up from 00:00:00 at power-on and never stops. At power-on the
  board asks the time PC (TIMERIP) for the time once; if it answers, the
  clock runs from the PC's time instead. A TIMERIP asks again at once.
--------------------------------------------------------------------------*/

static_assert(CLOCK_FONT >= 1 && CLOCK_FONT < FONT_COUNT, "CLOCK_FONT must be a font code 1-34");
static_assert(CLOCK_COLOR >= 1 && CLOCK_COLOR <= 7, "CLOCK_COLOR must be a colour code 1-7");

#define NTP_PORT          123
#define NTP_LOCAL_PORT    2390
#define NTP_PACKET_SIZE   48
#define NTP_TIMEOUT_MS    2000UL    // how long to wait for the PC's answer
#define BOOT_RETRY_GAP_MS 1000UL    // at power-on, the pause between two asks
#define NTP_TO_UNIX       2208988800UL   // seconds from 1900 (NTP) to 1970 (Unix)
#define MIN_UNIX_TIME     1704067200UL   // 2024-01-01: an earlier answer is not a real time

EthernetUDP ntpUDP;

bool timeSynced = false;           // the clock runs from the PC's time
unsigned long syncedUnixTime = 0;  // the PC's time (UTC Unix time) at uptimeMs() syncedAtMs
uint64_t syncedAtMs = 0;
uint64_t counterStartMs = 0;       // uptimeMs() at 00:00:00 of the counter, until synced

DMD_Standard_Font* clockFont = nullptr;
int clockX = 0, clockY = 0;
int clockDigitWidth = 0;           // every digit gets this width, so the clock does not shift
long shownClockSecond = -1;

// Milliseconds since power-on. Unlike millis(), which wraps to 0 after 49.7
// days, it keeps counting, so the clock stays right however long the board
// runs. Must be called at least once in 49 days (updateClock() calls it on
// every loop()).
uint64_t uptimeMs() {
  static uint32_t lastMillis = 0;
  static uint64_t total = 0;
  uint32_t now = millis();
  total += (uint32_t)(now - lastMillis);
  lastMillis = now;
  return total;
}

// The second of the day the clock shows: the PC's local time once synced,
// otherwise the counter.
unsigned long clockSecondOfDay() {
  uint64_t now = uptimeMs();
  if (timeSynced)
    return (syncedUnixTime + (now - syncedAtMs) / 1000 + TIME_ZONE_OFFSET_SECONDS) % 86400UL;
  return ((now - counterStartMs) / 1000) % 86400UL;
}

// Picks the clock's font and place once and starts the counter. The clock's
// right edge is the panel's, and its top row the panel's top row.
void setupClock() {
  int inkTop, inkBottom;
  clockFont = fitFontFrom(CLOCK_FONT, "00:00:00", CLOCK_AREA_HEIGHT, inkTop, inkBottom);
  clockDigitWidth = 0;
  for (char d = '0'; d <= '9'; d++)
    if (clockFont->get_char_width(d) > clockDigitWidth)
      clockDigitWidth = clockFont->get_char_width(d);
  clockX = PANEL.width() - bandTextWidth(clockFont, "00:00:00", clockDigitWidth);
  clockY = -inkTop;
  counterStartMs = uptimeMs();
}

// Draws the clock. Also called after anything that may have drawn over its
// rows (every panel command, clearing the panel).
void drawClock() {
  unsigned long s = clockSecondOfDay();
  char text[12];
  snprintf(text, sizeof(text), "%02lu:%02lu:%02lu", s / 3600, (s / 60) % 60, s % 60);
  drawTextInBand(clockFont, clockX, clockY, text, colorFromCode(CLOCK_COLOR),
                 0, CLOCK_AREA_HEIGHT - 1, clockDigitWidth);
  PANEL.swapBuffers(true);
  shownClockSecond = s;
}

// From loop(): redraws the clock when its second changes.
void updateClock() {
  if ((long)clockSecondOfDay() != shownClockSecond)
    drawClock();
}

// The PC the clock takes its time from: the one saved by TIMERIP, or
// config.h's default_time_pc_ip_array if none was saved.
IPAddress timePcIP() {
  if (EEPROM.read(EEPROM_TIME_PC_IP_VALID_ADDR) == EEPROM_TIME_PC_IP_VALID_MARK) {
    IPAddress saved(EEPROM.read(EEPROM_TIME_PC_IP_ADDR + 0), EEPROM.read(EEPROM_TIME_PC_IP_ADDR + 1),
                    EEPROM.read(EEPROM_TIME_PC_IP_ADDR + 2), EEPROM.read(EEPROM_TIME_PC_IP_ADDR + 3));
    if (isUsableIP(saved))
      return saved;
  }
  return IPAddress(default_time_pc_ip_array[0], default_time_pc_ip_array[1],
                   default_time_pc_ip_array[2], default_time_pc_ip_array[3]);
}

// Takes the time from the PC's NTP answer, received at uptimeMs() `receivedAt`.
// False if it is not a usable answer.
bool setTimeFromNtp(const byte* packet, uint64_t receivedAt) {
  unsigned long seconds = (unsigned long)packet[40] << 24 | (unsigned long)packet[41] << 16 |
                          (unsigned long)packet[42] << 8 | packet[43];
  unsigned long fraction = (unsigned long)packet[44] << 24 | (unsigned long)packet[45] << 16 |
                           (unsigned long)packet[46] << 8 | packet[47];

  if ((packet[0] & 0x07) != 4 || seconds < NTP_TO_UNIX + MIN_UNIX_TIME)   // 4: server answer
    return false;

  syncedUnixTime = seconds - NTP_TO_UNIX;
  // `fraction` (in 1/2^32 s) of that second had gone by when the PC sent it.
  syncedAtMs = receivedAt - (((uint64_t)fraction * 1000) >> 32);
  timeSynced = true;
  return true;
}

// Asks the time PC for the time over NTP and waits up to NTP_TIMEOUT_MS for
// the answer, keeping the clock ticking meanwhile. If none comes, the clock
// keeps running as it was. Nothing else runs while it waits, so it is called
// only at power-on and for TIMERIP.
bool syncTimeFromPC() {
  IPAddress pc = timePcIP();
  Serial.print("Asking ");
  Serial.print(pc);
  Serial.println(" for the time...");

  // An NTP client request, the same as the older firmware sent.
  byte packet[NTP_PACKET_SIZE];
  memset(packet, 0, sizeof(packet));
  packet[0] = 0b11100011;   // version 4, mode 3 (client)
  packet[2] = 6;            // poll interval
  packet[3] = 0xEC;         // precision
  packet[12] = 49;
  packet[13] = 0x4E;
  packet[14] = 49;
  packet[15] = 52;

  if (!ntpUDP.begin(NTP_LOCAL_PORT)) {
    Serial.println("Time not synced: no free network socket.");
    return false;
  }

  // Sending, the W5500 first looks for the PC on the network (ARP) and holds
  // everything up meanwhile: with its default retries ~1.8 s when the PC is
  // off, which would stall the clock. They are cut to ~0.3 s for this send.
  bool sent = false;
  if (ntpUDP.beginPacket(pc, NTP_PORT) &&
      ntpUDP.write(packet, sizeof(packet)) == sizeof(packet)) {
    Ethernet.setRetransmissionTimeout(100);
    Ethernet.setRetransmissionCount(2);
    sent = ntpUDP.endPacket();
    Ethernet.setRetransmissionTimeout(200);   // the W5500's defaults
    Ethernet.setRetransmissionCount(8);
  }

  bool synced = false;
  unsigned long sentAt = millis();
  while (sent && !synced && millis() - sentAt < NTP_TIMEOUT_MS) {
    updateClock();
    if (ntpUDP.parsePacket() >= NTP_PACKET_SIZE && sameIP(ntpUDP.remoteIP(), pc)) {
      uint64_t receivedAt = uptimeMs();
      ntpUDP.read(packet, NTP_PACKET_SIZE);
      synced = setTimeFromNtp(packet, receivedAt);
    }
  }
  ntpUDP.stop();

  if (synced) {
    unsigned long s = clockSecondOfDay();
    char text[12];
    snprintf(text, sizeof(text), "%02lu:%02lu:%02lu", s / 3600, (s / 60) % 60, s % 60);
    Serial.print("Time from PC: ");
    Serial.println(text);
  }
  else {
    Serial.println(sent ? "Time not synced: the PC did not answer."
                        : "Time not synced: the PC is not on the network.");
  }
  return synced;
}

// Waits `ms`, keeping the clock, the heartbeat LED and the hard reset going.
void bootIdle(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    HeartBeat();
    updateClock();
    checkHardReset();
    delay(10);
  }
}

// At power-on, before the board listens for commands (that needs the
// Ethernet library's only socket, see configureEthernet()): asks the time
// PC for the time again and again until it answers, for up to
// TIME_SYNC_WINDOW_S. One quick ask is not enough: after power-on the cable
// link, and the PC's end of it (the PC's network adapter goes down and up
// with the board), take some seconds to carry traffic. The counter ticks
// meanwhile, and goes on from power-on if the PC never answers.
void bootTimeSync() {
  unsigned long start = millis();
  while (millis() - start < TIME_SYNC_WINDOW_S * 1000UL) {
    if (Ethernet.linkStatus() != LinkOFF && syncTimeFromPC())
      return;
    bootIdle(BOOT_RETRY_GAP_MS);
  }
  Serial.println("The time PC did not answer: the clock counts from power-on.");
}

// Handles the commands from the VASD protocol PDF:
//   |T|<x>-<y>|<text>|<color>|<font>|<effect>|<reserve>|   draw text
//   |C|<x>-<y>|<text>|<color>|<font>|<effect>|<reserve>|   erase that text
//   |C|0-0|CLEAR|0|0|1|0|                                 clear whole display
// x-y = 0-0 is auto mode: the text is drawn as big as the panel below the
// clock allows, centred there, and <font> is ignored. A |T| in auto mode clears the panel first;
// a |T| at any other position is drawn on top of what is already shown.
// In auto mode a <text> of only digits is a speed (see SPEED MODE above):
// <color> is the number's colour while the speed is within the limit, and
// <font> is not used. An 8th field, |T|0-0|85|2|0|1|0|MH12AB1234|, is the
// vehicle's number plate, shown in place of UNDERSPEED / OVERSPEED. Spaces in
// the plate are removed.
// <effect> and <reserve> are accepted but not used.
void parsePanelCommand(const String &line) {
  const int MAX_FIELDS = 8;
  String field[MAX_FIELDS];
  int count = 0;
  int start = 1;  // skip the leading '|'

  while (count < MAX_FIELDS) {
    int bar = line.indexOf('|', start);
    if (bar < 0)
      break;
    field[count++] = line.substring(start, bar);
    start = bar + 1;
  }

  if (count < 5) {
    Serial.println("Panel command rejected: too few fields.");
    return;
  }

  String cmd = field[0];
  String text = field[2];

  if (cmd != "T" && cmd != "C") {
    Serial.println("Panel command rejected: unknown command.");
    return;
  }

  if (cmd == "C" && text == "CLEAR") {
    blinkActive = false;
    speedOnScreen = false;
    PANEL.clearScreen(true);
    PANEL.swapBuffers(true);
    return;
  }

  int x, y;
  if (!parsePosition(field[1], x, y)) {
    Serial.println("Panel command rejected: bad x-y position.");
    return;
  }

  if (text.length() == 0 || text.length() > MAX_TEXT_LEN) {
    Serial.println("Panel command rejected: text empty or too long.");
    return;
  }

  bool autoMode = (x == 0 && y == 0);

  int speed;
  if (autoMode && parseNumber(text, 0, 999, speed)) {
    if (cmd == "T") {
      String plate = field[7];  // "" when the command has no plate field
      plate.trim();
      // Spaces only widen the plate and push it into a smaller font, so
      // "MH 12 AB 1234" is shown as "MH12AB1234".
      plate.replace(" ", "");
      if (plate.length() > 0 && !isValidPlate(plate)) {
        Serial.println("Panel command rejected: number plate must be 1-15 letters, digits or '-'.");
        return;
      }

      char plateBuf[MAX_PLATE_LEN + 1];
      plate.toCharArray(plateBuf, sizeof(plateBuf));
      showSpeed(speed, colorFromCode(field[3].toInt()), plateBuf);
    }
    else {
      eraseSpeed();
    }
    return;
  }

  int fontCode = field[4].toInt();
  if (!autoMode && (fontCode < 1 || fontCode >= FONT_COUNT)) {
    Serial.println("Panel command rejected: bad font code.");
    return;
  }

  stopSpeedBlink();

  char buf[MAX_TEXT_LEN + 1];
  text.toCharArray(buf, sizeof(buf));

  if (cmd == "T") {
    uint16_t color = colorFromCode(field[3].toInt());

    if (autoMode) {
      PANEL.clearScreen(true);
      speedOnScreen = false;
    }

    setBrightnessFor(color);
    drawPanelText(x, y, buf, color, fontCode);
  }
  else {
    // Drawing the same text in BLACK at the same place erases exactly it.
    drawPanelText(x, y, buf, BLACK, fontCode);
  }
}

// Holding HARDRST at GND for HARD_RESET_HOLD_MS erases the whole EEPROM and
// reboots, so the board comes back up on config.h's ip_array, SERVER_MAC and
// default_time_pc_ip_array, with the default speed settings. The pin must
// read HIGH once before a hold counts, so a pin still held (or tied) to GND
// after the reboot does not erase and reboot again in a loop.
void checkHardReset() {
  static bool armed = false;
  static bool wasLow = false;
  static unsigned long lowSince = 0;

  if (digitalRead(HARDRST) != LOW) {
    armed = true;
    wasLow = false;
    return;
  }

  if (!armed)
    return;

  if (!wasLow) {
    wasLow = true;
    lowSince = millis();
    return;
  }

  if (millis() - lowSince >= HARD_RESET_HOLD_MS) {
    for (int i = 0; i < EEPROM_SIZE; i++)
      EEPROM.write(i, 0xFF);
    EEPROM.commit();

    Serial.println("Hard reset: EEPROM erased, rebooting.");
    delay(100);
    rp2040.reboot();
  }
}

// Rejects anything that isn't a plain decimal integer in [0, 255], so a
// malformed SET command can never write garbage into the IP EEPROM
// block (String::toInt() silently returns 0 for non-numeric input).
bool isValidOctet(const String &s)
{
    if (s.length() == 0 || s.length() > 3)
        return false;

    for (unsigned int i = 0; i < s.length(); i++)
    {
        if (!isDigit(s[i]))
            return false;
    }

    int v = s.toInt();
    return v >= 0 && v <= 255;
}

// True if `ip` can be the board's own address on config.h's /24 subnet: not
// 0.x.x.x, loopback (127), multicast/reserved (224 and up), and not the
// subnet's network (.0) or broadcast (.255) address. The board would not be
// reachable on any of these, and SET saves the IP across reboots, so only a
// hard reset at the board could bring it back.
bool isUsableIP(const IPAddress &ip)
{
  if (ip[0] == 0 || ip[0] == 127 || ip[0] >= 224)
    return false;
  if (ip[3] == 0 || ip[3] == 255)
    return false;
  return true;
}

bool sameIP(const IPAddress &a, const IPAddress &b)
{
  for (int i = 0; i < 4; i++)
    if (a[i] != b[i])
      return false;
  return true;
}

// Saves `ip` at EEPROM bytes addr..addr+3 and `mark` at validAddr. Skips the
// write when that IP is already saved: on the RP2040 every EEPROM.commit()
// erases a flash sector, and a host that keeps repeating the same SET or
// TIMERIP would wear it out.
void saveIPAt(int addr, int validAddr, uint8_t mark, const IPAddress &ip)
{
  bool saved = (EEPROM.read(validAddr) == mark);
  for (int i = 0; i < 4 && saved; i++)
    saved = (EEPROM.read(addr + i) == ip[i]);
  if (saved)
    return;

  for (int i = 0; i < 4; i++)
    EEPROM.write(addr + i, ip[i]);
  EEPROM.write(validAddr, mark);
  EEPROM.commit();
}

// Saves `ip` as the IP to boot on.
void saveIP(const IPAddress &ip)
{
  saveIPAt(EEPROM_IP_ADDR, EEPROM_IP_VALID_ADDR, EEPROM_IP_VALID_MARK, ip);
}

// Reads the IP of "<COMMAND>,a,b,c,d" (SET, TIMERIP). Each octet must be a
// plain decimal 0-255 (see isValidOctet()), with nothing after the fourth.
bool parseIPValues(const String &str, IPAddress &ip)
{
  int octet[4];
  int comma = str.indexOf(',');
  for (int i = 0; i < 4; i++)
  {
    if (comma < 0)
      return false;
    int next = (i < 3) ? str.indexOf(',', comma + 1) : (int)str.length();
    if (next < 0)
      return false;

    String value = str.substring(comma + 1, next);
    if (!isValidOctet(value))
      return false;
    octet[i] = value.toInt();
    comma = next;
  }

  ip = IPAddress(octet[0], octet[1], octet[2], octet[3]);
  return true;
}


// Apply a static address using the same network settings at boot and after
// SET / SETMAC, and listen for commands. With listen = false the listening
// is left to later (server.available() in loop() also starts it): the
// Ethernet library here is set up for one socket only (MAX_SOCK_NUM 1 in
// its Ethernet.h), and at power-on that socket is needed first to ask the
// PC for the time.
void configureEthernet(IPAddress deviceIP, bool listen)
{
  IPAddress dnsServer(dns_array[0], dns_array[1], dns_array[2], dns_array[3]);
  IPAddress gateway(gateway_array[0], gateway_array[1], gateway_array[2], gateway_array[3]);
  IPAddress subnet(subnet_array[0], subnet_array[1], subnet_array[2], subnet_array[3]);

  // The active TCP connection used to send SET belongs to the old IP.
  // Close it before reopening the listening socket with the new configuration.
  if (client)
    client.stop();

  Ethernet.begin(SERVER_MAC, deviceIP, dnsServer, gateway, subnet);

  // Let the network settle before the server socket comes up.
  delay(500);

  if (listen)
    server.begin();

  Serial.print("Ethernet IP applied: ");
  Serial.println(Ethernet.localIP());
}

// The IP the board comes up on: the one last saved by SET, or config.h's
// ip_array if none was saved (new board, or EEPROM erased by a hard reset).
IPAddress bootIP()
{
  if (EEPROM.read(EEPROM_IP_VALID_ADDR) == EEPROM_IP_VALID_MARK)
  {
    IPAddress saved(EEPROM.read(EEPROM_IP_ADDR + 0), EEPROM.read(EEPROM_IP_ADDR + 1),
                    EEPROM.read(EEPROM_IP_ADDR + 2), EEPROM.read(EEPROM_IP_ADDR + 3));
    if (isUsableIP(saved))
    {
      Serial.print("Using IP saved by SET: ");
      Serial.println(saved);
      return saved;
    }
    Serial.print("Saved IP is not usable, ignoring it: ");
    Serial.println(saved);
  }
  else
  {
    Serial.println("No saved IP.");
  }

  Serial.println("Using default ip_array from config.h.");
  return IPAddress(ip_array[0], ip_array[1], ip_array[2], ip_array[3]);
}

void printMAC()
{
  for (int i = 0; i < 6; i++)
  {
    if (SERVER_MAC[i] < 0x10)
      Serial.print('0');
    Serial.print(SERVER_MAC[i], HEX);
    if (i < 5)
      Serial.print(':');
  }
  Serial.println();
}

// Parses the value of SETMAC: decimal 0-255, or hex 0x00-0xFF.
bool parseMacByte(const String &s, uint8_t &value)
{
  if (s.startsWith("0x") || s.startsWith("0X"))
  {
    String hex = s.substring(2);
    if (hex.length() == 0 || hex.length() > 2)
      return false;
    for (unsigned int i = 0; i < hex.length(); i++)
      if (!isHexadecimalDigit(hex[i]))
        return false;
    value = strtoul(hex.c_str(), nullptr, 16);
    return true;
  }

  if (!isValidOctet(s))
    return false;
  value = s.toInt();
  return true;
}

// Saves the MAC's last byte. Skips the write when it is already saved, as
// saveIP() does.
void saveMacLastByte(uint8_t value)
{
  if (EEPROM.read(EEPROM_MAC_VALID_ADDR) == EEPROM_MAC_VALID_MARK &&
      EEPROM.read(EEPROM_MAC_ADDR) == value)
    return;

  EEPROM.write(EEPROM_MAC_ADDR, value);
  EEPROM.write(EEPROM_MAC_VALID_ADDR, EEPROM_MAC_VALID_MARK);
  EEPROM.commit();
}

// At boot, before Ethernet starts: the MAC's last byte saved by SETMAC goes
// into SERVER_MAC; if none was saved (new board, or EEPROM erased by a hard
// reset) config.h's SERVER_MAC is used as it is.
void loadMacLastByte()
{
  if (EEPROM.read(EEPROM_MAC_VALID_ADDR) == EEPROM_MAC_VALID_MARK)
  {
    SERVER_MAC[5] = EEPROM.read(EEPROM_MAC_ADDR);
    Serial.print("Using MAC saved by SETMAC: ");
  }
  else
  {
    Serial.print("No saved MAC, using SERVER_MAC from config.h: ");
  }
  printMAC();
}

// The command line being received. It is kept across loop() calls, so a
// command split over two TCP packets is handled once, as a whole.
String rxLine;
bool rxOverflow = false;
unsigned long rxLastByteAt = 0;

// Handles the received line and starts a new one.
void handleLine()
{
  if (rxOverflow)
  {
    Serial.println("Command rejected: line too long.");
  }
  else
  {
    rxLine.trim();  // also drops the \r of \r\n
    if (rxLine.length() > 0)
    {
#if ECHO_COMMANDS
      if (client)
        client.println(rxLine);
#endif
      parseCommand(rxLine);
    }
  }

  rxLine = "";
  rxOverflow = false;
}

// Reads whatever has arrived and handles every complete line. A line ends at
// '\n' (the protocol sends \r\n); a line without one is handled once nothing
// more has arrived for RX_IDLE_FLUSH_MS, so a sender that leaves out the
// \r\n still works.
void pollEthernet()
{
  EthernetClient sender = server.available();
  if (sender)
  {
    client = sender;  // configureEthernet() closes it if a SET changes the IP
    while (client.available() > 0)
    {
      char ch = client.read();
      if (ch == '\n')
        handleLine();
      else if (rxLine.length() < RX_MAX_LINE)
        rxLine += ch;
      else
        rxOverflow = true;
    }
    rxLastByteAt = millis();
  }

  if ((rxLine.length() > 0 || rxOverflow) && millis() - rxLastByteAt >= RX_IDLE_FLUSH_MS)
    handleLine();
}

// Splits "<COMMAND>,<a>,<b>" into its two values, trimmed. A third value
// ends up inside `b`, which then fails parseNumber().
bool twoValues(const String &str, String &a, String &b) {
  int first = str.indexOf(',');
  int second = str.indexOf(',', first + 1);
  if (first < 0 || second < 0)
    return false;

  a = str.substring(first + 1, second);
  b = str.substring(second + 1);
  a.trim();
  b.trim();
  return true;
}

int parseCommand(String str) {
  if (str.startsWith("|")) {
    parsePanelCommand(str);
    drawClock();  // the command may have drawn over the clock or cleared it
    return -1;
  }

  if (str != "") {
    int commaIndex = str.indexOf(',');
    String firstValue = str.substring(0, commaIndex);

    if (firstValue == "SET") {
      // SET,a,b,c,d: the board's own IP. Saved in EEPROM and applied at once.
      IPAddress newIP;
      if (!parseIPValues(str, newIP))
      {
        Serial.println("SET rejected: malformed IP.");
      }
      else if (!isUsableIP(newIP))
      {
        Serial.print("SET rejected: not a usable host address: ");
        Serial.println(newIP);
      }
      else
      {
        saveIP(newIP);

        // Restarting the W5500 drops every open connection, so only do it
        // when the address really changes.
        if (!sameIP(newIP, Ethernet.localIP()))
          configureEthernet(newIP, true);

        Serial.print("MCU IP updated: ");
        Serial.println(newIP);
      }
    }
    else if (firstValue == "TIMERIP") {
      // TIMERIP,a,b,c,d: the PC the clock takes its time from. Saved in
      // EEPROM, and the board asks it for the time at once, as at power-on.
      IPAddress pcIP;
      if (!parseIPValues(str, pcIP)) {
        Serial.println("TIMERIP rejected: malformed IP.");
      }
      else if (!isUsableIP(pcIP)) {
        Serial.print("TIMERIP rejected: not a usable host address: ");
        Serial.println(pcIP);
      }
      else {
        saveIPAt(EEPROM_TIME_PC_IP_ADDR, EEPROM_TIME_PC_IP_VALID_ADDR,
                 EEPROM_TIME_PC_IP_VALID_MARK, pcIP);
        Serial.print("Time PC IP set: ");
        Serial.println(pcIP);

        // This command's connection holds the Ethernet library's only
        // socket (see configureEthernet()), so close it, as SET does, to ask
        // the PC for the time. loop() listens for commands again after.
        if (client)
          client.stop();
        syncTimeFromPC();
        drawClock();
      }
    }
    else if (firstValue == "SETMAC") {
      // SETMAC,<last byte of the MAC: 0-255, or 0x00-0xFF>. Saved in EEPROM
      // and applied at once; the first five bytes stay as in config.h.
      String value = str.substring(commaIndex + 1);
      value.trim();

      uint8_t macByte;
      if (commaIndex < 0 || !parseMacByte(value, macByte)) {
        Serial.println("SETMAC rejected: use SETMAC,<0-255> or SETMAC,0x<00-FF>.");
      }
      else {
        saveMacLastByte(macByte);

        // Like SET: restart the W5500 only when the MAC really changes.
        if (SERVER_MAC[5] != macByte) {
          SERVER_MAC[5] = macByte;
          configureEthernet(Ethernet.localIP(), true);
        }

        Serial.print("MAC updated: ");
        printMAC();
      }
    }
    else if (firstValue == "MAXLIMIT") {
      // MAXLIMIT,<1-999>. Takes effect from the next speed shown.
      String value = str.substring(commaIndex + 1);
      value.trim();

      int limit;
      if (commaIndex < 0 || !parseNumber(value, 1, 999, limit)) {
        Serial.println("MAXLIMIT rejected: use MAXLIMIT,<1-999>.");
      }
      else {
        maxSpeedLimit = limit;
        saveMaxSpeedLimit(limit);
        Serial.print("Max speed limit set: ");
        Serial.println(limit);
      }
    }
    else if (firstValue == "SPEEDCOLOR") {
      // SPEEDCOLOR,<UNDERSPEED line colour 1-7>,<overspeed colour 1-7>.
      // (Within the limit the number uses the |T| command's <color>.)
      // Takes effect from the next speed shown.
      String a, b;
      int underLine, over;
      if (!twoValues(str, a, b) || !parseNumber(a, 1, 7, underLine) || !parseNumber(b, 1, 7, over)) {
        Serial.println("SPEEDCOLOR rejected: use SPEEDCOLOR,<underspeed line 1-7>,<overspeed 1-7>.");
      }
      else {
        speedStyle.underLineColor = underLine;
        speedStyle.overColor = over;
        saveSpeedStyle(speedStyle);
        Serial.print("Speed colours set: underspeed line ");
        Serial.print(underLine);
        Serial.print(", overspeed ");
        Serial.println(over);
      }
    }
    else if (firstValue == "SPEEDFONT") {
      // SPEEDFONT,<number font 0-34, 0 = biggest that fits>,<line font>.
      // Takes effect from the next speed shown.
      String a, b;
      int numberFont, lineFont;
      if (!twoValues(str, a, b) || !parseNumber(a, 0, FONT_COUNT - 1, numberFont) ||
          !parseNumber(b, 1, FONT_COUNT - 1, lineFont)) {
        Serial.println("SPEEDFONT rejected: use SPEEDFONT,<number 0-34>,<line font>.");
      }
      else if (!lineFontFits(lineFont)) {
        Serial.println("SPEEDFONT rejected: the status line does not fit in that line font.");
      }
      else {
        speedStyle.numberFont = numberFont;
        speedStyle.lineFont = lineFont;
        saveSpeedStyle(speedStyle);
        Serial.print("Speed fonts set: number ");
        Serial.print(numberFont);
        Serial.print(", line ");
        Serial.println(lineFont);
      }
    }
  }
  return -1;
}

// Blinks the heartbeat LED (50 ms on, 50 ms off) without holding up loop().
void HeartBeat()
{
  static unsigned long lastToggle = 0;
  static bool ledOn = false;

  if (millis() - lastToggle >= 50)
  {
    lastToggle = millis();
    ledOn = !ledOn;
    digitalWrite(HeartBeatLed, ledOn ? HIGH : LOW);
  }
}

static_assert(SPLASH_WIDTH == DISPLAYS_ACROSS * 32 && SPLASH_HEIGHT == DISPLAYS_DOWN * 32,
              "splash.h must be as big as the panel: run tools/make_splash.py again");

// The power-on logo (splash.h, see config.h) over the whole panel, at
// SPLASH_BRIGHTNESS.
void showSplash() {
  PANEL.setBrightness(SPLASH_BRIGHTNESS);
  for (int y = 0; y < SPLASH_HEIGHT; y++)
    for (int x = 0; x < SPLASH_WIDTH; x++)
      PANEL.drawPixel(x, y, pgm_read_word(&SPLASH_IMAGE[y * SPLASH_WIDTH + x]));
  PANEL.swapBuffers(true);
}

void setup() {
  Serial.begin(SERIAL_BAUDRATE);
  EEPROM.begin(EEPROM_SIZE);
  pinMode(HeartBeatLed, OUTPUT);
  pinMode(HARDRST, INPUT_PULLUP);

  // The logo goes up first, as soon as the board starts. The network and
  // settings are set up while it shows.
  PANEL.init();
  showSplash();
  unsigned long splashStart = millis();

  pinMode(ETHERNET_RST_PIN, OUTPUT);
  digitalWrite(ETHERNET_RST_PIN, LOW);
  delay(5);
  digitalWrite(ETHERNET_RST_PIN, HIGH);
  delay(150);
  Ethernet.init(ETHERNET_SS_PIN);
  loadMacLastByte();
  configureEthernet(bootIP(), false);   // listens after bootTimeSync() below
  loadSpeedSettings();

  while (millis() - splashStart < SPLASH_MS) {
    HeartBeat();
    delay(10);
  }
  PANEL.setBrightness(MaxPanelBrightness);
  PANEL.clearScreen(true);
  setupClock();
  drawClock();
  bootTimeSync();
  server.begin();
  drawClock();
}

void loop() {
  HeartBeat();
  pollEthernet();
  updateSpeedBlink();
  updateClock();
  checkHardReset();
}
