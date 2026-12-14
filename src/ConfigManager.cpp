#include "ConfigManager.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <Arduino.h>
#include <memory>
#include <new>
#include <stdio.h>
#include <string.h>
#include <utility>
#include "DebugLog.h"

static const char *JSON_PATH = "/config.json";
static const char *JSON_TMP_PATH = "/config.json.tmp";
static const char *JSON_BAK_PATH = "/config.json.bak";
static const char *XML_PATH  = "/config.xml";
static const char *XML_TMP_PATH  = "/config.xml.tmp";
static const char *XML_BAK_PATH  = "/config.xml.bak";

static void applyDefaults(Config &cfg) {
  cfg.hostname = "esp32-contact-monitor";
  cfg.gui_name = "Kontaktüberwachung";
  cfg.wifi_ssid = "";
  cfg.wifi_pass = "";
  cfg.ap_pass = ConfigManager::defaultApPassword();
  cfg.wifi_power_save = true;
  cfg.smtp_host = "";
  cfg.smtp_port = 587;
  cfg.smtp_email = "";
  cfg.smtp_password = "";
  cfg.recipients = "";
  cfg.subject = "Nachricht vom Mailsender";
  cfg.body = "Dies ist eine automatische Nachricht.";
  cfg.mail_attach_image = false;
  cfg.ntfy_url = "";
  cfg.history_ntfy_url = "";
  cfg.ntfy_attach_image = false;
  cfg.telegram_enabled = false;
  cfg.telegram_attach_image = false;
  cfg.telegram_commands = true;
  cfg.telegram_token = "";
  cfg.telegram_chat_id = "";
  cfg.web_user = "admin";
  cfg.web_pass = ConfigManager::defaultWebPassword();
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  cfg.trigger_reset_pin = 1;
  cfg.trigger_set_pin = 2;
  cfg.trigger_in3_pin = 3;
  cfg.trigger_reset_active_high = false;
  cfg.trigger_set_active_high = false;
  cfg.trigger_in3_active_high = false;
  cfg.trigger_set_contact_nc = false;
  cfg.trigger_in3_contact_nc = false;
  cfg.output_pin = 14;
  cfg.status_led_pin = 48;
#else
  cfg.trigger_reset_pin = 1;
  cfg.trigger_set_pin = 2;
  cfg.trigger_in3_pin = 3;
  cfg.trigger_reset_active_high = false;
  cfg.trigger_set_active_high = false;
  cfg.trigger_in3_active_high = false;
  cfg.trigger_set_contact_nc = false;
  cfg.trigger_in3_contact_nc = false;
  cfg.output_pin = 5;
  cfg.status_led_pin = 8;
#endif
  cfg.trigger_in2_name = "Türe";
  cfg.trigger_in3_name = "Fenster";
  cfg.trigger_in2_symbol = "door";
  cfg.trigger_in3_symbol = "window";
  cfg.reset_on_mail = false;
  cfg.output_blink = false;
  cfg.face_detect_enabled = false;
  cfg.face_detect_cooldown_s = 60;
  cfg.face_detect_confirm2 = true;
  cfg.face_detect_channels = 7;
  cfg.camera_vflip = false;
  cfg.camera_hmirror = false;
  cfg.camera_rotation = 0;
  cfg.ap_disable_on_wifi = false;
  cfg.ntp_enabled = true;
  cfg.ntp_server = "pool.ntp.org";
  cfg.timezone = "CET-1CEST,M3.5.0,M10.5.0/3";
  cfg.temp_enabled = false;
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  cfg.temp_pin = 21;
#else
  cfg.temp_pin = 4;
#endif
  cfg.temp_name = "Temperatur";
  cfg.temp_low_enabled = true;
  cfg.temp_low_c = 3.0f;
  cfg.temp_high_enabled = true;
  cfg.temp_high_c = 8.0f;
  cfg.temp_hyst_c = 1.5f;
  cfg.temp_delay_s = 300;
}

static bool commitTempFile(const char *tempPath, const char *targetPath, const char *backupPath) {
  bool hadPrevious = LittleFS.exists(targetPath);
  if (hadPrevious) {
    if (LittleFS.exists(backupPath)) LittleFS.remove(backupPath);
    if (!LittleFS.rename(targetPath, backupPath)) {
      LittleFS.remove(tempPath);
      return false;
    }
  }
  if (LittleFS.rename(tempPath, targetPath)) {
    if (LittleFS.exists(backupPath)) LittleFS.remove(backupPath);
    return true;
  }
  if (hadPrevious) LittleFS.rename(backupPath, targetPath);
  LittleFS.remove(tempPath);
  return false;
}

bool ConfigManager::load(Config &cfg) {
  applyDefaults(cfg);

  Config loaded = cfg;
  if (!loadJSON(loaded)) {
    debugLog("SPEICHER", "JSON-Konfiguration nicht verfuegbar oder unlesbar; pruefe XML.");
    loaded = cfg;
    if (!loadXML(loaded)) {
      debugLog("SPEICHER", "Keine lesbare Konfiguration; verwende Standardwerte.");
      return false;
    }
    debugLog("SPEICHER", "XML-Konfiguration geladen.");
  } else {
    debugLog("SPEICHER", "JSON-Konfiguration geladen.");
  }

  // Older configurations used the LED pin as the output by default.
  if (loaded.output_pin == loaded.status_led_pin) {
    Serial.println("Ausgang und Status-LED teilen einen Pin: Ausgang deaktiviert.");
    loaded.output_pin = -1;
  }
  String error;
  if (!validate(loaded, error)) {
    Serial.println("Ungueltige gespeicherte Konfiguration: " + error);
    Serial.println("Sichere Standardwerte werden verwendet; Datei bleibt unveraendert.");
    return false;
  }
  cfg = std::move(loaded);
  return true;
}

bool ConfigManager::save(const Config &cfg) {
  if (cfg.ap_pass.length() < 8) {
    Serial.println("Konfiguration nicht gespeichert: AP-Passwort muss mindestens 8 Zeichen haben.");
    return false;
  }
  String error;
  if (!validate(cfg, error)) {
    Serial.println("Konfiguration nicht gespeichert: " + error);
    return false;
  }
  bool okJson = saveJSON(cfg);
  bool okXml  = saveXML(cfg);
  debugLog("SPEICHER", "Konfiguration gespeichert: JSON=%s, XML=%s",
           okJson ? "OK" : "FEHLER", okXml ? "OK" : "FEHLER");
  return okJson && okXml;
}

void ConfigManager::factoryReset() {
  Serial.println("Lösche Konfigurationsdateien für Werksreset...");
  const char *paths[] = {JSON_PATH, JSON_TMP_PATH, JSON_BAK_PATH, XML_PATH, XML_TMP_PATH, XML_BAK_PATH};
  for (const char *p : paths) {
    if (LittleFS.exists(p)) LittleFS.remove(p);
  }
  Serial.println("Gerät wird neu gestartet.");
  delay(500);
  ESP.restart();
}

bool ConfigManager::loadJSONFile(Config &cfg, const char *path) {
  if (!path) return false;
  File f = LittleFS.open(path, "r");
  if (!f) return false;

  size_t fileSize = f.size();
  if (fileSize == 0 || fileSize > 16384) {
    f.close();
    return false;
  }

  JsonDocument doc;
  DeserializationError err;
  std::unique_ptr<char[]> buffer(new (std::nothrow) char[fileSize + 1]);
  if (buffer) {
    size_t readLen = f.read(reinterpret_cast<uint8_t *>(buffer.get()), fileSize);
    f.close();
    if (readLen != fileSize) return false;
    buffer[fileSize] = '\0';
    err = deserializeJson(doc, buffer.get(), fileSize);
  } else {
    err = deserializeJson(doc, f);
    f.close();
  }
  if (err) return false;

  cfg.hostname      = doc["hostname"]     | cfg.hostname;
  cfg.gui_name      = doc["gui_name"]     | cfg.gui_name;
  cfg.wifi_ssid     = doc["wifi_ssid"]    | cfg.wifi_ssid;
  cfg.wifi_pass     = doc["wifi_pass"]    | cfg.wifi_pass;
  cfg.ap_pass       = doc["ap_pass"]      | cfg.ap_pass;
  cfg.wifi_power_save = doc["wifi_power_save"] | cfg.wifi_power_save;
  cfg.smtp_host     = doc["smtp_host"]    | cfg.smtp_host;
  cfg.smtp_port     = doc["smtp_port"]    | cfg.smtp_port;
  cfg.smtp_email    = doc["smtp_email"]   | cfg.smtp_email;
  cfg.smtp_password = doc["smtp_password"]| cfg.smtp_password;
  cfg.recipients    = doc["recipients"]   | cfg.recipients;
  cfg.subject       = doc["subject"]      | cfg.subject;
  cfg.body          = doc["body"]         | cfg.body;
  cfg.mail_attach_image = doc["mail_attach_image"] | cfg.mail_attach_image;
  cfg.ntfy_url      = doc["ntfy_url"]     | cfg.ntfy_url;
  cfg.history_ntfy_url = doc["history_ntfy_url"] | cfg.history_ntfy_url;
  cfg.ntfy_attach_image = doc["ntfy_attach_image"] | cfg.ntfy_attach_image;
  cfg.telegram_enabled = doc["telegram_enabled"] | cfg.telegram_enabled;
  cfg.telegram_attach_image = doc["telegram_attach_image"] | cfg.telegram_attach_image;
  cfg.telegram_commands = doc["telegram_commands"] | cfg.telegram_commands;
  cfg.telegram_token = doc["telegram_token"] | cfg.telegram_token;
  cfg.telegram_chat_id = doc["telegram_chat_id"] | cfg.telegram_chat_id;
  cfg.web_user      = doc["web_user"]     | cfg.web_user;
  cfg.web_pass      = doc["web_pass"]     | cfg.web_pass;
  cfg.trigger_set_pin            = doc["trigger_set_pin"]            | cfg.trigger_set_pin;
  cfg.trigger_reset_pin          = doc["trigger_reset_pin"]          | cfg.trigger_reset_pin;
  bool hasIn3Pin                 = doc["trigger_in3_pin"].is<int>();
  cfg.trigger_in3_pin            = doc["trigger_in3_pin"]            | cfg.trigger_in3_pin;
  cfg.trigger_set_active_high    = doc["trigger_set_active_high"]    | cfg.trigger_set_active_high;
  cfg.trigger_reset_active_high  = doc["trigger_reset_active_high"]  | cfg.trigger_reset_active_high;
  cfg.trigger_in3_active_high    = doc["trigger_in3_active_high"]    | cfg.trigger_in3_active_high;
  cfg.trigger_set_contact_nc     = doc["trigger_set_contact_nc"]     | cfg.trigger_set_contact_nc;
  cfg.trigger_in3_contact_nc     = doc["trigger_in3_contact_nc"]     | cfg.trigger_in3_contact_nc;
  cfg.trigger_in2_name           = doc["trigger_in2_name"]           | cfg.trigger_in2_name;
  cfg.trigger_in3_name           = doc["trigger_in3_name"]           | cfg.trigger_in3_name;
  cfg.trigger_in2_symbol         = doc["trigger_in2_symbol"]         | cfg.trigger_in2_symbol;
  cfg.trigger_in3_symbol         = doc["trigger_in3_symbol"]         | cfg.trigger_in3_symbol;
  cfg.output_pin                 = doc["output_pin"]                 | cfg.output_pin;
  if (!hasIn3Pin &&
      (cfg.trigger_reset_pin == cfg.trigger_in3_pin || cfg.trigger_set_pin == cfg.trigger_in3_pin ||
       cfg.output_pin == cfg.trigger_in3_pin || cfg.output_pin == cfg.trigger_reset_pin ||
       (cfg.trigger_reset_pin == 3 && cfg.trigger_set_pin == 2))) {
    Config def;
    applyDefaults(def);
    cfg.trigger_reset_pin = def.trigger_reset_pin;
    cfg.trigger_set_pin = def.trigger_set_pin;
    cfg.trigger_in3_pin = def.trigger_in3_pin;
    cfg.output_pin = def.output_pin;
    debugLog("SPEICHER", "2-Eingangs-Pinbelegung auf IN1=%d, IN2=%d, IN3=%d, OUT=%d migriert.",
             cfg.trigger_reset_pin, cfg.trigger_set_pin, cfg.trigger_in3_pin, cfg.output_pin);
  }
  cfg.status_led_pin             = doc["status_led_pin"]             | cfg.status_led_pin;
  cfg.reset_on_mail              = doc["reset_on_mail"]              | cfg.reset_on_mail;
  cfg.output_blink               = doc["output_blink"]               | cfg.output_blink;
  cfg.face_detect_enabled        = doc["face_detect_enabled"]        | cfg.face_detect_enabled;
  cfg.face_detect_cooldown_s     = doc["face_detect_cooldown_s"]     | cfg.face_detect_cooldown_s;
  cfg.face_detect_confirm2       = doc["face_detect_confirm2"]       | cfg.face_detect_confirm2;
  cfg.face_detect_channels       = doc["face_detect_channels"]       | cfg.face_detect_channels;
  cfg.camera_vflip               = doc["camera_vflip"]               | cfg.camera_vflip;
  cfg.camera_hmirror             = doc["camera_hmirror"]             | cfg.camera_hmirror;
  cfg.camera_rotation            = doc["camera_rotation"]            | cfg.camera_rotation;
  cfg.ap_disable_on_wifi         = doc["ap_disable_on_wifi"]         | cfg.ap_disable_on_wifi;
  cfg.ntp_enabled                = doc["ntp_enabled"]                | cfg.ntp_enabled;
  cfg.ntp_server                 = doc["ntp_server"]                 | cfg.ntp_server;
  cfg.timezone                   = doc["timezone"]                   | cfg.timezone;
  cfg.temp_enabled               = doc["temp_enabled"]               | cfg.temp_enabled;
  cfg.temp_pin                   = doc["temp_pin"]                   | cfg.temp_pin;
  cfg.temp_name                  = doc["temp_name"]                  | cfg.temp_name;
  cfg.temp_low_enabled           = doc["temp_low_enabled"]           | cfg.temp_low_enabled;
  cfg.temp_low_c                 = doc["temp_low_c"]                 | cfg.temp_low_c;
  cfg.temp_high_enabled          = doc["temp_high_enabled"]          | cfg.temp_high_enabled;
  cfg.temp_high_c                = doc["temp_high_c"]                | cfg.temp_high_c;
  cfg.temp_hyst_c                = doc["temp_hyst_c"]                | cfg.temp_hyst_c;
  cfg.temp_delay_s               = doc["temp_delay_s"]               | cfg.temp_delay_s;

  return true;
}

bool ConfigManager::loadJSON(Config &cfg) {
  const char *paths[] = {JSON_PATH, JSON_TMP_PATH, JSON_BAK_PATH};
  for (const char *path : paths) {
    if (!LittleFS.exists(path)) continue;
    Config candidate = cfg;
    if (loadJSONFile(candidate, path)) {
      cfg = std::move(candidate);
      return true;
    }
  }
  return false;
}

bool ConfigManager::saveJSON(const Config &cfg) {
  if (LittleFS.exists(JSON_TMP_PATH)) LittleFS.remove(JSON_TMP_PATH);
  File f = LittleFS.open(JSON_TMP_PATH, "w");
  if (!f) return false;

  JsonDocument doc;
  doc["hostname"]      = cfg.hostname;
  doc["gui_name"]      = cfg.gui_name;
  doc["wifi_ssid"]     = cfg.wifi_ssid;
  doc["wifi_pass"]     = cfg.wifi_pass;
  doc["ap_pass"]       = cfg.ap_pass;
  doc["wifi_power_save"] = cfg.wifi_power_save;
  doc["smtp_host"]     = cfg.smtp_host;
  doc["smtp_port"]     = cfg.smtp_port;
  doc["smtp_email"]    = cfg.smtp_email;
  doc["smtp_password"] = cfg.smtp_password;
  doc["recipients"]    = cfg.recipients;
  doc["subject"]       = cfg.subject;
  doc["body"]          = cfg.body;
  doc["mail_attach_image"] = cfg.mail_attach_image;
  doc["ntfy_url"]      = cfg.ntfy_url;
  doc["history_ntfy_url"] = cfg.history_ntfy_url;
  doc["ntfy_attach_image"] = cfg.ntfy_attach_image;
  doc["telegram_enabled"] = cfg.telegram_enabled;
  doc["telegram_attach_image"] = cfg.telegram_attach_image;
  doc["telegram_commands"] = cfg.telegram_commands;
  doc["telegram_token"] = cfg.telegram_token;
  doc["telegram_chat_id"] = cfg.telegram_chat_id;
  doc["web_user"]      = cfg.web_user;
  doc["web_pass"]      = cfg.web_pass;
  doc["trigger_set_pin"]           = cfg.trigger_set_pin;
  doc["trigger_reset_pin"]         = cfg.trigger_reset_pin;
  doc["trigger_in3_pin"]           = cfg.trigger_in3_pin;
  doc["trigger_set_active_high"]   = cfg.trigger_set_active_high;
  doc["trigger_reset_active_high"] = cfg.trigger_reset_active_high;
  doc["trigger_in3_active_high"]   = cfg.trigger_in3_active_high;
  doc["trigger_set_contact_nc"]    = cfg.trigger_set_contact_nc;
  doc["trigger_in3_contact_nc"]    = cfg.trigger_in3_contact_nc;
  doc["trigger_in2_name"]          = cfg.trigger_in2_name;
  doc["trigger_in3_name"]          = cfg.trigger_in3_name;
  doc["trigger_in2_symbol"]        = cfg.trigger_in2_symbol;
  doc["trigger_in3_symbol"]        = cfg.trigger_in3_symbol;
  doc["output_pin"]                = cfg.output_pin;
  doc["status_led_pin"]            = cfg.status_led_pin;
  doc["reset_on_mail"]             = cfg.reset_on_mail;
  doc["output_blink"]              = cfg.output_blink;
  doc["face_detect_enabled"]       = cfg.face_detect_enabled;
  doc["face_detect_cooldown_s"]    = cfg.face_detect_cooldown_s;
  doc["face_detect_confirm2"]      = cfg.face_detect_confirm2;
  doc["face_detect_channels"]      = cfg.face_detect_channels;
  doc["camera_vflip"]              = cfg.camera_vflip;
  doc["camera_hmirror"]            = cfg.camera_hmirror;
  doc["camera_rotation"]           = cfg.camera_rotation;
  doc["ap_disable_on_wifi"]        = cfg.ap_disable_on_wifi;
  doc["ntp_enabled"]               = cfg.ntp_enabled;
  doc["ntp_server"]                = cfg.ntp_server;
  doc["timezone"]                  = cfg.timezone;
  doc["temp_enabled"]              = cfg.temp_enabled;
  doc["temp_pin"]                  = cfg.temp_pin;
  doc["temp_name"]                 = cfg.temp_name;
  doc["temp_low_enabled"]          = cfg.temp_low_enabled;
  doc["temp_low_c"]                = cfg.temp_low_c;
  doc["temp_high_enabled"]         = cfg.temp_high_enabled;
  doc["temp_high_c"]               = cfg.temp_high_c;
  doc["temp_hyst_c"]               = cfg.temp_hyst_c;
  doc["temp_delay_s"]              = cfg.temp_delay_s;

  size_t expected = measureJson(doc);
  size_t written = serializeJson(doc, f);
  f.flush();
  f.close();
  if (written != expected) {
    LittleFS.remove(JSON_TMP_PATH);
    return false;
  }
  return commitTempFile(JSON_TMP_PATH, JSON_PATH, JSON_BAK_PATH);
}

bool ConfigManager::getTag(const char *xml, const char *tag, String &out) {
  if (!xml || !tag) return false;
  char o[48];
  char c[48];
  int olen = snprintf(o, sizeof(o), "<%s>", tag);
  int clen = snprintf(c, sizeof(c), "</%s>", tag);
  if (olen <= 0 || clen <= 0 || olen >= static_cast<int>(sizeof(o)) || clen >= static_cast<int>(sizeof(c))) {
    return false;
  }
  const char *s = strstr(xml, o);
  if (!s) return false;
  s += olen;
  const char *e = strstr(s, c);
  if (!e || e <= s) return false;

  size_t rawLen = static_cast<size_t>(e - s);
  out = "";
  if (!out.reserve(rawLen)) return false;
  for (size_t i = 0; i < rawLen; ++i) {
    if (s[i] == '&') {
      if (i + 4 <= rawLen && memcmp(s + i, "&lt;", 4) == 0) {
        out += '<';
        i += 3;
        continue;
      }
      if (i + 4 <= rawLen && memcmp(s + i, "&gt;", 4) == 0) {
        out += '>';
        i += 3;
        continue;
      }
      if (i + 5 <= rawLen && memcmp(s + i, "&amp;", 5) == 0) {
        out += '&';
        i += 4;
        continue;
      }
    }
    out += s[i];
  }
  return true;
}

bool ConfigManager::loadXMLFile(Config &cfg, const char *path) {
  if (!path) return false;
  File f = LittleFS.open(path, "r");
  if (!f) return false;

  size_t fileSize = f.size();
  if (fileSize == 0 || fileSize > 16384) {
    f.close();
    return false;
  }
  std::unique_ptr<char[]> buffer(new (std::nothrow) char[fileSize + 1]);
  if (!buffer) {
    f.close();
    return false;
  }
  size_t readLen = f.read(reinterpret_cast<uint8_t *>(buffer.get()), fileSize);
  f.close();
  if (readLen != fileSize) return false;
  buffer[fileSize] = '\0';
  const char *xml = buffer.get();

  String v;
  if (getTag(xml, "hostname", v))                  cfg.hostname = v;
  if (getTag(xml, "gui_name", v))                  cfg.gui_name = v;
  if (getTag(xml, "wifi_ssid", v))                 cfg.wifi_ssid = v;
  if (getTag(xml, "wifi_pass", v))                 cfg.wifi_pass = v;
  if (getTag(xml, "ap_pass", v))                   cfg.ap_pass = v;
  if (getTag(xml, "wifi_power_save", v))           cfg.wifi_power_save = (v == "1" || v == "true");
  if (getTag(xml, "smtp_host", v))                 cfg.smtp_host = v;
  if (getTag(xml, "smtp_port", v))                 cfg.smtp_port = v.toInt();
  if (getTag(xml, "smtp_email", v))                cfg.smtp_email = v;
  if (getTag(xml, "smtp_password", v))             cfg.smtp_password = v;
  if (getTag(xml, "recipients", v))                cfg.recipients = v;
  if (getTag(xml, "subject", v))                   cfg.subject = v;
  if (getTag(xml, "body", v))                      cfg.body = v;
  if (getTag(xml, "mail_attach_image", v))         cfg.mail_attach_image = (v == "1" || v == "true");
  if (getTag(xml, "ntfy_url", v))                  cfg.ntfy_url = v;
  if (getTag(xml, "history_ntfy_url", v))          cfg.history_ntfy_url = v;
  if (getTag(xml, "ntfy_attach_image", v))         cfg.ntfy_attach_image = (v == "1" || v == "true");
  if (getTag(xml, "telegram_enabled", v))          cfg.telegram_enabled = (v == "1" || v == "true");
  if (getTag(xml, "telegram_attach_image", v))     cfg.telegram_attach_image = (v == "1" || v == "true");
  if (getTag(xml, "telegram_commands", v))         cfg.telegram_commands = (v == "1" || v == "true");
  if (getTag(xml, "telegram_token", v))            cfg.telegram_token = v;
  if (getTag(xml, "telegram_chat_id", v))          cfg.telegram_chat_id = v;
  if (getTag(xml, "web_user", v))                  cfg.web_user = v;
  if (getTag(xml, "web_pass", v))                  cfg.web_pass = v;
  if (getTag(xml, "trigger_set_pin", v))           cfg.trigger_set_pin = v.toInt();
  if (getTag(xml, "trigger_reset_pin", v))         cfg.trigger_reset_pin = v.toInt();
  bool hasXmlIn3 = getTag(xml, "trigger_in3_pin", v);
  if (hasXmlIn3)                                   cfg.trigger_in3_pin = v.toInt();
  if (getTag(xml, "trigger_set_active_high", v))   cfg.trigger_set_active_high = (v == "1" || v == "true");
  if (getTag(xml, "trigger_reset_active_high", v)) cfg.trigger_reset_active_high = (v == "1" || v == "true");
  if (getTag(xml, "trigger_in3_active_high", v))   cfg.trigger_in3_active_high = (v == "1" || v == "true");
  if (getTag(xml, "trigger_set_contact_nc", v))    cfg.trigger_set_contact_nc = (v == "1" || v == "true");
  if (getTag(xml, "trigger_in3_contact_nc", v))    cfg.trigger_in3_contact_nc = (v == "1" || v == "true");
  if (getTag(xml, "trigger_in2_name", v))          cfg.trigger_in2_name = v;
  if (getTag(xml, "trigger_in3_name", v))          cfg.trigger_in3_name = v;
  if (getTag(xml, "trigger_in2_symbol", v))        cfg.trigger_in2_symbol = v;
  if (getTag(xml, "trigger_in3_symbol", v))        cfg.trigger_in3_symbol = v;
  if (getTag(xml, "output_pin", v))                cfg.output_pin = v.toInt();
  if (!hasXmlIn3 &&
      (cfg.trigger_reset_pin == cfg.trigger_in3_pin || cfg.trigger_set_pin == cfg.trigger_in3_pin ||
       cfg.output_pin == cfg.trigger_in3_pin || cfg.output_pin == cfg.trigger_reset_pin ||
       (cfg.trigger_reset_pin == 3 && cfg.trigger_set_pin == 2))) {
    Config def;
    applyDefaults(def);
    cfg.trigger_reset_pin = def.trigger_reset_pin;
    cfg.trigger_set_pin = def.trigger_set_pin;
    cfg.trigger_in3_pin = def.trigger_in3_pin;
    cfg.output_pin = def.output_pin;
  }
  if (getTag(xml, "status_led_pin", v))            cfg.status_led_pin = v.toInt();
  if (getTag(xml, "reset_on_mail", v))             cfg.reset_on_mail = (v == "1" || v == "true");
  if (getTag(xml, "output_blink", v))              cfg.output_blink = (v == "1" || v == "true");
  if (getTag(xml, "face_detect_enabled", v))       cfg.face_detect_enabled = (v == "1" || v == "true");
  if (getTag(xml, "face_detect_cooldown_s", v))    cfg.face_detect_cooldown_s = v.toInt();
  if (getTag(xml, "face_detect_confirm2", v))      cfg.face_detect_confirm2 = (v == "1" || v == "true");
  if (getTag(xml, "face_detect_channels", v))      cfg.face_detect_channels = v.toInt();
  if (getTag(xml, "camera_vflip", v))              cfg.camera_vflip = (v == "1" || v == "true");
  if (getTag(xml, "camera_hmirror", v))            cfg.camera_hmirror = (v == "1" || v == "true");
  if (getTag(xml, "camera_rotation", v))           cfg.camera_rotation = v.toInt();
  if (getTag(xml, "ap_disable_on_wifi", v))        cfg.ap_disable_on_wifi = (v == "1" || v == "true");
  if (getTag(xml, "ntp_enabled", v))               cfg.ntp_enabled = (v == "1" || v == "true");
  if (getTag(xml, "ntp_server", v))                cfg.ntp_server = v;
  if (getTag(xml, "timezone", v))                  cfg.timezone = v;
  if (getTag(xml, "temp_enabled", v))              cfg.temp_enabled = (v == "1" || v == "true");
  if (getTag(xml, "temp_pin", v))                  cfg.temp_pin = v.toInt();
  if (getTag(xml, "temp_name", v))                 cfg.temp_name = v;
  if (getTag(xml, "temp_low_enabled", v))          cfg.temp_low_enabled = (v == "1" || v == "true");
  if (getTag(xml, "temp_low_c", v))                cfg.temp_low_c = v.toFloat();
  if (getTag(xml, "temp_high_enabled", v))         cfg.temp_high_enabled = (v == "1" || v == "true");
  if (getTag(xml, "temp_high_c", v))               cfg.temp_high_c = v.toFloat();
  if (getTag(xml, "temp_hyst_c", v))               cfg.temp_hyst_c = v.toFloat();
  if (getTag(xml, "temp_delay_s", v))              cfg.temp_delay_s = v.toInt();

  return true;
}

bool ConfigManager::loadXML(Config &cfg) {
  const char *paths[] = {XML_PATH, XML_TMP_PATH, XML_BAK_PATH};
  for (const char *path : paths) {
    if (!LittleFS.exists(path)) continue;
    Config candidate = cfg;
    if (loadXMLFile(candidate, path)) {
      cfg = std::move(candidate);
      return true;
    }
  }
  return false;
}

static bool writeXmlEscaped(File &f, const char *val) {
  if (!val) return true;
  const char *segStart = val;
  for (const char *p = val; *p != '\0'; ++p) {
    const char *esc = nullptr;
    if (*p == '&') esc = "&amp;";
    else if (*p == '<') esc = "&lt;";
    else if (*p == '>') esc = "&gt;";
    if (esc) {
      size_t segLen = static_cast<size_t>(p - segStart);
      if (segLen > 0 && f.write(reinterpret_cast<const uint8_t *>(segStart), segLen) != segLen) {
        return false;
      }
      if (!f.print(esc)) return false;
      segStart = p + 1;
    }
  }
  if (*segStart != '\0') {
    size_t tail = strlen(segStart);
    return f.write(reinterpret_cast<const uint8_t *>(segStart), tail) == tail;
  }
  return true;
}

static bool writeXmlTag(File &f, const char *tag, const char *val) {
  return f.print("  <") && f.print(tag) && f.print('>') &&
         writeXmlEscaped(f, val) &&
         f.print("</") && f.print(tag) && f.println('>');
}

static bool writeXmlInt(File &f, const char *tag, int val) {
  char buf[16];
  snprintf(buf, sizeof(buf), "%d", val);
  return writeXmlTag(f, tag, buf);
}

static bool writeXmlFloat(File &f, const char *tag, float val) {
  char buf[24];
  snprintf(buf, sizeof(buf), "%.1f", val);
  return writeXmlTag(f, tag, buf);
}

bool ConfigManager::saveXML(const Config &cfg) {
  if (LittleFS.exists(XML_TMP_PATH)) LittleFS.remove(XML_TMP_PATH);
  File f = LittleFS.open(XML_TMP_PATH, "w");
  if (!f) return false;

  bool ok = f.println("<config>") &&
            writeXmlTag(f, "hostname", cfg.hostname.c_str()) &&
            writeXmlTag(f, "gui_name", cfg.gui_name.c_str()) &&
            writeXmlTag(f, "wifi_ssid", cfg.wifi_ssid.c_str()) &&
            writeXmlTag(f, "wifi_pass", cfg.wifi_pass.c_str()) &&
            writeXmlTag(f, "ap_pass", cfg.ap_pass.c_str()) &&
            writeXmlInt(f, "wifi_power_save", cfg.wifi_power_save ? 1 : 0) &&
            writeXmlTag(f, "smtp_host", cfg.smtp_host.c_str()) &&
            writeXmlInt(f, "smtp_port", cfg.smtp_port) &&
            writeXmlTag(f, "smtp_email", cfg.smtp_email.c_str()) &&
            writeXmlTag(f, "smtp_password", cfg.smtp_password.c_str()) &&
            writeXmlTag(f, "recipients", cfg.recipients.c_str()) &&
            writeXmlTag(f, "subject", cfg.subject.c_str()) &&
            writeXmlTag(f, "body", cfg.body.c_str()) &&
            writeXmlInt(f, "mail_attach_image", cfg.mail_attach_image ? 1 : 0) &&
            writeXmlTag(f, "ntfy_url", cfg.ntfy_url.c_str()) &&
            writeXmlTag(f, "history_ntfy_url", cfg.history_ntfy_url.c_str()) &&
            writeXmlInt(f, "ntfy_attach_image", cfg.ntfy_attach_image ? 1 : 0) &&
            writeXmlInt(f, "telegram_enabled", cfg.telegram_enabled ? 1 : 0) &&
            writeXmlInt(f, "telegram_attach_image", cfg.telegram_attach_image ? 1 : 0) &&
            writeXmlInt(f, "telegram_commands", cfg.telegram_commands ? 1 : 0) &&
            writeXmlTag(f, "telegram_token", cfg.telegram_token.c_str()) &&
            writeXmlTag(f, "telegram_chat_id", cfg.telegram_chat_id.c_str()) &&
            writeXmlTag(f, "web_user", cfg.web_user.c_str()) &&
            writeXmlTag(f, "web_pass", cfg.web_pass.c_str()) &&
            writeXmlInt(f, "trigger_set_pin", cfg.trigger_set_pin) &&
            writeXmlInt(f, "trigger_reset_pin", cfg.trigger_reset_pin) &&
            writeXmlInt(f, "trigger_in3_pin", cfg.trigger_in3_pin) &&
            writeXmlInt(f, "trigger_set_active_high", cfg.trigger_set_active_high ? 1 : 0) &&
            writeXmlInt(f, "trigger_reset_active_high", cfg.trigger_reset_active_high ? 1 : 0) &&
            writeXmlInt(f, "trigger_in3_active_high", cfg.trigger_in3_active_high ? 1 : 0) &&
            writeXmlInt(f, "trigger_set_contact_nc", cfg.trigger_set_contact_nc ? 1 : 0) &&
            writeXmlInt(f, "trigger_in3_contact_nc", cfg.trigger_in3_contact_nc ? 1 : 0) &&
            writeXmlTag(f, "trigger_in2_name", cfg.trigger_in2_name.c_str()) &&
            writeXmlTag(f, "trigger_in3_name", cfg.trigger_in3_name.c_str()) &&
            writeXmlTag(f, "trigger_in2_symbol", cfg.trigger_in2_symbol.c_str()) &&
            writeXmlTag(f, "trigger_in3_symbol", cfg.trigger_in3_symbol.c_str()) &&
            writeXmlInt(f, "output_pin", cfg.output_pin) &&
            writeXmlInt(f, "status_led_pin", cfg.status_led_pin) &&
            writeXmlInt(f, "reset_on_mail", cfg.reset_on_mail ? 1 : 0) &&
            writeXmlInt(f, "output_blink", cfg.output_blink ? 1 : 0) &&
            writeXmlInt(f, "face_detect_enabled", cfg.face_detect_enabled ? 1 : 0) &&
            writeXmlInt(f, "face_detect_cooldown_s", cfg.face_detect_cooldown_s) &&
            writeXmlInt(f, "face_detect_confirm2", cfg.face_detect_confirm2 ? 1 : 0) &&
            writeXmlInt(f, "face_detect_channels", cfg.face_detect_channels) &&
            writeXmlInt(f, "camera_vflip", cfg.camera_vflip ? 1 : 0) &&
            writeXmlInt(f, "camera_hmirror", cfg.camera_hmirror ? 1 : 0) &&
            writeXmlInt(f, "camera_rotation", cfg.camera_rotation) &&
            writeXmlInt(f, "ap_disable_on_wifi", cfg.ap_disable_on_wifi ? 1 : 0) &&
            writeXmlInt(f, "ntp_enabled", cfg.ntp_enabled ? 1 : 0) &&
            writeXmlTag(f, "ntp_server", cfg.ntp_server.c_str()) &&
            writeXmlTag(f, "timezone", cfg.timezone.c_str()) &&
            writeXmlInt(f, "temp_enabled", cfg.temp_enabled ? 1 : 0) &&
            writeXmlInt(f, "temp_pin", cfg.temp_pin) &&
            writeXmlTag(f, "temp_name", cfg.temp_name.c_str()) &&
            writeXmlInt(f, "temp_low_enabled", cfg.temp_low_enabled ? 1 : 0) &&
            writeXmlFloat(f, "temp_low_c", cfg.temp_low_c) &&
            writeXmlInt(f, "temp_high_enabled", cfg.temp_high_enabled ? 1 : 0) &&
            writeXmlFloat(f, "temp_high_c", cfg.temp_high_c) &&
            writeXmlFloat(f, "temp_hyst_c", cfg.temp_hyst_c) &&
            writeXmlInt(f, "temp_delay_s", cfg.temp_delay_s) &&
            f.println("</config>");

  f.flush();
  f.close();
  if (!ok) {
    LittleFS.remove(XML_TMP_PATH);
    return false;
  }
  return commitTempFile(XML_TMP_PATH, XML_PATH, XML_BAK_PATH);
}