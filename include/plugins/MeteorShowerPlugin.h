#pragma once

#include "PluginManager.h"
#include "timing.h"

class MeteorShowerPlugin : public Plugin
{
private:
  struct Meteor
  {
    int8_t x;
    int8_t y;
  };

  NonBlockingDelay timer;
  static constexpr uint8_t kMeteorCount = 6;
  static constexpr uint8_t kTrailLength = 4;
  Meteor meteors[kMeteorCount];
  bool nextSpawnFromTop = true;

  void resetMeteor(Meteor &meteor);

public:
  void setup() override;
  void loop() override;
  const char *getName() const override;
};
