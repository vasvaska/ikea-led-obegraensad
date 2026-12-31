#include "LampCommand.h"
#include <cassert>
#include <cstdio>

using Type = LampCommand::Type;

static LampCommand parse(const std::string &payload)
{
  return LampCommand::parse(payload.data(), payload.size());
}

static void expect(const std::string &payload, Type type, int value = 0)
{
  const LampCommand command = parse(payload);
  assert(command.type == type);
  assert(command.value == value);
}

int main()
{
  expect("5", Type::Mode, 5);
  expect("mode:14", Type::Mode, 14);
  expect("mode:next", Type::NextMode);
  expect("mode:previous", Type::PreviousMode);
  expect("brightness:0", Type::Brightness, 0);
  expect("brightness:100", Type::Brightness, 100);
  expect("brightness-step:20", Type::BrightnessStep, 20);
  expect("brightness-step:-20", Type::BrightnessStep, -20);
  expect("power:on", Type::Power, 1);
  expect("power:off", Type::Power, 0);
  expect("style:2", Type::AudioStyle, 2);

  for (const char *payload : {"", "mode:", "mode:0", "mode:5x", "0", "brightness:101",
                              "brightness:-1", "brightness:", "power:", "power:maybe",
                              "style:-1", "message:", "unknown:1", "hello"})
  {
    expect(payload, Type::Invalid);
  }

  // text keeps its colons, and everything past the given length is ignored
  assert(parse("message:Um 8: Kino").text == "Um 8: Kino");
  assert(LampCommand::parse("power:onXX", 8).type == Type::Power);
  assert(parse("message:" + std::string(120, 'a')).type == Type::Message);
  assert(parse("message:" + std::string(121, 'a')).type == Type::Invalid);

  std::puts("lamp command tests passed");
}
