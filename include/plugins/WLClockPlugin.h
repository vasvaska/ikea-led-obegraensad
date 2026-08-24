#pragma once

#include "local_config.h"

#if defined(ESP32) && ENABLE_WL_CLOCK

#include "PluginManager.h"
#include "timing.h"
#include <WiFiClientSecure.h>

class WLClockPlugin : public Plugin
{
private:
  WiFiClientSecure *secureClient = nullptr;
  struct tm timeinfo;
  NonBlockingDelay timer;
  int previousMinutes;
  int previousHour;
  std::vector<int> previousHH;
  std::vector<int> previousMM;
  bool previousLeadingZero;
  std::array<int, 2> departures = {-1, -1};
  void fetchDepartures();
  void drawCooldown();

public:
  ~WLClockPlugin() override
  {
    teardown();
  }
  void setup() override;
  void loop() override;
  void teardown() override;
  const char *getName() const override;
};

#endif
