#pragma once

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

// A command received from Alexa through the Adafruit IO feed. Parsing has no
// hardware access, so it can be tested on a computer.
struct LampCommand
{
  enum class Type : uint8_t
  {
    Invalid,
    Mode,           // value: mode id
    NextMode,       //
    PreviousMode,   //
    Brightness,     // value: 0 to 100 percent
    BrightnessStep, // value: -100 to 100 percentage points
    Power,          // value: 0 or 1
    AudioStyle,     // value: AudioWaveStyle
    Message,        // text
  };

  static constexpr size_t MAX_MESSAGE_LENGTH = 120;

  Type type = Type::Invalid;
  int value = 0;
  std::string text;

  // Accepted: "5" or "mode:5", "mode:next", "mode:previous", "brightness:40",
  // "brightness-step:-20", "power:on", "power:off", "style:1", "message:Hello"
  static LampCommand parse(const char *payload, size_t length)
  {
    const std::string input(payload, length);
    const size_t colon = input.find(':');
    // a bare number is the original way to choose a mode
    const std::string name = colon == std::string::npos ? "mode" : input.substr(0, colon);
    const std::string argument = colon == std::string::npos ? input : input.substr(colon + 1);

    LampCommand command;
    if (name == "message")
    {
      if (!argument.empty() && argument.length() <= MAX_MESSAGE_LENGTH)
      {
        command.type = Type::Message;
        command.text = argument;
      }
    }
    else if (name == "power")
    {
      if (argument == "on" || argument == "off")
      {
        command.type = Type::Power;
        command.value = argument == "on" ? 1 : 0;
      }
    }
    else if (name == "mode" && argument == "next")
    {
      command.type = Type::NextMode;
    }
    else if (name == "mode" && argument == "previous")
    {
      command.type = Type::PreviousMode;
    }
    else if (name == "mode")
    {
      command.setNumber(Type::Mode, argument, 1, 255);
    }
    else if (name == "brightness")
    {
      command.setNumber(Type::Brightness, argument, 0, 100);
    }
    else if (name == "brightness-step")
    {
      command.setNumber(Type::BrightnessStep, argument, -100, 100);
    }
    else if (name == "style")
    {
      command.setNumber(Type::AudioStyle, argument, 0, 255);
    }
    return command;
  }

private:
  void setNumber(Type numberType, const std::string &argument, long low, long high)
  {
    char *end = nullptr;
    const long number = std::strtol(argument.c_str(), &end, 10);
    if (end == argument.c_str() || *end != '\0' || number < low || number > high)
    {
      return;
    }
    type = numberType;
    value = static_cast<int>(number);
  }
};
