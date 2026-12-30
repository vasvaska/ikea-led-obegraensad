#pragma once

#include <Arduino.h>

// disable if you do not want to have online functionality
#define ENABLE_SERVER
#define ENABLE_STORAGE

// The ESP32 variants keep their SPI flash on different pins, so the generic
// assignment further down is not usable everywhere. On the C3 the flash sits
// on GPIO12-17 (HD/WP/CS0/CLK/MOSI/MISO) and nothing above GPIO21 exists; on
// the S3 it occupies GPIO26-37. Driving any of those pins cuts the CPU off
// from the flash it executes from.
#if defined(CONFIG_IDF_TARGET_ESP32C3)
// Free pins on the C3: GPIO2/8/9 are strapping, 18/19 native USB, 20/21 UART0.
#define PIN_ENABLE 3
#define PIN_DATA 4
#define PIN_CLOCK 5
#define PIN_LATCH 6
#define PIN_BUTTON 7
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
// Custom Xiao wiring leaves GPIO4/5/6 available for the I2S microphone.
#define PIN_ENABLE 2
#define PIN_DATA 9
#define PIN_CLOCK 7
#define PIN_LATCH 44
#define PIN_BUTTON 8
#elif defined(ESP32)
#define PIN_ENABLE 26
#define PIN_DATA 27
#define PIN_CLOCK 14
#define PIN_LATCH 12
#define PIN_BUTTON 16
#endif

#ifdef ESP8266
#define PIN_ENABLE 16
#define PIN_DATA 13
#define PIN_CLOCK 14
#define PIN_LATCH 0
#define PIN_BUTTON 2
#endif

// Definitions for I2S microphone (INMP441-currently | MS6420 in the future)
#define AUDIO_WAVE_PIN_WS 4  // WordSelect
#define AUDIO_WAVE_PIN_SCK 5 // SerialClock
#define AUDIO_WAVE_PIN_SD 6  // SerialData
#define I2S_PORT I2S_NUM_0   // I2S port number
//

// disable if you do not want to use the internal storage
// https://randomnerdtutorials.com/esp32-save-data-permanently-preferences/
// timer1 on esp8266 is not compatible with flash file system reads
#ifndef ESP8266
#define ENABLE_STORAGE
#endif

#ifdef ENABLE_SERVER
// MQTT client with Home Assistant discovery, the broker is set in the Web GUI
// (Settings → MQTT / Home Assistant). Remove to save flash and RAM.
#define ENABLE_MQTT
#endif

#ifdef ENABLE_SERVER
// https://github.com/nayarsystems/posix_tz_db/blob/master/zones.json
#define NTP_SERVER "de.pool.ntp.org"
#define TZ_INFO "CET-1CEST,M3.5.0,M10.5.0/3"
#endif

#define COLS 16
#define ROWS 16

// Display constants
constexpr uint8_t MAX_BRIGHTNESS = 255;
// moving shapes sampled onto the grid make near-black edge pixels blink, plugins
// skip values below this for such edges
constexpr uint8_t MIN_EDGE_BRIGHTNESS = 16;
constexpr uint16_t TOTAL_PIXELS = ROWS * COLS;

// set your city or coords (https://github.com/chubin/wttr.in)
#define WEATHER_LOCATION "Vienna"

// name of WiFi created by the device if no known WiFi is available
#define WIFI_MANAGER_SSID "IKEA"

// hold the button this long while powering on to reset the stored WiFi
#define WIFI_RESET_HOLD_MS 5000

// override the DNS servers from DHCP (IP stays on DHCP), ESP32 only. Off here,
// so the lamp keeps using the router's DNS and local host names resolve.
// #define DNS_OVERRIDE_1 "8.8.8.8"
// #define DNS_OVERRIDE_2 "8.8.4.4"

// use ALL of the following to use static IP config
/*
#define IP_ADDRESS "192.168.0.250"
#define SUBNET "255.255.255.0"
#define DNS1 "1.1.1.1"
#define DNS2 "8.8.8.8"
#define GWY "192.168.0.1"
*/

// ---------------

enum SYSTEM_STATUS
{
  NONE,
  WSBINARY,
  UPDATE,
  LOADING,
};

extern volatile SYSTEM_STATUS currentStatus;
