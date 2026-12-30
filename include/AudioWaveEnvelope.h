#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// The row gradient is anchored to the centre of the panel, independent of a
// column's height. Only its tip coverage and overall beat energy can change.
inline uint8_t audioWavePixelBrightness(int distance,
                                        float amplitude,
                                        float gradient,
                                        int halfRows,
                                        float contrast = 1.6f,
                                        uint8_t maxBrightness = 255)
{
  if (!std::isfinite(amplitude) || amplitude <= 0.0f || distance < 0 || halfRows <= 0 ||
      distance >= halfRows || maxBrightness == 0)
    return 0;
  amplitude = std::min(amplitude, 1.0f);
  const float height = amplitude * halfRows;
  const float coverage = std::max(0.0f, std::min(1.0f, height - distance));
  if (coverage == 0.0f)
    return 0;
  const float position = static_cast<float>(distance) / halfRows;
  const float falloff = gradient < 0.01f ? 1.0f : std::pow(1.0f - position, gradient);

  // Global PWM still enforces the selected brightness cap. Reduce the energy
  // exponent as that cap falls, so dimming the panel does not also crush gaps
  // and quieter beats. Full brightness retains the original contrast curve.
  const float effectiveContrast = std::max(0.01f, contrast * std::sqrt(maxBrightness / 255.0f));
  const float energy = std::min(1.0f, 0.85f * std::pow(amplitude / 0.75f, effectiveContrast));
  return static_cast<uint8_t>(std::round(255.0f * energy * coverage * falloff));
}
