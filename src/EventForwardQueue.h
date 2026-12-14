#pragma once

#include "EventRing.h"

class EventForwardQueue {
 public:
  static constexpr unsigned int capacity = 8;
  static constexpr unsigned int maxAttempts = 3;
  static constexpr uint32_t retryDelayMs = 30000;

  void configure(bool enabled) {
    enabled_ = enabled;
    head_ = 0;
    count_ = 0;
    waiting_ = false;
  }

  bool enqueue(const EventEntry &entry) {
    if (!enabled_) return true;
    if (count_ == capacity) {
      ++rejected_;
      return false;
    }
    items_[(head_ + count_) % capacity] = {entry, 0};
    ++count_;
    return true;
  }

  bool ready(uint32_t now) const {
    return count_ && (!waiting_ || uint32_t(now - failedAt_) >= retryDelayMs);
  }

  uint32_t waitMs(uint32_t now) const {
    if (count_ == 0) return UINT32_MAX;
    if (!waiting_) return 0;
    uint32_t elapsed = uint32_t(now - failedAt_);
    return elapsed >= retryDelayMs ? 0 : (retryDelayMs - elapsed);
  }

  struct Item {
    EventEntry entry;
    unsigned int attempts;
  };

  const Item &front() const { return items_[head_]; }
  unsigned int size() const { return count_; }
  unsigned long rejected() const { return rejected_; }
  unsigned long failed() const { return failed_; }

  bool complete(uint32_t sequence, bool success, uint32_t now) {
    if (!count_ || items_[head_].entry.seq != sequence) return false;
    Item &item = items_[head_];
    ++item.attempts;
    if (success || item.attempts >= maxAttempts) {
      if (!success) ++failed_;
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
  unsigned long rejected_ = 0;
  unsigned long failed_ = 0;
  bool enabled_ = false;
  bool waiting_ = false;
};
