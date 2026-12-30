#pragma once

#include <Arduino.h>

// Local deployments can override these defaults in an ignored
// include/vassecrets.h file. Clean checkouts and CI use safe defaults.
#if !defined(FORCE_DEFAULT_CONFIG) && __has_include("vassecrets.h")
#include "vassecrets.h"
#define HAS_LOCAL_VAS_CONFIG 1
#else
#define HAS_LOCAL_VAS_CONFIG 0
#endif

#include "secrets.h"

#if HAS_LOCAL_VAS_CONFIG && defined(ESP32)
#define ENABLE_ADAFRUIT_MQTT 1
#else
#define ENABLE_ADAFRUIT_MQTT 0
#endif

#if HAS_LOCAL_VAS_CONFIG && defined(ESP32)
#define ENABLE_WL_CLOCK 1
#else
#define ENABLE_WL_CLOCK 0
#endif

#if !HAS_LOCAL_VAS_CONFIG
#define MQTT_server ""
#define MQTT_topic ""
#define MQTT_username ""
#define MQTT_password ""
#define MQTT_key ""
#define MQTT_port 8883
#define WIENER_LINIEN_URL ""

inline constexpr const char *wiener_linien_ca = "";
inline constexpr const char *adafruit_ca = "";
#endif
