#pragma once

#include <Adafruit_GFX.h>

#include "transit_types.h"

namespace transit {

constexpr int FRAMES = 2;
constexpr uint16_t FRAME_DELAY_CS = 50;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t COLOR_TRAIN = rgb565(0, 160, 80);
constexpr uint16_t COLOR_OK = rgb565(0, 220, 80);
constexpr uint16_t COLOR_LATE = rgb565(255, 190, 0);
constexpr uint16_t COLOR_BAD = rgb565(255, 40, 40);
constexpr uint16_t COLOR_UNKNOWN = rgb565(120, 120, 120);

// Draws badge, planned time and status (OK / +N / X / ?). Hardware-free.
void render(GFXcanvas16& canvas, const Departure& dep, const char* badgeLabel,
            uint16_t badgeColor, int phase);

}  // namespace transit