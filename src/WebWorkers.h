#pragma once

#include "ConfigManager.h"
#include "EventLog.h"
#include "WebUI.h"

#include <Arduino.h>
#include <esp_http_server.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <stdint.h>

namespace WebWorkers {

/** Snapshot of queue, history-forward, and face-detection telemetry for /status. */
struct TelemetrySnapshot {
  unsigned int mailPending = 0;
  unsigned long mailFailed = 0;
  unsigned long mailRejected = 0;
  String mailError;
  unsigned int ntfyPending = 0;
  unsigned long ntfyFailed = 0;
  unsigned long ntfyRejected = 0;
  String ntfyError;
  unsigned int tgPending = 0;
  unsigned long tgFailed = 0;
  unsigned long tgRejected = 0;
  String tgError;
  unsigned long faceScans = 0;
  bool facePaused = false;
  unsigned long faceHits = 0;
  int faceLast = 0;
  unsigned long faceLastAgoS = 0;
  bool faceCooldownActive = false;
};

bool init(Config &cfg, SemaphoreHandle_t mutex, httpd_handle_t *httpsHandlePtr);
void notifyMailTask();
void notifyFaceTask();

WebUI::MailStartResult enqueueMail(const String &eventType, bool testMail,
                                   uint8_t channels, uint8_t imageMode);
bool isSendingMail();
void setOtaInProgress(bool active);
bool tryBeginOta();
void resetTelegramOffset();
void clearFaceTriggerHistory();
void onHistoryChannelChanged(EventLog::ForwardChannel channel, bool enabled);

void getTestMailStatus(bool &pending, String &result);
TelemetrySnapshot captureTelemetryLocked(const Config &cfg);

}  // namespace WebWorkers
