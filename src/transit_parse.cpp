#include "transit_parse.h"

#include <Arduino.h>  // firmware only file, not part of the preview build
#include <ArduinoJson.h>
#include <string.h>

namespace transit {
namespace {

bool lineMatches(JsonObjectConst servingLine, const char* wanted) {
  // The API writes "S 1" in "number" and "S1" in "symbol".
  const char* keys[] = {"symbol", "number"};
  for (const char* key : keys) {
    const char* value = servingLine[key] | "";
    size_t j = 0;
    bool same = true;
    for (size_t i = 0; value[i] && same; i++) {
      if (value[i] == ' ') continue;
      if (!wanted[j] || toupper(value[i]) != toupper(wanted[j])) same = false;
      j++;
    }
    if (same && wanted[j] == '\0' && j > 0) return true;
  }
  return false;
}

bool directionMatches(JsonObjectConst servingLine, const char* part) {
  if (!part || !*part) return true;
  return strcasestr(servingLine["direction"] | "", part) != nullptr;
}

}  // namespace

void buildFilter(JsonDocument& filter) {
  JsonObject f = filter["departureList"][0].to<JsonObject>();
  f["dateTime"]["hour"] = true;
  f["dateTime"]["minute"] = true;
  f["servingLine"]["symbol"] = true;
  f["servingLine"]["number"] = true;
  f["servingLine"]["direction"] = true;
  f["servingLine"]["delay"] = true;
  f["realtimeTripStatus"] = true;
}

Departure parseDeparture(const JsonDocument& doc, const Query& query) {
  Departure best;
  int bestDiff = 11;
  const int target = query.targetHour * 60 + query.targetMinute;
  for (JsonObjectConst dep : doc["departureList"].as<JsonArrayConst>()) {
    JsonObjectConst sl = dep["servingLine"];
    if (!lineMatches(sl, query.line) || !directionMatches(sl, query.directionPart)) continue;

    int hour = atoi(dep["dateTime"]["hour"] | "-1");
    int minute = atoi(dep["dateTime"]["minute"] | "-1");
    int diff = abs(hour * 60 + minute - target);
    if (diff >= bestDiff) continue;
    bestDiff = diff;

    best = Departure();
    best.plannedHour = hour;
    best.plannedMinute = minute;
    const char* delayText = sl["delay"] | "";
    const char* tripStatus = dep["realtimeTripStatus"] | "";
    if (strcmp(delayText, "-9999") == 0 || strcasestr(tripStatus, "CANCEL")) {
      best.status = Status::Cancelled;
    } else if (*delayText == '\0') {
      best.status = Status::Unknown;
    } else {
      best.delayMinutes = atoi(delayText);
      best.status = best.delayMinutes > 0 ? Status::Delayed : Status::OnTime;
    }
  }
  return best;
}

void buildResultFilter(JsonDocument& filter) {
  filter["status"] = true;
  filter["h"] = true;
  filter["m"] = true;
  filter["delay"] = true;
  filter["cancelled"] = true;
}

bool parseResult(const JsonDocument& doc, Departure& out) {
  const char* status = doc["status"] | "";
  out = Departure();

  if (strcmp(status, "not_found") == 0) {
    out.status = Status::NotFound;
    return true;
  }
  if (strcmp(status, "ok") != 0) {
    Serial.printf("[transit] script status: %s\n", *status ? status : "missing");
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