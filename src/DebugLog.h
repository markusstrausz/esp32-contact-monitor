#pragma once

#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>

inline void debugLog(const char *component, const char *format, ...) {
  char message[256];
  va_list args;
  va_start(args, format);
  vsnprintf(message, sizeof(message), format, args);
  va_end(args);
  Serial.printf("[%lu ms] [%s] %s\n", millis(), component, message);
}
