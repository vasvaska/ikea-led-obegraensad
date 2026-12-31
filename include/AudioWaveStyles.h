#pragma once

#include "AudioWaveEnvelope.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

// The ways Audio Wave can draw the same levelled sound. Values are saved on
// the lamp, so keep their order.
enum class AudioWaveStyle : uint8_t
{
  Wave = 0,
  Ripples = 1,
  CentreOut = 2,
  Count
};

// Everything the extra styles need besides the overall amplitude: a kick
// detector and a longer amplitude history. It has no hardware access, so it can
// be tested on a computer.
class AudioWaveStyles
{
public:
  static constexpr int SIZE = 16;
  static constexpr int PIXELS = SIZE * SIZE;
  static constexpr int HISTORY = 32;

  AudioWaveStyles()
  {
    reset();
  }

  void reset()
  {
    std::memset(history_, 0, sizeof(history_));
    for (Ring& ring : rings_)
      ring.strength = 0.0f;
    dcIn_ = dcOut_ = low1_ = low2_ = bassPower_ = 0.0f;
    bassCount_ = 0;
    bassEnvelope_ = bassPeak_ = bassAverage_ = ampAverage_ = 0.0f;
    sinceBeat_ = 1.0f;
    pendingBeat_ = 0.0f;
    beats_ = 0;
  }

  // Every microphone sample, in order. The high-pass runs on across blocks, so
  // it keeps the bass that removing the mean of each short block would lose.
  void feed(const int32_t* samples, int count)
  {
    for (int i = 0; i < count; ++i)
    {
      const float in = samples[i] * (1.0f / 8388608.0f);
      dcOut_ = in - dcIn_ + 0.99715f * dcOut_; // 20 Hz
      dcIn_ = in;
      low1_ += 0.01975f * (dcOut_ - low1_); // two poles at 140 Hz
      low2_ += 0.01975f * (low1_ - low2_);
      bassPower_ += low2_ * low2_;
    }
    bassCount_ += count;
  }

  // Once per processed block, with the levelled amplitude (0 to 1) and the
  // loudness the levelling currently treats as loud.
  void update(float amplitude, float reference, float dt)
  {
    if (bassCount_ == 0 || !(dt > 0.0f))
      return;
    const float bass = std::sqrt(bassPower_ / bassCount_);
    bassPower_ = 0.0f;
    bassCount_ = 0;
    if (!std::isfinite(bass) || !std::isfinite(amplitude))
    {
      dcIn_ = dcOut_ = low1_ = low2_ = 0.0f;
      return;
    }

    bassEnvelope_ = follow(bassEnvelope_, bass, dt, bass > bassEnvelope_ ? 0.006f : 0.09f);
    bassPeak_ = std::max(
        {bassEnvelope_, follow(bassPeak_, 0.0f, dt, 4.0f), reference * 0.3f, 0.05f});
    const float level = clamp01((bassEnvelope_ / bassPeak_ - 0.12f) / 0.88f);

    // A beat is a jump above the last fifth of a second. Bass finds kicks;
    // overall loudness covers music, and speakers, without much bass.
    sinceBeat_ = std::min(1.0f, sinceBeat_ + dt);
    const bool kick = level > 0.35f && level > bassAverage_ * 1.35f;
    const bool hit = amplitude > 0.45f && amplitude > ampAverage_ * 1.6f;
    if ((kick || hit) && amplitude > 0.15f && sinceBeat_ > 0.2f)
    {
      pendingBeat_ = std::max(kick ? level : 0.0f, hit ? amplitude : 0.0f);
      sinceBeat_ = 0.0f;
      ++beats_;
    }
    bassAverage_ = follow(bassAverage_, level, dt, 0.18f);
    ampAverage_ = follow(ampAverage_, amplitude, dt, 0.18f);
  }

  // Advances one frame. Runs for every style, so that switching is seamless.
  void frame(float amplitude)
  {
    std::memmove(&history_[1], &history_[0], (HISTORY - 1) * sizeof(float));
    history_[0] = clamp01(amplitude);

    for (Ring& ring : rings_)
    {
      ring.radius += RIPPLE_SPEED;
      if (ring.radius > 13.0f)
        ring.strength = 0.0f;
    }
    if (pendingBeat_ > 0.0f)
    {
      // Reuse the ring that has travelled furthest; unused ones count as gone
      Ring* slot = &rings_[0];
      for (Ring& ring : rings_)
        if (slot->strength > 0.0f && (ring.strength == 0.0f || ring.radius > slot->radius))
          slot = &ring;
      slot->radius = 0.5f;
      slot->strength = 0.45f + 0.55f * pendingBeat_;
      pendingBeat_ = 0.0f;
    }
  }

  void render(AudioWaveStyle style,
              float gradient,
              float contrast,
              uint8_t maxBrightness,
              uint8_t out[PIXELS]) const
  {
    // Same rule as the wave: soften the contrast as the panel is dimmed.
    const float softened = contrast * std::sqrt(maxBrightness / 255.0f);
    std::memset(out, 0, PIXELS);
    if (style == AudioWaveStyle::Ripples)
      renderRipples_(gradient, softened, out);
    else if (style == AudioWaveStyle::CentreOut)
      renderCentreOut_(gradient, softened, out);
  }

  uint32_t beats() const
  {
    return beats_;
  }

private:
  static constexpr float RIPPLE_SPEED = 0.52f; // pixels per frame, 15 a second

  struct Ring
  {
    float radius = 0.0f;
    float strength = 0.0f;
  };

  static float clamp01(float value)
  {
    return std::max(0.0f, std::min(1.0f, value));
  }
  static float follow(float current, float target, float dt, float tau)
  {
    return current + (target - current) * (1.0f - std::exp(-dt / tau));
  }
  static uint8_t toByte(float value)
  {
    return static_cast<uint8_t>(std::lround(255.0f * clamp01(value)));
  }

  // Loudness leaves the centre as a round gradient: each radius shows the
  // amplitude from the moment it was at the centre. Beats ride on it as rings,
  // moving at the same speed.
  void renderRipples_(float gradient, float contrast, uint8_t* out) const
  {
    const float energyPower = 1.1f + 0.6f * contrast;
    for (int y = 0; y < SIZE / 2; ++y)
    {
      for (int x = y; x < SIZE / 2; ++x)
      {
        const float dx = 7.5f - x, dy = 7.5f - y;
        const float radius = std::sqrt(dx * dx + dy * dy);
        const float age = std::max(0.0f, radius - 0.7f) / RIPPLE_SPEED;
        const int index = std::min(HISTORY - 2, static_cast<int>(age));
        const float part = std::min(1.0f, age - index);
        const float amp = history_[index] * (1.0f - part) + history_[index + 1] * part;
        const float edge = 1.0f - radius / 12.0f;
        float value = 0.9f * std::pow(amp, energyPower) * std::pow(edge, gradient);
        for (const Ring& ring : rings_)
        {
          if (ring.strength <= 0.0f)
            continue;
          const float distance = (radius - ring.radius) / 0.75f;
          if (std::fabs(distance) < 2.2f)
            value = std::max(value,
                             ring.strength * std::exp(-distance * distance) *
                                 std::pow(1.0f - ring.radius / 14.0f, 1.3f));
        }
        // Eight-fold symmetry: compute an eighth, mirror the rest
        const uint8_t v = toByte(value);
        const int mx = SIZE - 1 - x, my = SIZE - 1 - y;
        out[y * SIZE + x] = out[y * SIZE + mx] = out[my * SIZE + x] = out[my * SIZE + mx] = v;
        out[x * SIZE + y] = out[x * SIZE + my] = out[mx * SIZE + y] = out[mx * SIZE + my] = v;
      }
    }
  }

  // The wave, opening from the middle to both sides at half the speed. Columns
  // fade towards their own tips, so loud beats reach the frame.
  void renderCentreOut_(float gradient, float contrast, uint8_t* out) const
  {
    constexpr int HALF = SIZE / 2;
    for (int col = 0; col < HALF; ++col)
    {
      const float amp =
          std::max(history_[2 * col], history_[2 * col + 1]) * (1.0f - 0.06f * col);
      const float height = std::min(static_cast<float>(HALF), amp * 10.5f);
      if (height <= 0.0f)
        continue;
      const float energy = std::min(1.0f, 0.12f + 1.05f * std::pow(height / HALF, contrast));
      for (int row = 0; row < HALF; ++row)
      {
        const float coverage = clamp01(height - row);
        if (coverage <= 0.0f)
          break;
        const float falloff = std::pow(1.0f - 0.85f * std::min(1.0f, row / height), 0.5f * gradient);
        const uint8_t v = toByte(energy * coverage * falloff * (1.0f - 0.07f * col));
        for (const int x : {HALF - 1 - col, HALF + col})
          out[(HALF - 1 - row) * SIZE + x] = out[(HALF + row) * SIZE + x] = v;
      }
    }
  }

  float history_[HISTORY]; // newest first
  Ring rings_[4];
  int bassCount_;
  float dcIn_, dcOut_, low1_, low2_, bassPower_;
  float bassEnvelope_, bassPeak_, bassAverage_, ampAverage_;
  float sinceBeat_, pendingBeat_;
  uint32_t beats_;
};
