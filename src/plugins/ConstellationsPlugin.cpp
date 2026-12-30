#include "plugins/ConstellationsPlugin.h"

namespace
{
struct ConstellationStar
{
  uint8_t x;
  uint8_t y;
  uint8_t brightness;
  uint8_t phase;
};

struct ConstellationEdge
{
  uint8_t from;
  uint8_t to;
};

struct Constellation
{
  uint8_t worldX;
  const ConstellationStar *stars;
  uint8_t starCount;
  const ConstellationEdge *edges;
  uint8_t edgeCount;
};

constexpr uint8_t kConstellationSpacing = 20;
constexpr unsigned long kSkyPixelDurationMs = 2500UL;

// These are deliberately simplified sky-chart shapes. They preserve each
// constellation's recognizable asterism while fitting the lamp's 16x16 grid.
constexpr ConstellationStar kUrsaMajorStars[] = {{2, 10, 150, 11},
                                                 {5, 9, 125, 67},
                                                 {8, 8, 165, 123},
                                                 {10, 6, 145, 179},
                                                 {12, 4, 185, 235},
                                                 {14, 5, 135, 41},
                                                 {13, 8, 170, 97}};
constexpr ConstellationEdge kUrsaMajorEdges[] =
    {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {6, 3}};

constexpr ConstellationStar kCassiopeiaStars[] = {{2, 5, 130, 17},
                                                  {5, 8, 175, 83},
                                                  {8, 4, 155, 149},
                                                  {11, 7, 185, 215},
                                                  {14, 3, 140, 25}};
constexpr ConstellationEdge kCassiopeiaEdges[] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}};

constexpr ConstellationStar kOrionStars[] = {{8, 2, 105, 7},
                                             {4, 4, 180, 53},
                                             {11, 4, 145, 101},
                                             {6, 8, 155, 151},
                                             {8, 8, 190, 199},
                                             {10, 8, 135, 247},
                                             {5, 13, 165, 39},
                                             {11, 13, 175, 87}};
constexpr ConstellationEdge kOrionEdges[] =
    {{0, 1}, {0, 2}, {1, 3}, {2, 5}, {3, 4}, {4, 5}, {3, 6}, {5, 7}};

constexpr ConstellationStar kLeoStars[] = {{3, 3, 125, 13},
                                           {5, 5, 155, 61},
                                           {4, 8, 135, 109},
                                           {7, 10, 190, 157},
                                           {9, 9, 145, 205},
                                           {13, 7, 165, 253},
                                           {14, 10, 130, 45},
                                           {10, 12, 150, 93}};
constexpr ConstellationEdge kLeoEdges[] =
    {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {6, 7}, {7, 3}};

constexpr ConstellationStar kPegasusStars[] = {{3, 4, 165, 23},
                                               {11, 3, 145, 79},
                                               {12, 11, 180, 135},
                                               {4, 12, 150, 191},
                                               {1, 2, 115, 247},
                                               {14, 1, 125, 47},
                                               {15, 8, 110, 103}};
constexpr ConstellationEdge kPegasusEdges[] =
    {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {0, 4}, {1, 5}, {2, 6}};

constexpr Constellation kConstellations[] = {
    {0 * kConstellationSpacing, kUrsaMajorStars, 7, kUrsaMajorEdges, 7},
    {1 * kConstellationSpacing, kCassiopeiaStars, 5, kCassiopeiaEdges, 4},
    {2 * kConstellationSpacing, kOrionStars, 8, kOrionEdges, 8},
    {3 * kConstellationSpacing, kLeoStars, 8, kLeoEdges, 8},
    {4 * kConstellationSpacing, kPegasusStars, 7, kPegasusEdges, 7},
};

constexpr uint8_t kConstellationCount =
    static_cast<uint8_t>(sizeof(kConstellations) / sizeof(kConstellations[0]));
constexpr uint16_t kSkyWidth = kConstellationCount * kConstellationSpacing;
constexpr uint8_t kBackgroundStarCount = 36;

uint16_t skyViewportX(unsigned long now)
{
  return static_cast<uint16_t>((now / kSkyPixelDurationMs) % kSkyWidth);
}

uint8_t triangleWave(uint8_t phase)
{
  return phase < 128 ? static_cast<uint8_t>(phase * 2U) : static_cast<uint8_t>((255U - phase) * 2U);
}

int wrappedScreenX(uint16_t worldX, uint16_t viewportX)
{
  int screenX = static_cast<int>(worldX) - static_cast<int>(viewportX);
  if (screenX < 0)
  {
    screenX += kSkyWidth;
  }
  return screenX;
}
} // namespace

void ConstellationsPlugin::render(unsigned long now)
{
  Screen.clear();

  // All constellations inhabit one continuous virtual panorama. The matrix
  // is only a viewport into it: no constellation is selected, timed, faded, or
  // swapped. As the viewport advances, one figure leaves while the next one
  // naturally enters. The panorama wraps only after the final constellation.
  const uint16_t viewportX = skyViewportX(now);

  // Populate the whole virtual sky rather than regenerating a background for
  // each figure. Coprime strides distribute stable stars across the panorama.
  const uint8_t slowPhase = static_cast<uint8_t>(now / 96UL);
  for (uint8_t i = 0; i < kBackgroundStarCount; i++)
  {
    const uint16_t worldX = static_cast<uint16_t>((i * 37U + 11U) % kSkyWidth);
    const int screenX = wrappedScreenX(worldX, viewportX);
    if (screenX >= COLS)
    {
      continue;
    }

    const uint8_t y = static_cast<uint8_t>((i * 11U + 3U) % ROWS);
    const uint8_t shimmer = triangleWave(static_cast<uint8_t>(slowPhase + i * 19U));
    const uint8_t brightness = static_cast<uint8_t>(8U + shimmer / 20U);
    Screen.setPixel(screenX, y, 1, brightness);
  }

  for (uint8_t constellationIndex = 0; constellationIndex < kConstellationCount; constellationIndex++)
  {
    const Constellation &constellation = kConstellations[constellationIndex];

    for (uint8_t edgeIndex = 0; edgeIndex < constellation.edgeCount; edgeIndex++)
    {
      const ConstellationEdge &edge = constellation.edges[edgeIndex];
      const ConstellationStar &from = constellation.stars[edge.from];
      const ConstellationStar &to = constellation.stars[edge.to];

      // Consider the panorama copy on either side of the seam. Endpoints stay
      // in the same copy, so a seam can never create a line across the window.
      for (int copy = -1; copy <= 1; copy++)
      {
        const int panoramaOffset = copy * kSkyWidth - viewportX;
        const int fromX = constellation.worldX + from.x + panoramaOffset;
        const int toX = constellation.worldX + to.x + panoramaOffset;
        if ((fromX < 0 && toX < 0) || (fromX >= COLS && toX >= COLS))
        {
          continue;
        }
        Screen.drawLine(fromX, from.y, toX, to.y, 1, 28);
      }
    }

    const uint8_t breathPhase = static_cast<uint8_t>(now / 48UL);
    for (uint8_t starIndex = 0; starIndex < constellation.starCount; starIndex++)
    {
      const ConstellationStar &star = constellation.stars[starIndex];
      const int screenX = wrappedScreenX(constellation.worldX + star.x, viewportX);
      if (screenX >= COLS)
      {
        continue;
      }

      const uint8_t breath = triangleWave(static_cast<uint8_t>(breathPhase + star.phase));
      const uint8_t brightness =
          static_cast<uint8_t>(star.brightness - 24U + (static_cast<uint16_t>(breath) * 24U) / 255U);
      Screen.setPixel(screenX, star.y, 1, brightness);
    }
  }
}

void ConstellationsPlugin::setup()
{
  Screen.clear();
  frameTimer.forceReady();
  Serial.println("[Constellations] Scrolling continuous sky panorama");
}

void ConstellationsPlugin::loop()
{
  const unsigned long now = millis();
  if (frameTimer.isReady(kFrameIntervalMs))
  {
    render(now);
  }
}

void ConstellationsPlugin::teardown()
{
  Screen.clear();
}

const char *ConstellationsPlugin::getName() const
{
  return "Constellations";
}
