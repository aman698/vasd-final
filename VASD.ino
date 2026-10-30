#include <SPI.h>
#include <EEPROM.h>
#include <Ethernet.h>
#include <EthernetUdp.h>
#include "stm_int.h"
#include "bitmap.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "config.h"
#include "commands_helper.h"
#include "DMD_RGB.h"
#include <stdio.h>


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
#include "fonts/FONT86.h"
#include "fonts/FONT95.h"

#include "fonts/Bahnschrift_Condensed30_b_033_126.h"
#include "fonts/Bahnschrift_Condensed36_b_037_057.h"
//#include "Bahnschrift_Condensed48_b_037_057.h"
#include "fonts/Microsoft_Sans_Serif84_033_126.h"
//#include "gfx_fonts/GlametrixBold12pt7b.h"
#include "st_fonts/SystemFont5x7.h"

const uint16_t* bitmaps[] = {flag};

unsigned long timerStart = 0;
EthernetUDP ntpUDP;

// The PC NTP server IP is no longer hardcoded here - it is read from EEPROM
// (falls back to config.h's default_pc_timer_ip_array) inside syncNTPTime().
const unsigned int NTP_PORT = 123;

// Base time used by the display timer. Still obtained via NTP - only the
// variable names were generalized (previously ntpTime / ntpSynced).
unsigned long baseUnixTime = 0;
bool timeSynced = false;

struct adc {
  volatile uint32_t CS, RESULT,
           FCS, FIFO, DIV, INTR, INTE, INTF,
           INTS;
};
#define ADC ((struct adc*)0x4004C000)

EthernetClient client;
EthernetServer server = EthernetServer(SERVER_PORT);
String  AliveN = "START,ALIVE,";

// DMD_RGB<type, mode> is a template, so the panel type is fixed at compile
// time per object. The type is chosen at runtime from EEPROM instead, so only
// the selected DMD_RGB<> is constructed in setup() (createPanel()) and used
// through its common base class. DMD_RGB_BASE (not DMD) is used on purpose:
// init()'s default argument comes from the pointer's static type, and
// DMD_RGB_BASE declares the same 200 default every panel class uses
// (DMD::init defaults to 1000).
DMD_RGB_BASE* PANEL = nullptr;
int activePanelIndex = DEFAULT_PANEL_INDEX;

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
DMD_Standard_Font font33(FONT86);
DMD_Standard_Font font34(FONT95);


DMD_Standard_Font fontHeadline(Bahnschrift_Condensed30_b_033_126);
DMD_Standard_Font font36(Bahnschrift_Condensed36_b_037_057);
DMD_Standard_Font font84(Microsoft_Sans_Serif84_033_126);

float getTemperature();
void HeartBeat();
void checkHardReset();
String getMessageEthernet();
int parseCommand(String str);
void printAlive();
void writeToDisplay();
void drawImage(int imageSize);
void clearDisplay(int x1, int x2, int y1, int y2);
bool loadPCTimerIP(IPAddress &ip);
void savePCTimerIP(byte o0, byte o1, byte o2, byte o3);
bool isValidOctet(const String &s);
bool syncNTPTime();
void getSpeedNumberRect(int vehicleSpeed, int &x, int &y, int &w, int &h);
void drawSpeedNumber(int vehicleSpeed, int color);
void blankSpeedNumber(int vehicleSpeed);
void updateOverspeedBlink();
bool loadPanelIndex(int &idx);
void savePanelIndex(int idx);
const char* panelDriverName(int idx);
DMD_RGB_BASE* createPanel(int idx);

void clearDisplay(int x1, int y1, int x2, int y2) {
  int i = x1;
  while (y1 < y2) {
    while (i < x2) {
      PANEL->drawPixel(i, y1, BLACK);
      i++;
    }
    y1++;
    i = x1;
  }
}

void drawTimeCounter()
{
    unsigned long displaySeconds;

    if (timeSynced)
    {
        // Wall-clock time: unix time at sync + seconds elapsed since sync,
        // converted from UTC to local time-of-day.
        unsigned long currentUnixTime = baseUnixTime + (millis() - timerStart) / 1000;
        displaySeconds = (currentUnixTime + TIME_ZONE_OFFSET_SECONDS) % 86400UL;
    }
    else
    {
        // No valid time yet - fall back to elapsed-since-boot stopwatch.
        displaySeconds = (millis() - timerStart) / 1000;
    }

    int hours   = displaySeconds / 3600;
    int minutes = (displaySeconds % 3600) / 60;
    int seconds = displaySeconds % 60;

    char timeStr[9];

    sprintf(timeStr, "%02d:%02d:%02d",
            hours,
            minutes,
            seconds);

    // Small font for bottom timer
    PANEL->selectFont(&font7);   // FONT10

    PANEL->setTextColor(WHITE, BLACK);

    // 128x96 display
    // FONT10 approx. 10 px height
    // Bottom-right position
    PANEL->drawStringX(61, 80, timeStr, WHITE, 0);
}
void writeToDisplay(int x, int y, String text, int fontColour, int fontSize) {
  switch (fontSize) {
    case 1: PANEL->selectFont(&font1); break;
    case 2: PANEL->selectFont(&font2); break;
    case 3: PANEL->selectFont(&font3); break;
    case 4: PANEL->selectFont(&font4); break;
    case 5: PANEL->selectFont(&font5); break;
    case 6: PANEL->selectFont(&font6); break;
    case 7: PANEL->selectFont(&font7); break;
    case 8: PANEL->selectFont(&font8); break;
    case 9: PANEL->selectFont(&font9); break;
    case 10: PANEL->selectFont(&font10); break;
    case 11: PANEL->selectFont(&font11); break;
    case 12: PANEL->selectFont(&font12); break;
    case 13: PANEL->selectFont(&font13); break;
    case 14: PANEL->selectFont(&font14); break;
    case 15: PANEL->selectFont(&font15); break;
    case 16: PANEL->selectFont(&font16); break;
    case 17: PANEL->selectFont(&font17); break;
    case 18: PANEL->selectFont(&font18); break;
    case 19: PANEL->selectFont(&font19); break;
    case 20: PANEL->selectFont(&font20); break;
    case 21: PANEL->selectFont(&font21); break;
    case 22: PANEL->selectFont(&font22); break;
    case 23: PANEL->selectFont(&font23); break;
    case 24: PANEL->selectFont(&font24); break;
    case 25: PANEL->selectFont(&font25); break;
    case 26: PANEL->selectFont(&font26); break;
    case 27: PANEL->selectFont(&font27); break;
    case 28: PANEL->selectFont(&font28); break;
    case 29: PANEL->selectFont(&font29); break;
    case 30: PANEL->selectFont(&font30); break;
    case 31: PANEL->selectFont(&font31); break;
    case 32: PANEL->selectFont(&font32); break;
    case 33: PANEL->selectFont(&font84); break;
    case 34: PANEL->selectFont(&font34); break;
  }

  char buf[100];
  text.toCharArray(buf, text.length() + 1);
  int fclr = 0;
  //fclr = fontColour;

  switch (fontColour) {
    case 1: fclr = BLACK; break;
    case 2: fclr = BLUE; break;
    case 3: fclr = RED; break;
    case 4: fclr = GREEN; break;
    case 5: fclr = CYAN; break;
    case 6: fclr = MAGENTA; break;
    case 7: fclr = YELLOW; break;
    case 8: fclr = WHITE; break;
    case 9: fclr = ORANGE; break;
    default: fclr = fontColour; break;
  }

  PANEL->setTextColor(fclr, BLACK);
  PANEL->drawStringX(x, y, buf, fclr, 0);
}
// Persist the last successfully synced time in its own EEPROM block,
// separate from the MCU IP/port and PC Timer IP blocks, so a power cycle
// can restore it even if a fresh PC sync isn't available yet.
void saveTimeToEEPROM(unsigned long unixTime)
{
    EEPROM.put(EEPROM_TIME_ADDR, unixTime);
    EEPROM.write(EEPROM_TIME_VALID_ADDR, EEPROM_TIME_VALID_MAGIC);
    EEPROM.commit();
}

bool loadTimeFromEEPROM(unsigned long &unixTime)
{
    if (EEPROM.read(EEPROM_TIME_VALID_ADDR) != EEPROM_TIME_VALID_MAGIC)
        return false;

    EEPROM.get(EEPROM_TIME_ADDR, unixTime);
    return true;
}
void saveMaxSpeedLimit(int limit)
{
    EEPROM.put(EEPROM_MAX_SPEED_ADDR, limit);

    EEPROM.write(
        EEPROM_MAX_SPEED_VALID_ADDR,
        EEPROM_MAX_SPEED_VALID_MAGIC
    );

    EEPROM.commit();

    Serial.print("Max speed limit saved to EEPROM: ");
    Serial.println(limit);
}


bool loadMaxSpeedLimit(int &limit)
{
    if (EEPROM.read(EEPROM_MAX_SPEED_VALID_ADDR)
        != EEPROM_MAX_SPEED_VALID_MAGIC)
    {
        return false;
    }

    EEPROM.get(EEPROM_MAX_SPEED_ADDR, limit);

    // Safety validation
    if (limit < 1 || limit > 999)
    {
        return false;
    }

    return true;
}

// Stores the selected panel type (1..5) in its own EEPROM block (bytes 8-9).
// Never touches the MCU IP/port, PC Timer IP, saved time or max speed blocks.
// Single commit for the index + flag write.
void savePanelIndex(int idx)
{
    EEPROM.write(EEPROM_PANEL_ADDR, idx);
    EEPROM.write(EEPROM_ADDR_PANEL_FLAG, EEPROM_PANEL_FLAG_SET);
    EEPROM.commit();

    Serial.print("Panel type saved to EEPROM: ");
    Serial.print(idx);
    Serial.print(" (Driver: ");
    Serial.print(panelDriverName(idx));
    Serial.println(")");
}

// Returns false if no panel type has ever been saved (flag byte not set -
// blank EEPROM or older firmware) or the stored index is outside 1..5.
bool loadPanelIndex(int &idx)
{
    if (EEPROM.read(EEPROM_ADDR_PANEL_FLAG) != EEPROM_PANEL_FLAG_SET)
    {
        return false;
    }

    idx = EEPROM.read(EEPROM_PANEL_ADDR);

    // Safety validation
    if (idx < 1 || idx > 5)
    {
        return false;
    }

    return true;
}

const char* panelDriverName(int idx)
{
    switch (idx) {
      case 1: return PANEL_1_DRIVER;
      case 2: return PANEL_2_DRIVER;
      case 3: return PANEL_3_DRIVER;
      case 4: return PANEL_4_DRIVER;
      case 5: return PANEL_5_DRIVER;
      default: return "UNKNOWN";
    }
}

// Constructs ONLY the selected panel class. Each DMD_RGB<> instance claims
// PIO state machines / DMA channels / timers and allocates its own frame
// buffer, so constructing more than one would conflict on the RP2040.
DMD_RGB_BASE* createPanel(int idx)
{
    switch (idx) {
      case 2:
        return new DMD_RGB<PANEL_2_TYPE, PANELCOLORMODE>(addressMuxList, PIN_nOE, PIN_SCLK, RGBPinsList,
                                                         DISPLAYS_ACROSS, DISPLAYS_DOWN, ENABLE_DUAL_BUFFER);
      case 3:
        return new DMD_RGB<PANEL_3_TYPE, PANELCOLORMODE>(addressMuxList, PIN_nOE, PIN_SCLK, RGBPinsList,
                                                         DISPLAYS_ACROSS, DISPLAYS_DOWN, ENABLE_DUAL_BUFFER);
      case 4:
        return new DMD_RGB<PANEL_4_TYPE, PANELCOLORMODE>(addressMuxList, PIN_nOE, PIN_SCLK, RGBPinsList,
                                                         DISPLAYS_ACROSS, DISPLAYS_DOWN, ENABLE_DUAL_BUFFER);
      case 5:
        return new DMD_RGB<PANEL_5_TYPE, PANELCOLORMODE>(addressMuxList, PIN_nOE, PIN_SCLK, RGBPinsList,
                                                         DISPLAYS_ACROSS, DISPLAYS_DOWN, ENABLE_DUAL_BUFFER);
      case 1:
      default:
        return new DMD_RGB<PANEL_1_TYPE, PANELCOLORMODE>(addressMuxList, PIN_nOE, PIN_SCLK, RGBPinsList,
                                                         DISPLAYS_ACROSS, DISPLAYS_DOWN, ENABLE_DUAL_BUFFER);
    }
}
// Reads the PC NTP server IP from EEPROM. Returns false if none has ever
// been saved (fresh EEPROM, or EEPROM still holding data from older
// firmware that never wrote this block/magic byte) - the caller decides
// the fallback (config.h's default_pc_timer_ip_array).
bool loadPCTimerIP(IPAddress &ip)
{
    if (EEPROM.read(EEPROM_TIMER_PC_IP_VALID_ADDR) != EEPROM_TIMER_PC_IP_VALID_MAGIC)
        return false;

    ip = IPAddress(EEPROM.read(EEPROM_TIMER_PC_IP_ADDR + 0),
                   EEPROM.read(EEPROM_TIMER_PC_IP_ADDR + 1),
                   EEPROM.read(EEPROM_TIMER_PC_IP_ADDR + 2),
                   EEPROM.read(EEPROM_TIMER_PC_IP_ADDR + 3));
    return true;
}

// Stores the PC NTP server IP in its own EEPROM block. Never touches the
// MCU IP/port block or the saved-time block. Single commit for the whole
// 4-octet + magic-byte write.
void savePCTimerIP(byte o0, byte o1, byte o2, byte o3)
{
    EEPROM.write(EEPROM_TIMER_PC_IP_ADDR + 0, o0);
    EEPROM.write(EEPROM_TIMER_PC_IP_ADDR + 1, o1);
    EEPROM.write(EEPROM_TIMER_PC_IP_ADDR + 2, o2);
    EEPROM.write(EEPROM_TIMER_PC_IP_ADDR + 3, o3);
    EEPROM.write(EEPROM_TIMER_PC_IP_VALID_ADDR, EEPROM_TIMER_PC_IP_VALID_MAGIC);
    EEPROM.commit();
}

// Rejects anything that isn't a plain decimal integer in [0, 255], so a
// malformed SET/TIMERIP command can never write garbage into the IP EEPROM
// blocks (String::toInt() silently returns 0 for non-numeric input).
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

// Rejects anything that isn't a plain decimal integer in [1, 999], so a
// malformed MAXLIMIT command can never silently become 0 through
// String::toInt() (same rationale as isValidOctet() above).
bool isValidMaxSpeedToken(const String &s, int &value)
{
    if (s.length() == 0 || s.length() > 3)
        return false;

    for (unsigned int i = 0; i < s.length(); i++)
    {
        if (!isDigit(s[i]))
            return false;
    }

    value = s.toInt();
    return value >= 1 && value <= 999;
}

// Rejects anything that isn't a plain decimal integer in [1, 5], so a
// malformed PANEL command can never silently become 0 through
// String::toInt() (same rationale as isValidOctet() above).
bool isValidPanelToken(const String &s, int &value)
{
    if (s.length() == 0 || s.length() > 3)
        return false;

    for (unsigned int i = 0; i < s.length(); i++)
    {
        if (!isDigit(s[i]))
            return false;
    }

    value = s.toInt();
    return value >= 1 && value <= 5;
}

// Original UDP NTP request/response, unchanged, except the server IP is now
// read from EEPROM (via loadPCTimerIP()) instead of being hardcoded, and the
// result is stored in baseUnixTime/timeSynced (previously ntpTime/ntpSynced).
bool syncNTPTime()
{
    IPAddress ntpServer;
    if (!loadPCTimerIP(ntpServer))
    {
        // No PC NTP IP configured yet - fall back to the compiled-in default
        // so a fresh/blank EEPROM still has something to try until a
        // TIMERIP command sets one.
        ntpServer = IPAddress(default_pc_timer_ip_array[0], default_pc_timer_ip_array[1],
                              default_pc_timer_ip_array[2], default_pc_timer_ip_array[3]);
        Serial.println("PC NTP IP not set in EEPROM - using compiled-in default.");
    }

    const int NTP_PACKET_SIZE = 48;
    byte packetBuffer[NTP_PACKET_SIZE];

    memset(packetBuffer, 0, NTP_PACKET_SIZE);

    // NTP request
    packetBuffer[0] = 0b11100011;
    packetBuffer[1] = 0;
    packetBuffer[2] = 6;
    packetBuffer[3] = 0xEC;

    packetBuffer[12] = 49;
    packetBuffer[13] = 0x4E;
    packetBuffer[14] = 49;
    packetBuffer[15] = 52;

    // Do NOT clear timeSynced here. A TIMERIP command can trigger this call
    // while a previously synced time is already running on the display -
    // that time must keep running unchanged unless/until this call actually
    // gets a valid NTP response. timeSynced/baseUnixTime are only touched
    // below, on the success path.

    Serial.println("----- NTP DEBUG -----");
    Serial.print("Local IP: ");
    Serial.println(Ethernet.localIP());
    Serial.print("Gateway: ");
    Serial.println(Ethernet.gatewayIP());
    Serial.print("DNS: ");
    Serial.println(Ethernet.dnsServerIP());
    Serial.print("NTP Server: ");
    Serial.println(ntpServer);
    Serial.print("Link status: ");
    switch (Ethernet.linkStatus())
    {
        case LinkON:  Serial.println("ON");  break;
        case LinkOFF: Serial.println("OFF"); break;
        default:      Serial.println("Unknown"); break;
    }

    // Ensure a previous failed/aborted NTP socket cannot prevent this request.
    Serial.println("Opening UDP...");
    ntpUDP.stop();
    if (!ntpUDP.begin(2390))
    {
        Serial.println("NTP sync failed: UDP socket open failed");
        return false;
    }
    Serial.println("UDP started");

    Serial.println("Sending NTP request...");
    if (!ntpUDP.beginPacket(ntpServer, NTP_PORT))
    {
        ntpUDP.stop();
        Serial.println("NTP sync failed: NTP request creation failed");
        return false;
    }
    ntpUDP.write(packetBuffer, NTP_PACKET_SIZE);
    if (!ntpUDP.endPacket())
    {
        ntpUDP.stop();
        Serial.println("NTP sync failed: NTP UDP send failed");
        return false;
    }

    Serial.println("Waiting for NTP response...");

    unsigned long start = millis();

    // Wait max 2 seconds
    while (millis() - start < 2000)
    {
        int packetSize = ntpUDP.parsePacket();

        if (packetSize >= NTP_PACKET_SIZE)
        {
            ntpUDP.read(packetBuffer, NTP_PACKET_SIZE);

            // NTP replies must be server/broadcast mode.
            byte mode = packetBuffer[0] & 0x07;
            if (mode != 4 && mode != 5)
            {
                ntpUDP.stop();
                Serial.println("NTP sync failed: invalid NTP response");
                return false;
            }

            // A zero stratum means the server itself is unsynchronized (Kiss-o'-Death).
            if (packetBuffer[1] == 0)
            {
                ntpUDP.stop();
                Serial.println("NTP sync failed: NTP server unsynchronized");
                return false;
            }

            unsigned long highWord =
                word(packetBuffer[40], packetBuffer[41]);

            unsigned long lowWord =
                word(packetBuffer[42], packetBuffer[43]);

            unsigned long secondsSince1900 =
                (highWord << 16) | lowWord;

            const unsigned long seventyYears = 2208988800UL;

            baseUnixTime = secondsSince1900 - seventyYears;

            ntpUDP.stop();

            Serial.println("NTP sync succeeded");
            Serial.print("Unix time: ");
            Serial.println(baseUnixTime);

            timeSynced = true;
            saveTimeToEEPROM(baseUnixTime);

            return true;
        }

        delay(10);
    }

    ntpUDP.stop();

    Serial.println("NTP sync failed: timeout/no response");

    return false;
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

  // Let the network settle before the server/NTP socket comes up.
  delay(500);

  server.begin();

  Serial.print("Ethernet IP applied: ");
  Serial.println(Ethernet.localIP());
}
void Headline(const char* text, int color) {
  PANEL->selectFont(&font8);
  PANEL->setTextColor(color, BLACK);
  PANEL->drawStringX(3, 0, text, color, 0);
  PANEL->swapBuffers(true);
}

// ---- SPEED display / overspeed blink thresholds ----
// DEFAULT_MAX_SPEED_LIMIT is defined in config.h (also used by the EEPROM
// load/save functions), so it is not redefined here.
int maxSpeedLimit = DEFAULT_MAX_SPEED_LIMIT;
#define OVERSPEED_BLINK_DURATION 10000UL
#define BLINK_INTERVAL 300UL

// State for the non-blocking overspeed blink, updated by displaySpeed() and
// consumed every loop() iteration by updateOverspeedBlink(). Only the speed
// NUMBER blinks - the OVERSPEED/YOUR SPEED headline drawn by Headline() is
// never touched here.
int currentSpeedValue = 0;
int currentSpeedColor = WHITE;
bool speedBlinkActive = false;      // true while the 5s blink window is running
bool speedNumberVisible = true;     // current blink phase (drawn vs blanked)
unsigned long speedBlinkStart = 0;      // millis() when blinking (re)started
unsigned long speedBlinkLastToggle = 0; // millis() of the last visible/blank toggle

// Y coordinate drawTimeCounter() draws the clock at (PANEL->drawStringX(61, 80, ...)).
// drawTimeCounter() itself is off-limits to change, so this is kept as a named
// constant here purely so the speed-number blank rectangle below can never reach
// down into the timer's row.
#define TIMER_DISPLAY_Y 80

// Computes the exact same speed-number position displaySpeed() has always used
// (x/y depend on digit count, unchanged), plus a width/height for just the area
// the number occupies - derived from FONT64's own declared cell size (FONT64_WIDTH
// / FONT64_HEIGHT), clipped so it never extends past the panel edge or down into
// TIMER_DISPLAY_Y. Both drawSpeedNumber() and blankSpeedNumber() use this so the
// "where is the speed number" calculation only exists in one place.
void getSpeedNumberRect(int vehicleSpeed, int &x, int &y, int &w, int &h) {
  int n = vehicleSpeed, digitCount = 0;
  do {
    n /= 10;
    ++digitCount;
  } while (n != 0);

  n = vehicleSpeed;
  char s[20];
  sprintf (s, "%ld", n);
  int first_digit = s[0] - '0';

  x = 0; y = 20;
  if (digitCount == 1) {
    x = 45;
  }
  else if (digitCount == 2) {
    x = 25;
  }
  else if (digitCount == 3) {
    if (first_digit == 1) {
      x = 15;
    } else if (first_digit > 1) {
      x = 5;
    }
  }

  w = digitCount * FONT64_WIDTH;
  if (x + w > 128) w = 128 - x;

  h = FONT64_HEIGHT;
  if (y + h > TIMER_DISPLAY_Y) h = TIMER_DISPLAY_Y - y;
}

// Draws just the speed number glyph (unchanged font/positioning/color logic
// from the original displaySpeed()).
void drawSpeedNumber(int vehicleSpeed, int color) {
  PANEL->selectFont(&font29);

  int x, y, w, h;
  getSpeedNumberRect(vehicleSpeed, x, y, w, h);

  char sp[10] = "";
  sprintf(sp, "%d" , vehicleSpeed);

  PANEL->setTextColor(color, BLACK);
  PANEL->drawStringX(x, y, sp, color, 0);
}

// Blanks only the rectangle the speed number occupies - never the headline
// above it, and never TIMER_DISPLAY_Y or below, so the bottom clock is
// untouched by the overspeed blink.
void blankSpeedNumber(int vehicleSpeed) {
  int x, y, w, h;
  getSpeedNumberRect(vehicleSpeed, x, y, w, h);
  clearDisplay(x, y, x + w, y + h);
}

void displaySpeed(int vehicleSpeed, int colorCase) {
  PANEL->clearScreen(true);
  bool overspeed = vehicleSpeed > maxSpeedLimit;
  bool shouldBlink = vehicleSpeed > maxSpeedLimit;

  // Same color-case numbering as writeToDisplay()'s fontColour switch.
  int color;
  switch (colorCase) {
    case 1: color = BLACK;   break;
    case 2: color = BLUE;    break;
    case 3: color = RED;     break;
    case 4: color = GREEN;   break;
    case 5: color = CYAN;    break;
    case 6: color = MAGENTA; break;
    case 7: color = YELLOW;  break;
    case 8: color = WHITE;   break;
    case 9: color = ORANGE;  break;
    default: color = colorCase; break;
  }

  // A large red glyph (font32) lights a lot of red LEDs at once, which this
  // panel chain's wiring can't fully power - it shows up as a red wash across
  // the whole display. Lowering brightness only for red draws keeps the
  // current draw (and the bleed) contained.
  bool usesRed = overspeed || (color == RED);
  PANEL->setBrightness(usesRed ? (MaxPanelBrightness / 2) : MaxPanelBrightness);

  Headline(overspeed ? "OVERSPEED" : "YOUR SPEED", overspeed ? RED : WHITE);

  // Remember the current speed/color so updateOverspeedBlink() (called from
  // loop()) can redraw/blank the number without needing new parameters.
  currentSpeedValue = vehicleSpeed;
  currentSpeedColor = color;

  if (shouldBlink) {
    // Speed > 120: (re)start the fixed 5-second blink window. A new SPEED
    // command received mid-blink restarts this timer from zero.
    speedBlinkActive = true;
    speedNumberVisible = true;
    speedBlinkStart = millis();
    speedBlinkLastToggle = speedBlinkStart;
  }
  else {
    // Speed <= 120: no blink, ever. If a blink was in progress for a
    // previous (higher) speed, this immediately cancels it.
    speedBlinkActive = false;
    speedNumberVisible = true;
  }

  drawSpeedNumber(vehicleSpeed, color);
  PANEL->swapBuffers(true);
}

// Advances the non-blocking 5-second overspeed blink. Must be called every
// loop() iteration; it is a no-op whenever no blink is active. Uses millis()
// only - never delay() - so Ethernet/heartbeat/timer keep running normally
// while a blink is in progress.
void updateOverspeedBlink() {
  if (!speedBlinkActive)
    return;

  unsigned long now = millis();

  if (now - speedBlinkStart >= OVERSPEED_BLINK_DURATION) {
    // 5 seconds elapsed - stop blinking and leave the number permanently visible.
    speedBlinkActive = false;
    if (!speedNumberVisible) {
      speedNumberVisible = true;
      drawSpeedNumber(currentSpeedValue, currentSpeedColor);
      PANEL->swapBuffers(true);
    }
    return;
  }

  if (now - speedBlinkLastToggle >= BLINK_INTERVAL) {
    speedBlinkLastToggle = now;
    speedNumberVisible = !speedNumberVisible;

    if (speedNumberVisible)
      drawSpeedNumber(currentSpeedValue, currentSpeedColor);
    else
      blankSpeedNumber(currentSpeedValue);

    PANEL->swapBuffers(true);
  }
}

void checkHardReset() {
  // lowSince must restart every time the pin goes HIGH again, otherwise a
  // single brief LOW glitch (long after boot) looks like a full 10s hold
  // and wipes the EEPROM immediately.
  static unsigned long lowSince = 0;
  static bool wasLow = false;

  bool isLow = (digitalRead(HARDRST) == LOW);

  if (isLow) {
    if (!wasLow) {
      lowSince = millis();
      wasLow = true;
    }
    else if (millis() - lowSince > 10000) {
      // Factory reset: every EEPROM byte goes back to blank 0xFF, so the
      // next boot falls back to the config.h defaults exactly like a fresh
      // board (MCU IP ip_array, port SERVER_PORT, PC Timer IP
      // default_pc_timer_ip_array, no saved time, DEFAULT_MAX_SPEED_LIMIT).
      // The panel type (bytes 8-9) is intentionally kept - wiping it would
      // boot a non-default panel with the wrong driver and a blank display.
      for (size_t addr = 0; addr < EEPROM.length(); addr++) {
        if (addr == EEPROM_PANEL_ADDR || addr == EEPROM_ADDR_PANEL_FLAG)
          continue;
        EEPROM.write(addr, 0xFF);
      }
      EEPROM.commit();

      Serial.println("HARD RESET: EEPROM wiped (panel type kept). Release button to reboot.");

      // Heartbeat LED stays solid until the button is released. Rebooting
      // only after release stops the next boot from seeing HARDRST still
      // LOW and wiping/rebooting again.
      digitalWrite(HeartBeatLed, HIGH);
      while (digitalRead(HARDRST) == LOW) {
        delay(10);
      }

      rp2040.reboot();
    }
  }
  else {
    wasLow = false;
  }
}
String getMessageEthernet() {
  String str = "";
  size_t size;
  client = server.available();
  while ((size = client.available()) > 0) {
    char ch = client.read();
    str = str + String(ch);
  }
  str = str + "\0";
  return str;
}

int parseCommand(String str) {
  if (str != "") {
    int commaIndex = str.indexOf(',');
    int secondCommaIndex = str.indexOf(',', commaIndex + 1);
    String firstValue = str.substring(0, commaIndex);
    String secondValue = str.substring(commaIndex + 1);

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
        EEPROM.write(EEPROM_IP_ADDR + 0, secondValue1.toInt());
        EEPROM.write(EEPROM_IP_ADDR + 1, thirdValue1.toInt());
        EEPROM.write(EEPROM_IP_ADDR + 2, fourthValue1.toInt());
        EEPROM.write(EEPROM_IP_ADDR + 3, fifthValue1.toInt());
        EEPROM.commit();

        IPAddress newIP(secondValue1.toInt(), thirdValue1.toInt(),
                        fourthValue1.toInt(), fifthValue1.toInt());
        configureEthernet(newIP);

        // SET only changes the MCU's own IP. It no longer touches the timer -
        // time still comes from NTP (see syncNTPTime()) and is synced once at boot.
        Serial.print("MCU IP updated: ");
        Serial.println(newIP);
      }
    }
    else if (firstValue == "TIMERIP") {
      int commaIndex1 = str.indexOf(',');
      int secondCommaIndex1 = str.indexOf(',', commaIndex1 + 1);
      int thirdCommaIndex1 = str.indexOf(',', secondCommaIndex1 + 1);
      int fourthCommaIndex1 = str.indexOf(',', thirdCommaIndex1 + 1);

      String secondValue1 = str.substring(commaIndex1 + 1, secondCommaIndex1);
      String thirdValue1 = str.substring(secondCommaIndex1 + 1, thirdCommaIndex1);
      String fourthValue1 = str.substring(thirdCommaIndex1 + 1, fourthCommaIndex1);
      // Fourth octet is the remainder of TIMERIP,a,b,c,d - no trailing comma required.
      String fifthValue1  = str.substring(fourthCommaIndex1 + 1);

      // Ethernet commands can arrive with a trailing CR/LF (e.g. telnet
      // clients), which would otherwise fail isValidOctet() on the last
      // octet. Trim CR/LF/whitespace off every octet before validating.
      secondValue1.trim();
      thirdValue1.trim();
      fourthValue1.trim();
      fifthValue1.trim();

      if (!isValidOctet(secondValue1) || !isValidOctet(thirdValue1) ||
          !isValidOctet(fourthValue1) || !isValidOctet(fifthValue1))
      {
        Serial.println("TIMERIP rejected: malformed IP.");
      }
      else
      {
        savePCTimerIP(secondValue1.toInt(), thirdValue1.toInt(),
                      fourthValue1.toInt(), fifthValue1.toInt());

        Serial.print("PC NTP IP updated: ");
        Serial.print(secondValue1); Serial.print(".");
        Serial.print(thirdValue1);  Serial.print(".");
        Serial.print(fourthValue1); Serial.print(".");
        Serial.println(fifthValue1);

        // Apply the new NTP server immediately instead of waiting for the
        // next boot. syncNTPTime() re-reads the IP just saved above via
        // loadPCTimerIP().
        if (syncNTPTime())
        {
          // syncNTPTime() already updated baseUnixTime/timeSynced and saved
          // the new time to EEPROM on success. Only the running-timer epoch
          // (timerStart) is this caller's responsibility, same as setup().
          timerStart = millis();

          Serial.println("Immediate NTP sync succeeded after TIMERIP update.");
          client.print("TIMERIP,SYNCED");
        }
        else
        {
          // Sync failed - the new IP stays saved in EEPROM (already
          // committed above by savePCTimerIP()), and any previously
          // running valid time is left untouched: syncNTPTime() no longer
          // clears timeSynced before it has an actual new result, so the
          // display keeps running on the old baseUnixTime/timerStart.
          Serial.println("TIMERIP saved, but immediate NTP sync failed. Previous time (if any) keeps running.");
          client.print("TIMERIP,SAVED,SYNC_FAILED");
        }
      }
    }
    else if (firstValue == "SPEED") {
      int commaIndex1 = str.indexOf(',');
      int secondCommaIndex1 = str.indexOf(',', commaIndex1 + 1);
      int thirdCommaIndex1 = str.indexOf(',', secondCommaIndex1 + 1);

      String firstValue1 = str.substring(0, commaIndex1);
      String secondValue1 = str.substring(commaIndex1 + 1, secondCommaIndex1);
      String thirdValue1 = str.substring(secondCommaIndex1 + 1, thirdCommaIndex1);

      int vehicle_speed = secondValue1.toInt();
      int colorCase = thirdValue1.toInt();

      displaySpeed(vehicle_speed, colorCase);

      // Respond to the requesting connection specifically, not server.print()
      // (which is an EthernetServer broadcast to every connected client).
      client.print(vehicle_speed);
      client.print(" ");
      client.print(colorCase);
    }
    else if (firstValue == "MAXLIMIT") {
      // MAXLIMIT,<value> - a single value, so the generic secondValue
      // computed above (everything after the first comma) is exactly the
      // value token; no extra comma-splitting is needed like SET/TIMERIP.
      int newLimit;

      if (!isValidMaxSpeedToken(secondValue, newLimit))
      {
        // Distinguish "not a plain number" from "number out of range"
        // instead of relying on String::toInt()'s silent 0-on-garbage.
        bool allDigits = secondValue.length() > 0;
        for (unsigned int i = 0; i < secondValue.length(); i++) {
          if (!isDigit(secondValue[i])) { allDigits = false; break; }
        }

        if (allDigits) {
          client.print("ERROR,MAXLIMIT,RANGE");
          Serial.println("MAXLIMIT rejected: value out of range.");
        } else {
          client.print("ERROR,MAXLIMIT,INVALID");
          Serial.println("MAXLIMIT rejected: invalid value.");
        }
      }
      else
      {
        maxSpeedLimit = newLimit;
        saveMaxSpeedLimit(maxSpeedLimit);

        client.print("MAXLIMIT,");
        client.print(maxSpeedLimit);

        Serial.print("Max speed limit updated via Ethernet: ");
        Serial.println(maxSpeedLimit);
      }
    }
    else if (firstValue == "PANEL") {
      // PANEL,<n> - n = 1..5 selects PANEL_n_TYPE from config.h. The panel
      // class is a compile-time template parameter, so a new type can only
      // take effect by saving it to EEPROM and rebooting.
      String panelValue = secondValue;

      // Telnet clients send a trailing CR/LF - strip it before validating.
      panelValue.trim();

      int newPanel;

      if (!isValidPanelToken(panelValue, newPanel))
      {
        // Distinguish "not a plain number" from "number out of range"
        // instead of relying on String::toInt()'s silent 0-on-garbage.
        bool allDigits = panelValue.length() > 0;
        for (unsigned int i = 0; i < panelValue.length(); i++) {
          if (!isDigit(panelValue[i])) { allDigits = false; break; }
        }

        if (allDigits) {
          client.print("ERROR,PANEL,RANGE");
          Serial.println("PANEL rejected: value out of range.");
        } else {
          client.print("ERROR,PANEL,INVALID");
          Serial.println("PANEL rejected: invalid value.");
        }
      }
      else if (newPanel == activePanelIndex)
      {
        // Already running this panel type - no EEPROM write, no reboot.
        client.print("PANEL,");
        client.print(newPanel);
        client.print(",ACTIVE");

        Serial.print("PANEL ");
        Serial.print(newPanel);
        Serial.println(" already active - nothing changed.");
      }
      else
      {
        savePanelIndex(newPanel);

        client.print("PANEL,");
        client.print(newPanel);
        client.print(",SAVED,REBOOTING");

        Serial.println("Rebooting to apply new panel type...");

        // Give the W5500 time to actually send the reply before the
        // connection is closed and the chip is reset.
        client.flush();
        delay(200);
        client.stop();

        rp2040.reboot();
      }
    }
  }
  return -1;
}


void printAlive() {
  delay(50);
  //Date = String(day()) + ":" + String(month()) + ":" + String(year());
  //Times = String(hour()) + ":" + String(minute()) + ":" + String(second());
  AliveN = AliveN + ",";
  AliveN = AliveN + "E";
  AliveN = AliveN + "N";
  AliveN = AliveN + "D";
  AliveN = AliveN + "\0";

  server.println(AliveN);
  Serial.println(AliveN);
  AliveN = "START,ALIVE,";
}
void HeartBeat()
{
  digitalWrite(HeartBeatLed, HIGH);
  delay(50);
  digitalWrite(HeartBeatLed, LOW);
  delay(50);
}

void setup() {
  Serial.begin(115200);
  EEPROM.begin(64);

  // Panel type must be known before anything touches PANEL - construct only
  // the selected DMD_RGB<> class here. PANEL->init() still runs further down.
  int savedPanel;
  bool panelLoaded = loadPanelIndex(savedPanel);
  activePanelIndex = panelLoaded ? savedPanel : DEFAULT_PANEL_INDEX;

  Serial.print(panelLoaded ? "Loaded Panel Type from EEPROM: " : "Using Default Panel Type: ");
  Serial.print(activePanelIndex);
  Serial.print(" (Driver: ");
  Serial.print(panelDriverName(activePanelIndex));
  Serial.println(")");

  if (!panelLoaded)
      savePanelIndex(activePanelIndex);

  PANEL = createPanel(activePanelIndex);

  pinMode(ETHERNET_RST_PIN, OUTPUT);
  digitalWrite(ETHERNET_RST_PIN, LOW);
  delay(5);
  digitalWrite(ETHERNET_RST_PIN, HIGH);
  delay(150);
  Ethernet.init(ETHERNET_SS_PIN);
  int savedMaxSpeed;

if (loadMaxSpeedLimit(savedMaxSpeed))
{
    maxSpeedLimit = savedMaxSpeed;

    Serial.print("Loaded Max Speed Limit from EEPROM: ");
    Serial.println(maxSpeedLimit);
}
else
{
    maxSpeedLimit = DEFAULT_MAX_SPEED_LIMIT;

    Serial.print("Using Default Max Speed Limit: ");
    Serial.println(maxSpeedLimit);

    saveMaxSpeedLimit(maxSpeedLimit);
}
  Serial.print("PORT:");
  int port = SERVER_PORT;
  if (EEPROM.read(EEPROM_PORT_ADDR) < 254) {
    port = EEPROM.read(EEPROM_PORT_ADDR);
  }
  Serial.println(port);
  if (EEPROM.read(EEPROM_IP_ADDR + 0) != 255 && EEPROM.read(EEPROM_IP_ADDR + 1) != 255 &&
      EEPROM.read(EEPROM_IP_ADDR + 2) != 255 && EEPROM.read(EEPROM_IP_ADDR + 3) != 255) {
    IPAddress SERVER_IP(EEPROM.read(EEPROM_IP_ADDR + 0), EEPROM.read(EEPROM_IP_ADDR + 1),
                         EEPROM.read(EEPROM_IP_ADDR + 2), EEPROM.read(EEPROM_IP_ADDR + 3));
    configureEthernet(SERVER_IP);
  }
  else {
    IPAddress SERVER_IP(ip_array[0], ip_array[1], ip_array[2], ip_array[3]);
    configureEthernet(SERVER_IP);
  }

  Serial.print("My IP:");
  server.println(Ethernet.localIP());
  Serial.println(Ethernet.localIP());

  // Network has settled (configureEthernet() already waited 500ms after
  // Ethernet.begin()) - attempt the one-and-only boot-time NTP sync.
  // This is intentionally called here only, never from loop().
  if (syncNTPTime())
  {
    timerStart = millis();
    Serial.println("Timer initialized from PC NTP time.");
  }
  else
  {
    Serial.println("Boot NTP synchronization failed.");
    unsigned long savedTime;
    if (loadTimeFromEEPROM(savedTime))
    {
      // Last-known-time fallback only: this cannot know how long the MCU
      // was powered off, so the restored time is stale by that amount.
      baseUnixTime = savedTime;
      timeSynced = true;
      timerStart = millis();
      Serial.print("Restored last known time from EEPROM. Unix time: ");
      Serial.println(baseUnixTime);
      Serial.println("Note: this time is stale by however long the device was powered off.");
    }
    else
    {
      Serial.println("No previously saved time in EEPROM - timer will run from device boot time");
      timerStart = millis();
    }
  }
  pinMode(HeartBeatLed, OUTPUT);
  pinMode(HARDRST, INPUT_PULLUP);
  PANEL->init();
  PANEL->setBrightness(MaxPanelBrightness);
    // Boot splash - show the logo for 5 seconds, then clear.
//  PANEL->drawRGBBitmap(0, 0, flag, 128, 96);
  PANEL->swapBuffers(true);
  delay(5000);
  PANEL->clearScreen(true);
}

void loop() {

    HeartBeat();

    String str = getMessageEthernet();

    if (str != "") {
        server.println(str);
        parseCommand(str);
        str = "";
    }

    // Non-blocking 5-second overspeed number blink (no-op unless active).
    updateOverspeedBlink();

    // Counter continuously run
    drawTimeCounter();
    PANEL->swapBuffers(true);

    checkHardReset();
}
