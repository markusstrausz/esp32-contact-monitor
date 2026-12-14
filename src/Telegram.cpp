#include "Telegram.h"
#include "TelegramResponse.h"
#include "HttpsTransport.h"
#include "DebugLog.h"
#include <stdio.h>

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <esp32-hal-log.h>
#include <time.h>

#if ARDUHAL_LOG_LEVEL >= ARDUHAL_LOG_LEVEL_DEBUG
#error "HTTPClient debug logging exposes Telegram bot tokens. Set CORE_DEBUG_LEVEL below 4."
#endif

namespace {
struct BoundedResponseStream : public Stream {
  static constexpr size_t kMaxBytes = 8192;
  String data;
  bool overflow = false;
  explicit BoundedResponseStream(int expectedSize) {
    if (expectedSize > 0 && expectedSize <= static_cast<int>(kMaxBytes)) {
      data.reserve(static_cast<size_t>(expectedSize));
    }
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  size_t write(uint8_t b) override { return write(&b, 1); }
  size_t write(const uint8_t *buf, size_t len) override {
    if (overflow || data.length() + len > kMaxBytes) {
      overflow = true;
      return 0;
    }
    return data.concat(reinterpret_cast<const char *>(buf), len) ? len : 0;
  }
};

class MultipartPhotoStream : public Stream {
 public:
  MultipartPhotoStream(const String &header, const uint8_t *img, size_t imgLen, const char *footer)
      : header_(header), img_(img), imgLen_(imgLen), footer_(footer), footerLen_(strlen(footer)) {}

  size_t totalLength() const {
    return header_.length() + imgLen_ + footerLen_;
  }

  int available() override {
    size_t rem = totalLength() - pos_;
    return rem > 0x7fffffff ? 0x7fffffff : static_cast<int>(rem);
  }

  int read() override {
    uint8_t b = 0;
    return readBytes(&b, 1) == 1 ? static_cast<int>(b) : -1;
  }

  int peek() override {
    if (pos_ < header_.length()) return static_cast<uint8_t>(header_[pos_]);
    size_t imgOff = pos_ - header_.length();
    if (imgOff < imgLen_) return img_[imgOff];
    size_t ftrOff = imgOff - imgLen_;
    if (ftrOff < footerLen_) return static_cast<uint8_t>(footer_[ftrOff]);
    return -1;
  }

  size_t readBytes(char *buffer, size_t length) override {
    return readBytes(reinterpret_cast<uint8_t *>(buffer), length);
  }

  size_t readBytes(uint8_t *buffer, size_t length) override {
    size_t copied = 0;
    while (copied < length && pos_ < totalLength()) {
      if (pos_ < header_.length()) {
        size_t avail = header_.length() - pos_;
        size_t n = (length - copied) < avail ? (length - copied) : avail;
        memcpy(buffer + copied, header_.c_str() + pos_, n);
        pos_ += n;
        copied += n;
      } else if (pos_ < header_.length() + imgLen_) {
        size_t imgOff = pos_ - header_.length();
        size_t avail = imgLen_ - imgOff;
        size_t n = (length - copied) < avail ? (length - copied) : avail;
        memcpy(buffer + copied, img_ + imgOff, n);
        pos_ += n;
        copied += n;
      } else {
        size_t ftrOff = pos_ - header_.length() - imgLen_;
        size_t avail = footerLen_ - ftrOff;
        size_t n = (length - copied) < avail ? (length - copied) : avail;
        memcpy(buffer + copied, footer_ + ftrOff, n);
        pos_ += n;
        copied += n;
      }
    }
    return copied;
  }

  size_t write(uint8_t) override { return 0; }
  size_t write(const uint8_t *, size_t) override { return 0; }

 private:
  const String &header_;
  const uint8_t *img_;
  size_t imgLen_;
  const char *footer_;
  size_t footerLen_;
  size_t pos_ = 0;
};
}  // namespace

static String sendTelegram(const Config &cfg, const String &message,
                           const uint8_t *imageData, size_t imageLen) {
  if (WiFi.status() != WL_CONNECTED) return "Telegram: keine WLAN-Verbindung";
  if (time(nullptr) < 1672531200) return "Telegram: Uhrzeit noch nicht synchronisiert";
  if (message.length() == 0 || message.length() > 4096) return "Telegram: Nachricht leer oder laenger als 4096 Bytes";

  bool withPhoto = (imageData != nullptr && imageLen > 0);
  WiFiClientSecure client;
  client.setHandshakeTimeout(10);
  HttpsTransport::setCaBundle(client);
  HTTPClient http;
  http.setTimeout(15000);
  http.setConnectTimeout(10000);
  http.setReuse(false);
  {
    String url;
    url.reserve(40 + cfg.telegram_token.length());
    url = "https://api.telegram.org/bot";
    url += cfg.telegram_token;
    url += withPhoto ? "/sendPhoto" : "/sendMessage";
    if (!http.begin(client, url)) return "Telegram: Verbindung konnte nicht initialisiert werden";
  }

  int code = 0;
  if (withPhoto) {
    static const char kBoundary[] = "----EspContactTg8f3a91c2";
    static const char kFooter[] = "\r\n------EspContactTg8f3a91c2--\r\n";
    String caption = message;
    if (caption.length() > 1024) {
      caption.remove(1021);
      caption += "...";
    }
    String header;
    header.reserve(256 + cfg.telegram_chat_id.length() + caption.length());
    header += "--";
    header += kBoundary;
    header += "\r\nContent-Disposition: form-data; name=\"chat_id\"\r\n\r\n";
    header += cfg.telegram_chat_id;
    header += "\r\n--";
    header += kBoundary;
    header += "\r\nContent-Disposition: form-data; name=\"caption\"\r\n\r\n";
    header += caption;
    header += "\r\n--";
    header += kBoundary;
    header += "\r\nContent-Disposition: form-data; name=\"photo\"; filename=\"alarm.jpg\"\r\nContent-Type: image/jpeg\r\n\r\n";

    String ct = String("multipart/form-data; boundary=") + kBoundary;
    http.addHeader("Content-Type", ct);
    MultipartPhotoStream stream(header, imageData, imageLen, kFooter);
    code = http.sendRequest("POST", &stream, stream.totalLength());
  } else {
    String body;
    {
      JsonDocument request;
      request["chat_id"] = cfg.telegram_chat_id;
      request["text"] = message;
      size_t bodyLen = measureJson(request);
      if (request.overflowed() || !body.reserve(bodyLen + 1) ||
          serializeJson(request, body) != bodyLen) {
        http.end();
        return "Telegram: Nachricht konnte nicht erstellt werden";
      }
    }
    http.addHeader("Content-Type", "application/json");
    code = http.POST(reinterpret_cast<uint8_t *>(const_cast<char *>(body.c_str())), body.length());
  }

  if (code != 200) {
    http.end();
    if (code < 0) return "Telegram: Verbindungsfehler (" + HTTPClient::errorToString(code) + ")";
    return "Telegram: HTTP-Status " + String(code);
  }
  int respSize = http.getSize();
  if (respSize > static_cast<int>(BoundedResponseStream::kMaxBytes)) {
    http.end();
    return "Telegram: Antwort zu gross";
  }
  BoundedResponseStream respStream(respSize);
  int streamRes = http.writeToStream(&respStream);
  http.end();
  if (streamRes < 0 || respStream.overflow)
    return "Telegram: ungueltige oder zu grosse API-Antwort";
  if (!telegramResponseOk(respStream.data))
    return "Telegram: ungueltige oder fehlgeschlagene API-Antwort";
  return "OK";
}

String Telegram::send(const Config &cfg, const String &message,
                      const uint8_t *imageData, size_t imageLen) {
  if (!HttpsTransport::lock()) return "Telegram: Versand nicht initialisiert";
  String result = sendTelegram(cfg, message, imageData, imageLen);
  HttpsTransport::unlock();
  return result;
}

TelegramBotCommand Telegram::pollCommand(const Config &cfg, int64_t &offset) {
  if (!cfg.telegram_enabled || !cfg.telegram_commands ||
      cfg.telegram_token.length() == 0 || cfg.telegram_chat_id.length() == 0) {
    return TelegramBotCommand::None;
  }
  if (WiFi.status() != WL_CONNECTED || time(nullptr) < 1672531200) {
    return TelegramBotCommand::None;
  }
  if (!HttpsTransport::lock()) return TelegramBotCommand::None;

  String responseBody;
  bool gotOk = false;
  {
    WiFiClientSecure client;
    client.setHandshakeTimeout(10);
    HttpsTransport::setCaBundle(client);
    HTTPClient http;
    http.setTimeout(8000);
    http.setConnectTimeout(6000);
    http.setReuse(false);
    String url;
    url.reserve(120 + cfg.telegram_token.length());
    url = "https://api.telegram.org/bot";
    url += cfg.telegram_token;
    url += "/getUpdates?timeout=0&limit=5&allowed_updates=%5B%22message%22%5D";
    if (offset > 0) {
      char offBuf[32];
      snprintf(offBuf, sizeof(offBuf), "&offset=%lld", static_cast<long long>(offset));
      url += offBuf;
    }
    if (http.begin(client, url)) {
      int code = http.GET();
      if (code == 200) {
        static bool pollReadyLogged = false;
        if (!pollReadyLogged) {
          pollReadyLogged = true;
          debugLog("TELEGRAM", "Bot-Befehlsabfrage bereit (getUpdates aktiv).");
        }
        int respSize = http.getSize();
        if (respSize <= static_cast<int>(BoundedResponseStream::kMaxBytes)) {
          BoundedResponseStream respStream(respSize);
          int streamRes = http.writeToStream(&respStream);
          if (streamRes >= 0 && !respStream.overflow) {
            responseBody = std::move(respStream.data);
            gotOk = true;
          }
        }
      }
      http.end();
    }
  }
  HttpsTransport::unlock();

  if (!gotOk || responseBody.length() == 0) return TelegramBotCommand::None;
  int64_t minTs = (offset == 0) ? (static_cast<int64_t>(time(nullptr)) - 120) : 0;
  TelegramPollResult res = parseTelegramUpdates(responseBody, cfg.telegram_chat_id.c_str(), offset, minTs);
  if (res.ok) offset = res.nextOffset;
  return res.command;
}
