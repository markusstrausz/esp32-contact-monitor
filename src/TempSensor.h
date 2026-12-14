#pragma once

#include "ConfigManager.h"
#include "TempMonitor.h"

struct TempSnapshot {
  bool enabled = false;
  bool valid = false;
  int pin = -1;
  float tempC = 0.0f;
  TempAlarmState state = TempAlarmState::Disabled;
  uint32_t lastUpdateMs = 0;
};

class TempSensor {
public:
  static void begin(const Config &cfg);
  static void applyConfig(const Config &cfg);
  static void loop(const Config &cfg);
  static TempSnapshot snapshot();
  static TempSnapshot measureNow(const Config &cfg);
};
