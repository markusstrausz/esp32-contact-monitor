#include "Ntfy.h"
#include "DebugLog.h"
#include "HttpsTransport.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

bool Ntfy::begin() {
  return HttpsTransport::begin();
}

static String sanitizeNtfyHeaderMessage(const String &message) {
  String out;
  size_t cap = message.length() < 512 ? message.length() : 512;
  out.reserve(cap);
  bool lastSpace = false;
  for (size_t i = 0; i < message.length() && out.length() < 512; ++i) {
    char c = message[i];
    if (c == '\r' || c == '\n' || c == '\t') {
      if (!lastSpace && out.length() > 0) {
        out += ' ';
        lastSpace = true;
      }
    } else {
      out += c;
      lastSpace = (c == ' ');
    }
  }
  return out;
}

static int performNtfyRequest(HTTPClient &http, WiFiClient &client, const Config &cfg,
                              const String &message, const String &url, const char *priority,
                              const uint8_t *imageData, size_t imageLen) {
  if (!http.begin(client, url)) return 0;
  String title = sanitizeNtfyHeaderMessage(cfg.gui_name.length() > 0 ? cfg.gui_name : cfg.hostname);
  if (title.length() > 0) http.addHeader("Title", title);
  http.addHeader("Priority", priority);
  if (strcmp(priority, "high") == 0) http.addHeader("Tags", "rotating_light");
  int code = 0;
  if (imageData && imageLen > 0) {
    http.addHeader("Content-Type", "image/jpeg");
    http.addHeader("Filename", "alarm.jpg");
    String hdrMsg = sanitizeNtfyHeaderMessage(message);
    if (hdrMsg.length() > 0) http.addHeader("Message", hdrMsg);
    code = http.PUT(const_cast<uint8_t *>(imageData), imageLen);
  } else {
    http.addHeader("Content-Type", "text/plain; charset=utf-8");
    code = http.POST(reinterpret_cast<uint8_t *>(const_cast<char *>(message.c_str())), message.length());
  }
  http.end();
  return code;
}

static String sendNtfy(const Config &cfg, const String &message, const String &url, const char *priority,
                       const uint8_t *imageData, size_t imageLen) {
  if (url.length() == 0) return "ntfy: ungueltige Adresse";
  if (WiFi.status() != WL_CONNECTED) return "ntfy: keine WLAN-Verbindung";
  bool secure = url.startsWith("https://");
  if (secure && time(nullptr) < 1672531200) return "ntfy: Uhrzeit noch nicht synchronisiert";

  HTTPClient http;
  http.setTimeout(15000);
  http.setConnectTimeout(10000);
  http.setReuse(false);

  int code = 0;
  int tlsCode = 0;
  char tlsErr[100] = "";

  if (secure) {
    WiFiClientSecure secureClient;
    secureClient.setHandshakeTimeout(strcmp(priority, "high") == 0 ? 15 : 10);
    HttpsTransport::setCaBundle(secureClient);
    code = performNtfyRequest(http, secureClient, cfg, message, url, priority, imageData, imageLen);
    if (code == 0) return "ntfy: ungueltige Adresse";
    if (code < 0) tlsCode = secureClient.lastError(tlsErr, sizeof(tlsErr));
  } else {
    WiFiClient plainClient;
    code = performNtfyRequest(http, plainClient, cfg, message, url, priority, imageData, imageLen);
    if (code == 0) return "ntfy: ungueltige Adresse";
  }

  debugLog("NTFY", "Antwort: HTTP %d", code);
  if (code == 200) return "OK";
  if (code < 0) {
    debugLog("NTFY", "Fehler %d, TLS %d (%s), freier Heap %u, max Block %u", code, tlsCode, tlsErr,
             (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    return "ntfy: Verbindungsfehler (" + HTTPClient::errorToString(code) + ", TLS " + String(tlsCode) + " " + tlsErr + ")";
  }
  return "ntfy: HTTP-Status " + String(code);
}

String Ntfy::send(const Config &cfg, const String &message,
                  const uint8_t *imageData, size_t imageLen) {
  return send(cfg, message, cfg.ntfy_url, "high", imageData, imageLen);
}

String Ntfy::send(const Config &cfg, const String &message, const String &url, const char *priority,
                  const uint8_t *imageData, size_t imageLen) {
  if (!HttpsTransport::lock()) return "ntfy: Versand nicht initialisiert";
  String result = sendNtfy(cfg, message, url, priority, imageData, imageLen);
  HttpsTransport::unlock();
  return result;
}
