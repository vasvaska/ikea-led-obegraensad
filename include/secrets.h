#pragma once

#ifndef WIFI_HOSTNAME
#define WIFI_HOSTNAME "ikea-led"
#endif

#ifdef ESP8266
#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif
#endif

#ifndef OTA_USERNAME
#define OTA_USERNAME "admin"
#endif

#ifndef OTA_PASSWORD
#define OTA_PASSWORD "ikea-led-wall"
#endif
