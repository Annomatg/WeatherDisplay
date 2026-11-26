#pragma once

#include <Adafruit_GFX.h>

#include "untis_client.h"

namespace school {

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t COLOR_RONJA = rgb565(255, 120, 200);
constexpr uint16_t COLOR_MADITA = rgb565(80, 200, 120);

void render(GFXcanvas16& canvas, const untis::SchoolStart& info, char initial, uint16_t color,
            int phase);

// Fragt Untis ab, rendert das GIF und laedt es in den Slot hoch.
// Ohne Aenderung gegenueber dem letzten Upload wird nichts gesendet.
bool update(untis::Account& account, char initial, uint16_t color, uint8_t slot);

}
