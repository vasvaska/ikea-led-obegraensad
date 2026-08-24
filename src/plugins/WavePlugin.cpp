#include "plugins/WavePlugin.h"
#include <math.h>

namespace
{
constexpr uint8_t kLowBrightnessThreshold =
    static_cast<uint8_t>((static_cast<uint16_t>(MAX_BRIGHTNESS) * 4U + 99U) / 100U);

uint8_t waveBrightness(float combined, uint8_t globalBrightness)
{
  float normalized = (combined + 1.0F) * 0.5F;

  if (globalBrightness < kLowBrightnessThreshold)
  {
    // Below 4%, the display has only a handful of physical PWM levels. Expand
    // the useful part of the wave across their full range and make its troughs
    // truly black instead of letting the renderer lift every pixel to level 1.
    normalized = (normalized - 0.28F) / 0.62F;
    if (normalized <= 0.0F)
    {
      return 0;
    }
    if (normalized >= 1.0F)
    {
      return MAX_BRIGHTNESS;
    }

    // Smoothstep retains a flowing gradient while increasing separation near
    // the dark and bright ends of the severely quantized range.
    normalized = normalized * normalized * (3.0F - 2.0F * normalized);
  }

  return static_cast<uint8_t>(normalized * MAX_BRIGHTNESS + 0.5F);
}
} // namespace

void WavePlugin::setup()
{
  Screen.clear();
  phase = 0;
  waveSpeed = 0.2;
}

void WavePlugin::loop()
{
  if (!timer.isReady(50))
  {
    return;
  }

  const uint8_t globalBrightness = Screen.getCurrentBrightness();

  // Generate wave pattern
  for (uint8_t y = 0; y < HEIGHT; y++)
  {
    for (uint8_t x = 0; x < WIDTH; x++)
    {
      // Create multiple overlapping waves
      float wave1 = sin(x * 0.5 + phase);
      float wave2 = sin(y * 0.4 + phase * 1.3);
      float wave3 = cos((x + y) * 0.3 - phase * 0.8);

      // Combine waves
      float combined = (wave1 + wave2 + wave3) / 3.0;

      const uint8_t brightness = waveBrightness(combined, globalBrightness);

      Screen.setPixel(x, y, 1, brightness);
    }
  }

  phase += waveSpeed;
  if (phase > 2 * PI * 100)
    phase -= 2 * PI * 100;
}

const char *WavePlugin::getName() const
{
  return "Wave";
}
