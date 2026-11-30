// dwd_parse.h (firmware only, needs ArduinoJson)
#pragma once

#include <ArduinoJson.h>

#include "dwd_types.h"

namespace dwd {

// Keeps only the fields the panel needs, saves heap.
void buildFilter(JsonDocument& filter);

// Picks the most important alert of a Bright Sky /alerts response.
// now: local time "YYYY-MM-DDTHH:MM". Returns false if no alert reaches MIN_LEVEL.
bool parseWorst(const JsonDocument& doc, const char* now, Item& out);

}  // namespace dwd
