#include "ConfigManager.h"
#include <math.h>
#include <string.h>

static bool usablePin(int pin) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  return pin == -1 || (pin >= 1 && pin <= 3) || pin == 14 || pin == 21 ||
         (pin >= 38 && pin <= 42) || pin == 47;
#else
  return pin == -1 || (pin >= 0 && pin <= 7) || pin == 10;
#endif
}

static bool validNtfyUrl(const String &value) {
  if (value.length() == 0) return true;
  const char *url = value.c_str();
  size_t prefix = strncmp(url, "https://", 8) == 0 ? 8 : (strncmp(url, "http://", 7) == 0 ? 7 : 0);
  bool valid = prefix > 0 && value.length() > prefix && value.length() <= 256;
  for (size_t i = 0; valid && i < value.length(); ++i) {
    unsigned char c = static_cast<unsigned char>(url[i]);
    if (c <= 0x20 || c >= 0x7f || c == '"' || c == '\'' || c == '<' || c == '>') valid = false;
  }
  return valid;
}

static bool validTelegramToken(const String &token) {
  if (token.length() == 0) return true;
  if (token.length() > 160) return false;
  size_t i = 0;
  while (i < token.length() && token[i] >= '0' && token[i] <= '9') ++i;
  if (i == 0 || i + 1 >= token.length() || token[i++] != ':') return false;
  for (; i < token.length(); ++i) {
    char c = token[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
  }
  return true;
}

static bool validTelegramChat(const String &chat) {
  if (chat.length() == 0) return true;
  if (chat.length() > 64) return false;
  bool username = chat[0] == '@';
  size_t i = (username || chat[0] == '-') ? 1 : 0;
  if (i == chat.length()) return false;
  for (; i < chat.length(); ++i) {
    char c = chat[i];
    if (c >= '0' && c <= '9') continue;
    if (username && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_')) continue;
    return false;
  }
  return true;
}

bool ConfigManager::requiresWebPasswordChange(const Config &cfg) {
  return cfg.web_pass == defaultWebPassword();
}

bool ConfigManager::validateNewWebPassword(const String &password, const String &confirmation, String &error) {
  if (password.length() < 8 || password.length() > 128) {
    error = "Das neue Passwort muss 8 bis 128 Zeichen lang sein.";
    return false;
  }
  if (password == defaultWebPassword()) {
    error = "Das Standardpasswort darf nicht verwendet werden.";
    return false;
  }
  if (password != confirmation) {
    error = "Die Passwoerter stimmen nicht ueberein.";
    return false;
  }
  error = "";
  return true;
}

bool ConfigManager::validate(const Config &cfg, String &error) {
  if (cfg.hostname.length() == 0 || cfg.hostname.length() > 32 ||
      cfg.hostname[0] == '-' || cfg.hostname[cfg.hostname.length() - 1] == '-') {
    error = "Hostname muss 1 bis 32 Zeichen lang sein und darf nicht mit '-' beginnen oder enden.";
    return false;
  }
  for (size_t i = 0; i < cfg.hostname.length(); ++i) {
    char c = cfg.hostname[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '-')) {
      error = "Hostname darf nur Buchstaben, Ziffern und '-' enthalten.";
      return false;
    }
  }
  if (cfg.gui_name.length() == 0 || cfg.gui_name.length() > 64) {
    error = "Anzeigename (GUI) muss 1 bis 64 Zeichen lang sein.";
    return false;
  }
  for (size_t i = 0; i < cfg.gui_name.length(); ++i) {
    unsigned char c = static_cast<unsigned char>(cfg.gui_name[i]);
    if (c < 0x20 || c == 0x7f) {
      error = "Anzeigename (GUI) darf keine Steuerzeichen enthalten.";
      return false;
    }
  }
  auto validInputName = [&](const String &name, const char *label) -> bool {
    if (name.length() == 0 || name.length() > 40) {
      error = String(label) + ": Name muss 1 bis 40 Zeichen lang sein.";
      return false;
    }
    for (size_t i = 0; i < name.length(); ++i) {
      unsigned char c = static_cast<unsigned char>(name[i]);
      if (c < 0x20 || c == 0x7f) {
        error = String(label) + ": Name darf keine Steuerzeichen enthalten.";
        return false;
      }
    }
    return true;
  };
  if (!validInputName(cfg.trigger_in2_name, "Eingang IN2") ||
      !validInputName(cfg.trigger_in3_name, "Eingang IN3") ||
      !validInputName(cfg.temp_name, "Temperatursensor")) {
    return false;
  }
  auto validInputSymbol = [&](const String &sym, const char *label) -> bool {
    if (sym == "door" || sym == "window" || sym == "gate" || sym == "switch" ||
        sym == "contact" || sym == "motion" || sym == "temp" || sym == "water") {
      return true;
    }
    error = String(label) + ": Ungueltiges Symbol.";
    return false;
  };
  if (!validInputSymbol(cfg.trigger_in2_symbol, "Eingang IN2") ||
      !validInputSymbol(cfg.trigger_in3_symbol, "Eingang IN3")) {
    return false;
  }
  if (cfg.wifi_ssid.length() > 32 || cfg.wifi_pass.length() > 63 ||
      (cfg.ap_pass.length() > 0 && cfg.ap_pass.length() < 8) ||
      cfg.ap_pass.length() > 63 ||
      (cfg.wifi_pass.length() > 0 && cfg.wifi_pass.length() < 8)) {
    error = "WLAN: SSID maximal 32 Bytes, Passwort leer oder 8 bis 63 Bytes.";
    return false;
  }
  if (cfg.smtp_port < 1 || cfg.smtp_port > 65535) {
    error = "SMTP-Port muss zwischen 1 und 65535 liegen.";
    return false;
  }
  if (cfg.face_detect_cooldown_s < 5 || cfg.face_detect_cooldown_s > 3600) {
    error = "Personenerkennung: Abklingzeit muss zwischen 5 und 3600 Sekunden liegen.";
    return false;
  }
  if (cfg.face_detect_channels < 1 || cfg.face_detect_channels > 7) {
    error = "Personenerkennung: Mindestens ein Benachrichtigungskanal muss ausgewaehlt sein.";
    return false;
  }
  if (cfg.camera_rotation != 0 && cfg.camera_rotation != 90 &&
      cfg.camera_rotation != 180 && cfg.camera_rotation != 270) {
    error = "Kameradrehung muss 0, 90, 180 oder 270 Grad betragen.";
    return false;
  }
  if (cfg.smtp_host.length() > 253 || cfg.smtp_email.length() > 254 ||
      cfg.smtp_password.length() > 255 || cfg.recipients.length() > 1024 ||
      cfg.subject.length() > 255 || cfg.body.length() > 4096 ||
      cfg.web_user.length() == 0 || cfg.web_user.length() > 64 ||
      cfg.web_pass.length() == 0 || cfg.web_pass.length() > 128) {
    error = "Eingabe zu lang oder Web-Benutzer/Passwort leer.";
    return false;
  }
  if (!validNtfyUrl(cfg.ntfy_url) || !validNtfyUrl(cfg.history_ntfy_url)) {
    error = "ntfy-Adresse muss mit https:// oder http:// beginnen (z.B. https://ntfy.sh/MeinThema), ohne Leerzeichen, maximal 256 Zeichen.";
    return false;
  }
  if (!validTelegramToken(cfg.telegram_token) || !validTelegramChat(cfg.telegram_chat_id) ||
      (cfg.telegram_enabled && (cfg.telegram_token.length() == 0 || cfg.telegram_chat_id.length() == 0))) {
    error = "Telegram: gueltiges Bot-Token und numerische Chat-ID oder @Kanalname erforderlich.";
    return false;
  }
  if (cfg.ntp_server.length() > 64) {
    error = "NTP-Server darf maximal 64 Zeichen lang sein.";
    return false;
  }
  for (size_t i = 0; i < cfg.ntp_server.length(); ++i) {
    unsigned char c = static_cast<unsigned char>(cfg.ntp_server[i]);
    if (c <= 0x20 || c == 0x7f) {
      error = "NTP-Server darf keine Leer- oder Steuerzeichen enthalten.";
      return false;
    }
  }
  if (cfg.ntp_enabled && cfg.ntp_server.length() == 0) {
    error = "NTP-Server darf bei aktivierter Zeitsynchronisation nicht leer sein.";
    return false;
  }
  if (cfg.timezone.length() == 0 || cfg.timezone.length() > 64) {
    error = "Zeitzone (POSIX-TZ) muss 1 bis 64 Zeichen lang sein.";
    return false;
  }
  for (size_t i = 0; i < cfg.timezone.length(); ++i) {
    unsigned char c = static_cast<unsigned char>(cfg.timezone[i]);
    if (c < 0x20 || c == 0x7f) {
      error = "Zeitzone darf keine Steuerzeichen enthalten.";
      return false;
    }
  }
  if (!isfinite(cfg.temp_low_c) || cfg.temp_low_c < -55.0f || cfg.temp_low_c > 125.0f ||
      !isfinite(cfg.temp_high_c) || cfg.temp_high_c < -55.0f || cfg.temp_high_c > 125.0f) {
    error = "Temperatur-Schwellwerte muessen zwischen -55 und +125 Grad Celsius liegen.";
    return false;
  }
  if (!isfinite(cfg.temp_hyst_c) || cfg.temp_hyst_c < 0.2f || cfg.temp_hyst_c > 15.0f) {
    error = "Temperatur-Hysterese muss zwischen 0.2 und 15.0 Grad Celsius liegen.";
    return false;
  }
  if (cfg.temp_delay_s < 0 || cfg.temp_delay_s > 3600) {
    error = "Temperatur-Verzoegerung muss zwischen 0 und 3600 Sekunden liegen.";
    return false;
  }
  if (cfg.temp_low_enabled && cfg.temp_high_enabled &&
      cfg.temp_high_c <= (cfg.temp_low_c + cfg.temp_hyst_c)) {
    error = "Temperatur: Max-Schwelle muss ueber Min-Schwelle + Hysterese liegen.";
    return false;
  }
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  if (cfg.status_led_pin != 48 && !usablePin(cfg.status_led_pin)) {
    error = "Ungueltiger Status-LED-Pin.";
    return false;
  }
  if (cfg.status_led_pin < 0 || !usablePin(cfg.trigger_set_pin) ||
      !usablePin(cfg.trigger_reset_pin) || !usablePin(cfg.trigger_in3_pin) ||
      !usablePin(cfg.output_pin) || !usablePin(cfg.temp_pin) ||
      (cfg.temp_enabled && cfg.temp_pin < 0)) {
    error = "I/O-Pins: -1 oder gueltige freie ESP32-S3 GPIOs (1-3, 14, 21, 38-42, 47) verwenden; Kamera-Pins (4-13, 15-18), Flash/PSRAM (26-37), USB (19-20), UART (43-44), 0 und 48 sind reserviert.";
    return false;
  }
#else
  if (cfg.status_led_pin != 8 && !usablePin(cfg.status_led_pin)) {
    error = "Ungueltiger Status-LED-Pin.";
    return false;
  }
  if (cfg.status_led_pin < 0 || !usablePin(cfg.trigger_set_pin) ||
      !usablePin(cfg.trigger_reset_pin) || !usablePin(cfg.trigger_in3_pin) ||
      !usablePin(cfg.output_pin) || !usablePin(cfg.temp_pin) ||
      (cfg.temp_enabled && cfg.temp_pin < 0)) {
    error = "I/O-Pins: -1 oder GPIO 0 bis 7 bzw. 10 verwenden; GPIO 8 und 9 sind reserviert.";
    return false;
  }
#endif
  const int activeTempPin = cfg.temp_enabled ? cfg.temp_pin : -1;
  const int pins[] = {cfg.status_led_pin, cfg.trigger_set_pin,
                      cfg.trigger_reset_pin, cfg.trigger_in3_pin, cfg.output_pin, activeTempPin};
  for (size_t i = 0; i < sizeof(pins) / sizeof(pins[0]); ++i) {
    for (size_t j = i + 1; j < sizeof(pins) / sizeof(pins[0]); ++j) {
      if (pins[i] >= 0 && pins[i] == pins[j]) {
        error = "GPIO-Konflikt: Jeder aktive Pin darf nur einmal verwendet werden.";
        return false;
      }
    }
  }
  error = "";
  return true;
}
