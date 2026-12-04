#include "transit_parse.h"

#include <Arduino.h>  // firmware only file, not part of the preview build
#include <ArduinoJson.h>
#include <string.h>
#include "log.h"

namespace transit {

void buildResultFilter(JsonDocument& filter) {
  filter["status"] = true;
  filter["h"] = true;
  filter["m"] = true;
  filter["delay"] = true;
  filter["cancelled"] = true;
  filter["message"] = true;
  filter["error"] = true;
}

bool parseResult(const JsonDocument& doc, Departure& out) {
  const char* status = doc["status"] | "";
  out = Departure();

  if (strcmp(status, "not_found") == 0) {
    out.status = Status::NotFound;
    return true;
  }
  if (strcmp(status, "ok") != 0) {
    String dump;
    serializeJson(doc, dump);
    LOG_PRINTF("[transit] script status: %s, body: %s\n", *status ? status : "missing",
                  dump.c_str());
    return false;
  }

  out.plannedHour = doc["h"] | -1;
  out.plannedMinute = doc["m"] | -1;
  if (doc["cancelled"] | false) {
    out.status = Status::Cancelled;
  } else if (doc["delay"].isNull()) {
    out.status = Status::Unknown;  // no realtime data yet
  } else {
    out.delayMinutes = doc["delay"] | 0;
    out.status = out.delayMinutes > 0 ? Status::Delayed : Status::OnTime;
  }
  return true;
}

}  // namespace transit