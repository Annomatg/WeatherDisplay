#include "school_display.h"

#include <Arduino.h>
#include <stdio.h>

#include "pixel_font.h"

namespace school {

namespace {

constexpr int CONTENT_X = 18;      // right of the 16x16 badge
constexpr int CONTENT_WIDTH = 46;  // 64 - 18
constexpr int WEEKDAY_Y = 0;       // 3x5 font: rows 0..4
constexpr int TIME_Y = 6;          // 6x10 digits: rows 6..15

const char* const WEEKDAY_SHORT[7] = {"SO", "MO", "DI", "MI", "DO", "FR", "SA"};

// Returns 0 = Sunday ... 6 = Saturday, or -1 for an invalid date (format YYYY-MM-DD).
int weekdayIndex(const char* date) {
  int y, m, d;
  if (sscanf(date, "%d-%d-%d", &y, &m, &d) != 3 || m < 1 || m > 12) return -1;
  static const int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) y -= 1;
  return (y + y / 4 - y / 100 + y / 400 + offsets[m - 1] + d) % 7;
}

struct TimeLayout {
  const char* hour;  // hour digits without leading zero
  int hourDigits;
  int width;
  int x;             // left edge, centered in the content area
};

int digitsWidth(int count) {
  return count * pixel_font::DIGIT_ADVANCE - 1;
}

TimeLayout layoutTime(const char* hhmm) {
  TimeLayout l;
  l.hour = (hhmm[0] == '0') ? hhmm + 1 : hhmm;  // 07:55 -> 7:55
  l.hourDigits = 0;
  while (l.hour[l.hourDigits] && l.hour[l.hourDigits] != ':') l.hourDigits++;
  l.width = digitsWidth(l.hourDigits) + pixel_font::COLON_WIDTH + digitsWidth(2);
  l.x = CONTENT_X + (CONTENT_WIDTH - l.width) / 2;
  return l;
}

void drawBadge(GFXcanvas16& c, char letter, uint16_t color) {
  c.fillRoundRect(0, 0, 16, 16, 3, color);
  c.setTextColor(0);
  c.setTextSize(2);
  c.setCursor(3, 1);
  c.print(letter);
}

void drawTime(GFXcanvas16& c, const char* hhmm, const TimeLayout& l, bool colonOn,
              uint16_t color) {
  int x = l.x;
  for (int i = 0; i < l.hourDigits; i++, x += pixel_font::DIGIT_ADVANCE) {
    pixel_font::drawDigit(c, x, TIME_Y, l.hour[i], color);
  }
  x -= 1;  // last digit has no trailing gap
  if (colonOn) pixel_font::drawColon(c, x, TIME_Y, color);
  x += pixel_font::COLON_WIDTH;
  pixel_font::drawDigit(c, x, TIME_Y, hhmm[3], color);
  pixel_font::drawDigit(c, x + pixel_font::DIGIT_ADVANCE, TIME_Y, hhmm[4], color);
}

void drawWeekday(GFXcanvas16& c, const char* date, const TimeLayout& l, uint16_t color) {
  int idx = weekdayIndex(date);
  if (idx < 0) return;
  const char* name = WEEKDAY_SHORT[idx];
  int x = l.x + (l.width - pixel_font::smallTextWidth(name)) / 2;
  pixel_font::drawSmallText(c, x, WEEKDAY_Y, name, color);
}

void drawFree(GFXcanvas16& c, uint16_t color) {
  c.setTextColor(color);
  c.setTextWrap(false);
  c.setTextSize(2);
  int x = 18;
  for (const char* p = "frei"; *p; p++) {
    c.setCursor(x, 1);
    c.print(*p);
    x += 11;
  }
}

}  // namespace

void render(GFXcanvas16& canvas, const untis::SchoolStart& info, char initial, uint16_t color,
            int phase) {
  canvas.fillScreen(0);
  drawBadge(canvas, initial, color);
  if (!info.valid) {
    drawFree(canvas, color);
    return;
  }
  const TimeLayout layout = layoutTime(info.start);
  drawWeekday(canvas, info.date, layout, color);
  drawTime(canvas, info.start, layout, (phase % FRAMES) < FRAMES / 2, color);
}

}  // namespace school
