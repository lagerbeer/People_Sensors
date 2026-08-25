#pragma once
#include <Arduino.h>

// Rolling 24h occupancy chart: 48 buckets of 30 minutes each, keyed by
// wall-clock time so each bucket naturally overwrites its own value from
// 24h ago. Requires NTP sync; a no-op until then.
void occupancyTick(bool present, uint32_t dtMs);
String occupancyToJson();
