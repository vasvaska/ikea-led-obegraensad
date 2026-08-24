#pragma once

#include "PluginManager.h"
#include "timing.h"

class ConstellationsPlugin : public Plugin
{
private:
  static constexpr unsigned long kSceneDurationMs = 50000UL;
  static constexpr unsigned long kFadeDurationMs = 6000UL;
  static constexpr unsigned long kFrameIntervalMs = 80UL;

  NonBlockingDelay frameTimer;
  uint8_t constellationIndex = 0;
  unsigned long sceneStartedAt = 0;

  uint8_t sceneOpacity(unsigned long elapsed) const;
  void render(unsigned long now, uint8_t opacity);
  void advanceScene(unsigned long now);

public:
  void setup() override;
  void loop() override;
  void teardown() override;
  const char *getName() const override;
};
