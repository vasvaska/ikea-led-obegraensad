#include "plugins/WLClockPlugin.h"

#if defined(ESP32) && ENABLE_WL_CLOCK

#include "local_config.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

namespace
{
constexpr uint32_t kFetchTaskStackSize = 8192;
constexpr UBaseType_t kFetchTaskPriority = 1;
constexpr uint16_t kHttpTimeoutMs = 5000;
} // namespace

void WLClockPlugin::setup()
{
  Screen.clear();
  Screen.setPixel(4, 7, 1);
  Screen.setPixel(5, 7, 1);
  Screen.setPixel(7, 7, 1);
  Screen.setPixel(8, 7, 1);
  Screen.setPixel(10, 7, 1);
  Screen.setPixel(11, 7, 1);

  previousMinutes = -1;
  previousHour = -1;

  portENTER_CRITICAL(&fetchStateMux);
  fetchResultPending = false;
  pendingDepartureMask = 0;
  cancelFetch = false;
  portEXIT_CRITICAL(&fetchStateMux);

  clockTimer.forceReady();
  departureTimer.reset();
  requestDepartureFetch();
}

void WLClockPlugin::teardown()
{
  portENTER_CRITICAL(&fetchStateMux);
  cancelFetch = true;
  portEXIT_CRITICAL(&fetchStateMux);

  const unsigned long waitStartedAt = millis();
  while (isFetchInProgress() && millis() - waitStartedAt < kFetchShutdownTimeoutMs)
  {
    vTaskDelay(pdMS_TO_TICKS(10));
  }

  if (isFetchInProgress())
  {
    Serial.println("[WLClock] Fetch worker did not stop before teardown timeout");
  }
  Screen.clear();
}

void WLClockPlugin::loop()
{
  consumeDepartureResult();

  if (clockTimer.isReady(kClockRefreshIntervalMs))
  {
    struct tm currentTime;
    if (getLocalTime(&currentTime, 50) &&
        (previousHour != currentTime.tm_hour || previousMinutes != currentTime.tm_min))
    {
      previousHour = currentTime.tm_hour;
      previousMinutes = currentTime.tm_min;
      drawFrame();
    }
  }

  if (departureTimer.isReady(kDepartureRefreshIntervalMs))
  {
    requestDepartureFetch();
  }
}

const char *WLClockPlugin::getName() const
{
  return "WL Clock";
}

void WLClockPlugin::fetchTaskEntry(void *parameter)
{
  static_cast<WLClockPlugin *>(parameter)->fetchDeparturesTask();
}

void WLClockPlugin::fetchDeparturesTask()
{
  std::array<int, 2> fetchedDepartures = {0, 0};
  uint8_t fetchedDepartureMask = 0;

  if (WiFi.status() == WL_CONNECTED && !cancelFetch)
  {
    WiFiClientSecure secureClient;
    secureClient.setCACert(wiener_linien_ca);

    HTTPClient http;
    http.setConnectTimeout(kHttpTimeoutMs);
    http.setTimeout(kHttpTimeoutMs);

    if (http.begin(secureClient, WIENER_LINIEN_URL))
    {
      const int httpCode = http.GET();
      if (httpCode == HTTP_CODE_OK && !cancelFetch)
      {
        JsonDocument filter;
        filter["data"]["monitors"][0]["lines"][0]["departures"]["departure"][0]["departureTime"]
              ["countdown"] = true;
        filter["data"]["monitors"][0]["lines"][0]["departures"]["departure"][1]["departureTime"]
              ["countdown"] = true;

        JsonDocument document;
        const DeserializationError error = deserializeJson(document,
                                                           http.getStream(),
                                                           DeserializationOption::Filter(filter),
                                                           DeserializationOption::NestingLimit(20));
        if (!error && !cancelFetch)
        {
          JsonArray departureList =
              document["data"]["monitors"][0]["lines"][0]["departures"]["departure"].as<JsonArray>();
          const size_t departureCount = min(static_cast<size_t>(2), departureList.size());
          for (size_t i = 0; i < departureCount; i++)
          {
            JsonVariant countdown = departureList[i]["departureTime"]["countdown"];
            if (countdown.is<int>())
            {
              fetchedDepartures[i] = constrain(countdown.as<int>(), 0, 90);
              fetchedDepartureMask |= static_cast<uint8_t>(1U << i);
            }
          }
        }
        else if (error)
        {
          Serial.printf("[WLClock] JSON parse failed: %s\n", error.c_str());
        }
      }
      else if (httpCode != HTTP_CODE_OK)
      {
        Serial.printf("[WLClock] HTTP request failed: %s\n", http.errorToString(httpCode).c_str());
      }
      http.end();
    }
    else
    {
      Serial.println("[WLClock] Could not start HTTP request");
    }
    secureClient.stop();
  }

  portENTER_CRITICAL(&fetchStateMux);
  if (!cancelFetch)
  {
    pendingDepartures = fetchedDepartures;
    pendingDepartureMask = fetchedDepartureMask;
    fetchResultPending = true;
  }
  fetchInProgress = false;
  portEXIT_CRITICAL(&fetchStateMux);

  vTaskDelete(nullptr);
}

void WLClockPlugin::requestDepartureFetch()
{
  portENTER_CRITICAL(&fetchStateMux);
  if (fetchInProgress)
  {
    portEXIT_CRITICAL(&fetchStateMux);
    return;
  }
  fetchInProgress = true;
  cancelFetch = false;
  portEXIT_CRITICAL(&fetchStateMux);

  const BaseType_t result = xTaskCreate(fetchTaskEntry,
                                        "wl-departures",
                                        kFetchTaskStackSize,
                                        this,
                                        kFetchTaskPriority,
                                        nullptr);
  if (result != pdPASS)
  {
    portENTER_CRITICAL(&fetchStateMux);
    fetchInProgress = false;
    portEXIT_CRITICAL(&fetchStateMux);
    Serial.println("[WLClock] Could not create departure fetch worker");
  }
}

void WLClockPlugin::consumeDepartureResult()
{
  std::array<int, 2> result = {0, 0};
  bool hasResult = false;
  uint8_t validMask = 0;

  portENTER_CRITICAL(&fetchStateMux);
  if (fetchResultPending)
  {
    result = pendingDepartures;
    validMask = pendingDepartureMask;
    fetchResultPending = false;
    hasResult = true;
  }
  portEXIT_CRITICAL(&fetchStateMux);

  if (!hasResult)
  {
    return;
  }

  if (validMask == 0)
  {
    Serial.println("[WLClock] Keeping cached departures after an empty or failed refresh");
    return;
  }

  bool changed = false;
  for (size_t i = 0; i < departures.size(); i++)
  {
    if ((validMask & static_cast<uint8_t>(1U << i)) != 0 && departures[i] != result[i])
    {
      departures[i] = result[i];
      changed = true;
    }
  }

  if (changed)
  {
    drawFrame();
  }
}

bool WLClockPlugin::isFetchInProgress()
{
  portENTER_CRITICAL(&fetchStateMux);
  const bool inProgress = fetchInProgress;
  portEXIT_CRITICAL(&fetchStateMux);
  return inProgress;
}

void WLClockPlugin::drawFrame()
{
  if (previousHour < 0 || previousMinutes < 0)
  {
    return;
  }

  Screen.clear();

  const int hourTens = previousHour / 10;
  const int hourOnes = previousHour % 10;
  if (hourTens == 0)
  {
    Screen.drawBigNumbers(COLS / 2, 0, {hourOnes});
  }
  else
  {
    Screen.drawBigNumbers(0, 0, {hourTens, hourOnes});
  }

  Screen.drawBigNumbers(0, ROWS / 2, {previousMinutes / 10, previousMinutes % 10});

  const int firstDeparture = constrain(departures[0], 0, 15);
  const int secondDeparture = constrain(departures[1], 0, 15);
  if (firstDeparture > 0)
  {
    Screen.drawLine(0, 15, 0, 15 - firstDeparture, 1, 100);
  }
  if (secondDeparture > 0)
  {
    Screen.drawLine(0, 15, secondDeparture, 15, 1, 100);
  }
}

#endif
