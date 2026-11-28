#pragma once

#include <Adafruit_GFX.h>

#include "calendar_types.h"

namespace calendar {

constexpr uint16_t FRAME_DELAY_CS = 15;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t COLOR_EVENT = rgb565(0, 200, 220);
constexpr uint16_t COLOR_BIRTHDAY = rgb565(255, 60, 200);
constexpr uint16_t COLOR_HOLIDAY = rgb565(255, 50, 50);
constexpr uint16_t COLOR_OBSERVANCE = rgb565(255, 200, 0);
constexpr uint16_t COLOR_TITLE = rgb565(230, 230, 230);

// Number of frames needed to show the item completely (scrolls long text).
int frameCount(const Item& item);

// Draws badge with icon, line 1 (day/time) and the title. Hardware-free.
void render(GFXcanvas16& canvas, const Item& item, int phase);

}  // namespace calendar