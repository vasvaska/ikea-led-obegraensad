#include "plugins/CirclePlugin.h"

#include <cmath>

void CirclePlugin::setup()
{
  radius = 0.0f;
  Screen.clear();
  renderCircle();
}

void CirclePlugin::renderCircle()
{
  constexpr float centerX = static_cast<float>(COLS - 1) * 0.5f;
  constexpr float centerY = static_cast<float>(ROWS - 1) * 0.5f;

  Screen.clear();
  for (uint8_t y = 0; y < ROWS; ++y)
  {
    for (uint8_t x = 0; x < COLS; ++x)
    {
      const float dx = static_cast<float>(x) - centerX;
      const float dy = static_cast<float>(y) - centerY;
      const float distance = sqrtf(dx * dx + dy * dy);
      const float distanceFromRing = fabsf(distance - radius);

      if (distanceFromRing >= kHalfThickness)
      {
        continue;
      }

      // Smoothstep makes the centre of the ring bright while both faces of
      // its thickness fade softly, avoiding visible bands as it crosses the
      // discrete LED grid.
      const float linearProfile = 1.0f - distanceFromRing / kHalfThickness;
      const float smoothProfile = linearProfile * linearProfile * (3.0f - 2.0f * linearProfile);
      const uint8_t brightness =
          static_cast<uint8_t>(smoothProfile * static_cast<float>(MAX_BRIGHTNESS) + 0.5f);
      Screen.setPixel(x, y, 1, brightness);
    }
  }
}

void CirclePlugin::loop()
{
  if (!timer.isReady(kFrameIntervalMs))
  {
    return;
  }

  constexpr float centerX = static_cast<float>(COLS - 1) * 0.5f;
  constexpr float centerY = static_cast<float>(ROWS - 1) * 0.5f;
  const float cornerRadius = sqrtf(centerX * centerX + centerY * centerY);

  radius += kExpansionPerFrame;
  if (radius > cornerRadius + kHalfThickness)
  {
    radius = 0.0f;
  }

  renderCircle();
}

const char *CirclePlugin::getName() const
{
  return "Circle";
}
