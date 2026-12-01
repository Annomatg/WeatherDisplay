#pragma once
#include "transit_types.h"
#ifndef PREVIEW_BUILD
#include <ArduinoJson.h>
#endif

namespace transit {

#ifndef PREVIEW_BUILD
// Filter and parser for the compact Apps Script response.
void buildResultFilter(JsonDocument& filter);

// Returns false if the script reported an error (forbidden, upstream_error, ...).
// "not_found" is a valid result and yields Status::NotFound.
bool parseResult(const JsonDocument& doc, Departure& out);
#endif

}  // namespace transit