#pragma once

#include <Adafruit_GFX.h>

#include "untis_client.h"

namespace school {

constexpr int PHASE_FRAMES = 6;                 // 6 x 0.5 s = 3 s per phase
constexpr int FRAMES = PHASE_FRAMES * 2;        // start phase + end phase
constexpr uint16_t FRAME_DELAY_CS = 50;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t COLOR_RONJA = rgb565(255, 120, 200);
constexpr uint16_t COLOR_MADITA = rgb565(80, 200, 120);

void render(GFXcanvas16& canvas, const untis::SchoolStart& info, char initial, uint16_t color,
            int phase);

// Queries Untis, renders the GIF and uploads it to the slot.
// Nothing is sent if the result is unchanged since the last upload.
bool update(const untis::Account& account, char initial, uint16_t color, uint8_t slot);

// Forgets the last uploaded data so the next update uploads again (e.g. after panel clear).
void invalidate();

}