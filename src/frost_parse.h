// frost_parse.h (firmware only, needs ArduinoJson)
#pragma once

#include <ArduinoJson.h>

#include "frost_types.h"

namespace frost {

// Keeps only the hourly times and temperatures, saves heap.
void buildFilter(JsonDocument& filter);

// Reads the Open-Meteo hourly arrays into `out`. nowHour: local "YYYY-MM-DDTHH".
// Returns the number of points, sets nowIndex (-1 if now is not in the data).
// Returns 0 if any value is missing.
int parseHours(const JsonDocument& doc, const char* nowHour, HourPoint* out, int maxPoints,
               int& nowIndex);

}  // namespace frost
