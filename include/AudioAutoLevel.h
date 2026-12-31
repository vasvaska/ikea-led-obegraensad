#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Fast beat envelope with a separate, hysteretic volume controller. The
// controller holds gain through ordinary beats and only accepts sustained
// changes in the one-second RMS-energy estimate.
class AudioAutoLevel
{
public:
  void reset()
  {
    count_ = next_ = changes_ = 0;
    bucketTime_ = bucketPower_ = floor_ = reference_ = output_ = shown_ = 0.0f;
    baseline_ = windowRMS_ = targetFloor_ = targetReference_ = 0.0f;
    aboveTime_ = belowTime_ = steadyTime_ = 0.0f;
  }

  float process(float rms, float seconds)
  {
    if (!std::isfinite(rms) || rms < 0.0f || !std::isfinite(seconds) || seconds <= 0.0f)
      return shown_;
    const float power = rms * rms;
    if (!std::isfinite(power))
      return shown_;
    const float dt = std::min(seconds, 0.1f);
    float remaining = dt;
    while (remaining > 0.000001f)
    {
      const float step = std::min(remaining, BUCKET_SECONDS - bucketTime_);
      bucketPower_ += power * step;
      bucketTime_ += step;
      remaining -= step;
      if (bucketTime_ < BUCKET_SECONDS - 0.000001f)
        continue;
      powers_[next_] = bucketPower_ / bucketTime_;
      next_ = (next_ + 1) % WINDOW_SIZE;
      count_ = std::min(count_ + 1, WINDOW_SIZE);
      bucketPower_ = bucketTime_ = 0.0f;
      if (count_ == WINDOW_SIZE)
        updateController();
    }

    if (baseline_ == 0.0f)
      return 0.0f;
    // Slew only towards latched targets; neither follows individual beats.
    reference_ = follow(reference_, targetReference_, dt, 0.25f);
    floor_ = follow(floor_, targetFloor_, dt, targetFloor_ > floor_ ? 0.5f : 0.15f);
    const float range = std::max(MIN_LEVEL, std::max(reference_ - floor_, reference_ * 0.25f));
    const float signal = std::max(0.0f, rms - floor_);
    const float target = signal / (signal + range * 0.65f);
    output_ = follow(output_, target, dt, target > output_ ? 0.008f : 0.070f);
    // Fade out while the one-second loudness is no more than room noise, which
    // the controller would otherwise stretch up like a quiet song. Only the
    // drawn height fades; the learned levels are untouched.
    const float audible = (windowRMS_ - QUIET_RMS) / (AUDIBLE_RMS - QUIET_RMS);
    shown_ = output_ * std::max(0.0f, std::min(1.0f, audible));
    return shown_;
  }

  float noiseFloor() const
  {
    return floor_;
  }
  float reference() const
  {
    return reference_;
  }
  float baseline() const
  {
    return baseline_;
  }
  float windowRMS() const
  {
    return windowRMS_;
  }
  float aboveSeconds() const
  {
    return aboveTime_;
  }
  float belowSeconds() const
  {
    return belowTime_;
  }
  uint32_t baselineChanges() const
  {
    return changes_;
  }

private:
  static constexpr size_t WINDOW_SIZE = 20;
  static constexpr float BUCKET_SECONDS = 0.05f;
  static constexpr float MIN_LEVEL = 0.0001f;
  // One-second loudness (audioWaveWindowRMS) that draws nothing, and from which
  // sound is drawn at full height. Measured on the lamp: a PC fan alone sits
  // around 0.15, music with the fan around 0.47. Lower both for quieter music.
  static constexpr float QUIET_RMS = 0.20f;
  static constexpr float AUDIBLE_RMS = 0.28f;
  static constexpr float UPPER_RATIO = 1.412538f; // +3 dB in RMS amplitude
  static constexpr float LOWER_RATIO = 0.707946f; // -3 dB
  static constexpr float CREST_FACTOR = 1.6f;
  float powers_[WINDOW_SIZE] = {};
  size_t count_ = 0;
  size_t next_ = 0;
  uint32_t changes_ = 0;
  float bucketTime_ = 0.0f;
  float bucketPower_ = 0.0f;
  float floor_ = 0.0f;
  float reference_ = 0.0f;
  float output_ = 0.0f;
  float shown_ = 0.0f;
  float baseline_ = 0.0f;
  float windowRMS_ = 0.0f;
  float targetFloor_ = 0.0f;
  float targetReference_ = 0.0f;
  float aboveTime_ = 0.0f;
  float belowTime_ = 0.0f;
  float steadyTime_ = 0.0f;

  void acceptBaseline(float quiet)
  {
    baseline_ = std::max(MIN_LEVEL, windowRMS_);
    targetReference_ = baseline_ * CREST_FACTOR;
    // On an upward change the full one-second window can still contain the
    // previous, quieter passage. Use the settled half-second for its gate;
    // the estimate is latched here and does not track individual beats.
    float recent[WINDOW_SIZE / 2];
    for (size_t i = 0; i < WINDOW_SIZE / 2; ++i)
      recent[i] = powers_[(next_ + WINDOW_SIZE - 1 - i) % WINDOW_SIZE];
    std::sort(recent, recent + WINDOW_SIZE / 2);
    const float recentQuiet = std::sqrt(recent[(WINDOW_SIZE / 2 - 1) / 10]);
    targetFloor_ = std::max(MIN_LEVEL, std::max(quiet, recentQuiet) * 1.10f);
    aboveTime_ = belowTime_ = 0.0f;
  }

  void updateController()
  {
    float sorted[WINDOW_SIZE];
    std::copy(powers_, powers_ + WINDOW_SIZE, sorted);
    std::sort(sorted, sorted + WINDOW_SIZE);
    // Winsorise the largest two 50 ms bins so a clap/isolated transient does
    // not dominate the mean power for a whole second. Beats still use raw RMS.
    const float ceiling = sorted[(WINDOW_SIZE - 1) * 9 / 10];
    float total = 0.0f;
    for (float power : sorted)
      total += std::min(power, ceiling) / WINDOW_SIZE;
    windowRMS_ = std::max(MIN_LEVEL, std::sqrt(total));
    const float quiet = std::sqrt(sorted[(WINDOW_SIZE - 1) / 10]);
    const float loud = std::sqrt(ceiling);

    if (baseline_ == 0.0f)
    {
      acceptBaseline(quiet);
      reference_ = targetReference_;
      floor_ = targetFloor_;
      return;
    }

    if (windowRMS_ > baseline_ * UPPER_RATIO)
    {
      aboveTime_ += BUCKET_SECONDS;
      belowTime_ = 0.0f;
      if (aboveTime_ >= 0.5f - 0.000001f)
      {
        acceptBaseline(quiet);
        ++changes_;
      }
    }
    else if (windowRMS_ < baseline_ * LOWER_RATIO)
    {
      belowTime_ += BUCKET_SECONDS;
      aboveTime_ = 0.0f;
      if (belowTime_ >= 1.0f - 0.000001f)
      {
        acceptBaseline(quiet);
        ++changes_;
      }
    }
    else
    {
      // Re-entering the dead band cancels a pending change.
      aboveTime_ = belowTime_ = 0.0f;
    }

    // Noise learning is held through music dynamics. Only a nearly steady
    // signal lasting two seconds may independently raise the noise gate.
    if (loud <= std::max(MIN_LEVEL, quiet) * 1.10f)
    {
      steadyTime_ += BUCKET_SECONDS;
      if (steadyTime_ >= 2.0f)
        targetFloor_ = std::max(targetFloor_, quiet * 1.05f);
    }
    else
      steadyTime_ = 0.0f;
  }

  static float follow(float current, float target, float dt, float tau)
  {
    return current + (target - current) * (1.0f - std::exp(-dt / tau));
  }
};
