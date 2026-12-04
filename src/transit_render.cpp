#include "transit_render.h"

#include <stdio.h>
#include <string.h>

#include "pixel_font.h"

namespace transit {

namespace {

constexpr int CONTENT_X = 18;
constexpr int CONTENT_WIDTH = 46;
constexpr int LABEL_Y = 0;
constexpr int STATUS_Y = 6;
constexpr int GLYPH_ADVANCE = pixel_font::DIGIT_ADVANCE;  // 7

void drawBadge(GFXcanvas16& c, const char* label, uint16_t color) {
  const int length = (int)strlen(label);
  const int width = length >= 3 ? 17 : 16;
  c.fillRoundRect(0, 0, width, 16, 3, color);
  c.setTextColor(0);
  c.setTextWrap(false);
  if (length <= 1) {
    c.setTextSize(2);
    c.setCursor(3, 1);
  } else {
    c.setTextSize(1);
    const int textWidth = length * 6 - 1;  // last column of a glyph is empty
    c.setCursor((width - textWidth) / 2, 4);
  }
  c.print(label);
}

void drawPlannedTime(GFXcanvas16& c, const Departure& dep, uint16_t color) {
  char text[8];
  snprintf(text, sizeof(text), "%d:%02d", dep.plannedHour, dep.plannedMinute);
  int x = CONTENT_X + (CONTENT_WIDTH - pixel_font::smallTextWidth(text)) / 2;
  pixel_font::drawSmallText(c, x, LABEL_Y, text, color);
}

int centeredX(int glyphCount) {
  int width = glyphCount * GLYPH_ADVANCE - 1;
  return CONTENT_X + (CONTENT_WIDTH - width) / 2;
}

void drawOk(GFXcanvas16& c, uint16_t color) {
  int x = centeredX(2);
  pixel_font::drawDigit(c, x, STATUS_Y, '0', color);  // 'O' has the same segments as '0'
  pixel_font::drawLetterK(c, x + GLYPH_ADVANCE, STATUS_Y, color);
}

void drawDelay(GFXcanvas16& c, int minutes, uint16_t color) {
  char digits[4];
  const int shown = minutes < 0 ? 0 : (minutes > 99 ? 99 : minutes);
  snprintf(digits, sizeof(digits), "%d", shown);
  int count = 0;
  while (digits[count]) count++;
  int x = centeredX(count + 1);
  pixel_font::drawPlus(c, x, STATUS_Y, color);
  for (int i = 0; i < count; i++) {
    pixel_font::drawDigit(c, x + (i + 1) * GLYPH_ADVANCE, STATUS_Y, digits[i], color);
  }
}

}  // namespace

void render(GFXcanvas16& canvas, const Departure& dep, const char* badgeLabel,
            uint16_t badgeColor, int phase) {
  canvas.fillScreen(0);
  drawBadge(canvas, badgeLabel, badgeColor);

  switch (dep.status) {
    case Status::OnTime:
      drawPlannedTime(canvas, dep, COLOR_OK);
      drawOk(canvas, COLOR_OK);
      break;
    case Status::Delayed:
      drawPlannedTime(canvas, dep, COLOR_LATE);
      drawDelay(canvas, dep.delayMinutes, dep.delayMinutes >= 5 ? COLOR_BAD : COLOR_LATE);
      break;
    case Status::Cancelled:
      drawPlannedTime(canvas, dep, COLOR_BAD);
      if (phase % 2 == 0) pixel_font::drawLetterX(canvas, centeredX(1), STATUS_Y, COLOR_BAD);
      break;
    case Status::Unknown:
      drawPlannedTime(canvas, dep, COLOR_UNKNOWN);
      pixel_font::drawQuestionMark(canvas, centeredX(1), STATUS_Y, COLOR_UNKNOWN);
      break;
    case Status::NotFound:
      pixel_font::drawDash(canvas, centeredX(1), STATUS_Y, COLOR_UNKNOWN);
      break;
  }
}

}  // namespace transit