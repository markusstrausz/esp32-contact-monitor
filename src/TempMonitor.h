#pragma once

#include <math.h>
#include <stdint.h>

enum class TempAlarmState {
  Disabled,
  Init,
  Normal,
  LowPending,
  LowAlarm,
  HighPending,
  HighAlarm,
  Error
};

struct TempTransition {
  bool triggerLowAlarm = false;
  bool triggerHighAlarm = false;
  bool cleared = false;
  bool enteredError = false;
  bool recoveredFromError = false;
};

class TempMonitor {
public:
  static constexpr int kErrorThreshold = 3;

  void reset() {
    state_ = TempAlarmState::Disabled;
    pendingSinceMs_ = 0;
    consecutiveErrors_ = 0;
    lastValidTempC_ = NAN;
    hasValidTemp_ = false;
  }

  TempAlarmState state() const { return state_; }
  int consecutiveErrors() const { return consecutiveErrors_; }
  bool hasValidTemp() const { return hasValidTemp_; }
  float lastValidTempC() const { return lastValidTempC_; }

  static const char *stateKey(TempAlarmState s) {
    switch (s) {
      case TempAlarmState::Disabled: return "disabled";
      case TempAlarmState::Init: return "init";
      case TempAlarmState::Normal: return "normal";
      case TempAlarmState::LowPending: return "low_pending";
      case TempAlarmState::LowAlarm: return "low_alarm";
      case TempAlarmState::HighPending: return "high_pending";
      case TempAlarmState::HighAlarm: return "high_alarm";
      case TempAlarmState::Error: return "error";
    }
    return "disabled";
  }

  static const char *stateLabel(TempAlarmState s) {
    switch (s) {
      case TempAlarmState::Disabled: return "Deaktiviert";
      case TempAlarmState::Init: return "Warte auf Messwert...";
      case TempAlarmState::Normal: return "Normal";
      case TempAlarmState::LowPending: return "Frost-Verzögerung läuft";
      case TempAlarmState::LowAlarm: return "Frostalarm";
      case TempAlarmState::HighPending: return "Hitze-Verzögerung läuft";
      case TempAlarmState::HighAlarm: return "Übertemperatur";
      case TempAlarmState::Error: return "Sensorfehler / nicht verbunden";
    }
    return "Deaktiviert";
  }

  TempTransition update(bool enabled, bool sampleValid, float tempC,
                        bool lowEnabled, float lowC,
                        bool highEnabled, float highC,
                        float hystC, uint32_t delayMs, uint32_t nowMs) {
    TempTransition tr;
    if (!enabled) {
      reset();
      return tr;
    }

    if (state_ == TempAlarmState::Disabled) {
      state_ = TempAlarmState::Init;
      consecutiveErrors_ = 0;
    }

    if (!sampleValid || !isfinite(tempC)) {
      if (consecutiveErrors_ < kErrorThreshold) {
        ++consecutiveErrors_;
      }
      if (consecutiveErrors_ >= kErrorThreshold && state_ != TempAlarmState::Error) {
        state_ = TempAlarmState::Error;
        pendingSinceMs_ = 0;
        tr.enteredError = true;
      }
      return tr;
    }

    if (state_ == TempAlarmState::Error) {
      tr.recoveredFromError = true;
      state_ = TempAlarmState::Init;
    }
    consecutiveErrors_ = 0;
    lastValidTempC_ = tempC;
    hasValidTemp_ = true;

    const float safeHyst = hystC > 0.0f ? hystC : 0.2f;
    const bool isLow = lowEnabled && tempC <= lowC;
    const bool isHigh = highEnabled && tempC >= highC;

    switch (state_) {
      case TempAlarmState::Disabled:
      case TempAlarmState::Error:
      case TempAlarmState::Init:
      case TempAlarmState::Normal:
        if (isLow) {
          if (delayMs == 0) {
            state_ = TempAlarmState::LowAlarm;
            tr.triggerLowAlarm = true;
          } else {
            state_ = TempAlarmState::LowPending;
            pendingSinceMs_ = nowMs;
          }
        } else if (isHigh) {
          if (delayMs == 0) {
            state_ = TempAlarmState::HighAlarm;
            tr.triggerHighAlarm = true;
          } else {
            state_ = TempAlarmState::HighPending;
            pendingSinceMs_ = nowMs;
          }
        } else {
          state_ = TempAlarmState::Normal;
        }
        break;

      case TempAlarmState::LowPending:
        if (isLow) {
          if (static_cast<uint32_t>(nowMs - pendingSinceMs_) >= delayMs) {
            state_ = TempAlarmState::LowAlarm;
            tr.triggerLowAlarm = true;
          }
        } else if (isHigh) {
          state_ = TempAlarmState::HighPending;
          pendingSinceMs_ = nowMs;
          if (delayMs == 0) {
            state_ = TempAlarmState::HighAlarm;
            tr.triggerHighAlarm = true;
          }
        } else {
          state_ = TempAlarmState::Normal;
          pendingSinceMs_ = 0;
        }
        break;

      case TempAlarmState::LowAlarm:
        if (isHigh) {
          if (delayMs == 0) {
            state_ = TempAlarmState::HighAlarm;
            tr.triggerHighAlarm = true;
          } else {
            state_ = TempAlarmState::HighPending;
            pendingSinceMs_ = nowMs;
          }
        } else if (!lowEnabled || tempC >= (lowC + safeHyst)) {
          state_ = TempAlarmState::Normal;
          pendingSinceMs_ = 0;
          tr.cleared = true;
        }
        break;

      case TempAlarmState::HighPending:
        if (isHigh) {
          if (static_cast<uint32_t>(nowMs - pendingSinceMs_) >= delayMs) {
            state_ = TempAlarmState::HighAlarm;
            tr.triggerHighAlarm = true;
          }
        } else if (isLow) {
          state_ = TempAlarmState::LowPending;
          pendingSinceMs_ = nowMs;
          if (delayMs == 0) {
            state_ = TempAlarmState::LowAlarm;
            tr.triggerLowAlarm = true;
          }
        } else {
          state_ = TempAlarmState::Normal;
          pendingSinceMs_ = 0;
        }
        break;

      case TempAlarmState::HighAlarm:
        if (isLow) {
          if (delayMs == 0) {
            state_ = TempAlarmState::LowAlarm;
            tr.triggerLowAlarm = true;
          } else {
            state_ = TempAlarmState::LowPending;
            pendingSinceMs_ = nowMs;
          }
        } else if (!highEnabled || tempC <= (highC - safeHyst)) {
          state_ = TempAlarmState::Normal;
          pendingSinceMs_ = 0;
          tr.cleared = true;
        }
        break;
    }

    return tr;
  }

private:
  TempAlarmState state_ = TempAlarmState::Disabled;
  uint32_t pendingSinceMs_ = 0;
  int consecutiveErrors_ = 0;
  float lastValidTempC_ = NAN;
  bool hasValidTemp_ = false;
};
