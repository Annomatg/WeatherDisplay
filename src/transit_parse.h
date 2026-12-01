#pragma once
#include "transit_types.h"
#ifndef PREVIEW_BUILD
#include <ArduinoJson.h>
#endif

namespace transit {

#ifndef PREVIEW_BUILD
void buildFilter(JsonDocument& filter);
Departure parseDeparture(const JsonDocument& doc, const Query& query);

// Filter and parser for the compact Apps Script response.
void buildResultFilter(JsonDocument& filter);

// Returns false if the script reported an error (forbidden, upstream_error, ...).
// "not_found" is a valid result and yields Status::NotFound.
bool parseResult(const JsonDocument& doc, Departure& out);
#endif

}  // namespace transit