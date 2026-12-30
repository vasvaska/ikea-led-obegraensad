# Alexa custom skill

This directory contains a bilingual German/English interaction model and a
dependency-free Python Lambda endpoint for the display.

## MQTT payloads

The firmware accepts these values on the existing `MQTT_topic`:

- `1` through `14`: legacy mode selection
- `mode:1` through `mode:14`: explicit mode selection
- `brightness:0` through `brightness:100`: global brightness percentage

Brightness is converted to the display's native 0–255 range and persisted.

## Alexa setup

1. In the Alexa Developer Console, add both **German (DE)** and the English
   locale configured on the Echo (usually **English (UK)** in Europe).
2. In each locale's JSON editor, paste the matching file from
   `interactionModels/custom/`, save it, and build the model.
3. Deploy `lambda_function.py` with a supported Python Lambda runtime and set
   its handler to `lambda_function.lambda_handler`. The file also works with
   older Alexa-hosted Python runtimes.
4. Keep your existing `secrets.json` beside `lambda_function.py` with
   `AIO_USERNAME`, `AIO_KEY`, and `AIO_FEED`, or set the Lambda environment
   variables `AIO_USERNAME`, `AIO_KEY`, and `AIO_FEED_KEY`. The feed value is
   the feed key only, not the full MQTT topic. Environment variables take
   precedence. Set `ALEXA_SKILL_ID` to the skill ID if available.
5. Configure the Lambda ARN as the Alexa skill endpoint and enable skill
   testing for the development stage.
6. Sign into the Alexa app with the developer account, enable the skill under
   **Your Skills → Dev**, and use an Echo registered to that account. Select a
   language on the Echo that matches a built model (`de-DE` or `en-GB`).
7. Build and flash the updated ESP32-S3 firmware so it understands the new
   `mode:` and `brightness:` payloads. Keep the display subscribed to the same
   Adafruit IO feed used by Lambda.

The invocation names in the sample models are `licht matrix` and `light
matrix`. Change them if desired, but use a natural, phonetically distinctive
name in each locale.

Replace the old Lambda code rather than combining the two handlers: the old
`show_screen` intent and `screen_ID` slot do not match these models. The new
models send `SetModeIntent` with `mode` and `SetBrightnessIntent` with
`brightness`. If your Alexa-hosted project uses a different Lambda filename,
either rename this file to match or update the handler setting.

Example phrases:

- `Alexa, sage Licht Matrix, zeige Sternschnuppen.`
- `Alexa, sage Licht Matrix, Helligkeit auf vierzig Prozent.`
- `Alexa, ask Light Matrix to show meteor shower.`
- `Alexa, ask Light Matrix for brightness forty percent.`

These are one-shot custom-skill commands: the invocation name and action are
spoken in the same request. A plain command without the invocation name needs
a Smart Home integration.

The mode slot deliberately uses canonical IDs (`MODE_1` … `MODE_14`) plus
locale-specific synonyms. Lambda reads the resolved ID, not Alexa's raw
transcription. This keeps German and English recognition separate while both
locales invoke exactly the same backend logic.

If a phrase still fails, inspect **Alexa app → More → Alexa Privacy → Review
Voice History** and the Alexa Developer Console's **Utterance Profiler**. The
history distinguishes wake/invocation-name errors from intent or slot errors.
