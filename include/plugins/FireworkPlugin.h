#pragma once

#include "PluginManager.h"

class FireworkPlugin : public Plugin
{
private:
  unsigned long previousMillis = 0;
  static constexpr unsigned long explosionDelay = 60;
  static constexpr unsigned long fadeDelay = 24;
  static constexpr unsigned long rocketDelay = 60;
  static constexpr unsigned long explosionDuration = 500;
  int rocketY = ROWS - 1;
  int rocketX = 0;
  int rocketTargetY = 0;
  bool rocketLaunched = false;

  void drawExplosion(int x, int y, int maxRadius, int brightness);
  void explode(int x, int y);
  void resetRocket();

public:
  void setup() override;
  void loop() override;
  const char *getName() const override;
};
