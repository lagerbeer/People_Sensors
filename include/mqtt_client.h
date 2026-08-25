#pragma once
#include <Arduino.h>

void mqttBegin();
void mqttLoop();
void mqttApplyConfig(); // call after settings in NVS change, to reconnect with new params
bool mqttIsConnected();

void mqttPublishState(bool presence, uint16_t detectionDistance, bool movDetected, uint16_t movDistance,
                       uint8_t movEnergy, bool statDetected, uint16_t statDistance, uint8_t statEnergy,
                       bool engineering, bool buzzerEnabled, int rssi, uint32_t heapFree, uint32_t uptimeSec);
