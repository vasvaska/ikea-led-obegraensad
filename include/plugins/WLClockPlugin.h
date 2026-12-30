#pragma once

#include "local_config.h"

#if defined(ESP32) && ENABLE_WL_CLOCK

#include "PluginManager.h"
#include "timing.h"
class WLClockPlugin : public Plugin
{
private:
  static constexpr unsigned long kClockRefreshIntervalMs = 1000UL;
  static constexpr unsigned long kDepartureRefreshIntervalMs = 40000UL;
  static constexpr unsigned long kFetchShutdownTimeoutMs = 11000UL;

  NonBlockingDelay clockTimer;
  NonBlockingDelay departureTimer;
  int previousMinutes = -1;
  int previousHour = -1;
  std::array<int, 2> departures = {0, 0};

  portMUX_TYPE fetchStateMux = portMUX_INITIALIZER_UNLOCKED;
  volatile bool fetchInProgress = false;
  volatile bool cancelFetch = false;
  bool fetchResultPending = false;
  uint8_t pendingDepartureMask = 0;
  std::array<int, 2> pendingDepartures = {0, 0};

  static void fetchTaskEntry(void *parameter);
  void fetchDeparturesTask();
  void requestDepartureFetch();
  void consumeDepartureResult();
  bool isFetchInProgress();
  void drawFrame();

public:
  ~WLClockPlugin() override
  {
    teardown();
  }
  void setup() override;
  void loop() override;
  void teardown() override;
  const char *getName() const override;
};

#endif
