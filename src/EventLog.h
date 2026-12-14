#pragma once

#include <Arduino.h>
#include <stdint.h>
#include "EventForwardQueue.h"

namespace EventLog {

enum Level : uint8_t { Info = 0, Success = 1, Error = 2 };
enum ForwardChannel : uint8_t { Ntfy = 0, Telegram = 1 };

// Traegt ein Ereignis in den Ringspeicher (nur im RAM) ein.
void add(Level level, const char *category, const char *format, ...)
    __attribute__((format(printf, 3, 4)));

// JSON mit allen Eintraegen, neueste zuerst.
String toJson();

// Streamt das Verlaufs-JSON ohne grosse Heap-Allokationen.
bool writeJson(bool (*writeFn)(const char *data, size_t len, void *ctx), void *ctx);

// Registriert einen optionalen Callback bei neuen Eintraegen (wird ausserhalb des Locks aufgerufen).
void setNotifyCallback(void (*callback)());

// true, sobald die Systemuhr per NTP gestellt wurde.
bool clockSynchronized();

// Aktiviert die optionale Weiterleitung; bei Zielwechsel wird die Warteschlange geleert.
void configureForwarding(ForwardChannel channel, bool enabled, bool includeExisting = false);
bool nextForward(ForwardChannel channel, EventForwardQueue::Item &item, uint32_t now);
uint32_t forwardWaitMs(uint32_t now);
bool completeForward(ForwardChannel channel, uint32_t sequence, bool success, uint32_t now);
void forwardStats(ForwardChannel channel, unsigned int &pending, unsigned long &failed, unsigned long &rejected);

}  // namespace EventLog
