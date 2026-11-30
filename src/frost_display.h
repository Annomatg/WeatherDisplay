// frost_display.h (firmware only)
#pragma once

#include <stdint.h>

namespace frost {

// In November and March: fetches hourly temperatures from Open-Meteo and shows `slot`
// if the coming (or current) night 20:00 .. 07:00 stays below 0 degrees. Hides it otherwise.
bool update(uint8_t slot);

// Forgets what was sent, e.g. after the panel was cleared at night.
void invalidate();

}  // namespace frost
