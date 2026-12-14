#include "WebHttp.h"
#include "DebugLog.h"

#include <errno.h>
#include <limits.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace WebHttp {

const char *const kSessionCookieName = "esp_session";

void SessionStore::add(uint32_t tok) {
  if (!mutex_) return;
  xSemaphoreTake(mutex_, portMAX_DELAY);
  tokens_[nextSlot_] = tok;
  nextSlot_ = (nextSlot_ + 1) % kMaxSessions;
  xSemaphoreGive(mutex_);
}

bool SessionStore::extractToken(httpd_req_t *req, uint32_t &outTok) const {
  outTok = 0;
  size_t len = httpd_req_get_hdr_value_len(req, "Cookie");
  if (len == 0 || len > 1024) return false;

  char stackBuf[256];
  std::unique_ptr<char[]> heapBuf;
  char *cookie = stackBuf;
  if (len >= sizeof(stackBuf)) {
    heapBuf.reset(new (std::nothrow) char[len + 1]);
    if (!heapBuf) return false;
    cookie = heapBuf.get();
  }
  if (httpd_req_get_hdr_value_str(req, "Cookie", cookie, len + 1) != ESP_OK) return false;

  char prefix[24];
  int plen = snprintf(prefix, sizeof(prefix), "%s=", kSessionCookieName);
  if (plen <= 0) return false;
  const char *p = cookie;
  while ((p = strstr(p, prefix)) != nullptr) {
    bool startOk = (p == cookie) || (p[-1] == ';' || p[-1] == ' ');
    if (startOk) {
      const char *valStart = p + plen;
      char *end = nullptr;
      unsigned long parsed = strtoul(valStart, &end, 10);
      if (end != valStart && (*end == '\0' || *end == ';' || *end == ' ') && parsed > 0) {
        outTok = static_cast<uint32_t>(parsed);
        return true;
      }
    }
    p += plen;
  }
  return false;
}

void SessionStore::clearAll() {
  if (!mutex_) return;
  xSemaphoreTake(mutex_, portMAX_DELAY);
  for (size_t i = 0; i < kMaxSessions; ++i) tokens_[i] = 0;
  nextSlot_ = 0;
  xSemaphoreGive(mutex_);
}

bool SessionStore::clearToken(uint32_t tok) {
  if (!mutex_ || tok == 0) return false;
  bool removed = false;
  xSemaphoreTake(mutex_, portMAX_DELAY);
  for (size_t i = 0; i < kMaxSessions; ++i) {
    if (tokens_[i] == tok) {
      tokens_[i] = 0;
      removed = true;
    }
  }
  xSemaphoreGive(mutex_);
  return removed;
}

bool SessionStore::isAuthenticated(httpd_req_t *req) const {
  if (!mutex_) return false;
  uint32_t tok = 0;
  if (!extractToken(req, tok) || tok == 0) return false;
  bool valid = false;
  xSemaphoreTake(mutex_, portMAX_DELAY);
  for (size_t i = 0; i < kMaxSessions; ++i) {
    if (tokens_[i] == tok) {
      valid = true;
      break;
    }
  }
  xSemaphoreGive(mutex_);
  return valid;
}

const char *FormData::find(const char *key) const {
  for (size_t i = 0; i < count; ++i) {
    if (strcmp(fields[i].key, key) == 0) return fields[i].val;
  }
  return nullptr;
}

String FormData::fieldString(const char *key) const {
  const char *v = find(key);
  return v ? String(v) : String();
}

bool getHeaderBuf(httpd_req_t *req, const char *name, char *buf, size_t cap) {
  if (!buf || cap == 0) return false;
  buf[0] = '\0';
  size_t len = httpd_req_get_hdr_value_len(req, name);
  if (len == 0 || len >= cap) return false;
  return httpd_req_get_hdr_value_str(req, name, buf, cap) == ESP_OK;
}

bool readRequestBody(httpd_req_t *req, char *body) {
  size_t remaining = req->content_len;
  if (remaining > kMaxFormBody) {
    debugLog("WEB", "Anfrage abgebrochen: Body zu gross (%u Bytes).",
             static_cast<unsigned>(remaining));
    return false;
  }
  uint32_t started = static_cast<uint32_t>(millis());
  char buf[256];
  while (remaining > 0) {
    if (static_cast<uint32_t>(millis() - started) >= kBodyReadTimeoutMs) {
      debugLog("WEB", "Anfrage abgebrochen: Body nicht rechtzeitig empfangen.");
      return false;
    }
    size_t toRead = body ? remaining : (remaining < sizeof(buf) ? remaining : sizeof(buf));
    int r = httpd_req_recv(req, body ? body : buf, toRead);
    if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
    if (r <= 0) {
      debugLog("WEB", "Anfrage abgebrochen: Body-Empfang fehlgeschlagen (%d).", r);
      return false;
    }
    if (body) body += r;
    remaining -= static_cast<size_t>(r);
  }
  return true;
}

bool discardRequestBody(httpd_req_t *req) {
  return readRequestBody(req, nullptr);
}

static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static char *urlDecodeInPlace(char *buf, size_t len, size_t maxOut) {
  size_t r = 0;
  size_t w = 0;
  while (r < len && w < maxOut) {
    if (buf[r] == '+') {
      buf[w++] = ' ';
      ++r;
    } else if (buf[r] == '%' && r + 2 < len) {
      int hi = hexVal(buf[r + 1]);
      int lo = hexVal(buf[r + 2]);
      if (hi >= 0 && lo >= 0) {
        buf[w++] = static_cast<char>((hi << 4) | lo);
        r += 3;
      } else {
        buf[w++] = buf[r++];
      }
    } else {
      buf[w++] = buf[r++];
    }
  }
  buf[w] = '\0';
  return buf;
}

bool parseForm(httpd_req_t *req, FormData &form) {
  constexpr size_t kMaxFieldValue = 4200;

  char contentType[96];
  if (!getHeaderBuf(req, "Content-Type", contentType, sizeof(contentType))) {
    debugLog("WEB", "Formular abgebrochen: fehlender oder zu langer Content-Type.");
    return false;
  }
  char *semicolon = strchr(contentType, ';');
  if (semicolon) *semicolon = '\0';
  if (strcmp(contentType, "application/x-www-form-urlencoded") != 0 ||
      req->content_len == 0 || req->content_len > kMaxFormBody) {
    debugLog("WEB", "Formular abgelehnt: ungueltiger Inhaltstyp oder Body-Laenge (%u Bytes).",
             static_cast<unsigned>(req->content_len));
    return false;
  }

  size_t bodyLen = req->content_len;
  char *body = form.stackBuf;
  if (bodyLen >= sizeof(form.stackBuf)) {
    form.heapBuf.reset(new (std::nothrow) char[bodyLen + 1]);
    if (!form.heapBuf) return false;
    body = form.heapBuf.get();
  }
  if (!readRequestBody(req, body)) return false;
  body[bodyLen] = '\0';

  size_t pos = 0;
  form.count = 0;
  while (pos < bodyLen) {
    char *ampPtr = static_cast<char *>(memchr(body + pos, '&', bodyLen - pos));
    size_t amp = ampPtr ? static_cast<size_t>(ampPtr - body) : bodyLen;
    char *eqPtr = static_cast<char *>(memchr(body + pos, '=', amp - pos));
    if (eqPtr) {
      size_t eq = static_cast<size_t>(eqPtr - body);
      const char *key = urlDecodeInPlace(body + pos, eq - pos, 128);
      const char *val = urlDecodeInPlace(body + eq + 1, amp - (eq + 1), kMaxFieldValue);
      bool updated = false;
      for (size_t i = 0; i < form.count; ++i) {
        if (strcmp(form.fields[i].key, key) == 0) {
          form.fields[i].val = val;
          updated = true;
          break;
        }
      }
      if (!updated) {
        if (form.count >= FormData::kMaxFields) break;
        form.fields[form.count++] = {key, val};
      }
    }
    pos = amp + 1;
  }
  return true;
}

bool parseInteger(const char *value, int &result) {
  if (!value || value[0] == '\0') return false;
  errno = 0;
  char *end = nullptr;
  long number = strtol(value, &end, 10);
  if (errno == ERANGE || end == value || *end != '\0' ||
      number < INT_MIN || number > INT_MAX) return false;
  result = static_cast<int>(number);
  return true;
}

bool ChunkWriter::flush() {
  if (aborted) return false;
  if (used == 0) return true;
  if (httpd_resp_send_chunk(req, buf, static_cast<ssize_t>(used)) != ESP_OK) {
    debugLog("HTTPS", "Antwort abgebrochen nach %u Bytes; freier Heap=%lu, groesster Block=%lu",
             static_cast<unsigned>(totalSent),
             static_cast<unsigned long>(ESP.getFreeHeap()),
             static_cast<unsigned long>(ESP.getMaxAllocHeap()));
    aborted = true;
    return false;
  }
  totalSent += used;
  used = 0;
  return true;
}

bool ChunkWriter::finish() {
  if (!flush()) return false;
  if (httpd_resp_send_chunk(req, nullptr, 0) != ESP_OK) {
    aborted = true;
    return false;
  }
  return true;
}

bool ChunkWriter::writeRaw(const char *data, size_t len) {
  if (aborted) return false;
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

bool ChunkWriter::writeInt(int v) {
  char num[16];
  int len = snprintf(num, sizeof(num), "%d", v);
  return len > 0 && writeRaw(num, static_cast<size_t>(len));
}

bool ChunkWriter::writeULong(unsigned long v) {
  char num[16];
  int len = snprintf(num, sizeof(num), "%lu", v);
  return len > 0 && writeRaw(num, static_cast<size_t>(len));
}

bool ChunkWriter::writeEscaped(const char *s) {
  const char *segStart = s;
  for (const char *p = s; *p != '\0'; ++p) {
    const char *esc = nullptr;
    switch (*p) {
      case '&': esc = "&amp;"; break;
      case '<': esc = "&lt;"; break;
      case '>': esc = "&gt;"; break;
      case '"': esc = "&quot;"; break;
      case '\'': esc = "&#39;"; break;
      default: break;
    }
    if (esc) {
      if (p > segStart && !writeRaw(segStart, static_cast<size_t>(p - segStart))) return false;
      if (!writeCStr(esc)) return false;
      segStart = p + 1;
    }
  }
  if (*segStart != '\0') return writeRaw(segStart, strlen(segStart));
  return true;
}

bool ChunkWriter::writeJsonEscaped(const char *s) {
  if (!s) return true;
  for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p != '\0'; ++p) {
    unsigned char c = *p;
    if (c == '"' || c == '\\') {
      char seq[2] = {'\\', static_cast<char>(c)};
      if (!writeRaw(seq, 2)) return false;
    } else if (c == '\n') {
      if (!writeRaw("\\n", 2)) return false;
    } else if (c == '\r') {
      if (!writeRaw("\\r", 2)) return false;
    } else if (c == '\t') {
      if (!writeRaw("\\t", 2)) return false;
    } else if (c < 0x20) {
      char esc[7];
      int len = snprintf(esc, sizeof(esc), "\\u%04x", static_cast<unsigned>(c));
      if (len <= 0 || !writeRaw(esc, static_cast<size_t>(len))) return false;
    } else {
      char ch = static_cast<char>(c);
      if (!writeRaw(&ch, 1)) return false;
    }
  }
  return true;
}

esp_err_t sendBytes(httpd_req_t *req, const char *status, const char *contentType,
                    const char *data, size_t len) {
  httpd_resp_set_status(req, status);
  httpd_resp_set_type(req, contentType);
  httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache, no-store, must-revalidate");
  if (httpd_resp_send(req, data, static_cast<ssize_t>(len)) != ESP_OK) {
    debugLog("HTTPS", "Antwort abgebrochen (%u Bytes); freier Heap=%lu, groesster Block=%lu",
             static_cast<unsigned>(len),
             static_cast<unsigned long>(ESP.getFreeHeap()),
             static_cast<unsigned long>(ESP.getMaxAllocHeap()));
    return ESP_FAIL;
  }
  return ESP_OK;
}

esp_err_t sendText(httpd_req_t *req, const char *status, const char *contentType, const char *body) {
  return sendBytes(req, status, contentType, body, strlen(body));
}

esp_err_t sendText(httpd_req_t *req, const char *status, const char *contentType, const String &body) {
  return sendBytes(req, status, contentType, body.c_str(), body.length());
}

esp_err_t sendTemplate(httpd_req_t *req, const char *status, const char *tpl,
                       TemplateResolver resolver, void *ctx) {
  httpd_resp_set_status(req, status);
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache, no-store, must-revalidate");

  ChunkWriter writer(req);
  const char *p = tpl;
  while (*p != '\0') {
    const char *pct = strchr(p, '%');
    if (!pct) {
      writer.writeCStr(p);
      break;
    }
    if (pct > p && !writer.writeRaw(p, static_cast<size_t>(pct - p))) return ESP_FAIL;
    const char *end = nullptr;
    for (const char *q = pct + 1; *q != '\0' && (q - pct) <= 32; ++q) {
      if (*q == '%') {
        end = q;
        break;
      }
      if (!((*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9') || *q == '_')) break;
    }
    if (end && end > pct + 1 && resolver(pct + 1, static_cast<size_t>(end - (pct + 1)), writer, ctx)) {
      if (writer.aborted) return ESP_FAIL;
      p = end + 1;
    } else {
      if (!writer.writeRaw("%", 1)) return ESP_FAIL;
      p = pct + 1;
    }
  }
  return writer.finish() ? ESP_OK : ESP_FAIL;
}

}  // namespace WebHttp
