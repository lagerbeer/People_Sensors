#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <WiFiManager.h>
#include <Update.h>
#include <time.h>
#include <ld2410.h>

#include "config.h"
#include "commands.h"
#include "settings.h"
#include "feedback.h"
#include "history.h"
#include "occupancy.h"
#include "mqtt_client.h"
#include "webpage.h"

ld2410 radar;
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
WiFiManager wm;

AsyncCallbackWebHandler *rootHandler = nullptr;
AsyncCallbackWebHandler *updateHandler = nullptr;

bool engineeringModeOn = false;
uint32_t rebootAtMs = 0;

// Short per-chip suffix (from the factory MAC) so multiple boards flashed
// with this same firmware don't collide on mDNS hostname or WiFi setup AP
// name - e.g. "people-sensor-2c5d58" instead of a fixed name every board
// would otherwise share. Uses the last 3 bytes of WiFi.macAddress() (the
// NIC-specific portion) rather than ESP.getEfuseMac(), whose byte order is
// reversed relative to the printed MAC and would otherwise yield the
// vendor/OUI prefix - identical across boards from the same batch. Must be
// called after WiFi.mode() has run.
String deviceIdSuffix() {
  String mac = WiFi.macAddress(); // "AA:BB:CC:DD:EE:FF"
  mac.replace(":", "");
  mac.toLowerCase();
  return mac.substring(mac.length() - 6);
}

void applyAuth() {
  AuthConfig cfg = loadAuthConfig();
  const char *user = cfg.enabled ? cfg.user.c_str() : "";
  const char *pass = cfg.enabled ? cfg.pass.c_str() : "";
  if (rootHandler) rootHandler->setAuthentication(user, pass, AsyncAuthType::AUTH_BASIC);
  if (updateHandler) updateHandler->setAuthentication(user, pass, AsyncAuthType::AUTH_BASIC);
  ws.setAuthentication(user, pass, AsyncAuthType::AUTH_BASIC);
}

QueueHandle_t cmdQueue;

// ---------------------------------------------------------------------------
// JSON builders
// ---------------------------------------------------------------------------

String buildStateJson() {
  JsonDocument doc;
  doc["type"] = "state";
  doc["presence"] = radar.presenceDetected();
  doc["detectionDistance"] = radar.detectionDistance();

  JsonObject mv = doc["moving"].to<JsonObject>();
  mv["detected"] = radar.movingTargetDetected();
  mv["distance"] = radar.movingTargetDistance();
  mv["energy"] = radar.movingTargetEnergy();

  JsonObject st = doc["stationary"].to<JsonObject>();
  st["detected"] = radar.stationaryTargetDetected();
  st["distance"] = radar.stationaryTargetDistance();
  st["energy"] = radar.stationaryTargetEnergy();

  doc["engineering"] = engineeringModeOn;

  JsonArray gm = doc["gatesMoving"].to<JsonArray>();
  JsonArray gs = doc["gatesStationary"].to<JsonArray>();
  for (uint8_t i = 0; i < 9; i++) {
    gm.add(radar.movingEnergyAtGate(i));
    gs.add(radar.stationaryEnergyAtGate(i));
  }

  String out;
  serializeJson(doc, out);
  return out;
}

String buildConfigJson() {
  JsonDocument doc;
  doc["type"] = "config";

  char fw[20];
  snprintf(fw, sizeof(fw), "%u.%u.%02x", radar.firmware_major_version,
           radar.firmware_minor_version, (unsigned)radar.firmware_bugfix_version);
  doc["firmware"] = fw;

  doc["maxMovingGate"] = radar.max_moving_gate;
  doc["maxStationaryGate"] = radar.max_stationary_gate;
  doc["noOneTimeout"] = radar.sensor_idle_time;

  JsonArray ms = doc["motionSensitivity"].to<JsonArray>();
  JsonArray ss = doc["stationarySensitivity"].to<JsonArray>();
  for (uint8_t i = 0; i < 9; i++) {
    ms.add(radar.motion_sensitivity[i]);
    ss.add(radar.stationary_sensitivity[i]);
  }

  String out;
  serializeJson(doc, out);
  return out;
}

String formatUptime(uint32_t seconds) {
  uint32_t d = seconds / 86400;
  uint32_t h = (seconds % 86400) / 3600;
  uint32_t m = (seconds % 3600) / 60;
  uint32_t s = seconds % 60;
  char buf[32];
  if (d > 0) snprintf(buf, sizeof(buf), "%ud %uh %um", d, h, m);
  else if (h > 0) snprintf(buf, sizeof(buf), "%uh %um %us", h, m, s);
  else snprintf(buf, sizeof(buf), "%um %us", m, s);
  return String(buf);
}

String buildInfoJson() {
  JsonDocument doc;
  doc["type"] = "info";
  doc["ssid"] = WiFi.SSID();
  doc["rssi"] = WiFi.RSSI();
  doc["ip"] = WiFi.localIP().toString();
  doc["mac"] = WiFi.macAddress();
  doc["heap"] = ESP.getFreeHeap();
  doc["uptime"] = formatUptime(millis() / 1000);
  doc["appVersion"] = FW_VERSION;

  String out;
  serializeJson(doc, out);
  return out;
}

String buildSettingsJson() {
  JsonDocument doc;
  doc["type"] = "settings";
  doc["buzzerEnabled"] = feedbackBuzzerEnabled();

  MqttConfig cfg = loadMqttConfig();
  JsonObject m = doc["mqtt"].to<JsonObject>();
  m["enabled"] = cfg.enabled;
  m["host"] = cfg.host;
  m["port"] = cfg.port;
  m["user"] = cfg.user;
  m["hasPassword"] = cfg.pass.length() > 0;
  m["connected"] = mqttIsConnected();

  AuthConfig authCfg = loadAuthConfig();
  JsonObject a = doc["auth"].to<JsonObject>();
  a["enabled"] = authCfg.enabled;
  a["user"] = authCfg.user;

  NetConfig netCfg = loadNetConfig();
  JsonObject n = doc["network"].to<JsonObject>();
  n["static"] = netCfg.staticEnabled;
  n["ip"] = netCfg.ip;
  n["gateway"] = netCfg.gateway;
  n["subnet"] = netCfg.subnet;
  n["dns"] = netCfg.dns;

  String out;
  serializeJson(doc, out);
  return out;
}

// ---------------------------------------------------------------------------
// WebSocket
// ---------------------------------------------------------------------------

void handleWsCommand(const uint8_t *data, size_t len) {
  JsonDocument doc;
  if (deserializeJson(doc, data, len) != DeserializationError::Ok) return;

  const char *cmd = doc["cmd"] | "";
  Command c;

  if (strcmp(cmd, "engineeringMode") == 0) {
    bool value = doc["value"] | false;
    c.type = value ? CMD_ENG_ON : CMD_ENG_OFF;
  } else if (strcmp(cmd, "setMaxGates") == 0) {
    c.type = CMD_SET_MAX_GATES;
    c.a = doc["moving"] | 8;
    c.b = doc["stationary"] | 8;
    c.c = doc["timeout"] | 5;
  } else if (strcmp(cmd, "setSensitivity") == 0) {
    c.type = CMD_SET_SENS;
    c.gate = doc["gate"] | 0;
    c.a = doc["moving"] | 50;
    c.b = doc["stationary"] | 50;
  } else if (strcmp(cmd, "restartSensor") == 0) {
    c.type = CMD_RESTART_SENSOR;
  } else if (strcmp(cmd, "factoryReset") == 0) {
    c.type = CMD_FACTORY_RESET;
  } else if (strcmp(cmd, "restartDevice") == 0) {
    c.type = CMD_RESTART_DEVICE;
  } else if (strcmp(cmd, "resetWifi") == 0) {
    c.type = CMD_RESET_WIFI;
  } else if (strcmp(cmd, "setBuzzer") == 0) {
    c.type = CMD_SET_BUZZER;
    c.flag = doc["enabled"] | true;
  } else if (strcmp(cmd, "setMqttConfig") == 0) {
    c.type = CMD_SET_MQTT_CONFIG;
    c.flag = doc["enabled"] | false;
    c.port = doc["port"] | 1883;
    const char *host = doc["host"] | "";
    const char *user = doc["user"] | "";
    const char *pass = doc["password"] | "";
    strlcpy(c.str1, host, sizeof(c.str1));
    strlcpy(c.str2, user, sizeof(c.str2));
    strlcpy(c.str3, pass, sizeof(c.str3));
  } else if (strcmp(cmd, "setAuth") == 0) {
    c.type = CMD_SET_AUTH;
    c.flag = doc["enabled"] | false;
    const char *user = doc["username"] | "admin";
    const char *pass = doc["password"] | "";
    strlcpy(c.str1, user, sizeof(c.str1));
    strlcpy(c.str3, pass, sizeof(c.str3));
  } else if (strcmp(cmd, "setNetwork") == 0) {
    c.type = CMD_SET_NETWORK;
    c.flag = doc["staticEnabled"] | false;
    const char *ip = doc["ip"] | "";
    const char *gw = doc["gateway"] | "";
    const char *sn = doc["subnet"] | "255.255.255.0";
    const char *dns = doc["dns"] | "";
    strlcpy(c.str1, ip, sizeof(c.str1));
    strlcpy(c.str2, gw, sizeof(c.str2));
    strlcpy(c.str3, sn, sizeof(c.str3));
    strlcpy(c.str4, dns, sizeof(c.str4));
  } else {
    return;
  }

  pushCommand(c);
}

void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
               void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    client->text(buildStateJson());
    client->text(buildConfigJson());
    client->text(buildInfoJson());
    client->text(buildSettingsJson());
    client->text(historyToJson());
    client->text(occupancyToJson());
  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo *info = (AwsFrameInfo *)arg;
    if (info->final && info->index == 0 && info->len == len && info->message_opcode == WS_TEXT) {
      handleWsCommand(data, len);
    }
  }
}

// ---------------------------------------------------------------------------
// Setup / loop
// ---------------------------------------------------------------------------

void setup() {
  Serial.begin(115200); // USB CDC debug console
  delay(200);

  // Hold BOOT for 3s at power-on/reset to clear a forgotten dashboard login
  // (WiFi credentials are untouched).
  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);
  delay(20);
  if (digitalRead(BOOT_BUTTON_PIN) == LOW) {
    Serial.println("BOOT held - checking for login reset...");
    uint32_t start = millis();
    bool stillHeld = true;
    while (millis() - start < AUTH_RESET_HOLD_MS) {
      if (digitalRead(BOOT_BUTTON_PIN) == HIGH) {
        stillHeld = false;
        break;
      }
      delay(50);
    }
    if (stillHeld) {
      Serial.println("Clearing dashboard login.");
      saveAuthConfig(AuthConfig());
    }
  }

  Serial0.begin(LD2410_BAUD, SERIAL_8N1, LD2410_RX_PIN, LD2410_TX_PIN);
#if LD2410_DEBUG_LOGGING
  radar.debug(Serial);
#endif
  bool radarBegan = radar.begin(Serial0);
  Serial.print("LD2410 radar begin(): ");
  Serial.println(radarBegan ? "ok" : "FAILED (no response on UART)");

  feedbackBegin();
  feedbackSetBuzzerEnabled(loadBuzzerEnabled());
  historyInit();

  cmdQueue = xQueueCreate(8, sizeof(Command));

  WiFi.mode(WIFI_STA);

  String suffix = deviceIdSuffix();
  String hostname = String(MDNS_HOSTNAME) + "-" + suffix;
  String portalSsid = String(WIFI_PORTAL_SSID) + "-" + suffix;
  Serial.print("Device hostname: ");
  Serial.println(hostname);

  wm.setConfigPortalTimeout(WIFI_PORTAL_TIMEOUT_S);
  wm.setHostname(hostname.c_str());

  NetConfig netCfg = loadNetConfig();
  if (netCfg.staticEnabled) {
    IPAddress ip, gw, sn, dns;
    if (ip.fromString(netCfg.ip) && gw.fromString(netCfg.gateway) && sn.fromString(netCfg.subnet)) {
      if (!dns.fromString(netCfg.dns)) dns = gw;
      wm.setSTAStaticIPConfig(ip, gw, sn, dns);
      Serial.println("Using static IP configuration");
    } else {
      Serial.println("Static IP settings invalid, falling back to DHCP");
    }
  }

  if (!wm.autoConnect(portalSsid.c_str())) {
    Serial.println("WiFi setup timed out, rebooting to retry...");
    delay(1000);
    ESP.restart();
  }
  Serial.print("WiFi connected, IP: ");
  Serial.println(WiFi.localIP());

  configTime(0, 0, NTP_SERVER1, NTP_SERVER2); // UTC; browser/HA render local time

  if (MDNS.begin(hostname.c_str())) {
    MDNS.addService("http", "tcp", 80);
    Serial.println("mDNS: http://" + hostname + ".local");
  }

  Serial.print("LD2410 requestFirmwareVersion(): ");
  Serial.println(radar.requestFirmwareVersion() ? "ok" : "FAILED (no ACK)");
  Serial.print("LD2410 requestCurrentConfiguration(): ");
  Serial.println(radar.requestCurrentConfiguration() ? "ok" : "FAILED (no ACK)");

  mqttBegin();

  ws.onEvent(onWsEvent);
  server.addHandler(&ws);

  rootHandler = &server.on("/", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", INDEX_HTML);
  });

  updateHandler = &server.on(
      "/update", AsyncWebRequestMethod::HTTP_POST,
      [](AsyncWebServerRequest *request) {
        bool ok = !Update.hasError();
        AsyncWebServerResponse *response = request->beginResponse(ok ? 200 : 500, "text/plain", ok ? "OK" : "FAIL");
        response->addHeader("Connection", "close");
        request->send(response);
        if (ok) rebootAtMs = millis() + 500;
      },
      [](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
        if (!index) {
          Serial.printf("OTA start: %s\n", filename.c_str());
          if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
            Update.printError(Serial);
          }
        }
        if (len) {
          if (Update.write(data, len) != len) {
            Update.printError(Serial);
          }
        }
        if (final) {
          if (Update.end(true)) {
            Serial.printf("OTA success: %u bytes\n", (unsigned)(index + len));
          } else {
            Update.printError(Serial);
          }
        }
      });

  applyAuth();

  server.begin();
  Serial.println("Web server started");
}

void loop() {
  radar.read();
  feedbackLoop();
  mqttLoop();

  bool presentNow = radar.presenceDetected();
  feedbackSetPresence(presentNow);
  {
    static bool lastPresenceForHistory = false;
    if (presentNow != lastPresenceForHistory) {
      historyAddEvent(presentNow);
      ws.textAll(historyToJson());
      lastPresenceForHistory = presentNow;
    }
  }

  {
    static uint32_t lastTick = millis();
    uint32_t nowMs = millis();
    uint32_t dtMs = nowMs - lastTick;
    lastTick = nowMs;
    if (dtMs > 5000) dtMs = 5000; // clamp in case loop() briefly stalled
    occupancyTick(presentNow, dtMs);
  }

  // Reboot if WiFi stays down too long - recovers a device that's mounted
  // somewhere hard to reach if the WiFi stack gets stuck.
  {
    static uint32_t wifiDownSince = 0;
    if (WiFi.status() != WL_CONNECTED) {
      if (wifiDownSince == 0) {
        wifiDownSince = millis();
      } else if (millis() - wifiDownSince > WIFI_WATCHDOG_TIMEOUT_MS) {
        Serial.println("WiFi down too long, rebooting...");
        delay(100);
        ESP.restart();
      }
    } else {
      wifiDownSince = 0;
    }
  }

  Command cmd;
  while (xQueueReceive(cmdQueue, &cmd, 0) == pdTRUE) {
    switch (cmd.type) {
      case CMD_ENG_ON:
        radar.requestStartEngineeringMode();
        engineeringModeOn = true;
        break;
      case CMD_ENG_OFF:
        radar.requestEndEngineeringMode();
        engineeringModeOn = false;
        break;
      case CMD_SET_MAX_GATES:
        radar.setMaxValues(cmd.a, cmd.b, cmd.c);
        radar.requestCurrentConfiguration();
        ws.textAll(buildConfigJson());
        break;
      case CMD_SET_SENS:
        radar.setGateSensitivityThreshold(cmd.gate, cmd.a, cmd.b);
        radar.requestCurrentConfiguration();
        ws.textAll(buildConfigJson());
        break;
      case CMD_RESTART_SENSOR:
        radar.requestRestart();
        break;
      case CMD_FACTORY_RESET:
        radar.requestFactoryReset();
        radar.requestRestart();
        break;
      case CMD_RESTART_DEVICE:
        rebootAtMs = millis() + 300;
        break;
      case CMD_RESET_WIFI:
        wm.resetSettings();
        rebootAtMs = millis() + 300;
        break;
      case CMD_SET_BUZZER:
        feedbackSetBuzzerEnabled(cmd.flag);
        saveBuzzerEnabled(cmd.flag);
        ws.textAll(buildSettingsJson());
        break;
      case CMD_SET_MQTT_CONFIG: {
        MqttConfig cfg = loadMqttConfig(); // preserve existing password if a blank one was submitted
        cfg.enabled = cmd.flag;
        cfg.host = String(cmd.str1);
        cfg.port = cmd.port;
        cfg.user = String(cmd.str2);
        if (strlen(cmd.str3) > 0) cfg.pass = String(cmd.str3);
        saveMqttConfig(cfg);
        mqttApplyConfig();
        ws.textAll(buildSettingsJson());
        break;
      }
      case CMD_SET_AUTH: {
        AuthConfig cfg;
        cfg.enabled = cmd.flag;
        cfg.user = String(cmd.str1);
        if (cfg.user.isEmpty()) cfg.user = "admin";
        AuthConfig existing = loadAuthConfig();
        cfg.pass = strlen(cmd.str3) > 0 ? String(cmd.str3) : existing.pass;
        if (cfg.enabled && cfg.pass.isEmpty()) cfg.enabled = false; // refuse to "enable" with no password set
        saveAuthConfig(cfg);
        applyAuth();
        ws.textAll(buildSettingsJson());
        break;
      }
      case CMD_SET_NETWORK: {
        NetConfig cfg;
        cfg.staticEnabled = cmd.flag;
        cfg.ip = String(cmd.str1);
        cfg.gateway = String(cmd.str2);
        cfg.subnet = String(cmd.str3);
        cfg.dns = String(cmd.str4);
        saveNetConfig(cfg);
        ws.textAll(buildSettingsJson());
        rebootAtMs = millis() + 800; // network changes only take effect after reconnecting
        break;
      }
    }
  }

  if (rebootAtMs != 0 && (int32_t)(millis() - rebootAtMs) >= 0) {
    ESP.restart();
  }

  static uint32_t lastState = 0, lastInfo = 0, lastMqtt = 0, lastOccupancy = 0;
  uint32_t now = millis();

  if (ws.count() > 0) {
    if (now - lastState >= WS_STATE_INTERVAL_MS) {
      lastState = now;
      ws.textAll(buildStateJson());
    }
    if (now - lastInfo >= WS_INFO_INTERVAL_MS) {
      lastInfo = now;
      ws.textAll(buildInfoJson());
    }
    if (now - lastOccupancy >= 30000) {
      lastOccupancy = now;
      ws.textAll(occupancyToJson());
    }
  }

  if (now - lastMqtt >= 1000) {
    lastMqtt = now;
    mqttPublishState(presentNow, radar.detectionDistance(), radar.movingTargetDetected(),
                      radar.movingTargetDistance(), radar.movingTargetEnergy(), radar.stationaryTargetDetected(),
                      radar.stationaryTargetDistance(), radar.stationaryTargetEnergy(), engineeringModeOn,
                      feedbackBuzzerEnabled(), WiFi.RSSI(), ESP.getFreeHeap(), millis() / 1000);
  }

  ws.cleanupClients();
}
