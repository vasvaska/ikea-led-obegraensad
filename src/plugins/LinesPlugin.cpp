#include "plugins/LinesPlugin.h"

void LinesPlugin::setup()
{
  this->count = 0;
}

void LinesPlugin::loop()
{
  if (!timer.isReady(200))
    return;

  for (int row = 0; row < ROWS; row++)
  {
    for (uint8_t byteIndex = 0; byteIndex < 2; byteIndex++)
    {
      for (int8_t bit = 7; bit >= 0; bit--)
      {
        const uint8_t col = byteIndex * 8 + (7 - bit);
        Screen.setPixel(col, row, (frames[count][byteIndex] >> bit) & 1U);
      }
    }
  }

  this->count++;
  if (this->count >= sizeof(frames) / sizeof(frames[0]))
  {
    this->count = 0;
  }
}

const char *LinesPlugin::getName() const
{
  return "Lines";
}
