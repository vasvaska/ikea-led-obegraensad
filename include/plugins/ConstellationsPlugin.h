#pragma once

#include "PluginManager.h"
#include "timing.h"

class ConstellationsPlugin : public Plugin
{
private:
  static constexpr unsigned long kFrameIntervalMs = 80UL;

  NonBlockingDelay frameTimer;

  void render(unsigned long now);

public:
  void setup() override;
  void loop() override;
  void teardown() override;
  const char *getName() const override;
};
