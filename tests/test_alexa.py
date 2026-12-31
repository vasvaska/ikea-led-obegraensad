"""Runs the Alexa function against its interaction models, without a network.

Run with: python3 -m unittest discover tests
"""

import json
import re
import sys
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "alexa"))

import lambda_function  # noqa: E402

LOCALES = ("de-DE", "en-GB")


def load_model(locale):
    path = ROOT / "alexa/interactionModels/custom" / f"{locale}.json"
    model = json.loads(path.read_text(encoding="utf-8"))
    return model["interactionModel"]["languageModel"]


def intent_request(name, locale="de-DE", **slots):
    built = {}
    for slot, value in slots.items():
        built[slot] = {"name": slot, "value": str(value)}
        if re.match(r"(MODE|STYLE|LEVEL)_\d+$", str(value)):
            built[slot]["resolutions"] = {
                "resolutionsPerAuthority": [
                    {
                        "status": {"code": "ER_SUCCESS_MATCH"},
                        "values": [{"value": {"id": value}}],
                    }
                ]
            }
    return {
        "request": {
            "type": "IntentRequest",
            "locale": locale,
            "intent": {"name": name, "slots": built},
        }
    }


class AlexaTest(unittest.TestCase):
    def send(self, *args, **slots):
        with mock.patch.object(lambda_function, "_publish") as publish:
            reply = lambda_function.lambda_handler(intent_request(*args, **slots), None)
        return reply["response"], [call.args[0] for call in publish.call_args_list]

    def assert_sends(self, expected, *args, **slots):
        response, sent = self.send(*args, **slots)
        self.assertEqual(sent, expected)
        self.assertTrue(response["shouldEndSession"])

    def assert_asks(self, *args, **slots):
        response, sent = self.send(*args, **slots)
        self.assertEqual(sent, [])
        self.assertFalse(response["shouldEndSession"])
        self.assertIn("reprompt", response)

    def test_commands(self):
        self.assert_sends(["mode:4"], "SetModeIntent", mode="MODE_4")
        self.assert_sends(
            ["mode:4", "brightness:30"], "SetModeIntent", mode="MODE_4", brightness=30
        )
        self.assert_sends(["brightness:0"], "SetBrightnessIntent", brightness=0)
        self.assert_sends(["brightness:50"], "SetBrightnessLevelIntent", level="LEVEL_50")
        self.assert_sends(["brightness-step:20"], "BrighterIntent")
        self.assert_sends(["brightness-step:-10"], "DimmerIntent", brightness=10)
        self.assert_sends(["power:on"], "PowerOnIntent")
        self.assert_sends(["power:off"], "PowerOffIntent")
        self.assert_sends(["mode:next"], "NextModeIntent")
        self.assert_sends(["mode:previous"], "PreviousModeIntent")
        self.assert_sends(["style:1"], "SetAudioStyleIntent", style="STYLE_1")
        self.assert_sends(["message:Hallo welt"], "ShowMessageIntent", text="hallo welt")

    def test_unclear_requests_ask_again(self):
        self.assert_asks("SetModeIntent", mode="banane")
        self.assert_asks("SetModeIntent", mode="MODE_4", brightness="?")
        self.assert_asks("SetBrightnessIntent", brightness=101)
        self.assert_asks("SetBrightnessIntent")
        self.assert_asks("BrighterIntent", brightness="?")
        self.assert_asks("SetAudioStyleIntent", style="banane")
        self.assert_asks("ShowMessageIntent")
        self.assert_asks("AMAZON.FallbackIntent")

    def test_long_message_fits_the_firmware(self):
        _, sent = self.send("ShowMessageIntent", text="ä" * 200)
        self.assertEqual(sent, ["message:" + "Ä" + "ä" * 59])

    def test_surprise_never_picks_a_dark_or_static_mode(self):
        for _ in range(200):
            _, sent = self.send("SurpriseIntent")
            self.assertNotIn(sent[0], ("mode:6", "mode:7", "mode:12", "mode:14"))

    def test_session_end_has_no_speech(self):
        reply = lambda_function.lambda_handler(
            {"request": {"type": "SessionEndedRequest", "locale": "de-DE"}}, None
        )
        self.assertEqual(reply["response"], {})

    def test_failed_send_is_reported(self):
        with mock.patch.object(lambda_function, "_publish", side_effect=OSError("x")):
            reply = lambda_function.lambda_handler(intent_request("PowerOnIntent"), None)
        self.assertIn("nicht", reply["response"]["outputSpeech"]["text"])


class ModelTest(unittest.TestCase):
    def test_every_intent_is_handled(self):
        example = {
            "mode": "MODE_1",
            "level": "LEVEL_50",
            "style": "STYLE_0",
            "text": "hallo",
            "brightness": 10,
        }
        fallback = lambda_function._handle_intent({"name": "unknown"}, "de")
        for locale in LOCALES:
            for intent in load_model(locale)["intents"]:
                if intent["name"] == "AMAZON.FallbackIntent":
                    continue
                slots = {s["name"]: example[s["name"]] for s in intent.get("slots", [])}
                with mock.patch.object(lambda_function, "_publish"):
                    reply = lambda_function.lambda_handler(
                        intent_request(intent["name"], **slots), None
                    )
                self.assertNotEqual(reply, fallback, intent["name"])

    def test_locales_offer_the_same_commands_and_ids(self):
        def shape(locale):
            model = load_model(locale)
            return (
                [(i["name"], i.get("slots")) for i in model["intents"]],
                {t["name"]: [v["id"] for v in t["values"]] for t in model["types"]},
            )

        self.assertEqual(shape("de-DE"), shape("en-GB"))
        ids = shape("de-DE")[1]
        self.assertEqual(
            ids["DISPLAY_MODE"], [f"MODE_{i}" for i in lambda_function.MODE_NAMES]
        )
        self.assertEqual(
            ids["AUDIO_STYLE"], [f"STYLE_{i}" for i in lambda_function.STYLE_NAMES]
        )

    def test_phrases_are_valid_and_unambiguous(self):
        for locale in LOCALES:
            model = load_model(locale)
            seen = {}
            for intent in model["intents"]:
                declared = {slot["name"] for slot in intent.get("slots", [])}
                for sample in intent["samples"]:
                    # Alexa allows letters, spaces, apostrophes, dots, hyphens and slots
                    self.assertRegex(sample, r"^[^\W\d_ ](?:[^\W\d_]|[ '.-]|\{\w+\})*$|^\{")
                    self.assertLessEqual(set(re.findall(r"\{(\w+)\}", sample)), declared)
                    key = sample.lower()
                    self.assertNotIn(key, seen, f"{locale}: {intent['name']}")
                    seen[key] = intent["name"]
            for slot_type in model["types"]:
                words = [
                    word.lower()
                    for value in slot_type["values"]
                    for word in [value["name"]["value"], *value["name"]["synonyms"]]
                ]
                self.assertEqual(len(words), len(set(words)), slot_type["name"])
                # a fixed phrase would hide a slot value that is spoken on its own
                if slot_type["name"] != "AUDIO_STYLE":
                    self.assertFalse(set(words) & set(seen), slot_type["name"])


if __name__ == "__main__":
    unittest.main()
