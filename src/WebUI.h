#pragma once
#include <stdint.h>
#include "ConfigManager.h"

class WebUI {
public:
  enum class MailStartResult { Started, Busy, Failed };
  static bool begin(Config &cfg, const Config &activeCfg);
  static void loop();
  static void retryWifiIfDisconnected();
  static MailStartResult startMailTask(const String& eventType, bool testMail = false,
                                       uint8_t channels = 0x07, uint8_t imageMode = 0);
  static bool isMailSending();
  static bool shouldDisableApOnWifi();
  static bool isWifiPowerSaveEnabled();
  static void setWifiTxPowerLabel(const char *label);
  static void setNtpSynced(bool synced);
  static bool consumeTimeConfig(bool &ntpEnabled, String &ntpServer, String &timezone);
  static bool consumeTempConfig(Config &dst);
};