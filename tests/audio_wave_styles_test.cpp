#include "AudioWaveStyles.h"
#include <cassert>
#include <cstdio>
#include <memory>

static constexpr int BLOCK = 256;
static constexpr float DT = BLOCK / 44100.0f;
static constexpr float SCALE = 8388608.0f; // microphone units to samples

// Plays sound through the same steps as the plugin: 256-sample blocks, and a
// frame every sixth block. amplitude() stands in for the levelling.
template <typename Sound, typename Amplitude>
static void
play(AudioWaveStyles& s, float seconds, Sound sound, Amplitude amplitude)
{
  int32_t block[BLOCK];
  int sample = 0;
  for (int b = 0; b * DT < seconds; ++b)
  {
    for (int i = 0; i < BLOCK; ++i, ++sample)
      block[i] = static_cast<int32_t>(sound(sample / 44100.0f) * SCALE);
    s.feed(block, BLOCK);
    s.update(amplitude(sample / 44100.0f), 1.0f, DT);
    if (b % 6 == 5)
      s.frame(amplitude(sample / 44100.0f));
  }
}

static uint32_t seed = 1;
static float noise()
{
  seed = seed * 1664525u + 1013904223u;
  return static_cast<int32_t>(seed) / 2147483648.0f;
}

static int lit(const uint8_t* pixels)
{
  int n = 0;
  for (int i = 0; i < 256; ++i)
    n += pixels[i] > 0;
  return n;
}

int main()
{
  uint8_t p[256];
  auto s = std::make_unique<AudioWaveStyles>();
  const auto kick = [](float t) {
    const float k = std::fmod(t, 0.5f);
    return std::sin(2 * 3.14159265f * 55 * k) * std::exp(-k / 0.09f) + 0.01f * noise();
  };
  const auto beat = [](float t) { return 0.1f + 0.7f * std::exp(-std::fmod(t, 0.5f) / 0.09f); };

  // Silence: every extra style is completely dark
  const auto nothing = [](float) { return 0.0f; };
  for (int style = 1; style < static_cast<int>(AudioWaveStyle::Count); ++style)
  {
    s->reset();
    play(*s, 2, [](float) { return 0.02f * noise(); }, nothing);
    s->render(static_cast<AudioWaveStyle>(style), 2.2f, 1.6f, 255, p);
    assert(lit(p) == 0);
    assert(s->beats() == 0);
  }

  // Two kicks a second for ten seconds give one ring each
  s->reset();
  play(*s, 10, kick, beat);
  printf("beats in 10 s: %u\n", s->beats());
  assert(s->beats() >= 19 && s->beats() <= 21);

  // Ripples are the same in all eight directions, at any setting
  for (const float setting : {0.01f, 1.6f, 3.0f})
  {
    s->render(AudioWaveStyle::Ripples, setting, setting, 10, p);
    assert(lit(p) > 20);
    for (int y = 0; y < 16; ++y)
      for (int x = 0; x < 16; ++x)
        assert(p[y * 16 + x] == p[x * 16 + y] && p[y * 16 + x] == p[(15 - y) * 16 + x]);
  }

  // A steady tone without beats fades outwards: it is a gradient, not a ring
  s->reset();
  play(*s, 3, [](float) { return 0.0f; }, [](float) { return 0.4f; });
  s->render(AudioWaveStyle::Ripples, 2.2f, 1.6f, 255, p);
  for (int x = 8; x < 15; ++x)
    assert(p[8 * 16 + x] >= p[8 * 16 + x + 1]);
  assert(p[8 * 16 + 8] > 3 * p[8 * 16 + 15]);

  // Centre out: loud sound reaches the edge row in the middle, and mirrors
  s->reset();
  play(*s, 1, [](float) { return 0.0f; }, [](float) { return 0.9f; });
  s->render(AudioWaveStyle::CentreOut, 2.2f, 1.6f, 255, p);
  assert(p[7] > 10 && p[15 * 16 + 8] == p[7]);
  assert(p[8 * 16 + 0] == p[7 * 16 + 15] && p[8 * 16] > 0);

  puts("Audio Wave styles test passed");
}
