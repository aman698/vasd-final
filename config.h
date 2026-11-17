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
 */
 
#define DISPLAYS_ACROSS 2              
#define DISPLAYS_DOWN 2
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
byte SERVER_MAC[] = {
  0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED
};
const int ip_array[4] = {192, 168, 98, 167};
const int gateway_array[4] = {192, 168, 98, 1};
const int subnet_array[4] = {255, 255, 255, 0};
const int dns_array[4] = {192, 168, 98, 1};


/*
   EEPROM - only the MCU IP is stored (bytes 0-3). A hard reset erases all
   EEPROM_SIZE bytes.
*/
#define EEPROM_SIZE                    64
#define EEPROM_IP_ADDR                 0

/*
   SERIAL CONFIGS
*/
#define SERIAL_BAUDRATE 115200



#endif
