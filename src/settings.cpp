#include "settings.h"
#include <Preferences.h>

static const char *NS = "peoplesensor";

MqttConfig loadMqttConfig() {
  MqttConfig cfg;
  Preferences prefs;
  prefs.begin(NS, true);
  cfg.enabled = prefs.getBool("mqtt_en", false);
  cfg.host = prefs.getString("mqtt_host", "");
  cfg.port = prefs.getUShort("mqtt_port", 1883);
  cfg.user = prefs.getString("mqtt_user", "");
  cfg.pass = prefs.getString("mqtt_pass", "");
  prefs.end();
  return cfg;
}

void saveMqttConfig(const MqttConfig &cfg) {
  Preferences prefs;
  prefs.begin(NS, false);
  prefs.putBool("mqtt_en", cfg.enabled);
  prefs.putString("mqtt_host", cfg.host);
  prefs.putUShort("mqtt_port", cfg.port);
  prefs.putString("mqtt_user", cfg.user);
  prefs.putString("mqtt_pass", cfg.pass);
  prefs.end();
}

bool loadBuzzerEnabled() {
  Preferences prefs;
  prefs.begin(NS, true);
  bool en = prefs.getBool("buzzer_en", true);
  prefs.end();
  return en;
}

void saveBuzzerEnabled(bool enabled) {
  Preferences prefs;
  prefs.begin(NS, false);
  prefs.putBool("buzzer_en", enabled);
  prefs.end();
}

AuthConfig loadAuthConfig() {
  AuthConfig cfg;
  Preferences prefs;
  prefs.begin(NS, true);
  cfg.enabled = prefs.getBool("auth_en", false);
  cfg.user = prefs.getString("auth_user", "admin");
  cfg.pass = prefs.getString("auth_pass", "");
  prefs.end();
  return cfg;
}

void saveAuthConfig(const AuthConfig &cfg) {
  Preferences prefs;
  prefs.begin(NS, false);
  prefs.putBool("auth_en", cfg.enabled);
  prefs.putString("auth_user", cfg.user);
  prefs.putString("auth_pass", cfg.pass);
  prefs.end();
}

NetConfig loadNetConfig() {
  NetConfig cfg;
  Preferences prefs;
  prefs.begin(NS, true);
  cfg.staticEnabled = prefs.getBool("net_static", false);
  cfg.ip = prefs.getString("net_ip", "");
  cfg.gateway = prefs.getString("net_gw", "");
  cfg.subnet = prefs.getString("net_sn", "255.255.255.0");
  cfg.dns = prefs.getString("net_dns", "");
  prefs.end();
  return cfg;
}

void saveNetConfig(const NetConfig &cfg) {
  Preferences prefs;
  prefs.begin(NS, false);
  prefs.putBool("net_static", cfg.staticEnabled);
  prefs.putString("net_ip", cfg.ip);
  prefs.putString("net_gw", cfg.gateway);
  prefs.putString("net_sn", cfg.subnet);
  prefs.putString("net_dns", cfg.dns);
  prefs.end();
}
