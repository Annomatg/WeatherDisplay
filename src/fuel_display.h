// fuel_display.h (firmware only)
#pragma once

#include <stdint.h>

namespace fuel {

// Picks the fixed hourly fetch time (random minute and second). Call once in setup().
void begin();

// Fetches the E5 price from Tankerkoenig when the fetch time is due, uploads it to `slot`
// and shows the slot. Between fetches only the cached price is re-uploaded if needed.
// Hides the slot when there is no price or the price is too old.
bool update(uint8_t slot);

// Milliseconds until update() should run again (next fetch time or retry).
uint32_t msUntilNextRun();

// Forgets what was sent, e.g. after the panel was cleared at night.
void invalidate();

}  // namespace fuel
