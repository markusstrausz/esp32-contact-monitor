#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum class TelegramBotCommand { None, Photo, Status, Temperature, Help };

struct TelegramPollResult {
  bool ok = false;
  int64_t nextOffset = 0;
  TelegramBotCommand command = TelegramBotCommand::None;
};

inline bool equalsIgnoreCaseAscii(const char *a, const char *b) {
  if (!a || !b) return false;
  while (*a && *b) {
    if (tolower(static_cast<unsigned char>(*a)) != tolower(static_cast<unsigned char>(*b))) {
      return false;
    }
    ++a;
    ++b;
  }
  return *a == '\0' && *b == '\0';
}

inline TelegramBotCommand classifyTelegramCommand(const char *raw) {
  if (!raw) return TelegramBotCommand::None;
  char buf[40];
  size_t out = 0;
  bool inSpace = true;
  for (const char *p = raw; *p != '\0' && out + 1 < sizeof(buf); ++p) {
    unsigned char c = static_cast<unsigned char>(*p);
    if (isspace(c)) {
      if (!inSpace && out + 1 < sizeof(buf)) {
        buf[out++] = ' ';
        inSpace = true;
      }
    } else {
      buf[out++] = static_cast<char>(tolower(c));
      inSpace = false;
    }
  }
  while (out > 0 && buf[out - 1] == ' ') --out;
  buf[out] = '\0';
  if (out == 0) return TelegramBotCommand::None;

  if (buf[0] == '/') {
    char *space = strchr(buf, ' ');
    char *at = strchr(buf, '@');
    if (at && (!space || at < space)) {
      *at = '\0';
    }
  }

  if (strcmp(buf, "take photo") == 0 || strcmp(buf, "/photo") == 0 ||
      strcmp(buf, "photo") == 0 || strcmp(buf, "/foto") == 0 ||
      strcmp(buf, "foto") == 0 || strcmp(buf, "/snap") == 0 ||
      strcmp(buf, "snap") == 0 || strcmp(buf, "/bild") == 0 ||
      strcmp(buf, "bild") == 0) {
    return TelegramBotCommand::Photo;
  }
  if (strcmp(buf, "/status") == 0 || strcmp(buf, "status") == 0) {
    return TelegramBotCommand::Status;
  }
  if (strcmp(buf, "/temp") == 0 || strcmp(buf, "temp") == 0 ||
      strcmp(buf, "/temperatur") == 0 || strcmp(buf, "temperatur") == 0 ||
      strcmp(buf, "/temperature") == 0 || strcmp(buf, "temperature") == 0 ||
      strcmp(buf, "get temp") == 0 || strcmp(buf, "/t") == 0) {
    return TelegramBotCommand::Temperature;
  }
  if (strcmp(buf, "/start") == 0 || strcmp(buf, "/help") == 0 ||
      strcmp(buf, "help") == 0 || strcmp(buf, "/hilfe") == 0 ||
      strcmp(buf, "hilfe") == 0) {
    return TelegramBotCommand::Help;
  }
  return TelegramBotCommand::None;
}

inline bool telegramChatMatches(const char *configuredChatId, JsonVariantConst chat) {
  if (!configuredChatId || configuredChatId[0] == '\0' || chat.isNull()) return false;
  if (configuredChatId[0] == '@') {
    const char *username = chat["username"].as<const char *>();
    return username && username[0] != '\0' && equalsIgnoreCaseAscii(configuredChatId + 1, username);
  }
  if (!chat["id"].is<int64_t>()) return false;
  char idBuf[24];
  snprintf(idBuf, sizeof(idBuf), "%lld", static_cast<long long>(chat["id"].as<int64_t>()));
  return strcmp(idBuf, configuredChatId) == 0;
}

inline TelegramPollResult parseTelegramUpdates(const String &response,
                                               const char *configuredChatId,
                                               int64_t currentOffset,
                                               int64_t minTimestamp = 0) {
  TelegramPollResult res;
  res.nextOffset = currentOffset;

  JsonDocument filter;
  filter["ok"] = true;
  JsonObject msgFilter = filter["result"][0]["message"].to<JsonObject>();
  filter["result"][0]["update_id"] = true;
  msgFilter["date"] = true;
  msgFilter["text"] = true;
  msgFilter["chat"]["id"] = true;
  msgFilter["chat"]["username"] = true;

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, response, DeserializationOption::Filter(filter));
  if (error || !doc["ok"].is<bool>() || !doc["ok"].as<bool>() || !doc["result"].is<JsonArrayConst>()) {
    return res;
  }
  res.ok = true;

  for (JsonVariantConst item : doc["result"].as<JsonArrayConst>()) {
    if (item["update_id"].is<int64_t>()) {
      int64_t uid = item["update_id"].as<int64_t>();
      if (uid + 1 > res.nextOffset) {
        res.nextOffset = uid + 1;
      }
    }
    JsonObjectConst msg = item["message"].as<JsonObjectConst>();
    if (msg.isNull() || !msg["text"].is<const char *>()) continue;
    if (!telegramChatMatches(configuredChatId, msg["chat"])) continue;

    int64_t msgDate = msg["date"].is<int64_t>() ? msg["date"].as<int64_t>() : 0;
    if (minTimestamp > 0 && msgDate > 0 && msgDate < minTimestamp) continue;

    TelegramBotCommand cmd = classifyTelegramCommand(msg["text"].as<const char *>());
    if (cmd != TelegramBotCommand::None) {
      res.command = cmd;
    }
  }
  return res;
}
