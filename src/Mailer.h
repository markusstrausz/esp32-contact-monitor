#pragma once
#include <stddef.h>
#include <stdint.h>
#include "ConfigManager.h"

class Mailer {
public:
  static String send(const Config &cfg, const String& eventType,
                     const uint8_t *imageData = nullptr, size_t imageLen = 0);
};