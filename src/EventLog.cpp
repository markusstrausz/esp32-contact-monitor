#include "EventLog.h"
#include "EventRing.h"
#include "DebugLog.h"

#include <esp_timer.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const size_t kCapacity = 64;
// Vor 2023 gilt die Systemzeit als nicht synchronisiert.
static const time_t kMinValidEpoch = 1672531200;

static EventRing<kCapacity> ring;
static EventForwardQueue forwardQueues[2];
static portMUX_TYPE ringLock = portMUX_INITIALIZER_UNLOCKED;
static void (*notifyCallback)() = nullptr;

namespace {
struct JsonStreamBuf {
  bool (*writeFn)(const char *, size_t, void *);
  void *ctx;
  char buf[512];
  size_t used = 0;
  bool failed = false;

  JsonStreamBuf(bool (*fn)(const char *, size_t, void *), void *c) : writeFn(fn), ctx(c) {}

  bool flush() {
    if (failed) return false;
    if (used > 0) {
      if (!writeFn(buf, used, ctx)) {
        failed = true;
        return false;
      }
      used = 0;
    }
    return true;
  }

  bool append(const char *data, size_t len) {
    if (failed) return false;
    while (len > 0) {
      size_t avail = sizeof(buf) - used;
      if (avail == 0) {
        if (!flush()) return false;
        avail = sizeof(buf);
      }
      size_t chunk = len < avail ? len : avail;
      memcpy(buf + used, data, chunk);
      used += chunk;
      data += chunk;
      len -= chunk;
    }
    return true;
  }

  bool appendStr(const char *s) { return append(s, strlen(s)); }

  bool appendChar(char c) {
    if (failed) return false;
    if (used == sizeof(buf) && !flush()) return false;
    buf[used++] = c;
    return true;
  }

  bool appendEscaped(const char *text) {
    for (; *text; ++text) {
      unsigned char c = static_cast<unsigned char>(*text);
      if (c == '"' || c == '\\') {
        if (!appendChar('\\') || !appendChar(static_cast<char>(c))) return false;
      } else if (c < 0x20) {
        if (!appendChar(' ')) return false;
      } else {
        if (!appendChar(static_cast<char>(c))) return false;
      }
    }
    return true;
  }
};
}  // namespace

void EventLog::setNotifyCallback(void (*callback)()) {
  notifyCallback = callback;
}

void EventLog::add(Level level, const char *category, const char *format, ...) {
  char message[sizeof(EventEntry::message)];
  va_list args;
  va_start(args, format);
  vsnprintf(message, sizeof(message), format, args);
  va_end(args);
  uint64_t ms = static_cast<uint64_t>(esp_timer_get_time() / 1000);
  portENTER_CRITICAL(&ringLock);
  ring.add(ms, level, category, message);
  const EventEntry &newest = ring.fromNewest(0);
  bool ntfyQueued = forwardQueues[Ntfy].enqueue(newest);
  bool telegramQueued = forwardQueues[Telegram].enqueue(newest);
  portEXIT_CRITICAL(&ringLock);
  if (!ntfyQueued) debugLog("VERLAUF", "ntfy-Warteschlange voll; Ereignis nicht vorgemerkt");
  if (!telegramQueued) debugLog("VERLAUF", "Telegram-Warteschlange voll; Ereignis nicht vorgemerkt");
  if (notifyCallback) notifyCallback();
}

void EventLog::configureForwarding(ForwardChannel channel, bool enabled, bool includeExisting) {
  portENTER_CRITICAL(&ringLock);
  EventForwardQueue &queue = forwardQueues[channel];
  queue.configure(enabled);
  if (enabled && includeExisting) {
    for (size_t i = ring.size(); i > 0; --i) queue.enqueue(ring.fromNewest(i - 1));
  }
  unsigned long rejected = queue.rejected();
  bool hasPending = queue.size() > 0;
  portEXIT_CRITICAL(&ringLock);
  if (includeExisting && rejected) debugLog("VERLAUF", "%s-Warteschlange voll; %lu Ereignisse abgelehnt",
                                            channel == Ntfy ? "ntfy" : "Telegram", rejected);
  if (hasPending && notifyCallback) notifyCallback();
}

bool EventLog::nextForward(ForwardChannel channel, EventForwardQueue::Item &item, uint32_t now) {
  portENTER_CRITICAL(&ringLock);
  bool ready = forwardQueues[channel].ready(now);
  if (ready) item = forwardQueues[channel].front();
  portEXIT_CRITICAL(&ringLock);
  return ready;
}

uint32_t EventLog::forwardWaitMs(uint32_t now) {
  portENTER_CRITICAL(&ringLock);
  uint32_t w0 = forwardQueues[Ntfy].waitMs(now);
  uint32_t w1 = forwardQueues[Telegram].waitMs(now);
  portEXIT_CRITICAL(&ringLock);
  return w0 < w1 ? w0 : w1;
}

bool EventLog::completeForward(ForwardChannel channel, uint32_t sequence, bool success, uint32_t now) {
  portENTER_CRITICAL(&ringLock);
  bool finished = forwardQueues[channel].complete(sequence, success, now);
  portEXIT_CRITICAL(&ringLock);
  return finished;
}

void EventLog::forwardStats(ForwardChannel channel, unsigned int &pending, unsigned long &failed, unsigned long &rejected) {
  portENTER_CRITICAL(&ringLock);
  pending = forwardQueues[channel].size();
  failed = forwardQueues[channel].failed();
  rejected = forwardQueues[channel].rejected();
  portEXIT_CRITICAL(&ringLock);
}

bool EventLog::writeJson(bool (*writeFn)(const char *data, size_t len, void *ctx), void *ctx) {
  if (!writeFn) return false;
  uint32_t total = 0;
  uint32_t maxSeq = 0;
  uint64_t nowMs = static_cast<uint64_t>(esp_timer_get_time() / 1000);
  portENTER_CRITICAL(&ringLock);
  size_t count = ring.size();
  total = ring.total();
  if (count > 0) maxSeq = ring.fromNewest(0).seq;
  portEXIT_CRITICAL(&ringLock);

  time_t nowEpoch = time(nullptr);
  bool clockValid = nowEpoch >= kMinValidEpoch;
  JsonStreamBuf stream{writeFn, ctx};
  char header[64];
  int hlen = snprintf(header, sizeof(header), "{\"now\":%lu,\"total\":%lu,\"events\":[",
                      static_cast<unsigned long>(clockValid ? nowEpoch : 0),
                      static_cast<unsigned long>(total));
  if (hlen <= 0 || !stream.append(header, static_cast<size_t>(hlen))) return false;

  bool first = true;
  constexpr size_t kBatch = 2;
  EventEntry batch[kBatch];
  size_t emitted = 0;
  while (emitted < count && maxSeq > 0) {
    size_t batchCount = 0;
    portENTER_CRITICAL(&ringLock);
    size_t currentSize = ring.size();
    for (size_t i = 0; i < currentSize && batchCount < kBatch; ++i) {
      const EventEntry &candidate = ring.fromNewest(i);
      if (candidate.seq <= maxSeq) {
        batch[batchCount++] = candidate;
      }
    }
    portEXIT_CRITICAL(&ringLock);

    if (batchCount == 0) break;
    uint32_t lastSeq = batch[batchCount - 1].seq;
    maxSeq = lastSeq > 0 ? lastSeq - 1 : 0;

    for (size_t i = 0; i < batchCount; ++i) {
      const EventEntry &e = batch[i];
      uint64_t ageSeconds = (nowMs >= e.ms ? nowMs - e.ms : 0) / 1000;
      unsigned long epoch = clockValid ? static_cast<unsigned long>(nowEpoch - ageSeconds) : 0;
      if (!first && !stream.appendChar(',')) return false;
      first = false;
      char prefix[96];
      int plen = snprintf(prefix, sizeof(prefix), "{\"i\":%lu,\"t\":%lu,\"u\":%lu,\"l\":%d,\"c\":\"",
                          static_cast<unsigned long>(e.seq), epoch,
                          static_cast<unsigned long>(e.ms / 1000),
                          static_cast<int>(e.level));
      if (plen <= 0 || !stream.append(prefix, static_cast<size_t>(plen))) return false;
      if (!stream.appendEscaped(e.category)) return false;
      if (!stream.appendStr("\",\"m\":\"")) return false;
      if (!stream.appendEscaped(e.message)) return false;
      if (!stream.appendStr("\"}")) return false;
      ++emitted;
    }
  }

  if (!stream.appendStr("]}")) return false;
  return stream.flush();
}

String EventLog::toJson() {
  String json;
  size_t count;
  portENTER_CRITICAL(&ringLock);
  count = ring.size();
  portEXIT_CRITICAL(&ringLock);
  if (!json.reserve(count * 128 + 64)) return "";
  auto appendToString = [](const char *data, size_t len, void *ctx) -> bool {
    String *out = static_cast<String *>(ctx);
    return out->concat(data, len);
  };
  if (!writeJson(appendToString, &json)) return "";
  return json;
}

bool EventLog::clockSynchronized() { return time(nullptr) >= kMinValidEpoch; }
