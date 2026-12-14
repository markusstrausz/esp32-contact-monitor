#include "ConfigManager.h"
#include "Trigger.h"
#include "WebUI.h"
#include "MailQueue.h"
#include "EventLog.h"
#include "EventRing.h"
#include "TelegramResponse.h"
#include "TelegramCommand.h"
#include "WifiPower.h"
#include "TimeUtil.h"
#include "TempMonitor.h"

#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <vector>

static int levels[22];
static int modes[22];
static unsigned long now;
static int mails;
static std::string lastMailEventType;
static std::string serialLog;
MockSerial Serial;

int MockSerial::printf(const char *format, ...) {
  char buffer[512];
  va_list args;
  va_start(args, format);
  int result = vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  serialLog += buffer;
  return result;
}

unsigned long millis() { return now; }
int digitalRead(int pin) { assert(pin >= 0 && pin < 22); return levels[pin]; }
void digitalWrite(int pin, int value) { assert(pin >= 0 && pin < 22); levels[pin] = value; }
void pinMode(int pin, int mode) { assert(pin >= 0 && pin < 22); modes[pin] = mode; }

WebUI::MailStartResult WebUI::startMailTask(const String& eventType, bool, uint8_t, uint8_t) {
  ++mails;
  lastMailEventType = eventType;
  return MailStartResult::Started;
}

static std::vector<std::string> recordedEvents;

void EventLog::add(Level, const char *category, const char *format, ...) {
  char buffer[256];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  recordedEvents.push_back(std::string(category) + ": " + buffer);
}

static Config defaults() {
  Config cfg{};
  cfg.hostname = "esp32-contact-monitor";
  cfg.gui_name = "Kontakt\xc3\xbc""berwachung";
  cfg.wifi_pass = "12345678";
  cfg.wifi_power_save = true;
  cfg.smtp_port = 587;
  cfg.web_user = "admin";
  cfg.web_pass = "password";
  cfg.trigger_reset_pin = 1;
  cfg.trigger_set_pin = 2;
  cfg.trigger_in3_pin = 3;
  cfg.trigger_in2_name = "T\xc3\xbcre";
  cfg.trigger_in3_name = "Fenster";
  cfg.trigger_in2_symbol = "door";
  cfg.trigger_in3_symbol = "window";
  cfg.output_pin = -1;
  cfg.status_led_pin = 8;
  cfg.telegram_commands = true;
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
  cfg.temp_pin = 4;
  cfg.temp_name = "Temperatur";
  cfg.temp_low_enabled = true;
  cfg.temp_low_c = 3.0f;
  cfg.temp_high_enabled = true;
  cfg.temp_high_c = 8.0f;
  cfg.temp_hyst_c = 1.5f;
  cfg.temp_delay_s = 300;
  return cfg;
}

static bool valid(const Config &cfg) {
  String error;
  bool result = ConfigManager::validate(cfg, error);
  assert(result == error.empty());
  return result;
}

static void testValidation() {
  Config cfg = defaults();
  assert(valid(cfg));
  for (int pin : {0, 4, 5, 6, 7, 10}) {
    cfg.output_pin = pin;
    assert(valid(cfg));
  }
  for (int pin : {-2, 1, 2, 3, 8, 9, 11, 12, 18, 19, 21, 100}) {
    cfg.output_pin = pin;
    assert(!valid(cfg));
  }
  cfg = defaults();
  cfg.trigger_reset_pin = cfg.trigger_set_pin;
  assert(!valid(cfg));
  cfg = defaults();
  cfg.trigger_in3_pin = cfg.trigger_set_pin;
  assert(!valid(cfg));
  cfg = defaults();
  cfg.trigger_in2_name = "";
  assert(!valid(cfg));
  cfg.trigger_in2_name = std::string(41, 'a');
  assert(!valid(cfg));
  cfg.trigger_in2_name = "Bad\nIn2";
  assert(!valid(cfg));
  cfg = defaults();
  cfg.trigger_in3_name = "";
  assert(!valid(cfg));
  cfg = defaults();
  cfg.trigger_set_pin = -1;
  cfg.trigger_reset_pin = -1;
  cfg.trigger_in3_pin = -1;
  assert(valid(cfg));
  cfg.status_led_pin = -1;
  assert(!valid(cfg));
  cfg = defaults();
  cfg.face_detect_cooldown_s = 4;
  assert(!valid(cfg));
  cfg.face_detect_cooldown_s = 3601;
  assert(!valid(cfg));
  cfg.face_detect_cooldown_s = 5;
  assert(valid(cfg));
  cfg.face_detect_cooldown_s = 3600;
  assert(valid(cfg));
  cfg.face_detect_channels = 0;
  assert(!valid(cfg));
  cfg.face_detect_channels = 8;
  assert(!valid(cfg));
  cfg.face_detect_channels = 6;
  assert(valid(cfg));
  cfg = defaults();
  cfg.hostname = "-bad";
  assert(!valid(cfg));
  cfg.hostname = "bad host";
  assert(!valid(cfg));
  cfg.hostname = std::string(33, 'a');
  assert(!valid(cfg));
  cfg.hostname = std::string(32, 'a');
  assert(valid(cfg));
  cfg.gui_name = "";
  assert(!valid(cfg));
  cfg.gui_name = std::string(65, 'a');
  assert(!valid(cfg));
  cfg.gui_name = "Bad\nName";
  assert(!valid(cfg));
  cfg.gui_name = "Bad\rName";
  assert(!valid(cfg));
  cfg.gui_name = "T\xc3\xbcr & Fenster (B\xc3\xbcro)";
  assert(valid(cfg));
  cfg.gui_name = "Kontakt\xc3\xbc""berwachung";
  assert(valid(cfg));
  cfg.wifi_pass = std::string(7, 'a');
  assert(!valid(cfg));
  cfg.wifi_pass = "";
  assert(valid(cfg));
  cfg.ap_pass = ConfigManager::defaultApPassword();
  assert(valid(cfg));
  cfg.ap_pass = std::string(7, 'a');
  assert(!valid(cfg));
  cfg.ap_pass = std::string(8, 'a');
  assert(valid(cfg));
  cfg.ap_pass = std::string(63, 'a');
  assert(valid(cfg));
  cfg.ap_pass = std::string(64, 'a');
  assert(!valid(cfg));
  cfg.ap_pass = ConfigManager::defaultApPassword();
  cfg.wifi_ssid = std::string(33, 'a');
  assert(!valid(cfg));
  cfg = defaults();
  for (const char *url : {"", "https://ntfy.sh/Thema", "http://192.168.1.5:8080/alarm"}) {
    cfg.ntfy_url = url;
    assert(valid(cfg));
  }
  for (const char *url : {"ntfy.sh/Thema", "https://", "ftp://x/y", "https://a b", "https://a/\"b"}) {
    cfg.ntfy_url = url;
    assert(!valid(cfg));
  }
  cfg.ntfy_url = "https://" + std::string(250, 'a');
  assert(!valid(cfg));
  cfg.ntfy_url = "";
  cfg.history_ntfy_url = "https://ntfy.sh/Verlauf";
  assert(valid(cfg));
  cfg.history_ntfy_url = "https://invalid url";
  assert(!valid(cfg));
  cfg.history_ntfy_url = "https://" + std::string(250, 'a');
  assert(!valid(cfg));
  cfg.history_ntfy_url = "";
  cfg.telegram_enabled = true;
  assert(!valid(cfg));
  cfg.telegram_token = "123456:example_Token-123";
  cfg.telegram_chat_id = "-1001234567890";
  assert(valid(cfg));
  cfg.telegram_chat_id = "@example_channel";
  assert(valid(cfg));
  for (const char *id : {"-", "@", "123x", "1 2", "@bad/channel"}) {
    cfg.telegram_chat_id = id;
    assert(!valid(cfg));
  }
  cfg.telegram_chat_id = "123456789";
  for (const char *token : {"abc:secret", "123:", "123:abc/def", "123:abc def"}) {
    cfg.telegram_token = token;
    assert(!valid(cfg));
  }
  cfg.telegram_token = "";
  assert(!valid(cfg));
  cfg.telegram_enabled = false;
  assert(valid(cfg));
  cfg = defaults();
  for (int port : {0, -1, 65536}) {
    cfg.smtp_port = port;
    assert(!valid(cfg));
  }
  for (int port : {1, 587, 65535}) {
    cfg.smtp_port = port;
    assert(valid(cfg));
  }
  cfg.web_pass = "";
  assert(!valid(cfg));
}

static void testFirstLoginPasswordChange() {
  Config cfg = defaults();
  String error;
  assert(!ConfigManager::requiresWebPasswordChange(cfg));
  cfg.web_pass = ConfigManager::defaultWebPassword();
  assert(ConfigManager::requiresWebPasswordChange(cfg));
  assert(!ConfigManager::validateNewWebPassword("short", "short", error));
  assert(!ConfigManager::validateNewWebPassword(cfg.web_pass, cfg.web_pass, error));
  assert(!ConfigManager::validateNewWebPassword("new-password", "different", error));
  assert(!ConfigManager::validateNewWebPassword(std::string(129, 'a'), std::string(129, 'a'), error));
  assert(ConfigManager::validateNewWebPassword("new-password", "new-password", error));
  cfg.web_pass = "new-password";
  assert(!ConfigManager::requiresWebPasswordChange(cfg));
}

static void tick(unsigned long time) {
  now = time;
  Trigger::loop(defaults());
}

static void testDisabledOutputStillSendsMail() {
  Config cfg = defaults();
  levels[1] = HIGH;
  levels[2] = HIGH;
  levels[3] = HIGH;
  levels[8] = HIGH;
  Trigger::begin(cfg);
  assert(modes[1] == INPUT_PULLUP && modes[2] == INPUT_PULLUP && modes[3] == INPUT_PULLUP);
  tick(100);
  levels[2] = LOW;
  tick(110);
  tick(160);
  assert(mails == 0);
  tick(161);
  assert(mails == 1);
  tick(500);
  assert(mails == 1);
  assert(levels[8] == HIGH);
}

static void testOutputSetAndReset() {
  Config cfg = defaults();
  cfg.output_pin = 5;
  levels[1] = HIGH;
  levels[2] = HIGH;
  levels[3] = HIGH;
  levels[5] = HIGH;
  now = 1000;
  Trigger::begin(cfg);
  assert(modes[5] == OUTPUT && levels[5] == LOW);
  levels[2] = LOW;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  assert(levels[5] == HIGH && mails == 2);
  levels[1] = LOW;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  assert(levels[5] == LOW);
}

static void testTriggerEventLogs() {
  Config cfg = defaults();
  cfg.output_pin = 5;
  cfg.output_blink = true;
  levels[1] = HIGH;
  levels[2] = HIGH;
  levels[3] = HIGH;
  now = 3000;
  serialLog.clear();
  Trigger::begin(cfg);
  assert(serialLog.find("[TRIGGER] Initialisiert") != std::string::npos);
  serialLog.clear();
  levels[2] = LOW;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  assert(serialLog.find("IN2 (") != std::string::npos);
  assert(serialLog.find("GPIO=2: aktiv") != std::string::npos);
  assert(serialLog.find("[AUSGANG] Logischer Zustand aktiv") != std::string::npos);
  std::string eventLog = serialLog;
  for (int i = 0; i < 4; ++i) {
    now += 500;
    Trigger::loop(cfg);
  }
  assert(serialLog == eventLog);
  levels[1] = LOW;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  assert(serialLog.find("IN1 (") != std::string::npos);
  assert(serialLog.find("GPIO=1: aktiv") != std::string::npos);
  assert(serialLog.find("[AUSGANG] Logischer Zustand inaktiv") != std::string::npos);
}

static void testMailQueueRetriesAndOrdering() {
  MailQueue queue;
  assert(queue.ready(0) == false);
  assert(queue.waitMs(0) == UINT32_MAX);
  assert(queue.enqueue("first", false));
  assert(queue.waitMs(0) == 0);
  assert(queue.enqueue("second", true));
  assert(queue.ready(100));
  assert(queue.front().eventType == "first");
  assert(!queue.complete(false, 100));
  assert(queue.waitMs(100) == MailQueue::retryDelayMs);
  assert(queue.waitMs(30099) == 1);
  assert(!queue.ready(30099));
  assert(queue.ready(30100));
  assert(queue.waitMs(30100) == 0);
  assert(queue.front().attempts == 1);
  assert(!queue.complete(false, 30100));
  assert(queue.ready(60100));
  assert(queue.front().attempts == 2);
  assert(queue.complete(false, 60100));
  assert(queue.size() == 1);
  assert(queue.ready(60100));
  assert(queue.front().eventType == "second" && queue.front().testMail);
  assert(queue.complete(true, 60101));
  assert(queue.size() == 0 && !queue.ready(60101));
  assert(queue.enqueue("third", false));
  assert(!queue.front().mailDone && !queue.front().ntfyDone && !queue.front().telegramDone);
  queue.markNtfyDone();
  queue.markTelegramDone();
  assert(!queue.complete(false, 100));
  assert(queue.front().ntfyDone && queue.front().telegramDone && !queue.front().mailDone);
}

static void testMailQueueCapacityAndClockWrap() {
  MailQueue queue;
  for (unsigned int i = 0; i < MailQueue::capacity; ++i)
    assert(queue.enqueue("event", false));
  assert(!queue.enqueue("overflow", false));
  assert(!queue.complete(false, UINT32_MAX - 100));
  assert(!queue.ready(100));
  assert(queue.ready(MailQueue::retryDelayMs - 101));
  assert(queue.complete(true, MailQueue::retryDelayMs));
  assert(queue.enqueue("last", true));
  for (unsigned int i = 1; i < MailQueue::capacity; ++i) {
    assert(queue.front().eventType == "event");
    assert(queue.complete(true, 0));
  }
  assert(queue.front().eventType == "last");
  assert(queue.complete(true, 0));
  assert(queue.size() == 0);
}

static void testEventRing() {
  EventRing<3> ring;
  assert(ring.size() == 0);
  ring.add(1, 0, "A", "eins");
  ring.add(2, 2, "B", "zwei");
  assert(ring.size() == 2 && ring.fromNewest(0).message == std::string("zwei"));
  ring.add(3, 1, "C", "drei");
  ring.add(4, 0, "D", "vier");
  assert(ring.size() == 3 && ring.total() == 4);
  assert(std::string(ring.fromNewest(0).message) == "vier");
  assert(std::string(ring.fromNewest(2).message) == "zwei");
  assert(ring.fromNewest(0).seq == 4 && ring.fromNewest(0).ms == 4);
  std::string longText(500, 'x');
  ring.add(5, 0, "sehr-langer-bereichsname", longText.c_str());
  assert(strlen(ring.fromNewest(0).message) == sizeof(EventEntry::message) - 1);
  assert(strlen(ring.fromNewest(0).category) == sizeof(EventEntry::category) - 1);
}

static void testEventForwardQueue() {
  EventForwardQueue queue;
  EventEntry first{};
  first.seq = 1;
  EventEntry second{};
  second.seq = 2;
  assert(queue.enqueue(first));
  assert(queue.size() == 0);
  queue.configure(true);
  assert(queue.enqueue(first));
  assert(queue.enqueue(second));
  assert(queue.waitMs(100) == 0);
  assert(queue.ready(100) && queue.front().entry.seq == 1);
  assert(!queue.complete(1, false, 100));
  assert(queue.waitMs(100) == EventForwardQueue::retryDelayMs);
  assert(queue.waitMs(30099) == 1);
  assert(!queue.ready(30099) && queue.ready(30100));
  assert(queue.waitMs(30100) == 0);
  assert(!queue.complete(1, false, 30100));
  assert(queue.complete(1, false, 60100));
  assert(queue.failed() == 1 && queue.front().entry.seq == 2);
  assert(queue.complete(2, true, 60101));
  assert(queue.size() == 0);

  for (unsigned int i = 0; i < EventForwardQueue::capacity; ++i)
    assert(queue.enqueue(first));
  assert(!queue.enqueue(second) && queue.rejected() == 1);
  assert(!queue.complete(1, false, UINT32_MAX - 100));
  assert(!queue.ready(100));
  assert(queue.ready(EventForwardQueue::retryDelayMs - 101));
  queue.configure(false);
  queue.configure(true);
  assert(queue.enqueue(second));
  assert(!queue.complete(1, true, 0));
  assert(queue.size() == 1 && queue.front().entry.seq == 2);
}

static void testTelegramResponse() {
  assert(telegramResponseOk("{\"ok\":true,\"result\":{\"message_id\":123}}"));
  assert(!telegramResponseOk("{\"ok\":false}"));
  assert(!telegramResponseOk("{\"ok\":\"true\"}"));
  assert(!telegramResponseOk("{\"result\":{}}"));
  assert(!telegramResponseOk("{\"ok\":true"));
  assert(!telegramResponseOk(""));
}

static void testTelegramCommands() {
  assert(classifyTelegramCommand("  Take   Photo ") == TelegramBotCommand::Photo);
  assert(classifyTelegramCommand("/photo@EspCamBot") == TelegramBotCommand::Photo);
  assert(classifyTelegramCommand("/FOTO") == TelegramBotCommand::Photo);
  assert(classifyTelegramCommand("/status") == TelegramBotCommand::Status);
  assert(classifyTelegramCommand("/temp") == TelegramBotCommand::Temperature);
  assert(classifyTelegramCommand("/Temp@EspCamBot") == TelegramBotCommand::Temperature);
  assert(classifyTelegramCommand("Temperatur") == TelegramBotCommand::Temperature);
  assert(classifyTelegramCommand("/help") == TelegramBotCommand::Help);
  assert(classifyTelegramCommand("hello world") == TelegramBotCommand::None);

  // Authorized numeric chat_id advances offset and accepts command
  const String validUpdate =
      "{\"ok\":true,\"result\":["
      "{\"update_id\":100,\"message\":{\"date\":1700000500,\"text\":\"take photo\",\"chat\":{\"id\":123456}}}"
      "]}";
  TelegramPollResult r1 = parseTelegramUpdates(validUpdate, "123456", 0, 1700000400);
  assert(r1.ok && r1.nextOffset == 101 && r1.command == TelegramBotCommand::Photo);

  // Stale message before boot is skipped while offset still advances
  TelegramPollResult rStale = parseTelegramUpdates(validUpdate, "123456", 0, 1700000600);
  assert(rStale.ok && rStale.nextOffset == 101 && rStale.command == TelegramBotCommand::None);

  // Unauthorized chat_id is ignored while offset still advances
  TelegramPollResult rUnauth = parseTelegramUpdates(validUpdate, "999999", 50, 0);
  assert(rUnauth.ok && rUnauth.nextOffset == 101 && rUnauth.command == TelegramBotCommand::None);

  // Malformed payload keeps offset unchanged and ok=false
  TelegramPollResult rBad = parseTelegramUpdates("{\"ok\":false}", "123456", 101, 0);
  assert(!rBad.ok && rBad.nextOffset == 101 && rBad.command == TelegramBotCommand::None);
}

static void testTriggerEventHistory() {
  Config cfg = defaults();
  cfg.output_pin = -1;
  levels[1] = HIGH;
  levels[2] = HIGH;
  levels[3] = HIGH;
  now = 9000;
  Trigger::begin(cfg);
  recordedEvents.clear();
  levels[2] = LOW;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  levels[2] = HIGH;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  assert(recordedEvents.size() == 2);
  assert(recordedEvents[0].find("Trigger: Eingang IN2 (") == 0);
  assert(recordedEvents[0].find("GPIO 2): aktiv") != std::string::npos);
  assert(recordedEvents[1].find("Trigger: Eingang IN2 (") == 0);
  assert(recordedEvents[1].find("GPIO 2): inaktiv") != std::string::npos);
}

static void testWifiPowerController() {
  WifiPowerController ctrl;
  assert(ctrl.currentTier() == WifiPowerTier::Max);
  // Before kInitialStableMs (10s), strong RSSI does not step down yet
  assert(!ctrl.update(true, true, -45, 0, 1000));
  assert(!ctrl.update(true, true, -45, 0, 10999));
  assert(ctrl.currentTier() == WifiPowerTier::Max);
  // After 10s connected, strong RSSI steps down to Min
  assert(ctrl.update(true, true, -45, 0, 11000));
  assert(ctrl.currentTier() == WifiPowerTier::Min);
  // Hysteresis: -52 dBm stays in Min even after dwell time (entry is -50, hysteresis 4 dB -> -54)
  assert(!ctrl.update(true, true, -52, 0, 20000));
  for (int i = 0; i < 6; ++i) ctrl.update(true, true, -52, 0, 21000 + i * 500);
  assert(!ctrl.update(true, true, -52, 0, 30000));
  assert(ctrl.currentTier() == WifiPowerTier::Min);
  // Dropping below -54 dBm steps back up after dwell interval (15s since 11000 -> >= 26000)
  for (int i = 0; i < 12; ++i) ctrl.update(true, true, -66, 0, 26500 + i * 200);
  assert(ctrl.currentTier() == WifiPowerTier::Low || ctrl.currentTier() == WifiPowerTier::Medium);
  for (int i = 0; i < 6; ++i) ctrl.update(true, true, -66, 0, 42000 + i * 200);
  assert(ctrl.currentTier() == WifiPowerTier::Medium);
  // Active AP client immediately restores Max TX power
  assert(ctrl.update(true, true, -40, 1, 47000));
  assert(ctrl.currentTier() == WifiPowerTier::Max);
  // Disconnecting or disabling power-save immediately restores Max TX power
  assert(!ctrl.update(true, true, -45, 0, 48000));
  assert(ctrl.update(true, true, -45, 0, 63000));
  assert(ctrl.currentTier() == WifiPowerTier::Min);
  assert(ctrl.update(false, true, -45, 0, 64000));
  assert(ctrl.currentTier() == WifiPowerTier::Max);
}

static void testTriggerResetOutput() {
  Config cfg = defaults();
  cfg.output_pin = 5;
  levels[1] = HIGH;
  levels[2] = HIGH;
  levels[3] = HIGH;
  levels[5] = LOW;
  now = 20000;
  Trigger::begin(cfg);
  levels[2] = LOW;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  assert(levels[5] == HIGH);
  Trigger::resetOutput();
  now += 10;
  Trigger::loop(cfg);
  assert(levels[5] == LOW);
}

static void testTriggerTestAndToggleOutput() {
  Config cfg = defaults();
  cfg.output_pin = 5;
  levels[1] = HIGH;
  levels[2] = HIGH;
  levels[3] = HIGH;
  levels[5] = LOW;
  now = 30000;
  Trigger::begin(cfg);
  assert(!Trigger::isOutputActive() && levels[5] == LOW);
  // 5s pulse test activates output and auto-resets after 5000 ms
  Trigger::testOutput();
  Trigger::loop(cfg);
  assert(Trigger::isOutputActive() && levels[5] == HIGH);
  now += 4999;
  Trigger::loop(cfg);
  assert(Trigger::isOutputActive() && levels[5] == HIGH);
  now += 1;
  Trigger::loop(cfg);
  assert(!Trigger::isOutputActive() && levels[5] == LOW);
  // Toggle output on and off manually
  Trigger::toggleOutput();
  Trigger::loop(cfg);
  assert(Trigger::isOutputActive() && levels[5] == HIGH);
  Trigger::toggleOutput();
  Trigger::loop(cfg);
  assert(!Trigger::isOutputActive() && levels[5] == LOW);
}

static void testInput3AndCustomNames() {
  Config cfg = defaults();
  cfg.output_pin = 5;
  cfg.trigger_in2_name = "Haustuer";
  cfg.trigger_in3_name = "Kellerfenster";
  levels[1] = HIGH;
  levels[2] = HIGH;
  levels[3] = HIGH;
  levels[5] = LOW;
  now = 40000;
  int mailsBefore = mails;
  Trigger::begin(cfg);
  levels[3] = LOW;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  assert(mails == mailsBefore + 1);
  assert(lastMailEventType.find("Kellerfenster (IN3)") != std::string::npos);
  assert(levels[5] == HIGH);
  // Reset via IN1 (GPIO 1)
  levels[1] = LOW;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  assert(levels[5] == LOW);
  // Dynamic rename takes effect without Trigger::begin()
  Trigger::setInputNames("Garage", "Balkon");
  levels[2] = HIGH;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  levels[2] = LOW;
  Trigger::loop(cfg);
  now += 51;
  Trigger::loop(cfg);
  assert(lastMailEventType.find("Garage (IN2)") != std::string::npos);
}

static void testTimeConfigAndParser() {
  Config cfg = defaults();
  assert(valid(cfg));
  cfg.ntp_server = "";
  assert(!valid(cfg));
  cfg.ntp_enabled = false;
  assert(valid(cfg));
  cfg.ntp_enabled = true;
  cfg.ntp_server = "pool ntp org";
  assert(!valid(cfg));
  cfg.ntp_server = "ptbtime1.ptb.de";
  assert(valid(cfg));
  cfg.timezone = "";
  assert(!valid(cfg));
  cfg.timezone = "UTC0";
  assert(valid(cfg));
  for (const char *tz : {"UTC-1", "UTC-2", "UTC+5", "UTC-5:30", "UTC+12", "UTC-14"}) {
    cfg.timezone = tz;
    assert(valid(cfg));
  }
  for (int rot : {0, 90, 180, 270}) {
    cfg.camera_rotation = rot;
    assert(valid(cfg));
  }
  cfg.camera_rotation = 45;
  assert(!valid(cfg));
  cfg.camera_rotation = 0;

  for (const char *sym : {"door", "window", "gate", "switch", "contact", "motion", "temp", "water"}) {
    cfg.trigger_in2_symbol = sym;
    cfg.trigger_in3_symbol = sym;
    assert(valid(cfg));
  }
  cfg.trigger_in2_symbol = "invalid";
  assert(!valid(cfg));
  cfg.trigger_in2_symbol = "door";
  cfg.trigger_in3_symbol = "";
  assert(!valid(cfg));
  cfg.trigger_in3_symbol = "window";

  time_t ep = 0;
  assert(!TimeUtil::parseEpochSeconds("1000", ep));
  assert(!TimeUtil::parseEpochSeconds("abc", ep));
  assert(TimeUtil::parseEpochSeconds("1796936327", ep));
  assert(ep == 1796936327);

  time_t dtEp = 0;
  assert(TimeUtil::parseLocalDateTime("2026-12-10T22:15:30", dtEp));
  assert(TimeUtil::parseLocalDateTime("2026-12-10T22:15", dtEp));
  assert(!TimeUtil::parseLocalDateTime("2026-02-31T10:00:00", dtEp));
  assert(!TimeUtil::parseLocalDateTime("2020-01-01T10:00:00", dtEp));
  char formatted[24] = "";
  assert(TimeUtil::formatLocalDateTime(dtEp, formatted, sizeof(formatted)));
  assert(std::string(formatted) == "2026-12-10 22:15:00");
}

static void testTempConfigAndMonitor() {
  Config cfg = defaults();
  cfg.temp_enabled = true;
  cfg.temp_pin = 4;
  assert(valid(cfg));

  // Pin conflict only checked while temp_enabled == true
  cfg.output_pin = 4;
  assert(!valid(cfg));
  cfg.temp_enabled = false;
  assert(valid(cfg));

  cfg = defaults();
  cfg.temp_enabled = true;
  cfg.temp_pin = -1;
  assert(!valid(cfg));
  cfg.temp_pin = 4;
  cfg.temp_name = "";
  assert(!valid(cfg));
  cfg.temp_name = "Kuehlraum";
  cfg.temp_low_c = 7.0f;
  cfg.temp_high_c = 8.0f;
  cfg.temp_hyst_c = 1.5f;
  assert(!valid(cfg)); // high must exceed low + hyst when both enabled
  cfg.temp_low_enabled = false;
  assert(valid(cfg));

  TempMonitor mon;
  assert(mon.state() == TempAlarmState::Disabled);
  TempTransition tr = mon.update(true, true, 5.0f, true, 3.0f, true, 8.0f, 1.5f, 10000, 1000);
  assert(!tr.triggerLowAlarm && !tr.triggerHighAlarm && mon.state() == TempAlarmState::Normal);

  // Brief frost dip < delay does not trigger alarm
  tr = mon.update(true, true, 2.5f, true, 3.0f, true, 8.0f, 1.5f, 10000, 2000);
  assert(!tr.triggerLowAlarm && mon.state() == TempAlarmState::LowPending);
  tr = mon.update(true, true, 3.5f, true, 3.0f, true, 8.0f, 1.5f, 10000, 5000);
  assert(!tr.triggerLowAlarm && mon.state() == TempAlarmState::Normal);

  // Sustained frost >= delay fires once and clears only after hysteresis (3.0 + 1.5 = 4.5)
  tr = mon.update(true, true, 2.0f, true, 3.0f, true, 8.0f, 1.5f, 10000, 10000);
  assert(!tr.triggerLowAlarm && mon.state() == TempAlarmState::LowPending);
  tr = mon.update(true, true, 2.0f, true, 3.0f, true, 8.0f, 1.5f, 10000, 19999);
  assert(!tr.triggerLowAlarm && mon.state() == TempAlarmState::LowPending);
  tr = mon.update(true, true, 1.8f, true, 3.0f, true, 8.0f, 1.5f, 10000, 20000);
  assert(tr.triggerLowAlarm && mon.state() == TempAlarmState::LowAlarm);
  tr = mon.update(true, true, 4.0f, true, 3.0f, true, 8.0f, 1.5f, 10000, 25000);
  assert(!tr.cleared && mon.state() == TempAlarmState::LowAlarm);
  tr = mon.update(true, true, 4.6f, true, 3.0f, true, 8.0f, 1.5f, 10000, 30000);
  assert(tr.cleared && mon.state() == TempAlarmState::Normal);

  // High temperature alarm with zero delay + error recovery
  tr = mon.update(true, true, 9.2f, true, 3.0f, true, 8.0f, 1.5f, 0, 31000);
  assert(tr.triggerHighAlarm && mon.state() == TempAlarmState::HighAlarm);
  tr = mon.update(true, true, 6.4f, true, 3.0f, true, 8.0f, 1.5f, 0, 32000);
  assert(tr.cleared && mon.state() == TempAlarmState::Normal);
  for (int i = 0; i < 2; ++i) {
    tr = mon.update(true, false, 0.0f, true, 3.0f, true, 8.0f, 1.5f, 0, 33000 + i * 1000);
    assert(!tr.enteredError && mon.state() == TempAlarmState::Normal);
  }
  tr = mon.update(true, false, 0.0f, true, 3.0f, true, 8.0f, 1.5f, 0, 35000);
  assert(tr.enteredError && mon.state() == TempAlarmState::Error);
  tr = mon.update(true, true, 5.5f, true, 3.0f, true, 8.0f, 1.5f, 0, 36000);
  assert(tr.recoveredFromError && mon.state() == TempAlarmState::Normal);
}

int main() {
  testValidation();
  testFirstLoginPasswordChange();
  testDisabledOutputStillSendsMail();
  testOutputSetAndReset();
  testTriggerEventLogs();
  testTriggerResetOutput();
  testTriggerTestAndToggleOutput();
  testInput3AndCustomNames();
  testWifiPowerController();
  testTimeConfigAndParser();
  testTempConfigAndMonitor();
  testEventRing();
  testEventForwardQueue();
  testTelegramResponse();
  testTelegramCommands();
  testTriggerEventHistory();
  testMailQueueRetriesAndOrdering();
  testMailQueueCapacityAndClockWrap();
  std::cout << "Host tests passed\n";
}
