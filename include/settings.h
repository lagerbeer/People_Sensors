#pragma once
#include <Arduino.h>

struct MqttConfig {
  bool enabled = false;
  String host;
  uint16_t port = 1883;
  String user;
  String pass;
};

MqttConfig loadMqttConfig();
void saveMqttConfig(const MqttConfig &cfg);

bool loadBuzzerEnabled();
void saveBuzzerEnabled(bool enabled);

struct AuthConfig {
  bool enabled = false;
  String user = "admin";
  String pass;
};

AuthConfig loadAuthConfig();
void saveAuthConfig(const AuthConfig &cfg);

struct NetConfig {
  bool staticEnabled = false;
  String ip;
  String gateway;
  String subnet;
  String dns;
};

NetConfig loadNetConfig();
void saveNetConfig(const NetConfig &cfg);
