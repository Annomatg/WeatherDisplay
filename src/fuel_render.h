#pragma once

#include <Adafruit_GFX.h>

#include "fuel_types.h"

namespace fuel {

constexpr uint16_t FRAME_DELAY_CS = 15;
constexpr int FRAMES = 2;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t COLOR_PUMP = rgb565(255, 160, 0);
constexpr uint16_t COLOR_PRICE = rgb565(255, 255, 255);
constexpr uint16_t COLOR_CLOSED = rgb565(110, 110, 110);
constexpr uint16_t COLOR_TIME = rgb565(120, 130, 140);
constexpr uint16_t COLOR_UP = rgb565(255, 60, 40);
constexpr uint16_t COLOR_DOWN = rgb565(40, 220, 80);

// Draws pump icon, price "1,80" with superscript tenth and "E5" plus fetch time. Hardware-free.
void render(GFXcanvas16& canvas, const Item& item, int phase);

}  // namespace fuel
