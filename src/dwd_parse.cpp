#include "dwd_parse.h"

#include <stdio.h>

#include "dwd_format.h"

namespace dwd {

void buildFilter(JsonDocument& filter) {
  filter["alerts"][0]["severity"] = true;
  filter["alerts"][0]["event_code"] = true;
  filter["alerts"][0]["event_de"] = true;
  filter["alerts"][0]["onset"] = true;
  filter["alerts"][0]["expires"] = true;
}

bool parseWorst(const JsonDocument& doc, const char* now, Item& out) {
  int bestRank = -1;
  for (JsonVariantConst entry : doc["alerts"].as<JsonArrayConst>()) {
    const uint8_t level = levelOf(entry["severity"] | "");
    if (level < MIN_LEVEL) continue;

    const char* onset = entry["onset"] | "";
    const char* expires = entry["expires"] | "";
    if (isExpired(expires, now)) continue;

    const int rank = rankOf(level, hasStarted(onset, now));
    if (rank <= bestRank) continue;  // first alert wins on equal rank
    bestRank = rank;

    out = Item();
    out.level = level;
    out.icon = iconOf(entry["event_code"] | 0);
    snprintf(out.event, sizeof(out.event), "%s", entry["event_de"] | "DWD");
    formatWindow(onset, expires, now, out.window, sizeof(out.window));
  }
  return bestRank >= 0;
}

}  // namespace dwd
