#pragma once

#include <stddef.h>
#include <stdint.h>

struct EventEntry {
  uint64_t ms;
  uint32_t seq;
  uint8_t level;
  char category[12];
  char message[128];
};

// Ringspeicher fester Groesse; aelteste Eintraege werden ueberschrieben.
// Nicht threadsicher: der Aufrufer sperrt den Zugriff.
template <size_t N>
class EventRing {
 public:
  void add(uint64_t ms, uint8_t level, const char *category, const char *message) {
    EventEntry &entry = entries[next];
    entry.seq = ++total_;
    entry.ms = ms;
    entry.level = level;
    copy(entry.category, sizeof(entry.category), category);
    copy(entry.message, sizeof(entry.message), message);
    next = (next + 1) % N;
    if (count < N) ++count;
  }

  size_t size() const { return count; }
  uint32_t total() const { return total_; }

  // index 0 ist der neueste Eintrag
  const EventEntry &fromNewest(size_t index) const {
    return entries[(next + N - 1 - index) % N];
  }

 private:
  static void copy(char *target, size_t capacity, const char *source) {
    size_t i = 0;
    if (source) {
      for (; i + 1 < capacity && source[i] != '\0'; ++i) target[i] = source[i];
    }
    target[i] = '\0';
  }

  EventEntry entries[N];
  size_t next = 0;
  size_t count = 0;
  uint32_t total_ = 0;
};
