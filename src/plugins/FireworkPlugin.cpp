#include "plugins/FireworkPlugin.h"

void FireworkPlugin::drawExplosion(int x, int y, int maxRadius, int brightness)
{
  const int radiusSquared = maxRadius * maxRadius;
  for (int i = 0; i < COLS; i++)
  {
    for (int j = 0; j < ROWS; j++)
    {
      const int dx = i - x;
      const int dy = j - y;
      if (dx * dx + dy * dy <= radiusSquared)
      {
        Screen.setPixel(i, j, 1, brightness);
      }
    }
  }
}

bool FireworkPlugin::frameReady(unsigned long currentMillis, unsigned long interval)
{
  if (currentMillis - previousMillis < interval)
  {
    return false;
  }

  previousMillis = currentMillis;
  return true;
}

void FireworkPlugin::setup()
{
  Screen.clear();
  resetRocket();
  previousMillis = millis();
#ifdef ESP32
  vTaskDelay(pdMS_TO_TICKS(10));
#else
  delay(10);
#endif
}

void FireworkPlugin::resetRocket()
{
  rocketY = ROWS - 1;
  rocketX = random(0, COLS);
  rocketTargetY = random(1, ROWS / 2);
  state = State::Launch;
}

void FireworkPlugin::loop()
{
  const unsigned long currentMillis = millis();

  switch (state)
  {
  case State::Launch:
    if (frameReady(currentMillis, kRocketFrameMs))
    {
      Screen.clear();
      Screen.setPixel(rocketX, rocketY, 1, 255);
      if (rocketY <= rocketTargetY)
      {
        explosionX = rocketX;
        explosionY = rocketY;
        explosionRadius = 1;
        maxExplosionRadius = static_cast<uint8_t>(random(3, 6));
        explosionBrightness = 255;
        state = State::Expand;
      }
      else
      {
        rocketY--;
      }
    }
    break;

  case State::Expand:
    if (frameReady(currentMillis, kExpansionFrameMs))
    {
      Screen.clear();
      drawExplosion(explosionX, explosionY, explosionRadius, explosionBrightness);
      if (explosionRadius >= maxExplosionRadius)
      {
        explosionBrightness = 248;
        state = State::Fade;
      }
      else
      {
        explosionRadius++;
      }
    }
    break;

  case State::Fade:
    if (frameReady(currentMillis, kFadeFrameMs))
    {
      Screen.clear();
      drawExplosion(explosionX, explosionY, maxExplosionRadius, explosionBrightness);
      if (explosionBrightness <= 8)
      {
        Screen.clear();
        state = State::Pause;
      }
      else
      {
        explosionBrightness -= 8;
      }
    }
    break;

  case State::Pause:
    if (frameReady(currentMillis, kPauseMs))
    {
      resetRocket();
    }
    break;
  }
}

const char *FireworkPlugin::getName() const
{
  return "Firework";
}
