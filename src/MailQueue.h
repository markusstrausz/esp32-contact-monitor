#pragma once

#include <Arduino.h>
#include <stdint.h>

class MailQueue {
public:
  static constexpr unsigned int capacity = 16;
  static constexpr unsigned int maxAttempts = 3;
  static constexpr uint32_t retryDelayMs = 30000;

  enum Channel : uint8_t {
    ChannelMail = 1 << 0,
    ChannelNtfy = 1 << 1,
    ChannelTelegram = 1 << 2,
    ChannelAll = ChannelMail | ChannelNtfy | ChannelTelegram
  };

  struct Item {
    String eventType;
    bool testMail;
    uint8_t channels;
    uint8_t imageMode; // 0=config, 1=force image, 2=force no image
    unsigned int attempts;
    bool mailDone;
    bool ntfyDone;
    bool telegramDone;
  };

  bool enqueue(const String &eventType, bool testMail,
               uint8_t channels = ChannelAll, uint8_t imageMode = 0) {
    if (count_ == capacity) return false;
    unsigned int index = (head_ + count_) % capacity;
    items_[index] = {eventType, testMail, channels, imageMode, 0, false, false, false};
    ++count_;
    return true;
  }

  // Merkt sich erledigte Kanaele, damit eine Wiederholung nicht doppelt sendet.
  void markMailDone() { if (count_ > 0) items_[head_].mailDone = true; }
  void markNtfyDone() { if (count_ > 0) items_[head_].ntfyDone = true; }
  void markTelegramDone() { if (count_ > 0) items_[head_].telegramDone = true; }

  unsigned int size() const { return count_; }
  const Item &front() const { return items_[head_]; }

  bool ready(uint32_t now) const {
    return count_ > 0 && (!waiting_ || uint32_t(now - failedAt_) >= retryDelayMs);
  }

  uint32_t waitMs(uint32_t now) const {
    if (count_ == 0) return UINT32_MAX;
    if (!waiting_) return 0;
    uint32_t elapsed = uint32_t(now - failedAt_);
    return elapsed >= retryDelayMs ? 0 : (retryDelayMs - elapsed);
  }

  // Returns true if the item is removed, either on success or after the last attempt.
  bool complete(bool success, uint32_t now) {
    Item &item = items_[head_];
    ++item.attempts;
    if (success || item.attempts >= maxAttempts) {
      item.eventType = String();
      head_ = (head_ + 1) % capacity;
      --count_;
      waiting_ = false;
      return true;
    }
    failedAt_ = now;
    waiting_ = true;
    return false;
  }

private:
  Item items_[capacity]{};
  unsigned int head_ = 0;
  unsigned int count_ = 0;
  uint32_t failedAt_ = 0;
  bool waiting_ = false;
};
