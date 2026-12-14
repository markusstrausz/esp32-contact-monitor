#pragma once

#include <stdint.h>

enum class WifiPowerTier : uint8_t {
  Max = 0,
  Medium = 1,
  Low = 2,
  Min = 3
};

class WifiPowerController {
 public:
  static constexpr uint32_t kInitialStableMs = 10000;
  static constexpr uint32_t kMinAdjustIntervalMs = 15000;
  static constexpr int kHysteresisDb = 4;

  WifiPowerTier currentTier() const { return tier_; }
  int smoothedRssi() const { return hasRssi_ ? (emaX16_ / 16) : 0; }
  bool hasSmoothedRssi() const { return hasRssi_; }

  // Returns true if the target TX power tier changed.
  bool update(bool autoPowerSave, bool staConnected, int rssi, int apClients, uint32_t nowMs) {
    if (!autoPowerSave || !staConnected || apClients > 0) {
      connectedSinceMs_ = 0;
      hasRssi_ = false;
      emaX16_ = 0;
      if (tier_ != WifiPowerTier::Max) {
        tier_ = WifiPowerTier::Max;
        lastAdjustMs_ = nowMs;
        return true;
      }
      return false;
    }

    if (connectedSinceMs_ == 0) {
      connectedSinceMs_ = nowMs;
    }

    if (rssi >= -110 && rssi <= -1) {
      if (!hasRssi_) {
        emaX16_ = rssi * 16;
        hasRssi_ = true;
      } else {
        emaX16_ += (rssi * 16 - emaX16_) / 4;
      }
    }

    if (!hasRssi_ || static_cast<uint32_t>(nowMs - connectedSinceMs_) < kInitialStableMs) {
      return false;
    }

    if (lastAdjustMs_ != 0 && static_cast<uint32_t>(nowMs - lastAdjustMs_) < kMinAdjustIntervalMs) {
      return false;
    }

    WifiPowerTier desired = computeDesiredTier(emaX16_ / 16, tier_);
    if (desired != tier_) {
      tier_ = desired;
      lastAdjustMs_ = nowMs;
      return true;
    }
    return false;
  }

  static const char *tierLabel(WifiPowerTier tier, bool isS3) {
    if (isS3) {
      switch (tier) {
        case WifiPowerTier::Max: return "19.5 dBm";
        case WifiPowerTier::Medium: return "13.0 dBm";
        case WifiPowerTier::Low: return "8.5 dBm";
        case WifiPowerTier::Min: return "5.0 dBm";
      }
    } else {
      switch (tier) {
        case WifiPowerTier::Max: return "8.5 dBm";
        case WifiPowerTier::Medium: return "7.0 dBm";
        case WifiPowerTier::Low: return "5.0 dBm";
        case WifiPowerTier::Min: return "2.0 dBm";
      }
    }
    return "";
  }

 private:
  static WifiPowerTier computeDesiredTier(int rssi, WifiPowerTier current) {
    // Downward thresholds (stronger signal -> lower TX power):
    //   Min:    rssi >= -50 dBm
    //   Low:    rssi >= -60 dBm
    //   Medium: rssi >= -72 dBm
    //   Max:    rssi <  -72 dBm
    // Upward thresholds include kHysteresisDb (4 dB) to prevent oscillation.
    WifiPowerTier candidate = WifiPowerTier::Max;
    if (rssi >= -50) candidate = WifiPowerTier::Min;
    else if (rssi >= -60) candidate = WifiPowerTier::Low;
    else if (rssi >= -72) candidate = WifiPowerTier::Medium;

    if (static_cast<uint8_t>(candidate) >= static_cast<uint8_t>(current)) {
      return candidate;
    }

    // Stepping back UP to higher TX power: enforce hysteresis against current tier's entry threshold.
    switch (current) {
      case WifiPowerTier::Min:
        if (rssi >= -50 - kHysteresisDb) return WifiPowerTier::Min;
        if (rssi >= -60 - kHysteresisDb) return WifiPowerTier::Low;
        if (rssi >= -72 - kHysteresisDb) return WifiPowerTier::Medium;
        return WifiPowerTier::Max;
      case WifiPowerTier::Low:
        if (rssi >= -60 - kHysteresisDb) return WifiPowerTier::Low;
        if (rssi >= -72 - kHysteresisDb) return WifiPowerTier::Medium;
        return WifiPowerTier::Max;
      case WifiPowerTier::Medium:
        if (rssi >= -72 - kHysteresisDb) return WifiPowerTier::Medium;
        return WifiPowerTier::Max;
      case WifiPowerTier::Max:
        return WifiPowerTier::Max;
    }
    return WifiPowerTier::Max;
  }

  WifiPowerTier tier_ = WifiPowerTier::Max;
  uint32_t connectedSinceMs_ = 0;
  uint32_t lastAdjustMs_ = 0;
  int32_t emaX16_ = 0;
  bool hasRssi_ = false;
};
