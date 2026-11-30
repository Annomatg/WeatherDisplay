#include "frost_render.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "frost_icons.h"

namespace frost {

namespace {

constexpr int PANEL_HEIGHT = 16;
constexpr int BADGE_SIZE = 16;
constexpr int ICON_OFFSET = 4;
constexpr int CONTENT_X = 17;
constexpr int CONTENT_WIDTH = 47;  // 64 - 17
constexpr int LINE1_Y = 0;
constexpr int LINE2_Y = 8;
constexpr int CHAR_ADVANCE = 6;  // built-in 5x7 font
constexpr int SCROLL_STEP = 2;   // pixels per frame
constexpr int PAUSE_FRAMES = 4;  // hold at start and end of a scroll
constexpr int STATIC_FRAMES = 2;
constexpr int TEXT_BUFFER = 24;
constexpr int MAX_FRAMES = 32;
constexpr char DEGREE_CP437 = static_cast<char>(0xF8);
const char* const TITLE = "FROST";

int minInt(int a, int b) { return a < b ? a : b; }

int textWidth(const char* text) {
  const int length = static_cast<int>(strlen(text));
  return length == 0 ? 0 : length * CHAR_ADVANCE - 1;
}

int overflowOf(const char* text) {
  const int width = textWidth(text);
  return width > CONTENT_WIDTH ? width - CONTENT_WIDTH : 0;
}

int stepFor(int overflow) {
  const int scrollFrames = MAX_FRAMES - 2 * PAUSE_FRAMES;
  const int needed = (overflow + SCROLL_STEP - 1) / SCROLL_STEP;
  if (needed <= scrollFrames) return SCROLL_STEP;
  return (overflow + scrollFrames - 1) / scrollFrames;
}

void drawText(GFXcanvas16& c, int x, int y, const char* text, uint16_t color) {
  c.setTextWrap(false);
  c.setTextSize(1);
  c.cp437(true);
  c.setTextColor(color);
  c.setCursor(x, y);
  c.print(text);
}

}  // namespace

void formatMinimum(float minTemperature, char* out, int outSize) {
  long rounded = lroundf(minTemperature);
  if (rounded >= 0) {
    snprintf(out, outSize, "bis -0%cC", DEGREE_CP437);  // still below zero, e.g. -0.3
    return;
  }
  snprintf(out, outSize, "bis %ld%cC", rounded, DEGREE_CP437);
}

int frameCount(const Item& item) {
  char line2[TEXT_BUFFER];
  formatMinimum(item.minTemperature, line2, sizeof(line2));
  const int overflow = overflowOf(line2);
  if (overflow == 0) return STATIC_FRAMES;
  const int step = stepFor(overflow);
  return PAUSE_FRAMES + (overflow + step - 1) / step + PAUSE_FRAMES;
}

void render(GFXcanvas16& canvas, const Item& item, int phase) {
  char line2[TEXT_BUFFER];
  formatMinimum(item.minTemperature, line2, sizeof(line2));

  const int overflow = overflowOf(line2);
  int scrolled = (phase - PAUSE_FRAMES) * stepFor(overflow > 0 ? overflow : 1);
  if (scrolled < 0) scrolled = 0;
  scrolled = minInt(scrolled, overflow);

  canvas.fillScreen(0);
  drawText(canvas, CONTENT_X, LINE1_Y, TITLE, COLOR_FROST);
  drawText(canvas, CONTENT_X - scrolled, LINE2_Y, line2, COLOR_TEXT);

  // Mask the left edge so scrolled text never bleeds into the badge area.
  canvas.fillRect(0, 0, CONTENT_X, PANEL_HEIGHT, 0);
  canvas.fillRoundRect(0, 0, BADGE_SIZE, BADGE_SIZE, 3, COLOR_FROST);
  canvas.drawBitmap(ICON_OFFSET, ICON_OFFSET, ICON_TAP, ICON_SIZE, ICON_SIZE, 0);
}

}  // namespace frost
