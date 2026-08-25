#include "occupancy.h"
#include <ArduinoJson.h>
#include <time.h>

#define BUCKET_COUNT 48
#define BUCKET_SECONDS 1800 // 30 min

static float bucketSeconds[BUCKET_COUNT] = {0};
static int32_t lastSlot = -1;

void occupancyTick(bool present, uint32_t dtMs) {
  time_t now = time(nullptr);
  if (now < 1700000000) return; // NTP not synced yet

  int32_t slot = (now / BUCKET_SECONDS) % BUCKET_COUNT;
  if (slot != lastSlot) {
    bucketSeconds[slot] = 0; // entering this window fresh; clears the value from ~24h ago
    lastSlot = slot;
  }
  if (present) {
    bucketSeconds[slot] += dtMs / 1000.0f;
    if (bucketSeconds[slot] > BUCKET_SECONDS) bucketSeconds[slot] = BUCKET_SECONDS;
  }
}

String occupancyToJson() {
  JsonDocument doc;
  doc["type"] = "occupancy";
  JsonArray arr = doc["buckets"].to<JsonArray>();
  // Oldest to newest, starting from the slot right after the current one.
  int32_t start = (lastSlot + 1) % BUCKET_COUNT;
  for (int32_t i = 0; i < BUCKET_COUNT; i++) {
    int32_t idx = (start + i) % BUCKET_COUNT;
    uint8_t pct = (uint8_t)((bucketSeconds[idx] / (float)BUCKET_SECONDS) * 100.0f);
    arr.add(pct);
  }
  String out;
  serializeJson(doc, out);
  return out;
}
