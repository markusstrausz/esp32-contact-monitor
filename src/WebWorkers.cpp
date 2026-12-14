#include "WebWorkers.h"
#include "CameraManager.h"
#include "DebugLog.h"
#include "EventForwardQueue.h"
#include "MailQueue.h"
#include "Mailer.h"
#include "Ntfy.h"
#include "Telegram.h"
#include "TempSensor.h"
#include "Trigger.h"

#include <WiFi.h>
#include <atomic>
#include <esp_timer.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace WebWorkers {
namespace {

Config *cfgPtr = nullptr;
SemaphoreHandle_t stateMutex = nullptr;
httpd_handle_t *httpsHandlePtr = nullptr;

MailQueue mailQueue;
std::atomic<bool> isSending{false};
bool testMailPending = false;
String testMailResult = "";
String lastMailError = "";
unsigned long failedMailCount = 0;
unsigned long rejectedMailCount = 0;
TaskHandle_t mailTaskHandle = nullptr;
TaskHandle_t faceTaskHandle = nullptr;

CameraImage pendingFaceImage;
bool hasTriggeredFace = false;
uint32_t lastFaceTriggerMs = 0;
unsigned long faceTriggerCount = 0;
std::atomic<unsigned long> faceScanCount{0};
std::atomic<bool> faceDetectPaused{false};
int lastFaceCount = 0;

std::atomic<bool> otaInProgress{false};
std::atomic<bool> tlsPollingBusy{false};
std::atomic<bool> faceDetectBusy{false};
std::atomic<bool> telegramOffsetResetPending{false};
String lastHistoryError[2];
uint32_t historyGeneration[2] = {};

bool hasTlsHeapHeadroom() {
  return ESP.getFreeHeap() >= 78000 && ESP.getMaxAllocHeap() >= 38000;
}

void ensureTlsHeap() {
  httpd_handle_t srv = httpsHandlePtr ? *httpsHandlePtr : nullptr;
  if (!srv || hasTlsHeapHeadroom()) return;
  int fds[4];
  size_t count = sizeof(fds) / sizeof(fds[0]);
  if (httpd_get_client_list(srv, &count, fds) == ESP_OK && count > 0) {
    debugLog("HTTPS", "Schliesse %u Web-Sitzung(en) fuer ausgehenden TLS-Versand (maxBlock=%lu)",
             static_cast<unsigned>(count), static_cast<unsigned long>(ESP.getMaxAllocHeap()));
    for (size_t i = 0; i < count; ++i) {
      httpd_sess_trigger_close(srv, fds[i]);
    }
    for (int waitStep = 0; waitStep < 10 && !hasTlsHeapHeadroom(); ++waitStep) {
      vTaskDelay(pdMS_TO_TICKS(50));
    }
  }
}

void waitForFaceDetectionIdle() {
  for (int waitFace = 0; waitFace < 40 && faceDetectBusy.load(); ++waitFace) {
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

bool processOneHistoryForward(EventLog::ForwardChannel &preferred) {
  EventForwardQueue::Item item;
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  uint32_t now = static_cast<uint32_t>(millis());
  EventLog::ForwardChannel channel = preferred;
  bool ready = EventLog::nextForward(channel, item, now);
  if (!ready) {
    channel = channel == EventLog::Ntfy ? EventLog::Telegram : EventLog::Ntfy;
    ready = EventLog::nextForward(channel, item, now);
  }
  Config snapshot;
  uint32_t generation = historyGeneration[channel];
  if (ready) {
    snapshot.hostname = cfgPtr->hostname;
    snapshot.gui_name = cfgPtr->gui_name;
    if (channel == EventLog::Ntfy) {
      snapshot.history_ntfy_url = cfgPtr->history_ntfy_url;
    } else {
      snapshot.telegram_token = cfgPtr->telegram_token;
      snapshot.telegram_chat_id = cfgPtr->telegram_chat_id;
    }
  }
  xSemaphoreGive(stateMutex);
  if (!ready) return false;

  preferred = channel == EventLog::Ntfy ? EventLog::Telegram : EventLog::Ntfy;

  const char *level = item.entry.level == EventLog::Error ? "Fehler" :
                      item.entry.level == EventLog::Success ? "Erfolg" : "Info";
  String message;
  message.reserve(240);
  message += '[';
  message += item.entry.category;
  message += " / ";
  message += level;
  message += "] ";
  message += item.entry.message;
  if (strcmp(item.entry.category, "ntfy") == 0) {
    int destination = message.indexOf(" an: ");
    if (destination >= 0) message.remove(destination);
  }
  char extra[64];
  snprintf(extra, sizeof(extra), "\nLaufzeit: %lu s",
           static_cast<unsigned long>(item.entry.ms / 1000));
  message += extra;
  uint64_t nowMs = static_cast<uint64_t>(esp_timer_get_time() / 1000);
  time_t epoch = time(nullptr);
  if (EventLog::clockSynchronized() && nowMs >= item.entry.ms) {
    epoch -= static_cast<time_t>((nowMs - item.entry.ms) / 1000);
    struct tm utc;
    char timestamp[32];
    if (gmtime_r(&epoch, &utc) && strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S UTC", &utc)) {
      message += "\nZeit: ";
      message += timestamp;
    }
  }

  waitForFaceDetectionIdle();
  ensureTlsHeap();

  String result;
  if (channel == EventLog::Ntfy) {
    result = Ntfy::send(snapshot, message, snapshot.history_ntfy_url, "default");
  } else {
    const String &title = snapshot.gui_name.length() > 0 ? snapshot.gui_name : snapshot.hostname;
    String tgMsg;
    tgMsg.reserve(title.length() + 1 + message.length());
    tgMsg = title;
    tgMsg += '\n';
    tgMsg += message;
    message = String();
    result = Telegram::send(snapshot, tgMsg);
  }

  xSemaphoreTake(stateMutex, portMAX_DELAY);
  if (generation == historyGeneration[channel]) {
    bool success = result == "OK";
    bool finished = EventLog::completeForward(channel, item.entry.seq, success, static_cast<uint32_t>(millis()));
    if (!success) {
      lastHistoryError[channel] = result;
      debugLog("VERLAUF", "%s-Versand fehlgeschlagen (Versuch %u/%u): %s; %s",
               channel == EventLog::Ntfy ? "ntfy" : "Telegram",
               item.attempts + 1, EventForwardQueue::maxAttempts, result.c_str(),
               finished ? "endgueltig fehlgeschlagen" : "Wiederholung in 30 Sekunden");
    }
  }
  xSemaphoreGive(stateMutex);
  return true;
}

void processTelegramCommands(bool &pollActive, uint32_t &waitBudgetMs) {
  static int64_t telegramUpdateOffset = 0;
  static uint32_t lastTelegramPollMs = 0;
  static constexpr uint32_t kTelegramPollIntervalMs = 5000;

  if (telegramOffsetResetPending.exchange(false)) {
    telegramUpdateOffset = 0;
    lastTelegramPollMs = 0;
  }

  Config tgSnapshot;
  bool pollDue = false;
  uint32_t now = static_cast<uint32_t>(millis());
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  pollActive = cfgPtr->telegram_enabled && cfgPtr->telegram_commands &&
      cfgPtr->telegram_token.length() > 0 && cfgPtr->telegram_chat_id.length() > 0 &&
      !otaInProgress.load();
  if (pollActive) {
    uint32_t elapsed = static_cast<uint32_t>(now - lastTelegramPollMs);
    if (lastTelegramPollMs == 0 || elapsed >= kTelegramPollIntervalMs) {
      tgSnapshot = *cfgPtr;
      pollDue = true;
      lastTelegramPollMs = now;
      waitBudgetMs = kTelegramPollIntervalMs;
    } else {
      waitBudgetMs = kTelegramPollIntervalMs - elapsed;
    }
  } else {
    waitBudgetMs = UINT32_MAX;
  }
  xSemaphoreGive(stateMutex);

  if (!pollDue || WiFi.status() != WL_CONNECTED || faceDetectBusy.load() ||
      ESP.getFreeHeap() < 95000 || ESP.getMaxAllocHeap() < 65000) return;

  tlsPollingBusy.store(true);
  TelegramBotCommand cmd = Telegram::pollCommand(tgSnapshot, telegramUpdateOffset);
  tlsPollingBusy.store(false);
  if (cmd == TelegramBotCommand::None) return;

  const String &tgTitle = tgSnapshot.gui_name.length() > 0 ? tgSnapshot.gui_name : tgSnapshot.hostname;
  auto appendTempLine = [&](String &out, const TempSnapshot &ts, bool includeLimits) {
    if (!tgSnapshot.temp_enabled) return;
    const char *tName = tgSnapshot.temp_name.length() > 0 ? tgSnapshot.temp_name.c_str() : "Temperatur";
    out += '\n';
    out += tName;
    out += ": ";
    if (ts.valid) {
      char tBuf[24];
      snprintf(tBuf, sizeof(tBuf), "%.1f °C", ts.tempC);
      out += tBuf;
      out += " (";
      out += TempMonitor::stateLabel(ts.state);
      out += ')';
    } else {
      out += TempMonitor::stateLabel(ts.state);
    }
    if (includeLimits) {
      if (tgSnapshot.temp_low_enabled) {
        char b[24];
        snprintf(b, sizeof(b), "\nFrostalarm: <= %.1f °C", tgSnapshot.temp_low_c);
        out += b;
      }
      if (tgSnapshot.temp_high_enabled) {
        char b[28];
        snprintf(b, sizeof(b), "\nUebertemperatur: >= %.1f °C", tgSnapshot.temp_high_c);
        out += b;
      }
    }
  };
  if (cmd == TelegramBotCommand::Photo) {
    isSending.store(true);
    CameraImage img;
    bool captured = CameraManager::isReady() && CameraManager::captureJpeg(img);
    TempSnapshot ts = TempSensor::snapshot();
    ensureTlsHeap();
    String res;
    if (captured) {
      String caption;
      caption.reserve(tgTitle.length() + 64);
      caption = tgTitle;
      caption += "\nAktuelles Foto";
      appendTempLine(caption, ts, false);
      res = Telegram::send(tgSnapshot, caption, img.data, img.len);
      img.reset();
      EventLog::add(res == "OK" ? EventLog::Success : EventLog::Error, "Telegram",
                    res == "OK" ? "Foto per Chat-Befehl gesendet" : "Foto-Antwort fehlgeschlagen: %s",
                    res.c_str());
    } else {
      res = Telegram::send(tgSnapshot, tgTitle + "\nKamera ist nicht aktiv oder nicht bereit.");
      EventLog::add(EventLog::Info, "Telegram", "Chat-Foto angefordert, Kamera nicht bereit");
    }
    debugLog("TELEGRAM", "Chat-Befehl 'take photo': %s", res.c_str());
    isSending.store(false);
  } else if (cmd == TelegramBotCommand::Temperature) {
    isSending.store(true);
    String res;
    if (!tgSnapshot.temp_enabled || tgSnapshot.temp_pin < 0) {
      ensureTlsHeap();
      res = Telegram::send(tgSnapshot, tgTitle + "\nTemperatursensor (DS18B20) ist deaktiviert.");
      EventLog::add(EventLog::Info, "Telegram", "Chat-Temperatur angefordert, Sensor deaktiviert");
    } else {
      TempSnapshot ts = TempSensor::measureNow(tgSnapshot);
      String msg;
      msg.reserve(tgTitle.length() + 140);
      msg = tgTitle;
      appendTempLine(msg, ts, true);
      CameraImage img;
      bool attachImg = tgSnapshot.telegram_attach_image && CameraManager::isReady() && CameraManager::captureJpeg(img);
      ensureTlsHeap();
      if (attachImg) {
        res = Telegram::send(tgSnapshot, msg, img.data, img.len);
        img.reset();
      } else {
        res = Telegram::send(tgSnapshot, msg);
      }
      EventLog::add(res == "OK" ? EventLog::Success : EventLog::Error, "Telegram",
                    res == "OK" ? "Temperatur per Chat-Befehl gesendet" : "Temperatur-Antwort fehlgeschlagen: %s",
                    res.c_str());
    }
    debugLog("TELEGRAM", "Chat-Befehl '/temp': %s", res.c_str());
    isSending.store(false);
  } else if (cmd == TelegramBotCommand::Status) {
    isSending.store(true);
    xSemaphoreTake(stateMutex, portMAX_DELAY);
    bool faceOn = cfgPtr->face_detect_enabled;
    unsigned long faceHits = faceTriggerCount;
    xSemaphoreGive(stateMutex);
    TempSnapshot ts = TempSensor::snapshot();
    String msg;
    msg.reserve(280);
    msg = tgTitle;
    msg += "\nWLAN: ";
    msg += WiFi.SSID();
    msg += " (";
    msg += WiFi.localIP().toString();
    msg += ", ";
    msg += String(WiFi.RSSI());
    msg += " dBm)\nKamera: ";
    msg += CameraManager::isReady() ? "Bereit" : "Nicht aktiv";
    msg += "\nPersonenerkennung: ";
    msg += faceOn ? ("Aktiv (" + String(faceHits) + " Ausloesungen)") : "Deaktiviert";
    appendTempLine(msg, ts, false);
    msg += "\nHeap frei: ";
    msg += String(ESP.getFreeHeap() / 1024);
    msg += " KB";
    ensureTlsHeap();
    Telegram::send(tgSnapshot, msg);
    isSending.store(false);
  } else if (cmd == TelegramBotCommand::Help) {
    isSending.store(true);
    ensureTlsHeap();
    String help = tgTitle;
    help += "\nBefehle:\n- take photo / /foto: Aktuelles Kamerabild senden\n- /temp / temperatur: Aktuelle Temperatur abfragen\n- /status: Systemstatus abfragen\n- /hilfe: Befehlsuebersicht";
    Telegram::send(tgSnapshot, help);
    isSending.store(false);
  }
}

void mailTask(void *parameter) {
  (void)parameter;
  EventLog::ForwardChannel preferredHistory = EventLog::Ntfy;
  for (;;) {
    xSemaphoreTake(stateMutex, portMAX_DELAY);
    uint32_t now = static_cast<uint32_t>(millis());
    uint32_t mailWait = mailQueue.waitMs(now);
    if (mailWait > 0) {
      xSemaphoreGive(stateMutex);
      if (processOneHistoryForward(preferredHistory)) continue;
      bool tgPollActive = false;
      uint32_t tgWaitMs = UINT32_MAX;
      processTelegramCommands(tgPollActive, tgWaitMs);
      uint32_t historyWait = EventLog::forwardWaitMs(static_cast<uint32_t>(millis()));
      uint32_t waitMs = mailWait < historyWait ? mailWait : historyWait;
      if (tgPollActive && tgWaitMs < waitMs) waitMs = tgWaitMs;
      TickType_t ticks = waitMs == UINT32_MAX ? portMAX_DELAY : pdMS_TO_TICKS(waitMs == 0 ? 1 : waitMs);
      ulTaskNotifyTake(pdTRUE, ticks);
      continue;
    }
    MailQueue::Item item = mailQueue.front();
    Config snapshot = *cfgPtr;
    CameraImage preCaptured;
    if (!item.testMail && item.eventType.startsWith("Person") && pendingFaceImage.data) {
      preCaptured.data = pendingFaceImage.data;
      preCaptured.len = pendingFaceImage.len;
      pendingFaceImage.data = nullptr;
      pendingFaceImage.len = 0;
    }
    isSending.store(true);
    xSemaphoreGive(stateMutex);

    debugLog("MAIL", "Versuch %u/%u gestartet; Typ=%s, Kanaele=0x%02x", item.attempts + 1,
             MailQueue::maxAttempts, item.testMail ? "Testnachricht" : "Trigger",
             static_cast<unsigned>(item.channels));
    unsigned long startedAt = millis();
    bool allowMail = (item.channels & MailQueue::ChannelMail) != 0;
    bool allowNtfy = (item.channels & MailQueue::ChannelNtfy) != 0;
    bool allowTelegram = (item.channels & MailQueue::ChannelTelegram) != 0;
    bool mailWanted = allowMail && (snapshot.smtp_host.length() || snapshot.smtp_email.length() ||
                      snapshot.smtp_password.length() || snapshot.recipients.length());
    bool ntfyWanted = allowNtfy && snapshot.ntfy_url.length() > 0;
    bool telegramWanted = allowTelegram && snapshot.telegram_enabled;
    bool allDone = true;
    bool ntfySentNow = false;
    bool telegramSentNow = false;
    bool mailSentNow = false;
    bool permanentConfigError = false;
    String result;
    if (!mailWanted && !ntfyWanted && !telegramWanted) {
      if (item.channels == MailQueue::ChannelMail) result = "SMTP ist nicht konfiguriert";
      else if (item.channels == MailQueue::ChannelNtfy) result = "ntfy ist nicht konfiguriert";
      else if (item.channels == MailQueue::ChannelTelegram) result = "Telegram ist nicht aktiviert";
      else result = "Keine Benachrichtigung konfiguriert (SMTP, ntfy oder Telegram)";
      allDone = false;
      permanentConfigError = true;
    }
    auto useImageFor = [&](bool cfgFlag) -> bool {
      if (item.imageMode == 1) return true;
      if (item.imageMode == 2) return false;
      return cfgFlag;
    };
    bool mailUseImg = useImageFor(snapshot.mail_attach_image);
    bool ntfyUseImg = useImageFor(snapshot.ntfy_attach_image);
    bool tgUseImg = useImageFor(snapshot.telegram_attach_image);
    CameraImage camImage;
    bool needImage = (ntfyWanted && !item.ntfyDone && ntfyUseImg) ||
                     (telegramWanted && !item.telegramDone && tgUseImg) ||
                     (mailWanted && !item.mailDone && mailUseImg);
    if (needImage && preCaptured.data) {
      camImage.data = preCaptured.data;
      camImage.len = preCaptured.len;
      preCaptured.data = nullptr;
      preCaptured.len = 0;
    } else {
      preCaptured.reset();
      if (needImage && CameraManager::isReady()) {
        if (!CameraManager::captureJpeg(camImage)) {
          debugLog("KAMERA", "Schnappschuss fuer Versand fehlgeschlagen; sende ohne Bild.");
        }
      } else if (needImage && item.testMail && item.imageMode == 1 && !CameraManager::isReady()) {
        result = "Kamera ist nicht bereit";
        allDone = false;
        permanentConfigError = true;
        ntfyWanted = false;
        telegramWanted = false;
        mailWanted = false;
      }
    }
    waitForFaceDetectionIdle();
    if (snapshot.temp_enabled) {
      TempSnapshot ts = TempSensor::snapshot();
      if (ts.valid) {
        const String &tName = snapshot.temp_name.length() > 0 ? snapshot.temp_name : String("Temperatur");
        if (!item.eventType.startsWith(tName)) {
          char tBuf[48];
          snprintf(tBuf, sizeof(tBuf), "%.1f °C (%s)", ts.tempC, TempMonitor::stateLabel(ts.state));
          snapshot.body += "\n";
          snapshot.body += tName;
          snapshot.body += ": ";
          snapshot.body += tBuf;
        }
      }
    }
    if (ntfyWanted && !item.ntfyDone) {
      ensureTlsHeap();
      String pushMsg;
      pushMsg.reserve(item.eventType.length() + 1 + snapshot.body.length());
      pushMsg = item.eventType;
      pushMsg += '\n';
      pushMsg += snapshot.body;
      const uint8_t *imgPtr = ntfyUseImg ? camImage.data : nullptr;
      size_t imgLen = ntfyUseImg ? camImage.len : 0;
      String ntfyResult = Ntfy::send(snapshot, pushMsg, imgPtr, imgLen);
      if (ntfyResult == "OK") {
        ntfySentNow = true;
      } else {
        result += (result.length() ? "; " : "") + ntfyResult;
        allDone = false;
      }
    }
    if (telegramWanted && !item.telegramDone) {
      ensureTlsHeap();
      const String &tgTitle = snapshot.gui_name.length() > 0 ? snapshot.gui_name : snapshot.hostname;
      String tgMsg;
      tgMsg.reserve(tgTitle.length() + 1 + item.eventType.length() + 1 + snapshot.body.length());
      tgMsg = tgTitle;
      tgMsg += '\n';
      tgMsg += item.eventType;
      tgMsg += '\n';
      tgMsg += snapshot.body;
      const uint8_t *imgPtr = tgUseImg ? camImage.data : nullptr;
      size_t imgLen = tgUseImg ? camImage.len : 0;
      String telegramResult = Telegram::send(snapshot, tgMsg, imgPtr, imgLen);
      if (telegramResult == "OK") {
        telegramSentNow = true;
      } else {
        result += (result.length() ? "; " : "") + telegramResult;
        allDone = false;
      }
    }
    if (mailWanted && !item.mailDone) {
      ensureTlsHeap();
      const uint8_t *imgPtr = mailUseImg ? camImage.data : nullptr;
      size_t imgLen = mailUseImg ? camImage.len : 0;
      String mailResult = Mailer::send(snapshot, item.eventType, imgPtr, imgLen);
      if (mailResult == "OK") {
        mailSentNow = true;
      } else {
        result += (result.length() ? "; " : "") + mailResult;
        allDone = false;
      }
    }
    camImage.reset();
    if (allDone) result = "OK";
    unsigned long duration = millis() - startedAt;

    xSemaphoreTake(stateMutex, portMAX_DELAY);
    if (ntfySentNow) {
      mailQueue.markNtfyDone();
      EventLog::add(EventLog::Success, "ntfy", "%s gesendet an: %s",
                    item.testMail ? "Testnachricht" : "Alarmnachricht", snapshot.ntfy_url.c_str());
    }
    if (telegramSentNow) {
      mailQueue.markTelegramDone();
      EventLog::add(EventLog::Success, "Telegram", "%s gesendet",
                    item.testMail ? "Testnachricht" : "Alarmnachricht");
    }
    if (mailSentNow) {
      mailQueue.markMailDone();
      EventLog::add(EventLog::Success, "Mail", "%s gesendet an: %s",
                    item.testMail ? "Testnachricht" : "Alarmmail", snapshot.recipients.c_str());
    }
    bool success = result == "OK";
    bool finished = mailQueue.complete(success || (item.testMail && permanentConfigError),
                                       static_cast<uint32_t>(millis()));
    isSending.store(false);
    if (!success) {
      lastMailError = result;
      if (finished) ++failedMailCount;
      EventLog::add(EventLog::Error, "Mail", "%s (Versuch %u/%u): %s",
                    finished ? "Versand endgueltig fehlgeschlagen" : "Versand fehlgeschlagen, Wiederholung in 30 s",
                    item.attempts + 1, MailQueue::maxAttempts, result.c_str());
      debugLog("MAIL", "Versuch fehlgeschlagen nach %lu ms: %s; %s; ausstehend=%u",
               duration, result.c_str(),
               finished ? "endgueltig fehlgeschlagen" : "erneuter Versuch in 30 Sekunden",
               mailQueue.size());
    } else {
      debugLog("MAIL", "Versand nach %lu ms abgeschlossen; ausstehend=%u",
               duration, mailQueue.size());
      if (!item.testMail && snapshot.reset_on_mail) {
        Trigger::resetOutput();
      }
    }
    if (item.testMail && finished) {
      testMailPending = false;
      testMailResult = success ? "Testnachricht gesendet" : "Fehlgeschlagen: " + result;
    }
    xSemaphoreGive(stateMutex);
  }
}

void faceTask(void *parameter) {
  (void)parameter;
  vTaskDelay(pdMS_TO_TICKS(4000));
  uint32_t lastBusyBackoffMs = 0;
  uint8_t confirmHits = 0;
  for (;;) {
    xSemaphoreTake(stateMutex, portMAX_DELAY);
    bool enabled = cfgPtr->face_detect_enabled;
    bool confirm2 = cfgPtr->face_detect_confirm2;
    uint8_t faceChannels = static_cast<uint8_t>(cfgPtr->face_detect_channels & 0x07);
    if (faceChannels == 0) faceChannels = MailQueue::ChannelAll;
    uint32_t cooldownMs = static_cast<uint32_t>(cfgPtr->face_detect_cooldown_s) * 1000UL;
    uint32_t nowMs = static_cast<uint32_t>(millis());
    bool cooldownActive = hasTriggeredFace &&
        static_cast<uint32_t>(nowMs - lastFaceTriggerMs) < cooldownMs;
    xSemaphoreGive(stateMutex);

    if (!enabled || !CameraManager::isReady() || cooldownActive || isSending.load() ||
        tlsPollingBusy.load() || otaInProgress.load() ||
        ESP.getFreeHeap() < 85000 || ESP.getMaxAllocHeap() < 38000 ||
        (lastBusyBackoffMs != 0 && static_cast<uint32_t>(nowMs - lastBusyBackoffMs) < 5000UL)) {
      confirmHits = 0;
      faceDetectPaused.store(enabled && CameraManager::isReady() && !cooldownActive);
      ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1500));
      continue;
    }

    faceDetectPaused.store(false);
    faceDetectBusy.store(true);
    CameraImage triggerImg;
    int faces = CameraManager::detectFaces(&triggerImg);
    faceDetectBusy.store(false);
    if (faces >= 0) {
      faceScanCount.fetch_add(1);
    }
    if (faces > 0) {
      ++confirmHits;
      if (confirm2 && confirmHits < 2) {
        triggerImg.reset();
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(400));
        continue;
      }
      confirmHits = 0;

      xSemaphoreTake(stateMutex, portMAX_DELAY);
      pendingFaceImage.reset();
      if (triggerImg.data && triggerImg.len > 0) {
        pendingFaceImage.data = triggerImg.data;
        pendingFaceImage.len = triggerImg.len;
        triggerImg.data = nullptr;
        triggerImg.len = 0;
      }
      xSemaphoreGive(stateMutex);

      EventLog::add(EventLog::Info, "Kamera", "Person erkannt (%d Gesicht%s)", faces,
                    faces == 1 ? "" : "er");
      debugLog("KAMERA", "Personenerkennung: %d Gesicht(er) erkannt -> Benachrichtigung ausgelöst (Kanaele=0x%02x).",
               faces, static_cast<unsigned>(faceChannels));

      WebUI::MailStartResult res = WebUI::startMailTask("Person erkannt", false, faceChannels);
      uint32_t triggeredAt = static_cast<uint32_t>(millis());
      xSemaphoreTake(stateMutex, portMAX_DELAY);
      if (res == WebUI::MailStartResult::Started) {
        hasTriggeredFace = true;
        lastFaceTriggerMs = triggeredAt;
        ++faceTriggerCount;
        lastFaceCount = faces;
        lastBusyBackoffMs = 0;
      } else {
        pendingFaceImage.reset();
        lastBusyBackoffMs = triggeredAt;
      }
      xSemaphoreGive(stateMutex);
    } else if (faces == 0) {
      confirmHits = 0;
    }
    triggerImg.reset();
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1800));
  }
}

}  // namespace

bool init(Config &cfg, SemaphoreHandle_t mutex, httpd_handle_t *srvPtr) {
  cfgPtr = &cfg;
  stateMutex = mutex;
  httpsHandlePtr = srvPtr;
  if (!Ntfy::begin()) {
    Serial.println("Fehler: Push-Mutex konnte nicht erstellt werden.");
    return false;
  }
  if (xTaskCreate(mailTask, "mailTask", 10240, nullptr, 1, &mailTaskHandle) != pdPASS) {
    Serial.println("Fehler: Mailwarteschlange konnte nicht gestartet werden.");
    return false;
  }
  if (CameraManager::isSupported()) {
    if (xTaskCreate(faceTask, "faceTask", 8192, nullptr, 1, &faceTaskHandle) != pdPASS) {
      debugLog("KAMERA", "Warnung: Task fuer Personenerkennung konnte nicht gestartet werden.");
      faceTaskHandle = nullptr;
    }
  }
  EventLog::setNotifyCallback(notifyMailTask);
  debugLog("MAIL", "Warteschlange bereit; Kapazitaet=%u, Versuche=%u, Abstand=%lu ms",
           MailQueue::capacity, MailQueue::maxAttempts,
           static_cast<unsigned long>(MailQueue::retryDelayMs));
  return true;
}

void notifyMailTask() {
  TaskHandle_t handle = mailTaskHandle;
  if (handle) xTaskNotifyGive(handle);
}

void notifyFaceTask() {
  TaskHandle_t handle = faceTaskHandle;
  if (handle) xTaskNotifyGive(handle);
}

WebUI::MailStartResult enqueueMail(const String &eventType, bool testMail,
                                   uint8_t channels, uint8_t imageMode) {
  if (!stateMutex || !mailTaskHandle) {
    debugLog("MAIL", "Ereignis nicht angenommen: Warteschlange nicht verfuegbar.");
    return WebUI::MailStartResult::Failed;
  }
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  if (testMail && testMailPending) {
    debugLog("MAIL", "Testnachricht nicht angenommen: Testnachricht bereits ausstehend.");
    xSemaphoreGive(stateMutex);
    return WebUI::MailStartResult::Busy;
  }
  if (!mailQueue.enqueue(eventType, testMail, channels, imageMode)) {
    ++rejectedMailCount;
    lastMailError = "Warteschlange voll; Ereignis nicht angenommen";
    EventLog::add(EventLog::Error, "Mail", "Warteschlange voll; Ereignis nicht angenommen");
    debugLog("MAIL", "Ereignis nicht angenommen: Warteschlange voll (Kapazitaet=%u).",
             MailQueue::capacity);
    xSemaphoreGive(stateMutex);
    return WebUI::MailStartResult::Busy;
  }
  if (testMail) {
    testMailPending = true;
    testMailResult = "";
  }
  debugLog("MAIL", "%s vorgemerkt; ausstehend=%u/%u",
           testMail ? "Testnachricht" : "Trigger", mailQueue.size(), MailQueue::capacity);
  EventLog::add(EventLog::Info, "Mail", "%s vorgemerkt (%u in Warteschlange)",
                testMail ? "Testnachricht" : "Alarmnachricht", mailQueue.size());
  xSemaphoreGive(stateMutex);
  xTaskNotifyGive(mailTaskHandle);
  return WebUI::MailStartResult::Started;
}

bool isSendingMail() {
  return isSending.load();
}

void setOtaInProgress(bool active) {
  otaInProgress.store(active);
}

bool tryBeginOta() {
  return !otaInProgress.exchange(true);
}

void resetTelegramOffset() {
  telegramOffsetResetPending.store(true);
}

void clearFaceTriggerHistory() {
  hasTriggeredFace = false;
}

void onHistoryChannelChanged(EventLog::ForwardChannel channel, bool enabled) {
  unsigned int pending = 0;
  unsigned long failed = 0, rejected = 0;
  EventLog::forwardStats(channel, pending, failed, rejected);
  EventLog::configureForwarding(channel, enabled);
  ++historyGeneration[channel];
  lastHistoryError[channel] = String();
  if (pending) {
    debugLog("VERLAUF", "%s-Ziel geaendert; %u ausstehende Ereignisse verworfen",
             channel == EventLog::Ntfy ? "ntfy" : "Telegram", pending);
  }
}

void getTestMailStatus(bool &pending, String &result) {
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  pending = testMailPending;
  result = pending ? "RUNNING" : testMailResult;
  xSemaphoreGive(stateMutex);
}

TelemetrySnapshot captureTelemetryLocked(const Config &cfg) {
  TelemetrySnapshot s;
  s.mailPending = mailQueue.size();
  s.mailFailed = failedMailCount;
  s.mailRejected = rejectedMailCount;
  s.mailError = lastMailError;
  EventLog::forwardStats(EventLog::Ntfy, s.ntfyPending, s.ntfyFailed, s.ntfyRejected);
  s.ntfyError = lastHistoryError[EventLog::Ntfy];
  EventLog::forwardStats(EventLog::Telegram, s.tgPending, s.tgFailed, s.tgRejected);
  s.tgError = lastHistoryError[EventLog::Telegram];
  s.faceScans = faceScanCount.load();
  s.facePaused = faceDetectPaused.load();
  s.faceHits = faceTriggerCount;
  s.faceLast = lastFaceCount;
  uint32_t nowMs = static_cast<uint32_t>(millis());
  s.faceLastAgoS = hasTriggeredFace ? (static_cast<uint32_t>(nowMs - lastFaceTriggerMs) / 1000UL) : 0;
  s.faceCooldownActive = hasTriggeredFace &&
      static_cast<uint32_t>(nowMs - lastFaceTriggerMs) < static_cast<uint32_t>(cfg.face_detect_cooldown_s) * 1000UL;
  return s;
}

}  // namespace WebWorkers
