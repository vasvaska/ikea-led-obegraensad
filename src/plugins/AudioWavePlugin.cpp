#include "plugins/AudioWavePlugin.h"
#include "constants.h"
#include <new>

#if defined(ENABLE_AUDIO_WAVE) && ENABLE_AUDIO_WAVE

AudioWavePlugin::AudioWavePlugin()
{
  memset(history_, 0, sizeof(history_));
}

AudioWavePlugin::~AudioWavePlugin()
{
  teardown();
  if (mutex_)
    vSemaphoreDelete(mutex_);
}

const char* AudioWavePlugin::getName() const
{
  return "Audio Wave";
}

float AudioWavePlugin::getGain() const
{
  return gain_;
}

float AudioWavePlugin::getNoiseFloor() const
{
  return noiseFloor_;
}

float AudioWavePlugin::getGradient() const
{
  return gradient_;
}

void AudioWavePlugin::setup()
{
  // Keep the mutex for the plugin's lifetime: websocket callbacks may arrive
  // while the scheduler deactivates this plugin.
  if (!mutex_)
    mutex_ = xSemaphoreCreateMutex();
  if (!mutex_)
    return;
  xSemaphoreTake(mutex_, portMAX_DELAY);
  memset(history_, 0, sizeof(history_));
  smoothedRMS_ = 0.0f;
  peakRMS_ = 0.01f;
  autoLevel_.reset();
  rawRMS_ = amplitude_ = 0.0f;
  sampleCount_ = drainedReads_ = lastSampleGapUs_ = maxSampleGapUs_ = 0;
  lastSampleMicros_ = micros();
  lastFrameMillis_ = millis();
#ifdef ENABLE_STORAGE
  storage.begin("led-wall");
  gain_ = storage.getFloat("gain", gain_);
  noiseFloor_ = storage.getFloat("noiseFloor", noiseFloor_);
  gradient_ = fmaxf(0.01f, fminf(3.0f, storage.getFloat("gradient", gradient_)));
  contrast_ = fmaxf(0.01f, fminf(3.0f, storage.getFloat("audioContrast", contrast_)));
  autoAdjust_ = storage.getBool("audioAuto", true);
  const uint8_t style = storage.getUChar("audioStyle", 0);
  style_ = style < (uint8_t)AudioWaveStyle::Count ? (AudioWaveStyle)style : AudioWaveStyle::Wave;
  storage.end();
#endif
  setupI2S_();
  lastSampleMicros_ = micros();
  xSemaphoreGive(mutex_);
}

void AudioWavePlugin::teardown()
{
  if (mutex_)
    xSemaphoreTake(mutex_, portMAX_DELAY);
  teardownI2S_();
  if (mutex_)
  {
    xSemaphoreGive(mutex_);
  }
}

void AudioWavePlugin::loop()
{
  if (!i2sReady_ || i2sBuf_ == nullptr || fBuf_ == nullptr)
    return;
  if (!mutex_ || xSemaphoreTake(mutex_, pdMS_TO_TICKS(25)) != pdTRUE)
    return;

  size_t bytesRead = 0;
  i2s_channel_read(rxChan_,
                   (void*)i2sBuf_,
                   AUDIO_WAVE_BUF_SIZE * sizeof(int32_t),
                   &bytesRead,
                   20 // API timeout is in milliseconds
  );

  if (bytesRead < sizeof(int32_t))
  {
    xSemaphoreGive(mutex_);
    return;
  }

  // If rendering/network work delayed us, discard queued older blocks and
  // analyse the freshest available audio. Keep a full RMS window even when a
  // non-blocking read returns only part of a block (important for bass energy).
  int samplesRead = (int)(bytesRead / sizeof(int32_t));
  if (styles_)
    styles_->feed(i2sBuf_, samplesRead);
  int32_t latest[AUDIO_WAVE_BUF_SIZE];
  for (int attempt = 0; attempt < 4; ++attempt)
  {
    size_t latestBytes = 0;
    i2s_channel_read(rxChan_, latest, sizeof(latest), &latestBytes, 0);
    const int newSamples = (int)(latestBytes / sizeof(int32_t));
    if (newSamples == 0)
      break;
    // The styles filter across blocks, so they also need the discarded ones
    if (styles_)
      styles_->feed(latest, newSamples);
    const int keep = std::min(samplesRead, AUDIO_WAVE_BUF_SIZE - newSamples);
    memmove(i2sBuf_, i2sBuf_ + samplesRead - keep, keep * sizeof(int32_t));
    memcpy(i2sBuf_ + keep, latest, newSamples * sizeof(int32_t));
    samplesRead = keep + newSamples;
    ++drainedReads_;
  }

  const unsigned long now = micros();
  lastSampleGapUs_ = now - lastSampleMicros_;
  maxSampleGapUs_ = std::max(maxSampleGapUs_, lastSampleGapUs_);
  ++sampleCount_;
  const float dt = fminf(0.1f, lastSampleGapUs_ * 0.000001f);
  lastSampleMicros_ = now;
  rawRMS_ = computeRMS_(samplesRead);
  // Keep learning while in manual mode, making an automatic/manual switch smooth.
  const float automaticAmplitude = autoLevel_.process(rawRMS_, dt);

  // Legacy manual processing keeps the saved gain/noise-floor settings usable.
  float rms = rawRMS_ * gain_;

  // 2. Subtract noise floor
  rms -= noiseFloor_;
  if (rms < 0.0f)
    rms = 0.0f;

  // 3. Smooth: fast attack, slow decay
  if (rms > smoothedRMS_)
    smoothedRMS_ = rms * 0.6f + smoothedRMS_ * 0.4f;
  else
    smoothedRMS_ = rms * 0.08f + smoothedRMS_ * 0.92f;

  // 4. Auto-gain peak tracker.
  // Decay rate is coupled to gain_: low gain = fast decay (AGC does the work),
  // high gain = slow decay (signal stays raw longer before being pulled back).
  // Range: gain_ 0.1 → decay ~0.980 (fast), gain_ 1.0 → decay ~0.997 (current default)
  float peakDecay = 0.980f + (gain_ - 0.1f) / (1.0f - 0.1f) * (0.997f - 0.980f);
  peakDecay = fmaxf(0.980f, fminf(0.997f, peakDecay));

  if (smoothedRMS_ > peakRMS_)
    peakRMS_ = smoothedRMS_;
  peakRMS_ *= peakDecay;
  if (peakRMS_ < 0.001f)
    peakRMS_ = 0.001f;

  // 5. Normalise 0–1
  float normalised = smoothedRMS_ / peakRMS_;
  if (normalised > 1.0f)
    normalised = 1.0f;

  amplitude_ = autoAdjust_ ? automaticAmplitude : normalised;
  if (styles_)
    styles_->update(amplitude_, autoLevel_.reference(), dt);

  // Scroll at a stable 30 fps, independent of audio read/task timing.
  if (millis() - lastFrameMillis_ >= 33)
  {
    const float frameSeconds = fminf(0.1f, (millis() - lastFrameMillis_) * 0.001f);
    lastFrameMillis_ = millis();
    memmove(&history_[0], &history_[1], (COLS - 1) * sizeof(float));
    history_[COLS - 1] = amplitude_;
    if (styles_)
      styles_->frame(style_, amplitude_, frameSeconds);
    // 7. Render
    renderToScreen_();
  }
  xSemaphoreGive(mutex_);
}

// ─── Websocket hook ────────────────────────────────────────────────────────

void AudioWavePlugin::appendStatus(JsonDocument& response)
{
  if (mutex_ && xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) != pdTRUE)
    return;
  response["audioWaveGain"] = gain_;
  response["audioWaveNoiseFloor"] = noiseFloor_;
  response["audioWaveGradient"] = gradient_;
  response["audioWaveContrast"] = contrast_;
  response["audioWaveAutoAdjust"] = autoAdjust_;
  response["audioWaveStyle"] = (uint8_t)style_;
  response["audioWaveRawRMS"] = rawRMS_;
  response["audioWaveLearnedFloor"] = autoLevel_.noiseFloor();
  response["audioWaveReference"] = autoLevel_.reference();
  response["audioWaveBaseline"] = autoLevel_.baseline();
  response["audioWaveWindowRMS"] = autoLevel_.windowRMS();
  response["audioWavePendingUpSeconds"] = autoLevel_.aboveSeconds();
  response["audioWavePendingDownSeconds"] = autoLevel_.belowSeconds();
  response["audioWaveBaselineChanges"] = autoLevel_.baselineChanges();
  response["audioWaveAmplitude"] = amplitude_;
  response["audioWaveSampleCount"] = sampleCount_;
  response["audioWaveDrainedReads"] = drainedReads_;
  response["audioWaveSampleGapMs"] = lastSampleGapUs_ * 0.001f;
  response["audioWaveMaxSampleGapMs"] = maxSampleGapUs_ * 0.001f;
  response["audioWaveSampleAgeMs"] = i2sReady_ ? (micros() - lastSampleMicros_) * 0.001f : 0.0f;
  if (mutex_)
    xSemaphoreGive(mutex_);
}

void AudioWavePlugin::websocketHook(JsonDocument& request)
{
  const char* event = request["event"] | "";
  if (strcmp(event, "audiowave") != 0 || !mutex_ ||
      xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) != pdTRUE)
    return;

  bool changed = false;
  if (request["autoAdjust"].is<bool>())
  {
    const bool value = request["autoAdjust"].as<bool>();
    changed = changed || value != autoAdjust_;
    autoAdjust_ = value;
  }
  if (request["style"].is<int>())
  {
    const int value = request["style"].as<int>();
    if (value >= 0 && value < (int)AudioWaveStyle::Count && value != (int)style_)
    {
      style_ = (AudioWaveStyle)value;
      changed = true;
    }
  }
  auto update = [&](const char* key, float& current, float low, float high) {
    if (!request[key].is<float>())
      return;
    const float value = request[key].as<float>();
    if (isfinite(value) && value >= low && value <= high && value != current)
    {
      current = value;
      changed = true;
    }
  };
  update("gain", gain_, 0.01f, 2.0f);
  update("noiseFloor", noiseFloor_, 0.0f, 0.5f);
  update("gradient", gradient_, 0.01f, 3.0f);
  update("contrast", contrast_, 0.01f, 3.0f);
#ifdef ENABLE_STORAGE
  if (changed)
  {
    storage.begin("led-wall");
    storage.putFloat("gain", gain_);
    storage.putFloat("noiseFloor", noiseFloor_);
    storage.putFloat("gradient", gradient_);
    storage.putFloat("audioContrast", contrast_);
    storage.putBool("audioAuto", autoAdjust_);
    storage.putUChar("audioStyle", (uint8_t)style_);
    storage.end();
  }
#endif
  xSemaphoreGive(mutex_);
#ifdef ENABLE_SERVER
  // Also serves as an on-demand diagnostics snapshot. Learned values stay in RAM.
  sendInfo();
#endif
}

// ─── I2S setup / teardown (new channel-based API) ─────────────────────────
//
// New API lifecycle (IDF >= 5.0, Arduino ESP32 core >= 3.x):
//
//   i2s_new_channel()            allocate & register the RX channel handle
//   i2s_channel_init_std_mode()  configure clocks, slots, GPIO
//   i2s_channel_enable()         start DMA, transition to RUNNING state
//   i2s_channel_read()           blocking read into user buffer
//   i2s_channel_disable()        stop DMA, transition back to READY
//   i2s_del_channel()            release handle and all driver resources
//
// INMP441 specifics:
//   - Left-justified 24-bit data in a 32-bit slot (MSB format)
//   - L/R pin tied to GND → data appears on the LEFT channel
//   - slot_mode MONO + slot_mask LEFT reads only the relevant channel,
//     avoiding stereo interleave we'd have to de-interleave manually
//   - No MCLK needed (I2S_GPIO_UNUSED)

void AudioWavePlugin::setupI2S_()
{
  if (i2sReady_)
    return;

  // ── Allocate buffers ──────────────────────────────────────────────────
  const size_t bufBytes = AUDIO_WAVE_BUF_SIZE * sizeof(int32_t);

  // Prefer PSRAM (safe here — i2s_channel_read() is a CPU copy, not DMA-to-pointer)
  if (psramFound())
  {
    i2sBuf_ = (int32_t*)heap_caps_malloc(bufBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    fBuf_ = (float*)heap_caps_malloc(bufBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
  if (i2sBuf_ == nullptr)
    i2sBuf_ = (int32_t*)malloc(bufBytes);
  if (fBuf_ == nullptr)
    fBuf_ = (float*)malloc(bufBytes);

  if (i2sBuf_ == nullptr || fBuf_ == nullptr)
  {
    // Allocation failed — free whatever succeeded and bail
    if (i2sBuf_)
    {
      heap_caps_free(i2sBuf_);
      i2sBuf_ = nullptr;
    }
    if (fBuf_)
    {
      heap_caps_free(fBuf_);
      fBuf_ = nullptr;
    }
    return;
  }

  memset(i2sBuf_, 0, bufBytes);

  // About 21 KB, only while Audio Wave runs. Without it the wave still works.
  if (!styles_)
  {
    void* memory = heap_caps_malloc_prefer(sizeof(AudioWaveStyles),
                                           2,
                                           MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT,
                                           MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (memory)
      styles_ = new (memory) AudioWaveStyles();
  }

  // ── Step 1: allocate the RX channel ──────────────────────────────────
  // Pass NULL for tx_handle — RX-only simplex mode.
  // I2S_NUM_AUTO lets the driver pick a free controller automatically.
  i2s_chan_config_t chanCfg =
      I2S_CHANNEL_DEFAULT_CONFIG(AUDIO_WAVE_I2S_PORT, I2S_ROLE_MASTER);
  chanCfg.dma_desc_num = 4;    // number of DMA descriptors (was dma_buf_count)
  chanCfg.dma_frame_num = 128; // frames per DMA buffer (was dma_buf_len)

  if (i2s_new_channel(&chanCfg, NULL, &rxChan_) != ESP_OK)
  {
    heap_caps_free(i2sBuf_);
    i2sBuf_ = nullptr;
    heap_caps_free(fBuf_);
    fBuf_ = nullptr;
    return;
  }

  // ── Step 2: configure standard mode for INMP441 ───────────────────────
  i2s_std_config_t stdCfg = {
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(44100),
      .slot_cfg =
          {
              // INMP441 outputs 24-bit data left-justified in a 32-bit slot (MSB format).
              // bit_shift = false → MSB format (no 1-bit WS phase shift).
              // left_align = true → data is left-aligned (MSB) within the 32-bit slot.
              .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
              .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO, // matches data_bit_width = 32
              .slot_mode = I2S_SLOT_MODE_MONO,
              .slot_mask = I2S_STD_SLOT_LEFT, // L/R pin → GND = left channel
              .ws_width = 32,
              .ws_pol = false,
              .bit_shift = false, // MSB (not Philips) format
              .left_align = true,
              .big_endian = false,
              .bit_order_lsb = false,
          },
      .gpio_cfg =
          {
              .mclk = I2S_GPIO_UNUSED, // INMP441 doesn't need MCLK
              .bclk = (gpio_num_t)AUDIO_WAVE_PIN_SCK,
              .ws = (gpio_num_t)AUDIO_WAVE_PIN_WS,
              .dout = I2S_GPIO_UNUSED, // TX not used
              .din = (gpio_num_t)AUDIO_WAVE_PIN_SD,
              .invert_flags =
                  {
                      .mclk_inv = false,
                      .bclk_inv = false,
                      .ws_inv = false,
                  },
          },
  };

  if (i2s_channel_init_std_mode(rxChan_, &stdCfg) != ESP_OK)
  {
    i2s_del_channel(rxChan_);
    rxChan_ = nullptr;
    heap_caps_free(i2sBuf_);
    i2sBuf_ = nullptr;
    heap_caps_free(fBuf_);
    fBuf_ = nullptr;
    return;
  }

  // ── Step 3: enable (start DMA) ────────────────────────────────────────
  if (i2s_channel_enable(rxChan_) != ESP_OK)
  {
    i2s_del_channel(rxChan_);
    rxChan_ = nullptr;
    heap_caps_free(i2sBuf_);
    i2sBuf_ = nullptr;
    heap_caps_free(fBuf_);
    fBuf_ = nullptr;
    return;
  }

  i2sReady_ = true;
}

void AudioWavePlugin::teardownI2S_()
{
  if (i2sReady_ && rxChan_ != nullptr)
  {
    i2s_channel_disable(rxChan_);
    i2sReady_ = false;
  }
  if (rxChan_ != nullptr)
  {
    i2s_del_channel(rxChan_);
    rxChan_ = nullptr;
  }
  if (styles_ != nullptr)
  {
    heap_caps_free(styles_); // trivially destructible
    styles_ = nullptr;
  }
  if (i2sBuf_ != nullptr)
  {
    heap_caps_free(i2sBuf_);
    i2sBuf_ = nullptr;
  }
  if (fBuf_ != nullptr)
  {
    heap_caps_free(fBuf_);
    fBuf_ = nullptr;
  }
}

// ─── Signal processing ────────────────────────────────────────────────────
//
// RMS via esp-dsp vectorised dot product:
//
//   1. Scalar loop: compute integer mean (DC removal), then convert
//      int32 → float and normalise to -1..1 in fBuf_.
//      (No esp-dsp equivalent handles int32 mean + conversion in one pass.)
//
//   2. dsps_dotprod_f32(fBuf_, fBuf_, &sumSq, N)
//      Computes Σ(x²) using the S3 PIE SIMD unit (~432 cycles for N=256
//      vs ~1311 cycles scalar — Espressif benchmark, -O2).
//
//   3. sqrtf(sumSq / N) — single scalar call.

float AudioWavePlugin::computeRMS_(int samples)
{
  // Step 1: DC removal + int32 → float normalisation
  int64_t sum = 0;
  for (int i = 0; i < samples; i++)
    sum += (int32_t)i2sBuf_[i];

  float mean = (float)sum / (float)samples;
  float scale = 1.0f / 8388608.0f; // 1 / 2^23 — INMP441 is left-justified 24-bit

  for (int i = 0; i < samples; i++)
    fBuf_[i] = ((float)(int32_t)i2sBuf_[i] - mean) * scale;

  // Step 2: vectorised sum-of-squares
  float sumSq = 0.0f;
  dsps_dotprod_f32(fBuf_, fBuf_, &sumSq, samples);

  // Step 3: finalise RMS
  return sqrtf(sumSq / (float)samples);
}

// ─── Rendering ────────────────────────────────────────────────────────────

void AudioWavePlugin::renderToScreen_()
{
  const uint8_t maxBrightness = Screen.getCurrentBrightness();
  if (styles_ && style_ != AudioWaveStyle::Wave)
  {
    static_assert(AudioWaveStyles::SIZE == COLS && AudioWaveStyles::SIZE == ROWS,
                  "Audio Wave styles are drawn for a 16x16 panel");
    uint8_t pixels[AudioWaveStyles::PIXELS];
    styles_->render(style_, gradient_, contrast_, maxBrightness, pixels);
    for (int i = 0; i < AudioWaveStyles::PIXELS; i++)
      Screen.setPixelAtIndex(i, 1, pixels[i]);
    return;
  }
  for (int col = 0; col < COLS; col++)
  {
    float amp = history_[col];
    for (int dist = 0; dist < ROWS / 2; dist++)
    {
      uint8_t bri =
          audioWavePixelBrightness(dist, amp, gradient_, ROWS / 2, contrast_, maxBrightness);
      Screen.setPixel(col, (ROWS / 2 - 1) - dist, 1, bri);
      Screen.setPixel(col, (ROWS / 2) + dist, 1, bri);
    }
  }
}

#endif
