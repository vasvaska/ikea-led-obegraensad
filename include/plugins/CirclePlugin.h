#pragma once

#include "PluginManager.h"
#include "timing.h"

class CirclePlugin : public Plugin
{
private:
  static constexpr unsigned long kFrameIntervalMs = 45;
  static constexpr float kExpansionPerFrame = 0.24f;
  static constexpr float kHalfThickness = 1.75f;

  float radius = 0.0f;
  NonBlockingDelay timer;

  void renderCircle();

public:
  void setup() override;
  void loop() override;
  const char *getName() const override;
};
