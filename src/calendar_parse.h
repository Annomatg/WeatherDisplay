// calendar_parse.h (firmware only, needs ArduinoJson)
#pragma once

#include <ArduinoJson.h>

#include "calendar_types.h"

namespace calendar {

Kind kindFromString(const char* text);

// Keeps only the fields the panel needs, saves heap.
void buildFilter(JsonDocument& filter);

// Fills `out` with up to `maxItems` items, returns the number of items.
int parseItems(const JsonDocument& doc, Item* out, int maxItems);

}  // namespace calendar