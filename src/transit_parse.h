#pragma once
#include "transit_types.h"
#ifndef PREVIEW_BUILD
#include <ArduinoJson.h>
#endif

namespace transit {

#ifndef PREVIEW_BUILD
void buildFilter(JsonDocument& filter);
Departure parseDeparture(const JsonDocument& doc, const Query& query);
#endif

}  // namespace transit