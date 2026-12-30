#include "plugins/MeteorShowerPlugin.h"

void MeteorShowerPlugin::resetMeteor(Meteor &meteor)
{
  // Alternate between the two entry edges so diagonals cover the whole panel,
  // including paths that begin below the top-left-to-bottom-right diagonal.
  // Integer coordinates keep every trail exactly collinear and prevent the
  // old rounded-slope zigzag from returning during long runs.
  const int8_t lead = static_cast<int8_t>(random(1, 9));
  if (nextSpawnFromTop)
  {
    const int8_t entryX = static_cast<int8_t>(random(0, COLS));
    meteor.x = entryX - lead;
    meteor.y = -lead;
  }
  else
  {
    const int8_t entryY = static_cast<int8_t>(random(0, ROWS));
    meteor.x = -lead;
    meteor.y = entryY - lead;
  }
  nextSpawnFromTop = !nextSpawnFromTop;
}

void MeteorShowerPlugin::setup()
{
  Screen.clear();
  nextSpawnFromTop = true;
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
        // a dimmer tail point can round onto a brighter pixel, keep the brighter one
        uint8_t brightness = static_cast<uint8_t>(230 - t * 50);
        brightness = max(brightness, Screen.getBufferIndex(ty * COLS + tx));
        Screen.setPixel(static_cast<uint8_t>(tx), static_cast<uint8_t>(ty), 1, brightness);
      }
    }
  }
}

const char *MeteorShowerPlugin::getName() const
{
  return "Meteor Shower";
}
