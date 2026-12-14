#include "Trigger.h"
#include "Mailer.h"
#include "WebUI.h" // Für den Zugriff auf die Mail-Task-Funktion
#include "DebugLog.h"
#include "EventLog.h"
#include <Arduino.h>
#include <atomic>
#include <stdio.h>
#include <string.h>

int Trigger::pinSet;
int Trigger::pinReset;
int Trigger::pinIn3;
int Trigger::pinOut;
bool Trigger::lastSet;
bool Trigger::lastReset;
bool Trigger::lastIn3;
bool Trigger::outputActive = false;
unsigned long Trigger::lastBlinkTime = 0;
bool Trigger::blinkState = false;

// Variablen für Entprellung (File-Scope)
static unsigned long lastDebounceTimeSet = 0;
static unsigned long lastDebounceTimeReset = 0;
static unsigned long lastDebounceTimeIn3 = 0;
static bool lastReadingSet = HIGH;
static bool lastReadingReset = HIGH;
static bool lastReadingIn3 = HIGH;
static bool lastWrittenOut = LOW;
static std::atomic<bool> resetOutputRequested{false};
static std::atomic<bool> testOutputRequested{false};
static std::atomic<bool> toggleOutputRequested{false};
static std::atomic<bool> alarmOutputRequested{false};
static bool testPulseActive = false;
static unsigned long testPulseStartMs = 0;
static const unsigned long testPulseDurationMs = 5000;
static const unsigned long debounceDelay = 50; // 50ms Entprellzeit

static char in2NameBuf[48] = "Türe";
static char in3NameBuf[48] = "Fenster";
#if defined(ESP_PLATFORM)
static portMUX_TYPE nameLock = portMUX_INITIALIZER_UNLOCKED;
#endif

static void copyNameSafe(char *dst, size_t cap, const String &src, const char *fallback) {
  const char *p = src.length() > 0 ? src.c_str() : fallback;
  snprintf(dst, cap, "%s", p);
}

void Trigger::setInputNames(const String &in2Name, const String &in3Name) {
#if defined(ESP_PLATFORM)
  portENTER_CRITICAL(&nameLock);
#endif
  copyNameSafe(in2NameBuf, sizeof(in2NameBuf), in2Name, "Eingang 2");
  copyNameSafe(in3NameBuf, sizeof(in3NameBuf), in3Name, "Eingang 3");
#if defined(ESP_PLATFORM)
  portEXIT_CRITICAL(&nameLock);
#endif
}

static void getInputNames(char *in2Out, size_t in2Cap, char *in3Out, size_t in3Cap) {
#if defined(ESP_PLATFORM)
  portENTER_CRITICAL(&nameLock);
#endif
  snprintf(in2Out, in2Cap, "%s", in2NameBuf);
  snprintf(in3Out, in3Cap, "%s", in3NameBuf);
#if defined(ESP_PLATFORM)
  portEXIT_CRITICAL(&nameLock);
#endif
}

void Trigger::begin(const Config &cfg) {
  pinReset = cfg.trigger_reset_pin;
  pinSet   = cfg.trigger_set_pin;
  pinIn3   = cfg.trigger_in3_pin;
  pinOut   = cfg.output_pin;

  setInputNames(cfg.trigger_in2_name, cfg.trigger_in3_name);

  if (pinReset >= 0) pinMode(pinReset, cfg.trigger_reset_active_high ? INPUT_PULLDOWN : INPUT_PULLUP);
  if (pinSet >= 0)   pinMode(pinSet, cfg.trigger_set_active_high ? INPUT_PULLDOWN : INPUT_PULLUP);
  if (pinIn3 >= 0)   pinMode(pinIn3, cfg.trigger_in3_active_high ? INPUT_PULLDOWN : INPUT_PULLUP);
  if (pinOut >= 0 && pinOut != cfg.status_led_pin) {
    digitalWrite(pinOut, LOW);
    pinMode(pinOut, OUTPUT);
  }

  lastReset = (pinReset >= 0) ? digitalRead(pinReset) : HIGH;
  lastSet   = (pinSet   >= 0) ? digitalRead(pinSet)   : HIGH;
  lastIn3   = (pinIn3   >= 0) ? digitalRead(pinIn3)   : HIGH;

  // Initialzustand für Entprellung
  unsigned long now = millis();
  lastDebounceTimeReset = now;
  lastDebounceTimeSet = now;
  lastDebounceTimeIn3 = now;
  lastReadingReset = lastReset;
  lastReadingSet = lastSet;
  lastReadingIn3 = lastIn3;
  blinkState = false;
  lastBlinkTime = now;
  lastWrittenOut = LOW;
  resetOutputRequested.store(false);
  testOutputRequested.store(false);
  toggleOutputRequested.store(false);
  alarmOutputRequested.store(false);
  testPulseActive = false;
  testPulseStartMs = 0;
  outputActive = (pinOut >= 0) ? (digitalRead(pinOut) == HIGH) : false;
  debugLog("TRIGGER", "Initialisiert: IN1(Reset) GPIO=%d (aktiv %s, Pegel=%d), IN2 GPIO=%d (aktiv %s, Pegel=%d), IN3 GPIO=%d (aktiv %s, Pegel=%d), Ausgang GPIO=%d, Blinken=%s",
           pinReset, cfg.trigger_reset_active_high ? "HIGH" : "LOW", pinReset >= 0 ? lastReset : -1,
           pinSet, cfg.trigger_set_active_high ? "HIGH" : "LOW", pinSet >= 0 ? lastSet : -1,
           pinIn3, cfg.trigger_in3_active_high ? "HIGH" : "LOW", pinIn3 >= 0 ? lastIn3 : -1,
           pinOut, cfg.output_blink ? "an" : "aus");
}

void Trigger::resetOutput() {
  resetOutputRequested.store(true);
}

void Trigger::testOutput() {
  testOutputRequested.store(true);
}

void Trigger::toggleOutput() {
  toggleOutputRequested.store(true);
}

void Trigger::activateAlarm() {
  alarmOutputRequested.store(true);
}

static void handleAlarmInput(int pin, bool activeHigh, bool &lastStable, bool &lastReading,
                             unsigned long &lastDebounceMs, unsigned long now,
                             const char *inId, const char *name,
                             bool &outActive, int outPin) {
  if (pin < 0) return;
  bool reading = digitalRead(pin);
  bool activeState = activeHigh ? HIGH : LOW;

  if (reading != lastReading) {
    lastDebounceMs = now;
  }
  lastReading = reading;

  if ((now - lastDebounceMs) > debounceDelay) {
    if (reading != lastStable) {
      lastStable = reading;
      debugLog("TRIGGER", "%s (%s) GPIO=%d: %s (Pegel=%d)", inId, name, pin,
               reading == activeState ? "aktiv" : "inaktiv", reading);
      EventLog::add(EventLog::Info, "Trigger", "Eingang %s (%s, GPIO %d): %s, Pegel %s",
                    inId, name, pin, reading == activeState ? "aktiv" : "inaktiv",
                    reading ? "HIGH" : "LOW");
      if (reading == activeState) {
        if (!outActive) debugLog("AUSGANG", "Logischer Zustand aktiv; GPIO=%d", outPin);
        testPulseActive = false;
        outActive = true;
        String msg = String(name) + " (" + inId + ") ausgelöst";
        WebUI::startMailTask(msg);
      }
    }
  }
}

void Trigger::loop(const Config &cfg) {
  unsigned long now = millis();

  if (resetOutputRequested.exchange(false)) {
    outputActive = false;
    blinkState = false;
    testPulseActive = false;
    debugLog("AUSGANG", "Manuell auf den Initialzustand zurückgesetzt; GPIO=%d", pinOut);
    EventLog::add(EventLog::Info, "Ausgang", "Manuell auf den Initialzustand zurückgesetzt");
  }

  if (testOutputRequested.exchange(false)) {
    if (pinOut >= 0 && pinOut != cfg.status_led_pin) {
      outputActive = true;
      testPulseActive = true;
      testPulseStartMs = now;
      blinkState = true;
      lastBlinkTime = now;
      debugLog("AUSGANG", "Ausgangstest (5 s) gestartet; GPIO=%d", pinOut);
      EventLog::add(EventLog::Info, "Ausgang", "Ausgangstest (5 s) gestartet (GPIO %d)", pinOut);
    }
  }

  if (toggleOutputRequested.exchange(false)) {
    if (pinOut >= 0 && pinOut != cfg.status_led_pin) {
      testPulseActive = false;
      outputActive = !outputActive;
      blinkState = outputActive;
      lastBlinkTime = now;
      debugLog("AUSGANG", "Ausgang manuell %s; GPIO=%d",
               outputActive ? "eingeschaltet" : "ausgeschaltet", pinOut);
      EventLog::add(EventLog::Info, "Ausgang", "Ausgang manuell %s (GPIO %d)",
                    outputActive ? "eingeschaltet" : "ausgeschaltet", pinOut);
    }
  }

  if (alarmOutputRequested.exchange(false)) {
    testPulseActive = false;
    outputActive = true;
    lastBlinkTime = now;
  }

  if (testPulseActive && (now - testPulseStartMs) >= testPulseDurationMs) {
    testPulseActive = false;
    outputActive = false;
    blinkState = false;
    debugLog("AUSGANG", "Ausgangstest beendet; GPIO=%d", pinOut);
    EventLog::add(EventLog::Info, "Ausgang", "Ausgangstest beendet (GPIO %d)", pinOut);
  }

  char in2Name[48];
  char in3Name[48];
  getInputNames(in2Name, sizeof(in2Name), in3Name, sizeof(in3Name));

  // IN2 & IN3 (Alarm-Eingänge mit frei einstellbarem Namen)
  handleAlarmInput(pinSet, cfg.trigger_set_active_high, lastSet, lastReadingSet,
                   lastDebounceTimeSet, now, "IN2", in2Name, outputActive, pinOut);
  handleAlarmInput(pinIn3, cfg.trigger_in3_active_high, lastIn3, lastReadingIn3,
                   lastDebounceTimeIn3, now, "IN3", in3Name, outputActive, pinOut);

  // IN1 Rücksetzen (Debounced)
  if (pinReset >= 0) {
    bool reading = digitalRead(pinReset);
    bool activeState = cfg.trigger_reset_active_high ? HIGH : LOW;

    if (reading != lastReadingReset) {
      lastDebounceTimeReset = now;
    }
    lastReadingReset = reading;

    if ((now - lastDebounceTimeReset) > debounceDelay) {
      if (reading != lastReset) {
        lastReset = reading;
        debugLog("TRIGGER", "IN1 (Rücksetzen) GPIO=%d: %s (Pegel=%d)", pinReset,
                 reading == activeState ? "aktiv" : "inaktiv", reading);
        EventLog::add(EventLog::Info, "Trigger", "Eingang IN1 (Rücksetzen, GPIO %d): %s, Pegel %s",
                      pinReset, reading == activeState ? "aktiv" : "inaktiv", reading ? "HIGH" : "LOW");
        if (reading == activeState) {
          if (outputActive) debugLog("AUSGANG", "Logischer Zustand inaktiv; GPIO=%d", pinOut);
          testPulseActive = false;
          outputActive = false;
        }
      }
    }
  }

  // Ausgang steuern (Dauerlicht oder Blinken), nur bei Pegelaenderung schreiben
  if (pinOut >= 0 && pinOut != cfg.status_led_pin) {
    bool desiredOut = lastWrittenOut;
    if (outputActive) {
      if (cfg.output_blink) {
        if (now - lastBlinkTime >= 500) { // 500ms an, 500ms aus (1 Hz)
          lastBlinkTime = now;
          blinkState = !blinkState;
          desiredOut = blinkState;
        }
      } else {
        desiredOut = HIGH;
      }
    } else {
      desiredOut = LOW;
      blinkState = false;
    }
    if (desiredOut != lastWrittenOut) {
      lastWrittenOut = desiredOut;
      digitalWrite(pinOut, desiredOut);
    }
  }
}
