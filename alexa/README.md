# Alexa custom skill

This directory contains a bilingual German/English interaction model and a
dependency-free Python Lambda endpoint for the display.

## What you can say

Start with "Alexa, sage Licht Matrix, ..." or "Alexa, ask Light Matrix to ...".
These are examples; each command accepts many more wordings, listed under
`samples` in the interaction models.

| Command | German | English |
| --- | --- | --- |
| Choose a mode | zeige Sterne | show stars |
| Mode and brightness | zeige Lava mit 30 Prozent | show lava at 30 percent |
| Next or previous mode | nächster Modus, zurück | next mode, go back |
| Random animation | überrasch mich | surprise me |
| Exact brightness | Helligkeit auf 40 Prozent | set brightness to 40 percent |
| Rough brightness | mach dich maximal, mittel, minimal | make it maximum, medium, minimum |
| Brighter or dimmer | heller, 10 Prozent dunkler | brighter, 10 percent dimmer |
| On or off | schalte dich ein, mach dich aus | turn on, turn off |
| Audio Wave style | Musik mit Ripples, Stil Mitte | music with ripples, style centre out |
| Text on the lamp | schreib Hallo | write hello |
| List the modes | welche Modi gibt es | what modes are there |

"Brighter" and "dimmer" change the brightness by 20 percentage points unless you
name a number, and "dimmer" stops at 5 percent. When Alexa does not understand,
the skill asks again and keeps listening. Say "Alexa, öffne Licht Matrix" to be
asked what to show.

"Okay" means the command reached Adafruit IO. Alexa cannot tell whether the lamp
is online.

The messages the lamp accepts are listed in the [main README](../README.md#alexa-and-adafruit-io).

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
7. Build and flash the current firmware. Older firmware ignores the commands it
   does not know. Keep the display subscribed to the same Adafruit IO feed used
   by Lambda.
8. If you host the function in your own AWS account, set its timeout to 8
   seconds. The AWS default of 3 seconds can be too short for a slow reply.

To update an existing skill, repeat steps 2, 3 and 7. The model and the function
have to be updated together.

The invocation names in the sample models are `licht matrix` and `light
matrix`. Change them if desired, but use a natural, phonetically distinctive
name in each locale.

Replace the old Lambda code rather than combining the two handlers. If your
Alexa-hosted project uses a different Lambda filename, either rename this file to match or update the handler setting.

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

## Tests

`python3 -m unittest discover tests` runs the function against both models
without a network connection.
