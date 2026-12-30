#include "scheduler.h"
#include "websocket.h"

#ifdef ESP32
#define LOCK_SCHEDULE() std::lock_guard<std::recursive_mutex> scheduleLock(scheduleMutex)
#else
#define LOCK_SCHEDULE()
#endif

PluginScheduler &PluginScheduler::getInstance()
{
  static PluginScheduler instance;
  return instance;
}

std::vector<ScheduleItem> PluginScheduler::getSchedule() const
{
  LOCK_SCHEDULE();
  return schedule;
}

bool PluginScheduler::hasSchedule() const
{
  LOCK_SCHEDULE();
  return !schedule.empty();
}

void PluginScheduler::addItem(int pluginId, unsigned long durationSeconds)
{
  LOCK_SCHEDULE();
  ScheduleItem item = {
      .pluginId = pluginId,
      .duration = durationSeconds * 1000 // Convert to milliseconds
  };
  schedule.push_back(item);
}

void PluginScheduler::clearSchedule(bool emptyStorage)
{
  LOCK_SCHEDULE();
  currentIndex = 0;
  isActive = false;
  ambianceActive = false;
#ifdef ENABLE_STORAGE
  if (emptyStorage)
  {
    schedule.clear();
    storage.begin("led-wall");
    storage.putString("schedule", "");
    storage.putInt("scheduleactive", 0);
    storage.end();
  }
#else
  if (emptyStorage)
  {
    schedule.clear();
  }
#endif
}

void PluginScheduler::start(bool persistState)
{
  LOCK_SCHEDULE();
  if (!schedule.empty())
  {
    currentIndex = 0;
    lastSwitch = millis();
    isActive = true;
    if (persistState)
    {
      requestPersist();
    }
    switchToCurrentPlugin();
  }
}

void PluginScheduler::startAmbiance()
{
  // A fixed, pseudo-random-looking sequence keeps the mood varied without a
  // second plugin lifecycle. Calm animations separate the more energetic and
  // geometric ones, and every local visual animation appears once per cycle.
  static constexpr ScheduleItem ambianceSchedule[] = {
      {1, 60UL * 1000UL},  // Stars
      {4, 35UL * 1000UL},  // Matrix Rain
      {8, 60UL * 1000UL},  // Blobs
      {2, 35UL * 1000UL},  // Lines
      {10, 55UL * 1000UL}, // Bubbles
      {11, 35UL * 1000UL}, // Meteor Shower
      {9, 55UL * 1000UL},  // Wave
      {3, 40UL * 1000UL},  // Circle
      {13, 70UL * 1000UL}, // Constellations
      {5, 30UL * 1000UL},  // Firework
  };

  LOCK_SCHEDULE();
  clearSchedule();
  schedule.assign(std::begin(ambianceSchedule), std::end(ambianceSchedule));
  ambianceActive = true;

#ifdef ENABLE_STORAGE
  // Ambiance is an on-demand mode. Do not overwrite the user's saved custom
  // schedule or resume that schedule after a reboot caused during Ambiance.
  storage.begin("led-wall", false);
  storage.putInt("scheduleactive", 0);
  storage.end();
#endif

  start(false);
}

void PluginScheduler::stop()
{
  isActive = false;
  ambianceActive = false;
  requestPersist();
}

bool PluginScheduler::setActiveModeById(int modeId)
{
  if (modeId == AMBIANCE_MODE_ID)
  {
    startAmbiance();
    return isActive;
  }

  if (modeId < 1 || modeId > static_cast<int>(pluginManager.getNumPlugins()))
  {
    return false;
  }

  clearSchedule();
  // the switch may only be queued for the screen task, so don't check the
  // active plugin here
  return pluginManager.setActivePluginById(modeId);
}

int PluginScheduler::getActiveModeId() const
{
  if (ambianceActive && isActive)
  {
    return AMBIANCE_MODE_ID;
  }
  const Plugin *plugin = pluginManager.getActivePlugin();
  return plugin != nullptr ? plugin->getId() : 0;
}

void PluginScheduler::requestPersist()
{
  needsPersist = true;
  lastPersistRequest = millis();
}

void PluginScheduler::checkAndPersist()
{
#ifdef ENABLE_STORAGE
  if (needsPersist && (millis() - lastPersistRequest >= PERSIST_DELAY_MS))
  {
    storage.begin("led-wall", false);
    storage.putInt("scheduleactive", isActive ? 1 : 0);
    storage.end();
    needsPersist = false;
  }
#else
  needsPersist = false;
#endif
}

void PluginScheduler::update()
{
  checkAndPersist();

  LOCK_SCHEDULE();
  if (!isActive || schedule.empty())
    return;

  unsigned long currentTime = millis();
  if (currentTime - lastSwitch >= schedule[currentIndex].duration)
  {
    currentIndex = (currentIndex + 1) % schedule.size();
    lastSwitch = currentTime;
    switchToCurrentPlugin();
  }
}

void PluginScheduler::switchToCurrentPlugin()
{
  LOCK_SCHEDULE();
  if (currentIndex < schedule.size())
  {
    pluginManager.setActivePluginById(schedule[currentIndex].pluginId);
#ifdef ENABLE_SERVER
    sendInfo();
#endif
  }
}

void PluginScheduler::init()
{
#ifdef ENABLE_STORAGE
  storage.begin("led-wall", true);
  int storedActive = storage.getInt("scheduleactive", 0);
  bool scheduleIsSet = setScheduleByJSONString(getStoredString(storage, "schedule"));

  isActive = (storedActive == 1);
  storage.end();

  LOCK_SCHEDULE();
  if (isActive && !schedule.empty())
  {
    currentIndex = 0;
    lastSwitch = millis();
    switchToCurrentPlugin();
  }
#endif
}

bool PluginScheduler::setScheduleByJSONString(String scheduleJson)
{
  if (scheduleJson.length() == 0)
  {
    return false;
  }

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, scheduleJson);

  if (error)
  {
    return false;
  }

  LOCK_SCHEDULE();
  clearSchedule(true);

#ifdef ENABLE_STORAGE
  storage.begin("led-wall");
  storage.putString("schedule", scheduleJson);
  storage.end();
#endif

  clearSchedule();

  for (const auto &item : doc.as<JsonArray>())
  {
    if (item["pluginId"].is<int>() && item["duration"].is<unsigned long>())
    {
      int pluginId = item["pluginId"].as<int>();
      unsigned long duration = item["duration"].as<unsigned long>();
      addItem(pluginId, duration);
    }
  }
  return true;
}

PluginScheduler &Scheduler = PluginScheduler::getInstance();
