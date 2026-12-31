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
  Spectrum = 3,
  Count
};

// Everything the extra styles need besides the overall amplitude: a kick
// detector, a longer amplitude history and a small spectrum. It has no hardware
// access, so it can be tested on a computer.
class AudioWaveStyles
{
public:
  static constexpr int SIZE = 16;
  static constexpr int PIXELS = SIZE * SIZE;
  static constexpr int HISTORY = 32;
  static constexpr int FFT_SIZE = 1024; // 43 Hz per bin at 44.1 kHz
  static constexpr int BARS = SIZE;
  static constexpr float SAMPLE_RATE = 44100.0f;

  AudioWaveStyles()
  {
    for (int i = 0; i < FFT_SIZE; ++i)
      window_[i] = 0.5f - 0.5f * std::cos(2.0f * PI_F * i / FFT_SIZE);
    for (int i = 0; i < FFT_SIZE / 2; ++i)
    {
      cos_[i] = std::cos(2.0f * PI_F * i / FFT_SIZE);
      sin_[i] = std::sin(2.0f * PI_F * i / FFT_SIZE);
    }
    // Sixteen logarithmic bands from 60 Hz to 11 kHz
    for (int i = 0; i <= BARS; ++i)
      edges_[i] = 60.0f * std::pow(11000.0f / 60.0f, static_cast<float>(i) / BARS) * FFT_SIZE /
                  SAMPLE_RATE;
    reset();
  }

  void reset()
  {
    std::memset(ring_, 0, sizeof(ring_));
    std::memset(history_, 0, sizeof(history_));
    std::memset(bars_, 0, sizeof(bars_));
    std::memset(caps_, 0, sizeof(caps_));
    std::memset(capHold_, 0, sizeof(capHold_));
    for (Ring& ring : rings_)
      ring.strength = 0.0f;
    ringPos_ = 0;
    dcIn_ = dcOut_ = low1_ = low2_ = bassPower_ = 0.0f;
    bassCount_ = 0;
    bassEnvelope_ = bassPeak_ = bassAverage_ = ampAverage_ = 0.0f;
    sinceBeat_ = 1.0f;
    pendingBeat_ = 0.0f;
    beats_ = 0;
    presence_ = 0.0f;
    haveBands_ = false;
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
      ring_[ringPos_] = dcOut_;
      ringPos_ = (ringPos_ + 1) % FFT_SIZE;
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
  // Only the spectrum pays for a Fourier transform.
  void frame(AudioWaveStyle style, float amplitude, float dt)
  {
    std::memmove(&history_[1], &history_[0], (HISTORY - 1) * sizeof(float));
    history_[0] = clamp01(amplitude);
    presence_ = std::max(history_[0], follow(presence_, 0.0f, dt, 0.5f));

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

    if (style == AudioWaveStyle::Spectrum)
      updateBars_(dt);
    else
      haveBands_ = false; // learn afresh next time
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
    else if (style == AudioWaveStyle::Spectrum)
      renderSpectrum_(out);
  }

  uint32_t beats() const
  {
    return beats_;
  }
  float bar(int index) const
  {
    return bars_[index];
  }

private:
  static constexpr float PI_F = 3.14159265f;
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

  void renderSpectrum_(uint8_t* out) const
  {
    for (int x = 0; x < BARS; ++x)
    {
      for (int up = 0; up < SIZE; ++up)
      {
        const float coverage = clamp01(bars_[x] - up);
        if (coverage > 0.0f)
          out[(SIZE - 1 - up) * SIZE + x] = toByte(coverage * (0.08f + 0.32f * up / (SIZE - 1)));
      }
      if (caps_[x] > 0.5f)
        out[(SIZE - 1 - std::min(SIZE - 1, static_cast<int>(std::lround(caps_[x])))) * SIZE + x] =
            toByte(0.95f);
    }
  }

  void updateBars_(float dt)
  {
    float level[BARS];
    float loudest = -200.0f;
    measureBands_(level);
    if (!haveBands_)
    {
      for (int i = 0; i < BARS; ++i)
        floor_[i] = peak_[i] = level[i];
      haveBands_ = true;
    }
    // A small microphone hears bands very unequally and adds its own hiss, so
    // each band learns its own background and its own loud level.
    for (int i = 0; i < BARS; ++i)
    {
      floor_[i] = follow(floor_[i], level[i], dt, level[i] < floor_[i] ? 0.4f : 12.0f);
      peak_[i] = std::max(level[i], follow(peak_[i], floor_[i], dt, 8.0f));
      loudest = std::max(loudest, peak_[i]);
    }
    const float gate = std::min(1.0f, presence_ * 5.0f);
    for (int i = 0; i < BARS; ++i)
    {
      // Bands far below the loudest stay short instead of being blown up
      const float base = floor_[i] + 7.0f;
      const float top = std::max({peak_[i], base + 12.0f, loudest - 30.0f});
      const float target = (SIZE - 1) * gate * clamp01((level[i] - base) / (top - base));
      bars_[i] = std::max(target, bars_[i] - 1.1f);
      if (bars_[i] >= caps_[i])
      {
        caps_[i] = bars_[i];
        capHold_[i] = 9;
      }
      else if (capHold_[i] > 0)
        --capHold_[i];
      else
        caps_[i] = std::max(0.0f, caps_[i] - 0.35f);
    }
  }

  // Mean power per band in dB, from the latest 23 ms
  void measureBands_(float* level)
  {
    for (int i = 0, j = 0; i < FFT_SIZE; ++i)
    {
      re_[j] = ring_[(ringPos_ + i) % FFT_SIZE] * window_[i];
      im_[j] = 0.0f;
      int bit = FFT_SIZE >> 1;
      for (; j & bit; bit >>= 1)
        j ^= bit;
      j |= bit;
    }
    for (int size = 2; size <= FFT_SIZE; size *= 2)
    {
      const int half = size / 2, stride = FFT_SIZE / size;
      for (int start = 0; start < FFT_SIZE; start += size)
      {
        for (int k = 0; k < half; ++k)
        {
          const float c = cos_[k * stride], s = -sin_[k * stride];
          const int a = start + k, b = a + half;
          const float re = re_[b] * c - im_[b] * s, im = re_[b] * s + im_[b] * c;
          re_[b] = re_[a] - re;
          im_[b] = im_[a] - im;
          re_[a] += re;
          im_[a] += im;
        }
      }
    }
    for (int i = 0; i < BARS; ++i)
    {
      // Bands narrower than a bin still get the nearest one
      const int first = std::max(1, static_cast<int>(std::lround(edges_[i])));
      const int last =
          std::min(FFT_SIZE / 2 - 1, std::max(first, static_cast<int>(std::lround(edges_[i + 1])) - 1));
      float power = 0.0f;
      for (int k = first; k <= last; ++k)
        power += re_[k] * re_[k] + im_[k] * im_[k];
      level[i] = 10.0f * std::log10(power / (last - first + 1) + 1e-9f);
    }
  }

  float window_[FFT_SIZE], cos_[FFT_SIZE / 2], sin_[FFT_SIZE / 2];
  float ring_[FFT_SIZE], re_[FFT_SIZE], im_[FFT_SIZE];
  float edges_[BARS + 1];
  float history_[HISTORY]; // newest first
  float bars_[BARS], caps_[BARS], floor_[BARS] = {}, peak_[BARS] = {};
  uint8_t capHold_[BARS];
  Ring rings_[4];
  int ringPos_, bassCount_;
  float dcIn_, dcOut_, low1_, low2_, bassPower_;
  float bassEnvelope_, bassPeak_, bassAverage_, ampAverage_;
  float sinceBeat_, pendingBeat_, presence_;
  uint32_t beats_;
  bool haveBands_;
};
