#pragma once

// Copy this file to vassecrets.h and fill in the values needed by your build.
// vassecrets.h is ignored by Git and overrides the safe defaults in secrets.h.

#define WIFI_HOSTNAME "ikea-led"
#define WIFI_SSID ""
#define WIFI_PASSWORD ""

#define OTA_USERNAME "admin"
#define OTA_PASSWORD "change-me"

#define MQTT_server ""
#define MQTT_topic ""
#define MQTT_username ""
#define MQTT_password ""
#define MQTT_key ""
#define MQTT_port 8883
inline constexpr const char *adafruit_ca = "";

#define WIENER_LINIEN_URL ""
inline constexpr const char *wiener_linien_ca = "";
