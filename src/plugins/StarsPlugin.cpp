#include "plugins/StarsPlugin.h"

void StarsPlugin::respawnStar(Star &star)
{
  star.x = static_cast<uint8_t>(random(0, COLS));
  star.y = static_cast<uint8_t>(random(0, ROWS));
  star.brightness = 0;
  star.peakBrightness = static_cast<uint8_t>(random(64, 256));
  star.fadeStep = kFadeAmount;
}

void StarsPlugin::setup()
{
  Screen.clear();
  for (Star &star : stars)
  {
    respawnStar(star);
    star.brightness = static_cast<uint8_t>(random(0, star.peakBrightness + 1));
    star.fadeStep = -kFadeAmount;
  }
  timer.forceReady();
}

void StarsPlugin::loop()
{
  if (!timer.isReady(64))
  {
    return;
  }

  for (Star &star : stars)
  {
    if (star.fadeStep > 0)
    {
      const uint16_t nextBrightness = star.brightness + kFadeAmount;
      if (nextBrightness >= star.peakBrightness)
      {
        star.brightness = star.peakBrightness;
        star.fadeStep = -kFadeAmount;
      }
      else
      {
        star.brightness = static_cast<uint8_t>(nextBrightness);
      }
    }
    else if (star.brightness > kFadeAmount)
    {
      star.brightness -= kFadeAmount;
    }
    else
    {
      Screen.setPixel(star.x, star.y, 0);
      respawnStar(star);
    }

    Screen.setPixel(star.x, star.y, 1, star.brightness);
  }
}

void StarsPlugin::teardown()
{
  Screen.clear();
}

const char *StarsPlugin::getName() const
{
  return "Stars";
}
