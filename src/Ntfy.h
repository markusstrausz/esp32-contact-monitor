#pragma once
#include <stddef.h>
#include <stdint.h>
#include "ConfigManager.h"

class Ntfy {
public:
  static bool begin();
  // Sendet eine Push-Nachricht per HTTP-POST/PUT an das ntfy-Thema; "OK" bei Erfolg.
  static String send(const Config &cfg, const String &message,
                     const uint8_t *imageData = nullptr, size_t imageLen = 0);
  static String send(const Config &cfg, const String &message, const String &url, const char *priority,
                     const uint8_t *imageData = nullptr, size_t imageLen = 0);
};
