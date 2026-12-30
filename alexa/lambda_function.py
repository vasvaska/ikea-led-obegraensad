"""Alexa custom-skill endpoint for the OBEGRAENSAD display.

The function posts values to an Adafruit IO feed over HTTPS. Adafruit IO then
delivers the value to the display through the feed's existing MQTT topic, so no
third-party Python package is needed in the Lambda deployment bundle. Existing
Alexa-hosted deployments can keep their secrets.json file; Lambda environment
variables take precedence when present.
"""

import json
import os
from typing import Optional, Tuple
from urllib import error, parse, request


MODE_ID_PREFIX = "MODE_"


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
    with request.urlopen(http_request, timeout=5) as response:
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


def _handle_mode(intent: dict, language: str) -> dict:
    resolved_id = _resolved_slot_id(intent, "mode")
    if not resolved_id or not resolved_id.startswith(MODE_ID_PREFIX):
        return _speech(
            _text(
                language,
                "Diesen Modus kenne ich nicht. Versuche zum Beispiel Sterne oder Ambiente.",
                "I don't know that mode. Try stars or ambience.",
            )
        )

    mode_id = int(resolved_id[len(MODE_ID_PREFIX) :])
    if not 1 <= mode_id <= 14:
        raise ValueError("Resolved mode ID is outside the supported range")
    _publish(f"mode:{mode_id}")
    return _speech(_text(language, "Modus geändert.", "Mode changed."))


def _handle_brightness(intent: dict, language: str) -> dict:
    raw_value = intent.get("slots", {}).get("brightness", {}).get("value")
    try:
        percent = int(raw_value)
    except (TypeError, ValueError):
        percent = -1

    if not 0 <= percent <= 100:
        return _speech(
            _text(
                language,
                "Bitte nenne eine Helligkeit zwischen null und einhundert Prozent.",
                "Please choose a brightness between zero and one hundred percent.",
            )
        )

    _publish(f"brightness:{percent}")
    return _speech(
        _text(
            language,
            f"Helligkeit auf {percent} Prozent gestellt.",
            f"Brightness set to {percent} percent.",
        )
    )


def lambda_handler(event: dict, context: object) -> dict:
    del context
    language = _language(event)
    request_data = event.get("request", {})
    intent_name = request_data.get("intent", {}).get("name")
    print(
        "Alexa request type={}, locale={}, intent={}".format(
            request_data.get("type"), request_data.get("locale"), intent_name
        )
    )
    try:
        _verify_skill_id(event)
        request_type = request_data.get("type")
        if request_type == "LaunchRequest":
            return _speech(
                _text(
                    language,
                    "Welchen Modus oder welche Helligkeit möchtest du?",
                    "Which mode or brightness would you like?",
                ),
                end_session=False,
            )

        if request_type != "IntentRequest":
            return _speech(_text(language, "Bis bald.", "Goodbye."))

        intent = request_data["intent"]
        if intent_name == "SetModeIntent":
            return _handle_mode(intent, language)
        if intent_name == "SetBrightnessIntent":
            return _handle_brightness(intent, language)
        if intent_name == "AMAZON.HelpIntent":
            return _speech(
                _text(
                    language,
                    "Sage zum Beispiel: zeige Sterne, oder: Helligkeit auf vierzig Prozent.",
                    "For example, say: show stars, or: brightness forty percent.",
                ),
                end_session=False,
            )
        if intent_name in ("AMAZON.CancelIntent", "AMAZON.StopIntent"):
            return _speech(_text(language, "Bis bald.", "Goodbye."))
        return _speech(
            _text(
                language, "Das habe ich nicht verstanden.", "I didn't understand that."
            )
        )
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
                "Die Lampe ist gerade nicht erreichbar.",
                "The lamp is not reachable right now.",
            )
        )
