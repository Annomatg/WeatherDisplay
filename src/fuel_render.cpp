#include "fuel_render.h"

#include <stdio.h>

#include "fuel_format.h"
#include "pixel_font.h"

namespace fuel {

namespace {

constexpr int PANEL_WIDTH = 64;
constexpr int PRICE_Y = 0;
constexpr int INFO_Y = 11;
constexpr int LABEL_X = 18;
constexpr int COMMA_ADVANCE = 3;
constexpr int TENTH_GAP = 1;
constexpr int ARROW_X = 28;
constexpr int TEXT_MAX = 24;

// 16x16 fuel pump: body with display window, nozzle hose on the right.
void drawPump(GFXcanvas16& c, uint16_t color) {
  c.fillRect(2, 2, 8, 13, color);   // body
  c.fillRect(1, 14, 10, 2, color);  // base
  c.fillRect(4, 4, 4, 3, 0);        // display window
  c.drawFastHLine(10, 5, 2, color); // hose leaves the body
  c.drawFastVLine(12, 5, 7, color); // hose down
  c.drawPixel(13, 11, color);
  c.drawFastVLine(14, 4, 8, color); // nozzle holder
  c.drawPixel(13, 3, color);
}

int mainWidth(const char* text) {
  int width = 0;
  for (const char* p = text; *p; p++) {
    width += (*p == ',') ? COMMA_ADVANCE : pixel_font::DIGIT_ADVANCE;
  }
  return width - 1;  // no spacing after the last glyph
}

void drawMain(GFXcanvas16& c, int x, int y, const char* text, uint16_t color) {
  for (const char* p = text; *p; p++) {
    if (*p == ',') {
      c.fillRect(x, y + 8, 2, 2, color);
      c.drawPixel(x, y + 10, color);  // comma tail, still above the info line
      x += COMMA_ADVANCE;
    } else if (*p == '-') {
      c.fillRect(x, y + 4, 6, 2, color);
      x += pixel_font::DIGIT_ADVANCE;
    } else {
      pixel_font::drawDigit(c, x, y, *p, color);
      x += pixel_font::DIGIT_ADVANCE;
    }
  }
}

// Triangle 5x3, red pointing up when the price rose, green pointing down when it fell.
void drawArrow(GFXcanvas16& c, int x, int y, Trend trend) {
  if (trend == Trend::Same) return;
  const bool up = trend == Trend::Up;
  const uint16_t color = up ? COLOR_UP : COLOR_DOWN;
  const int tip = up ? y + 1 : y + 3;
  const int dir = up ? 1 : -1;
  c.drawPixel(x + 2, tip, color);
  c.drawFastHLine(x + 1, tip + dir, 3, color);
  c.drawFastHLine(x, tip + 2 * dir, 5, color);
}

}  // namespace

void render(GFXcanvas16& canvas, const Item& item, int phase) {
  (void)phase;  // static panel
  canvas.fillScreen(0);
  drawPump(canvas, item.open ? COLOR_PUMP : COLOR_CLOSED);

  char main[TEXT_MAX];
  char tenth[TEXT_MAX];
  formatPrice(item.priceMilli, main, sizeof(main), tenth, sizeof(tenth));
  const uint16_t priceColor = item.open ? COLOR_PRICE : COLOR_CLOSED;
  const int tenthWidth = pixel_font::smallTextWidth(tenth);
  const int mainX = PANEL_WIDTH - tenthWidth - TENTH_GAP - mainWidth(main) - 1;
  drawMain(canvas, mainX, PRICE_Y, main, priceColor);
  pixel_font::drawSmallText(canvas, PANEL_WIDTH - tenthWidth, PRICE_Y, tenth, priceColor);

  pixel_font::drawSmallText(canvas, LABEL_X, INFO_Y, "E5", COLOR_PUMP);
  if (!item.open) {
    pixel_font::drawSmallText(canvas, ARROW_X, INFO_Y, "ZU", COLOR_CLOSED);
  } else {
    drawArrow(canvas, ARROW_X, INFO_Y, item.trend);
  }

  char timeText[TEXT_MAX];
  if (item.hour >= 0 && item.minute >= 0) {
    snprintf(timeText, sizeof(timeText), "%02d:%02d", item.hour, item.minute);
  } else {
    snprintf(timeText, sizeof(timeText), "--:--");
  }
  pixel_font::drawSmallText(canvas, PANEL_WIDTH - pixel_font::smallTextWidth(timeText), INFO_Y,
                            timeText, COLOR_TIME);
}

}  // namespace fuel
