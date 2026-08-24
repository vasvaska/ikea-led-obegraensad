#pragma once

#include "PluginManager.h"
#include "timing.h"

struct Star
{
  uint8_t x;
  uint8_t y;
  uint8_t brightness;
  uint8_t peakBrightness;
  int8_t fadeStep;
};
class StarsPlugin : public Plugin
{
private:
  static constexpr uint8_t kStarCount = 25;
  static constexpr uint8_t kFadeAmount = 8;
  NonBlockingDelay timer;
  Star stars[kStarCount];

  void respawnStar(Star &star);

public:
  void setup() override;
  void loop() override;
  void teardown() override;
  const char *getName() const override;
};
