#pragma once

#include <stdint.h>

#include "transit_parse.h"

namespace transit {

struct Trip {
  const char* stopId;
  const char* line;
  const char* directionPart;
  int hour;
  int minute;
  const char* badgeLabel;
  uint16_t badgeColor;
  int windowStartMinute;  // minutes since midnight, only fetch inside the window
  int windowEndMinute;
};

// Fetches the departure, renders the GIF and uploads it. Skips the upload if unchanged.
bool update(const Trip& trip, uint8_t slot);

}  // namespace transit