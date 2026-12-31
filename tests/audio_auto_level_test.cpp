#include "AudioAutoLevel.h"
#include "AudioWaveEnvelope.h"
#include <cassert>
#include <cstdio>
#include <limits>

static float music(float t, float volume)
{
  // A musical envelope with a beat and slower phrases, plus ambient sound.
  const float beat = std::pow(0.5f + 0.5f * std::sin(t * 12.56637f), 3.0f);
  return 0.002f + volume * (0.12f + beat * (0.6f + 0.2f * std::sin(t * 1.7f)));
}

static float run(AudioAutoLevel& level, float volume, float seconds, float dt = 0.01f)
{
  float sum = 0;
  int n = 0;
  for (float t = 0; t < seconds; t += dt)
  {
    float out = level.process(music(t, volume), dt);
    assert(std::isfinite(out) && out >= 0 && out <= 1);
    if (t > seconds - 2)
    {
      sum += out;
      ++n;
    }
  }
  return sum / n;
}

int main()
{
  AudioAutoLevel level;
  for (int i = 0; i < 2000; ++i)
    assert(level.process(0.0f, 0.01f) == 0.0f);
  for (int i = 0; i < 2000; ++i)
    level.process(0.02f, 0.01f);
  assert(level.process(0.02f, 0.01f) < 0.01f);
  level.reset();
  // Above the room-noise fade, height must not depend on volume.
  float normal = run(level, 10.0f, 15);
  float quiet = run(level, 1.0f, 12);
  float loud = run(level, 100.0f, 12);
  std::printf("mean amplitude normal=%.3f quiet=%.3f loud=%.3f\n", normal, quiet, loud);
  assert(normal > 0.1f && normal < 0.8f);
  assert(std::abs(quiet - normal) < 0.12f);
  assert(std::abs(loud - normal) < 0.12f);
  for (int i = 0; i < 1600; ++i)
    level.process(0.002f, 0.01f);
  assert(level.process(0.002f, 0.01f) < 0.01f);
  float resume = run(level, 2.0f, 12);
  assert(resume > 0.1f);

  AudioAutoLevel fast, slow;
  float a = run(fast, 1, 15, 0.005f), b = run(slow, 1, 15, 0.02f);
  std::printf("sample timing means fast=%.3f slow=%.3f\n", a, b);
  assert(std::abs(a - b) < 0.05f);

  AudioAutoLevel clean, spike;
  run(clean, 1, 10);
  run(spike, 1, 10);
  for (int i = 0; i < 300; ++i)
  {
    float rms = music(i * 0.01f, 1);
    clean.process(rms, 0.01f);
    spike.process(i == 10 ? 100.0f : rms, 0.01f);
  }
  assert(std::abs(clean.reference() - spike.reference()) < 0.1f);
  float last = spike.process(0.2f, 0.01f);
  assert(spike.process(std::numeric_limits<float>::quiet_NaN(), 0.01f) == last);
  assert(spike.process(1, -1) == last);
  spike.reset();
  assert(spike.reference() == 0 && spike.noiseFloor() == 0);
  // The new baseline deliberately waits through brief changes. A sustained
  // reduction is accepted after the one-second estimate stays below -3 dB
  // for a full second, and the gain then slews towards its new target.
  AudioAutoLevel windowRecovery;
  for (int i = 0; i < 1000; ++i)
    windowRecovery.process(1.0f, 0.01f);
  const float heldReference = windowRecovery.reference();
  for (int i = 0; i < 100; ++i)
    windowRecovery.process(0.1f, 0.01f);
  assert(windowRecovery.baselineChanges() == 0);
  assert(std::abs(windowRecovery.reference() - heldReference) < 0.0001f);
  for (int i = 0; i < 250; ++i)
    windowRecovery.process(0.1f, 0.01f);
  assert(windowRecovery.baselineChanges() == 1);
  assert(std::abs(windowRecovery.baseline() - 0.1f) < 0.01f);
  assert(windowRecovery.reference() < 0.18f);

  // Changes within the dead band must never retune the gain. An excursion
  // that re-enters the band must reset its dwell timer rather than accumulate.
  AudioAutoLevel band;
  for (int i = 0; i < 500; ++i)
    band.process(1.0f, 0.01f);
  for (int i = 0; i < 300; ++i)
    band.process(1.25f, 0.01f);
  for (int i = 0; i < 300; ++i)
    band.process(0.8f, 0.01f);
  for (int i = 0; i < 300; ++i)
    band.process(1.0f, 0.01f);
  assert(band.baselineChanges() == 0);
  for (int repeat = 0; repeat < 4; ++repeat)
  {
    for (int i = 0; i < 100; ++i)
      band.process(1.45f, 0.01f);
    assert(band.aboveSeconds() > 0 && band.aboveSeconds() < 0.5f);
    for (int i = 0; i < 150; ++i)
      band.process(1.0f, 0.01f);
    assert(band.aboveSeconds() == 0);
    assert(band.baselineChanges() == 0);
  }
  for (int i = 0; i < 60; ++i)
    band.process(2.0f, 0.01f);
  assert(band.baselineChanges() == 0);
  for (int i = 0; i < 200; ++i)
    band.process(2.0f, 0.01f);
  assert(band.baselineChanges() == 1);
  assert(band.baseline() > 1.5f);

  // Identical beats at fixed volume must not modulate their own gain or gate.
  for (float bpm : {60.0f, 80.0f, 120.0f, 160.0f})
  {
    AudioAutoLevel repeating;
    float low = 1e9f, high = 0, lowFloor = 1e9f, highFloor = 0;
    for (int i = 0; i < 6000; ++i)
    {
      const float t = i * 0.005f;
      const float phase = std::fmod(t, 60.0f / bpm);
      repeating.process(0.1f + 0.9f * std::exp(-phase / 0.08f), 0.005f);
      if (t > 20)
      {
        low = std::min(low, repeating.reference());
        high = std::max(high, repeating.reference());
        lowFloor = std::min(lowFloor, repeating.noiseFloor());
        highFloor = std::max(highFloor, repeating.noiseFloor());
      }
    }
    std::printf("%.0f BPM gain reference variation %.3f dB\n", bpm, 20 * std::log10(high / low));
    assert(high / low < 1.02f);
    assert(highFloor - lowFloor < 0.001f);
  }

  // Room noise after the music stops must stay dark, even once the controller
  // has settled on it, and music must return at its usual height. The fan level
  // and its swing are modelled on readings from the lamp.
  for (float fan : {0.01f, 0.155f})
  {
    AudioAutoLevel room;
    run(room, 1, 15);
    for (int i = 0; i < 2000; ++i)
    {
      const float t = i * 0.01f;
      const float noise = fan * (1.0f + 0.5f * std::sin(t * 4.0f) * std::sin(t * 1.3f));
      const float out = room.process(noise, 0.01f);
      if (i > 150)
        assert(out == 0.0f);
    }
    assert(room.baseline() < 0.2f);
    assert(run(room, 1, 12) > 0.1f);
  }

  // Large sustained volume changes still recover after the deliberate hold.
  AudioAutoLevel transition;
  run(transition, 20, 15);
  float recovered = run(transition, 1, 4.0f);
  assert(recovered > 0.12f);

  // Attack and release should reveal a beat promptly without a long glowing tail.
  AudioAutoLevel beat;
  run(beat, 1, 10);
  float attack = 0;
  for (int i = 0; i < 3; ++i)
    attack = beat.process(3.0f, 0.01f);
  assert(attack > 0.8f);
  float release = attack;
  for (int i = 0; i < 25; ++i)
    release = beat.process(0.0f, 0.01f);
  assert(release < 0.04f);

  AudioAutoLevel headroom;
  run(headroom, 1, 15);
  const float floor = headroom.noiseFloor();
  const float reference = headroom.reference();
  float ordinary = 0;
  for (int i = 0; i < 4; ++i)
    ordinary = headroom.process(reference, 0.01f);
  assert(ordinary < 0.75f);
  assert(ordinary > 0.4f);
  // The mapping still allows exceptional peaks to reach the outside pixels.
  float exceptional = 0;
  for (int i = 0; i < 4; ++i)
    exceptional = headroom.process(floor + (reference - floor) * 8, 0.01f);
  assert(exceptional > 0.875f);

  // Brightness must fall towards the edge, follow fractional height, and vary
  // at the centre with energy, rather than pinning the central pair to 255.
  for (float amp : {0.15f, 0.3f, 0.5f, 0.8f, 1.0f})
  {
    int previous = 256;
    for (int distance = 0; distance < 8; ++distance)
    {
      int value = audioWavePixelBrightness(distance, amp, 2.17f, 8);
      assert(value <= previous);
      previous = value;
    }
  }
  assert(audioWavePixelBrightness(0, 0.5f, 2.17f, 8) < audioWavePixelBrightness(0, 0.9f, 2.17f, 8));
  assert(audioWavePixelBrightness(3, 0.49f, 2.17f, 8) !=
         audioWavePixelBrightness(3, 0.51f, 2.17f, 8));
  assert(audioWavePixelBrightness(0, 0, 2, 8) == 0);
  assert(audioWavePixelBrightness(8, 1, 2, 8) == 0);
  const float lowCore = audioWavePixelBrightness(0, 0.3f, 1.8f, 8, 1.6f);
  const float beatCore = audioWavePixelBrightness(0, 0.75f, 1.8f, 8, 1.6f);
  assert(beatCore > lowCore * 3.5f);
  assert(audioWavePixelBrightness(0, 0.75f, 1.8f, 8, 2.0f) == beatCore);
  assert(audioWavePixelBrightness(0, 0.3f, 1.8f, 8, 2.0f) < lowCore);
  assert(audioWavePixelBrightness(0, 0.3f, 1.8f, 8, 1.0f) > lowCore);
  // Fully covered rows keep the same fade proportions across column heights.
  // The former height-relative fade changes these ratios dramatically.
  for (float gradient : {0.01f, 1.78f, 3.0f})
  {
    const float shortCore = audioWavePixelBrightness(0, 0.5f, gradient, 8);
    const float tallCore = audioWavePixelBrightness(0, 1.0f, gradient, 8);
    for (int row = 1; row < 4; ++row)
    {
      const float shortRatio = audioWavePixelBrightness(row, 0.5f, gradient, 8) / shortCore;
      const float tallRatio = audioWavePixelBrightness(row, 1.0f, gradient, 8) / tallCore;
      assert(std::abs(shortRatio - tallRatio) < 0.012f);
    }
  }

  // Dimming must preserve quieter beats without exceeding the global cap or
  // changing the waveform height. Strong beats still remain brighter than gaps.
  for (uint8_t brightness : {1, 5, 54, 153, 255})
  {
    const int gap = audioWavePixelBrightness(0, 0.3f, 1.8f, 8, 3.0f, brightness);
    const int peak = audioWavePixelBrightness(0, 0.75f, 1.8f, 8, 3.0f, brightness);
    assert(gap > 0 && gap < peak);
    assert(audioWavePixelBrightness(3, 0.3f, 1.8f, 8, 3.0f, brightness) == 0);
    assert(audioWavePixelBrightness(0, 0, 1.8f, 8, 3.0f, brightness) == 0);
    assert(gap * brightness / 255.0f <= brightness);
  }
  const int fullGap = audioWavePixelBrightness(0, 0.3f, 1.8f, 8, 3.0f, 255);
  const int dimGap = audioWavePixelBrightness(0, 0.3f, 1.8f, 8, 3.0f, 5);
  assert(dimGap > fullGap * 5);
  assert(audioWavePixelBrightness(0, 1, 1.8f, 8, 3.0f, 0) == 0);
  assert(audioWavePixelBrightness(0, NAN, 1.8f, 8) == 0);
  std::printf("gap shading at full/dim maximum brightness: %d/%d\n", fullGap, dimGap);
  std::printf("beat core %.0f, gap core %.0f\n", beatCore, lowCore);
  std::printf("full-height shades:");
  for (int distance = 0; distance < 8; ++distance)
    std::printf(" %d", audioWavePixelBrightness(distance, 1, 2.17f, 8));
  std::puts("\nAudio level, latency and gradient tests passed");
}
