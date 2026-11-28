// calendar_display.h (firmware only)
#pragma once

#include <stdint.h>

#include "calendar_types.h"

namespace calendar {

// Fetches the items, uploads changed ones to firstSlot..firstSlot+MAX_ITEMS-1
// and hides unused slots.
bool update(uint8_t firstSlot);

}  // namespace calendar