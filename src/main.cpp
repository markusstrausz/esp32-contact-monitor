#include <Arduino.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <esp_system.h>
#include <esp_task_wdt.h>
#include <esp_sntp.h>
// #include <ESPmDNS.h>

#include "ConfigManager.h"
#include "CameraManager.h"
#include "WebUI.h"
#include "Trigger.h"
#include "TempSensor.h"
#include "DebugLog.h"
#include "EventLog.h"
#include "WifiPower.h"

Config cfg;
Config activeCfg;

#if defined(CONFIG_IDF_TARGET_ESP32S3)
const int RESET_BUTTON_PIN = 0; // Onboard "BOOT" button on ESP32-S3
#else
const int RESET_BUTTON_PIN = 9; // Onboard "BOOT" button on ESP32-C3 SuperMini
#endif
static volatile bool wifiConnectedState = false;
static TaskHandle_t ioTaskHandle = nullptr;
static WifiPowerController wifiPower;

#if defined(CONFIG_IDF_TARGET_ESP32S3)
static constexpr bool kIsEsp32S3 = true;
static wifi_power_t mapWifiPowerTier(WifiPowerTier tier) {
  switch (tier) {
    case WifiPowerTier::Max: return WIFI_POWER_19_5dBm;
    case WifiPowerTier::Medium: return WIFI_POWER_13dBm;
    case WifiPowerTier::Low: return WIFI_POWER_8_5dBm;
    case WifiPowerTier::Min: return WIFI_POWER_5dBm;
  }
  return WIFI_POWER_19_5dBm;
}
#else
static constexpr bool kIsEsp32S3 = false;
static wifi_power_t mapWifiPowerTier(WifiPowerTier tier) {
  switch (tier) {
    case WifiPowerTier::Max: return WIFI_POWER_8_5dBm;
    case WifiPowerTier::Medium: return WIFI_POWER_7dBm;
    case WifiPowerTier::Low: return WIFI_POWER_5dBm;
    case WifiPowerTier::Min: return WIFI_POWER_2dBm;
  }
  return WIFI_POWER_8_5dBm;
}
#endif

static void applyWifiPowerTier(WifiPowerTier tier) {
  if (!WiFi.setTxPower(mapWifiPowerTier(tier))) {
    debugLog("WLAN", "Warnung: Sendeleistung %s konnte noch nicht gesetzt werden.",
             WifiPowerController::tierLabel(tier, kIsEsp32S3));
  }
  WebUI::setWifiTxPowerLabel(WifiPowerController::tierLabel(tier, kIsEsp32S3));
}

static void writeStatusLed(bool on) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  if (activeCfg.status_led_pin == 48) {
    neopixelWrite(48, 0, on ? 24 : 0, 0);
    return;
  }
#endif
  digitalWrite(activeCfg.status_led_pin, on ? HIGH : LOW);
}

static const char *resetReasonName(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "Einschalten";
    case ESP_RST_EXT: return "externer Reset";
    case ESP_RST_SW: return "Software-Neustart";
    case ESP_RST_PANIC: return "Software-Ausnahme";
    case ESP_RST_INT_WDT: return "Interrupt-Watchdog";
    case ESP_RST_TASK_WDT: return "Task-Watchdog";
    case ESP_RST_WDT: return "Watchdog";
    case ESP_RST_DEEPSLEEP: return "Aufwachen aus Deep Sleep";
    case ESP_RST_BROWNOUT: return "Unterspannung";
    case ESP_RST_SDIO: return "SDIO";
    default: return "unbekannt";
  }
}

void checkFactoryReset();

static void updateStatusLed(unsigned long now) {
  static int ledPattern = -1;
  static int ledStep = 0;
  static unsigned long lastLedTime = 0;
  static bool ledLevel = false;

  bool mailSending = WebUI::isMailSending();
  bool wifiConnected = wifiConnectedState;
  int desiredPattern = mailSending ? 2 : (wifiConnected ? 1 : 0);

  if (desiredPattern != ledPattern) {
    ledPattern = desiredPattern;
    debugLog("LED", "Statusmodus: %s",
             ledPattern == 2 ? "Mailversand" : (ledPattern == 1 ? "WLAN verbunden" : "WLAN getrennt"));
    ledStep = 0;
    lastLedTime = now;
    if (ledLevel) {
      ledLevel = false;
      writeStatusLed(false);
    }
  }

  if (ledPattern == 2) {
    if (now - lastLedTime >= 250) {
      ledStep ^= 1;
      ledLevel = (ledStep != 0);
      writeStatusLed(ledLevel);
      lastLedTime = now;
    }
  } else if (ledPattern == 1) {
    switch (ledStep) {
      case 0:
        if (now - lastLedTime >= 1600) {
          ledLevel = true;
          writeStatusLed(true);
          ledStep = 1;
          lastLedTime = now;
        }
        break;
      case 1:
        if (now - lastLedTime >= 100) {
          ledLevel = false;
          writeStatusLed(false);
          ledStep = 2;
          lastLedTime = now;
        }
        break;
      case 2:
        if (now - lastLedTime >= 100) {
          ledLevel = true;
          writeStatusLed(true);
          ledStep = 3;
          lastLedTime = now;
        }
        break;
      case 3:
        if (now - lastLedTime >= 100) {
          ledLevel = false;
          writeStatusLed(false);
          ledStep = 0;
          lastLedTime = now;
        }
        break;
    }
  } else if (ledLevel) {
    ledLevel = false;
    writeStatusLed(false);
  }
}

static void ioTask(void *parameter) {
  (void)parameter;
  esp_task_wdt_add(nullptr);
  for (;;) {
    esp_task_wdt_reset();
    Trigger::loop(activeCfg);
    checkFactoryReset();
    updateStatusLed(millis());
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void setup() {
  esp_reset_reason_t reason = esp_reset_reason();
  bool abnormalReset = reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT ||
                       reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT ||
                       reason == ESP_RST_BROWNOUT;
  // Nach Fehler-Reset etwas laenger warten (Boot-Loop-Schutz), sonst schneller Start
  delay(abnormalReset ? 1500 : 250);
  Serial.begin(115200);
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  debugLog("START", "System startet; Reset-Ursache=%s (%d), freier Heap=%lu Bytes",
           resetReasonName(reason), static_cast<int>(reason),
           static_cast<unsigned long>(ESP.getFreeHeap()));
  EventLog::add(abnormalReset ? EventLog::Error : EventLog::Info, "System",
                "Neustart: %s", resetReasonName(reason));

  if (!LittleFS.begin(true)) {
    debugLog("SPEICHER", "FEHLER: LittleFS konnte nicht eingebunden werden.");
    EventLog::add(EventLog::Error, "System", "Dateisystem konnte nicht eingebunden werden");
  } else {
    debugLog("SPEICHER", "LittleFS eingebunden: %lu/%lu Bytes belegt",
             static_cast<unsigned long>(LittleFS.usedBytes()),
             static_cast<unsigned long>(LittleFS.totalBytes()));
  }

  pinMode(RESET_BUTTON_PIN, INPUT_PULLUP);

  bool configLoaded = ConfigManager::load(cfg);
  debugLog("START", "Konfiguration: %s", configLoaded ? "geladen" : "Standardwerte");
  setenv("TZ", cfg.timezone.c_str(), 1);
  tzset();
  bool apPasswordInitialized = cfg.ap_pass.length() == 0;
  if (apPasswordInitialized) cfg.ap_pass = ConfigManager::defaultApPassword();
  activeCfg = cfg;
  EventLog::configureForwarding(EventLog::Ntfy, cfg.history_ntfy_url.length() > 0, true);
  EventLog::configureForwarding(EventLog::Telegram, cfg.telegram_enabled, true);

  if (!configLoaded || apPasswordInitialized ||
      (!LittleFS.exists("/config.json") && !LittleFS.exists("/config.xml"))) {
    if (!ConfigManager::save(cfg)) {
      Serial.println("WARNUNG: Konfiguration konnte nicht gespeichert werden.");
    }
  }
  if (cfg.ap_pass == ConfigManager::defaultApPassword())
    Serial.println("WARNUNG: Der Access Point verwendet das oeffentlich bekannte Standardpasswort.");
  if (ConfigManager::requiresWebPasswordChange(cfg))
    Serial.println("Web-Standardpasswort muss beim ersten Login geaendert werden.");

  // Immer im AP+STA Modus starten, damit der Scan immer funktioniert
  // und der AP für die Konfiguration immer erreichbar ist.
  WiFi.mode(WIFI_AP_STA);
  WiFi.persistent(false);
  WiFi.setSleep(false); // Energiesparmodus deaktivieren für stabilere Verbindung auf beiden Interfaces
  WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      debugLog("WLAN", "STA getrennt, Grund=%u", static_cast<unsigned>(info.wifi_sta_disconnected.reason));
    }
  });
  WiFi.setHostname(cfg.hostname.c_str());
  debugLog("WLAN", "AP+STA-Modus gestartet; Netzwerkname des AP: %s", cfg.hostname.c_str());

  // Wenn eine SSID konfiguriert ist, Verbindung versuchen
  if (cfg.wifi_ssid.length() > 0) {
    debugLog("WLAN", "Verbindung zum konfigurierten Netzwerk wird aufgebaut.");
    WiFi.setAutoReconnect(true);
    WiFi.begin(cfg.wifi_ssid.c_str(), cfg.wifi_pass.c_str());
  } else {
    debugLog("WLAN", "Kein Netzwerk fuer den Station-Modus konfiguriert.");
  }

  if (!WiFi.softAP(cfg.hostname.c_str(), cfg.ap_pass.c_str())) {
    debugLog("WLAN", "FEHLER: Access Point konnte nicht gestartet werden.");
    EventLog::add(EventLog::Error, "WLAN", "Access Point konnte nicht gestartet werden");
  } else {
    IPAddress apIp = WiFi.softAPIP();
    debugLog("WLAN", "Access Point aktiv; IP=%u.%u.%u.%u", apIp[0], apIp[1], apIp[2], apIp[3]);
  }
  applyWifiPowerTier(wifiPower.currentTier());

#if defined(CONFIG_IDF_TARGET_ESP32S3)
  if (cfg.status_led_pin != 48) {
    pinMode(cfg.status_led_pin, OUTPUT);
  }
#else
  pinMode(cfg.status_led_pin, OUTPUT);
#endif
  writeStatusLed(false);

  // if (MDNS.begin(cfg.hostname.c_str())) {
  //   Serial.println("mDNS Responder gestartet");
  // }

  CameraManager::begin(cfg.camera_vflip, cfg.camera_hmirror, cfg.camera_rotation);
  bool webReady = WebUI::begin(cfg, activeCfg);
  Trigger::begin(activeCfg);
  TempSensor::begin(activeCfg);

  esp_task_wdt_init(30, true);
  esp_task_wdt_add(nullptr);
  if (xTaskCreate(ioTask, "ioTask", 4096, nullptr, 3, &ioTaskHandle) != pdPASS) {
    ioTaskHandle = nullptr;
    debugLog("START", "WARNUNG: ioTask konnte nicht gestartet werden; Fallback in loop().");
  }

  if (!webReady) {
    debugLog("WEB", "FEHLER: Weboberflaeche konnte nicht initialisiert werden.");
    EventLog::add(EventLog::Error, "System", "Weboberflaeche konnte nicht initialisiert werden");
  }
  debugLog("START", "Initialisierung abgeschlossen; freier Heap=%lu Bytes",
           static_cast<unsigned long>(ESP.getFreeHeap()));
}

void checkFactoryReset() {
  static unsigned long buttonPressStartTime = 0;
  static bool messageShown = false;
  
  if (digitalRead(RESET_BUTTON_PIN) == LOW) {
    if (buttonPressStartTime == 0) {
      // Button just pressed
      buttonPressStartTime = millis();
    } else if (millis() - buttonPressStartTime > 3000) {
      // Button held for > 3 seconds
      if (!messageShown) {
        Serial.println("WERKSRESET wird durchgeführt! Konfiguration wird gelöscht und Gerät startet neu.");
        messageShown = true; // Verhindert mehrfache Ausführung
        ConfigManager::factoryReset();
      }
    }
  } else {
    buttonPressStartTime = 0;
    messageShown = false;
  }
}

void loop() {
  esp_task_wdt_reset();
  static unsigned long previousLoop = 0;
  static unsigned long lastDiagnostics = 0;
  static unsigned long maxLoopGap = 0;
  static unsigned long maxWebTime = 0;
  unsigned long loopStarted = millis();
  if (previousLoop != 0) {
    unsigned long gap = loopStarted - previousLoop;
    if (gap > maxLoopGap) maxLoopGap = gap;
  }
  previousLoop = loopStarted;

  WebUI::loop();
  unsigned long webTime = millis() - loopStarted;
  if (webTime > maxWebTime) maxWebTime = webTime;
  if (!ioTaskHandle) {
    Trigger::loop(activeCfg);
    checkFactoryReset();
  }
  if (WebUI::consumeTempConfig(activeCfg)) {
    TempSensor::applyConfig(activeCfg);
  }
  TempSensor::loop(activeCfg);

  static unsigned long lastStatusCheck = 0;
  static unsigned long lastWifiPoll = 0;
  static unsigned long lastWifiRetry = 0;
  static unsigned long wifiConnectedSinceMs = 0;
  static unsigned long wifiDisconnectedSinceMs = 0;
  static bool apCurrentlyActive = true;
  static wl_status_t lastStatus = WL_DISCONNECTED;
  static bool statusKnown = false;
  static bool ntpStarted = false;
  static bool clockReported = false;
  static int lastApClients = -1;
  static bool ntpCfgInit = false;
  static bool ntpEnabledRuntime = true;
  static String ntpServerRuntime;
  static String timezoneRuntime;
  if (!ntpCfgInit) {
    ntpCfgInit = true;
    ntpEnabledRuntime = activeCfg.ntp_enabled;
    ntpServerRuntime = activeCfg.ntp_server;
    timezoneRuntime = activeCfg.timezone;
  }

  unsigned long now = millis();
  if (now - lastDiagnostics >= 30000) {
    lastDiagnostics = now;
    debugLog("DIAG", "Heap frei=%lu, Minimum=%lu, groesster Block=%lu Bytes; Schleifenabstand max=%lu ms, Web max=%lu ms; WLAN=%d",
             static_cast<unsigned long>(ESP.getFreeHeap()),
             static_cast<unsigned long>(ESP.getMinFreeHeap()),
             static_cast<unsigned long>(ESP.getMaxAllocHeap()), maxLoopGap, maxWebTime,
             static_cast<int>(WiFi.status()));
    maxLoopGap = 0;
    maxWebTime = 0;
  }

  if (now - lastWifiPoll >= 250) {
    lastWifiPoll = now;
    wl_status_t currentStatus = WiFi.status();
    bool connected = (currentStatus == WL_CONNECTED);
    wifiConnectedState = connected;

    if (!statusKnown || currentStatus != lastStatus) {
      if (connected) {
        IPAddress ip = WiFi.localIP();
        char ipBuf[16];
        snprintf(ipBuf, sizeof(ipBuf), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
        int rssi = WiFi.RSSI();
        debugLog("WLAN", "Verbunden; IP=%s, Signal=%d dBm", ipBuf, rssi);
        EventLog::add(EventLog::Success, "WLAN", "Verbunden mit %s; IP %s, Signal %d dBm",
                      WiFi.SSID().c_str(), ipBuf, rssi);
        if (!ntpStarted && ntpEnabledRuntime && ntpServerRuntime.length() > 0) {
          configTzTime(timezoneRuntime.c_str(), ntpServerRuntime.c_str(), "time.nist.gov");
          ntpStarted = true;
          clockReported = false;
        }
      } else {
        debugLog("WLAN", "Status=%d (0=Idle, 1=Netz nicht gefunden, 4=Fehler, 5=Verbindung verloren, 6=getrennt)",
                 static_cast<int>(currentStatus));
        if (statusKnown && lastStatus == WL_CONNECTED) {
          EventLog::add(EventLog::Error, "WLAN", "Verbindung verloren (Status %d)",
                        static_cast<int>(currentStatus));
        }
      }
      lastStatus = currentStatus;
      statusKnown = true;
    }
    bool disableApWanted = WebUI::shouldDisableApOnWifi();
    if (connected) {
      if (wifiConnectedSinceMs == 0) wifiConnectedSinceMs = now;
      wifiDisconnectedSinceMs = 0;
      lastWifiRetry = now;
      if (disableApWanted && apCurrentlyActive && (now - wifiConnectedSinceMs >= 15000) &&
          WiFi.softAPgetStationNum() == 0) {
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
        WiFi.setSleep(false);
        applyWifiPowerTier(wifiPower.currentTier());
        apCurrentlyActive = false;
        debugLog("WLAN", "Access Point automatisch abgeschaltet (WLAN verbunden).");
        EventLog::add(EventLog::Info, "WLAN", "Access Point automatisch abgeschaltet (WLAN verbunden)");
      } else if (!disableApWanted && !apCurrentlyActive) {
        WiFi.mode(WIFI_AP_STA);
        WiFi.softAP(activeCfg.hostname.c_str(), activeCfg.ap_pass.c_str());
        WiFi.setSleep(false);
        applyWifiPowerTier(wifiPower.currentTier());
        apCurrentlyActive = true;
        debugLog("WLAN", "Access Point aktiviert.");
        EventLog::add(EventLog::Info, "WLAN", "Access Point aktiviert");
      }
    } else {
      wifiConnectedSinceMs = 0;
      if (wifiDisconnectedSinceMs == 0) wifiDisconnectedSinceMs = now;
      if (now - lastWifiRetry >= 30000) {
        lastWifiRetry = now;
        WebUI::retryWifiIfDisconnected();
      }
      if (!apCurrentlyActive && (now - wifiDisconnectedSinceMs >= 20000)) {
        WiFi.mode(WIFI_AP_STA);
        WiFi.softAP(activeCfg.hostname.c_str(), activeCfg.ap_pass.c_str());
        applyWifiPowerTier(wifiPower.currentTier());
        apCurrentlyActive = true;
        debugLog("WLAN", "Access Point wegen fehlendem WLAN reaktiviert.");
        EventLog::add(EventLog::Info, "WLAN", "Access Point wegen fehlendem WLAN reaktiviert");
      }
    }
  }

  if (WebUI::consumeTimeConfig(ntpEnabledRuntime, ntpServerRuntime, timezoneRuntime)) {
    setenv("TZ", timezoneRuntime.c_str(), 1);
    tzset();
    if (!ntpEnabledRuntime) {
      if (esp_sntp_enabled()) esp_sntp_stop();
      ntpStarted = false;
      clockReported = false;
      WebUI::setNtpSynced(false);
    } else if (WiFi.status() == WL_CONNECTED && ntpServerRuntime.length() > 0) {
      configTzTime(timezoneRuntime.c_str(), ntpServerRuntime.c_str(), "time.nist.gov");
      ntpStarted = true;
      clockReported = false;
    }
  }

  if (now - lastStatusCheck >= 1000) {
    lastStatusCheck = now;
    if (ntpStarted && !clockReported &&
        sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED && EventLog::clockSynchronized()) {
      clockReported = true;
      WebUI::setNtpSynced(true);
      EventLog::add(EventLog::Info, "System", "Uhrzeit per NTP synchronisiert");
    }
    int clients = apCurrentlyActive ? WiFi.softAPgetStationNum() : 0;
    if (clients != lastApClients) {
      debugLog("WLAN", "Verbundene AP-Geraete: %d", clients);
      lastApClients = clients;
    }
    bool powerSave = WebUI::isWifiPowerSaveEnabled();
    bool staConn = (WiFi.status() == WL_CONNECTED);
    int rssiNow = staConn ? WiFi.RSSI() : 0;
    if (wifiPower.update(powerSave, staConn, rssiNow, clients, now)) {
      applyWifiPowerTier(wifiPower.currentTier());
      debugLog("WLAN", "Sendeleistung angepasst auf %s (RSSI=%d dBm, Auto=%s, AP-Clients=%d)",
               WifiPowerController::tierLabel(wifiPower.currentTier(), kIsEsp32S3),
               wifiPower.hasSmoothedRssi() ? wifiPower.smoothedRssi() : rssiNow,
               powerSave ? "an" : "aus", clients);
    }
  }

  if (!ioTaskHandle) {
    updateStatusLed(now);
  }

  if (millis() - loopStarted < 2) {
    vTaskDelay(1);
  }
}
