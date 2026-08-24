#pragma once

#include "PluginManager.h"

class FireworkPlugin : public Plugin
{
private:
  enum class State : uint8_t
  {
    Launch,
    Expand,
    Fade,
    Pause
  };

  unsigned long previousMillis = 0;
  static constexpr unsigned long kExpansionFrameMs = 65;
  static constexpr unsigned long kFadeFrameMs = 29;
  static constexpr unsigned long kRocketFrameMs = 60;
  static constexpr unsigned long kPauseMs = 500;
  State state = State::Launch;
  int rocketY = ROWS - 1;
  int rocketX = 0;
  int rocketTargetY = 0;
  int explosionX = 0;
  int explosionY = 0;
  uint8_t explosionRadius = 1;
  uint8_t maxExplosionRadius = 3;
  uint8_t explosionBrightness = 255;

  void drawExplosion(int x, int y, int maxRadius, int brightness);
  void resetRocket();
  bool frameReady(unsigned long currentMillis, unsigned long interval);

public:
  void setup() override;
  void loop() override;
  const char *getName() const override;
};
