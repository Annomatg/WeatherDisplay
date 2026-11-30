#pragma once

#include <Adafruit_GFX.h>

#include "frost_types.h"

namespace frost {

constexpr uint16_t FRAME_DELAY_CS = 15;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t COLOR_FROST = rgb565(0, 200, 255);
constexpr uint16_t COLOR_TEXT = rgb565(230, 230, 230);

// Builds line 2, e.g. "bis -4\xF8C" (CP437 degree sign). Rounds, never shows "0".
void formatMinimum(float minTemperature, char* out, int outSize);

// Number of frames needed to show the item completely (scrolls long text).
int frameCount(const Item& item);

// Draws badge with tap icon, "FROST" and the night minimum. Hardware-free.
void render(GFXcanvas16& canvas, const Item& item, int phase);

}  // namespace frost
