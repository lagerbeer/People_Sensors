#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

// All hardware/side-effecting actions (from the websocket, MQTT, etc.) are
// funneled through this single queue and drained by the main loop(), which
// is the only task allowed to touch the radar UART. That avoids any race
// between the AsyncTCP task and the sensor read in loop().
//
// Fixed-size char buffers (not String) so the struct is safe to memcpy
// through a FreeRTOS queue.

enum CmdType {
  CMD_ENG_ON,
  CMD_ENG_OFF,
  CMD_SET_MAX_GATES,
  CMD_SET_SENS,
  CMD_RESTART_SENSOR,
  CMD_FACTORY_RESET,
  CMD_RESTART_DEVICE,
  CMD_RESET_WIFI,
  CMD_SET_BUZZER,
  CMD_SET_MQTT_CONFIG,
  CMD_SET_AUTH,
  CMD_SET_NETWORK
};

struct Command {
  CmdType type;
  uint16_t a = 0;
  uint16_t b = 0;
  uint16_t c = 0;
  uint8_t gate = 0;
  bool flag = false;
  uint16_t port = 0;
  // Reused per command type:
  //  MQTT config:   str1=host str2=user str3=password(""=unchanged)
  //  Auth:          str1=username str3=password(""=unchanged)
  //  Network:       str1=ip str2=gateway str3=subnet str4=dns
  char str1[65] = {0};
  char str2[33] = {0};
  char str3[65] = {0};
  char str4[17] = {0};
};

extern QueueHandle_t cmdQueue;

inline void pushCommand(const Command &c) {
  xQueueSend(cmdQueue, &c, 0);
}
