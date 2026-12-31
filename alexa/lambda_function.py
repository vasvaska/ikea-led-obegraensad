"""Alexa custom-skill endpoint for the OBEGRAENSAD display.

The function posts values to an Adafruit IO feed over HTTPS. Adafruit IO then
delivers the value to the display through the feed's existing MQTT topic, so no
third-party Python package is needed in the Lambda deployment bundle. Existing
Alexa-hosted deployments can keep their secrets.json file; Lambda environment
variables take precedence when present.
"""

import json
import os
import random
from typing import Optional, Tuple
from urllib import error, parse, request


MODE_ID_PREFIX = "MODE_"
STYLE_ID_PREFIX = "STYLE_"
LEVEL_ID_PREFIX = "LEVEL_"

# Spoken names. The keys are the lamp's mode ids and match the MODE_ ids in the
# interaction models.
MODE_NAMES = {
    1: ("Sterne", "stars"),
    2: ("Linien", "lines"),
    3: ("Kreise", "circles"),
    4: ("Matrixregen", "matrix rain"),
    5: ("Feuerwerk", "firework"),
    6: ("Öffi Uhr", "transit clock"),
    7: ("Wetter", "weather"),
    8: ("Lava", "lava"),
    9: ("Welle", "wave"),
    10: ("Blasen", "bubbles"),
    11: ("Sternschnuppen", "meteor shower"),
    12: ("Musik", "music"),
    13: ("Sternbilder", "constellations"),
    14: ("Ambiente", "ambience"),
}
# "Surprise me" leaves out the clock, the weather, the microphone and the playlist
SURPRISE_MODES = (1, 2, 3, 4, 5, 8, 9, 10, 11, 13)
STYLE_NAMES = {0: ("Welle", "wave"), 1: ("Ripples", "ripples"), 2: ("Mitte", "centre out")}
DEFAULT_BRIGHTNESS_STEP = 20
# The firmware ignores longer messages
MAX_MESSAGE_BYTES = 120


def _adafruit_config() -> Tuple[str, str, str]:
    config = {}
    secrets_path = os.path.join(os.path.dirname(__file__), "secrets.json")
    if os.path.isfile(secrets_path):
        with open(secrets_path, encoding="utf-8") as secrets_file:
            config = json.load(secrets_file)

    username = os.environ.get("AIO_USERNAME") or config.get("AIO_USERNAME")
    key = os.environ.get("AIO_KEY") or config.get("AIO_KEY")
    feed_key = (
        os.environ.get("AIO_FEED_KEY")
        or os.environ.get("AIO_FEED")
        or config.get("AIO_FEED_KEY")
        or config.get("AIO_FEED")
    )
    if not all((username, key, feed_key)):
        raise RuntimeError("Missing Adafruit IO username, key, or feed key")
    return username, key, feed_key


def _speech(text: str, *, end_session: bool = True) -> dict:
    response = {
        "version": "1.0",
        "response": {
            "outputSpeech": {"type": "PlainText", "text": text},
            "shouldEndSession": end_session,
        },
    }
    if not end_session:
        response["response"]["reprompt"] = {
            "outputSpeech": {"type": "PlainText", "text": text}
        }
    return response


def _language(event: dict) -> str:
    locale = event.get("request", {}).get("locale", "de-DE")
    return "de" if locale.lower().startswith("de") else "en"


def _text(language: str, german: str, english: str) -> str:
    return german if language == "de" else english


def _verify_skill_id(event: dict) -> None:
    expected = os.environ.get("ALEXA_SKILL_ID")
    if not expected:
        return

    actual = event.get("context", {}).get("System", {}).get("application", {}).get(
        "applicationId"
    ) or event.get("session", {}).get("application", {}).get("applicationId")
    if actual != expected:
        raise ValueError("Request is for a different Alexa skill")


def _publish(payload: str) -> None:
    username, key, feed_key = _adafruit_config()
    url = (
        "https://io.adafruit.com/api/v2/"
        f"{parse.quote(username, safe='')}/feeds/{parse.quote(feed_key, safe='')}/data"
    )
    body = json.dumps({"value": payload}).encode("utf-8")
    http_request = request.Request(
        url,
        data=body,
        headers={"Content-Type": "application/json", "X-AIO-Key": key},
        method="POST",
    )
    with request.urlopen(http_request, timeout=4) as response:
        if response.status not in (200, 201):
            raise RuntimeError(f"Adafruit IO returned HTTP {response.status}")


def _resolved_slot_id(intent: dict, slot_name: str) -> Optional[str]:
    slot = intent.get("slots", {}).get(slot_name, {})
    authorities = slot.get("resolutions", {}).get("resolutionsPerAuthority", [])
    for authority in authorities:
        if authority.get("status", {}).get("code") != "ER_SUCCESS_MATCH":
            continue
        values = authority.get("values", [])
        if values:
            return values[0].get("value", {}).get("id")
    return None


def _slot_id(intent: dict, slot_name: str, prefix: str) -> Optional[int]:
    """Returns the number behind an id such as MODE_4, None if not recognised."""
    resolved_id = _resolved_slot_id(intent, slot_name)
    if not resolved_id or not resolved_id.startswith(prefix):
        return None
    return int(resolved_id[len(prefix) :])


def _slot_percent(intent: dict) -> Tuple[bool, Optional[int]]:
    """Returns whether a number was spoken, and its value if it is 0 to 100."""
    raw_value = intent.get("slots", {}).get("brightness", {}).get("value")
    if raw_value is None:
        return False, None
    try:
        percent = int(raw_value)
    except ValueError:
        return True, None  # Alexa sends "?" for a number it did not catch
    return True, percent if 0 <= percent <= 100 else None


def _ask(language: str, german: str, english: str) -> dict:
    """Asks again and keeps listening, so no new wake word is needed."""
    return _speech(_text(language, german, english), end_session=False)


def _ask_brightness(language: str) -> dict:
    return _ask(
        language,
        "Welche Helligkeit? Sag eine Zahl zwischen null und hundert Prozent.",
        "Which brightness? Say a number between zero and one hundred percent.",
    )


def _handle_mode(intent: dict, language: str) -> dict:
    mode_id = _slot_id(intent, "mode", MODE_ID_PREFIX)
    if mode_id is None:
        return _ask(
            language,
            "Diesen Modus kenne ich nicht. Sag zum Beispiel Sterne, Lava oder "
            "Musik, oder frag, welche Modi es gibt.",
            "I don't know that mode. Try stars, lava or music, or ask what modes "
            "there are.",
        )
    if mode_id not in MODE_NAMES:
        raise ValueError("Resolved mode ID is outside the supported range")

    spoken, percent = _slot_percent(intent)
    if spoken and percent is None:
        return _ask_brightness(language)

    _publish(f"mode:{mode_id}")
    name = _text(language, *MODE_NAMES[mode_id])
    if percent is None:
        return _speech(f"Okay, {name}.")
    _publish(f"brightness:{percent}")
    return _speech(
        _text(
            language,
            f"Okay, {name} mit {percent} Prozent.",
            f"Okay, {name} at {percent} percent.",
        )
    )


def _handle_brightness(intent: dict, language: str) -> dict:
    _, percent = _slot_percent(intent)
    if percent is None:
        return _ask_brightness(language)
    return _set_brightness(percent, language)


def _handle_brightness_level(intent: dict, language: str) -> dict:
    percent = _slot_id(intent, "level", LEVEL_ID_PREFIX)
    if percent is None:
        return _ask_brightness(language)
    return _set_brightness(percent, language)


def _set_brightness(percent: int, language: str) -> dict:
    _publish(f"brightness:{percent}")
    return _speech(_text(language, f"{percent} Prozent.", f"{percent} percent."))


def _handle_brightness_step(intent: dict, language: str, direction: int) -> dict:
    spoken, percent = _slot_percent(intent)
    if spoken and percent is None:
        return _ask_brightness(language)
    step = DEFAULT_BRIGHTNESS_STEP if percent is None else percent
    _publish(f"brightness-step:{direction * step}")
    if direction > 0:
        return _speech(_text(language, "Heller.", "Brighter."))
    return _speech(_text(language, "Dunkler.", "Dimmer."))


def _handle_surprise(language: str) -> dict:
    mode_id = random.choice(SURPRISE_MODES)
    _publish(f"mode:{mode_id}")
    name = _text(language, *MODE_NAMES[mode_id])
    return _speech(_text(language, f"Wie wäre es mit {name}?", f"How about {name}?"))


def _handle_audio_style(intent: dict, language: str) -> dict:
    style_id = _slot_id(intent, "style", STYLE_ID_PREFIX)
    if style_id not in STYLE_NAMES:
        return _ask(
            language,
            "Welcher Musikstil? Sag Stil Welle, Stil Ripples oder Stil Mitte.",
            "Which music style? Say style wave, style ripples or style centre out.",
        )
    _publish(f"style:{style_id}")
    name = _text(language, *STYLE_NAMES[style_id])
    return _speech(
        _text(language, f"Okay, Musik im Stil {name}.", f"Okay, music style {name}.")
    )


def _handle_message(intent: dict, language: str) -> dict:
    text = (intent.get("slots", {}).get("text", {}).get("value") or "").strip()
    if not text:
        return _ask(
            language,
            "Was soll ich schreiben? Sag: schreib, und dann den Text.",
            "What should I write? Say: write, and then the text.",
        )
    # Alexa sends lower case; the cut must not split an umlaut
    text = text[:1].upper() + text[1:]
    text = text.encode("utf-8")[:MAX_MESSAGE_BYTES].decode("utf-8", "ignore")
    _publish(f"message:{text}")
    return _speech(_text(language, "Okay, kommt gleich.", "Okay, coming up."))


def _handle_list_modes(language: str) -> dict:
    names = [_text(language, *names) for names in MODE_NAMES.values()]
    joined = ", ".join(names[:-1])
    return _ask(
        language,
        f"Es gibt {joined} und {names[-1]}. Welchen möchtest du?",
        f"There are {joined} and {names[-1]}. Which one would you like?",
    )


def _handle_intent(intent: dict, language: str) -> dict:
    name = intent.get("name")
    if name == "SetModeIntent":
        return _handle_mode(intent, language)
    if name == "SetBrightnessIntent":
        return _handle_brightness(intent, language)
    if name == "SetBrightnessLevelIntent":
        return _handle_brightness_level(intent, language)
    if name == "BrighterIntent":
        return _handle_brightness_step(intent, language, 1)
    if name == "DimmerIntent":
        return _handle_brightness_step(intent, language, -1)
    if name == "SetAudioStyleIntent":
        return _handle_audio_style(intent, language)
    if name == "ShowMessageIntent":
        return _handle_message(intent, language)
    if name == "SurpriseIntent":
        return _handle_surprise(language)
    if name == "ListModesIntent":
        return _handle_list_modes(language)

    simple_commands = {
        "PowerOnIntent": ("power:on", "Lampe an.", "Lamp on."),
        "PowerOffIntent": ("power:off", "Lampe aus.", "Lamp off."),
        "NextModeIntent": ("mode:next", "Nächster Modus.", "Next mode."),
        "PreviousModeIntent": ("mode:previous", "Vorheriger Modus.", "Previous mode."),
    }
    if name in simple_commands:
        payload, german, english = simple_commands[name]
        _publish(payload)
        return _speech(_text(language, german, english))

    if name == "AMAZON.HelpIntent":
        return _ask(
            language,
            "Du kannst zum Beispiel sagen: zeige Sterne, heller, nächster Modus, "
            "Musik mit Ripples, schreib Hallo, oder schalte dich aus. Was möchtest du?",
            "You can say, for example: show stars, brighter, next mode, music with "
            "ripples, write hello, or turn off. What would you like?",
        )
    if name in (
        "AMAZON.CancelIntent",
        "AMAZON.StopIntent",
        "AMAZON.NoIntent",
        "AMAZON.NavigateHomeIntent",
    ):
        return _speech(_text(language, "Bis bald.", "Goodbye."))
    # AMAZON.FallbackIntent, and anything a newer model may send
    return _ask(
        language,
        "Das habe ich nicht verstanden. Sag zum Beispiel: zeige Lava, oder: heller.",
        "I didn't understand that. Try: show lava, or: brighter.",
    )


def lambda_handler(event: dict, context: object) -> dict:
    del context
    language = _language(event)
    request_data = event.get("request", {})
    request_type = request_data.get("type")
    print(
        "Alexa request type={}, locale={}, intent={}".format(
            request_type,
            request_data.get("locale"),
            request_data.get("intent", {}).get("name"),
        )
    )
    try:
        _verify_skill_id(event)
        if request_type == "LaunchRequest":
            return _ask(
                language,
                "Was soll die Lampe zeigen?",
                "What should the lamp show?",
            )
        if request_type != "IntentRequest":
            # Alexa does not accept speech in reply to a SessionEndedRequest
            return {"version": "1.0", "response": {}}
        return _handle_intent(request_data["intent"], language)
    except (
        error.URLError,
        TimeoutError,
        RuntimeError,
        KeyError,
        ValueError,
        OSError,
    ) as exc:
        print(f"Alexa request failed: {exc}")
        return _speech(
            _text(
                language,
                "Ich konnte den Befehl nicht an die Lampe schicken.",
                "I couldn't send the command to the lamp.",
            )
        )
