#include "mqtt_client.h"
#include "config.h"
#include "commands.h"
#include "settings.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

static WiFiClient wifiClient;
static PubSubClient client(wifiClient);

static String NODE_ID;
static String BASE;
static String AVAIL_TOPIC;

static bool mqttEnabled = false;
static String mqttHost;
static uint16_t mqttPort = 1883;
static String mqttUser;
static String mqttPass;

static uint32_t lastAttempt = 0;

static String macNodeId() {
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  mac.toLowerCase();
  return mac;
}

static void addDeviceBlock(JsonDocument &doc) {
  JsonObject dev = doc["dev"].to<JsonObject>();
  JsonArray ids = dev["ids"].to<JsonArray>();
  ids.add(NODE_ID);
  dev["name"] = "People Sensor";
  dev["mf"] = "DIY";
  dev["mdl"] = "ESP32-C3 + HLK-LD2410C";
  dev["sw"] = FW_VERSION;
}

static void publishConfig(const char *component, const char *objId, JsonDocument &doc) {
  addDeviceBlock(doc);
  doc["avty_t"] = AVAIL_TOPIC;
  doc["uniq_id"] = NODE_ID + "_" + objId;
  String payload;
  serializeJson(doc, payload);
  String topic = String(MQTT_DISCOVERY_PREFIX) + "/" + component + "/" + NODE_ID + "/" + objId + "/config";
  client.publish(topic.c_str(), payload.c_str(), true);
}

static void publishSensor(const char *objId, const char *name, const char *devClass, const char *unit,
                           const char *valTpl, const char *entCat = nullptr) {
  JsonDocument doc;
  doc["name"] = name;
  doc["stat_t"] = BASE + "/state";
  doc["val_tpl"] = valTpl;
  if (devClass) doc["dev_cla"] = devClass;
  if (unit) doc["unit_of_meas"] = unit;
  if (entCat) doc["ent_cat"] = entCat;
  publishConfig("sensor", objId, doc);
}

static void publishBinarySensor(const char *objId, const char *name, const char *devClass, const char *valTpl) {
  JsonDocument doc;
  doc["name"] = name;
  doc["stat_t"] = BASE + "/state";
  doc["val_tpl"] = valTpl;
  if (devClass) doc["dev_cla"] = devClass;
  publishConfig("binary_sensor", objId, doc);
}

static void publishSwitch(const char *objId, const char *name, const char *valTpl, const char *entCat = nullptr) {
  JsonDocument doc;
  doc["name"] = name;
  doc["stat_t"] = BASE + "/state";
  doc["val_tpl"] = valTpl;
  doc["cmd_t"] = BASE + "/cmd/" + objId;
  doc["pl_on"] = "ON";
  doc["pl_off"] = "OFF";
  if (entCat) doc["ent_cat"] = entCat;
  publishConfig("switch", objId, doc);
}

static void publishButton(const char *objId, const char *name, const char *entCat = nullptr) {
  JsonDocument doc;
  doc["name"] = name;
  doc["cmd_t"] = BASE + "/cmd/" + objId;
  if (entCat) doc["ent_cat"] = entCat;
  publishConfig("button", objId, doc);
}

static void publishDiscovery() {
  publishBinarySensor("presence", "Presence", "occupancy", "{{ 'ON' if value_json.presence else 'OFF' }}");
  publishSensor("moving_distance", "Moving Distance", "distance", "cm", "{{ value_json.moving.distance }}");
  publishSensor("moving_energy", "Moving Energy", nullptr, "%", "{{ value_json.moving.energy }}");
  publishSensor("stationary_distance", "Stationary Distance", "distance", "cm", "{{ value_json.stationary.distance }}");
  publishSensor("stationary_energy", "Stationary Energy", nullptr, "%", "{{ value_json.stationary.energy }}");
  publishSensor("detection_distance", "Detection Distance", "distance", "cm", "{{ value_json.detectionDistance }}");
  publishSensor("rssi", "WiFi Signal", "signal_strength", "dBm", "{{ value_json.rssi }}", "diagnostic");
  publishSwitch("engineering_mode", "Engineering Mode", "{{ 'ON' if value_json.engineering else 'OFF' }}", "config");
  publishSwitch("buzzer", "Entry Chime", "{{ 'ON' if value_json.buzzer else 'OFF' }}", "config");
  publishButton("restart_sensor", "Restart Sensor", "config");
  publishButton("restart_device", "Restart Device", "config");
  publishButton("factory_reset", "Factory Reset Sensor", "config");
}

static void mqttCallback(char *topic, byte *payload, unsigned int length) {
  String t(topic);
  String suffix = t.substring(t.lastIndexOf('/') + 1);
  String msg;
  msg.reserve(length);
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];

  Command c;
  if (suffix == "restart_sensor") {
    c.type = CMD_RESTART_SENSOR;
  } else if (suffix == "restart_device") {
    c.type = CMD_RESTART_DEVICE;
  } else if (suffix == "factory_reset") {
    c.type = CMD_FACTORY_RESET;
  } else if (suffix == "engineering_mode") {
    c.type = (msg == "ON") ? CMD_ENG_ON : CMD_ENG_OFF;
  } else if (suffix == "buzzer") {
    c.type = CMD_SET_BUZZER;
    c.flag = (msg == "ON");
  } else {
    return;
  }
  pushCommand(c);
}

static void tryConnect() {
  bool ok;
  const char *willMsg = "offline";
  if (mqttUser.length()) {
    ok = client.connect(NODE_ID.c_str(), mqttUser.c_str(), mqttPass.c_str(), AVAIL_TOPIC.c_str(), 0, true, willMsg);
  } else {
    ok = client.connect(NODE_ID.c_str(), AVAIL_TOPIC.c_str(), 0, true, willMsg);
  }
  if (ok) {
    client.publish(AVAIL_TOPIC.c_str(), "online", true);
    publishDiscovery();
    String cmdTopic = BASE + "/cmd/#";
    client.subscribe(cmdTopic.c_str());
  }
}

void mqttBegin() {
  NODE_ID = macNodeId();
  BASE = String(MQTT_BASE_TOPIC) + "/" + NODE_ID;
  AVAIL_TOPIC = BASE + "/status";
  client.setCallback(mqttCallback);
  mqttApplyConfig();
}

void mqttApplyConfig() {
  MqttConfig cfg = loadMqttConfig();
  mqttEnabled = cfg.enabled;
  mqttHost = cfg.host;
  mqttPort = cfg.port;
  mqttUser = cfg.user;
  mqttPass = cfg.pass;

  if (client.connected()) client.disconnect();
  lastAttempt = 0; // force an immediate retry on the next mqttLoop()

  if (mqttEnabled && mqttHost.length()) {
    client.setServer(mqttHost.c_str(), mqttPort);
  }
}

void mqttLoop() {
  if (!mqttEnabled || mqttHost.isEmpty()) return;

  if (!client.connected()) {
    uint32_t now = millis();
    if (now - lastAttempt >= MQTT_RECONNECT_INTERVAL_MS) {
      lastAttempt = now;
      tryConnect();
    }
    return;
  }
  client.loop();
}

bool mqttIsConnected() {
  return mqttEnabled && client.connected();
}

void mqttPublishState(bool presence, uint16_t detectionDistance, bool movDetected, uint16_t movDistance,
                       uint8_t movEnergy, bool statDetected, uint16_t statDistance, uint8_t statEnergy,
                       bool engineering, bool buzzerEnabled, int rssi, uint32_t heapFree, uint32_t uptimeSec) {
  if (!mqttIsConnected()) return;

  JsonDocument doc;
  doc["presence"] = presence;
  doc["detectionDistance"] = detectionDistance;
  JsonObject mv = doc["moving"].to<JsonObject>();
  mv["detected"] = movDetected;
  mv["distance"] = movDistance;
  mv["energy"] = movEnergy;
  JsonObject st = doc["stationary"].to<JsonObject>();
  st["detected"] = statDetected;
  st["distance"] = statDistance;
  st["energy"] = statEnergy;
  doc["engineering"] = engineering;
  doc["buzzer"] = buzzerEnabled;
  doc["rssi"] = rssi;
  doc["heap"] = heapFree;
  doc["uptime"] = uptimeSec;

  String payload;
  serializeJson(doc, payload);
  String topic = BASE + "/state";
  client.publish(topic.c_str(), payload.c_str(), false);
}
