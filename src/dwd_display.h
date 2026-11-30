// dwd_display.h (firmware only)
#pragma once

#include <stdint.h>

namespace dwd {

// Fetches DWD alerts from Bright Sky, uploads the most important one to `slot`
// and shows the slot. Hides the slot when there is no alert.
bool update(uint8_t slot);

// Forgets what was sent, e.g. after the panel was cleared at night.
void invalidate();

}  // namespace dwd
