#include "plugins/BubblesPlugin.h"
#include <math.h>

void BubblesPlugin::resetBubble(Bubble &bubble)
{
  bubble.x = static_cast<float>(random(0, COLS));
  bubble.y = static_cast<float>(random(0, ROWS));
  bubble.radius = static_cast<float>(random(1, 3));
  bubble.speed = 0.2f + static_cast<float>(random(0, 5)) / 10.0f;
  bubble.brightness = static_cast<uint8_t>(random(120, 255));
}

uint8_t BubblesPlugin::getActiveBubbleCount() const
{
  const uint8_t globalBrightness = Screen.getCurrentBrightness();
  const uint16_t brightnessPercent =
      (static_cast<uint16_t>(globalBrightness) * 100U) / MAX_BRIGHTNESS;

  if (brightnessPercent <= 15U)
  {
    return 3;
  }
  if (brightnessPercent <= 35U)
  {
    return 4;
  }
  if (brightnessPercent <= 65U)
  {
    return 5;
  }
  return kBubbleCount;
}

void BubblesPlugin::setup()
{
  Screen.clear();
  for (uint8_t i = 0; i < kBubbleCount; i++)
  {
    resetBubble(bubbles[i]);
  }
}

void BubblesPlugin::loop()
{
  if (!timer.isReady(80))
  {
    return;
  }

  Screen.clear();

  const uint8_t activeBubbleCount = getActiveBubbleCount();
  for (uint8_t i = 0; i < activeBubbleCount; i++)
  {
    Bubble &bubble = bubbles[i];
    bubble.radius += bubble.speed;
    if (bubble.radius > 10.0f)
    {
      resetBubble(bubble);
    }

    for (uint8_t y = 0; y < ROWS; y++)
    {
      for (uint8_t x = 0; x < COLS; x++)
      {
        float dx = static_cast<float>(x) - bubble.x;
        float dy = static_cast<float>(y) - bubble.y;
        float distance = sqrtf(dx * dx + dy * dy);
        float delta = fabsf(distance - bubble.radius);
        if (delta < 0.6f)
        {
          uint8_t brightness = static_cast<uint8_t>(bubble.brightness * (1.0f - delta / 0.6f));
          // near-black ring edges only shimmer as the radius grows
          if (brightness < MIN_EDGE_BRIGHTNESS)
          {
            continue;
          }
          // keep the brighter ring where two bubbles cross
          brightness = max(brightness, Screen.getBufferIndex(y * COLS + x));
          Screen.setPixel(x, y, 1, brightness);
        }
      }
    }
  }
}

const char *BubblesPlugin::getName() const
{
  return "Bubbles";
}
