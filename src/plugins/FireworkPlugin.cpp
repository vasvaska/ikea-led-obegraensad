#include "plugins/FireworkPlugin.h"

void FireworkPlugin::drawExplosion(int x, int y, int maxRadius, int brightness)
{
  for (int i = 0; i < 16; i++)
  {
    for (int j = 0; j < 16; j++)
    {
      int distance = round(sqrt(pow(i - x, 2) + pow(j - y, 2)));
      if (distance <= maxRadius)
      {
        Screen.setPixel(i, j, 1, brightness);
#ifdef ESP32
        vTaskDelay(1);
#else
        yield();
#endif
      }
    }
  }
}

void FireworkPlugin::explode(int x, int y)
{
  int maxRadius = random(3, 6);

  for (int radius = 1; radius <= maxRadius; radius++)
  {
    drawExplosion(x, y, radius, 255);
#ifdef ESP32
    vTaskDelay(pdMS_TO_TICKS(explosionDelay + 5));
#else
    delay(explosionDelay);
#endif
  }

  for (int brightness = 248; brightness >= 0; brightness -= 8)
  {
    drawExplosion(x, y, maxRadius, brightness);
#ifdef ESP32
    vTaskDelay(pdMS_TO_TICKS(fadeDelay + 5));
#else
    delay(fadeDelay);
#endif
  }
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
  rocketLaunched = false;
}

void FireworkPlugin::loop()
{
  unsigned long currentMillis = millis();

  if (!rocketLaunched)
  {
    if (currentMillis - previousMillis >= rocketDelay)
    {
      previousMillis = currentMillis;
      Screen.clear();
      Screen.setPixel(rocketX, rocketY, 1, 255);
      rocketY--;

      if (rocketY <= rocketTargetY)
      {
        rocketLaunched = true;
        explode(rocketX, rocketY);
      }
    }
  }
  else
  {
    if (currentMillis - previousMillis >= explosionDuration)
    {
      resetRocket();
      previousMillis = currentMillis;
    }
  }
}

const char *FireworkPlugin::getName() const
{
  return "Firework";
}
