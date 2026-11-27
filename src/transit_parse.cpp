#include "transit_parse.h"

#include <ArduinoJson.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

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

template <typename Input>
Departure parseImpl(Input& input, const Query& query) {
  Departure best;
  JsonDocument filter;
  buildFilter(filter);
  JsonDocument doc;
  if (deserializeJson(doc, input, DeserializationOption::Filter(filter))) return best;

  int bestDiff = 11;  // +-10 minutes tolerance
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

}  // namespace

Departure parseDeparture(Stream& json, const Query& query) { return parseImpl(json, query); }
Departure parseDeparture(const char* json, const Query& query) { return parseImpl(json, query); }

}  // namespace transit