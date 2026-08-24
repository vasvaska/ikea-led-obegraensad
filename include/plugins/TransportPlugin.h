#pragma once

#if defined(ESP32)

#include "PluginManager.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

class TransportPlugin : public Plugin
{
private:
  static const int RBL_ID = 2161;
  static const unsigned long UPDATE_INTERVAL_MS = 35000;
  unsigned long lastUpdate = 0;
  std::vector<int> timetodep;
  bool hasCachedData = false;

  HTTPClient http;
#ifdef ESP32
  WiFiClientSecure *secureClient = nullptr;
#endif

public:
  ~TransportPlugin()
  {
#ifdef ESP32
    if (secureClient != nullptr)
    {
      delete secureClient;
      secureClient = nullptr;
    }
#endif
  }

  void setup() override;
  void loop() override;
  void teardown() override;
  const char *getName() const override;

private:
  void fetchDepartures();
};

#endif
