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
constexpr uint16_t ALERT_COLOR = 0xF800;  // red (RGB565)
constexpr int ALERT_X = 60;               // free space left of the time (hours start at x >= 26)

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
  int hourX;         // right-aligned to the colon
  int colonX;        // fixed, centered in the content area
  int minuteX;       // left-aligned behind the colon
};

int digitsWidth(int count) {
  return count * pixel_font::DIGIT_ADVANCE - 1;
}

TimeLayout layoutTime(const char* hhmm) {
  TimeLayout l;
  l.hour = (hhmm[0] == '0') ? hhmm + 1 : hhmm;  // 07:55 -> 7:55
  l.hourDigits = 0;
  while (l.hour[l.hourDigits] && l.hour[l.hourDigits] != ':') l.hourDigits++;
  l.colonX = CONTENT_X + (CONTENT_WIDTH - pixel_font::COLON_WIDTH) / 2;
  l.hourX = l.colonX - digitsWidth(l.hourDigits);
  l.minuteX = l.colonX + pixel_font::COLON_WIDTH;
  return l;
}

void drawBadge(GFXcanvas16& c, char letter, uint16_t color) {
  c.fillRoundRect(0, 0, 16, 16, 3, color);
  c.setTextColor(0);
  c.setTextSize(2);
  c.setCursor(3, 1);
  c.print(letter);
}

// 2 px wide exclamation mark, same height as the time digits
void drawAlert(GFXcanvas16& c, uint16_t color) {
  c.fillRect(ALERT_X, TIME_Y, 2, 6, color);
  c.fillRect(ALERT_X, TIME_Y + 8, 2, 2, color);
}

void drawTime(GFXcanvas16& c, const char* hhmm, const TimeLayout& l, bool colonOn,
              uint16_t color) {
  for (int i = 0; i < l.hourDigits; i++) {
    pixel_font::drawDigit(c, l.hourX + i * pixel_font::DIGIT_ADVANCE, TIME_Y, l.hour[i], color);
  }
  if (colonOn) pixel_font::drawColon(c, l.colonX, TIME_Y, color);
  pixel_font::drawDigit(c, l.minuteX, TIME_Y, hhmm[3], color);
  pixel_font::drawDigit(c, l.minuteX + pixel_font::DIGIT_ADVANCE, TIME_Y, hhmm[4], color);
}

// Centered in the content area, independent of the time, so the label never jumps.
void drawLabel(GFXcanvas16& c, const char* text, uint16_t color) {
  int x = CONTENT_X + (CONTENT_WIDTH - pixel_font::smallTextWidth(text)) / 2;
  pixel_font::drawSmallText(c, x, WEEKDAY_Y, text, color);
}

void drawWeekday(GFXcanvas16& c, const char* date, uint16_t color) {
  int idx = weekdayIndex(date);
  if (idx >= 0) drawLabel(c, WEEKDAY_SHORT[idx], color);
}

void drawFree(GFXcanvas16& c, const char* date, uint16_t color) {
  drawWeekday(c, date, color);  // no label if the date is empty

  const int width = 3 * pixel_font::DIGIT_ADVANCE + pixel_font::LETTER_I_WIDTH;  // F R E I
  int x = CONTENT_X + (CONTENT_WIDTH - width) / 2;
  pixel_font::drawLetterF(c, x, TIME_Y, color);
  x += pixel_font::DIGIT_ADVANCE;
  pixel_font::drawLetterR(c, x, TIME_Y, color);
  x += pixel_font::DIGIT_ADVANCE;
  pixel_font::drawLetterE(c, x, TIME_Y, color);
  x += pixel_font::DIGIT_ADVANCE;
  pixel_font::drawLetterI(c, x, TIME_Y, color);
}

}  // namespace

void render(GFXcanvas16& canvas, const untis::SchoolStart& info, char initial, uint16_t color,
            int phase) {
  canvas.fillScreen(0);
  drawBadge(canvas, initial, color);
  if (!info.valid) {
    drawFree(canvas, info.date, color);
    return;
  }

  const bool showEnd = info.end[0] != 0 && (phase % FRAMES) >= PHASE_FRAMES;
  const char* time = showEnd ? info.end : info.start;
  const TimeLayout layout = layoutTime(time);

  if (showEnd) {
    drawLabel(canvas, "BIS", color);
  } else {
    drawWeekday(canvas, info.date, color);
  }
  drawTime(canvas, time, layout, (phase % 2) == 0, color);

  if (showEnd ? info.endCancelled : info.startCancelled) drawAlert(canvas, ALERT_COLOR);
}

}  // namespace school
