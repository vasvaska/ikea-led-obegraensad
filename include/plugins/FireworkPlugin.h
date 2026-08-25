#pragma once

#include "PluginManager.h"

#include <array>

class FireworkPlugin : public Plugin
{
private:
  enum class State : uint8_t
  {
    Launch,
    Flash,
    Burst,
    Pause
  };

  struct Spark
  {
    float x = 0.0f;
    float y = 0.0f;
    float previousX = 0.0f;
    float previousY = 0.0f;
    float velocityX = 0.0f;
    float velocityY = 0.0f;
    uint16_t ageMs = 0;
    uint16_t lifetimeMs = 0;
    uint8_t peakBrightness = 255;
  };

  static constexpr size_t kMaxSparks = 30;
  static constexpr unsigned long kRocketFrameMs = 55;
  static constexpr unsigned long kEffectFrameMs = 45;
  static constexpr unsigned long kPauseMs = 450;
  static constexpr uint16_t kFlashDurationMs = 180;

  unsigned long previousMillis = 0;
  State state = State::Launch;
  int rocketY = ROWS - 1;
  int rocketX = 0;
  int rocketTargetY = 0;
  int explosionX = 0;
  int explosionY = 0;
  uint16_t flashAgeMs = 0;
  size_t sparkCount = 0;
  std::array<Spark, kMaxSparks> sparks{};
  std::array<uint8_t, TOTAL_PIXELS> frame{};

  void resetRocket();
  void initialiseBurst();
  void updateBurst(uint16_t elapsedMs);
  void renderLaunch();
  void renderFlash();
  bool renderBurst();
  void clearFrame();
  void plotMax(int x, int y, uint8_t brightness);
  void presentFrame();
  bool frameReady(unsigned long currentMillis, unsigned long interval);

public:
  void setup() override;
  void loop() override;
  const char *getName() const override;
};
