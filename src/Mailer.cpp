#include "Mailer.h"
#include "DebugLog.h"
#include "HttpsTransport.h"

#include <WiFi.h>
#include <lwip/sockets.h>
#include <mbedtls/base64.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <memory>
#include <new>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace {
struct TransportGuard {
  bool locked;
  TransportGuard() : locked(HttpsTransport::begin() && HttpsTransport::lock()) {}
  ~TransportGuard() {
    if (locked) HttpsTransport::unlock();
  }
};

inline bool isRecipientSeparator(char c) {
  return c == ',' || c == ';' || c == '\n' || c == '\r' || c == ' ' || c == '\t';
}

size_t sanitizeToBuf(const char *in, size_t len, char *out, size_t outCap) {
  if (!in || outCap == 0) return 0;
  size_t w = 0;
  for (size_t i = 0; i < len && w + 1 < outCap; ++i) {
    char c = in[i];
    if (c != '\r' && c != '\n') out[w++] = c;
  }
  out[w] = '\0';
  return w;
}

String sanitizeHeader(const String &in) {
  String out;
  out.reserve(in.length());
  for (size_t i = 0; i < in.length(); ++i) {
    char c = in[i];
    if (c != '\r' && c != '\n') out += c;
  }
  return out;
}

size_t base64EncodeBuf(const uint8_t *data, size_t len, char *out, size_t outCap) {
  size_t written = 0;
  if (mbedtls_base64_encode(reinterpret_cast<unsigned char *>(out), outCap, &written, data, len) != 0) {
    if (outCap > 0) out[0] = '\0';
    return 0;
  }
  return written;
}

String base64Encode(const uint8_t *data, size_t len) {
  size_t outLen = 0;
  mbedtls_base64_encode(nullptr, 0, &outLen, data, len);
  if (outLen == 0) return "";
  char stackBuf[384];
  if (outLen <= sizeof(stackBuf)) {
    size_t written = base64EncodeBuf(data, len, stackBuf, sizeof(stackBuf));
    if (written == 0) return "";
    String encoded;
    if (!encoded.reserve(written)) return "";
    encoded.concat(stackBuf, written);
    return encoded;
  }
  std::unique_ptr<char[]> heapBuf(new (std::nothrow) char[outLen]);
  if (!heapBuf) return "";
  size_t written = base64EncodeBuf(data, len, heapBuf.get(), outLen);
  if (written == 0) return "";
  String encoded;
  if (!encoded.reserve(written)) return "";
  encoded.concat(heapBuf.get(), written);
  return encoded;
}

String encodeSubject(const String &raw) {
  String clean = sanitizeHeader(raw);
  bool asciiOnly = true;
  for (size_t i = 0; i < clean.length(); ++i) {
    if (static_cast<unsigned char>(clean[i]) >= 0x80) {
      asciiOnly = false;
      break;
    }
  }
  if (asciiOnly) return clean;
  String b64 = base64Encode(reinterpret_cast<const uint8_t *>(clean.c_str()), clean.length());
  if (b64.length() == 0) return clean;
  return "=?UTF-8?B?" + b64 + "?=";
}

class SmtpClient {
 public:
  SmtpClient() {
    mbedtls_net_init(&net_);
    mbedtls_ssl_init(&ssl_);
    mbedtls_ssl_config_init(&conf_);
    mbedtls_ctr_drbg_init(&ctrDrbg_);
    mbedtls_entropy_init(&entropy_);
  }

  ~SmtpClient() { close(); }

  void close() {
    if (tlsActive_) {
      mbedtls_ssl_close_notify(&ssl_);
      tlsActive_ = false;
    }
    if (tlsInitialized_) {
      mbedtls_ssl_free(&ssl_);
      mbedtls_ssl_config_free(&conf_);
      mbedtls_ctr_drbg_free(&ctrDrbg_);
      mbedtls_entropy_free(&entropy_);
      tlsInitialized_ = false;
    }
    mbedtls_net_free(&net_);
  }

  bool connectTcp(const char *host, int port, String &errOut) {
    char portStr[8];
    snprintf(portStr, sizeof(portStr), "%d", port);
    int ret = mbedtls_net_connect(&net_, host, portStr, MBEDTLS_NET_PROTO_TCP);
    if (ret != 0) {
      errOut = formatMbedtlsError("TCP-Verbindung fehlgeschlagen", ret);
      return false;
    }
    struct timeval tv{15, 0};
    lwip_setsockopt(net_.fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    lwip_setsockopt(net_.fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    return true;
  }

  bool upgradeTls(const char *host, String &errOut) {
    if (time(nullptr) < 1672531200) {
      errOut = "Uhrzeit noch nicht synchronisiert";
      return false;
    }
    tlsInitialized_ = true;
    int ret = mbedtls_ctr_drbg_seed(&ctrDrbg_, mbedtls_entropy_func, &entropy_, nullptr, 0);
    if (ret != 0) {
      errOut = formatMbedtlsError("TLS-RNG fehlgeschlagen", ret);
      return false;
    }
    ret = mbedtls_ssl_config_defaults(&conf_, MBEDTLS_SSL_IS_CLIENT,
                                      MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
    if (ret != 0) {
      errOut = formatMbedtlsError("TLS-Konfiguration fehlgeschlagen", ret);
      return false;
    }
    mbedtls_ssl_conf_authmode(&conf_, MBEDTLS_SSL_VERIFY_REQUIRED);
    if (!HttpsTransport::attachCaBundle(&conf_)) {
      errOut = "CA-Bundle konnte nicht geladen werden";
      return false;
    }
    mbedtls_ssl_conf_read_timeout(&conf_, 15000);
    mbedtls_ssl_conf_rng(&conf_, mbedtls_ctr_drbg_random, &ctrDrbg_);

    ret = mbedtls_ssl_setup(&ssl_, &conf_);
    if (ret != 0) {
      debugLog("SMTP", "TLS-Setup fehlgeschlagen (%d); freier Heap=%lu, max Block=%lu",
               ret, static_cast<unsigned long>(ESP.getFreeHeap()),
               static_cast<unsigned long>(ESP.getMaxAllocHeap()));
      errOut = formatMbedtlsError("TLS-Setup fehlgeschlagen", ret);
      return false;
    }
    ret = mbedtls_ssl_set_hostname(&ssl_, host);
    if (ret != 0) {
      errOut = formatMbedtlsError("TLS-Hostname fehlgeschlagen", ret);
      return false;
    }
    mbedtls_ssl_set_bio(&ssl_, &net_, mbedtls_net_send, mbedtls_net_recv, mbedtls_net_recv_timeout);

    while ((ret = mbedtls_ssl_handshake(&ssl_)) != 0) {
      if (ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE) {
        errOut = formatMbedtlsError("TLS-Handshake fehlgeschlagen", ret);
        return false;
      }
    }
    uint32_t flags = mbedtls_ssl_get_verify_result(&ssl_);
    if (flags != 0) {
      char vrfy[128] = "";
      mbedtls_x509_crt_verify_info(vrfy, sizeof(vrfy), "", flags);
      errOut = String("Zertifikatspruefung fehlgeschlagen: ") + vrfy;
      return false;
    }
    tlsActive_ = true;
    rxPos_ = 0;
    rxLen_ = 0;
    return true;
  }

  bool writeAll(const char *data, size_t len, String &errOut) {
    size_t sent = 0;
    while (sent < len) {
      int ret = tlsActive_
          ? mbedtls_ssl_write(&ssl_, reinterpret_cast<const unsigned char *>(data + sent), len - sent)
          : mbedtls_net_send(&net_, reinterpret_cast<const unsigned char *>(data + sent), len - sent);
      if (ret > 0) {
        sent += static_cast<size_t>(ret);
      } else if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE) {
        continue;
      } else {
        errOut = formatMbedtlsError("Schreibfehler", ret);
        return false;
      }
    }
    return true;
  }

  bool sendCommand(const char *cmd, int expectedCode, String &replyText, String &errOut) {
    if (cmd && !writeAll(cmd, strlen(cmd), errOut)) return false;
    int code = 0;
    if (!readReply(code, replyText, errOut)) return false;
    if (code != expectedCode && !(expectedCode == 250 && code == 251)) {
      errOut = "SMTP " + String(code) + ": " + replyText;
      return false;
    }
    return true;
  }

  bool readReply(int &codeOut, String &replyOut, String &errOut) {
    replyOut = "";
    codeOut = 0;
    for (int lines = 0; lines < 32; ++lines) {
      char line[384];
      size_t len = 0;
      if (!readLine(line, sizeof(line), len, errOut)) return false;
      if (len < 3) {
        errOut = "Ungueltige SMTP-Antwort";
        return false;
      }
      int code = (line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0');
      if (line[0] < '0' || line[0] > '9' || line[1] < '0' || line[1] > '9' ||
          line[2] < '0' || line[2] > '9') {
        errOut = "Ungueltiger SMTP-Statuscode";
        return false;
      }
      codeOut = code;
      if (replyOut.length() < 2048) {
        if (replyOut.length() > 0) replyOut += '\n';
        if (len > 4) replyOut += (line + 4);
      }
      if (len == 3 || line[3] == ' ') return true;
      if (line[3] != '-') {
        errOut = "Ungueltiges SMTP-Antwortformat";
        return false;
      }
    }
    errOut = "SMTP-Antwort zu lang";
    return false;
  }

 private:
  bool readLine(char *out, size_t cap, size_t &outLen, String &errOut) {
    outLen = 0;
    size_t totalBytes = 0;
    for (;;) {
      if (rxPos_ >= rxLen_) {
        int ret = tlsActive_
            ? mbedtls_ssl_read(&ssl_, rxBuf_, sizeof(rxBuf_))
            : mbedtls_net_recv_timeout(&net_, rxBuf_, sizeof(rxBuf_), 15000);
        if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
        if (ret <= 0) {
          errOut = formatMbedtlsError("Lesefehler/Zeitueberschreitung", ret);
          return false;
        }
        rxPos_ = 0;
        rxLen_ = static_cast<size_t>(ret);
      }
      char c = static_cast<char>(rxBuf_[rxPos_++]);
      if (++totalBytes > 4096) {
        errOut = "SMTP-Zeile zu lang";
        return false;
      }
      if (c == '\n') {
        if (outLen > 0 && out[outLen - 1] == '\r') --outLen;
        out[outLen] = '\0';
        return true;
      }
      if (outLen + 1 < cap) out[outLen++] = c;
    }
  }

  static String formatMbedtlsError(const char *prefix, int code) {
    char buf[96] = "";
    mbedtls_strerror(code, buf, sizeof(buf));
    return String(prefix) + " (" + String(code) + (buf[0] ? String(": ") + buf : String("")) + ")";
  }

  mbedtls_net_context net_;
  mbedtls_ssl_context ssl_;
  mbedtls_ssl_config conf_;
  mbedtls_ctr_drbg_context ctrDrbg_;
  mbedtls_entropy_context entropy_;
  bool tlsInitialized_ = false;
  bool tlsActive_ = false;
  uint8_t rxBuf_[256]{};
  size_t rxPos_ = 0;
  size_t rxLen_ = 0;
};

inline char toUpperAscii(char c) {
  return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
}

bool hasCapability(const String &ehloReply, const char *cap) {
  if (!cap || !*cap) return false;
  size_t capLen = strlen(cap);
  const char *hay = ehloReply.c_str();
  size_t hayLen = ehloReply.length();
  if (hayLen < capLen) return false;
  for (size_t i = 0; i <= hayLen - capLen; ++i) {
    size_t j = 0;
    while (j < capLen && toUpperAscii(hay[i + j]) == toUpperAscii(cap[j])) ++j;
    if (j == capLen) return true;
  }
  return false;
}

void formatTimestampLine(char *buf, size_t cap) {
  time_t now = time(nullptr);
  if (now < 1672531200) {
    snprintf(buf, cap, "nicht synchronisiert");
    return;
  }
  struct tm localTm;
  if (!localtime_r(&now, &localTm) ||
      strftime(buf, cap, "%Y-%m-%d %H:%M:%S", &localTm) == 0) {
    snprintf(buf, cap, "unbekannt");
  }
}

void formatRfc2822Date(char *buf, size_t cap) {
  buf[0] = '\0';
  time_t now = time(nullptr);
  if (now < 1672531200) return;
  struct tm localTm;
  if (!localtime_r(&now, &localTm) ||
      strftime(buf, cap, "%a, %d %b %Y %H:%M:%S %z", &localTm) == 0) {
    buf[0] = '\0';
  }
}

class DotStuffedWriter {
 public:
  explicit DotStuffedWriter(SmtpClient &client) : client_(client) {}

  bool writeText(const char *text, size_t len, String &errOut) {
    for (size_t i = 0; i < len; ++i) {
      char c = text[i];
      if (c == '\r') continue;
      if (c == '\n') {
        if (!appendChar('\r', errOut) || !appendChar('\n', errOut)) return false;
        lineStart_ = true;
      } else {
        if (lineStart_ && c == '.' && !appendChar('.', errOut)) return false;
        if (!appendChar(c, errOut)) return false;
        lineStart_ = false;
      }
    }
    return true;
  }

  bool finish(String &errOut) {
    if (!lineStart_) {
      if (!appendChar('\r', errOut) || !appendChar('\n', errOut)) return false;
    }
    return flush(errOut);
  }

 private:
  bool appendChar(char c, String &errOut) {
    if (used_ == sizeof(chunk_) && !flush(errOut)) return false;
    chunk_[used_++] = c;
    return true;
  }

  bool flush(String &errOut) {
    if (used_ == 0) return true;
    bool ok = client_.writeAll(chunk_, used_, errOut);
    used_ = 0;
    return ok;
  }

  SmtpClient &client_;
  char chunk_[512]{};
  size_t used_ = 0;
  bool lineStart_ = true;
};

bool sendBase64Attachment(SmtpClient &client, const uint8_t *data, size_t len, String &errOut) {
  char outBuf[512];
  size_t outUsed = 0;
  auto flushOut = [&]() -> bool {
    if (outUsed == 0) return true;
    bool ok = client.writeAll(outBuf, outUsed, errOut);
    outUsed = 0;
    return ok;
  };
  auto appendOut = [&](const char *s, size_t sLen) -> bool {
    while (sLen > 0) {
      size_t avail = sizeof(outBuf) - outUsed;
      if (avail == 0) {
        if (!flushOut()) return false;
        avail = sizeof(outBuf);
      }
      size_t n = sLen < avail ? sLen : avail;
      memcpy(outBuf + outUsed, s, n);
      outUsed += n;
      s += n;
      sLen -= n;
    }
    return true;
  };

  for (size_t off = 0; off < len; off += 57) {
    size_t chunkLen = (len - off < 57) ? (len - off) : 57;
    char line[84];
    size_t written = base64EncodeBuf(data + off, chunkLen, line, sizeof(line));
    if (written == 0) {
      errOut = "Base64-Kodierung fehlgeschlagen";
      return false;
    }
    if (!appendOut(line, written) || !appendOut("\r\n", 2)) return false;
  }
  return flushOut();
}
}  // namespace

String Mailer::send(const Config &cfg, const String& eventType,
                    const uint8_t *imageData, size_t imageLen) {
  if (cfg.smtp_host.length() == 0 || cfg.smtp_email.length() == 0 ||
      cfg.smtp_password.length() == 0 || cfg.recipients.length() == 0) {
    debugLog("SMTP", "Konfiguration unvollstaendig: Server=%s, Absender=%s, Passwort=%s, Empfaenger=%s",
             cfg.smtp_host.length() ? "gesetzt" : "fehlt",
             cfg.smtp_email.length() ? "gesetzt" : "fehlt",
             cfg.smtp_password.length() ? "gesetzt" : "fehlt",
             cfg.recipients.length() ? "gesetzt" : "fehlt");
    return "Konfiguration unvollständig";
  }

  struct RecipientSlice {
    size_t start;
    size_t len;
  };
  constexpr size_t kMaxRecipients = 32;
  RecipientSlice recipients[kMaxRecipients];
  size_t recipientCount = 0;
  const char *rcptBase = cfg.recipients.c_str();
  const char *p = rcptBase;
  while (*p != '\0' && recipientCount < kMaxRecipients) {
    while (*p != '\0' && isRecipientSeparator(*p)) ++p;
    if (*p == '\0') break;
    const char *start = p;
    while (*p != '\0' && !isRecipientSeparator(*p)) ++p;
    size_t len = static_cast<size_t>(p - start);
    if (len > 0 && len < 256) {
      char check[256];
      if (sanitizeToBuf(start, len, check, sizeof(check)) > 0) {
        recipients[recipientCount++] = {static_cast<size_t>(start - rcptBase), len};
      }
    }
  }
  if (recipientCount == 0) {
    debugLog("SMTP", "Keine gueltigen Empfaengereintraege vorhanden.");
    return "Keine Empfänger konfiguriert";
  }

  if (WiFi.status() != WL_CONNECTED) {
    return "Keine WLAN-Verbindung";
  }

  TransportGuard transportGuard;
  if (!transportGuard.locked) {
    return "SMTP-Transport nicht initialisiert";
  }

  std::unique_ptr<SmtpClient> client(new (std::nothrow) SmtpClient());
  if (!client) {
    return "Verbindungsfehler: Nicht genug Speicher";
  }
  String err;
  String reply;
  debugLog("SMTP", "Verbindung wird aufgebaut; Port=%d", cfg.smtp_port);
  if (!client->connectTcp(cfg.smtp_host.c_str(), cfg.smtp_port, err)) {
    debugLog("SMTP", "Verbindungsfehler: %s", err.c_str());
    return "Verbindungsfehler: " + err;
  }

  bool implicitTls = (cfg.smtp_port == 465);
  if (implicitTls) {
    if (!client->upgradeTls(cfg.smtp_host.c_str(), err)) {
      debugLog("SMTP", "TLS-Fehler: %s", err.c_str());
      return "Verbindungsfehler: " + err;
    }
  }

  if (!client->sendCommand(nullptr, 220, reply, err)) {
    debugLog("SMTP", "Begruessungsfehler: %s", err.c_str());
    return "Verbindungsfehler: " + err;
  }

  char safeHost[40];
  if (sanitizeToBuf(cfg.hostname.c_str(), cfg.hostname.length(), safeHost, sizeof(safeHost)) == 0) {
    snprintf(safeHost, sizeof(safeHost), "esp32");
  }
  char ehloCmd[56];
  snprintf(ehloCmd, sizeof(ehloCmd), "EHLO %s\r\n", safeHost);
  if (!client->sendCommand(ehloCmd, 250, reply, err)) {
    debugLog("SMTP", "EHLO-Fehler: %s", err.c_str());
    return "Verbindungsfehler: " + err;
  }

  if (!implicitTls && hasCapability(reply, "STARTTLS")) {
    if (!client->sendCommand("STARTTLS\r\n", 220, reply, err)) {
      debugLog("SMTP", "STARTTLS-Fehler: %s", err.c_str());
      return "Verbindungsfehler: " + err;
    }
    if (!client->upgradeTls(cfg.smtp_host.c_str(), err)) {
      debugLog("SMTP", "STARTTLS-Handshake-Fehler: %s", err.c_str());
      return "Verbindungsfehler: " + err;
    }
    if (!client->sendCommand(ehloCmd, 250, reply, err)) {
      debugLog("SMTP", "EHLO nach STARTTLS fehlgeschlagen: %s", err.c_str());
      return "Verbindungsfehler: " + err;
    }
  }

  bool usePlain = hasCapability(reply, "PLAIN") || !hasCapability(reply, "LOGIN");
  reply = String();
  if (usePlain) {
    size_t rawLen = 2 + cfg.smtp_email.length() + cfg.smtp_password.length();
    std::unique_ptr<uint8_t[]> raw(new (std::nothrow) uint8_t[rawLen]);
    if (!raw) return "Verbindungsfehler: Nicht genug Speicher";
    size_t pos = 0;
    raw[pos++] = 0;
    memcpy(raw.get() + pos, cfg.smtp_email.c_str(), cfg.smtp_email.length());
    pos += cfg.smtp_email.length();
    raw[pos++] = 0;
    memcpy(raw.get() + pos, cfg.smtp_password.c_str(), cfg.smtp_password.length());
    String b64 = base64Encode(raw.get(), rawLen);
    raw.reset();
    if (b64.length() == 0) return "Verbindungsfehler: Nicht genug Speicher";
    String authCmd;
    authCmd.reserve(13 + b64.length());
    authCmd = "AUTH PLAIN ";
    authCmd += b64;
    authCmd += "\r\n";
    b64 = String();
    if (!client->sendCommand(authCmd.c_str(), 235, reply, err)) {
      debugLog("SMTP", "Anmeldefehler (PLAIN): %s", err.c_str());
      return "Verbindungsfehler: " + err;
    }
  } else {
    if (!client->sendCommand("AUTH LOGIN\r\n", 334, reply, err)) {
      debugLog("SMTP", "Anmeldefehler (LOGIN): %s", err.c_str());
      return "Verbindungsfehler: " + err;
    }
    char authBuf[384];
    {
      String b64User = base64Encode(reinterpret_cast<const uint8_t *>(cfg.smtp_email.c_str()), cfg.smtp_email.length());
      if (b64User.length() + 3 <= sizeof(authBuf)) {
        snprintf(authBuf, sizeof(authBuf), "%s\r\n", b64User.c_str());
        b64User = String();
        if (!client->sendCommand(authBuf, 334, reply, err)) {
          debugLog("SMTP", "Anmeldefehler (Benutzer): %s", err.c_str());
          return "Verbindungsfehler: " + err;
        }
      } else {
        b64User += "\r\n";
        if (!client->sendCommand(b64User.c_str(), 334, reply, err)) {
          debugLog("SMTP", "Anmeldefehler (Benutzer): %s", err.c_str());
          return "Verbindungsfehler: " + err;
        }
      }
    }
    {
      String b64Pass = base64Encode(reinterpret_cast<const uint8_t *>(cfg.smtp_password.c_str()), cfg.smtp_password.length());
      if (b64Pass.length() + 3 <= sizeof(authBuf)) {
        snprintf(authBuf, sizeof(authBuf), "%s\r\n", b64Pass.c_str());
        b64Pass = String();
        if (!client->sendCommand(authBuf, 235, reply, err)) {
          debugLog("SMTP", "Anmeldefehler (Passwort): %s", err.c_str());
          return "Verbindungsfehler: " + err;
        }
      } else {
        b64Pass += "\r\n";
        if (!client->sendCommand(b64Pass.c_str(), 235, reply, err)) {
          debugLog("SMTP", "Anmeldefehler (Passwort): %s", err.c_str());
          return "Verbindungsfehler: " + err;
        }
      }
    }
  }
  debugLog("SMTP", "Verbindung und Anmeldung erfolgreich.");

  char safeSender[260];
  sanitizeToBuf(cfg.smtp_email.c_str(), cfg.smtp_email.length(), safeSender, sizeof(safeSender));
  char cmdBuf[280];
  snprintf(cmdBuf, sizeof(cmdBuf), "MAIL FROM:<%s>\r\n", safeSender);
  if (!client->sendCommand(cmdBuf, 250, reply, err)) {
    debugLog("SMTP", "MAIL FROM Fehler: %s", err.c_str());
    return "Sendefehler: " + err;
  }

  for (size_t i = 0; i < recipientCount; ++i) {
    char rcpt[256];
    sanitizeToBuf(rcptBase + recipients[i].start, recipients[i].len, rcpt, sizeof(rcpt));
    snprintf(cmdBuf, sizeof(cmdBuf), "RCPT TO:<%s>\r\n", rcpt);
    if (!client->sendCommand(cmdBuf, 250, reply, err)) {
      debugLog("SMTP", "RCPT TO Fehler: %s", err.c_str());
      return "Sendefehler: " + err;
    }
  }

  debugLog("SMTP", "Uebertragung gestartet; Empfaengeranzahl=%u", static_cast<unsigned>(recipientCount));
  if (!client->sendCommand("DATA\r\n", 354, reply, err)) {
    debugLog("SMTP", "DATA Fehler: %s", err.c_str());
    return "Sendefehler: " + err;
  }
  reply = String();

  bool hasImage = (imageData != nullptr && imageLen > 0);
  static const char kMimeBoundary[] = "----=_EspContactBoundary";

  {
    String headers;
    headers.reserve(320 + strlen(safeSender) + cfg.subject.length());
    char rfcDate[48];
    formatRfc2822Date(rfcDate, sizeof(rfcDate));
    if (rfcDate[0] != '\0') {
      headers += "Date: ";
      headers += rfcDate;
      headers += "\r\n";
    }
    String fromName = sanitizeHeader(cfg.gui_name.length() > 0 ? cfg.gui_name : String(safeHost));
    bool nonAsciiFrom = false;
    for (size_t i = 0; i < fromName.length(); ++i) {
      if (static_cast<unsigned char>(fromName[i]) >= 0x80) {
        nonAsciiFrom = true;
        break;
      }
    }
    headers += "From: ";
    if (nonAsciiFrom) {
      headers += encodeSubject(fromName);
      headers += ' ';
    } else if (fromName.length() > 0) {
      headers += '"';
      for (size_t i = 0; i < fromName.length(); ++i) {
        char c = fromName[i];
        if (c != '"' && c != '\\') headers += c;
      }
      headers += "\" ";
    }
    headers += '<';
    headers += safeSender;
    headers += ">\r\nTo: ";
    for (size_t i = 0; i < recipientCount; ++i) {
      if (i > 0) headers += ", ";
      char rcpt[256];
      sanitizeToBuf(rcptBase + recipients[i].start, recipients[i].len, rcpt, sizeof(rcpt));
      headers += rcpt;
    }
    headers += "\r\nSubject: ";
    headers += encodeSubject(cfg.subject);
    if (hasImage) {
      headers += "\r\nMIME-Version: 1.0\r\nContent-Type: multipart/mixed; boundary=\"";
      headers += kMimeBoundary;
      headers += "\"\r\n\r\n--";
      headers += kMimeBoundary;
      headers += "\r\nContent-Type: text/plain; charset=UTF-8\r\nContent-Transfer-Encoding: 8bit\r\n\r\n";
    } else {
      headers += "\r\nMIME-Version: 1.0\r\nContent-Type: text/plain; charset=UTF-8\r\nContent-Transfer-Encoding: 8bit\r\n\r\n";
    }

    if (!client->writeAll(headers.c_str(), headers.length(), err)) {
      debugLog("SMTP", "Header-Sendefehler: %s", err.c_str());
      return "Sendefehler: " + err;
    }
  }

  {
    DotStuffedWriter bodyWriter(*client);
    char tsBuf[32];
    formatTimestampLine(tsBuf, sizeof(tsBuf));
    bool ok = bodyWriter.writeText("Zeitstempel: ", 13, err) &&
              bodyWriter.writeText(tsBuf, strlen(tsBuf), err) &&
              bodyWriter.writeText("\nEreignis: ", 11, err) &&
              bodyWriter.writeText(eventType.c_str(), eventType.length(), err) &&
              bodyWriter.writeText("\n\n", 2, err) &&
              bodyWriter.writeText(cfg.body.c_str(), cfg.body.length(), err) &&
              bodyWriter.finish(err);
    if (!ok) {
      debugLog("SMTP", "Body-Sendefehler: %s", err.c_str());
      return "Sendefehler: " + err;
    }
  }

  if (hasImage) {
    char partHeader[256];
    int partLen = snprintf(
        partHeader, sizeof(partHeader),
        "\r\n--%s\r\n"
        "Content-Type: image/jpeg; name=\"alarm.jpg\"\r\n"
        "Content-Transfer-Encoding: base64\r\n"
        "Content-Disposition: attachment; filename=\"alarm.jpg\"\r\n\r\n",
        kMimeBoundary);
    if (partLen <= 0 || !client->writeAll(partHeader, static_cast<size_t>(partLen), err) ||
        !sendBase64Attachment(*client, imageData, imageLen, err)) {
      debugLog("SMTP", "Anhang-Sendefehler: %s", err.c_str());
      return "Sendefehler: " + err;
    }
    char endBoundary[48];
    int endLen = snprintf(endBoundary, sizeof(endBoundary), "\r\n--%s--\r\n", kMimeBoundary);
    if (endLen <= 0 || !client->writeAll(endBoundary, static_cast<size_t>(endLen), err)) {
      debugLog("SMTP", "Anhang-Abschlussfehler: %s", err.c_str());
      return "Sendefehler: " + err;
    }
  }

  if (!client->sendCommand(".\r\n", 250, reply, err)) {
    debugLog("SMTP", "Sendefehler bei Abschluss: %s", err.c_str());
    return "Sendefehler: " + err;
  }

  String quitErr;
  client->sendCommand("QUIT\r\n", 221, reply, quitErr);
  debugLog("SMTP", "Mail an den SMTP-Server uebergeben.");
  return "OK";
}
