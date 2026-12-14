#pragma once
#include <stddef.h>
#include <stdint.h>
#include "ConfigManager.h"
#include "TelegramCommand.h"

class Telegram {
 public:
  static String send(const Config &cfg, const String &message,
                     const uint8_t *imageData = nullptr, size_t imageLen = 0);
  static TelegramBotCommand pollCommand(const Config &cfg, int64_t &offset);
};
