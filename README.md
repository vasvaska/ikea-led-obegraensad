<!-- markdownlint-disable MD024 MD033 -->

# MagicLamp: IKEA OBEGRÄNSAD with a music visualiser

Custom firmware that turns the IKEA OBEGRÄNSAD LED wall lamp into a 16×16 display. It listens to your
music, shows the weather and the next departures, runs a set of ambient animations, and is controlled
from a web page on your own network.

This is a fork of [ph1p/ikea-led-obegraensad](https://github.com/ph1p/ikea-led-obegraensad), which did the
hard work of opening up the lamp. This version adds sound, voice control and its own selection of
animations. See [Credits](#credits) for who did what.

**Audio Wave reacting to music (turn the sound on):**

https://github.com/user-attachments/assets/46222c16-51b4-4458-968d-b1127fec356d

> **⚠ Disclaimer**: You follow these instructions at your own risk. The mod opens the lamp and replaces its
> controller, which can damage it.

## Contents

- [What it does](#what-it-does)
- [Display modes](#display-modes)
- [Audio Wave](#audio-wave)
- [Hardware](#hardware)
- [Installing the firmware](#installing-the-firmware)
- [Using the lamp](#using-the-lamp)
- [Updating over WiFi](#updating-over-wifi)
- [Alexa and Adafruit IO](#alexa-and-adafruit-io)
- [Home Assistant](#home-assistant)
- [HTTP API](#http-api)
- [WebSocket](#websocket)
- [Plugins that are not switched on](#plugins-that-are-not-switched-on)
- [Development](#development)
- [Troubleshooting](#troubleshooting)
- [Credits](#credits)

## What it does

- **Music visualiser** with a microphone inside the lamp, three styles, and levels that adjust themselves
  to the room.
- **Web interface** with a live preview, brightness, rotation, on/off, a mode scheduler and settings.
- **Night Mode** that dims the lamp between two times of day.
- **Hardware dimming** on ESP32. The whole panel is dimmed with a 20 kHz signal, so fades stay smooth even
  at very low brightness.
- **Voice control** through a custom Alexa skill in German and English.
- **Home Assistant** support over MQTT, with automatic discovery.
- **No IP address to remember.** On ESP32 the lamp announces itself as `http://<hostname>.local`.
- **Updates over WiFi**, once the first version is installed over USB.
- **HTTP and WebSocket APIs** for your own scripts.

## Display modes

| ID  | Mode           | What it shows                                                    |
| :-: | -------------- | ---------------------------------------------------------------- |
|  1  | Stars          | Animation                                                        |
|  2  | Lines          | Animation                                                        |
|  3  | Circle         | Animation                                                        |
|  4  | Matrix Rain    | Animation                                                        |
|  5  | Firework       | Animation                                                        |
|  6  | WL Clock       | Time, plus the next two Wiener Linien departures as bars         |
|  7  | Weather        | Temperature and an icon, from [wttr.in](https://wttr.in)         |
|  8  | Blobs          | Animation                                                        |
|  9  | Wave           | Animation                                                        |
| 10  | Bubbles        | Animation                                                        |
| 11  | Meteor Shower  | Animation                                                        |
| 12  | Audio Wave     | Live [music visualiser](#audio-wave)                             |
| 13  | Constellations | Animation                                                        |
| 14  | Ambiance       | Cycles through the ten animations, alternating calm and lively   |

**WL Clock** draws the time in large digits. The bar up the left edge is the next departure and the bar
along the bottom is the one after it, with one pixel per minute up to 15.

**Ambiance** is not an animation of its own but a fixed playlist that takes about eight minutes. It leaves
out WL Clock, Weather and Audio Wave. Starting it does not overwrite a schedule you saved.

> **The IDs above are for the full ESP32-S3 build with a `vassecrets.h` file.** IDs are handed out in order,
> so they shift when a mode is left out: WL Clock needs [`vassecrets.h`](#2-add-your-private-settings-optional),
> and Audio Wave is only in the `esp32s3` builds. Ambiance uses the IDs in this table, so without those two
> modes its playlist does not match. `GET /api/info` lists the IDs your lamp really uses.

## Audio Wave

Audio Wave listens through an INMP441 I2S microphone and draws what it hears. The sound is
processed on the lamp itself and is never recorded or sent anywhere.

### Styles

Choose the style in the web interface while Audio Wave is running. The lamp remembers it.

| Style              | `style` | What it looks like                                                      |
| ------------------ | :-----: | ----------------------------------------------------------------------- |
| **Wave** (default) |    0    | A waveform that scrolls across the panel                                |
| **Ripples**        |    1    | A round glow that grows from the centre, with a ring for each beat      |
| **Centre out**     |    2    | The wave opens from the middle towards both sides, at half the speed    |

Ripples takes its beats from the bass, or from the overall loudness when there is little bass. All three
styles use the settings below.

### Settings

| Setting              | Range        | What it does                                                         |
| -------------------- | ------------ | -------------------------------------------------------------------- |
| Automatic adjustment | on / off     | Follows the volume of the music and the noise in the room. On by default |
| Gain                 | 0.01 to 2.00 | Sensitivity. Only used when automatic adjustment is off              |
| Noise floor          | 0 to 0.500   | Sound below this is ignored. Only used when automatic adjustment is off |
| Beat contrast        | 0.01 to 3.00 | How much darker the gaps between beats are                           |
| Gradient steepness   | 0.01 to 3.00 | How quickly the light fades away from the centre                     |

<details>
<summary><b>How automatic adjustment works</b></summary>

- **Slow for volume, fast for beats.** The lamp tracks the average loudness of the last second and ignores
  single loud bangs. Beats are followed separately, with an 8 ms attack and a 70 ms release.
- **It only moves for real changes.** The volume has to stay more than 3 dB louder for half a second, or
  more than 3 dB quieter for a full second, before the lamp accepts a new level. It then moves there
  smoothly, so a quiet passage does not make the picture jump.
- **Quiet rooms stay dark.** Nothing is drawn while the one-second loudness is below 0.20, and the picture
  is at full height from 0.28. These values were tuned to one room with a PC fan. If yours is quieter or
  louder, change `QUIET_RMS` and `AUDIBLE_RMS` in `include/AudioAutoLevel.h`.
- **It needs a second to start** because it first listens to the room.
- **Learned levels are not saved.** Only your own settings and the on/off choice survive a restart.

Beat contrast is also balanced against the brightness you set, so quieter beats stay visible on a dimmed
lamp.

</details>

<details>
<summary><b>Reading the live values</b></summary>

Send `{"event": "audiowave"}` to the [WebSocket](#websocket) at `/ws`. The `info` reply then includes, among
others:

| Field                                                          | Meaning                                    |
| -------------------------------------------------------------- | ------------------------------------------ |
| `audioWaveRawRMS`                                              | Loudness of the latest sample block        |
| `audioWaveWindowRMS`                                           | Loudness over the last second              |
| `audioWaveBaseline`                                            | The volume level currently accepted        |
| `audioWaveLearnedFloor`, `audioWaveReference`                  | Learned noise floor and loud level         |
| `audioWaveAmplitude`                                           | What is being drawn                        |
| `audioWavePendingUpSeconds`, `audioWavePendingDownSeconds`     | How long a volume change has been building |
| `audioWaveSampleAgeMs`, `audioWaveMaxSampleGapMs`              | Whether the microphone is keeping up       |

</details>

## Hardware

### What you need

- An IKEA OBEGRÄNSAD LED wall lamp
- A **Seeed Studio XIAO ESP32-S3**. This is what this version is built for and tested on
- An **INMP441** I2S microphone, for Audio Wave
- A soldering iron, thin wire, and double-sided tape to close the back

[Other boards](#other-boards) work too, but without Audio Wave.

### Opening the lamp

IKEA uses rivets instead of screws:

1. Push a screwdriver between the rivets and the back panel.
2. Carefully lever it open with a second tool.
3. Drilling the rivets out is cleaner, but permanent.

<img src="https://user-images.githubusercontent.com/15351728/200183585-39c1668d-665b-4c12-bcbb-387aec1d3874.JPG" width="60%" alt="The inside of the lamp with its four LED panels" />

Inside are four identical panels with 64 LEDs each. You need the lowest one, which has six connectors along
the bottom edge for your board. **Remove the original microcontroller** at the top of that panel.

<img src="https://user-images.githubusercontent.com/86414213/205998862-e9962695-1328-49ea-b546-be592cbad3c2.jpg" width="90%" alt="The connectors on the lowest panel" />

### Wiring the XIAO ESP32-S3

<img width="500" alt="Wiring diagram for the XIAO ESP32-S3, the lamp and the INMP441 microphone" src="https://github.com/user-attachments/assets/01426889-4912-4d27-8101-cacff999456c" />

| Lamp             | XIAO ESP32-S3 |
| ---------------- | ------------- |
| GND              | GND           |
| VCC              | 5V (VUSB)     |
| EN (enable)      | D1 (GPIO2)    |
| IN (data)        | D10 (GPIO9)   |
| CLK (clock)      | D8 (GPIO7)    |
| CLA (latch)      | D7 (GPIO44)   |
| Button, one end  | D9 (GPIO8)    |
| Button, other end | GND          |

| INMP441 microphone | XIAO ESP32-S3 |
| ------------------ | ------------- |
| VDD                | 3V3           |
| GND                | GND           |
| L/R                | GND           |
| WS                 | D3 (GPIO4)    |
| SCK                | D4 (GPIO5)    |
| SD                 | D5 (GPIO6)    |

L/R has to go to GND, because the firmware only listens to the left channel. The pins are set in
[`include/constants.h`](include/constants.h). This wiring differs from the XIAO wiring in the original
project, which uses the pins that the microphone needs here.

In the lamp shown above, the board and the microphone both sit inside the case and the back is held on with
double-sided tape.

### Other boards

These have no Audio Wave. The ESP32, ESP32-C3 and ESP8266 columns match the pins in `include/constants.h`.
For the TTGO and Lolin boards, change them there first.

| Lamp              | ESP32  | ESP32-C3 | ESP8266 (NodeMCUv2, D1 mini) | TTGO LoRa32 | Lolin D32 (Pro) |
| ----------------- | :----: | :------: | :--------------------------: | :---------: | :-------------: |
| GND               |  GND   |   GND    |             GND              |     GND     |       GND       |
| VCC               |   5V   |    5V    |        VIN (NodeMCU), 5V (D1 mini) | 5V    |       USB       |
| EN (enable)       | GPIO26 |  GPIO3   |         GPIO16 (D0)          |    IO22     |     GPIO26      |
| IN (data)         | GPIO27 |  GPIO4   |         GPIO13 (D7)          |    IO23     |     GPIO27      |
| CLK (clock)       | GPIO14 |  GPIO5   |         GPIO14 (D5)          |    IO02     |     GPIO14      |
| CLA (latch)       | GPIO12 |  GPIO6   |          GPIO0 (D3)          |    IO15     |     GPIO12      |
| Button, one end   | GPIO16 |  GPIO7   |          GPIO2 (D4)          |    IO21     |     GPIO25      |
| Button, other end |  GND   |   GND    |             GND              |     GND     |       GND       |

ESP8266 boards also have no hardware dimming, WL Clock, Adafruit IO connection or `.local` name.

You can use the lamp's original button without extra wires. See
[this issue](https://github.com/ph1p/ikea-led-obegraensad/issues/79) by
[RBEGamer](https://github.com/RBEGamer).

## Installing the firmware

### 1. Get the code

Install [Visual Studio Code](https://code.visualstudio.com/) with the PlatformIO IDE extension, then:

```bash
git clone https://github.com/vasvaska/ikea-led-obegraensad.git
cd ikea-led-obegraensad
code .
```

PlatformIO downloads the libraries by itself.

### 2. Add your private settings (optional)

The code builds without any private settings. You then get the lamp without WL Clock and without the
Adafruit IO connection that Alexa uses.

For those, or to choose your own hostname and update password, copy the example file and fill it in:

```bash
cp include/vassecrets.example.h include/vassecrets.h
```

| Setting                                                               | Used for                                              |
| --------------------------------------------------------------------- | ----------------------------------------------------- |
| `WIFI_HOSTNAME`                                                       | The lamp's name, so `ikea-led` becomes `http://ikea-led.local` |
| `OTA_USERNAME`, `OTA_PASSWORD`                                        | Login for [updates over WiFi](#updating-over-wifi)    |
| `MQTT_server`, `MQTT_port`, `MQTT_username`, `MQTT_key`, `MQTT_topic` | [Adafruit IO](#alexa-and-adafruit-io) connection      |
| `adafruit_ca`                                                         | Root certificate for Adafruit IO, in PEM format       |
| `WIENER_LINIEN_URL`                                                   | Wiener Linien monitor request for your stop           |
| `wiener_linien_ca`                                                    | Root certificate for Wiener Linien, in PEM format     |

`vassecrets.h` is ignored by Git, so your values stay on your computer. Do not put them in any other file.

Defaults for the weather location, time zone, time server and pins are in `include/constants.h`. The first
three can be changed later in the web interface.

### 3. Build and upload over USB

The `esp32s3` and `esp32dev` environments are set up to upload over WiFi, which cannot work on a new board.
For the first upload, put a `;` in front of these lines of your environment in `platformio.ini`:

```ini
; extra_scripts = upload.py
; upload_protocol = custom
; custom_upload_url = http://magiclamp.local
; custom_username = admin
; custom_password = admin
```

Connect the board over USB and upload:

```bash
pio run -e esp32s3 -t upload
```

Or use the Build and Upload buttons in VS Code. Remove the `;` again afterwards.

| Environment                                | Board                                        |
| ------------------------------------------ | -------------------------------------------- |
| `esp32s3` (default)                        | XIAO ESP32-S3, with Audio Wave               |
| `esp32s3-ci`                               | The same, but ignores `vassecrets.h`         |
| `esp32dev`, `ESP32-wemos`                  | ESP32                                        |
| `esp32c3`                                  | ESP32-C3                                     |
| `nodemcuv2`, `d1_mini`, `d1_mini_pro-ota`  | ESP8266                                      |

### 4. Connect it to WiFi

1. On first start the lamp opens its own WiFi network called `IKEA`.
2. Connect to it with your phone or laptop.
3. Choose your home network on the page that opens and enter its password.
4. The lamp restarts and joins your network.

Now open `http://ikea-led.local`, or the hostname you chose. If that does not load, use the IP address from
your router or from the serial monitor (115200 baud).

To move the lamp to another network, hold the button for five seconds while plugging it in. This clears the
saved WiFi and brings the `IKEA` network back.

## Using the lamp

### Button

| Press                                  | What happens                                            |
| -------------------------------------- | ------------------------------------------------------- |
| Short press                            | Next mode. Also stops a running schedule                |
| Hold for one second                    | Back to your default mode                               |
| Any press while the display is off     | Turns the display on                                    |
| Hold for five seconds while powering on | Clears the saved WiFi                                  |

### Web interface

- **Display** has the live preview, the on/off button, mode, rotation, maximum brightness and Night Mode.
  **Set as default** picks the mode the lamp starts with. Audio Wave's settings appear here while it runs.
- **Scheduler** builds a playlist of modes, each with its own duration in seconds.
- **Settings** has the weather location, time zone, time server, whether the schedule starts by itself, the
  Home Assistant connection, and details such as WiFi signal and uptime.
- **Firmware Update** opens the [update page](#updating-over-wifi).

**Night Mode** sets a second brightness between two times of day, and may run past midnight. It waits until
the lamp has fetched the time from the internet.

## Updating over WiFi

Updates use [ElegantOTA](https://github.com/ayushsharma82/ElegantOTA).

> **Change the login.** `platformio.ini` in this repository contains `admin` / `admin`, and a build without
> `vassecrets.h` uses `admin` / `ikea-led-wall`. Both are public, and anyone on your network could install
> their own firmware with them.

Set your login in `include/vassecrets.h`:

```cpp
#define OTA_USERNAME "admin"
#define OTA_PASSWORD "your-password"
```

**From the browser:** open `http://<your-lamp>/update`, log in, and choose
`.pio/build/esp32s3/firmware.bin`.

**From PlatformIO:** give `platformio.ini` your lamp's address and the same login. The file is tracked by
Git, so read the password from an environment variable instead of writing it there:

```ini
custom_upload_url = http://ikea-led.local
custom_username = admin
custom_password = ${sysenv.LAMP_OTA_PASSWORD}
```

Then run `pio run -e esp32s3 -t upload`.

The lamp shows a **U** when the update starts and an **R** when it ends, and then restarts. Your settings are
kept.

## Alexa and Adafruit IO

With `vassecrets.h` filled in, an ESP32 lamp connects to an MQTT broker over TLS and listens on
`MQTT_topic`. It is meant for [Adafruit IO](https://io.adafruit.com), which the Alexa skill sends its
commands to.

| Message                             | What it does                      |
| ----------------------------------- | --------------------------------- |
| `mode:14`                           | Switches to that [mode](#display-modes) |
| `mode:next`, `mode:previous`        | Goes one mode forward or back     |
| `brightness:40`                     | Sets the brightness, in percent   |
| `brightness-step:20`, `brightness-step:-20` | Brighter or dimmer by that many percentage points |
| `power:on`, `power:off`             | Switches the display on or off    |
| `style:1`                           | Shows Audio Wave as Wave (0), Ripples (1) or Centre out (2) |
| `message:Hello`                     | Scrolls a text once, up to 120 bytes |
| `14`                                | Older form of `mode:14`           |

A command that should be visible also switches the display on. While Night Mode is active, a brightness
command applies until Night Mode ends and leaves the daytime brightness alone.

The skill understands German and English, for example *"Alexa, ask Light Matrix to show meteor shower"*,
*"Alexa, sage Licht Matrix, mach es heller"* or *"Alexa, sage Licht Matrix, Musik mit Ripples"*. The models, the Lambda function and the setup
steps are in [`alexa/README.md`](alexa/README.md).

## Home Assistant

### MQTT discovery

This connection is separate from Adafruit IO and is off by default.

1. Set up an MQTT broker in Home Assistant, for example the Mosquitto add-on.
2. In the lamp's web interface, open **Settings → MQTT / Home Assistant**, switch it on and enter the broker.
3. Save. The lamp appears in Home Assistant by itself.

You get a dimmable light, a mode picker, a next button, switches for the schedule and Night Mode, rotation, a
text field for messages, and sensors for the WiFi signal and IP address. The connection is not encrypted, so
use a broker on your own network.

<details>
<summary><b>MQTT topics, for use without Home Assistant</b></summary>

The base topic is `obegraensad/<last six digits of the MAC address>`, unless you set your own.

| Topic                   | Payload                                                           |
| ----------------------- | ----------------------------------------------------------------- |
| `<base>/status`         | `online` or `offline`, sent by the lamp                           |
| `<base>/state`          | Current state as JSON, sent by the lamp                           |
| `<base>/light/set`      | `ON`, `OFF`, or `{"state": "ON", "brightness": 120}`              |
| `<base>/plugin/set`     | Mode name or ID. Ambiance is not available here                   |
| `<base>/next/set`       | Anything                                                          |
| `<base>/schedule/set`   | `ON` or `OFF`                                                     |
| `<base>/night/set`      | `ON` or `OFF`                                                     |
| `<base>/rotation/set`   | `0`, `90`, `180` or `270`                                         |
| `<base>/message/set`    | Text, or JSON with the fields of the [message API](#messages)     |
| `<base>/message/remove` | Message ID                                                        |

</details>

### Other ways

- The [custom integration by HennieLP](https://github.com/HennieLP/ikea-led-obegraensad-Home-Assistant-Integration)
  was written for the original project and installs through HACS. It has not been tested with this version.
- `rest_command` works with the [HTTP API](#http-api):

  ```yaml
  rest_command:
    lamp_brightness:
      url: "http://ikea-led.local/api/brightness?value={{ value }}"
      method: PATCH
  ```

## HTTP API

The base URL is `http://<your-lamp>`. There is no login, so keep the lamp on a network you trust.

| Method and path                   | Parameters                                    | What it does                         |
| --------------------------------- | --------------------------------------------- | ------------------------------------ |
| `GET /api/info`                   |                                               | State, modes, schedule, device details |
| `GET /api/data`                   |                                               | Current picture: 256 raw bytes, one per pixel, before dimming |
| `PATCH /api/plugin`               | `id`                                          | Switches mode, including 14 for Ambiance |
| `PATCH /api/brightness`           | `value` (0 to 255)                            | Sets and saves the brightness        |
| `PATCH /api/power`                | `state` (`on`, `off`, `toggle`)               | Turns the display on or off          |
| `PUT /api/brightness-schedule`    | JSON body                                     | Sets Night Mode                      |
| `GET /api/message`                | see [Messages](#messages)                     | Scrolls a message                    |
| `GET /api/removemessage`          | `id`                                          | Removes a message                    |
| `POST /api/schedule`              | `schedule` (JSON list)                        | Saves and starts a schedule          |
| `GET /api/schedule/start`         |                                               | Starts the saved schedule            |
| `GET /api/schedule/stop`          |                                               | Stops it                             |
| `GET /api/schedule/clear`         |                                               | Deletes it                           |
| `GET /api/config`                 |                                               | Reads the settings                   |
| `POST /api/config`                | JSON body                                     | Changes the settings you include     |
| `POST /api/config/reset`          |                                               | Puts the settings back to default    |
| `GET /api/storage/clear`          |                                               | Deletes the saved display settings, such as brightness, default mode and schedule |

### Examples

```bash
# Start Audio Wave
curl -X PATCH "http://ikea-led.local/api/plugin?id=12"

# Night Mode at brightness 20, from 22:00 to 07:00
curl -X PUT "http://ikea-led.local/api/brightness-schedule" \
  -H "Content-Type: application/json" \
  -d '{"enabled": true, "startTime": "22:00", "endTime": "07:00", "brightness": 20}'

# Stars for one minute, then Bubbles for two
curl -X POST "http://ikea-led.local/api/schedule" \
  -d 'schedule=[{"pluginId":1,"duration":60},{"pluginId":10,"duration":120}]'

# Change the weather location
curl -X POST "http://ikea-led.local/api/config" \
  -H "Content-Type: application/json" \
  -d '{"weatherLocation": "Vienna"}'
```

Most calls answer with `{"status": "success", "message": "..."}`. Errors look like
`{"error": true, "message": "..."}`.

### Messages

```bash
curl "http://ikea-led.local/api/message?text=Hello&id=1&repeat=3"
```

| Parameter      | Default | Meaning                                                            |
| -------------- | :-----: | ------------------------------------------------------------------ |
| `text`         |         | Text to scroll                                                     |
| `graph`        |         | Comma-separated numbers, drawn as a scrolling graph                |
| `miny`, `maxy` | 0, 15   | Range of the graph                                                 |
| `repeat`       |    0    | How often to show it again, once a minute. `-1` repeats until removed |
| `id`           |    0    | Needed to remove it later. A new message replaces one with the same ID |
| `delay`        |   50    | Milliseconds per scroll step                                       |

Messages need the lamp to know the time, so they do not appear while it is offline.

## WebSocket

The web interface talks to the lamp over `ws://<your-lamp>/ws`, and you can too. Every message is JSON with an
`event`:

| `event`               | Other fields                                                              |
| --------------------- | ------------------------------------------------------------------------- |
| `info`                | None. Asks for the full state                                             |
| `plugin`              | `plugin` (mode ID)                                                        |
| `persist-plugin`      | None. Makes the current mode the default                                  |
| `brightness`          | `brightness` (0 to 255)                                                   |
| `power`               | `power` (`true` or `false`)                                               |
| `rotate`              | `direction` (`left` or `right`)                                           |
| `brightness-schedule` | The same fields as the Night Mode example above                           |
| `live-preview`        | `enabled`. Turns the live picture on or off for this connection           |
| `audiowave`           | Any of `style`, `autoAdjust`, `gain`, `noiseFloor`, `contrast`, `gradient`. Only while Audio Wave is running |

The lamp answers with `info` messages, and sends the live picture as 256 raw bytes, at most ten times a
second and only when it changes.

## Plugins that are not switched on

The original project's other plugins are still in the source code but are not part of this firmware. They
include Draw, Animation, Game of Life, Breakout, Snake, Clock, Big Clock, Pong Clock, Rain, ArtNet and DDP.

To add one, include its header in `src/main.cpp` and register it **after** the existing plugins:

```cpp
#include "plugins/SnakePlugin.h"

pluginManager.addPlugin(new SnakePlugin());
```

Keep the existing order, because schedules, the default mode, Alexa and Ambiance all use the IDs. A 14th
plugin would also take ID 14, so change `AMBIANCE_MODE_ID` in `include/scheduler.h` and the Alexa models if
you add one.

The web interface shows the Animation Creator when the Animation plugin is registered. With DDP registered,
the included `ddp.py` can draw on the lamp over the network:

```bash
python3 ddp.py fill 128 --ip 192.168.178.50
python3 ddp.py pixels --ip 192.168.178.50 -p 0 0 255 -p 15 15 128
python3 ddp.py clear --ip 192.168.178.50
```

The [original README](https://github.com/ph1p/ikea-led-obegraensad#readme) describes these plugins and the
DDP packet format.

## Development

| Folder or file   | Contents                                                          |
| ---------------- | ----------------------------------------------------------------- |
| `src/`, `include/` | Firmware. Each display mode is in `plugins/`                    |
| `frontend/`      | Web interface, written with SolidJS and Tailwind CSS              |
| `alexa/`         | Alexa interaction models and Lambda function                      |
| `tests/`         | Tests for the audio and Alexa code that run on your computer      |
| `platformio.ini` | Boards and build options                                          |

### Writing a plugin

A plugin draws on `Screen`, a 16×16 grid with brightness from 0 to 255. Create
`include/plugins/MyPlugin.h`:

```cpp
#pragma once

#include "PluginManager.h"

class MyPlugin : public Plugin
{
public:
  void setup() override;               // when the mode starts
  void loop() override;                // again and again while it runs
  const char *getName() const override; // name in the web interface

  void teardown() override;                           // optional, when it stops
  void websocketHook(JsonDocument &request) override; // optional, for its own settings
};
```

And `src/plugins/MyPlugin.cpp`:

```cpp
#include "plugins/MyPlugin.h"

void MyPlugin::setup()
{
  Screen.clear();
}

void MyPlugin::loop()
{
  Screen.setPixel(7, 7, 1, 255); // x, y, on, brightness
}

const char *MyPlugin::getName() const
{
  return "My Plugin";
}

void MyPlugin::teardown()
{
}

void MyPlugin::websocketHook(JsonDocument &request)
{
}
```

Then register it as described [above](#plugins-that-are-not-switched-on).

### Web interface

You need Node.js and [pnpm](https://pnpm.io/).

```bash
cd frontend
cp .env.example .env   # then set your lamp's address in it
pnpm install
pnpm dev               # http://localhost:3000, reloads as you edit
pnpm build             # writes the finished page to src/webgui.cpp
```

`src/webgui.cpp` is generated and committed, and the automatic checks fail if it is out of date. Run
`pnpm build` before you commit, and never edit that file by hand. `docker compose run node` does the same
build without installing Node.js.

`pnpm lint` and `pnpm format` run from the main folder, after `pnpm install` there.

### Tests

The audio code can be tested without a lamp, using any C++17 compiler:

```bash
g++ -std=c++17 -Wall -Wextra -Werror -Iinclude tests/audio_auto_level_test.cpp -o audio_auto_level_test
./audio_auto_level_test

g++ -std=c++17 -Wall -Wextra -Werror -Iinclude tests/audio_wave_styles_test.cpp -o audio_wave_styles_test
./audio_wave_styles_test
g++ -std=c++17 -Wall -Wextra -Werror -Iinclude tests/lamp_command_test.cpp -o lamp_command_test
./lamp_command_test
python3 -m unittest discover tests
```

GitHub also builds the web interface and the firmware for every pull request, with the default settings.

### Updates from the original project

Fixes and core features are merged from the original project from time to time. Its new plugins are left out
on purpose, to keep the selection small.

## Troubleshooting

**The panel flickers**

- Check every solder joint, VCC first, and look for loose wires.
- Use a power supply that is strong enough, and try connecting it directly to the microcontroller board.

**The board keeps restarting, or the panel stays black**

The voltage may drop too low when many LEDs are lit. Power the board and the panel separately: cut the 5V
wire between them, insulate both ends, and use two USB outputs of 10 W each. Keep GND connected. You can then
also upload over USB without opening the lamp.

**`http://<hostname>.local` does not open**

Use the IP address instead. Some routers and guest networks block `.local` names, and ESP8266 boards do not
support them.

**Uploading over WiFi fails**

The login in `platformio.ini` has to match the one the lamp was built with. If in doubt, upload the file at
`http://<your-lamp>/update`.

**Audio Wave stays dark**

Check that the microphone's L/R pin is connected to GND, then play music louder or closer to the lamp. If it
only stays dark with quiet music, lower the limits described under
[automatic adjustment](#settings).

**The time, Night Mode or messages do not work**

All three need the time from the internet. Check the time server and time zone under Settings.

## Credits

- [Philip Stapelfeldt (ph1p)](https://github.com/ph1p) and the contributors to
  [ikea-led-obegraensad](https://github.com/ph1p/ikea-led-obegraensad) created the original project: the
  hardware mod, the firmware, the web interface and many of the animations. The photos of the lamp's inside
  come from there too.
- [vasvaska](https://github.com/vasvaska) made this version: Audio Wave, WL Clock, Constellations, Ambiance,
  hardware dimming, the Alexa skill and the `.local` address.

Suggestions and pull requests are welcome. See [CONTRIBUTION.md](CONTRIBUTION.md).

Released under the [MIT License](LICENSE).
