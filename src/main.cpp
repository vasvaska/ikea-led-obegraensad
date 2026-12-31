#include <Arduino.h>
#include <BfButton.h>
#include <SPI.h>

#ifdef ESP8266
/* Fix duplicate defs of HTTP_GET, HTTP_POST, ... in ESPAsyncWebServer.h */
#define WEBSERVER_H
#endif

#include <WiFiManager.h>

#ifdef ESP32
#include <ESPmDNS.h>
#endif
#ifdef ESP8266
#include <ESP8266WiFi.h>
#endif

#include "PluginManager.h"
#include "brightness_schedule.h"
#include "config.h"
#include "local_config.h"
#include "scheduler.h"
#include "timing.h"

#if defined(ENABLE_AUDIO_WAVE) && ENABLE_AUDIO_WAVE
#include "plugins/AudioWavePlugin.h"
#endif
#include "plugins/Blob.h"
#include "plugins/BubblesPlugin.h"
#include "plugins/CirclePlugin.h"
#include "plugins/ConstellationsPlugin.h"
#include "plugins/FireworkPlugin.h"
#include "plugins/LinesPlugin.h"
#include "plugins/MatrixRainPlugin.h"
#include "plugins/MeteorShowerPlugin.h"
#include "plugins/StarsPlugin.h"
#include "plugins/WavePlugin.h"

#ifdef ENABLE_SERVER
#if ENABLE_WL_CLOCK
#include "plugins/WLClockPlugin.h"
#endif
#include "plugins/WeatherPlugin.h"
#endif

#include "asyncwebserver.h"
#include "messages.h"
#include "mqtt.h"
#include "ota.h"
#include "screen.h"
#include "websocket.h"
#if ENABLE_ADAFRUIT_MQTT
#include "LampCommand.h"
#include <PubSubClient.h>
#include <deque>
#endif

#if ENABLE_ADAFRUIT_MQTT
// MQTT Stuff
WiFiClientSecure wifiClientIO;
PubSubClient mqttClient(wifiClientIO);
char mqttClientId[40] = {0};
unsigned long lastMqttConnectionAttempt = 0;
unsigned long mqttReconnectionBackoff = 5000;
const unsigned long maxMqttReconnectionBackoff = 60000;

const char *ROOT_CA = R"EOF(
-----BEGIN CERTIFICATE-----
MIIF3jCCA8agAwIBAgIQAf1tMPyjylGoG7xkDjUDLTANBgkqhkiG9w0BAQwFADCB
iDELMAkGA1UEBhMCVVMxEzARBgNVBAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0pl
cnNleSBDaXR5MR4wHAYDVQQKExVUaGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNV
BAMTJVVTRVJUcnVzdCBSU0EgQ2VydGlmaWNhdGlvbiBBdXRob3JpdHkwHhcNMTAw
MjAxMDAwMDAwWhcNMzgwMTE4MjM1OTU5WjCBiDELMAkGA1UEBhMCVVMxEzARBgNV
BAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0plcnNleSBDaXR5MR4wHAYDVQQKExVU
aGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNVBAMTJVVTRVJUcnVzdCBSU0EgQ2Vy
dGlmaWNhdGlvbiBBdXRob3JpdHkwggIiMA0GCSqGSIb3DQEBAQUAA4ICDwAwggIK
AoICAQCAEmUXNg7D2wiz0KxXDXbtzSfTTK1Qg2HiqiBNCS1kCdzOiZ/MPans9s/B
3PHTsdZ7NygRK0faOca8Ohm0X6a9fZ2jY0K2dvKpOyuR+OJv0OwWIJAJPuLodMkY
tJHUYmTbf6MG8YgYapAiPLz+E/CHFHv25B+O1ORRxhFnRghRy4YUVD+8M/5+bJz/
Fp0YvVGONaanZshyZ9shZrHUm3gDwFA66Mzw3LyeTP6vBZY1H1dat//O+T23LLb2
VN3I5xI6Ta5MirdcmrS3ID3KfyI0rn47aGYBROcBTkZTmzNg95S+UzeQc0PzMsNT
79uq/nROacdrjGCT3sTHDN/hMq7MkztReJVni+49Vv4M0GkPGw/zJSZrM233bkf6
c0Plfg6lZrEpfDKEY1WJxA3Bk1QwGROs0303p+tdOmw1XNtB1xLaqUkL39iAigmT
Yo61Zs8liM2EuLE/pDkP2QKe6xJMlXzzawWpXhaDzLhn4ugTncxbgtNMs+1b/97l
c6wjOy0AvzVVdAlJ2ElYGn+SNuZRkg7zJn0cTRe8yexDJtC/QV9AqURE9JnnV4ee
UB9XVKg+/XRjL7FQZQnmWEIuQxpMtPAlR1n6BB6T1CZGSlCBst6+eLf8ZxXhyVeE
Hg9j1uliutZfVS7qXMYoCAQlObgOK6nyTJccBz8NUvXt7y+CDwIDAQABo0IwQDAd
BgNVHQ4EFgQUU3m/WqorSs9UgOHYm8Cd8rIDZsswDgYDVR0PAQH/BAQDAgEGMA8G
A1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQEMBQADggIBAFzUfA3P9wF9QZllDHPF
Up/L+M+ZBn8b2kMVn54CVVeWFPFSPCeHlCjtHzoBN6J2/FNQwISbxmtOuowhT6KO
VWKR82kV2LyI48SqC/3vqOlLVSoGIG1VeCkZ7l8wXEskEVX/JJpuXior7gtNn3/3
ATiUFJVDBwn7YKnuHKsSjKCaXqeYalltiz8I+8jRRa8YFWSQEg9zKC7F4iRO/Fjs
8PRF/iKz6y+O0tlFYQXBl2+odnKPi4w2r78NBc5xjeambx9spnFixdjQg3IM8WcR
iQycE0xyNN+81XHfqnHd4blsjDwSXWXavVcStkNr/+XeTWYRUc+ZruwXtuhxkYze
Sf7dNXGiFSeUHM9h4ya7b6NnJSFd5t0dCy5oGzuCr+yDZ4XUmFF0sbmZgIn/f3gZ
XHlKYC6SQK5MNyosycdiyA5d9zZbyuAlJQG03RoHnHcAP9Dc1ew91Pq7P8yF1m9/
qS3fuQL39ZeatTXaw2ewh0qpKJ4jjv9cJ2vhsE/zB+4ALtRZh8tSQZXq9EfX7mRB
VXyNWQKV3WKdwrnuWih0hKWbt5DHDAff9Yk2dDLWKMGwsAvgnEzDHNb842m1R0aB
L6KCq9NjRHDEjf8tM7qtj3u1cIiuPhnPQCjY/MiQu12ZIvVS5ljFH4gxQ+6IHdfG
jjxDah2nGN59PRbxYvnKkKj9
-----END CERTIFICATE-----
)EOF";

// Commands that switch or draw something wait here while the screen is busy,
// e.g. showing a plugin number. Only used from loop().
std::deque<LampCommand> pendingLampCommands;
constexpr size_t MAX_PENDING_LAMP_COMMANDS = 8;
constexpr int ALEXA_MESSAGE_ID = 9000;
constexpr int MIN_STEPPED_BRIGHTNESS_PERCENT = 5;
#endif

BfButton btn(BfButton::STANDALONE_DIGITAL, PIN_BUTTON, true, LOW);

unsigned long previousMillis = 0;
unsigned long interval = 30000;

PluginManager pluginManager;
#ifdef ESP32
DRAM_ATTR volatile SYSTEM_STATUS currentStatus = NONE;
#else
volatile SYSTEM_STATUS currentStatus = NONE;
#endif
WiFiManager wifiManager;

// SNTP stores the pointer it is given instead of copying the string, so these
// have to outlive the configTzTime() call below.
String ntpServer;
String tzInfo;

unsigned long lastConnectionAttempt = 0;
const unsigned long connectionInterval = 10000;
unsigned long reconnectionBackoff = 5000;            // Start with 5 seconds
const unsigned long maxReconnectionBackoff = 300000; // Max 5 minutes
uint8_t reconnectionAttempts = 0;

// Replaces the DNS servers handed out by DHCP while keeping DHCP for the IP
// itself. A DHCP lease renewal resets them, so this is re-applied from loop().
void applyDnsOverride()
{
#if defined(ESP32) && defined(DNS_OVERRIDE_1)
  if (WiFi.status() != WL_CONNECTED)
  {
    return;
  }

  IPAddress dns1;
  dns1.fromString(DNS_OVERRIDE_1);
  if (WiFi.dnsIP(0) == dns1)
  {
    return;
  }

  WiFi.STA.dnsIP(0, dns1);
#ifdef DNS_OVERRIDE_2
  IPAddress dns2;
  dns2.fromString(DNS_OVERRIDE_2);
  WiFi.STA.dnsIP(1, dns2);
#endif
  Serial.printf("DNS set to %s\n", WiFi.dnsIP(0).toString().c_str());
#endif
}

void connectToWiFi()
{
  // if a WiFi setup AP was started, reboot is required to clear routes
  bool wifiWebServerStarted = false;
  wifiManager.setWebServerCallback([&wifiWebServerStarted]() { wifiWebServerStarted = true; });

  wifiManager.setHostname(WIFI_HOSTNAME);

#if defined(IP_ADDRESS) && defined(GWY) && defined(SUBNET) && defined(DNS1)
  auto ip = IPAddress();
  ip.fromString(IP_ADDRESS);

  auto gwy = IPAddress();
  gwy.fromString(GWY);

  auto subnet = IPAddress();
  subnet.fromString(SUBNET);

  auto dns = IPAddress();
  dns.fromString(DNS1);

  wifiManager.setSTAStaticIPConfig(ip, gwy, subnet, dns);
#endif

  wifiManager.setConnectRetries(10);
  wifiManager.setConnectTimeout(10);
  wifiManager.setConfigPortalTimeout(180);
  wifiManager.setWiFiAutoReconnect(true);
  wifiManager.autoConnect(WIFI_MANAGER_SSID);

#ifdef ESP32
  if (MDNS.begin(WIFI_HOSTNAME))
  {
    MDNS.addService("http", "tcp", 80);
    MDNS.setInstanceName(WIFI_HOSTNAME);
  }
  else
  {
    Serial.println("Could not start mDNS!");
  }
#endif

  if (wifiWebServerStarted)
  {
    // Reboot required, otherwise wifiManager server interferes with our server
    Serial.println("Done running WiFi Manager webserver - rebooting");
    ESP.restart();
  }

  applyDnsOverride();

  lastConnectionAttempt = millis();
}

#if ENABLE_ADAFRUIT_MQTT
uint8_t brightnessFromPercent(int percent)
{
  return static_cast<uint8_t>((percent * MAX_BRIGHTNESS + 50) / 100);
}

void setLampBrightness(int percent)
{
  const uint8_t brightness = brightnessFromPercent(percent);
  // during the night schedule only the current night changes
  if (!ScheduledBrightness.overrideActive(brightness))
  {
    Screen.setBaseBrightness(brightness, true);
    ScheduledBrightness.update();
  }
}

// a command that should be visible also switches the display on
void wakeDisplay()
{
  if (!Screen.isPowered())
  {
    Screen.setPower(true);
  }
}

void setAudioStyle(int style)
{
  for (Plugin *plugin : pluginManager.getAllPlugins())
  {
    if (strcmp(plugin->getName(), "Audio Wave") != 0)
    {
      continue;
    }
    if (Scheduler.isActive || pluginManager.getActivePlugin() != plugin)
    {
      Scheduler.setActiveModeById(plugin->getId());
    }
    JsonDocument request;
    request["event"] = "audiowave";
    request["style"] = style;
    pluginManager.dispatchWebsocketHook(request);
    return;
  }
}

// Power and brightness never wait for the screen. Returns false for others.
bool runImmediateLampCommand(const LampCommand &command)
{
  switch (command.type)
  {
  case LampCommand::Type::Power:
    if (command.value == 0)
    {
      // a switch that is still waiting would turn the display on again
      pendingLampCommands.clear();
      Screen.setPower(false);
    }
    else
    {
      wakeDisplay();
      if (Screen.getCurrentBrightness() == 0)
      {
        setLampBrightness(50);
      }
    }
    return true;

  case LampCommand::Type::Brightness:
    setLampBrightness(command.value);
    if (command.value > 0)
    {
      wakeDisplay();
    }
    return true;

  case LampCommand::Type::BrightnessStep: {
    const int current = (Screen.getCurrentBrightness() * 100 + MAX_BRIGHTNESS / 2) / MAX_BRIGHTNESS;
    // "darker" should not switch the display off, nor brighten a dimmer one
    const int lowest = min(current, MIN_STEPPED_BRIGHTNESS_PERCENT);
    setLampBrightness(constrain(current + command.value, lowest, 100));
    if (command.value > 0)
    {
      wakeDisplay();
    }
    return true;
  }

  default:
    return false;
  }
}

void runScreenLampCommand(const LampCommand &command)
{
  wakeDisplay();
  switch (command.type)
  {
  case LampCommand::Type::Mode:
    Scheduler.setActiveModeById(command.value);
    break;
  case LampCommand::Type::NextMode:
    Scheduler.clearSchedule();
    pluginManager.activateNextPlugin();
    break;
  case LampCommand::Type::PreviousMode:
    Scheduler.clearSchedule();
    pluginManager.activatePreviousPlugin();
    break;
  case LampCommand::Type::AudioStyle:
    setAudioStyle(command.value);
    break;
  case LampCommand::Type::Message:
    Messages.add(command.text, 0, ALEXA_MESSAGE_ID);
    break;
  default:
    break;
  }
}

void mqttCallback(char *topic, byte *payload, unsigned int length)
{
  (void)topic;

  const LampCommand command = LampCommand::parse(reinterpret_cast<const char *>(payload), length);
  const bool unknownMode = command.type == LampCommand::Type::Mode &&
                           command.value > static_cast<int>(pluginManager.getNumPlugins()) &&
                           command.value != AMBIANCE_MODE_ID;
  if (command.type == LampCommand::Type::Invalid || unknownMode)
  {
    Serial.println("[MQTT] Ignoring invalid command");
    return;
  }

  Serial.printf("[MQTT] Command type %u, value %d\n",
                static_cast<unsigned>(command.type),
                command.value);
  if (runImmediateLampCommand(command))
  {
#ifdef ENABLE_SERVER
    sendInfo();
#endif
    return;
  }

  if (pendingLampCommands.size() >= MAX_PENDING_LAMP_COMMANDS)
  {
    pendingLampCommands.pop_front();
  }
  pendingLampCommands.push_back(command);
}

void processPendingLampCommands()
{
  if (pendingLampCommands.empty() || currentStatus != NONE)
  {
    return;
  }

  const LampCommand command = pendingLampCommands.front();
  pendingLampCommands.pop_front();
  runScreenLampCommand(command);
#ifdef ENABLE_SERVER
  sendInfo();
#endif
}

void configureMQTT()
{
  mqttClient.setServer(MQTT_server, MQTT_port);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setSocketTimeout(5);

#ifdef ESP32
  const uint16_t chipId = static_cast<uint16_t>(ESP.getEfuseMac());
#else
  const uint16_t chipId = static_cast<uint16_t>(ESP.getChipId());
#endif
  snprintf(mqttClientId, sizeof(mqttClientId), "%s-%04X", WIFI_HOSTNAME, chipId);
}

void maintainMQTT()
{
  if (WiFi.status() != WL_CONNECTED)
  {
    return;
  }

  if (mqttClient.connected())
  {
    mqttClient.loop();
    return;
  }

  const unsigned long now = millis();
  if (now - lastMqttConnectionAttempt < mqttReconnectionBackoff)
  {
    return;
  }

  lastMqttConnectionAttempt = now;
  Serial.printf("[MQTT] Connecting as %s...\n", mqttClientId);

  if (mqttClient.connect(mqttClientId, MQTT_username, MQTT_key))
  {
    mqttClient.subscribe(MQTT_topic);
    mqttReconnectionBackoff = 5000;
    Serial.println("[MQTT] Connected");
  }
  else
  {
    Serial.printf("[MQTT] Connection failed, state=%d\n", mqttClient.state());
    mqttReconnectionBackoff = min(mqttReconnectionBackoff * 2, maxMqttReconnectionBackoff);
  }
}
#endif

// Holding the button while powering on for WIFI_RESET_HOLD_MS clears the
// stored WiFi credentials, so the WiFiManager setup portal starts afterwards.
void checkWiFiResetOnBoot()
{
  if (digitalRead(PIN_BUTTON) != LOW)
  {
    return;
  }

  Serial.println("Button held on boot, keep holding to reset WiFi...");
  const unsigned long start = millis();
  while (millis() - start < WIFI_RESET_HOLD_MS)
  {
    if (digitalRead(PIN_BUTTON) != LOW)
    {
      Serial.println("Button released, WiFi reset cancelled");
      return;
    }
    delay(10);
  }

  Serial.println("Resetting WiFi settings");
  wifiManager.resetSettings();
}

void pressHandler(BfButton *btn, BfButton::press_pattern_t pattern)
{
  switch (pattern)
  {
  case BfButton::SINGLE_PRESS:
    // a press only wakes a display that was switched off remotely
    if (!Screen.isPowered())
    {
      Screen.setPower(true);
      sendInfo();
    }
    else if (currentStatus != LOADING)
    {
      Scheduler.clearSchedule();
      pluginManager.activateNextPlugin();
    }
    break;

  case BfButton::LONG_PRESS:
    if (!Screen.isPowered())
    {
      Screen.setPower(true);
      sendInfo();
    }
    else if (currentStatus != LOADING)
    {
      pluginManager.activatePersistedPlugin();
    }
    break;
  }
}

void baseSetup()
{
  Serial.begin(115200);

  pinMode(PIN_LATCH, OUTPUT);
  pinMode(PIN_CLOCK, OUTPUT);
  pinMode(PIN_DATA, OUTPUT);
  pinMode(PIN_ENABLE, OUTPUT);
  // BfButton sets the pull-up in its global constructor, which runs before
  // the core is initialised and can get lost; apply it again here.
  pinMode(PIN_BUTTON, INPUT_PULLUP);

#ifndef ESP8266
  // Keep the matrix dark until Screen.setup(): the shift registers hold random data
  // after power-on, which would light LEDs at full current during WiFi start-up.
  digitalWrite(PIN_ENABLE, HIGH);
#endif
  digitalWrite(PIN_LATCH, LOW);
  for (int i = 0; i < ROWS * COLS; i++)
  {
    digitalWrite(PIN_DATA, LOW);
    digitalWrite(PIN_CLOCK, HIGH);
    digitalWrite(PIN_CLOCK, LOW);
  }
  digitalWrite(PIN_LATCH, HIGH);

#if !defined(ESP32) && !defined(ESP8266)
  Screen.setup();
#endif

  // Initialize configuration system (always safe)
  config.begin();

// server
#ifdef ENABLE_SERVER
  checkWiFiResetOnBoot();
  connectToWiFi();

  // set time server using config values
  // NOTE: lwIP SNTP stores the server-name pointer without copying it, so the
  // String must outlive this call. Keep them static so their buffers persist.
  static String tzInfo = config.getTzInfo();
  static String ntpServer = config.getNtpServer();
  configTzTime(tzInfo.c_str(), ntpServer.c_str());

  initOTA(server);
  initWebsocketServer(server);
  initWebServer();
#endif
#ifdef ENABLE_MQTT
  initMqtt();
#endif

  // Keep this customized registry in its historical order. Plugin IDs are
  // persisted by the scheduler and active-plugin storage, so reordering this
  // list silently changes the user's saved selections.
  pluginManager.addPlugin(new StarsPlugin());
  pluginManager.addPlugin(new LinesPlugin());
  pluginManager.addPlugin(new CirclePlugin());
  pluginManager.addPlugin(new MatrixRainPlugin());
  pluginManager.addPlugin(new FireworkPlugin());

#ifdef ENABLE_SERVER
#if ENABLE_WL_CLOCK
  pluginManager.addPlugin(new WLClockPlugin());
#endif
  pluginManager.addPlugin(new WeatherPlugin());
#endif
  pluginManager.addPlugin(new BlobPlugin());
  pluginManager.addPlugin(new WavePlugin());
  pluginManager.addPlugin(new BubblesPlugin());
  pluginManager.addPlugin(new MeteorShowerPlugin());
#if defined(ENABLE_AUDIO_WAVE) && ENABLE_AUDIO_WAVE
  pluginManager.addPlugin(new AudioWavePlugin());
#endif
  pluginManager.addPlugin(new ConstellationsPlugin());
  Screen.clear();
  pluginManager.init();
  Scheduler.init();

  btn.onPress(pressHandler).onDoublePress(pressHandler).onPressFor(pressHandler, 1000);
}

// everything that draws or switches plugins, run from the same task as the
// active plugin so two tasks never write the screen buffer at the same time
void runScreenJobs()
{
  static uint8_t jobCounter = 0;

  if (currentStatus == NONE)
  {
    Scheduler.update();
    ScheduledBrightness.update();

    if ((jobCounter++ & 0x03) == 0)
    {
      Messages.scrollMessageEveryMinute();
    }
  }
}

#ifdef ESP32
TaskHandle_t screenDrawingTaskHandle = NULL;

void screenDrawingTask(void *parameter)
{
  ScheduledBrightness.init();
  for (;;)
  {
    runScreenJobs();
    pluginManager.runActivePlugin();
    vTaskDelay(1);
  }
}

TaskHandle_t buttonTaskHandle = NULL;

// Polls the button in its own task so it keeps working while loop() is
// blocked, e.g. by WiFiManager (re)connecting or its config portal.
void buttonTask(void *parameter)
{
  for (;;)
  {
    btn.read();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void setup()
{
  // started before baseSetup() so it runs during the blocking WiFi connect;
  // press callbacks are only registered at the end of baseSetup()
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  xTaskCreatePinnedToCore(buttonTask,
                          "buttonTask",
                          4096,
                          NULL,
                          1,
                          &buttonTaskHandle,
                          ARDUINO_RUNNING_CORE);
  baseSetup();
#if ENABLE_ADAFRUIT_MQTT
  wifiClientIO.setCACert(adafruit_ca); // AdafruitIO CA setup for secure MQTT
  wifiClientIO.setHandshakeTimeout(5);
  configureMQTT();
#endif
  // the timer interrupt is bound to the core it is created on, keep it on
  // core 1 so WiFi interrupts on core 0 do not delay it and jitter the PWM
  Screen.setup();
  // from here on plugin switches and websocket hooks are handed to the screen task
  pluginManager.enableScreenTask();
  xTaskCreatePinnedToCore(screenDrawingTask,
                          "screenDrawingTask",
                          10000,
                          NULL,
                          1,
                          &screenDrawingTaskHandle,
                          0);
}
#endif
#ifdef ESP8266
void setup()
{
  baseSetup();
  // nothing called the old screenDrawingTask(), so the screen never started
  Screen.setup();
  ScheduledBrightness.init();
  Scheduler.start();
}
#endif

void loop()
{
#ifndef ESP32
  btn.read();
#endif

#ifdef ENABLE_SERVER
  ElegantOTA.loop();
#endif

#ifndef ESP32
  runScreenJobs();
  pluginManager.runActivePlugin();
#endif

  // Check WiFi less frequently with exponential backoff
  if (WiFi.status() != WL_CONNECTED)
  {
    unsigned long currentMillis = millis();
    if (currentMillis - lastConnectionAttempt >= reconnectionBackoff)
    {
      Serial.println("WiFi disconnected, attempting reconnection...");
      connectToWiFi();

      // Exponential backoff: double the wait time, up to max
      reconnectionAttempts++;
      reconnectionBackoff = min(reconnectionBackoff * 2, maxReconnectionBackoff);
    }
  }
  else
  {
    if (reconnectionAttempts > 0)
    {
      Serial.println("WiFi reconnected successfully");
      reconnectionAttempts = 0;
      reconnectionBackoff = 5000;
    }
    // a DHCP renewal can reset the DNS servers, a check every few seconds is enough
    static NonBlockingDelay dnsTimer;
    if (dnsTimer.isReady(5000))
    {
      applyDnsOverride();
    }
  }

#if ENABLE_ADAFRUIT_MQTT
  maintainMQTT();
  processPendingLampCommands();
#endif

#ifdef ENABLE_SERVER
  static unsigned long lastLiveFrameMillis = 0;
  const unsigned long currentMillis = millis();
  if (currentMillis - lastLiveFrameMillis >= 100)
  {
    lastLiveFrameMillis = currentMillis;
    sendLiveFrame();
  }

#ifdef ENABLE_MQTT
  mqttLoop();
#endif

  static NonBlockingDelay cleanupTimer;
  if (cleanupTimer.isReady(1000))
  {
    cleanUpClients();
  }
#endif
#ifdef ESP32
  vTaskDelay(1);
#else
  delay(1);
#endif
}
