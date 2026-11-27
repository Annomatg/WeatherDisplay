#pragma once
#include <stdint.h>
#include "transit_types.h"
#ifndef PREVIEW_BUILD
#include <Stream.h>
#endif

namespace transit {

// Parses an EFA departure monitor response from a JSON stream or text.
Departure parseDeparture(const char* json, const Query& query);  // PC preview and tests
#ifndef PREVIEW_BUILD
Departure parseDeparture(Stream& json, const Query& query);      // firmware only
#endif

}  // namespace transit