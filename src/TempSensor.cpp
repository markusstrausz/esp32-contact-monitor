#include "TempSensor.h"
#include "DebugLog.h"
#include "EventLog.h"
#include "Trigger.h"
#include "WebUI.h"
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <math.h>
#include <stdio.h>

namespace {

enum class PollPhase { Idle, Converting };

SemaphoreHandle_t busMutex = nullptr;
portMUX_TYPE snapMux = portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE oneWireMux = portMUX_INITIALIZER_UNLOCKED;

TempMonitor monitor;
TempSnapshot currentSnap;
PollPhase pollPhase = PollPhase::Idle;
unsigned long lastCycleMs = 0;
unsigned long convertStartMs = 0;
bool firstPowerOnRead = true;

constexpr unsigned long kPollIntervalMs = 5000;
constexpr unsigned long kConvertWaitMs = 800;

void ensureMutex() {
  if (!busMutex) {
    busMutex = xSemaphoreCreateMutex();
  }
}

uint8_t dsCrc8(const uint8_t *data, size_t len) {
  uint8_t crc = 0;
  for (size_t i = 0; i < len; ++i) {
    uint8_t inbyte = data[i];
    for (uint8_t b = 0; b < 8; ++b) {
      uint8_t mix = (crc ^ inbyte) & 0x01;
      crc >>= 1;
      if (mix) crc ^= 0x8C;
      inbyte >>= 1;
    }
  }
  return crc;
}

bool owReset(int pin) {
  pinMode(pin, INPUT_PULLUP);
  delayMicroseconds(10);
  digitalWrite(pin, LOW);
  pinMode(pin, OUTPUT);
  delayMicroseconds(480);

  portENTER_CRITICAL(&oneWireMux);
  pinMode(pin, INPUT_PULLUP);
  delayMicroseconds(70);
  bool presence = (digitalRead(pin) == LOW);
  portEXIT_CRITICAL(&oneWireMux);

  delayMicroseconds(410);
  return presence;
}

void owWriteBit(int pin, uint8_t bitVal) {
  if (bitVal & 1) {
    portENTER_CRITICAL(&oneWireMux);
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
    delayMicroseconds(6);
    pinMode(pin, INPUT_PULLUP);
    portEXIT_CRITICAL(&oneWireMux);
    delayMicroseconds(64);
  } else {
    portENTER_CRITICAL(&oneWireMux);
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
    delayMicroseconds(60);
    pinMode(pin, INPUT_PULLUP);
    portEXIT_CRITICAL(&oneWireMux);
    delayMicroseconds(10);
  }
}

uint8_t owReadBit(int pin) {
  portENTER_CRITICAL(&oneWireMux);
  digitalWrite(pin, LOW);
  pinMode(pin, OUTPUT);
  delayMicroseconds(3);
  pinMode(pin, INPUT_PULLUP);
  delayMicroseconds(10);
  uint8_t r = digitalRead(pin) ? 1 : 0;
  portEXIT_CRITICAL(&oneWireMux);
  delayMicroseconds(53);
  return r;
}

void owWriteByte(int pin, uint8_t v) {
  for (uint8_t i = 0; i < 8; ++i) {
    owWriteBit(pin, (v >> i) & 1);
  }
}

uint8_t owReadByte(int pin) {
  uint8_t r = 0;
  for (uint8_t i = 0; i < 8; ++i) {
    if (owReadBit(pin)) r |= static_cast<uint8_t>(1U << i);
  }
  return r;
}

bool dsStartConversion(int pin) {
  if (pin < 0) return false;
  if (!owReset(pin)) return false;
  owWriteByte(pin, 0xCC); // Skip ROM (einzelner Sensor am Bus)
  owWriteByte(pin, 0x44); // Convert T
  return true;
}

bool dsReadScratchpad(int pin, float &outTempC) {
  if (pin < 0) return false;
  if (!owReset(pin)) return false;
  owWriteByte(pin, 0xCC);
  owWriteByte(pin, 0xBE); // Read Scratchpad

  uint8_t data[9];
  bool allZero = true;
  bool allFF = true;
  for (size_t i = 0; i < 9; ++i) {
    data[i] = owReadByte(pin);
    if (data[i] != 0x00) allZero = false;
    if (data[i] != 0xFF) allFF = false;
  }
  if (allZero || allFF) return false;
  if (dsCrc8(data, 8) != data[8]) return false;

  int16_t raw = static_cast<int16_t>((static_cast<uint16_t>(data[1]) << 8) | data[0]);
  // Genauigkeitsbits gemaess Aufloesung (Config Byte 4) maskieren
  uint8_t cfgBits = (data[4] & 0x60);
  if (cfgBits == 0x00) raw = raw & ~7;      // 9-bit
  else if (cfgBits == 0x20) raw = raw & ~3; // 10-bit
  else if (cfgBits == 0x40) raw = raw & ~1; // 11-bit

  float c = static_cast<float>(raw) / 16.0f;
  if (c < -55.0f || c > 125.0f) return false;
  if (firstPowerOnRead && raw == 0x0550) {
    // 85.0 °C Power-On-Reset-Wert direkt nach Einschalten ignorieren
    firstPowerOnRead = false;
    return false;
  }
  firstPowerOnRead = false;
  outTempC = c;
  return true;
}

void processSampleAndNotify(const Config &cfg, bool valid, float tempC, uint32_t nowMs) {
  uint32_t delayMs = static_cast<uint32_t>(cfg.temp_delay_s < 0 ? 0 : cfg.temp_delay_s) * 1000UL;
  TempTransition tr = monitor.update(
      cfg.temp_enabled, valid, tempC,
      cfg.temp_low_enabled, cfg.temp_low_c,
      cfg.temp_high_enabled, cfg.temp_high_c,
      cfg.temp_hyst_c, delayMs, nowMs);

  portENTER_CRITICAL(&snapMux);
  currentSnap.enabled = cfg.temp_enabled;
  currentSnap.pin = cfg.temp_pin;
  currentSnap.state = monitor.state();
  currentSnap.valid = monitor.hasValidTemp();
  currentSnap.tempC = monitor.hasValidTemp() ? monitor.lastValidTempC() : 0.0f;
  if (valid) currentSnap.lastUpdateMs = nowMs;
  portEXIT_CRITICAL(&snapMux);

  const char *label = cfg.temp_name.length() > 0 ? cfg.temp_name.c_str() : "Temperatur";

  if (tr.enteredError) {
    debugLog("TEMP", "DS18B20 (%s, GPIO=%d) antwortet nicht.", label, cfg.temp_pin);
    EventLog::add(EventLog::Error, "Temperatur", "DS18B20 (%s, GPIO %d) antwortet nicht", label, cfg.temp_pin);
  } else if (tr.recoveredFromError && valid) {
    debugLog("TEMP", "DS18B20 (%s) wieder erreichbar: %.1f C", label, tempC);
    EventLog::add(EventLog::Success, "Temperatur", "Sensor %s wieder verfuegbar: %.1f °C", label, tempC);
  }

  if (tr.triggerLowAlarm) {
    char msg[160];
    snprintf(msg, sizeof(msg), "%s: Frostalarm %.1f °C (<= %.1f °C)", label, tempC, cfg.temp_low_c);
    debugLog("TEMP", "%s", msg);
    EventLog::add(EventLog::Error, "Temperatur", "%s", msg);
    Trigger::activateAlarm();
    WebUI::startMailTask(String(msg));
  } else if (tr.triggerHighAlarm) {
    char msg[160];
    snprintf(msg, sizeof(msg), "%s: Uebertemperatur %.1f °C (>= %.1f °C)", label, tempC, cfg.temp_high_c);
    debugLog("TEMP", "%s", msg);
    EventLog::add(EventLog::Error, "Temperatur", "%s", msg);
    Trigger::activateAlarm();
    WebUI::startMailTask(String(msg));
  } else if (tr.cleared && valid) {
    char msg[160];
    snprintf(msg, sizeof(msg), "%s wieder im Normalbereich: %.1f °C", label, tempC);
    debugLog("TEMP", "%s", msg);
    EventLog::add(EventLog::Success, "Temperatur", "%s", msg);
  }
}

} // namespace

void TempSensor::begin(const Config &cfg) {
  ensureMutex();
  applyConfig(cfg);
}

void TempSensor::applyConfig(const Config &cfg) {
  ensureMutex();
  if (xSemaphoreTake(busMutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
    monitor.reset();
    pollPhase = PollPhase::Idle;
    lastCycleMs = 0;
    firstPowerOnRead = true;
    if (cfg.temp_enabled && cfg.temp_pin >= 0) {
      pinMode(cfg.temp_pin, INPUT_PULLUP);
    }
    portENTER_CRITICAL(&snapMux);
    currentSnap.enabled = cfg.temp_enabled;
    currentSnap.pin = cfg.temp_pin;
    currentSnap.valid = false;
    currentSnap.tempC = 0.0f;
    currentSnap.state = cfg.temp_enabled ? TempAlarmState::Init : TempAlarmState::Disabled;
    currentSnap.lastUpdateMs = 0;
    portEXIT_CRITICAL(&snapMux);
    xSemaphoreGive(busMutex);
  }
  if (cfg.temp_enabled) {
    debugLog("TEMP", "DS18B20 aktiviert: GPIO=%d, Min=%.1f C (%s), Max=%.1f C (%s), Hyst=%.1f C, Verzoegerung=%d s",
             cfg.temp_pin, cfg.temp_low_c, cfg.temp_low_enabled ? "an" : "aus",
             cfg.temp_high_c, cfg.temp_high_enabled ? "an" : "aus",
             cfg.temp_hyst_c, cfg.temp_delay_s);
  }
}

void TempSensor::loop(const Config &cfg) {
  if (!cfg.temp_enabled || cfg.temp_pin < 0) {
    portENTER_CRITICAL(&snapMux);
    bool wasEnabled = currentSnap.enabled;
    if (wasEnabled) {
      currentSnap.enabled = false;
      currentSnap.valid = false;
      currentSnap.state = TempAlarmState::Disabled;
      monitor.reset();
    }
    portEXIT_CRITICAL(&snapMux);
    return;
  }

  ensureMutex();
  unsigned long now = millis();

  if (pollPhase == PollPhase::Idle) {
    if (lastCycleMs != 0 && (now - lastCycleMs) < kPollIntervalMs) return;
    if (xSemaphoreTake(busMutex, 0) != pdTRUE) return;
    bool ok = dsStartConversion(cfg.temp_pin);
    lastCycleMs = now;
    if (ok) {
      pollPhase = PollPhase::Converting;
      convertStartMs = now;
      xSemaphoreGive(busMutex);
    } else {
      xSemaphoreGive(busMutex);
      processSampleAndNotify(cfg, false, NAN, static_cast<uint32_t>(now));
    }
    return;
  }

  if (pollPhase == PollPhase::Converting && (now - convertStartMs) >= kConvertWaitMs) {
    if (xSemaphoreTake(busMutex, 0) != pdTRUE) return;
    float c = NAN;
    bool ok = dsReadScratchpad(cfg.temp_pin, c);
    pollPhase = PollPhase::Idle;
    lastCycleMs = now;
    xSemaphoreGive(busMutex);
    processSampleAndNotify(cfg, ok, c, static_cast<uint32_t>(now));
  }
}

TempSnapshot TempSensor::snapshot() {
  portENTER_CRITICAL(&snapMux);
  TempSnapshot copy = currentSnap;
  portEXIT_CRITICAL(&snapMux);
  return copy;
}

TempSnapshot TempSensor::measureNow(const Config &cfg) {
  if (!cfg.temp_enabled || cfg.temp_pin < 0) {
    return snapshot();
  }
  ensureMutex();
  if (xSemaphoreTake(busMutex, pdMS_TO_TICKS(1500)) == pdTRUE) {
    float c = NAN;
    bool ok = false;
    if (dsStartConversion(cfg.temp_pin)) {
      vTaskDelay(pdMS_TO_TICKS(kConvertWaitMs));
      ok = dsReadScratchpad(cfg.temp_pin, c);
    }
    pollPhase = PollPhase::Idle;
    lastCycleMs = millis();
    processSampleAndNotify(cfg, ok, c, static_cast<uint32_t>(lastCycleMs));
    xSemaphoreGive(busMutex);
  }
  return snapshot();
}
