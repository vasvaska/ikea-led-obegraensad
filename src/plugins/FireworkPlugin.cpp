#include "plugins/FireworkPlugin.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float kTwoPi = 6.28318530718f;
constexpr float kGravity = 3.2f;
constexpr float kDragPerFrame = 0.985f;
} // namespace

void FireworkPlugin::clearFrame()
{
  frame.fill(0);
}

void FireworkPlugin::plotMax(int x, int y, uint8_t brightness)
{
  if (x < 0 || x >= COLS || y < 0 || y >= ROWS)
  {
    return;
  }

  uint8_t &pixel = frame[static_cast<size_t>(y * COLS + x)];
  pixel = std::max(pixel, brightness);
}

void FireworkPlugin::presentFrame()
{
  Screen.clear();
  for (size_t index = 0; index < frame.size(); ++index)
  {
    if (frame[index] > 0)
    {
      Screen.setPixelAtIndex(static_cast<uint8_t>(index), 1, frame[index]);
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
}

void FireworkPlugin::resetRocket()
{
  rocketY = ROWS - 1;
  rocketX = random(2, COLS - 2);
  rocketTargetY = random(2, std::max(3, ROWS / 2));
  flashAgeMs = 0;
  sparkCount = 0;
  state = State::Launch;
}

void FireworkPlugin::renderLaunch()
{
  clearFrame();
  plotMax(rocketX, rocketY, 255);
  plotMax(rocketX, rocketY + 1, 105);
  plotMax(rocketX, rocketY + 2, 35);
  presentFrame();
}

void FireworkPlugin::initialiseBurst()
{
  explosionX = rocketX;
  explosionY = rocketY;
  sparkCount = static_cast<size_t>(random(22, static_cast<long>(kMaxSparks + 1)));

  // Keep every side populated, but perturb the directions and speeds enough to
  // avoid the mechanically perfect ring produced by an expanding circle.
  const float angularOffset = static_cast<float>(random(0, 1000)) / 1000.0f * kTwoPi;
  for (size_t i = 0; i < sparkCount; ++i)
  {
    Spark &spark = sparks[i];
    const float evenAngle = kTwoPi * static_cast<float>(i) / static_cast<float>(sparkCount);
    const float jitter = static_cast<float>(random(-170, 171)) / 1000.0f;
    const float angle = angularOffset + evenAngle + jitter;
    const float speed = static_cast<float>(random(40, 78)) / 10.0f;

    spark.x = static_cast<float>(explosionX);
    spark.y = static_cast<float>(explosionY);
    spark.previousX = spark.x;
    spark.previousY = spark.y;
    spark.velocityX = cosf(angle) * speed;
    spark.velocityY = sinf(angle) * speed;
    spark.ageMs = 0;
    spark.lifetimeMs = static_cast<uint16_t>(random(700, 1250));
    spark.peakBrightness = static_cast<uint8_t>(random(190, 256));
  }
}

void FireworkPlugin::renderFlash()
{
  clearFrame();

  const float progress = static_cast<float>(flashAgeMs) / static_cast<float>(kFlashDurationMs);
  const uint8_t core = static_cast<uint8_t>(255.0f * (1.0f - 0.72f * progress));
  const uint8_t halo = static_cast<uint8_t>(170.0f * (1.0f - progress));
  plotMax(explosionX, explosionY, core);
  plotMax(explosionX - 1, explosionY, halo);
  plotMax(explosionX + 1, explosionY, halo);
  plotMax(explosionX, explosionY - 1, halo);
  plotMax(explosionX, explosionY + 1, halo);
  presentFrame();
}

void FireworkPlugin::updateBurst(uint16_t elapsedMs)
{
  const float seconds = static_cast<float>(elapsedMs) / 1000.0f;
  for (size_t i = 0; i < sparkCount; ++i)
  {
    Spark &spark = sparks[i];
    if (spark.ageMs >= spark.lifetimeMs)
    {
      continue;
    }

    spark.previousX = spark.x;
    spark.previousY = spark.y;
    spark.x += spark.velocityX * seconds;
    spark.y += spark.velocityY * seconds;
    spark.velocityX *= kDragPerFrame;
    spark.velocityY = spark.velocityY * kDragPerFrame + kGravity * seconds;
    spark.ageMs = static_cast<uint16_t>(
        std::min<uint32_t>(static_cast<uint32_t>(spark.ageMs) + elapsedMs, spark.lifetimeMs));
  }
}

bool FireworkPlugin::renderBurst()
{
  clearFrame();
  bool anySparkAlive = false;

  for (size_t i = 0; i < sparkCount; ++i)
  {
    const Spark &spark = sparks[i];
    if (spark.ageMs >= spark.lifetimeMs)
    {
      continue;
    }

    anySparkAlive = true;
    const float life = static_cast<float>(spark.ageMs) / static_cast<float>(spark.lifetimeMs);
    float fade = (1.0f - life) * (1.0f - life);

    // Individual embers sputter near the end instead of dimming in lockstep.
    if (life > 0.58f)
    {
      fade *= static_cast<float>(random(45, 101)) / 100.0f;
    }

    const uint8_t brightness = static_cast<uint8_t>(spark.peakBrightness * fade);
    const uint8_t trailBrightness = static_cast<uint8_t>(brightness * 0.28f);
    plotMax(static_cast<int>(lroundf(spark.previousX)),
            static_cast<int>(lroundf(spark.previousY)),
            trailBrightness);
    plotMax(static_cast<int>(lroundf(spark.x)), static_cast<int>(lroundf(spark.y)), brightness);
  }

  presentFrame();
  return anySparkAlive;
}

void FireworkPlugin::loop()
{
  const unsigned long currentMillis = millis();

  switch (state)
  {
  case State::Launch:
    if (frameReady(currentMillis, kRocketFrameMs))
    {
      renderLaunch();
      if (rocketY <= rocketTargetY)
      {
        initialiseBurst();
        // Begin the ignition flash on the apex frame instead of leaving the
        // rocket visibly suspended until the next effect tick.
        renderFlash();
        flashAgeMs = 0;
        state = State::Flash;
      }
      else
      {
        --rocketY;
      }
    }
    break;

  case State::Flash:
    if (frameReady(currentMillis, kEffectFrameMs))
    {
      flashAgeMs = static_cast<uint16_t>(flashAgeMs + kEffectFrameMs);
      if (flashAgeMs >= kFlashDurationMs)
      {
        updateBurst(kEffectFrameMs);
        renderBurst();
        state = State::Burst;
      }
      else
      {
        renderFlash();
      }
    }
    break;

  case State::Burst:
    if (frameReady(currentMillis, kEffectFrameMs))
    {
      updateBurst(kEffectFrameMs);
      if (!renderBurst())
      {
        state = State::Pause;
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
