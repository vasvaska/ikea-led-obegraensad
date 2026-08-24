#include "plugins/MeteorShowerPlugin.h"

void MeteorShowerPlugin::resetMeteor(Meteor &meteor)
{
  // Start above the panel, choosing x so the 45-degree path is guaranteed to
  // cross the top row. Integer coordinates keep every trail exactly collinear
  // instead of accumulating rounded fractional slopes into zigzags.
  const int8_t lead = static_cast<int8_t>(random(1, 9));
  meteor.y = -lead;
  meteor.x = static_cast<int8_t>(random(-lead, COLS - lead));
}

void MeteorShowerPlugin::setup()
{
  Screen.clear();
  for (uint8_t i = 0; i < kMeteorCount; i++)
  {
    resetMeteor(meteors[i]);
  }
  timer.forceReady();
}

void MeteorShowerPlugin::loop()
{
  if (!timer.isReady(50))
  {
    return;
  }

  Screen.clear();

  for (uint8_t i = 0; i < kMeteorCount; i++)
  {
    Meteor &meteor = meteors[i];
    meteor.x++;
    meteor.y++;

    if (meteor.x - (kTrailLength - 1) >= COLS || meteor.y - (kTrailLength - 1) >= ROWS)
    {
      resetMeteor(meteor);
    }

    for (uint8_t t = 0; t < kTrailLength; t++)
    {
      const int8_t tx = meteor.x - t;
      const int8_t ty = meteor.y - t;
      if (tx >= 0 && tx < COLS && ty >= 0 && ty < ROWS)
      {
        uint8_t brightness = static_cast<uint8_t>(230 - t * 50);
        Screen.setPixel(static_cast<uint8_t>(tx), static_cast<uint8_t>(ty), 1, brightness);
      }
    }
  }
}

const char *MeteorShowerPlugin::getName() const
{
  return "Meteor Shower";
}
