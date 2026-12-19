#pragma once
#ifndef CONFIG_H
#define CONFIG_H

#pragma GCC diagnostic ignored "-Wnarrowing"
#pragma GCC diagnostic ignored "-Woverflow"
#pragma GCC diagnostic warning "-Wnarrowing"
#pragma GCC diagnostic warning "-Woverflow"

/*
   PIN DEFINES FOR PANEL
*/
#define PIN_A 6
#define PIN_B 7
#define PIN_C 8
#define PIN_D 9
#define PIN_E -1
#define PIN_nOE 10
#define PIN_SCLK 12
uint8_t addressMuxList[] = { PIN_A , PIN_B , PIN_C };
uint8_t RGBPinsList[] = { 11, 0, 1, 2, 3, 4, 5 }; // CLK, R0, G0, B0, R1, G1, B1

/*
 * Panel Specifications
 * Number of Panels in X Direction
 * Number of Panels in Y Direction
 * Dual Buffering Enable/Disable (Use swapBuffers(true) command)
 *
 * Type of Panel Being Used
 * Colour Mode Used
 * Maximum Brightness
 * Minimum Brightness
 *
 * Layout: 4 x 3 panels of 32x32 = 128 x 96 pixels.
 * Valid |T| / |C| positions are x 0-127, y 0-95. Rows 0-15 belong to the
 * clock (see CLOCK below), which draws over anything put there.
 */

#define DISPLAYS_ACROSS 4
#define DISPLAYS_DOWN 3
#define ENABLE_DUAL_BUFFER false
#define PANELTYPE   RGB32x32_S8_maxmurugan                       //RGB32x32plainS16
#define PANELCOLORMODE COLOR_4BITS
#define MaxPanelBrightness 255
#define MinPanelBrightness 0

/*
 * COLOUR DEFINES
 */
#define BLACK    0x0000
#define BLUE     0x001F
#define RED      0xF800
#define GREEN    0x07E0
#define CYAN     0x07FF
#define MAGENTA  0xF81F
#define YELLOW   0xFA00
#define WHITE    0xFFFF
#define ORANGE   0xFCBC

// W5500 SPI wiring - RP2040 default SPI0 pins: MISO=16, SCK=18, MOSI=19, CS/SS=17
#define ETHERNET_SS_PIN 17
// W5500 module RSTn pin, wired to GPIO24
#define ETHERNET_RST_PIN 24
#define HeartBeatLed 25
#define HARDRST 27
#define LDR -1
/*
   ETHERNET CONFIGS
*/

#define SERVER_PORT 4001
// The last byte here is only the default: SETMAC,<0-255> changes it and
// saves it in EEPROM (a hard reset brings this default back).
byte SERVER_MAC[] = {
  0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED
};
const int ip_array[4] = {192, 168, 98, 167};
const int gateway_array[4] = {192, 168, 98, 1};
const int subnet_array[4] = {255, 255, 255, 0};
const int dns_array[4] = {192, 168, 98, 1};

/*
 * 1 = send every received command line back to the PC that sent it.
 * Off by default: if the PC app keeps the connection open but never reads
 * these replies, the TCP buffers fill up and the Ethernet library then
 * waits forever, freezing the display (the watchdog reboots it after
 * WATCHDOG_MS). Turn it on only if the PC app reads every reply.
 */
#define ECHO_COMMANDS 0

/*
 * SPEED MODE
 * A |T| in auto mode (x-y = 0-0) whose text is only digits (0-999) is shown
 * as a vehicle speed: the number in the rows between the clock and
 * SPEED_AREA_HEIGHT, and a status line in the rows below.
 *   speed <= max limit : number in the |T| command's own <color>,
 *                        UNDER_SPEED_TEXT in the UNDERSPEED line colour
 *   speed >  max limit : number and OVER_SPEED_TEXT in the over colour,
 *                        both blinking OVERSPEED_BLINKS times
 * The |T| command's <font> is not used for a speed.
 * A number plate as an 8th field, |T|0-0|85|2|0|1|0|MH12AB1234|, is shown
 * on the status line instead of UNDER_SPEED_TEXT / OVER_SPEED_TEXT, in the
 * same colours, in the line font or the biggest smaller one it fits. Spaces
 * in the plate are removed ("MH 12 AB 1234" shows as MH12AB1234).
 * MAXLIMIT, SPEEDCOLOR and SPEEDFONT change the limit, colours and fonts over
 * TCP and save them in EEPROM; the values here are the defaults.
 */
#define DEFAULT_MAX_SPEED_LIMIT    100     // 1-999
#define SPEED_AREA_HEIGHT          80      // rows 16-79: number, 80-95: status line
#define UNDER_SPEED_TEXT           "UNDERSPEED"
#define OVER_SPEED_TEXT            "OVERSPEED"
#define DEFAULT_UNDER_LINE_COLOR   7       // UNDERSPEED line; colour codes as in |T|: 7 = white
#define DEFAULT_OVER_SPEED_COLOR   1       // overspeed number + line; 1 = red
#define DEFAULT_SPEED_NUMBER_FONT  0       // 0 = biggest that fits, 1-34 = that font
#define DEFAULT_SPEED_LINE_FONT    7       // 1-7 fit the 16-row line (7 = 20px)
#define OVERSPEED_BLINK_MS         500     // 500 ms off + 500 ms on = one blink
#define OVERSPEED_BLINKS           10

/*
 * POWER-ON LOGO
 * For SPLASH_MS after power-on the whole panel shows the Artistic Infratech
 * logo (splash.h, made from artistic.jpeg by tools/make_splash.py), then the
 * board starts as usual. Its white background lights almost every LED at
 * once - more than this panel chain's power takes at full brightness (see
 * setBrightnessFor() in VASD.ino) - so it is shown at SPLASH_BRIGHTNESS
 * (0-255). Lower it if the logo shows a colour wash or flickers, or the
 * board restarts; raise it if the panel copes and it should be brighter.
 */
#define SPLASH_MS                  10000
#define SPLASH_BRIGHTNESS          64

/*
 * CLOCK
 * The top right corner (in the top CLOCK_AREA_HEIGHT rows) always shows a
 * clock, HH:MM:SS (24-hour). It counts up from 00:00:00 at power-on and
 * never stops. At power-on the board asks the PC set by TIMERIP,a,b,c,d (or
 * default_time_pc_ip_array until one is set) for the time over NTP (UDP
 * port 123); if the PC answers, the clock runs from the PC's time instead.
 * It keeps asking until the PC answers, for up to TIME_SYNC_WINDOW_S, and
 * takes commands only after that. It asks only then, and again at a TIMERIP.
 * The PC must run the Windows Time NTP server, with UDP 123 open in its
 * firewall.
 */
#define CLOCK_AREA_HEIGHT          16      // rows 0-15
#define CLOCK_FONT                 6       // font code (7 = 79px wide, 6 = 73px, 5 = 51px); a smaller one is used if it does not fit
#define CLOCK_COLOR                7       // colour code as in |T|: 7 = white
#define TIME_ZONE_OFFSET_SECONDS   (5 * 3600 + 30 * 60)   // the PC sends UTC; IST is UTC+5:30
#define TIME_SYNC_WINDOW_S         30      // at power-on, how long to keep asking the PC for the time
const int default_time_pc_ip_array[4] = {192, 168, 98, 111};


/*
   EEPROM (EEPROM_SIZE bytes):
     bytes 0-3    MCU IP octets written by SET
     byte  4      EEPROM_IP_VALID_MARK once SET has saved an IP
     bytes 10-13  time PC IP octets written by TIMERIP
     byte  14     EEPROM_TIME_PC_IP_VALID_MARK once TIMERIP has saved one
     bytes 40-43  max speed limit (int) written by MAXLIMIT
     byte  44     EEPROM_MAX_SPEED_VALID_MARK once a limit is saved
     bytes 48-51  UNDERSPEED line colour, over colour, number font, line font
                  (SPEEDCOLOR / SPEEDFONT)
     byte  52     EEPROM_SPEED_STYLE_VALID_MARK once they are saved
     byte  56     last byte of the MAC address written by SETMAC
     byte  57     EEPROM_MAC_VALID_MARK once SETMAC has saved it
   At boot each value is used only if its marker is there and the value is
   valid. Otherwise the default from this file is used, and the default max
   limit is saved. Bytes 40-44 are where the older firmware kept its limit,
   and bytes 10-14 its TIMERIP IP, so values saved by it carry over. A hard
   reset erases all EEPROM_SIZE bytes, so everything (IP, MAC, time PC IP,
   speed settings) goes back to these defaults.
*/
#define EEPROM_SIZE                    64
#define EEPROM_IP_ADDR                 0
#define EEPROM_IP_VALID_ADDR           4
#define EEPROM_IP_VALID_MARK           0xA5
#define EEPROM_TIME_PC_IP_ADDR         10
#define EEPROM_TIME_PC_IP_VALID_ADDR   14
#define EEPROM_TIME_PC_IP_VALID_MARK   0xBB
#define EEPROM_MAX_SPEED_ADDR          40
#define EEPROM_MAX_SPEED_VALID_ADDR    44
#define EEPROM_MAX_SPEED_VALID_MARK    0xA5
#define EEPROM_SPEED_STYLE_ADDR        48
#define EEPROM_SPEED_STYLE_VALID_ADDR  52
#define EEPROM_SPEED_STYLE_VALID_MARK  0x5C
#define EEPROM_MAC_ADDR                56
#define EEPROM_MAC_VALID_ADDR          57
#define EEPROM_MAC_VALID_MARK          0x3C

/*
   SERIAL CONFIGS
*/
#define SERIAL_BAUDRATE 115200



#endif
