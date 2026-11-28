#include "calendar_parse.h"

#include <stdio.h>
#include <string.h>

namespace calendar {

Kind kindFromString(const char* text) {
  if (strcmp(text, "birthday") == 0) return Kind::Birthday;
  if (strcmp(text, "holiday") == 0) return Kind::Holiday;
  if (strcmp(text, "observance") == 0) return Kind::Observance;
  return Kind::Event;
}

void buildFilter(JsonDocument& filter) {
  filter["items"][0]["line1"] = true;
  filter["items"][0]["full_title"] = true;
  filter["items"][0]["kind"] = true;
  filter["error"] = true;
}

int parseItems(const JsonDocument& doc, Item* out, int maxItems) {
  int count = 0;
  for (JsonVariantConst entry : doc["items"].as<JsonArrayConst>()) {
    if (count >= maxItems) break;
    Item& item = out[count];
    item = Item();
    item.kind = kindFromString(entry["kind"] | "calendar");
    snprintf(item.line1, sizeof(item.line1), "%s", entry["line1"] | "");
    snprintf(item.title, sizeof(item.title), "%s", entry["full_title"] | "");
    count++;
  }
  return count;
}

}  // namespace calendar