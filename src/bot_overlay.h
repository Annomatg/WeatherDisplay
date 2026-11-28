// bot_overlay.h (hardware-free, usable in the PC preview)
#pragma once

#include <Adafruit_GFX.h>

namespace bot {

constexpr int OVERLAY_X = 16;  // first panel column of the middle area
constexpr int OVERLAY_W = 32;

// Draws the weekday (0 = Sunday) on top and the date below, centered, on a black canvas.
void drawDateBlock(GFXcanvas16& canvas, int weekday, int day, int month,
                   uint16_t weekdayColor, uint16_t dateColor);

}  // namespace bot