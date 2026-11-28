#include "bot_overlay.h"

#include <stdio.h>

#include "pixel_font.h"

namespace bot {

namespace {

const char* const WEEKDAYS[7] = {"SO", "MO", "DI", "MI", "DO", "FR", "SA"};

void drawCentered(GFXcanvas16& canvas, int y, const char* text, uint16_t color) {
  int x = (canvas.width() - pixel_font::smallTextWidth(text)) / 2;
  pixel_font::drawSmallText(canvas, x, y, text, color);
}

}  // namespace

void drawDateBlock(GFXcanvas16& canvas, int weekday, int day, int month,
                   uint16_t weekdayColor, uint16_t dateColor) {
  canvas.fillScreen(0);
  char date[8];
  snprintf(date, sizeof(date), "%02d.%02d.", day, month);
  drawCentered(canvas, 2, WEEKDAYS[((weekday % 7) + 7) % 7], weekdayColor);
  drawCentered(canvas, 9, date, dateColor);
}

}  // namespace bot