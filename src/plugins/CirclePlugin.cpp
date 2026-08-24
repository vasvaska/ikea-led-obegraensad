#include "plugins/CirclePlugin.h"

void CirclePlugin::setup()
{
  this->circleStep = 0;
}

void CirclePlugin::loop()
{
  if (!timer.isReady(200))
    return;

  uint16_t pixelIndex = 0;
  for (uint8_t byteIndex = 0; byteIndex < 32; byteIndex++)
  {
    for (int8_t bit = 7; bit >= 0; bit--)
    {
      Screen.setPixelAtIndex(pixelIndex++, (frames[circleStep][byteIndex] >> bit) & 1U);
    }
  }

  this->circleStep++;
  if (this->circleStep >= sizeof(frames) / sizeof(frames[0]))
  {
    this->circleStep = 7;
  }
}

const char *CirclePlugin::getName() const
{
  return "Circle";
}
