#pragma once
#include "ConfigManager.h"

class Trigger {
public:
  static void begin(const Config &cfg);
  static void loop(const Config &cfg);
  static void resetOutput();
  static void testOutput();
  static void toggleOutput();
  static void activateAlarm();
  static void setInputNames(const String &in2Name, const String &in3Name);
  static bool isOutputActive() { return outputActive; }

private:
  static int pinSet;
  static int pinReset;
  static int pinIn3;
  static int pinOut;

  static bool lastSet;
  static bool lastReset;
  static bool lastIn3;

  static bool outputActive;
  static unsigned long lastBlinkTime;
  static bool blinkState;
};