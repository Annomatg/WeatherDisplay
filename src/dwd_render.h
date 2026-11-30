#pragma once

#include <Adafruit_GFX.h>

#include "dwd_types.h"

namespace dwd {

constexpr uint16_t FRAME_DELAY_CS = 15;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// Official DWD warning colors.
constexpr uint16_t COLOR_MINOR = rgb565(255, 230, 0);
constexpr uint16_t COLOR_MODERATE = rgb565(255, 140, 0);
constexpr uint16_t COLOR_SEVERE = rgb565(255, 30, 30);
constexpr uint16_t COLOR_EXTREME = rgb565(180, 0, 220);
constexpr uint16_t COLOR_WINDOW = rgb565(230, 230, 230);

// Number of frames needed to show the item completely (scrolls long text).
int frameCount(const Item& item);

// Draws badge with icon, line 1 (event) and line 2 (time window). Hardware-free.
// Severe and extreme alerts blink the badge.
void render(GFXcanvas16& canvas, const Item& item, int phase);

}  // namespace dwd
