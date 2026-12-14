# esp32-contact-monitor – Kontaktüberwachung für ESP32-S3-CAM & ESP32-C3

Dieses Projekt ist ein flexibles Überwachungs- und Benachrichtigungssystem auf Basis von ESP32-S3-CAM (`esp32s3_n16r8`) und ESP32-C3 SuperMini (`esp32c3_supermini`). Es überwacht zwei Hardware-Trigger (z. B. Tür- und Fensterkontakte) sowie optional eine integrierte Kamera mit Personenerkennung und versendet Benachrichtigungen unabhängig über **E-Mail (SMTP)**, **ntfy** und **Telegram**. Der C3 unterstützt keine Kamera; der gemeinsame Kamera-Reiter wird dort als „N/A“ markiert.

## Weboberfläche (Vorschau)

![Status-Ansicht mit Digital Twin und Live-Telemetrie](docs/webui-status.png)

![I/O-Konfiguration mit frei wählbaren Symbolen und Ausgangstest](docs/webui-io.png)

## Hauptmerkmale

- **Frei einstellbarer GUI-Name:** Über das Feld *Anzeigename (GUI-Titel)* lässt sich der Name in Weboberfläche, Browser-Titel und Benachrichtigungen frei festlegen (Standard: `Kontaktüberwachung`). Der technische Netzwerk-Hostname / die AP-SSID (Standard: `esp32-contact-monitor`) bleibt getrennt konfigurierbar.
- **Responsive Weboberfläche:** Einheitliches Dark-Theme mit symbolischem Tür- und Fenster-Logo, erreichbar per HTTPS auf Port 443 (Port 80 leitet sichere GET/HEAD-Anfragen auf HTTPS um).
- **Getrennte Push-Menüs:** Eigene Konfigurations-Tabs für **ntfy** und **Telegram** sowie einen separaten Tab für **SMTP**.
- **Adaptive WLAN-Sendeleistung (Stromsparmodus):** Bei hoher und stabiler WLAN-Signalstärke (RSSI) wird die Sendeleistung stufenweise mit Hysterese reduziert, um Strom zu sparen und Erwärmung zu verringern. Bei Verbindungsverlust oder aktiven AP-Clients wird sofort wieder auf die Maximalstufe umgeschaltet.
- **Hardware-Trigger & Ausgang:** Drei digitale Eingänge (`IN1` Rücksetzen sowie zwei Alarm-Eingänge `IN2` und `IN3` mit frei in der GUI einstellbarem Namen, Standard: `Türe` und `Fenster`) und ein konfigurierbarer Alarmausgang (`IN5 / OUT`, Dauerlicht oder 1-Hz-Blinken, optional automatisches Rücksetzen nach erfolgreichem Alarmversand).
- **Temperaturüberwachung (DS18B20, optional):** 1-Wire-Kabelsensor (mit 4,7 kΩ Pull-up an 3,3 V) für Frostwächter (Min-Schwelle) oder Kühlaggregat-Ausfall (Max-Schwelle) mit konfigurierbarer Hysterese und Verzögerungszeit, Live-Anzeige im Status sowie Abfrage per WebUI (`Abfragen` / `GET /temperature`) und Telegram (`/temp`, `/status`, `/foto`).
- **Kamera & Personenerkennung (ESP32-S3-CAM):** Live-Vorschau, Bildanhänge für E-Mail/ntfy/Telegram, 2-Frame-Bestätigung, konfigurierbare Abklingzeit (5–3600 s) und frei wählbare Auslösekanäle.
- **AP+STA-Modus:** Gleichzeitiger Access-Point- und Station-Betrieb, optional mit automatischer AP-Abschaltung sobald WLAN stabil verbunden ist (`ap_disable_on_wifi`).
- **Web-OTA:** Direktes Einspielen neuer `firmware.bin`-Dateien über HTTPS im Tab „Über“.
- **Persistenz in LittleFS:** Doppelte Speicherung als `/config.json` und `/config.xml` (mit atomaren `.tmp`/`.bak`-Sicherungen) sowie dauerhaftes ECDSA-Zertifikat in `/https.pem`.

## Weboberfläche & Menüs

- **Login:** Sitzungscookie (`HttpOnly`, `Secure`, `SameSite=Strict`), kein HTTP Basic Auth. Passwortfelder bleiben beim Laden leer; ein leeres Feld behält den bisherigen Wert bei.
- **Status:** WLAN-Status inkl. RSSI und aktueller Sendeleistung (dBm / Auto-Modus), Access-Point-Status, freier Heap, Kamerastatus, Personenerkennung, I/O-Pegel sowie Zähler der Warteschlangen.
- **Kamera:** Live-Vorschau, Drehung um 0°, 90°, 180° oder 270°, vertikale und horizontale Spiegelung sowie Einstellungen zur Personenerkennung. Die Ausrichtung gilt auch für Kamerabilder in Benachrichtigungen. Bei 90° und 270° wird das JPEG im PSRAM gedreht; schlägt dies fehl, wird ein Fehler statt eines ungedrehten Bildes gemeldet. Kann eine gespeicherte Ausrichtung nicht angewendet werden, erneut speichern oder das Gerät neu starten.
- **Verlauf:** Ringspeicher mit den letzten **64 Ereignissen** im RAM (neueste zuerst), filterbar nach Kategorie (`Kamera`, `Mail`, `ntfy`, `Telegram`, `Trigger`, `System`, `WLAN`, `Web`, `Fehler`). Zeitstempel werden im Browser in Ortszeit angezeigt (vor NTP-Synchronisierung als Laufzeit seit Start).
- **WLAN:** Anzeigename (GUI-Titel), Hostname/AP-SSID, WLAN-Zugangsdaten mit Netzwerksuche, AP-Passwort, automatische Sendeleistungsreduzierung (`wifi_power_save`), optionale AP-Abschaltung bei WLAN-Verbindung sowie Datum, Uhrzeit und Zeitzone.
- **SMTP:** Host, Port, Absender, Passwort, Empfängerliste, Betreff, Nachrichtentext und optionaler Bildanhang.
- **ntfy:** Separates Menü für Alarm-ntfy-URL, Bildanhang und separates Verlaufs-ntfy-Thema.
- **Telegram:** Separates Menü für Aktivierung, Bildanhang, Chat-Befehle (`take photo`, `/foto`, `/temp`, `/status`, `/hilfe`), Bot-Token (inkl. Option zum Löschen) und Chat-ID bzw. `@Kanalname`.
- **Web-Login:** Benutzername und Passwort für die Weboberfläche.
- **I/O:** GPIO-Belegung und Aktiv-Pegel für `IN1` (Rücksetzen), `IN2` & `IN3` (inkl. frei einstellbarer Eingangs-Namen, Kontaktart Schließer/Öffner sowie wählbarem Symbol für die Status-Grafik: *Tür*, *Fenster*, *Tor / Garagentor*, *Schalter / Taster*, *Kontakt / Relais*, *Sensor / Bewegung*, *Temperatur / Alarm*, *Wasser / Feuchte*) und `Alarmausgang (IN5)`, Blinkmodus, automatisches Rücksetzen nach Mail-/Alarmversand, **Ausgang testen** (5-s-Impulstest, manuelles Ein-/Ausschalten und Rücksetzen ohne Alarmversand) sowie **Temperaturüberwachung (DS18B20)** inkl. Min-/Max-Schwellwert, Hysterese, Verzögerungszeit und Sofort-Abfrage.
- **Testnachricht:** Einzel- oder Gesamttest für SMTP, ntfy und Telegram mit wählbarem Kamerabild-Modus.
- **Über:** Projektinfos, Bibliotheken und Web-OTA-Upload (`firmware.bin`).
- **Rücksetzen / Neustart / Logout:** Manuelles Zurücksetzen des Ausgangs, Geräteneustart und Abmeldung.

## Hardware-Anschlüsse

### ESP32-S3-CAM (`esp32s3_n16r8`)
- **IN1 (Rücksetzen):** Standard `GPIO 1`
- **IN2 (Alarm-Eingang, Name einstellbar):** Standard `GPIO 2` (Standardname: `Türe`)
- **IN3 (Alarm-Eingang, Name einstellbar):** Standard `GPIO 3` (Standardname: `Fenster`)
- **Alarmausgang (IN5 / OUT):** Standard `GPIO 14` (da GPIO 5 auf dem S3-CAM durch die Kamera belegt ist)
- **Status-LED (NeoPixel):** `GPIO 48` (reserviert)
- **Werksreset-Taste (BOOT):** `GPIO 0` (> 3 s gedrückt halten)
- **Freie I/O-Pins:** `1–3`, `14`, `21`, `38–42`, `47` (Kamera belegt `4–13`, `15–18`; Flash/PSRAM `26–37`; USB `19–20`; UART `43–44`)

### ESP32-C3 SuperMini (`esp32c3_supermini`)
- **IN1 (Rücksetzen):** Standard `GPIO 1`
- **IN2 (Alarm-Eingang, Name einstellbar):** Standard `GPIO 2` (Standardname: `Türe`)
- **IN3 (Alarm-Eingang, Name einstellbar):** Standard `GPIO 3` (Standardname: `Fenster`)
- **Alarmausgang (IN5 / OUT):** Standard `GPIO 5`
- **Status-LED:** `GPIO 8` (reserviert)
- **Werksreset-Taste (BOOT):** `GPIO 9` (> 3 s gedrückt halten)
- **Freie I/O-Pins:** `0–7`, `10`

## Adaptive WLAN-Sendeleistung

Wenn im Tab „WLAN“ die automatische Leistungsreduzierung aktiviert ist (Standard: aktiv) und die WLAN-Verbindung mindestens 10 Sekunden stabil besteht (ohne aktive AP-Clients), passt der Controller die Sendeleistung anhand des geglätteten RSSI (4 dB Hysterese, mindestens 15 s Abstand zwischen Anpassungen) automatisch an:

- **ESP32-S3:** `19.5 dBm` (`< -72 dBm`) → `13.0 dBm` (`-72..-60 dBm`) → `8.5 dBm` (`-60..-50 dBm`) → `5.0 dBm` (`>= -50 dBm`)
- **ESP32-C3:** `8.5 dBm` (`< -72 dBm`) → `7.0 dBm` (`-72..-60 dBm`) → `5.0 dBm` (`-60..-50 dBm`) → `2.0 dBm` (`>= -50 dBm`)

Sobald die WLAN-Verbindung abreißt, ein Client am Access Point angemeldet ist oder die Funktion deaktiviert wird, schaltet das System sofort auf die jeweilige Maximalstufe zurück.

## Warteschlangen & Benachrichtigungskanäle

### Alarm-Warteschlange (SMTP, ntfy & Telegram)
Trigger, Personenerkennung und Testnachrichten werden der Reihe nach verarbeitet. Bis zu **16 Einträge** werden im RAM vorgemerkt. Bei Fehlern erfolgen höchstens **3 Versuche** insgesamt mit **30 Sekunden** Abstand. Jeder Kanal (ntfy, Telegram, SMTP) wird unabhängig nachverfolgt, sodass bereits erfolgreiche Kanäle bei einer Wiederholung nicht doppelt gesendet werden.

### Verlaufs-Weiterleitung (ntfy & Telegram)
Optional können neue Verlaufseinträge über ein separates ntfy-Thema und/oder Telegram weitergeleitet werden (jeweils eigene RAM-Warteschlange mit bis zu **8 Einträgen**, 3 Versuche mit 30 s Abstand).

### Telegram-Chat-Befehle
Bei aktiviertem Telegram und erlaubten Chat-Befehlen fragt das Gerät `getUpdates` regelmäßig ab und reagiert auf Nachrichten aus dem konfigurierten Chat:
- `take photo`, `/foto`, `/photo`, `/snap`, `/bild`: Aktuelles Kamerabild senden
- `/status`: WLAN-, IP-, RSSI-, Kamera- und Speicherstatus senden
- `/hilfe`, `/help`, `/start`: Befehlsübersicht senden

**Sicherheitshinweis:** Zugangsdaten, SMTP-Passwort und Telegram-Bot-Token werden unverschlüsselt in `/config.json` und `/config.xml` gespeichert. Für HTTPS/TLS zu ntfy, Telegram und SMTP wird das eingebettete CA-Bundle (`certs/x509_crt_bundle.bin`) verwendet; die Zertifikatsprüfung benötigt eine korrekt gestellte Uhr. ntfy erlaubt auch unverschlüsseltes HTTP. SMTP verwendet auf Port 465 direkt TLS und ansonsten STARTTLS, **falls der Server es anbietet**; ohne STARTTLS fährt der Client unverschlüsselt fort. Deshalb nur einen vertrauenswürdigen Server mit TLS verwenden. `CORE_DEBUG_LEVEL` muss unter `4` bleiben, damit `HTTPClient` keine API-URLs mit Bot-Token protokolliert.

## Bauen, Flashen & Testen

1. Firmware kompilieren & flashen:
   - ESP32-S3-CAM: `pio run -e esp32s3_n16r8 -t upload`
   - ESP32-C3 SuperMini: `pio run -e esp32c3_supermini -t upload`
   - Alternativ über die Weboberfläche im Tab **Über** → *Firmware-Update (Web-OTA)*.
   - Nur bauen: `pio run -e esp32c3_supermini`. Ergebnis für ein OTA-Update: `.pio/build/esp32c3_supermini/firmware.bin`. Beim ersten seriellen Flashen den PlatformIO-Upload verwenden; er schreibt neben der Firmware auch die benötigten Boot- und Partitionsdaten.
   - Änderungen des Partitionslayouts können vorhandene Dateisystemdaten unzugänglich machen. `pio run -t uploadfs` überschreibt das Dateisystem und ist für ein normales Firmware-Update nicht erforderlich.
2. Komplette Test- & Build-Suite ausführen:
   - **Windows (PowerShell):** `powershell -ExecutionPolicy Bypass -File scripts/test.ps1` (mit `-SkipFirmware` nur Host-C++- und Web-UI-Tests)
   - **Linux/macOS:** `bash scripts/test.sh` (mit `--skip-firmware` nur Host-/UI-Tests)
   - **Einzelne Host-Tests:**
     - C++-Unit-Tests: `g++ -std=c++17 -O2 -Wall -Wextra -Werror -Itest/host/stubs -Isrc -I.pio/libdeps/esp32s3_n16r8/ArduinoJson/src test/host/test_config_trigger.cpp src/ConfigValidation.cpp src/Trigger.cpp -o host_tests.exe`
     - Web-UI-/JS-Integrität & Request-Queue: `node test/host/test_web_requests.js`
   - **CI-Workflow:** [`.github/workflows/ci.yml`](.github/workflows/ci.yml) baut beide Firmware-Targets und führt die Host-/UI-Tests bei Push und Pull Requests automatisch aus.

## Erstzugriff

1. Mit dem Access Point des Geräts verbinden (Standard-SSID `esp32-contact-monitor`, öffentliches Standardpasswort `12345678`).
2. `https://192.168.4.1` öffnen und die Browserwarnung für das selbstsignierte ECDSA-Zertifikat bestätigen.
3. Mit Benutzer `admin` und dem Standardpasswort `feuerwehr123` anmelden. Beim ersten Login ist ein Passwortwechsel (8 bis 128 Zeichen) verpflichtend.
4. Im Tab **WLAN** den gewünschten *Anzeigenamen (GUI-Titel)* (Standard: `Kontaktüberwachung`), das WLAN-Netzwerk sowie ein individuelles AP-Passwort einstellen.

## Datum und Uhrzeit

Im Tab **WLAN → Datum, Uhrzeit & Zeitzone** lässt sich auf beiden Geräten:

1. Datum und Uhrzeit eingeben und mit **Uhrzeit setzen** übernehmen oder mit **Browser-Zeit übernehmen** die Uhr des Computers beziehungsweise Telefons verwenden.
2. NTP einschalten und einen Zeitserver angeben. Standard ist `pool.ntp.org`; zusätzlich konfiguriert die Firmware `time.nist.gov`.
3. Eine Zeitzone auswählen und mit **Zeiteinstellungen speichern** dauerhaft sichern. Die Voreinstellung für Mitteleuropa berücksichtigt Sommer- und Winterzeit.

Die manuell gesetzte Uhr ist keine dauerhaft gespeicherte Echtzeituhr und muss nach einem Neustart ohne NTP erneut gestellt werden. Bei aktivem NTP kann eine spätere Synchronisierung eine manuelle Einstellung überschreiben. Der Verlauf zeigt Zeiten im Browser in dessen lokaler Zeitzone; vor gültiger Gerätezeit wird die Laufzeit angezeigt. Die Gerätezeit und ihre Quelle stehen im Status.

## Aufbau des Quellcodes

| Datei | Aufgabe |
|---|---|
| [`src/main.cpp`](src/main.cpp) | Arduino-Einstiegspunkte `setup()` und `loop()`, Startreihenfolge, WLAN, Uhr, Watchdog, Status-LED und I/O-Task. |
| [`src/ConfigManager.h`](src/ConfigManager.h), [`src/ConfigManager.cpp`](src/ConfigManager.cpp) | Struktur `Config`, Standardwerte, Laden und Speichern von JSON und XML, Werksreset. |
| [`src/ConfigValidation.cpp`](src/ConfigValidation.cpp) | Prüfung von Konfiguration, Passwörtern, zulässigen GPIOs, URLs, Telegram-Daten, Kamera- und Zeiteinstellungen. |
| [`src/Trigger.cpp`](src/Trigger.cpp), [`src/Trigger.h`](src/Trigger.h) | Initialisierung und entprellte Abfrage der Eingänge, Ausgangslogik und Übergabe von Alarmen an die Warteschlange. |
| [`src/TempSensor.cpp`](src/TempSensor.cpp), [`src/TempSensor.h`](src/TempSensor.h), [`src/TempMonitor.h`](src/TempMonitor.h) | 1-Wire-Treiber für DS18B20, Schwellwert-/Hysterese-/Verzögerungslogik (Frost/Kühlung) sowie Sofortabfrage. |
| [`src/CameraManager.cpp`](src/CameraManager.cpp), [`src/CameraManager.h`](src/CameraManager.h) | S3-Kamera, JPEG-Aufnahme und Drehung sowie Gesichtserkennung; C3-Implementierung ohne Kamerafunktion. |
| [`src/WebUI.cpp`](src/WebUI.cpp), [`src/WebUI.h`](src/WebUI.h) | HTTPS-/HTTP-Server, Routing, REST-artige Endpunkte, Platzhalter-Auflösung und WLAN-Neukonfiguration. |
| [`src/WebCert.cpp`](src/WebCert.cpp), [`src/WebCert.h`](src/WebCert.h) | Laden, Speichern und Erzeugen des selbstsignierten ECDSA-Zertifikats (`/https.pem` inkl. `.bak`). |
| [`src/WebHttp.cpp`](src/WebHttp.cpp), [`src/WebHttp.h`](src/WebHttp.h) | 4-Slot-`SessionStore`, Formular-Parser (`FormData`), HTTP-Chunk-Writer und Template-Streaming. |
| [`src/WebTemplates.cpp`](src/WebTemplates.cpp), [`src/WebTemplates.h`](src/WebTemplates.h) | Eingebettete HTML-, CSS- und JavaScript-Vorlagen für Login, Passwortwechsel und Hauptoberfläche. |
| [`src/WebWorkers.cpp`](src/WebWorkers.cpp), [`src/WebWorkers.h`](src/WebWorkers.h) | FreeRTOS-Tasks (`mailTask`, `faceTask`), Verlaufsweiterleitung, Telegram-Polling und TLS-Heap-Koordination. |
| [`src/MailQueue.h`](src/MailQueue.h) | Begrenzte Alarmwarteschlange mit kanalweisen Erfolgsmarkierungen und Wiederholungen. |
| [`src/EventRing.h`](src/EventRing.h), [`src/EventLog.cpp`](src/EventLog.cpp), [`src/EventForwardQueue.h`](src/EventForwardQueue.h) | Flüchtiger Ereignis-Ringspeicher, JSON-Ausgabe und separate Warteschlangen zur Verlaufsweiterleitung. |
| [`src/Mailer.cpp`](src/Mailer.cpp) | SMTP-Verbindung, Anmeldung, Nachrichtenformat und optionale JPEG-Anhänge. |
| [`src/Ntfy.cpp`](src/Ntfy.cpp), [`src/Telegram.cpp`](src/Telegram.cpp) | Versand über ntfy und Telegram; Telegram ruft zusätzlich Chat-Befehle ab. |
| [`src/TelegramCommand.h`](src/TelegramCommand.h), [`src/TelegramResponse.h`](src/TelegramResponse.h) | Erkennung erlaubter Telegram-Befehle und Prüfung der API-Antworten. |
| [`src/HttpsTransport.cpp`](src/HttpsTransport.cpp) | Gemeinsame Sperre und CA-Bundle für ausgehende Transportverbindungen. |
| [`src/TimeUtil.h`](src/TimeUtil.h), [`src/WifiPower.h`](src/WifiPower.h), [`src/DebugLog.h`](src/DebugLog.h) | Zeitvalidierung und Formatierung, Regelung der WLAN-Sendeleistung und serielle Diagnose. |

Die Web- und Versandlogik ist modular auf `WebUI`, `WebCert`, `WebHttp`, `WebTemplates` und `WebWorkers` aufgeteilt. Die Build-Umgebungen stehen in [`platformio.ini`](platformio.ini), die C3-Partitionen in [`partitions_ota.csv`](partitions_ota.csv). Unter `test/host` liegen Host-Tests und Arduino-Stubs, unter `scripts` die lokalen Test-Runner.

## Hardware, Schaltplan & Gehäuse

Im Ordner [`hardware/`](hardware) liegen die Fertigungs- und Gehäusedateien für das ESP32-C3-SuperMini-Board:

- **Platine & Schaltplan (EasyEDA):** [`hardware/EasyEDA/`](hardware/EasyEDA) enthält Schaltplan (`SCH_ESP32-C3-Super-Mini-Board_2026-12-14.json`) und PCB-Layout (`PCB_PCB_ESP32-C3-Super-Mini-Board_2026-12-14.json`) inkl. Eingangsbeschaltung (`IN1`, `IN2`, `IN3`), Ausgang (`OUT`) und Step-Down-Versorgung.
- **3D-Gehäuse:** [`hardware/Gehäuse/`](hardware/Gehäuse) enthält druckfertige STL-Dateien (`Gehäuse.stl`, `Oberteil.stl`, `Unterteil.stl`, `Deckel.stl`, `Boden.stl`) sowie die DesignSpark-Mechanical-Quelldateien (`Gehäuse.rsdocx`, `Gehäuse2.rsdocx`).

## Programmablauf

### Start und laufender Betrieb

1. `setup()` liest den Reset-Grund, startet die serielle Ausgabe mit 115200 Baud und schreibt den ersten Verlaufseintrag. Nach einem Fehler-Reset ist die anfängliche Wartezeit länger.
2. LittleFS wird eingebunden, anschließend lädt `ConfigManager::load()` die Konfiguration. Das Programm setzt Zeitzone und Weiterleitungswarteschlangen und übernimmt die beim Start aktive Konfiguration in `activeCfg`.
3. Das Gerät startet im Modus Access Point plus WLAN-Station. Es versucht, sich mit einer gespeicherten SSID zu verbinden, und öffnet einen eigenen Access Point für die Einrichtung.
4. Kamera, Webserver und Trigger werden initialisiert. Auf dem C3 meldet `CameraManager` die Kamera als nicht unterstützt. Der Webserver startet außerdem den Versand-Task und, nur bei unterstützter Kamera, den Erkennungs-Task.
5. Ein separater `ioTask` fragt Eingänge, Reset-Taste und LED regelmäßig ab. Wenn dessen Erstellung fehlschlägt, übernimmt `loop()` diese Aufgaben. Der Task-Watchdog wird zurückgesetzt.
6. `loop()` bearbeitet WLAN-Neukonfiguration, Verbindungszustand, Wiederverbindung, NTP und Sendeleistung. Alle 30 Sekunden gibt `DIAG` Heap- und Laufzeitwerte aus.

**LittleFS:** `LittleFS.begin(true)` kann das Dateisystem bei einem fehlgeschlagenen Einbinden formatieren. Konfiguration und Zertifikat sollten deshalb bei Bedarf extern gesichert werden.

### Konfiguration und Persistenz

`ConfigManager::load()` beginnt mit Standardwerten und versucht zuerst `/config.json`, bei nicht lesbarem JSON anschließend `/config.xml`. Die geladene Konfiguration wird validiert. Ungültige Werte führen zu Standardwerten; die ungültige Datei bleibt unverändert. Es gibt keine automatische XML-Ausweichprüfung nach einer bereits lesbaren, aber inhaltlich ungültigen JSON-Datei.

Beim Speichern wird ein geprüfter Kandidat jeweils in eine temporäre JSON- und XML-Datei geschrieben. Die bestehende Zieldatei wird beim Ersetzen kurzzeitig als `.bak` gesichert. Beide Schreibvorgänge müssen erfolgreich sein; sie bilden jedoch keine gemeinsame Transaktion. Bei einem teilweisen Fehler können sich die beiden Dateien unterscheiden. Beim nächsten Laden hat lesbares JSON Vorrang.

Die Weboberfläche behält bei leeren Passwortfeldern den bisherigen Wert. Die Validierung prüft unter anderem Hostnamen, Passwortlängen, Zeitzone, Ports, Kamerawinkel und eindeutige GPIO-Zuordnung. Ein Wert `-1` deaktiviert einen dafür vorgesehenen I/O-Pin. GPIO- und bestimmte Ausgangsänderungen benötigen einen Neustart, weil `activeCfg` die beim Start tatsächlich initialisierten Pins beschreibt. Der Werksreset über die BOOT-Taste löscht die Konfigurationsdateien und startet das Gerät neu.

### Eingänge und Ausgang

`Trigger::begin()` richtet die drei Eingänge entsprechend ihrem Aktiv-Pegel mit Pull-up beziehungsweise Pull-down ein. `Trigger::loop()` entprellt Pegeländerungen 50 ms lang:

- **IN2 und IN3:** Ein Wechsel auf den aktiven Pegel aktiviert den logischen Ausgang und übergibt eine Alarmnachricht an `WebUI::startMailTask()`. Der Rückwechsel wird protokolliert.
- **IN1:** Ein Wechsel auf den aktiven Pegel setzt den Ausgang zurück.
- **Ausgang:** Je nach aktiver Konfiguration dauerhaft HIGH oder blinkend mit 500 ms pro Zustand. Über die Oberfläche sind Rücksetzen, Umschalten und ein fünfsekündiger Ausgangstest möglich.

Die Benachrichtigung erfolgt asynchron. Ein deaktivierter Ausgang verhindert nicht die Alarmvormerkung. Optional fordert ein erfolgreicher Versand das Rücksetzen des Ausgangs an.

### Kamera und Personenerkennung

Auf dem S3 initialisiert `CameraManager::begin()` den konfigurierten Sensor. Mit PSRAM wird ein SVGA-JPEG-Framebuffer verwendet, ohne PSRAM QVGA. Ein Mutex schützt Sensor und Framebuffer; `CameraImage` verwaltet den Speicher eines kopierten JPEGs.

`captureJpeg()` liefert ein JPEG für Vorschau oder Versand. Die Spiegelung und 180°-Drehung werden am Sensor eingestellt. Für 90° und 270° dekodiert die Firmware das JPEG, dreht die Pixel im Speicher und kodiert es erneut. Diese Drehung benötigt PSRAM. Fehler werden protokolliert und die Aufnahme schlägt fehl, statt unbemerkt ein ungedrehtes Bild zu liefern.

`faceTask` führt bei aktivierter Personenerkennung periodisch `detectFaces()` aus. Dabei wird das Bild für die zweistufige Gesichtserkennung dekodiert und bei Bedarf gedreht. Die Erkennung pausiert unter anderem bei laufendem Versand, OTA oder zu geringem freiem Speicher. Optional sind zwei aufeinanderfolgende Treffer erforderlich; nach einem akzeptierten Ereignis verhindert die konfigurierte Abklingzeit weitere Auslösungen. Es handelt sich technisch um Gesichtserkennung und nicht um eine allgemeine zuverlässige Personenerkennung.

### Alarmversand und Verlauf

`WebUI::startMailTask()` legt Trigger, Erkennungen und Testnachrichten in `MailQueue` ab und weckt den Versand-Task. Der Task erstellt für jeden Versuch eine Konfigurationskopie, beschafft bei Bedarf ein Bild und bearbeitet ntfy, Telegram und SMTP. Erfolgreiche Kanäle werden markiert, sodass bei einem späteren Versuch nur offene Kanäle erneut gesendet werden. Abhängig vom Fehler kann eine Nachricht ohne Bild versendet werden.

`EventLog::add()` schreibt zusätzlich kurze Ereignisse mit Sequenznummer, Bereich, Stufe und Laufzeit in den geschützten Ringspeicher. `/events` streamt das JSON in kleinen Stücken, damit nicht der gesamte Verlauf als großer temporärer String im Heap liegen muss. Das aktuelle Alter wird bei gültiger Systemzeit für die Zeitdarstellung verwendet. Manuelle Zeitänderungen können daher auch die angezeigten Zeiten früherer Einträge verschieben.

Die Weiterleitung des Verlaufs an ntfy und Telegram nutzt eigene Warteschlangen. Ein Zielwechsel verwirft dessen ausstehende Einträge; ein bereits laufender Versand kann noch das alte Ziel erreichen. Warteschlangen und Verlauf liegen im RAM und gehen bei Neustart oder Stromausfall verloren. Erneute Versuche können bei unklarer Serverantwort doppelte Nachrichten verursachen.

### Webserver und Schnittstellen

Die Oberfläche ist als HTML, CSS und JavaScript in [`src/WebTemplates.cpp`](src/WebTemplates.cpp) eingebettet und wird mit der Firmware ausgeliefert. `WebCert` erzeugt bei Bedarf ein selbstsigniertes ECDSA-Zertifikat und speichert Zertifikat und privaten Schlüssel in LittleFS. Nach dem Login verwendet der Server ein `Secure`-/`HttpOnly`-/`SameSite=Strict`-Sitzungscookie; bis zu vier Sitzungen sind vorgesehen. Die HTTPS-Oberfläche lässt aus Speichergründen nur eine offene Server-Verbindung gleichzeitig zu.

| HTTPS-Endpunkt | Methode | Zweck |
|---|---|---|
| `/`, `/login`, `/change-password`, `/logout` | GET bzw. POST | Oberfläche, Anmeldung, erforderlicher Erstpasswortwechsel und Abmeldung. |
| `/status`, `/events` | GET | Statusdaten beziehungsweise Ereignisverlauf als JSON. |
| `/camera/snapshot` | GET | Aktuelles JPEG; ohne verfügbare Kamera Fehlerantwort. |
| `/temperature` | GET | Aktueller DS18B20-Messwert und Schwellwertstatus (JSON; mit `?refresh=1` Live-Messung). |
| `/scan`, `/save` | GET bzw. POST | WLAN-Suche beziehungsweise validiertes Speichern eines Formulars. |
| `/send`, `/mail_status` | POST bzw. GET | Testnachricht vormerken und ihren Status abfragen. |
| `/output-reset`, `/output-test` | POST | Ausgang zurücksetzen beziehungsweise testen. |
| `/set-time` | POST | Gerätezeit über lokalen Datumswert oder Unix-Zeit setzen. |
| `/restart`, `/ota` | GET bzw. POST | Gerät neu starten beziehungsweise Firmware aktualisieren. |

Geschützte Funktionen verlangen eine gültige Anmeldung. Auf Port 80 werden GET- und HEAD-Anfragen auf HTTPS umgeleitet; andere Methoden werden abgelehnt. Die Browserfunktion `apiFetch()` reiht Anfragen ein, wiederholt einen fehlgeschlagenen GET-Netzwerkzugriff einmal und spielt POST-Anfragen nicht automatisch erneut ab. Bei wenig Heap können bestehende Webverbindungen für einen ausgehenden TLS-Versand geschlossen werden.

### Netzwerktransporte

`HttpsTransport` serialisiert ausgehende Verbindungen und stellt das eingebettete CA-Bundle bereit. `Mailer` implementiert SMTP mit `EHLO`, optionalem STARTTLS beziehungsweise direktem TLS auf Port 465, Authentifizierung und MIME-Nachricht. `Ntfy` sendet Text oder JPEG an das konfigurierte Thema. `Telegram` verwendet `sendMessage` beziehungsweise `sendPhoto` und prüft HTTP- und API-Antwort.

Wenn Telegram-Befehle aktiviert sind, fragt der Versand-Task regelmäßig `getUpdates` ab. `TelegramCommand.h` wertet nur Nachrichten aus dem konfigurierten Chat aus und ordnet sie Foto-, Status- oder Hilfe-Befehlen zu. Netzwerk und Zustellserver können ausfallen; das System ist kein alleiniger sicherheitskritischer Alarmierungsweg.

## Diagnose und Tests

- Serieller Monitor: `pio device monitor -b 115200 -e esp32c3_supermini` beziehungsweise mit `-e esp32s3_n16r8`.
- `START`, `WLAN`, `KAMERA`, `WEB`, `MAIL`, `SMTP`, `NTFY`, `TELEGRAM` und `DIAG` kennzeichnen Diagnosebereiche. Der Reset-Grund kann unter anderem auf Watchdog, Softwarefehler oder Unterspannung hinweisen; eine Spannungsmessung ersetzt das nicht.
- Der Status zeigt unter anderem freien Heap, größten nutzbaren Speicherblock beziehungsweise Speicherinformationen, Verbindungszustand, Kamera und Warteschlangen. Der Verlauf enthält zusätzliche Fehler und Zustandswechsel.
- `test/host/test_config_trigger.cpp` prüft Validierung (inkl. IN2/IN3-Symbole und Kameradrehung), Trigger, Warteschlangen, Telegram-Befehle, Zeitfunktionen und WLAN-Regelung. `test/host/test_web_requests.js` prüft `<script>`-Syntax, DOM-IDs, Platzhalter-Auflösung und das Verhalten der `apiFetch`-Anfragenwarteschlange.
- Ein erfolgreicher Build oder Host-Test ersetzt keinen Test der tatsächlichen Verkabelung, Funkverbindung, Uhrzeit, Zustellung und Stromversorgung am jeweiligen Gerät.

## Lizenz

Dieses Projekt steht unter der [MIT-Lizenz](LICENSE) © 2026 Markus Strauß.
