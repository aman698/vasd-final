#include <SPI.h>
#include <EEPROM.h>
#include <Ethernet.h>
#include "config.h"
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

void HeartBeat();
void checkHardReset();
void pollEthernet();
int parseCommand(String str);
bool isValidOctet(const String &s);
void parsePanelCommand(const String &line);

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

// Picks the biggest font in which `text` fits the whole panel - its width
// within PANEL.width() and its lit rows within PANEL.height() - and returns
// it with those lit rows. Falls back to the smallest font if none fits.
DMD_Standard_Font* autoFitFont(const char* text, int &inkTop, int &inkBottom) {
  for (int code = FONT_COUNT - 1; code >= 1; code--) {
    DMD_Standard_Font* font = FONT_TABLE[code];
    if (textWidth(font, text) > PANEL.width())
      continue;

    textInkRows(font, text, inkTop, inkBottom);
    if (inkBottom - inkTop + 1 <= PANEL.height())
      return font;
  }

  textInkRows(FONT_TABLE[1], text, inkTop, inkBottom);
  return FONT_TABLE[1];
}

// Draws `text` in `color` (BLACK erases it again).
// x = y = 0 is auto mode: the biggest font that fits the panel, centred on
// the panel, and fontCode is ignored. Otherwise the top-left corner of the
// text is (x, y) in FONT_TABLE[fontCode].
void drawPanelText(int x, int y, const char* text, uint16_t color, int fontCode) {
  DMD_Standard_Font* font;

  if (x == 0 && y == 0) {
    int inkTop, inkBottom;
    font = autoFitFont(text, inkTop, inkBottom);
    x = (PANEL.width() - textWidth(font, text)) / 2;
    y = (PANEL.height() - (inkBottom - inkTop + 1)) / 2 - inkTop;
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

// Handles the commands from the VASD protocol PDF:
//   |T|<x>-<y>|<text>|<color>|<font>|<effect>|<reserve>|   draw text
//   |C|<x>-<y>|<text>|<color>|<font>|<effect>|<reserve>|   erase that text
//   |C|0-0|CLEAR|0|0|1|0|                                 clear whole display
// x-y = 0-0 is auto mode: the text is drawn as big as the panel allows,
// centred, and <font> is ignored. A |T| in auto mode clears the panel first;
// a |T| at any other position is drawn on top of what is already shown.
// <effect> and <reserve> are accepted but not used.
void parsePanelCommand(const String &line) {
  const int MAX_FIELDS = 7;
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
  int fontCode = field[4].toInt();
  if (!autoMode && (fontCode < 1 || fontCode >= FONT_COUNT)) {
    Serial.println("Panel command rejected: bad font code.");
    return;
  }

  char buf[MAX_TEXT_LEN + 1];
  text.toCharArray(buf, sizeof(buf));

  if (cmd == "T") {
    uint16_t color = colorFromCode(field[3].toInt());

    if (autoMode)
      PANEL.clearScreen(true);

    // A large red glyph lights a lot of red LEDs at once, which this panel
    // chain's wiring can't fully power - it shows up as a red wash across
    // the whole display. Lowering brightness only for red draws keeps the
    // current draw (and the bleed) contained.
    PANEL.setBrightness(color == RED ? (MaxPanelBrightness / 2) : MaxPanelBrightness);

    drawPanelText(x, y, buf, color, fontCode);
  }
  else {
    // Drawing the same text in BLACK at the same place erases exactly it.
    drawPanelText(x, y, buf, BLACK, fontCode);
  }
}

// Holding HARDRST at GND for HARD_RESET_HOLD_MS erases the whole EEPROM and
// reboots, so the board comes back up on config.h's ip_array. The pin must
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

// Saves `ip` as the IP to boot on. Skips the write when that IP is already
// saved: on the RP2040 every EEPROM.commit() erases a flash sector, and a
// host that keeps repeating the same SET would wear it out.
void saveIP(const IPAddress &ip)
{
  bool saved = (EEPROM.read(EEPROM_IP_VALID_ADDR) == EEPROM_IP_VALID_MARK);
  for (int i = 0; i < 4 && saved; i++)
    saved = (EEPROM.read(EEPROM_IP_ADDR + i) == ip[i]);
  if (saved)
    return;

  for (int i = 0; i < 4; i++)
    EEPROM.write(EEPROM_IP_ADDR + i, ip[i]);
  EEPROM.write(EEPROM_IP_VALID_ADDR, EEPROM_IP_VALID_MARK);
  EEPROM.commit();
}


// Apply a static address using the same network settings at boot and after SET.
void configureEthernet(IPAddress deviceIP)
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

int parseCommand(String str) {
  if (str.startsWith("|")) {
    parsePanelCommand(str);
    return -1;
  }

  if (str != "") {
    int commaIndex = str.indexOf(',');
    String firstValue = str.substring(0, commaIndex);

    if (firstValue == "SET") {
      int commaIndex1 = str.indexOf(',');
      int secondCommaIndex1 = str.indexOf(',', commaIndex1 + 1);
      int thirdCommaIndex1 = str.indexOf(',', secondCommaIndex1 + 1);
      int fourthCommaIndex1 = str.indexOf(',', thirdCommaIndex1 + 1);

      String secondValue1 = str.substring(commaIndex1 + 1, secondCommaIndex1);
      String thirdValue1 = str.substring(secondCommaIndex1 + 1, thirdCommaIndex1);
      String fourthValue1 = str.substring(thirdCommaIndex1 + 1, fourthCommaIndex1);
      // The fourth octet is the remainder of SET,a,b,c,d.  Do not require a
      // trailing comma or any time field in the command.
      String fifthValue1  = str.substring(fourthCommaIndex1 + 1);

      if (!isValidOctet(secondValue1) || !isValidOctet(thirdValue1) ||
          !isValidOctet(fourthValue1) || !isValidOctet(fifthValue1))
      {
        Serial.println("SET rejected: malformed IP.");
      }
      else
      {
        IPAddress newIP(secondValue1.toInt(), thirdValue1.toInt(),
                        fourthValue1.toInt(), fifthValue1.toInt());

        if (!isUsableIP(newIP))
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
            configureEthernet(newIP);

          Serial.print("MCU IP updated: ");
          Serial.println(newIP);
        }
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

void setup() {
  Serial.begin(SERIAL_BAUDRATE);
  EEPROM.begin(EEPROM_SIZE);
  pinMode(ETHERNET_RST_PIN, OUTPUT);
  digitalWrite(ETHERNET_RST_PIN, LOW);
  delay(5);
  digitalWrite(ETHERNET_RST_PIN, HIGH);
  delay(150);
  Ethernet.init(ETHERNET_SS_PIN);
  configureEthernet(bootIP());
  pinMode(HeartBeatLed, OUTPUT);
  pinMode(HARDRST, INPUT_PULLUP);
  PANEL.init();
  PANEL.setBrightness(MaxPanelBrightness);
  PANEL.clearScreen(true);
}

void loop() {
  HeartBeat();
  pollEthernet();
  checkHardReset();
}
