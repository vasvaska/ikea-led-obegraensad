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
  const char *name;
  const ConstellationStar *stars;
  uint8_t starCount;
  const ConstellationEdge *edges;
  uint8_t edgeCount;
};

constexpr unsigned long kSkyDriftPeriodMs = 60000UL;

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
    {"Ursa Major", kUrsaMajorStars, 7, kUrsaMajorEdges, 7},
    {"Cassiopeia", kCassiopeiaStars, 5, kCassiopeiaEdges, 4},
    {"Orion", kOrionStars, 8, kOrionEdges, 8},
    {"Leo", kLeoStars, 8, kLeoEdges, 8},
    {"Pegasus", kPegasusStars, 7, kPegasusEdges, 7},
};

constexpr uint8_t kConstellationCount =
    static_cast<uint8_t>(sizeof(kConstellations) / sizeof(kConstellations[0]));

uint8_t scaledBrightness(uint8_t brightness, uint8_t opacity)
{
  return static_cast<uint8_t>((static_cast<uint16_t>(brightness) * opacity) / 255U);
}

uint8_t triangleWave(uint8_t phase)
{
  return phase < 128 ? static_cast<uint8_t>(phase * 2U) : static_cast<uint8_t>((255U - phase) * 2U);
}

int horizontalSkyOffset(unsigned long now)
{
  return -static_cast<int>(((now % kSkyDriftPeriodMs) * COLS) / kSkyDriftPeriodMs);
}

int wrapScreenX(int x)
{
  x %= COLS;
  return x < 0 ? x + COLS : x;
}
} // namespace

uint8_t ConstellationsPlugin::sceneOpacity(unsigned long elapsed) const
{
  if (elapsed < kFadeDurationMs)
  {
    return static_cast<uint8_t>((elapsed * 255UL) / kFadeDurationMs);
  }

  const unsigned long fadeOutAt = kSceneDurationMs - kFadeDurationMs;
  if (elapsed > fadeOutAt)
  {
    return static_cast<uint8_t>(((kSceneDurationMs - elapsed) * 255UL) / kFadeDurationMs);
  }

  return 255;
}

void ConstellationsPlugin::advanceScene(unsigned long now)
{
  constellationIndex = static_cast<uint8_t>((constellationIndex + 1U) % kConstellationCount);
  sceneStartedAt = now;
  Serial.printf("[Constellations] Showing %s\n", kConstellations[constellationIndex].name);
}

void ConstellationsPlugin::render(unsigned long now, uint8_t opacity)
{
  Screen.clear();

  // Treat the matrix as a stationary window onto a larger sky. The whole star
  // field drifts sideways by one display width per minute; its vertical
  // coordinates never rotate around the centre of the panel.
  const int skyOffsetX = horizontalSkyOffset(now);

  // A sparse, deterministic background gives the figure some depth without
  // competing with it or producing sudden random flashes. It shares the same
  // horizontal drift as the constellation so the entire field moves together.
  const uint8_t slowPhase = static_cast<uint8_t>(now / 96UL);
  for (uint8_t i = 0; i < 11; i++)
  {
    const uint8_t x = static_cast<uint8_t>((i * 7U + constellationIndex * 3U + 1U) % COLS);
    const uint8_t y = static_cast<uint8_t>((i * 11U + constellationIndex * 5U + 2U) % ROWS);
    const uint8_t shimmer = triangleWave(static_cast<uint8_t>(slowPhase + i * 19U));
    const uint8_t brightness = static_cast<uint8_t>(8U + shimmer / 20U);
    Screen.setPixel(wrapScreenX(static_cast<int>(x) + skyOffsetX),
                    y,
                    1,
                    scaledBrightness(brightness, opacity));
  }

  const Constellation &constellation = kConstellations[constellationIndex];
  const uint8_t lineBrightness = scaledBrightness(28, opacity);
  for (uint8_t i = 0; i < constellation.edgeCount; i++)
  {
    const ConstellationEdge &edge = constellation.edges[i];
    const ConstellationStar &from = constellation.stars[edge.from];
    const ConstellationStar &to = constellation.stars[edge.to];
    // Draw adjacent tiled copies rather than wrapping each endpoint. This lets
    // segments leave one edge and enter the other without drawing a false line
    // across the entire display between two independently wrapped endpoints.
    for (int copy = 0; copy <= 1; copy++)
    {
      const int copyOffset = skyOffsetX + copy * COLS;
      Screen.drawLine(from.x + copyOffset, from.y, to.x + copyOffset, to.y, 1, lineBrightness);
    }
  }

  // Each star breathes on the same slow clock with a different phase. The
  // small modulation keeps the map alive without obvious blinking.
  const uint8_t breathPhase = static_cast<uint8_t>(now / 48UL);
  for (uint8_t i = 0; i < constellation.starCount; i++)
  {
    const ConstellationStar &star = constellation.stars[i];
    const uint8_t breath = triangleWave(static_cast<uint8_t>(breathPhase + star.phase));
    const uint8_t brightness =
        static_cast<uint8_t>(star.brightness - 24U + (static_cast<uint16_t>(breath) * 24U) / 255U);
    Screen.setPixel(wrapScreenX(static_cast<int>(star.x) + skyOffsetX),
                    star.y,
                    1,
                    scaledBrightness(brightness, opacity));
  }
}

void ConstellationsPlugin::setup()
{
  Screen.clear();
  constellationIndex = 0;
  sceneStartedAt = millis();
  frameTimer.forceReady();
  Serial.printf("[Constellations] Showing %s\n", kConstellations[constellationIndex].name);
}

void ConstellationsPlugin::loop()
{
  const unsigned long now = millis();
  unsigned long elapsed = now - sceneStartedAt;
  if (elapsed >= kSceneDurationMs)
  {
    advanceScene(now);
    elapsed = 0;
  }

  if (frameTimer.isReady(kFrameIntervalMs))
  {
    render(now, sceneOpacity(elapsed));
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
