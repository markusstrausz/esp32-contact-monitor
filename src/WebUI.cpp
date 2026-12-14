#include "WebUI.h"
#include "WebCert.h"
#include "WebHttp.h"
#include "WebTemplates.h"
#include "WebWorkers.h"
#include "CameraManager.h"
#include "ConfigManager.h"
#include "DebugLog.h"
#include "EventLog.h"
#include "MailQueue.h"
#include "TimeUtil.h"
#include "TempSensor.h"
#include "Trigger.h"

#include <ESPmDNS.h>
#include <Update.h>
#include <WiFi.h>
#include <atomic>
#include <esp_https_server.h>
#include <esp_http_server.h>
#include <esp_timer.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <utility>

namespace {

Config *cfgPtr = nullptr;
const Config *activeCfgPtr = nullptr;
SemaphoreHandle_t stateMutex = nullptr;
httpd_handle_t httpsServerHandle = nullptr;
httpd_handle_t httpServerHandle = nullptr;

WebCertBundle certBundle;
WebHttp::SessionStore sessions;

std::atomic<bool> wifiReconfigPending{false};
std::atomic<bool> timeReconfigPending{false};
std::atomic<bool> tempReconfigPending{false};
std::atomic<bool> ntpTimeSynced{false};
std::atomic<bool> manualTimeSet{false};
std::atomic<bool> apDisableOnWifi{false};
std::atomic<bool> wifiPowerSaveEnabled{true};
std::atomic<const char *> wifiTxPowerLabel{""};
uint32_t wifiReconfigAtMs = 0;

struct LoginTemplateCtx {
  bool error;
  const String *hostname;
  const String *guiName;
};

struct MainPageData {
  String hostname;
  String gui_name;
  String wifi_ssid;
  bool wifi_power_save;
  String smtp_host;
  int smtp_port;
  String smtp_email;
  String recipients;
  String subject;
  String body;
  bool mail_attach_image;
  String ntfy_url;
  String history_ntfy_url;
  bool ntfy_attach_image;
  bool telegram_enabled;
  bool telegram_attach_image;
  bool telegram_commands;
  String telegram_chat_id;
  String web_user;
  int trigger_set_pin;
  int trigger_reset_pin;
  int trigger_in3_pin;
  bool trigger_set_active_high;
  bool trigger_reset_active_high;
  bool trigger_in3_active_high;
  bool trigger_set_contact_nc;
  bool trigger_in3_contact_nc;
  String trigger_in2_name;
  String trigger_in3_name;
  String trigger_in2_symbol;
  String trigger_in3_symbol;
  int output_pin;
  bool reset_on_mail;
  bool output_blink;
  bool face_detect_enabled;
  int face_detect_cooldown_s;
  bool face_detect_confirm2;
  int face_detect_channels;
  bool camera_vflip;
  bool camera_hmirror;
  int camera_rotation;
  bool ap_disable_on_wifi;
  bool ntp_enabled;
  String ntp_server;
  String timezone;
  bool temp_enabled;
  int temp_pin;
  String temp_name;
  bool temp_low_enabled;
  float temp_low_c;
  bool temp_high_enabled;
  float temp_high_c;
  float temp_hyst_c;
  int temp_delay_s;
};

Config configSnapshot() {
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  Config snapshot = *cfgPtr;
  xSemaphoreGive(stateMutex);
  return snapshot;
}

MainPageData mainPageSnapshot() {
  MainPageData d;
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  d.hostname = cfgPtr->hostname;
  d.gui_name = cfgPtr->gui_name;
  d.wifi_ssid = cfgPtr->wifi_ssid;
  d.wifi_power_save = cfgPtr->wifi_power_save;
  d.smtp_host = cfgPtr->smtp_host;
  d.smtp_port = cfgPtr->smtp_port;
  d.smtp_email = cfgPtr->smtp_email;
  d.recipients = cfgPtr->recipients;
  d.subject = cfgPtr->subject;
  d.body = cfgPtr->body;
  d.mail_attach_image = cfgPtr->mail_attach_image;
  d.ntfy_url = cfgPtr->ntfy_url;
  d.history_ntfy_url = cfgPtr->history_ntfy_url;
  d.ntfy_attach_image = cfgPtr->ntfy_attach_image;
  d.telegram_enabled = cfgPtr->telegram_enabled;
  d.telegram_attach_image = cfgPtr->telegram_attach_image;
  d.telegram_commands = cfgPtr->telegram_commands;
  d.telegram_chat_id = cfgPtr->telegram_chat_id;
  d.web_user = cfgPtr->web_user;
  d.trigger_set_pin = cfgPtr->trigger_set_pin;
  d.trigger_reset_pin = cfgPtr->trigger_reset_pin;
  d.trigger_in3_pin = cfgPtr->trigger_in3_pin;
  d.trigger_set_active_high = cfgPtr->trigger_set_active_high;
  d.trigger_reset_active_high = cfgPtr->trigger_reset_active_high;
  d.trigger_in3_active_high = cfgPtr->trigger_in3_active_high;
  d.trigger_set_contact_nc = cfgPtr->trigger_set_contact_nc;
  d.trigger_in3_contact_nc = cfgPtr->trigger_in3_contact_nc;
  d.trigger_in2_name = cfgPtr->trigger_in2_name;
  d.trigger_in3_name = cfgPtr->trigger_in3_name;
  d.trigger_in2_symbol = cfgPtr->trigger_in2_symbol;
  d.trigger_in3_symbol = cfgPtr->trigger_in3_symbol;
  d.output_pin = cfgPtr->output_pin;
  d.reset_on_mail = cfgPtr->reset_on_mail;
  d.output_blink = cfgPtr->output_blink;
  d.face_detect_enabled = cfgPtr->face_detect_enabled;
  d.face_detect_cooldown_s = cfgPtr->face_detect_cooldown_s;
  d.face_detect_confirm2 = cfgPtr->face_detect_confirm2;
  d.face_detect_channels = cfgPtr->face_detect_channels;
  d.camera_vflip = cfgPtr->camera_vflip;
  d.camera_hmirror = cfgPtr->camera_hmirror;
  d.camera_rotation = cfgPtr->camera_rotation;
  d.ap_disable_on_wifi = cfgPtr->ap_disable_on_wifi;
  d.ntp_enabled = cfgPtr->ntp_enabled;
  d.ntp_server = cfgPtr->ntp_server;
  d.timezone = cfgPtr->timezone;
  d.temp_enabled = cfgPtr->temp_enabled;
  d.temp_pin = cfgPtr->temp_pin;
  d.temp_name = cfgPtr->temp_name;
  d.temp_low_enabled = cfgPtr->temp_low_enabled;
  d.temp_low_c = cfgPtr->temp_low_c;
  d.temp_high_enabled = cfgPtr->temp_high_enabled;
  d.temp_high_c = cfgPtr->temp_high_c;
  d.temp_hyst_c = cfgPtr->temp_hyst_c;
  d.temp_delay_s = cfgPtr->temp_delay_s;
  xSemaphoreGive(stateMutex);
  return d;
}

bool requiresPasswordChangeLocked() {
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  bool required = ConfigManager::requiresWebPasswordChange(*cfgPtr);
  xSemaphoreGive(stateMutex);
  return required;
}

void configIdentity(String &hostname, String &guiName) {
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  hostname = cfgPtr->hostname;
  guiName = cfgPtr->gui_name;
  xSemaphoreGive(stateMutex);
}

bool isHttpsFullyAuthenticated(httpd_req_t *req) {
  return sessions.isAuthenticated(req) && !requiresPasswordChangeLocked();
}

bool ioChanged(const Config &a, const Config &b) {
  return a.trigger_set_pin != b.trigger_set_pin ||
         a.trigger_reset_pin != b.trigger_reset_pin ||
         a.trigger_in3_pin != b.trigger_in3_pin ||
         a.trigger_set_active_high != b.trigger_set_active_high ||
         a.trigger_reset_active_high != b.trigger_reset_active_high ||
         a.trigger_in3_active_high != b.trigger_in3_active_high ||
         a.output_pin != b.output_pin || a.status_led_pin != b.status_led_pin ||
         a.output_blink != b.output_blink;
}

bool resolveLoginPlaceholder(const char *key, size_t keyLen, WebHttp::ChunkWriter &w, void *ctx) {
  const LoginTemplateCtx *c = static_cast<const LoginTemplateCtx *>(ctx);
  if (keyLen == 8 && memcmp(key, "HOSTNAME", 8) == 0) {
    return w.writeEscaped(c->hostname->c_str());
  }
  if (keyLen == 8 && memcmp(key, "GUI_NAME", 8) == 0) {
    const String *name = (c->guiName && c->guiName->length() > 0) ? c->guiName : c->hostname;
    return w.writeEscaped(name->c_str());
  }
  if (keyLen == 11 && memcmp(key, "LOGIN_ERROR", 11) == 0) {
    if (!c->error) return true;
    return w.writeCStr("<div class=\"error\">Benutzer oder Passwort falsch!</div>");
  }
  return false;
}

bool resolveChangePwdPlaceholder(const char *key, size_t keyLen, WebHttp::ChunkWriter &w, void *ctx) {
  const String *error = static_cast<const String *>(ctx);
  if (keyLen == 9 && memcmp(key, "PWD_ERROR", 9) == 0) {
    if (error->length() == 0) return true;
    return w.writeCStr("<p class=\"error\">") && w.writeEscaped(error->c_str()) && w.writeCStr("</p>");
  }
  return false;
}

bool resolveSymbolPlaceholder(const char *suffix, size_t suffixLen, const String &selected,
                              WebHttp::ChunkWriter &w) {
  static const char *const kSymKeys[][2] = {
      {"DOOR", "door"}, {"WINDOW", "window"}, {"GATE", "gate"}, {"SWITCH", "switch"},
      {"CONTACT", "contact"}, {"MOTION", "motion"}, {"TEMP", "temp"}, {"WATER", "water"}
  };
  for (const auto &entry : kSymKeys) {
    if (strlen(entry[0]) == suffixLen && memcmp(suffix, entry[0], suffixLen) == 0) {
      return w.writeCStr(selected == entry[1] ? "selected" : "");
    }
  }
  return false;
}

bool resolveMainPlaceholder(const char *key, size_t keyLen, WebHttp::ChunkWriter &w, void *ctx) {
  const MainPageData *cfg = static_cast<const MainPageData *>(ctx);
  auto match = [&](const char *name) {
    return strlen(name) == keyLen && memcmp(key, name, keyLen) == 0;
  };
  if (match("HOSTNAME")) return w.writeEscaped(cfg->hostname.c_str());
  if (match("GUI_NAME")) {
    const String &name = cfg->gui_name.length() > 0 ? cfg->gui_name : cfg->hostname;
    return w.writeEscaped(name.c_str());
  }
  if (match("WIFI_SSID")) return w.writeEscaped(cfg->wifi_ssid.c_str());
  if (match("WIFI_POWER_SAVE")) return w.writeCStr(cfg->wifi_power_save ? "checked" : "");
  if (match("SMTP_HOST")) return w.writeEscaped(cfg->smtp_host.c_str());
  if (match("SMTP_PORT")) return w.writeInt(cfg->smtp_port);
  if (match("SMTP_EMAIL")) return w.writeEscaped(cfg->smtp_email.c_str());
  if (match("RECIPIENTS")) return w.writeEscaped(cfg->recipients.c_str());
  if (match("SUBJECT")) return w.writeEscaped(cfg->subject.c_str());
  if (match("BODY")) return w.writeEscaped(cfg->body.c_str());
  if (match("MAIL_ATTACH_IMAGE")) return w.writeCStr(cfg->mail_attach_image ? "checked" : "");
  if (match("NTFY_URL")) return w.writeEscaped(cfg->ntfy_url.c_str());
  if (match("HISTORY_NTFY_URL")) return w.writeEscaped(cfg->history_ntfy_url.c_str());
  if (match("NTFY_ATTACH_IMAGE")) return w.writeCStr(cfg->ntfy_attach_image ? "checked" : "");
  if (match("TELEGRAM_ENABLED")) return w.writeCStr(cfg->telegram_enabled ? "checked" : "");
  if (match("TELEGRAM_ATTACH_IMAGE")) return w.writeCStr(cfg->telegram_attach_image ? "checked" : "");
  if (match("TELEGRAM_COMMANDS")) return w.writeCStr(cfg->telegram_commands ? "checked" : "");
  if (match("TELEGRAM_CHAT_ID")) return w.writeEscaped(cfg->telegram_chat_id.c_str());
  if (match("WEB_USER")) return w.writeEscaped(cfg->web_user.c_str());
  if (match("TRIGGER_SET")) return w.writeInt(cfg->trigger_set_pin);
  if (match("TRIGGER_RESET")) return w.writeInt(cfg->trigger_reset_pin);
  if (match("TRIGGER_IN3")) return w.writeInt(cfg->trigger_in3_pin);
  if (match("TRIGGER_SET_LOW")) return w.writeCStr(cfg->trigger_set_active_high ? "" : "selected");
  if (match("TRIGGER_SET_HIGH")) return w.writeCStr(cfg->trigger_set_active_high ? "selected" : "");
  if (match("TRIGGER_RESET_LOW")) return w.writeCStr(cfg->trigger_reset_active_high ? "" : "selected");
  if (match("TRIGGER_RESET_HIGH")) return w.writeCStr(cfg->trigger_reset_active_high ? "selected" : "");
  if (match("TRIGGER_IN3_LOW")) return w.writeCStr(cfg->trigger_in3_active_high ? "" : "selected");
  if (match("TRIGGER_IN3_HIGH")) return w.writeCStr(cfg->trigger_in3_active_high ? "selected" : "");
  if (match("TRIGGER_SET_CONTACT_NO")) return w.writeCStr(cfg->trigger_set_contact_nc ? "" : "selected");
  if (match("TRIGGER_SET_CONTACT_NC")) return w.writeCStr(cfg->trigger_set_contact_nc ? "selected" : "");
  if (match("TRIGGER_IN3_CONTACT_NO")) return w.writeCStr(cfg->trigger_in3_contact_nc ? "" : "selected");
  if (match("TRIGGER_IN3_CONTACT_NC")) return w.writeCStr(cfg->trigger_in3_contact_nc ? "selected" : "");
  if (match("IN2_NAME")) return w.writeEscaped(cfg->trigger_in2_name.c_str());
  if (match("IN3_NAME")) return w.writeEscaped(cfg->trigger_in3_name.c_str());
  if (match("IN2_SYMBOL")) return w.writeEscaped(cfg->trigger_in2_symbol.c_str());
  if (match("IN3_SYMBOL")) return w.writeEscaped(cfg->trigger_in3_symbol.c_str());
  if (keyLen > 8 && memcmp(key, "IN2_SYM_", 8) == 0) {
    return resolveSymbolPlaceholder(key + 8, keyLen - 8, cfg->trigger_in2_symbol, w);
  }
  if (keyLen > 8 && memcmp(key, "IN3_SYM_", 8) == 0) {
    return resolveSymbolPlaceholder(key + 8, keyLen - 8, cfg->trigger_in3_symbol, w);
  }
  if (match("OUTPUT_PIN")) return w.writeInt(cfg->output_pin);
  if (match("RESET_ON_MAIL")) return w.writeCStr(cfg->reset_on_mail ? "checked" : "");
  if (match("OUTPUT_BLINK")) return w.writeCStr(cfg->output_blink ? "checked" : "");
  if (match("FACE_DETECT_ENABLED")) return w.writeCStr(cfg->face_detect_enabled ? "checked" : "");
  if (match("FACE_DETECT_COOLDOWN")) return w.writeInt(cfg->face_detect_cooldown_s);
  if (match("FACE_DETECT_CONFIRM2")) return w.writeCStr(cfg->face_detect_confirm2 ? "checked" : "");
  if (match("FACE_CH_MAIL")) return w.writeCStr((cfg->face_detect_channels & MailQueue::ChannelMail) ? "checked" : "");
  if (match("FACE_CH_NTFY")) return w.writeCStr((cfg->face_detect_channels & MailQueue::ChannelNtfy) ? "checked" : "");
  if (match("FACE_CH_TELEGRAM")) return w.writeCStr((cfg->face_detect_channels & MailQueue::ChannelTelegram) ? "checked" : "");
  if (match("CAMERA_VFLIP")) return w.writeCStr(cfg->camera_vflip ? "checked" : "");
  if (match("CAMERA_HMIRROR")) return w.writeCStr(cfg->camera_hmirror ? "checked" : "");
  if (match("CAMERA_ROT_0")) return w.writeCStr(cfg->camera_rotation == 0 ? "selected" : "");
  if (match("CAMERA_ROT_90")) return w.writeCStr(cfg->camera_rotation == 90 ? "selected" : "");
  if (match("CAMERA_ROT_180")) return w.writeCStr(cfg->camera_rotation == 180 ? "selected" : "");
  if (match("CAMERA_ROT_270")) return w.writeCStr(cfg->camera_rotation == 270 ? "selected" : "");
  if (match("AP_DISABLE_ON_WIFI")) return w.writeCStr(cfg->ap_disable_on_wifi ? "checked" : "");
  if (match("NTP_ENABLED")) return w.writeCStr(cfg->ntp_enabled ? "checked" : "");
  if (match("NTP_SERVER")) return w.writeEscaped(cfg->ntp_server.c_str());
  if (match("TIMEZONE")) return w.writeEscaped(cfg->timezone.c_str());
  auto writeFloat1 = [&](float v) {
    char buf[24];
    snprintf(buf, sizeof(buf), "%.1f", v);
    return w.writeCStr(buf);
  };
  if (match("TEMP_ENABLED")) return w.writeCStr(cfg->temp_enabled ? "checked" : "");
  if (match("TEMP_PIN")) return w.writeInt(cfg->temp_pin);
  if (match("TEMP_NAME")) return w.writeEscaped(cfg->temp_name.c_str());
  if (match("TEMP_LOW_ENABLED")) return w.writeCStr(cfg->temp_low_enabled ? "checked" : "");
  if (match("TEMP_LOW_C")) return writeFloat1(cfg->temp_low_c);
  if (match("TEMP_HIGH_ENABLED")) return w.writeCStr(cfg->temp_high_enabled ? "checked" : "");
  if (match("TEMP_HIGH_C")) return writeFloat1(cfg->temp_high_c);
  if (match("TEMP_HYST_C")) return writeFloat1(cfg->temp_hyst_c);
  if (match("TEMP_DELAY_S")) return w.writeInt(cfg->temp_delay_s);
  if (match("IO_PIN_HINT")) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    return w.writeCStr("GPIO 48 ist fuer die Status-LED, GPIO 0 fuer den Reset und GPIO 4-13, 15-18 fuer die Kamera reserviert. Erlaubte GPIOs: 1-3, 14, 21, 38-42, 47.");
#else
    return w.writeCStr("GPIO 8 ist fuer die Status-LED und GPIO 9 fuer den Reset reserviert.");
#endif
  }
  return false;
}

esp_err_t sendLoginPage(httpd_req_t *req, bool error, const String &hostname, const String &guiName) {
  LoginTemplateCtx ctx{error, &hostname, &guiName};
  return WebHttp::sendTemplate(req, "200 OK", WebTemplates::kLoginHtml, resolveLoginPlaceholder, &ctx);
}

esp_err_t sendChangePasswordPage(httpd_req_t *req, const char *status, const String &error) {
  String errCopy = error;
  return WebHttp::sendTemplate(req, status, WebTemplates::kChangePwdHtml, resolveChangePwdPlaceholder, &errCopy);
}

esp_err_t sendSessionRedirect(httpd_req_t *req, const char *cookieValue) {
  httpd_resp_set_status(req, "302 Found");
  httpd_resp_set_hdr(req, "Location", "/");
  httpd_resp_set_hdr(req, "Set-Cookie", cookieValue);
  return httpd_resp_send(req, "", 0);
}

esp_err_t handleHttpsRoot(httpd_req_t *req) {
  if (!sessions.isAuthenticated(req)) {
    String hostname, guiName;
    configIdentity(hostname, guiName);
    return sendLoginPage(req, false, hostname, guiName);
  }
  if (requiresPasswordChangeLocked()) {
    return sendChangePasswordPage(req, "200 OK", "");
  }
  MainPageData snapshot = mainPageSnapshot();
  return WebHttp::sendTemplate(req, "200 OK", WebTemplates::kMainHtml, resolveMainPlaceholder, &snapshot);
}

esp_err_t handleHttpsLogin(httpd_req_t *req) {
  WebHttp::FormData form;
  if (!WebHttp::parseForm(req, form)) return ESP_FAIL;
  const char *user = form.find("web_user");
  const char *pass = form.find("web_pass");
  if (!user) user = "";
  if (!pass) pass = "";

  xSemaphoreTake(stateMutex, portMAX_DELAY);
  bool matched = (cfgPtr->web_user == user && cfgPtr->web_pass == pass);
  bool pwdChangeRequired = matched && ConfigManager::requiresWebPasswordChange(*cfgPtr);
  String hostname = matched ? String() : cfgPtr->hostname;
  String guiName = matched ? String() : cfgPtr->gui_name;
  xSemaphoreGive(stateMutex);

  if (matched) {
    debugLog("WEB", "Anmeldung erfolgreich; Passwortwechsel erforderlich=%s",
             pwdChangeRequired ? "ja" : "nein");
    uint32_t tok = esp_random();
    if (tok == 0) tok = 1;
    sessions.add(tok);
    EventLog::add(EventLog::Info, "Web", "Anmeldung erfolgreich");
    char cookieBuf[96];
    snprintf(cookieBuf, sizeof(cookieBuf), "%s=%lu; Path=/; HttpOnly; Secure; SameSite=Strict",
             WebHttp::kSessionCookieName, static_cast<unsigned long>(tok));
    return sendSessionRedirect(req, cookieBuf);
  }
  debugLog("WEB", "Anmeldung fehlgeschlagen.");
  EventLog::add(EventLog::Error, "Web", "Anmeldung fehlgeschlagen");
  return sendLoginPage(req, true, hostname, guiName);
}

esp_err_t handleHttpsChangePassword(httpd_req_t *req) {
  if (!sessions.isAuthenticated(req)) {
    if (!WebHttp::discardRequestBody(req)) return ESP_FAIL;
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  WebHttp::FormData form;
  if (!WebHttp::parseForm(req, form)) return ESP_FAIL;
  String password = form.fieldString("new_password");
  String confirmation = form.fieldString("confirm_password");
  String error;
  if (!ConfigManager::validateNewWebPassword(password, confirmation, error)) {
    debugLog("WEB", "Passwortwechsel abgelehnt: %s", error.c_str());
    return sendChangePasswordPage(req, "400 Bad Request", error);
  }

  Config candidate = configSnapshot();
  if (!ConfigManager::requiresWebPasswordChange(candidate)) {
    return WebHttp::sendText(req, "403 Forbidden", "text/plain", "Passwortwechsel nicht erforderlich.");
  }
  candidate.web_pass = password;
  if (!ConfigManager::save(candidate)) {
    Serial.println("Web-Passwort konnte nicht gespeichert werden.");
    return sendChangePasswordPage(req, "500 Server Error", "Speichern fehlgeschlagen. Bitte erneut versuchen.");
  }
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  if (!ConfigManager::requiresWebPasswordChange(*cfgPtr)) {
    xSemaphoreGive(stateMutex);
    return WebHttp::sendText(req, "403 Forbidden", "text/plain", "Passwortwechsel nicht erforderlich.");
  }
  *cfgPtr = candidate;
  xSemaphoreGive(stateMutex);
  debugLog("WEB", "Erstpasswort geaendert; erneute Anmeldung erforderlich.");
  EventLog::add(EventLog::Success, "Web", "Web-Passwort geaendert");

  sessions.clearAll();
  char cookieBuf[96];
  snprintf(cookieBuf, sizeof(cookieBuf), "%s=0; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=0",
           WebHttp::kSessionCookieName);
  return sendSessionRedirect(req, cookieBuf);
}

esp_err_t handleHttpsLogout(httpd_req_t *req) {
  uint32_t tok = 0;
  if (sessions.extractToken(req, tok) && sessions.clearToken(tok)) {
    debugLog("WEB", "Abmeldung.");
  }
  char cookieBuf[96];
  snprintf(cookieBuf, sizeof(cookieBuf), "%s=0; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=0",
           WebHttp::kSessionCookieName);
  return sendSessionRedirect(req, cookieBuf);
}

static bool writeTempJsonFields(WebHttp::ChunkWriter &w, const TempSnapshot &ts, const String &tempName,
                                int tempPinCfg, bool lowEn, float lowC, bool highEn, float highC,
                                float hystC, int delayS, bool includeLeadingComma) {
  char lowBuf[20], highBuf[20], hystBuf[20], tempBuf[24];
  snprintf(lowBuf, sizeof(lowBuf), "%.1f", lowC);
  snprintf(highBuf, sizeof(highBuf), "%.1f", highC);
  snprintf(hystBuf, sizeof(hystBuf), "%.1f", hystC);
  if (ts.valid) snprintf(tempBuf, sizeof(tempBuf), "%.1f", ts.tempC);
  return (!includeLeadingComma || w.writeCStr(",")) &&
         w.writeCStr("\"temp_enabled\":") && w.writeCStr(ts.enabled ? "true" : "false") &&
         w.writeCStr(",\"temp_valid\":") && w.writeCStr(ts.valid ? "true" : "false") &&
         w.writeCStr(",\"temp_pin\":") && w.writeInt(ts.enabled ? ts.pin : tempPinCfg) &&
         w.writeCStr(",\"temp_name\":\"") && w.writeJsonEscaped(tempName.c_str()) &&
         w.writeCStr("\",\"temp_c\":") && w.writeCStr(ts.valid ? tempBuf : "null") &&
         w.writeCStr(",\"temp_state\":\"") && w.writeJsonEscaped(TempMonitor::stateKey(ts.state)) &&
         w.writeCStr("\",\"temp_state_label\":\"") && w.writeJsonEscaped(TempMonitor::stateLabel(ts.state)) &&
         w.writeCStr("\",\"temp_low_enabled\":") && w.writeCStr(lowEn ? "true" : "false") &&
         w.writeCStr(",\"temp_low_c\":") && w.writeCStr(lowBuf) &&
         w.writeCStr(",\"temp_high_enabled\":") && w.writeCStr(highEn ? "true" : "false") &&
         w.writeCStr(",\"temp_high_c\":") && w.writeCStr(highBuf) &&
         w.writeCStr(",\"temp_hyst_c\":") && w.writeCStr(hystBuf) &&
         w.writeCStr(",\"temp_delay_s\":") && w.writeInt(delayS);
}

esp_err_t handleHttpsStatus(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  bool connected = (WiFi.status() == WL_CONNECTED);
  char ipBuf[16] = "0.0.0.0";
  char ssidBuf[36] = "";
  int rssi = 0;
  if (connected) {
    IPAddress ip = WiFi.localIP();
    snprintf(ipBuf, sizeof(ipBuf), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
    String ssid = WiFi.SSID();
    snprintf(ssidBuf, sizeof(ssidBuf), "%s", ssid.c_str());
    rssi = WiFi.RSSI();
  }
  int ioSet = (activeCfgPtr->trigger_set_pin >= 0) ? digitalRead(activeCfgPtr->trigger_set_pin) : -1;
  int ioReset = (activeCfgPtr->trigger_reset_pin >= 0) ? digitalRead(activeCfgPtr->trigger_reset_pin) : -1;
  int ioIn3 = (activeCfgPtr->trigger_in3_pin >= 0) ? digitalRead(activeCfgPtr->trigger_in3_pin) : -1;
  int ioOut = (activeCfgPtr->output_pin >= 0) ? digitalRead(activeCfgPtr->output_pin) : -1;
  bool ioSetActive = (activeCfgPtr->trigger_set_pin >= 0) &&
      (ioSet == (activeCfgPtr->trigger_set_active_high ? HIGH : LOW));
  bool ioResetActive = (activeCfgPtr->trigger_reset_pin >= 0) &&
      (ioReset == (activeCfgPtr->trigger_reset_active_high ? HIGH : LOW));
  bool ioIn3Active = (activeCfgPtr->trigger_in3_pin >= 0) &&
      (ioIn3 == (activeCfgPtr->trigger_in3_active_high ? HIGH : LOW));
  bool ioOutActive = Trigger::isOutputActive();

  xSemaphoreTake(stateMutex, portMAX_DELAY);
  String in2Name = cfgPtr->trigger_in2_name;
  String in3Name = cfgPtr->trigger_in3_name;
  String in2Symbol = cfgPtr->trigger_in2_symbol;
  String in3Symbol = cfgPtr->trigger_in3_symbol;
  bool in2ContactNc = cfgPtr->trigger_set_contact_nc;
  bool in3ContactNc = cfgPtr->trigger_in3_contact_nc;
  bool smtpConfigured = cfgPtr->smtp_host.length() > 0 && cfgPtr->recipients.length() > 0;
  bool ntfyAlarmConfigured = cfgPtr->ntfy_url.length() > 0;
  bool ntfyEnabled = cfgPtr->history_ntfy_url.length() > 0;
  bool tgEnabled = cfgPtr->telegram_enabled;
  bool faceEnabled = cfgPtr->face_detect_enabled;
  int faceCooldown = cfgPtr->face_detect_cooldown_s;
  bool tempEnabled = cfgPtr->temp_enabled;
  int tempPin = cfgPtr->temp_pin;
  String tempName = cfgPtr->temp_name;
  bool tempLowEnabled = cfgPtr->temp_low_enabled;
  float tempLowC = cfgPtr->temp_low_c;
  bool tempHighEnabled = cfgPtr->temp_high_enabled;
  float tempHighC = cfgPtr->temp_high_c;
  float tempHystC = cfgPtr->temp_hyst_c;
  int tempDelayS = cfgPtr->temp_delay_s;
  WebWorkers::TelemetrySnapshot tel = WebWorkers::captureTelemetryLocked(*cfgPtr);
  xSemaphoreGive(stateMutex);
  TempSnapshot tempSnap = TempSensor::snapshot();
  tempSnap.enabled = tempEnabled;

  httpd_resp_set_status(req, "200 OK");
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache, no-store, must-revalidate");

  WebHttp::ChunkWriter w(req);
  wifi_mode_t wmode = WiFi.getMode();
  bool apActive = (wmode == WIFI_AP || wmode == WIFI_AP_STA);
  const char *txPower = wifiTxPowerLabel.load();
  bool powerSave = wifiPowerSaveEnabled.load();
  time_t nowEpoch = time(nullptr);
  bool timeValid = TimeUtil::isValidEpoch(nowEpoch);
  char timeStr[24] = "";
  if (timeValid && !TimeUtil::formatLocalDateTime(nowEpoch, timeStr, sizeof(timeStr))) {
    timeStr[0] = '\0';
  }
  const char *timeSource = !timeValid ? "Nicht gestellt" : (manualTimeSet.load() ? "Manuell" : "NTP");
  bool ok = w.writeCStr("{\"wifi_connected\":") && w.writeCStr(connected ? "true" : "false") &&
            w.writeCStr(",\"ap_active\":") && w.writeCStr(apActive ? "true" : "false") &&
            w.writeCStr(",\"wifi_power_save\":") && w.writeCStr(powerSave ? "true" : "false") &&
            w.writeCStr(",\"wifi_tx_power\":\"") && w.writeJsonEscaped(txPower ? txPower : "") &&
            w.writeCStr("\",\"time_valid\":") && w.writeCStr(timeValid ? "true" : "false") &&
            w.writeCStr(",\"time_epoch\":") && w.writeULong(timeValid ? static_cast<unsigned long>(nowEpoch) : 0UL) &&
            w.writeCStr(",\"time_str\":\"") && w.writeJsonEscaped(timeStr) &&
            w.writeCStr("\",\"time_source\":\"") && w.writeJsonEscaped(timeSource) &&
            w.writeCStr("\",\"heap_free\":") && w.writeULong(static_cast<unsigned long>(ESP.getFreeHeap())) &&
            w.writeCStr(",\"heap_min\":") && w.writeULong(static_cast<unsigned long>(ESP.getMinFreeHeap())) &&
            w.writeCStr(",\"heap_max_block\":") && w.writeULong(static_cast<unsigned long>(ESP.getMaxAllocHeap())) &&
            w.writeCStr(",\"uptime_s\":") && w.writeULong(static_cast<unsigned long>(esp_timer_get_time() / 1000000ULL)) &&
            w.writeCStr(",\"camera_supported\":") && w.writeCStr(CameraManager::isSupported() ? "true" : "false") &&
            w.writeCStr(",\"camera_ready\":") && w.writeCStr(CameraManager::isReady() ? "true" : "false") &&
            w.writeCStr(",\"face_detect_enabled\":") && w.writeCStr(faceEnabled ? "true" : "false") &&
            w.writeCStr(",\"face_detect_scans\":") && w.writeULong(tel.faceScans) &&
            w.writeCStr(",\"face_detect_paused\":") && w.writeCStr(tel.facePaused ? "true" : "false") &&
            w.writeCStr(",\"face_detect_hits\":") && w.writeULong(tel.faceHits) &&
            w.writeCStr(",\"face_detect_last\":") && w.writeInt(tel.faceLast) &&
            w.writeCStr(",\"face_detect_cooldown_s\":") && w.writeInt(faceCooldown) &&
            w.writeCStr(",\"face_cooldown_active\":") && w.writeCStr(tel.faceCooldownActive ? "true" : "false") &&
            w.writeCStr(",\"face_last_ago_s\":") && w.writeULong(tel.faceLastAgoS) &&
            w.writeCStr(",\"ip\":\"") && w.writeJsonEscaped(ipBuf) &&
            w.writeCStr("\",\"ssid\":\"") && w.writeJsonEscaped(ssidBuf) &&
            w.writeCStr("\",\"rssi\":") && w.writeInt(rssi) &&
            w.writeCStr(",\"io_set\":") && w.writeInt(ioSet) &&
            w.writeCStr(",\"io_reset\":") && w.writeInt(ioReset) &&
            w.writeCStr(",\"io_in3\":") && w.writeInt(ioIn3) &&
            w.writeCStr(",\"io_out\":") && w.writeInt(ioOut) &&
            w.writeCStr(",\"io_set_active\":") && w.writeCStr(ioSetActive ? "true" : "false") &&
            w.writeCStr(",\"io_reset_active\":") && w.writeCStr(ioResetActive ? "true" : "false") &&
            w.writeCStr(",\"io_in3_active\":") && w.writeCStr(ioIn3Active ? "true" : "false") &&
            w.writeCStr(",\"io_out_active\":") && w.writeCStr(ioOutActive ? "true" : "false") &&
            w.writeCStr(",\"in2_name\":\"") && w.writeJsonEscaped(in2Name.c_str()) &&
            w.writeCStr("\",\"in3_name\":\"") && w.writeJsonEscaped(in3Name.c_str()) &&
            w.writeCStr("\",\"in2_symbol\":\"") && w.writeJsonEscaped(in2Symbol.c_str()) &&
            w.writeCStr("\",\"in3_symbol\":\"") && w.writeJsonEscaped(in3Symbol.c_str()) &&
            w.writeCStr("\",\"in2_contact_nc\":") && w.writeCStr(in2ContactNc ? "true" : "false") &&
            w.writeCStr(",\"in3_contact_nc\":") && w.writeCStr(in3ContactNc ? "true" : "false") &&
            w.writeCStr(",\"smtp_configured\":") && w.writeCStr(smtpConfigured ? "true" : "false") &&
            w.writeCStr(",\"ntfy_configured\":") && w.writeCStr(ntfyAlarmConfigured ? "true" : "false") &&
            w.writeCStr(",\"mail_pending\":") && w.writeULong(tel.mailPending) &&
            w.writeCStr(",\"mail_failed\":") && w.writeULong(tel.mailFailed) &&
            w.writeCStr(",\"mail_rejected\":") && w.writeULong(tel.mailRejected) &&
            w.writeCStr(",\"mail_error\":\"") && w.writeJsonEscaped(tel.mailError.c_str()) &&
            w.writeCStr("\",\"history_ntfy_enabled\":") && w.writeCStr(ntfyEnabled ? "true" : "false") &&
            w.writeCStr(",\"history_ntfy_pending\":") && w.writeULong(tel.ntfyPending) &&
            w.writeCStr(",\"history_ntfy_failed\":") && w.writeULong(tel.ntfyFailed) &&
            w.writeCStr(",\"history_ntfy_rejected\":") && w.writeULong(tel.ntfyRejected) &&
            w.writeCStr(",\"history_ntfy_error\":\"") && w.writeJsonEscaped(tel.ntfyError.c_str()) &&
            w.writeCStr("\",\"history_telegram_enabled\":") && w.writeCStr(tgEnabled ? "true" : "false") &&
            w.writeCStr(",\"history_telegram_pending\":") && w.writeULong(tel.tgPending) &&
            w.writeCStr(",\"history_telegram_failed\":") && w.writeULong(tel.tgFailed) &&
            w.writeCStr(",\"history_telegram_rejected\":") && w.writeULong(tel.tgRejected) &&
            w.writeCStr(",\"history_telegram_error\":\"") && w.writeJsonEscaped(tel.tgError.c_str()) &&
            w.writeCStr("\"") &&
            writeTempJsonFields(w, tempSnap, tempName, tempPin, tempLowEnabled, tempLowC,
                                tempHighEnabled, tempHighC, tempHystC, tempDelayS, true) &&
            w.writeCStr("}") && w.finish();
  return ok ? ESP_OK : ESP_FAIL;
}

esp_err_t handleHttpsTemperature(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  bool refresh = (strstr(req->uri, "refresh=1") != nullptr);
  Config snap = configSnapshot();
  TempSnapshot ts = (refresh && snap.temp_enabled) ? TempSensor::measureNow(snap) : TempSensor::snapshot();
  ts.enabled = snap.temp_enabled;
  httpd_resp_set_status(req, "200 OK");
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache, no-store, must-revalidate");
  WebHttp::ChunkWriter w(req);
  bool ok = w.writeCStr("{") &&
            writeTempJsonFields(w, ts, snap.temp_name, snap.temp_pin, snap.temp_low_enabled,
                                snap.temp_low_c, snap.temp_high_enabled, snap.temp_high_c,
                                snap.temp_hyst_c, snap.temp_delay_s, false) &&
            w.writeCStr("}") && w.finish();
  return ok ? ESP_OK : ESP_FAIL;
}

esp_err_t handleHttpsCameraSnapshot(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  if (!CameraManager::isReady()) {
    return WebHttp::sendText(req, "503 Service Unavailable", "text/plain", "Kamera nicht verfuegbar.");
  }
  CameraImage img;
  if (!CameraManager::captureJpeg(img) || !img.valid()) {
    return WebHttp::sendText(req, "500 Server Error", "text/plain", "Kamerabild konnte nicht aufgenommen werden.");
  }
  httpd_resp_set_status(req, "200 OK");
  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache, no-store, must-revalidate");
  if (httpd_resp_send(req, reinterpret_cast<const char *>(img.data), static_cast<ssize_t>(img.len)) != ESP_OK) {
    debugLog("KAMERA", "Bilduebertragung abgebrochen (%u Bytes).", static_cast<unsigned>(img.len));
    return ESP_FAIL;
  }
  return ESP_OK;
}

esp_err_t handleHttpsEvents(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  httpd_resp_set_status(req, "200 OK");
  httpd_resp_set_type(req, "application/json; charset=utf-8");
  httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache, no-store, must-revalidate");
  auto writeCallback = [](const char *data, size_t len, void *ctx) -> bool {
    httpd_req_t *r = static_cast<httpd_req_t *>(ctx);
    if (httpd_resp_send_chunk(r, data, static_cast<ssize_t>(len)) != ESP_OK) {
      debugLog("HTTPS", "Verlaufsantwort abgebrochen; freier Heap=%lu, groesster Block=%lu",
               static_cast<unsigned long>(ESP.getFreeHeap()),
               static_cast<unsigned long>(ESP.getMaxAllocHeap()));
      return false;
    }
    return true;
  };
  if (!EventLog::writeJson(writeCallback, req)) return ESP_FAIL;
  return httpd_resp_send_chunk(req, nullptr, 0);
}

esp_err_t handleHttpsScan(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  int n = WiFi.scanComplete();
  char queryBuf[64];
  char startVal[8];
  if (httpd_req_get_url_query_str(req, queryBuf, sizeof(queryBuf)) == ESP_OK &&
      httpd_query_key_value(queryBuf, "start", startVal, sizeof(startVal)) == ESP_OK &&
      strcmp(startVal, "1") == 0 && n >= 0) {
    WiFi.scanDelete();
    n = WIFI_SCAN_FAILED;
  }
  if (n == WIFI_SCAN_RUNNING) {
    return WebHttp::sendText(req, "202 Scanning", "application/json", "[]");
  }
  if (n == WIFI_SCAN_FAILED) {
    debugLog("WLAN", "Netzwerksuche gestartet.");
    if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED) {
      return WebHttp::sendText(req, "503 Service Unavailable", "application/json", "[]");
    }
    return WebHttp::sendText(req, "202 Scanning", "application/json", "[]");
  }
  debugLog("WLAN", "Netzwerksuche abgeschlossen; Netzwerke=%d", n);
  httpd_resp_set_status(req, "200 OK");
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache, no-store, must-revalidate");
  WebHttp::ChunkWriter w(req);
  bool ok = w.writeCStr("[");
  for (int i = 0; ok && i < n; ++i) {
    if (i > 0 && !w.writeCStr(",")) { ok = false; break; }
    String ssid = WiFi.SSID(i);
    ok = w.writeCStr("{\"ssid\":\"") && w.writeJsonEscaped(ssid.c_str()) &&
         w.writeCStr("\",\"rssi\":") && w.writeInt(WiFi.RSSI(i)) && w.writeCStr("}");
  }
  WiFi.scanDelete();
  if (!ok || !w.writeCStr("]") || !w.finish()) return ESP_FAIL;
  return ESP_OK;
}

esp_err_t handleHttpsSend(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    if (!WebHttp::discardRequestBody(req)) return ESP_FAIL;
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  uint8_t channels = MailQueue::ChannelAll;
  uint8_t imageMode = 0;
  String eventLabel = "Testnachricht";
  if (req->content_len > 0) {
    WebHttp::FormData form;
    if (!WebHttp::parseForm(req, form)) return ESP_FAIL;
    if (const char *ch = form.find("channel")) {
      if (strcmp(ch, "mail") == 0) {
        channels = MailQueue::ChannelMail;
        eventLabel = "Testnachricht (E-Mail)";
      } else if (strcmp(ch, "ntfy") == 0) {
        channels = MailQueue::ChannelNtfy;
        eventLabel = "Testnachricht (ntfy)";
      } else if (strcmp(ch, "telegram") == 0) {
        channels = MailQueue::ChannelTelegram;
        eventLabel = "Testnachricht (Telegram)";
      } else if (strcmp(ch, "all") != 0) {
        return WebHttp::sendText(req, "400 Bad Request", "text/plain", "Ungueltiger Testkanal.");
      }
    }
    if (const char *im = form.find("image_mode")) {
      if (strcmp(im, "1") == 0) imageMode = 1;
      else if (strcmp(im, "2") == 0) imageMode = 2;
      else if (strcmp(im, "0") != 0) {
        return WebHttp::sendText(req, "400 Bad Request", "text/plain", "Ungueltiger Bildmodus.");
      }
    }
  }
  int sockfd = httpd_req_to_sockfd(req);
  httpd_resp_set_hdr(req, "Connection", "close");
  WebUI::MailStartResult result = WebUI::startMailTask(eventLabel, true, channels, imageMode);
  esp_err_t err;
  if (result == WebUI::MailStartResult::Started) {
    err = WebHttp::sendText(req, "200 OK", "text/plain", "OK");
  } else if (result == WebUI::MailStartResult::Busy) {
    err = WebHttp::sendText(req, "409 Conflict", "text/plain", "Testnachricht laeuft bereits oder Warteschlange ist voll.");
  } else {
    err = WebHttp::sendText(req, "500 Server Error", "text/plain", "Warteschlange ist nicht verfuegbar.");
  }
  if (httpsServerHandle && sockfd >= 0) httpd_sess_trigger_close(httpsServerHandle, sockfd);
  return err;
}

esp_err_t handleHttpsMailStatus(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  bool pending = false;
  String status;
  WebWorkers::getTestMailStatus(pending, status);
  int sockfd = httpd_req_to_sockfd(req);
  if (pending) httpd_resp_set_hdr(req, "Connection", "close");
  esp_err_t err = WebHttp::sendText(req, "200 OK", "text/plain", status);
  if (pending && httpsServerHandle && sockfd >= 0) httpd_sess_trigger_close(httpsServerHandle, sockfd);
  return err;
}

esp_err_t handleHttpsRestart(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  sessions.clearAll();
  debugLog("WEB", "Neustart angefordert.");
  EventLog::add(EventLog::Info, "System", "Neustart ueber Weboberflaeche angefordert");
  char cookieBuf[96];
  snprintf(cookieBuf, sizeof(cookieBuf), "%s=0; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=0",
           WebHttp::kSessionCookieName);
  httpd_resp_set_hdr(req, "Connection", "close");
  httpd_resp_set_hdr(req, "Set-Cookie", cookieBuf);
  WebHttp::sendText(req, "200 OK", "text/html",
                    "<h1>System wird neu gestartet...</h1><meta http-equiv='refresh' content='10;url=/'>");
  delay(150);
  ESP.restart();
  return ESP_OK;
}

esp_err_t handleHttpsOutputReset(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    if (!WebHttp::discardRequestBody(req)) return ESP_FAIL;
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  if (!WebHttp::discardRequestBody(req)) return ESP_FAIL;
  Trigger::resetOutput();
  debugLog("WEB", "Manuelles Rücksetzen des Ausgangs angefordert.");
  return WebHttp::sendText(req, "200 OK", "text/plain", "Ausgang wird zurückgesetzt.");
}

esp_err_t handleHttpsOutputTest(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    if (!WebHttp::discardRequestBody(req)) return ESP_FAIL;
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  String mode = "pulse";
  if (req->content_len > 0) {
    WebHttp::FormData form;
    if (!WebHttp::parseForm(req, form)) return ESP_FAIL;
    if (const char *m = form.find("mode")) mode = m;
  }
  if (mode != "pulse" && mode != "toggle") {
    return WebHttp::sendText(req, "400 Bad Request", "text/plain", "Ungueltiger Testmodus.");
  }
  if (activeCfgPtr->output_pin < 0 || activeCfgPtr->output_pin == activeCfgPtr->status_led_pin) {
    return WebHttp::sendText(req, "400 Bad Request", "text/plain",
                             "Kein aktiver Ausgangs-GPIO konfiguriert (-1). Bitte gueltigen Pin speichern und neu starten.");
  }
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  bool pinPendingRestart = (cfgPtr->output_pin != activeCfgPtr->output_pin);
  xSemaphoreGive(stateMutex);
  if (pinPendingRestart) {
    return WebHttp::sendText(req, "409 Conflict", "text/plain",
                             "Ausgangs-Pin wurde geaendert. Bitte zuerst neu starten, damit der neue Pin aktiv wird.");
  }
  if (mode == "toggle") {
    Trigger::toggleOutput();
    debugLog("WEB", "Manuelles Umschalten des Ausgangs angefordert.");
    return WebHttp::sendText(req, "200 OK", "text/plain", "Ausgang wird umgeschaltet.");
  }
  Trigger::testOutput();
  debugLog("WEB", "Ausgangstest (5 s) angefordert.");
  return WebHttp::sendText(req, "200 OK", "text/plain", "Ausgangstest (5 s) gestartet.");
}

esp_err_t handleHttpsSetTime(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    if (!WebHttp::discardRequestBody(req)) return ESP_FAIL;
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  WebHttp::FormData form;
  if (!WebHttp::parseForm(req, form)) return ESP_FAIL;
  time_t targetEpoch = 0;
  bool valid = false;
  if (const char *ep = form.find("epoch")) {
    valid = TimeUtil::parseEpochSeconds(ep, targetEpoch);
  } else if (const char *dt = form.find("datetime")) {
    valid = TimeUtil::parseLocalDateTime(dt, targetEpoch);
  }
  form.heapBuf.reset();
  if (!valid) {
    return WebHttp::sendText(req, "400 Bad Request", "text/plain", "Ungueltiges Datum oder Uhrzeit (erwartet ab 2023).");
  }
  struct timeval tv = {};
  tv.tv_sec = targetEpoch;
  tv.tv_usec = 0;
  if (settimeofday(&tv, nullptr) != 0) {
    return WebHttp::sendText(req, "500 Server Error", "text/plain", "Systemzeit konnte nicht gesetzt werden.");
  }
  manualTimeSet.store(true);
  ntpTimeSynced.store(false);
  char formatted[24] = "";
  TimeUtil::formatLocalDateTime(targetEpoch, formatted, sizeof(formatted));
  debugLog("SYSTEM", "Uhrzeit manuell gesetzt: %s", formatted);
  EventLog::add(EventLog::Info, "System", "Uhrzeit manuell gesetzt: %s", formatted);
  String reply = "Uhrzeit gesetzt: ";
  reply += formatted;
  return WebHttp::sendText(req, "200 OK", "text/plain", reply);
}

esp_err_t handleHttpsSave(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    if (!WebHttp::discardRequestBody(req)) return ESP_FAIL;
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  WebHttp::FormData form;
  if (!WebHttp::parseForm(req, form)) return ESP_FAIL;
  Config candidate = configSnapshot();
  bool cameraConfigSubmitted = form.has("camera_config");

  auto assignIfPresent = [&](const char *key, String &target) {
    const char *v = form.find(key);
    if (v) target = v;
  };
  auto assignIfNonEmpty = [&](const char *key, String &target) {
    const char *v = form.find(key);
    if (v && v[0] != '\0') target = v;
  };
  auto assignBoolSelect = [&](const char *key, bool &target, bool &okFlag) {
    if (const char *v = form.find(key)) {
      if (strcmp(v, "0") != 0 && strcmp(v, "1") != 0) okFlag = false;
      else target = (v[0] == '1');
    }
  };

  assignIfPresent("hostname", candidate.hostname);
  assignIfPresent("gui_name", candidate.gui_name);
  assignIfPresent("wifi_ssid", candidate.wifi_ssid);
  assignIfNonEmpty("wifi_pass", candidate.wifi_pass);
  assignIfNonEmpty("ap_pass", candidate.ap_pass);
  assignIfPresent("smtp_host", candidate.smtp_host);
  assignIfPresent("smtp_email", candidate.smtp_email);
  assignIfNonEmpty("smtp_password", candidate.smtp_password);
  assignIfPresent("recipients", candidate.recipients);
  assignIfPresent("subject", candidate.subject);
  assignIfPresent("body", candidate.body);
  if (form.has("smtp_config")) candidate.mail_attach_image = form.has("mail_attach_image");
  assignIfPresent("ntfy_url", candidate.ntfy_url);
  assignIfPresent("history_ntfy_url", candidate.history_ntfy_url);
  if (form.has("ntfy_config") || form.has("push_config")) candidate.ntfy_attach_image = form.has("ntfy_attach_image");
  if (form.has("telegram_config")) {
    candidate.telegram_enabled = form.has("telegram_enabled");
    candidate.telegram_attach_image = form.has("telegram_attach_image");
    candidate.telegram_commands = form.has("telegram_commands");
    assignIfPresent("telegram_chat_id", candidate.telegram_chat_id);
    if (form.has("telegram_clear_token")) candidate.telegram_token = String();
    else assignIfNonEmpty("telegram_token", candidate.telegram_token);
  }
  assignIfPresent("web_user", candidate.web_user);
  const char *wp = form.find("web_pass");
  if (wp && wp[0] != '\0') {
    String password = wp;
    String passwordError;
    if (!ConfigManager::validateNewWebPassword(password, password, passwordError)) {
      debugLog("WEB", "Einstellungen abgelehnt: %s", passwordError.c_str());
      return WebHttp::sendText(req, "400 Bad Request", "text/plain", passwordError);
    }
    candidate.web_pass = password;
  }

  bool numbersValid = true;
  if (const char *v = form.find("smtp_port")) numbersValid = WebHttp::parseInteger(v, candidate.smtp_port);
  if (numbersValid) {
    if (const char *v = form.find("trigger_set_pin")) numbersValid = WebHttp::parseInteger(v, candidate.trigger_set_pin);
  }
  if (numbersValid) {
    if (const char *v = form.find("trigger_reset_pin")) numbersValid = WebHttp::parseInteger(v, candidate.trigger_reset_pin);
  }
  if (numbersValid) {
    if (const char *v = form.find("trigger_in3_pin")) numbersValid = WebHttp::parseInteger(v, candidate.trigger_in3_pin);
  }
  if (numbersValid) {
    if (const char *v = form.find("output_pin")) numbersValid = WebHttp::parseInteger(v, candidate.output_pin);
  }
  assignBoolSelect("trigger_set_active_high", candidate.trigger_set_active_high, numbersValid);
  assignBoolSelect("trigger_reset_active_high", candidate.trigger_reset_active_high, numbersValid);
  assignBoolSelect("trigger_in3_active_high", candidate.trigger_in3_active_high, numbersValid);
  assignBoolSelect("trigger_set_contact_nc", candidate.trigger_set_contact_nc, numbersValid);
  assignBoolSelect("trigger_in3_contact_nc", candidate.trigger_in3_contact_nc, numbersValid);
  assignIfPresent("trigger_in2_name", candidate.trigger_in2_name);
  assignIfPresent("trigger_in3_name", candidate.trigger_in3_name);
  assignIfPresent("trigger_in2_symbol", candidate.trigger_in2_symbol);
  assignIfPresent("trigger_in3_symbol", candidate.trigger_in3_symbol);
  if (form.has("output_pin")) {
    candidate.reset_on_mail = form.has("reset_on_mail");
    candidate.output_blink = form.has("output_blink");
  }
  if (form.has("wifi_config")) {
    candidate.ap_disable_on_wifi = form.has("ap_disable_on_wifi");
    candidate.wifi_power_save = form.has("wifi_power_save");
  }
  if (form.has("time_config")) {
    candidate.ntp_enabled = form.has("ntp_enabled");
    assignIfPresent("ntp_server", candidate.ntp_server);
    assignIfPresent("timezone", candidate.timezone);
  }
  if (form.has("camera_config")) {
    candidate.camera_vflip = form.has("camera_vflip");
    candidate.camera_hmirror = form.has("camera_hmirror");
    candidate.face_detect_enabled = form.has("face_detect_enabled");
    candidate.face_detect_confirm2 = form.has("face_detect_confirm2");
    int ch = 0;
    if (form.has("face_ch_mail")) ch |= MailQueue::ChannelMail;
    if (form.has("face_ch_ntfy")) ch |= MailQueue::ChannelNtfy;
    if (form.has("face_ch_telegram")) ch |= MailQueue::ChannelTelegram;
    candidate.face_detect_channels = ch;
  }
  if (numbersValid) {
    if (const char *v = form.find("camera_rotation")) numbersValid = WebHttp::parseInteger(v, candidate.camera_rotation);
  }
  if (numbersValid) {
    if (const char *v = form.find("face_detect_cooldown_s")) numbersValid = WebHttp::parseInteger(v, candidate.face_detect_cooldown_s);
  }
  auto parseFloatStrict = [](const char *val, float &out) -> bool {
    if (!val || val[0] == '\0' || strlen(val) >= 24) return false;
    char buf[24];
    size_t i = 0;
    for (; val[i] != '\0'; ++i) {
      buf[i] = (val[i] == ',') ? '.' : val[i];
    }
    buf[i] = '\0';
    char *endp = nullptr;
    float parsed = strtof(buf, &endp);
    if (endp == buf || *endp != '\0' || !isfinite(parsed)) return false;
    out = parsed;
    return true;
  };
  if (form.has("temp_config")) {
    candidate.temp_enabled = form.has("temp_enabled");
    candidate.temp_low_enabled = form.has("temp_low_enabled");
    candidate.temp_high_enabled = form.has("temp_high_enabled");
    assignIfPresent("temp_name", candidate.temp_name);
    if (numbersValid) {
      if (const char *v = form.find("temp_pin")) numbersValid = WebHttp::parseInteger(v, candidate.temp_pin);
    }
    if (numbersValid) {
      if (const char *v = form.find("temp_low_c")) numbersValid = parseFloatStrict(v, candidate.temp_low_c);
    }
    if (numbersValid) {
      if (const char *v = form.find("temp_high_c")) numbersValid = parseFloatStrict(v, candidate.temp_high_c);
    }
    if (numbersValid) {
      if (const char *v = form.find("temp_hyst_c")) numbersValid = parseFloatStrict(v, candidate.temp_hyst_c);
    }
    if (numbersValid) {
      if (const char *v = form.find("temp_delay_s")) numbersValid = WebHttp::parseInteger(v, candidate.temp_delay_s);
    }
  }
  form.heapBuf.reset();

  if (!numbersValid) {
    debugLog("WEB", "Einstellungen abgelehnt: ungueltige numerische oder I/O-Eingabe.");
    return WebHttp::sendText(req, "400 Bad Request", "text/plain", "Ungueltige numerische oder I/O-Eingabe.");
  }

  String error;
  if (!ConfigManager::validate(candidate, error)) {
    debugLog("WEB", "Einstellungen abgelehnt: %s", error.c_str());
    return WebHttp::sendText(req, "400 Bad Request", "text/plain", error);
  }
  if (!ConfigManager::save(candidate)) {
    debugLog("WEB", "FEHLER: Einstellungen konnten nicht gespeichert werden.");
    EventLog::add(EventLog::Error, "Web", "Einstellungen konnten nicht gespeichert werden");
    return WebHttp::sendText(req, "500 Server Error", "text/plain", "Speichern fehlgeschlagen.");
  }

  xSemaphoreTake(stateMutex, portMAX_DELAY);
  bool wifiChanged = candidate.hostname != cfgPtr->hostname ||
      candidate.wifi_ssid != cfgPtr->wifi_ssid || candidate.wifi_pass != cfgPtr->wifi_pass;
  bool historyDestinationChanged = candidate.history_ntfy_url != cfgPtr->history_ntfy_url;
  bool telegramDestinationChanged = candidate.telegram_enabled != cfgPtr->telegram_enabled ||
      candidate.telegram_token != cfgPtr->telegram_token || candidate.telegram_chat_id != cfgPtr->telegram_chat_id;
  bool faceDetectChanged = candidate.face_detect_enabled != cfgPtr->face_detect_enabled ||
      candidate.face_detect_cooldown_s != cfgPtr->face_detect_cooldown_s ||
      candidate.face_detect_confirm2 != cfgPtr->face_detect_confirm2 ||
      candidate.face_detect_channels != cfgPtr->face_detect_channels;
  bool faceDetectActivated = candidate.face_detect_enabled && !cfgPtr->face_detect_enabled;
  bool cameraOrientChanged = candidate.camera_vflip != cfgPtr->camera_vflip ||
      candidate.camera_hmirror != cfgPtr->camera_hmirror ||
      candidate.camera_rotation != cfgPtr->camera_rotation;
  bool timeConfigChanged = candidate.ntp_enabled != cfgPtr->ntp_enabled ||
      candidate.ntp_server != cfgPtr->ntp_server ||
      candidate.timezone != cfgPtr->timezone;
  bool tempConfigChanged = candidate.temp_enabled != cfgPtr->temp_enabled ||
      candidate.temp_pin != cfgPtr->temp_pin ||
      candidate.temp_name != cfgPtr->temp_name ||
      candidate.temp_low_enabled != cfgPtr->temp_low_enabled ||
      candidate.temp_low_c != cfgPtr->temp_low_c ||
      candidate.temp_high_enabled != cfgPtr->temp_high_enabled ||
      candidate.temp_high_c != cfgPtr->temp_high_c ||
      candidate.temp_hyst_c != cfgPtr->temp_hyst_c ||
      candidate.temp_delay_s != cfgPtr->temp_delay_s;
  *cfgPtr = std::move(candidate);
  Trigger::setInputNames(cfgPtr->trigger_in2_name, cfgPtr->trigger_in3_name);
  apDisableOnWifi.store(cfgPtr->ap_disable_on_wifi);
  wifiPowerSaveEnabled.store(cfgPtr->wifi_power_save);
  if (tempConfigChanged) {
    tempReconfigPending.store(true);
  }
  if (timeConfigChanged) {
    setenv("TZ", cfgPtr->timezone.c_str(), 1);
    tzset();
    timeReconfigPending.store(true);
    EventLog::add(EventLog::Info, "System", "Zeiteinstellungen aktualisiert (NTP=%s)",
                  cfgPtr->ntp_enabled ? "an" : "aus");
  }
  bool newVflip = cfgPtr->camera_vflip;
  bool newHmirror = cfgPtr->camera_hmirror;
  int newRotation = cfgPtr->camera_rotation;
  if (faceDetectActivated) WebWorkers::clearFaceTriggerHistory();
  if (faceDetectChanged) {
    EventLog::add(EventLog::Info, "Kamera",
                  cfgPtr->face_detect_enabled ? "Personenerkennung aktiviert (Abklingzeit %d s)" : "Personenerkennung deaktiviert",
                  cfgPtr->face_detect_cooldown_s);
    WebWorkers::notifyFaceTask();
  }
  if (historyDestinationChanged) {
    WebWorkers::onHistoryChannelChanged(EventLog::Ntfy, cfgPtr->history_ntfy_url.length() > 0);
  }
  if (telegramDestinationChanged) {
    WebWorkers::onHistoryChannelChanged(EventLog::Telegram, cfgPtr->telegram_enabled);
    WebWorkers::resetTelegramOffset();
    WebWorkers::notifyMailTask();
  } else if (cfgPtr->telegram_enabled && cfgPtr->telegram_commands) {
    WebWorkers::notifyMailTask();
  }
  bool ioRestartRequired = ioChanged(*cfgPtr, *activeCfgPtr);
  bool apRestartRequired = cfgPtr->ap_pass != activeCfgPtr->ap_pass;
  debugLog("WEB", "Einstellungen gespeichert; WLAN-Neuverbindung=%s, I/O-Neustart=%s, AP-Neustart=%s",
           wifiChanged ? "ja" : "nein", ioRestartRequired ? "ja" : "nein",
           apRestartRequired ? "ja" : "nein");
  EventLog::add(EventLog::Success, "Web", "Einstellungen gespeichert");
  if (wifiChanged) {
    wifiReconfigAtMs = static_cast<uint32_t>(millis());
    wifiReconfigPending.store(true);
  }
  xSemaphoreGive(stateMutex);

  bool cameraApplyFailed = false;
  if ((cameraOrientChanged || cameraConfigSubmitted) && CameraManager::isSupported()) {
    cameraApplyFailed = !CameraManager::applyOrientation(newVflip, newHmirror, newRotation);
    if (cameraApplyFailed) {
      EventLog::add(EventLog::Error, "Kamera", "Ausrichtung gespeichert, aber nicht angewendet; erneut speichern oder neu starten");
    }
  }

  String result = "OK";
  if (ioRestartRequired && apRestartRequired)
    result = "Gespeichert. I/O- und AP-Passwort-Aenderungen werden nach einem Neustart wirksam.";
  else if (ioRestartRequired)
    result = "Gespeichert. I/O-Aenderungen werden nach einem Neustart wirksam.";
  else if (apRestartRequired)
    result = "Gespeichert. Das AP-Passwort wird nach einem Neustart wirksam; WLAN danach neu verbinden.";
  if (cameraApplyFailed) {
    result = "Gespeichert, aber die Kameraausrichtung konnte nicht angewendet werden. Bitte erneut speichern oder das Geraet neu starten.";
    if (ioRestartRequired || apRestartRequired)
      result += " I/O- oder AP-Aenderungen erfordern ebenfalls einen Neustart.";
  }
  return WebHttp::sendText(req, "200 OK", "text/plain", result);
}

esp_err_t handleHttpsOta(httpd_req_t *req) {
  if (!isHttpsFullyAuthenticated(req)) {
    return WebHttp::sendText(req, "401 Unauthorized", "text/plain", "Unauthorized");
  }
  if (!WebWorkers::tryBeginOta()) {
    return WebHttp::sendText(req, "409 Conflict", "text/plain", "OTA-Update laeuft bereits.");
  }
  size_t totalLen = req->content_len;
  if (totalLen == 0 || totalLen > 6500000) {
    WebWorkers::setOtaInProgress(false);
    return WebHttp::sendText(req, "400 Bad Request", "text/plain", "Ungueltige Dateigroesse.");
  }
  for (int wait = 0; wait < 20 && WebWorkers::isSendingMail(); ++wait) {
    vTaskDelay(pdMS_TO_TICKS(100));
  }
  if (WebWorkers::isSendingMail()) {
    WebWorkers::setOtaInProgress(false);
    return WebHttp::sendText(req, "409 Conflict", "text/plain", "Nachrichtenversand aktiv; bitte kurz warten.");
  }

  uint8_t buf[1024];
  size_t remaining = totalLen;
  bool begun = false;
  uint32_t lastYieldBytes = 0;
  int timeoutRetries = 0;

  while (remaining > 0) {
    size_t toRead = remaining < sizeof(buf) ? remaining : sizeof(buf);
    int r = httpd_req_recv(req, reinterpret_cast<char *>(buf), toRead);
    if (r == HTTPD_SOCK_ERR_TIMEOUT) {
      if (++timeoutRetries > 10) {
        if (begun) Update.abort();
        WebWorkers::setOtaInProgress(false);
        return WebHttp::sendText(req, "408 Request Timeout", "text/plain", "Zeitueberschreitung beim Empfang.");
      }
      continue;
    }
    if (r <= 0) {
      if (begun) Update.abort();
      WebWorkers::setOtaInProgress(false);
      return ESP_FAIL;
    }
    timeoutRetries = 0;

    if (!begun) {
      if (buf[0] != 0xE9) {
        WebWorkers::setOtaInProgress(false);
        return WebHttp::sendText(req, "400 Bad Request", "text/plain", "Keine gueltige ESP32 firmware.bin (Magic 0xE9 fehlt).");
      }
      if (!Update.begin(totalLen, U_FLASH)) {
        WebWorkers::setOtaInProgress(false);
        return WebHttp::sendText(req, "500 Server Error", "text/plain", "Flash-Update konnte nicht gestartet werden.");
      }
      begun = true;
    }
    if (Update.write(buf, static_cast<size_t>(r)) != static_cast<size_t>(r)) {
      Update.abort();
      WebWorkers::setOtaInProgress(false);
      return WebHttp::sendText(req, "500 Server Error", "text/plain", "Fehler beim Schreiben in den Flash.");
    }
    remaining -= static_cast<size_t>(r);
    lastYieldBytes += static_cast<uint32_t>(r);
    if (lastYieldBytes >= 16384) {
      lastYieldBytes = 0;
      vTaskDelay(1);
    }
  }

  if (!begun || !Update.end(true)) {
    if (begun) Update.abort();
    WebWorkers::setOtaInProgress(false);
    return WebHttp::sendText(req, "500 Server Error", "text/plain", "Firmware-Verifizierung fehlgeschlagen.");
  }

  debugLog("OTA", "Firmware erfolgreich ueber HTTPS geflasht (%u Bytes); Neustart.",
           static_cast<unsigned>(totalLen));
  EventLog::add(EventLog::Success, "System", "OTA-Firmware geflasht (%u Bytes)",
                static_cast<unsigned>(totalLen));
  sessions.clearAll();
  httpd_resp_set_hdr(req, "Connection", "close");
  WebHttp::sendText(req, "200 OK", "text/plain", "OK");
  delay(250);
  ESP.restart();
  return ESP_OK;
}

esp_err_t handleHttps404(httpd_req_t *req, httpd_err_code_t err) {
  (void)err;
  if (!WebHttp::discardRequestBody(req)) return ESP_FAIL;
  return WebHttp::sendText(req, "404 Not Found", "text/plain", "Not Found");
}

esp_err_t handleHttpMethodNotAllowed(httpd_req_t *req, httpd_err_code_t err) {
  (void)err;
  if (!WebHttp::discardRequestBody(req)) return ESP_FAIL;
  return WebHttp::sendText(req, "405 Method Not Allowed", "text/plain", "Bitte HTTPS verwenden.");
}

esp_err_t handleHttpRedirect(httpd_req_t *req) {
  if (req->method != HTTP_GET && req->method != HTTP_HEAD) {
    if (!WebHttp::discardRequestBody(req)) return ESP_FAIL;
    return WebHttp::sendText(req, "405 Method Not Allowed", "text/plain", "Bitte HTTPS verwenden.");
  }

  char host[96];
  if (!WebHttp::getHeaderBuf(req, "Host", host, sizeof(host))) {
    return WebHttp::sendText(req, "400 Bad Request", "text/plain", "Unbekannter Hostname.");
  }
  char *colon = strchr(host, ':');
  if (colon) *colon = '\0';
  for (char *p = host; *p != '\0'; ++p) {
    if (*p >= 'A' && *p <= 'Z') *p = static_cast<char>(*p - 'A' + 'a');
  }

  char expectedHostname[48];
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  snprintf(expectedHostname, sizeof(expectedHostname), "%s.local", cfgPtr->hostname.c_str());
  xSemaphoreGive(stateMutex);
  for (char *p = expectedHostname; *p != '\0'; ++p) {
    if (*p >= 'A' && *p <= 'Z') *p = static_cast<char>(*p - 'A' + 'a');
  }

  IPAddress apIp = WiFi.softAPIP();
  IPAddress staIp = WiFi.localIP();
  char apAddr[16], staAddr[16];
  snprintf(apAddr, sizeof(apAddr), "%u.%u.%u.%u", apIp[0], apIp[1], apIp[2], apIp[3]);
  snprintf(staAddr, sizeof(staAddr), "%u.%u.%u.%u", staIp[0], staIp[1], staIp[2], staIp[3]);
  if (strcmp(host, expectedHostname) != 0 && strcmp(host, apAddr) != 0 && strcmp(host, staAddr) != 0) {
    return WebHttp::sendText(req, "400 Bad Request", "text/plain", "Unbekannter Hostname.");
  }

  const char *uri = (req->uri[0] == '/') ? req->uri : "/";
  char location[624];
  int locLen = snprintf(location, sizeof(location), "https://%s%s", host, uri);
  if (locLen <= 0 || locLen >= static_cast<int>(sizeof(location))) {
    return WebHttp::sendText(req, "400 Bad Request", "text/plain", "URL zu lang.");
  }
  httpd_resp_set_status(req, "302 Found");
  httpd_resp_set_hdr(req, "Location", location);
  httpd_resp_set_type(req, "text/plain");
  if (req->method == HTTP_GET) {
    return httpd_resp_send(req, "Redirecting to HTTPS\n", HTTPD_RESP_USE_STRLEN);
  }
  return httpd_resp_send(req, "", 0);
}

void cleanupServerInit() {
  if (httpsServerHandle) {
    httpd_ssl_stop(httpsServerHandle);
    httpsServerHandle = nullptr;
  }
  if (httpServerHandle) {
    httpd_stop(httpServerHandle);
    httpServerHandle = nullptr;
  }
  certBundle.reset();
}

}  // namespace

bool WebUI::isMailSending() {
  return WebWorkers::isSendingMail();
}

bool WebUI::shouldDisableApOnWifi() {
  return apDisableOnWifi.load();
}

bool WebUI::isWifiPowerSaveEnabled() {
  return wifiPowerSaveEnabled.load();
}

void WebUI::setWifiTxPowerLabel(const char *label) {
  wifiTxPowerLabel.store(label ? label : "");
}

void WebUI::setNtpSynced(bool synced) {
  if (synced) manualTimeSet.store(false);
  ntpTimeSynced.store(synced);
}

bool WebUI::consumeTimeConfig(bool &ntpEnabled, String &ntpServer, String &timezone) {
  if (!stateMutex || !timeReconfigPending.exchange(false)) return false;
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  ntpEnabled = cfgPtr->ntp_enabled;
  ntpServer = cfgPtr->ntp_server;
  timezone = cfgPtr->timezone;
  xSemaphoreGive(stateMutex);
  return true;
}

bool WebUI::consumeTempConfig(Config &dst) {
  if (!stateMutex || !tempReconfigPending.exchange(false)) return false;
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  dst.temp_enabled = cfgPtr->temp_enabled;
  dst.temp_pin = cfgPtr->temp_pin;
  dst.temp_name = cfgPtr->temp_name;
  dst.temp_low_enabled = cfgPtr->temp_low_enabled;
  dst.temp_low_c = cfgPtr->temp_low_c;
  dst.temp_high_enabled = cfgPtr->temp_high_enabled;
  dst.temp_high_c = cfgPtr->temp_high_c;
  dst.temp_hyst_c = cfgPtr->temp_hyst_c;
  dst.temp_delay_s = cfgPtr->temp_delay_s;
  xSemaphoreGive(stateMutex);
  return true;
}

WebUI::MailStartResult WebUI::startMailTask(const String &eventType, bool testMail,
                                          uint8_t channels, uint8_t imageMode) {
  return WebWorkers::enqueueMail(eventType, testMail, channels, imageMode);
}

bool WebUI::begin(Config &cfg, const Config &activeCfg) {
  cfgPtr = &cfg;
  activeCfgPtr = &activeCfg;
  apDisableOnWifi.store(cfg.ap_disable_on_wifi);
  wifiPowerSaveEnabled.store(cfg.wifi_power_save);
  stateMutex = xSemaphoreCreateMutex();
  if (!stateMutex) {
    Serial.println("Fehler: Mutex konnte nicht erstellt werden.");
    return false;
  }
  sessions.init(stateMutex);
  if (!WebWorkers::init(cfg, stateMutex, &httpsServerHandle)) {
    vSemaphoreDelete(stateMutex);
    stateMutex = nullptr;
    return false;
  }

  if (!MDNS.begin(cfg.hostname.c_str())) {
    Serial.println("Fehler: MDNS konnte nicht gestartet werden");
  } else {
    Serial.print("MDNS gestartet: ");
    Serial.println(cfg.hostname);
    MDNS.addService("https", "tcp", 443);
  }

  if (!certBundle.ensureLoadedOrCreate(cfg.hostname)) {
    cleanupServerInit();
    return false;
  }

  httpd_ssl_config_t sslConf = HTTPD_SSL_CONFIG_DEFAULT();
  sslConf.httpd.task_priority = 4;
  sslConf.httpd.stack_size = 7168;
  sslConf.httpd.ctrl_port = 32768;
  sslConf.httpd.max_open_sockets = 1;
  sslConf.httpd.max_uri_handlers = 20;
  sslConf.httpd.lru_purge_enable = true;
  sslConf.httpd.recv_wait_timeout = 3;
  sslConf.httpd.send_wait_timeout = 3;
  sslConf.cacert_pem = certBundle.certPem;
  sslConf.cacert_len = certBundle.certLen;
  sslConf.prvtkey_pem = certBundle.keyPem;
  sslConf.prvtkey_len = certBundle.keyLen;
  sslConf.port_secure = 443;
  sslConf.session_tickets = false;

  if (httpd_ssl_start(&httpsServerHandle, &sslConf) != ESP_OK) {
    Serial.println("HTTPS-Server konnte nicht gestartet werden.");
    cleanupServerInit();
    return false;
  }

  static const httpd_uri_t routes[] = {
      {"/", HTTP_GET, handleHttpsRoot, nullptr},
      {"/login", HTTP_POST, handleHttpsLogin, nullptr},
      {"/change-password", HTTP_POST, handleHttpsChangePassword, nullptr},
      {"/logout", HTTP_GET, handleHttpsLogout, nullptr},
      {"/status", HTTP_GET, handleHttpsStatus, nullptr},
      {"/events", HTTP_GET, handleHttpsEvents, nullptr},
      {"/scan", HTTP_GET, handleHttpsScan, nullptr},
      {"/save", HTTP_POST, handleHttpsSave, nullptr},
      {"/send", HTTP_POST, handleHttpsSend, nullptr},
      {"/mail_status", HTTP_GET, handleHttpsMailStatus, nullptr},
      {"/restart", HTTP_GET, handleHttpsRestart, nullptr},
      {"/output-reset", HTTP_POST, handleHttpsOutputReset, nullptr},
      {"/output-test", HTTP_POST, handleHttpsOutputTest, nullptr},
      {"/set-time", HTTP_POST, handleHttpsSetTime, nullptr},
      {"/camera/snapshot", HTTP_GET, handleHttpsCameraSnapshot, nullptr},
      {"/temperature", HTTP_GET, handleHttpsTemperature, nullptr},
      {"/ota", HTTP_POST, handleHttpsOta, nullptr},
  };
  for (const auto &route : routes) {
    httpd_register_uri_handler(httpsServerHandle, &route);
  }
  httpd_register_err_handler(httpsServerHandle, HTTPD_404_NOT_FOUND, handleHttps404);

  httpd_config_t httpConf = HTTPD_DEFAULT_CONFIG();
  httpConf.task_priority = 2;
  httpConf.stack_size = 3072;
  httpConf.server_port = 80;
  httpConf.ctrl_port = 32769;
  httpConf.max_open_sockets = 2;
  httpConf.max_uri_handlers = 3;
  httpConf.lru_purge_enable = true;
  httpConf.recv_wait_timeout = 3;
  httpConf.send_wait_timeout = 3;
  httpConf.uri_match_fn = httpd_uri_match_wildcard;

  if (httpd_start(&httpServerHandle, &httpConf) != ESP_OK) {
    Serial.println("HTTP-Redirect-Server konnte nicht gestartet werden.");
    cleanupServerInit();
    return false;
  }
  static const httpd_uri_t httpRedirectGet = {"/*", HTTP_GET, handleHttpRedirect, nullptr};
  static const httpd_uri_t httpRedirectHead = {"/*", HTTP_HEAD, handleHttpRedirect, nullptr};
  httpd_register_uri_handler(httpServerHandle, &httpRedirectGet);
  httpd_register_uri_handler(httpServerHandle, &httpRedirectHead);
  httpd_register_err_handler(httpServerHandle, HTTPD_405_METHOD_NOT_ALLOWED, handleHttpMethodNotAllowed);

  Serial.println("HTTPS-Server gestartet: https://<Adresse>/");
  return true;
}

void WebUI::loop() {
  if (stateMutex && wifiReconfigPending.load()) {
    uint32_t now = static_cast<uint32_t>(millis());
    String hostname, ssid, pass;
    bool run = false;
    xSemaphoreTake(stateMutex, portMAX_DELAY);
    if (wifiReconfigPending.load() && static_cast<uint32_t>(now - wifiReconfigAtMs) >= 1000) {
      wifiReconfigPending.store(false);
      hostname = cfgPtr->hostname;
      ssid = cfgPtr->wifi_ssid;
      pass = cfgPtr->wifi_pass;
      run = true;
    }
    xSemaphoreGive(stateMutex);
    if (run) {
      WiFi.setHostname(hostname.c_str());
      MDNS.end();
      if (MDNS.begin(hostname.c_str())) {
        MDNS.addService("https", "tcp", 443);
      }
      if (ssid.length() > 0) {
        debugLog("WLAN", "Gespeicherte WLAN-Konfiguration wird angewendet; Verbindung wird neu aufgebaut.");
        WiFi.setAutoReconnect(true);
        WiFi.begin(ssid.c_str(), pass.c_str());
      } else {
        debugLog("WLAN", "Station-Modus wird getrennt: keine SSID konfiguriert.");
        WiFi.setAutoReconnect(false);
        WiFi.disconnect();
      }
    }
  }
}

void WebUI::retryWifiIfDisconnected() {
  if (!stateMutex || WiFi.status() == WL_CONNECTED || WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
  String ssid, pass;
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  ssid = cfgPtr->wifi_ssid;
  pass = cfgPtr->wifi_pass;
  xSemaphoreGive(stateMutex);
  if (ssid.length() > 0) {
    debugLog("WLAN", "Erneuter Verbindungsversuch zum Netzwerk %s...", ssid.c_str());
    WiFi.begin(ssid.c_str(), pass.c_str());
  }
}
