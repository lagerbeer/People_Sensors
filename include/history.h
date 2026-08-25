#pragma once
#include <Arduino.h>

void historyInit();
void historyAddEvent(bool present);
String historyToJson();
