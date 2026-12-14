#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace TimeUtil {

static constexpr int64_t kMinValidEpoch = 1672531200LL; // 2023-01-01T00:00:00Z
static constexpr int64_t kMaxValidEpoch = (sizeof(time_t) <= 4) ? 2147483647LL : 4102444800LL;

inline bool isValidEpoch(time_t epoch) {
  int64_t e = static_cast<int64_t>(epoch);
  return e >= kMinValidEpoch && e <= kMaxValidEpoch;
}

inline bool parseEpochSeconds(const char *str, time_t &outEpoch) {
  if (!str || str[0] == '\0') return false;
  char *end = nullptr;
  long long parsed = strtoll(str, &end, 10);
  if (end == str || *end != '\0') return false;
  if (parsed < kMinValidEpoch || parsed > kMaxValidEpoch) return false;
  outEpoch = static_cast<time_t>(parsed);
  return true;
}

inline bool parseLocalDateTime(const char *str, time_t &outEpoch) {
  if (!str || str[0] == '\0') return false;
  int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
  char sep = 0;
  int matched = sscanf(str, "%d-%d-%d%c%d:%d:%d", &year, &month, &day, &sep, &hour, &minute, &second);
  if (matched < 6 || (sep != 'T' && sep != ' ')) return false;
  if (matched == 6) second = 0;
  const int maxYear = (sizeof(time_t) <= 4) ? 2037 : 2099;
  if (year < 2023 || year > maxYear || month < 1 || month > 12 || day < 1 || day > 31 ||
      hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
    return false;
  }
  struct tm t = {};
  t.tm_year = year - 1900;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = second;
  t.tm_isdst = -1;
  time_t candidate = mktime(&t);
  if (candidate == static_cast<time_t>(-1) || !isValidEpoch(candidate)) return false;
  // Reject calendar rollovers like 2026-02-31.
  if (t.tm_year != year - 1900 || t.tm_mon != month - 1 || t.tm_mday != day) return false;
  outEpoch = candidate;
  return true;
}

inline bool formatLocalDateTime(time_t epoch, char *buf, size_t cap) {
  if (!buf || cap == 0 || !isValidEpoch(epoch)) {
    if (buf && cap > 0) buf[0] = '\0';
    return false;
  }
  struct tm localTm = {};
#if defined(_WIN32)
  if (localtime_s(&localTm, &epoch) != 0) return false;
#else
  if (!localtime_r(&epoch, &localTm)) return false;
#endif
  return strftime(buf, cap, "%Y-%m-%d %H:%M:%S", &localTm) > 0;
}

} // namespace TimeUtil
