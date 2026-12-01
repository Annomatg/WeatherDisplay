// fuel_parse.h (firmware only, needs ArduinoJson)
#pragma once

#include <ArduinoJson.h>

#include "fuel_types.h"

namespace fuel {

// Keeps only ok, status and e5 of the given station, saves heap.
void buildFilter(JsonDocument& filter, const char* stationId);

// Reads one station of a Tankerkoenig prices.php response.
Reading parseStation(const JsonDocument& doc, const char* stationId);

}  // namespace fuel
