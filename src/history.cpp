#include "history.h"
#include "config.h"
#include <ArduinoJson.h>
#include <time.h>

struct HistoryEvent {
  time_t ts;
  bool present;
};

static HistoryEvent events[HISTORY_SIZE];
static uint8_t head = 0;
static uint8_t count = 0;

void historyInit() {
  head = 0;
  count = 0;
}

void historyAddEvent(bool present) {
  events[head] = {time(nullptr), present};
  head = (head + 1) % HISTORY_SIZE;
  if (count < HISTORY_SIZE) count++;
}

String historyToJson() {
  JsonDocument doc;
  doc["type"] = "history";
  JsonArray arr = doc["events"].to<JsonArray>();
  // newest first
  for (uint8_t i = 0; i < count; i++) {
    uint8_t idx = (head + HISTORY_SIZE - 1 - i) % HISTORY_SIZE;
    JsonObject o = arr.add<JsonObject>();
    o["ts"] = (uint32_t)events[idx].ts;
    o["present"] = events[idx].present;
  }
  String out;
  serializeJson(doc, out);
  return out;
}
