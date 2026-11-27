#include "transit_render.h"

#include <stdio.h>

#include "pixel_font.h"

namespace transit {

namespace {

constexpr int CONTENT_X = 18;
constexpr int CONTENT_WIDTH = 46;
constexpr int LABEL_Y = 0;
constexpr int STATUS_Y = 6;

void drawBadge(GFXcanvas16& c, char letter, uint16_t color) {
  c.fillRoundRect(0, 0, 16, 16, 3, color);
  c.setTextColor(0);
  c.setTextSize(2);
  c.setCursor(3, 1);
  c.print(letter);
}

void drawPlannedTime(GFXcanvas16& c, const Departure& dep, uint16_t color) {
  char text[8];
  snprintf(text, sizeof(text), "%d:%02d", dep.plannedHour, dep.plannedMinute);
  int x = CONTENT_X + (CONTENT_WIDTH - pixel_font::smallTextWidth(text)) / 2;
  pixel_font::drawSmallText(c, x, LABEL_Y, text, color);
}

void drawBigText(GFXcanvas16& c, const char* text, uint16_t color) {
  c.setTextWrap(false);
  c.setTextColor(color);
  c.setTextSize(1);
  int width = 0;
  for (const char* p = text; *p; p++) width += 12;
  int x = CONTENT_X + (CONTENT_WIDTH - width) / 2;
  c.setTextSize(2);
  for (const char* p = text; *p; p++) {
    c.setCursor(x, 1 + STATUS_Y - 1);
    c.print(*p);
    x += 12;
  }
}

void drawPlus(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x, y + 4, 6, 2, color);
  c.fillRect(x + 2, y + 2, 2, 6, color);
}

void drawDelay(GFXcanvas16& c, int minutes, uint16_t color) {
  char digits[4];
  snprintf(digits, sizeof(digits), "%d", minutes > 99 ? 99 : minutes);
  int count = 0;
  while (digits[count]) count++;
  int width = 6 + 2 + count * pixel_font::DIGIT_ADVANCE - 1;
  int x = CONTENT_X + (CONTENT_WIDTH - width) / 2;
  drawPlus(c, x, STATUS_Y, color);
  x += 8;
  for (int i = 0; i < count; i++) {
    pixel_font::drawDigit(c, x + i * pixel_font::DIGIT_ADVANCE, STATUS_Y, digits[i], color);
  }
}

}  // namespace

void render(GFXcanvas16& canvas, const Departure& dep, char badgeLetter, uint16_t badgeColor,
            int phase) {
  canvas.fillScreen(0);
  drawBadge(canvas, badgeLetter, badgeColor);

  switch (dep.status) {
    case Status::OnTime:
      drawPlannedTime(canvas, dep, COLOR_OK);
      drawBigText(canvas, "OK", COLOR_OK);
      break;
    case Status::Delayed:
      drawPlannedTime(canvas, dep, COLOR_LATE);
      drawDelay(canvas, dep.delayMinutes, dep.delayMinutes >= 5 ? COLOR_BAD : COLOR_LATE);
      break;
    case Status::Cancelled:
      drawPlannedTime(canvas, dep, COLOR_BAD);
      if (phase % 2 == 0) drawBigText(canvas, "X", COLOR_BAD);
      break;
    case Status::Unknown:
      drawPlannedTime(canvas, dep, COLOR_UNKNOWN);
      drawBigText(canvas, "?", COLOR_UNKNOWN);
      break;
    case Status::NotFound:
      drawBigText(canvas, "--", COLOR_UNKNOWN);
      break;
  }
}

}  // namespace transit