#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

inline bool telegramResponseOk(const String &response) {
  JsonDocument filter;
  filter["ok"] = true;
  JsonDocument result;
  DeserializationError error = deserializeJson(result, response, DeserializationOption::Filter(filter));
  return !error && result["ok"].is<bool>() && result["ok"].as<bool>();
}
