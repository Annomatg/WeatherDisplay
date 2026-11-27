#pragma once

#include <Adafruit_GFX.h>

#include "weather_render.h"

namespace weather {

bool fetch(Reading& reading);
bool update(uint8_t slot, uint8_t forecastSlot);

}