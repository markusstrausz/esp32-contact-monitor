#pragma once

#include <Arduino.h>
#include <esp_http_server.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <memory>
#include <stddef.h>
#include <stdint.h>

namespace WebHttp {

extern const char *const kSessionCookieName;
constexpr size_t kMaxFormBody = 16384;
constexpr uint32_t kBodyReadTimeoutMs = 10000;

/** Thread-safe fixed-capacity ring of active HTTPS session tokens. */
class SessionStore {
 public:
  static constexpr size_t kMaxSessions = 4;

  void init(SemaphoreHandle_t mutex) { mutex_ = mutex; }
  void add(uint32_t tok);
  bool extractToken(httpd_req_t *req, uint32_t &outTok) const;
  void clearAll();
  bool clearToken(uint32_t tok);
  bool isAuthenticated(httpd_req_t *req) const;

 private:
  SemaphoreHandle_t mutex_ = nullptr;
  uint32_t tokens_[kMaxSessions] = {};
  size_t nextSlot_ = 0;
};

/** Parsed application/x-www-form-urlencoded key/value view backed by stack or heap memory. */
struct FormData {
  static constexpr size_t kMaxFields = 32;
  struct Field {
    const char *key;
    const char *val;
  };
  char stackBuf[512];
  std::unique_ptr<char[]> heapBuf;
  Field fields[kMaxFields]{};
  size_t count = 0;

  const char *find(const char *key) const;
  bool has(const char *key) const { return find(key) != nullptr; }
  String fieldString(const char *key) const;
};

/** Buffered HTTP chunk writer with HTML and JSON escaping helpers. */
struct ChunkWriter {
  httpd_req_t *req;
  char buf[512];
  size_t used = 0;
  size_t totalSent = 0;
  bool aborted = false;

  explicit ChunkWriter(httpd_req_t *r) : req(r) {}

  bool flush();
  bool finish();
  bool writeRaw(const char *data, size_t len);
  bool writeCStr(const char *s) { return writeRaw(s, strlen(s)); }
  bool writeInt(int v);
  bool writeULong(unsigned long v);
  bool writeEscaped(const char *s);
  bool writeJsonEscaped(const char *s);
};

using TemplateResolver = bool (*)(const char *key, size_t keyLen, ChunkWriter &writer, void *ctx);

bool getHeaderBuf(httpd_req_t *req, const char *name, char *buf, size_t cap);
bool readRequestBody(httpd_req_t *req, char *body);
bool discardRequestBody(httpd_req_t *req);
bool parseForm(httpd_req_t *req, FormData &form);
bool parseInteger(const char *value, int &result);

esp_err_t sendBytes(httpd_req_t *req, const char *status, const char *contentType,
                    const char *data, size_t len);
esp_err_t sendText(httpd_req_t *req, const char *status, const char *contentType, const char *body);
esp_err_t sendText(httpd_req_t *req, const char *status, const char *contentType, const String &body);
esp_err_t sendTemplate(httpd_req_t *req, const char *status, const char *tpl,
                       TemplateResolver resolver, void *ctx);

}  // namespace WebHttp
